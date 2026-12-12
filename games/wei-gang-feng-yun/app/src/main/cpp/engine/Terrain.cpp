#include "Terrain.h"
#include "Noise.h"
#include <cmath>
namespace nova {
float Terrain::heightAt(float x, float z) const {
    float lx = x - OX, lz = z - OZ;
    float d = std::sqrt(lx * lx + lz * lz);
    float fall = clampf(1.0f - d / 420.0f, 0.0f, 1.0f);
    fall = fall * fall * (3 - 2 * fall); // smoothstep island edge
    float hills = fbmNoise(seed, lx * 0.008f, lz * 0.008f, 4);          // broad hills
    float detail = fbmNoise(seed ^ 0x9e3779b9u, lx * 0.045f, lz * 0.045f, 3); // surface detail
    float ridge = 1.0f - std::abs(2.0f * fbmNoise(seed ^ 0x51ed270bu, lx * 0.004f, lz * 0.004f, 3) - 1.0f);
    float h = (hills * 16.0f + ridge * ridge * 14.0f + detail * 1.6f) * fall - 2.2f;
    return h;
}
float Terrain::slopeAt(float x, float z) const {
    float e = 1.5f;
    float dx = heightAt(x + e, z) - heightAt(x - e, z);
    float dz = heightAt(x, z + e) - heightAt(x, z - e);
    return clampf(std::sqrt(dx * dx + dz * dz) / (2 * e), 0.0f, 1.5f);
}
void Terrain::biomeColor(float h, float slope, float out[3]) {
    // sand near water, grass low, rock steep/high, snow peaks
    float sand[3] = {0.76f, 0.68f, 0.45f}, grass[3] = {0.32f, 0.55f, 0.25f};
    float rock[3] = {0.45f, 0.43f, 0.42f}, snow[3] = {0.92f, 0.94f, 0.97f};
    float* c = grass;
    if (h < WATER_Y + 0.7f) c = sand;
    else if (h > 16.0f) c = snow;
    else if (slope > 0.55f || h > 11.0f) c = rock;
    out[0] = c[0]; out[1] = c[1]; out[2] = c[2];
}
std::vector<TerrainChunkInfo> Terrain::update(float px, float pz, int qualityTier, int budget,
                                              std::vector<int64_t>& dropped) {
    chunks.cfg = ChunkConfig::forQuality(qualityTier);
    int pcx = chunkCoord(px), pcz = chunkCoord(pz);
    std::vector<TerrainChunkInfo> todo;
    // mark wanted set
    std::unordered_map<int64_t, int> want; // key -> lodStep
    for (int cz = pcz - chunks.cfg.semiR; cz <= pcz + chunks.cfg.semiR; cz++)
        for (int cx = pcx - chunks.cfg.semiR; cx <= pcx + chunks.cfg.semiR; cx++) {
            ChunkTier t = chunks.tierAt(cx, cz, pcx, pcz);
            if (t == ChunkTier::UNLOADED) continue;
            want[chunkKey(cx, cz)] = (t == ChunkTier::SEMI) ? 8 : 2;
        }
    // permanent chunks are always wanted even far away
    // (ChunkManager::tierAt already returns PERMANENT for them, but they may
    // lie outside the semi ring; loaded_ keeps them once generated.)
    for (auto it = loaded_.begin(); it != loaded_.end();) {
        int cx = (int)(it->first >> 32) - 32768, cz = (int)(it->first & 0xffffffff) - 32768;
        if (!want.count(it->first) && !chunks.isPermanent(cx, cz)) {
            dropped.push_back(it->first); it = loaded_.erase(it);
        } else ++it;
    }
    for (auto& kv : want) {
        auto it = loaded_.find(kv.first);
        bool need = (it == loaded_.end()) || (it->second.lodStep != kv.second);
        if (!need) continue;
        if ((int)todo.size() >= budget) continue; // budget: rest next frames
        int cx = (int)(kv.first >> 32) - 32768, cz = (int)(kv.first & 0xffffffff) - 32768;
        loaded_[kv.first] = {kv.second};
        todo.push_back({cx, cz, chunks.tierAt(cx, cz, pcx, pcz), kv.second, true});
    }
    return todo;
}
void Terrain::buildChunkMesh(int cx, int cz, int lodStep, std::vector<float>& out) const {
    float x0 = cx * CHUNK_SIZE, z0 = cz * CHUNK_SIZE;
    int n = (int)(CHUNK_SIZE / lodStep);
    auto vert = [&](float x, float z) {
        float h = heightAt(x, z);
        float e = 1.5f;
        Vec3 nrm{-(heightAt(x + e, z) - heightAt(x - e, z)) / (2 * e), 1.0f,
                 -(heightAt(x, z + e) - heightAt(x, z - e)) / (2 * e)};
        nrm = nrm.normalized();
        float col[3]; biomeColor(h, slopeAt(x, z), col);
        out.push_back(x); out.push_back(h); out.push_back(z);
        out.push_back(nrm.x); out.push_back(nrm.y); out.push_back(nrm.z);
        out.push_back(x * 0.25f); out.push_back(z * 0.25f);
        out.push_back(col[0]); out.push_back(col[1]); out.push_back(col[2]); out.push_back(1.0f);
        out.push_back(0); out.push_back(0);            // emissive
        out.push_back(0); out.push_back(0); out.push_back(0); // emissive colour
        out.push_back(0);                              // material id
    };
    for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
        float xa = x0 + i * lodStep, xb = xa + lodStep;
        float za = z0 + j * lodStep, zb = za + lodStep;
        vert(xa, za); vert(xb, zb); vert(xb, za);
        vert(xa, za); vert(xa, zb); vert(xb, zb);
    }
}
void Terrain::scatterForChunk(int cx, int cz, std::vector<ScatterItem>& out) const {
    uint32_t cs = seed ^ (uint32_t)(cx * 374761393) ^ (uint32_t)(cz * 668265263);
    auto rnd = [&]() { cs = cs * 1664525u + 1013904223u; return (cs >> 8) / 16777216.0f; };
    int tries = 26;
    for (int i = 0; i < tries; i++) {
        float x = cx * CHUNK_SIZE + rnd() * CHUNK_SIZE;
        float z = cz * CHUNK_SIZE + rnd() * CHUNK_SIZE;
        float h = heightAt(x, z);
        if (h < WATER_Y + 0.4f || h > 15.0f) continue;
        float sl = slopeAt(x, z);
        float density = fbmNoise(seed ^ 0x1234abcu, x * 0.01f, z * 0.01f, 2);
        if (density < 0.45f) continue; // forest patches, not uniform sprinkle
        int kind = sl > 0.5f ? 1 : (rnd() < 0.65f ? 0 : 2);
        out.push_back({{x, h, z}, kind, 0.8f + rnd() * 0.7f});
    }
}
} // namespace nova
