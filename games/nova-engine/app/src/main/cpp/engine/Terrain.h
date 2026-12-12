#pragma once
// CGTE engine module: procedural terrain generation （土地生成算法）.
//
// Seeded fractal-noise heightmap island: deterministic per seed (same seed
// = same island everywhere, host-tested). Height is an analytic function
// heightAt(x,z) so physics/vehicles can sample ground height anywhere
// without a mesh. Rendering meshes are built per 64m chunk (see Chunk.h):
// ACTIVE chunks get a 2m-step mesh, SEMI chunks an 8m-step coarse mesh,
// UNLOADED chunks have no mesh. Chunk generation is budgeted per frame
// (update() returns at most `budget` chunks to (re)build) to avoid hitches.
// Biome colouring by height + slope: sand / grass / rock / snow.
// DORMANT by default: nothing here runs unless a game enables it (the
// 0.9.6 "程序地形测试" demo toggle). Zero cost in the HK game.
#include "Math.h"
#include "Chunk.h"
#include <vector>
#include <unordered_map>
namespace nova {
struct ScatterItem { Vec3 pos; int kind{0}; float scale{1}; }; // 0 tree, 1 rock, 2 bush
struct TerrainChunkInfo { int cx, cz; ChunkTier tier; int lodStep; bool needsBuild; };
class Terrain {
public:
    static constexpr float OX = 10000.0f, OZ = 10000.0f; // demo island centre (far from HK map)
    static constexpr float WATER_Y = 0.6f;
    uint32_t seed{20261121u};
    ChunkManager chunks;
    // Analytic height (metres). Island falloff: full height near centre,
    // sinking below water at radius ~420m.
    float heightAt(float x, float z) const;
    float slopeAt(float x, float z) const; // 0 flat .. ~1 steep (finite difference)
    // Streaming: recompute tiers around the player; returns chunks whose
    // mesh must be (re)built this frame (<= budget) and fills dropped with
    // chunk keys that left the semi radius (meshes can be freed).
    std::vector<TerrainChunkInfo> update(float px, float pz, int qualityTier, int budget,
                                         std::vector<int64_t>& dropped);
    bool chunkLoaded(int cx, int cz) const { return loaded_.count(chunkKey(cx, cz)) > 0; }
    size_t loadedCount() const { return loaded_.size(); }
    // Build one chunk mesh in the renderer's batch vertex format
    // (18 floats/vert: pos3 norm3 uv2 tint4 emissive2 emcolor3 mat1).
    void buildChunkMesh(int cx, int cz, int lodStep, std::vector<float>& out) const;
    // Deterministic scatter (trees/rocks/bushes) for a chunk.
    void scatterForChunk(int cx, int cz, std::vector<ScatterItem>& out) const;
    static void biomeColor(float h, float slope, float out[3]);
private:
    struct Loaded { int lodStep; };
    std::unordered_map<int64_t, Loaded> loaded_;
};
} // namespace nova
