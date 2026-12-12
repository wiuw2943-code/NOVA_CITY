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
// 0.9.9 block palette (1.12-inspired concepts, all-original colours/textures).
// Ids match Crafting.h item ids. 11 is 木棍 (item only, never a block).
enum BlockType : uint8_t { BLK_AIR = 0, BLK_GRASS = 1, BLK_DIRT = 2, BLK_STONE = 3, BLK_WOOD = 4, BLK_LEAVES = 5, BLK_SAND = 6, BLK_PLANK = 7, BLK_GLASS = 8, BLK_BRICK = 9, BLK_BEDROCK = 10,
    BLK_COBBLE = 12, BLK_GRAVEL = 13, BLK_SANDSTONE = 14, BLK_STONEBRICK = 15,
    BLK_WOOL = 16, BLK_WOOL_RED = 17, BLK_WOOL_BLUE = 18, BLK_WOOL_YELLOW = 19, BLK_WOOL_GREEN = 20,
    BLK_CONCRETE = 21, BLK_WATER = 22, BLK_TORCH = 23, BLK_LADDER = 24, BLK_FENCE = 25, BLK_DOOR = 26,
    BLK_COAL_ORE = 27, BLK_IRON_ORE = 28, BLK_GOLD_ORE = 29, BLK_DIAMOND_ORE = 30,
    BLK_TABLE = 31, BLK_FURNACE = 32, BLK_CHEST = 33, BLK_BED = 34, BLK_ENCHANT = 35, BLK_OBSIDIAN = 36, BLK_FLOWER = 37 };
// Non-solid blocks: no collision, not "ground" (water/flower/torch/ladder).
inline bool blockSolid(uint8_t t) { return t != BLK_AIR && t != BLK_WATER && t != BLK_FLOWER && t != BLK_TORCH && t != BLK_LADDER; }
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
    // 0.9.9 flat test world: bedrock/stone/dirt/grass layers (top at y=4),
    // so digging works and y=0 bedrock is the unbreakable dig limit.
    void generateFlat(int chunksX, int chunksZ);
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
