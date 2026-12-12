#pragma once
// CGTE engine module: voxel/block foundation (for Minecraft-like games).
//
// Implemented (0.9.6): per-chunk block grid (16x16 columns, 32 high),
// block types, get/set, face-culled mesh builder (only faces touching air
// are emitted, in the renderer's batch vertex format), DDA raycast for
// dig/place targeting, ground-height sampling for player physics.
// NOT implemented (honest stubs for future work): greedy meshing, per-block
// textures (flat colours for now), block physics (falling sand), fluids,
// lighting propagation, world save of edits (edits live in memory only).
// DORMANT by default: only the "方块测试" demo toggle activates it.
#include "Math.h"
#include <cstdint>
#include <vector>
#include <unordered_map>
namespace nova {
enum BlockType : uint8_t { BLK_AIR = 0, BLK_GRASS, BLK_DIRT, BLK_STONE, BLK_WOOD, BLK_LEAVES, BLK_SAND, BLK_PLANK, BLK_GLASS };
struct VoxelHit { bool hit{false}; int bx, by, bz; int nx, ny, nz; float dist{0}; };
class VoxelWorld {
public:
    static constexpr float OX = 20000.0f, OZ = 20000.0f; // demo area centre (far from HK + terrain demo)
    static constexpr int CX = 16, CZ = 16, CY = 64;      // chunk dims (blocks); 0.9.8 height 32->64 (max build 64m)
    static constexpr int RAD = 2;                        // demo world = (2*RAD+1)^2 chunks
    void generate(); // flat ground + hill + trees, deterministic
    // 0.9.8 arena building: configurable origin + empty world (blocks placed
    // by the player). Max build height = CY = 64 blocks = 64 metres.
    void setOrigin(float ox, float oz) { ox_ = ox; oz_ = oz; }
    float originX() const { return ox_; } float originZ() const { return oz_; }
    void generateEmpty(int chunksX, int chunksZ);
    bool generated() const { return generated_; }
    uint8_t get(int bx, int by, int bz) const;           // block coords, origin at demo centre chunk corner
    void set(int bx, int by, int bz, uint8_t t);
    // World-space helpers (world = OX + bx etc., block size 1m, y up from 0)
    float groundHeightAt(float wx, float wz) const;      // top solid block top, or 0
    VoxelHit raycast(Vec3 origin, Vec3 dir, float maxDist) const; // DDA voxel traversal
    void buildMesh(std::vector<float>& out) const;       // face-culled, batch vertex format
    int version() const { return version_; }             // bumps on every edit (mesh rebuild signal)
    static void blockColor(uint8_t t, int face, float out[3]); // face: 0 top,1 side,2 bottom
private:
    struct Chunk { uint8_t b[CX * CY * CZ]{}; };
    std::unordered_map<int64_t, Chunk> chunks_;
    bool generated_{false};
    int version_{0};
    float ox_{OX}, oz_{OZ};
    static int64_t key(int cx, int cz) { return ((int64_t)(cx + 32768) << 32) | (uint32_t)(cz + 32768); }
};
} // namespace nova
