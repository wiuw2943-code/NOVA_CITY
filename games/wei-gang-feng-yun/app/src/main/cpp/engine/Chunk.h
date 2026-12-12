#pragma once
// CGTE engine module: chunk system with Minecraft-style activity tiers.
//
// The world is divided into 64m x 64m chunks. Every chunk has a tick tier
// relative to the player (user requirement: "你走了之后那个区块就已经不动了，
// 然后你回来之后又重新启动" — leave = chunk stops, return = chunk restarts):
//   PERMANENT （永久刷新）: always ticks, even when the player is far away.
//     Small explicit set (spawn chunk, shop/safehouse chunks, or any chunk a
//     game marks keep-active). Configure via keepActive().
//   ACTIVE: full tick every frame (ring around the player).
//   SEMI （半刷新）: loaded + rendered, but entity/physics ticking is throttled
//     (every 4th frame with 4x dt). Ring between active and unload radius.
//   UNLOADED: not ticked, not drawn. State is preserved in place (props /
//     vehicles keep their positions); when the player returns the chunk
//     re-activates and ticking resumes automatically.
// The player's own chunk is always ACTIVE (or PERMANENT if marked).
// Radii are in chunks (Chebyshev distance) and scale with quality tier.
// Pure logic, no GL/Android deps -> host-testable (test_096).
#include "Math.h"
#include <cstdint>
#include <unordered_set>
namespace nova {
inline constexpr float CHUNK_SIZE = 64.0f;
inline int chunkCoord(float w) { return (int)std::floor(w / CHUNK_SIZE); }
inline int64_t chunkKey(int cx, int cz) { return ((int64_t)(cx + 32768) << 32) | (uint32_t)(cz + 32768); }
// Load/render priority score (smaller = earlier): near chunks first, plus a
// movement-direction bonus so chunks ahead of the player load before chunks
// at the same distance behind. Static player (speed ~0) degenerates to pure
// Chebyshev distance. Pure logic, host-tested (test_frustum_priority).
inline float chunkPriority(int cx, int cz, int pcx, int pcz, float vx, float vz) {
    float d = (float)std::max(std::abs(cx - pcx), std::abs(cz - pcz));
    float sp = std::sqrt(vx * vx + vz * vz);
    if (sp < 0.1f) return d;
    float dx = (float)(cx - pcx), dz = (float)(cz - pcz);
    float len = std::sqrt(dx * dx + dz * dz);
    if (len < 0.5f) return d;
    float dotv = (dx * vx + dz * vz) / (len * sp); // -1 behind .. +1 ahead
    return d - dotv * 1.0f;
}
enum class ChunkTier { PERMANENT, ACTIVE, SEMI, UNLOADED };
struct ChunkConfig {
    int activeR{3}; // chunks, full tick
    int semiR{5};   // chunks, throttled tick; beyond = unloaded
    static ChunkConfig forQuality(int tier) { // 0 smooth, 1 balanced, 2 hd
        if (tier <= 0) return {2, 3};
        if (tier >= 2) return {4, 6};
        return {3, 5};
    }
};
class ChunkManager {
public:
    ChunkConfig cfg;
    void keepActive(int cx, int cz) { keep_.insert(chunkKey(cx, cz)); }   // mark PERMANENT
    void keepActiveAt(float x, float z) { keepActive(chunkCoord(x), chunkCoord(z)); }
    bool isPermanent(int cx, int cz) const { return keep_.count(chunkKey(cx, cz)) > 0; }
    ChunkTier tierAt(int cx, int cz, int pcx, int pcz) const {
        if (isPermanent(cx, cz)) return ChunkTier::PERMANENT;
        int d = std::max(std::abs(cx - pcx), std::abs(cz - pcz));
        if (d <= cfg.activeR) return ChunkTier::ACTIVE;
        if (d <= cfg.semiR) return ChunkTier::SEMI;
        return ChunkTier::UNLOADED;
    }
    ChunkTier tierAtPos(float x, float z, float px, float pz) const {
        return tierAt(chunkCoord(x), chunkCoord(z), chunkCoord(px), chunkCoord(pz));
    }
    // SEMI chunks tick every 4th frame; UNLOADED never. frame = monotonic tick counter.
    static bool shouldTick(ChunkTier t, int frame) {
        switch (t) {
            case ChunkTier::PERMANENT: case ChunkTier::ACTIVE: return true;
            case ChunkTier::SEMI: return (frame & 3) == 0;
            default: return false;
        }
    }
    static float tickDt(ChunkTier t, float dt) { return t == ChunkTier::SEMI ? dt * 4.0f : dt; }
    size_t permanentCount() const { return keep_.size(); }
private:
    std::unordered_set<int64_t> keep_;
};
} // namespace nova
