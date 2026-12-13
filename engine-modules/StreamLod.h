#pragma once
// CGTE engine module: streaming scheduler + LOD selection + simplified
// occlusion culling + draw-call statistics.
//
// Why this exists (audit 2026-12-13, vs GTA III / RenderWare):
//   GTA III streams IPL placement files around the player, swaps each
//   object to a low-detail LOD model past its draw distance, and relies
//   on per-object frustum culling. CGTE already has chunk tick tiers
//   (Chunk.h), a budgeted terrain mesh build (Terrain::update, budget=2)
//   and frustum culling for dynamic objects (Math.h Frustum), but:
//     - the static world is ONE whole-map batch per texture, drawn whole
//       every frame (Renderer::drawBatches) -- no per-chunk split, so
//       frustum/occlusion culling cannot skip any static geometry;
//     - buildings/vehicles/props have no LOD levels at all;
//     - terrain chunk builds are taken in unordered_map iteration order,
//       not nearest/ahead-first (chunkPriority exists but is unused by
//       Terrain::update);
//     - there is no occlusion culling and no draw-call accounting.
//   This header is the pure-logic layer that closes those gaps. It has
//   no GL/Android dependency (only Math.h + Chunk.h, both pure), so it
//   is host-testable: tools/test_stream_lod.cpp.
//
// Integration sketch (no existing file is modified by this header):
//   1. Split Renderer::buildBatches by (chunk, texture) instead of by
//      texture alone; key each BatchGroup with chunkBatchKey() and give
//      it the chunk AABB from chunkAabb(). Draw only groups that pass
//      Frustum::aabbVisible + OccluderSet::isOccluded().
//   2. Each frame, call planChunkStreaming() with the set of resident
//      chunk keys; feed its queue through popBudget() and build/upload
//      at most that many chunk batches (same anti-hitch idea as the
//      existing terrain budget=2, but nearest/ahead first).
//   3. Pick per-object detail with selectLod() (distance + projected
//      screen size, with hysteresis so LODs do not flap at a boundary).
//   4. Wrap every glDrawArrays site with DrawStats::addDraw() and log
//      stats.overBudget() once a second instead of guessing.
#include "Math.h"
#include "Chunk.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace nova {

// ---------------------------------------------------------------- LOD --
// 0 = full detail, 1 = medium, 2 = low / impostor, 3 = do not draw.
enum class Lod : int { HIGH = 0, MEDIUM = 1, LOW = 2, CULLED = 3 };

struct LodConfig {
    // Projected screen-height fraction thresholds (object diameter /
    // visible height at its distance). A 20 m building at 200 m with a
    // 60-degree vertical FOV covers ~0.087 of the screen height.
    float highFrac{0.10f};   // >= this -> HIGH
    float mediumFrac{0.025f};// >= this -> MEDIUM, below -> LOW
    float cullFrac{0.0025f}; // below this -> CULLED (sub-pixel-ish)
    float maxDist{900.0f};   // hard cap, matches clear-weather fogDist
    float hysteresis{0.15f}; // 15% band: keep previous LOD near a border

    static LodConfig forQuality(int tier) { // 0 smooth, 1 balanced, 2 hd
        LodConfig c;
        if (tier <= 0) { c.highFrac = 0.16f; c.mediumFrac = 0.04f; c.cullFrac = 0.004f; c.maxDist = 600.0f; }
        if (tier >= 2) { c.highFrac = 0.07f; c.mediumFrac = 0.016f; c.cullFrac = 0.0016f; c.maxDist = 1200.0f; }
        return c;
    }
};

// Fraction of screen height covered by a sphere of `radius` at `dist`.
// Exact for a sphere centred on the view axis; a good approximation
// off-axis, which is all LOD selection needs.
inline float screenHeightFraction(float radius, float dist, float fovYRad) {
    if (radius <= 0.0f) return 0.0f;
    float d = std::max(dist, 0.1f);
    float t = std::tan(std::max(fovYRad, 0.05f) * 0.5f);
    if (t < 1e-4f) t = 1e-4f;
    return radius / (d * t);
}

// Distance + screen-size LOD. Screen size is what the player actually
// sees: a tower stays HIGH far away, a crate drops to LOW/CULLED close.
// `prev` (pass Lod::CULLED if unknown/none) applies hysteresis: the
// object must cross a threshold by `hysteresis` before switching, so
// standing on a boundary does not flap models every frame.
inline Lod selectLod(float dist, float radius, float fovYRad,
                     const LodConfig& cfg, Lod prev = Lod::CULLED) {
    if (dist > cfg.maxDist) return Lod::CULLED;
    float frac = screenHeightFraction(radius, dist, fovYRad);
    // Bias the fraction toward the previous level: if we were HIGH we
    // need to shrink a bit further before dropping, and vice versa.
    float hi = cfg.highFrac, med = cfg.mediumFrac, cull = cfg.cullFrac;
    if (prev == Lod::HIGH)        hi   *= (1.0f - cfg.hysteresis);
    else if (prev == Lod::MEDIUM) { hi *= (1.0f + cfg.hysteresis); med *= (1.0f - cfg.hysteresis); }
    else if (prev == Lod::LOW)    { med *= (1.0f + cfg.hysteresis); cull *= (1.0f - cfg.hysteresis); }
    if (frac >= hi)   return Lod::HIGH;
    if (frac >= med)  return Lod::MEDIUM;
    if (frac >= cull) return Lod::LOW;
    return Lod::CULLED;
}

// Terrain-style step for a LOD (metres per vertex row), matching the
// existing Terrain convention: ACTIVE=2, SEMI=8.
inline int lodMeshStep(Lod lod) {
    switch (lod) {
        case Lod::HIGH:   return 2;
        case Lod::MEDIUM: return 4;
        case Lod::LOW:    return 8;
        default:          return 0; // CULLED: no mesh
    }
}

// ------------------------------------------------- streaming scheduler --
struct StreamJob {
    int64_t key{0};      // chunkKey(cx, cz)
    int cx{0}, cz{0};
    Lod lod{Lod::HIGH};  // detail to build at
    float priority{0};   // smaller = sooner (see streamPriority)
    float cost{1.0f};    // estimated build+upload cost units (~ms)
    uint64_t seq{0};     // FIFO tie-break, set by the queue
};

// Priority score (smaller = load sooner). Extends Chunk.h chunkPriority
// (Chebyshev distance minus ahead-of-motion bonus) with two terms GTA
// III's streamer effectively has: objects already on screen / in the
// view direction load first, and a chunk whose LOD must *upgrade*
// (player approaching) outranks a same-distance fresh far chunk.
// viewDot: -1 behind camera .. +1 dead ahead; pass 0 if unknown.
inline float streamPriority(int cx, int cz, int pcx, int pcz,
                            float vx, float vz, float viewDot = 0.0f,
                            bool lodUpgrade = false) {
    float p = chunkPriority(cx, cz, pcx, pcz, vx, vz);
    p -= clampf(viewDot, -1.0f, 1.0f) * 0.75f;
    if (lodUpgrade) p -= 0.5f;
    return p;
}

// Deduplicating priority queue with a per-frame budget. Re-requesting a
// queued chunk updates its priority/LOD in place (the player moved);
// it never queues twice. N is small (<= ~169 chunks at semiR=6), so a
// vector + sort on pop is cheaper than a heap with decrease-key.
class StreamQueue {
public:
    // Returns true if newly queued, false if an existing job was updated.
    bool request(int cx, int cz, Lod lod, float priority, float cost = 1.0f) {
        int64_t k = chunkKey(cx, cz);
        auto it = index_.find(k);
        if (it != index_.end()) {
            StreamJob& j = jobs_[it->second];
            j.lod = lod; j.priority = priority; j.cost = cost;
            return false;
        }
        StreamJob j; j.key = k; j.cx = cx; j.cz = cz; j.lod = lod;
        j.priority = priority; j.cost = cost; j.seq = nextSeq_++;
        index_[k] = jobs_.size();
        jobs_.push_back(j);
        return true;
    }
    bool cancel(int cx, int cz) {
        auto it = index_.find(chunkKey(cx, cz));
        if (it == index_.end()) return false;
        jobs_.erase(jobs_.begin() + (long)it->second);
        rebuildIndex();
        return true;
    }
    void clear() { jobs_.clear(); index_.clear(); }
    size_t size() const { return jobs_.size(); }
    bool contains(int cx, int cz) const { return index_.count(chunkKey(cx, cz)) > 0; }

    // Jobs in the order they would run (priority, then FIFO).
    std::vector<StreamJob> ordered() const {
        std::vector<StreamJob> out = jobs_;
        std::sort(out.begin(), out.end(), [](const StreamJob& a, const StreamJob& b) {
            if (a.priority != b.priority) return a.priority < b.priority;
            return a.seq < b.seq;
        });
        return out;
    }

    // Pop the jobs to execute this frame: at most `maxJobs` jobs and at
    // most `maxCost` total estimated cost. Anti-starvation: if the
    // single highest-priority job alone exceeds maxCost it still runs
    // (otherwise one expensive chunk would block the queue forever) --
    // callers keep individual chunk builds small enough for this to be
    // a rare, bounded hitch. maxJobs<=0 or maxCost<=0 pops nothing.
    std::vector<StreamJob> popBudget(int maxJobs, float maxCost) {
        std::vector<StreamJob> out;
        if (maxJobs <= 0 || maxCost <= 0.0f || jobs_.empty()) return out;
        std::vector<StreamJob> sorted = ordered();
        float spent = 0.0f;
        std::unordered_set<int64_t> taken;
        for (const StreamJob& j : sorted) {
            if ((int)out.size() >= maxJobs) break;
            if (!out.empty() && spent + j.cost > maxCost) continue; // a cheaper later job may still fit
            out.push_back(j);
            taken.insert(j.key);
            spent += j.cost;
        }
        std::vector<StreamJob> keep;
        keep.reserve(jobs_.size() - out.size());
        for (const StreamJob& j : jobs_) if (!taken.count(j.key)) keep.push_back(j);
        jobs_.swap(keep);
        rebuildIndex();
        return out;
    }
private:
    void rebuildIndex() {
        index_.clear();
        for (size_t i = 0; i < jobs_.size(); i++) index_[jobs_[i].key] = i;
    }
    std::vector<StreamJob> jobs_;
    std::unordered_map<int64_t, size_t> index_;
    uint64_t nextSeq_{0};
};

struct StreamPlan {
    std::vector<int64_t> unload; // resident keys to free this frame
    int wanted{0};               // chunks inside the wanted ring
    int queued{0};               // jobs (re)requested into the queue
};

// One streaming step, GTA-III-IPL style: work out which chunks around
// the player should be resident and at what LOD, queue the missing /
// wrong-LOD ones by priority, and report resident chunks that fell
// outside the ring (plus a 1-chunk hysteresis band, so pacing back and
// forth across a border does not thrash load/unload) for freeing.
// PERMANENT chunks (ChunkManager::keepActive) are never unloaded.
// `resident` maps chunkKey -> LOD currently built. The caller executes
// queue.popBudget(...) and updates `resident` as jobs complete; this
// function itself loads nothing.
inline StreamPlan planChunkStreaming(const ChunkManager& chunks,
                                     float px, float pz, float vx, float vz,
                                     float viewDirX, float viewDirZ,
                                     const std::unordered_map<int64_t, Lod>& resident,
                                     StreamQueue& queue) {
    StreamPlan plan;
    int pcx = chunkCoord(px), pcz = chunkCoord(pz);
    float vl = std::sqrt(viewDirX * viewDirX + viewDirZ * viewDirZ);
    if (vl > 1e-4f) { viewDirX /= vl; viewDirZ /= vl; } else { viewDirX = viewDirZ = 0.0f; }

    std::unordered_set<int64_t> want;
    for (int cz = pcz - chunks.cfg.semiR; cz <= pcz + chunks.cfg.semiR; cz++)
        for (int cx = pcx - chunks.cfg.semiR; cx <= pcx + chunks.cfg.semiR; cx++) {
            ChunkTier t = chunks.tierAt(cx, cz, pcx, pcz);
            if (t == ChunkTier::UNLOADED) continue;
            int64_t k = chunkKey(cx, cz);
            want.insert(k);
            plan.wanted++;
            Lod lod = (t == ChunkTier::SEMI) ? Lod::LOW : Lod::HIGH;
            auto it = resident.find(k);
            if (it != resident.end() && it->second == lod) continue; // already right
            float dx = (float)(cx - pcx), dz = (float)(cz - pcz);
            float len = std::sqrt(dx * dx + dz * dz);
            float viewDot = len > 0.5f ? (dx * viewDirX + dz * viewDirZ) / len : 1.0f;
            bool upgrade = it != resident.end() && (int)lod < (int)it->second;
            float cost = lod == Lod::HIGH ? 2.0f : 0.5f; // 2m-step mesh ~= 4x the verts of 8m
            queue.request(cx, cz, lod,
                          streamPriority(cx, cz, pcx, pcz, vx, vz, viewDot, upgrade), cost);
            plan.queued++;
        }
    for (const auto& kv : resident) {
        if (want.count(kv.first)) continue;
        int cx = (int)(kv.first >> 32) - 32768;
        int cz = (int)(kv.first & 0xffffffffu) - 32768;
        if (chunks.isPermanent(cx, cz)) continue;
        int d = std::max(std::abs(cx - pcx), std::abs(cz - pcz));
        if (d <= chunks.cfg.semiR + 1) continue; // hysteresis band: keep for now
        plan.unload.push_back(kv.first);
        queue.cancel(cx, cz); // no point building what we are freeing
    }
    return plan;
}

// Per-frame streaming budget by quality tier (jobs + cost units).
// Balanced = the existing terrain budget of 2 chunk builds/frame.
struct StreamBudget { int maxJobs; float maxCost; };
inline StreamBudget streamBudgetForQuality(int tier) {
    if (tier <= 0) return {1, 2.0f};
    if (tier >= 2) return {3, 6.0f};
    return {2, 4.0f};
}

// ---------------------------------------------------- occlusion culling --
// Simplified, conservative AABB occlusion: a target is occluded only
// when rays from the eye to ALL of its sample points (8 corners, 6 face
// centres, centre) hit some occluder before reaching the target.
// Anything partially visible stays drawn -- false negatives (drawing
// something hidden) are acceptable, false positives (a building
// vanishing) are not. Feed it only large opaque occluders (towers,
// hills); chunk-level targets keep the ray count trivial
// (<=169 chunks x 15 rays x a few dozen occluders).
inline bool segmentHitsAabb(Vec3 eye, Vec3 target, const AABB& box, float& tHit) {
    Vec3 d = target - eye;
    float tmin = 0.0f, tmax = 1.0f;
    const float e[3] = {eye.x, eye.y, eye.z};
    const float dir[3] = {d.x, d.y, d.z};
    const float mn[3] = {box.min.x, box.min.y, box.min.z};
    const float mx[3] = {box.max.x, box.max.y, box.max.z};
    for (int i = 0; i < 3; i++) {
        if (std::abs(dir[i]) < 1e-8f) {
            if (e[i] < mn[i] || e[i] > mx[i]) return false;
            continue;
        }
        float inv = 1.0f / dir[i];
        float t0 = (mn[i] - e[i]) * inv, t1 = (mx[i] - e[i]) * inv;
        if (t0 > t1) std::swap(t0, t1);
        tmin = std::max(tmin, t0);
        tmax = std::min(tmax, t1);
        if (tmin > tmax) return false;
    }
    tHit = tmin;
    return true;
}

inline bool pointInAabb(Vec3 p, const AABB& b) {
    return p.x >= b.min.x && p.x <= b.max.x &&
           p.y >= b.min.y && p.y <= b.max.y &&
           p.z >= b.min.z && p.z <= b.max.z;
}

class OccluderSet {
public:
    void clear() { boxes_.clear(); }
    void add(const AABB& box) { boxes_.push_back(box); }
    size_t size() const { return boxes_.size(); }

    bool isOccluded(Vec3 eye, const AABB& target) const {
        if (boxes_.empty()) return false;
        if (pointInAabb(eye, target)) return false; // standing inside it
        Vec3 c{(target.min.x + target.max.x) * 0.5f,
               (target.min.y + target.max.y) * 0.5f,
               (target.min.z + target.max.z) * 0.5f};
        Vec3 samples[15];
        int n = 0;
        for (int i = 0; i < 8; i++)
            samples[n++] = {(i & 1) ? target.max.x : target.min.x,
                            (i & 2) ? target.max.y : target.min.y,
                            (i & 4) ? target.max.z : target.min.z};
        samples[n++] = c;
        samples[n++] = {target.min.x, c.y, c.z}; samples[n++] = {target.max.x, c.y, c.z};
        samples[n++] = {c.x, target.min.y, c.z}; samples[n++] = {c.x, target.max.y, c.z};
        samples[n++] = {c.x, c.y, target.min.z}; samples[n++] = {c.x, c.y, target.max.z};
        for (int s = 0; s < n; s++) {
            bool blocked = false;
            for (const AABB& occ : boxes_) {
                if (occ.overlaps(target)) continue;   // intersecting geometry can't hide it
                if (pointInAabb(eye, occ)) continue;  // camera inside the occluder
                float t = 0.0f;
                // Hit must be strictly before the sample point; shrink
                // the target end slightly so a wall flush against the
                // target does not count as hiding it.
                if (segmentHitsAabb(eye, samples[s], occ, t) && t < 0.999f) { blocked = true; break; }
            }
            if (!blocked) return false; // one visible sample = draw it
        }
        return true;
    }
private:
    std::vector<AABB> boxes_;
};

// Chunk world AABB (y range supplied by caller: terrain/building height).
inline AABB chunkAabb(int cx, int cz, float yMin, float yMax) {
    return {{cx * CHUNK_SIZE, yMin, cz * CHUNK_SIZE},
            {(cx + 1) * CHUNK_SIZE, yMax, (cz + 1) * CHUNK_SIZE}};
}

// Key for a per-(chunk, texture) static batch group: the split that
// makes frustum/occlusion culling of the static world possible while
// keeping draw calls bounded (visible chunks x textures present).
inline int64_t chunkBatchKey(int cx, int cz, int texId) {
    return (chunkKey(cx, cz) << 6) | (int64_t)(texId & 63);
}

// ------------------------------------------------------ draw statistics --
struct DrawBudget {
    int maxDraws{300};        // glDrawArrays calls per frame
    int64_t maxTriangles{600000};
};

struct DrawStats {
    int draws{0};
    int64_t vertices{0};
    int64_t triangles{0};
    int textureBinds{0};
    int programSwitches{0};
    int culledFrustum{0};
    int culledOcclusion{0};
    int culledDistance{0};    // LOD == CULLED
    int lodCount[4]{0, 0, 0, 0};
    // Rolling averages (EMA, alpha=0.05) across frames for HUD/logging.
    float avgDraws{0}, avgTriangles{0};
    int frames{0};

    void beginFrame() {
        draws = 0; vertices = 0; triangles = 0;
        textureBinds = 0; programSwitches = 0;
        culledFrustum = culledOcclusion = culledDistance = 0;
        lodCount[0] = lodCount[1] = lodCount[2] = lodCount[3] = 0;
    }
    void addDraw(int vertexCount, Lod lod = Lod::HIGH) {
        draws++;
        vertices += vertexCount;
        triangles += vertexCount / 3;
        lodCount[(int)lod & 3]++;
    }
    void endFrame() {
        frames++;
        float a = frames == 1 ? 1.0f : 0.05f;
        avgDraws += ((float)draws - avgDraws) * a;
        avgTriangles += ((float)triangles - avgTriangles) * a;
    }
    bool overBudget(const DrawBudget& b) const {
        return draws > b.maxDraws || triangles > b.maxTriangles;
    }
    int totalCulled() const { return culledFrustum + culledOcclusion + culledDistance; }
};

// Texture memory accounting (RGBA8 + full mip chain = 4/3 of base).
// Current CGTE: 11 procedural textures upgrade progressively
// (256^2 ~= 0.33 MB, 512^2 ~= 1.33 MB, 1024^2 ~= 5.3 MB each with mips,
// so ~3.7 / ~14.7 / ~58 MB for the set) plus 21 fixed 256x64 signs
// (~1.8 MB total). All resident at all times; nothing is evicted.
inline int64_t textureBytes(int w, int h, bool mips = true, int bytesPerPixel = 4) {
    int64_t base = (int64_t)w * h * bytesPerPixel;
    return mips ? base * 4 / 3 : base;
}

} // namespace nova
