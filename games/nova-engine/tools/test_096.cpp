// Host tests for 0.9.6 CGTE engine modules: noise determinism, terrain
// height sampling + chunk streaming, chunk ticking tiers (active->semi->
// unloaded transitions, prop freeze/resume, permanent keeps ticking),
// voxel set/get + raycast + mesh. Run:
// g++ -std=c++17 -I app/src/main/cpp/engine tools/test_096.cpp \
//   app/src/main/cpp/engine/Terrain.cpp app/src/main/cpp/engine/Voxel.cpp -o /tmp/test_096 && /tmp/test_096
#include "Noise.h"
#include "Chunk.h"
#include "Terrain.h"
#include "Voxel.h"
#include <cstdio>
#include <cmath>
using namespace nova;
static int fails = 0;
#define CHECK(cond, msg) do { if (cond) printf("PASS %s\n", msg); else { printf("FAIL %s\n", msg); fails++; } } while (0)

int main() {
    // --- noise determinism ---
    float a = fbmNoise(12345, 3.7f, -9.2f, 4), b = fbmNoise(12345, 3.7f, -9.2f, 4);
    CHECK(a == b, "noise: same seed+coords -> identical value");
    float c = fbmNoise(999, 3.7f, -9.2f, 4);
    CHECK(std::abs(a - c) > 1e-4f, "noise: different seed -> different value");
    bool inRange = true;
    for (int i = 0; i < 200; i++) { float v = fbmNoise(7, i * 0.37f, i * -0.61f, 4); if (v < 0 || v >= 1.0f) inRange = false; }
    CHECK(inRange, "noise: fbm output in [0,1)");

    // --- terrain height sampling ---
    Terrain ter;
    float h1 = ter.heightAt(Terrain::OX, Terrain::OZ), h2 = ter.heightAt(Terrain::OX, Terrain::OZ);
    CHECK(h1 == h2, "terrain: heightAt deterministic");
    CHECK(h1 > Terrain::WATER_Y, "terrain: island centre above water");
    float hFar = ter.heightAt(Terrain::OX + 900, Terrain::OZ);
    CHECK(hFar < Terrain::WATER_Y, "terrain: far from island is under water (falloff)");
    float sl = ter.slopeAt(Terrain::OX + 50, Terrain::OZ + 30);
    CHECK(sl >= 0 && sl <= 1.5f, "terrain: slope in range");
    // continuity: nearby samples differ smoothly (no cliff steps in analytic height)
    float maxJump = 0;
    for (int i = 0; i < 50; i++) {
        float x = Terrain::OX - 100 + i * 4.0f;
        maxJump = std::max(maxJump, std::abs(ter.heightAt(x + 1, Terrain::OZ) - ter.heightAt(x, Terrain::OZ)));
    }
    CHECK(maxJump < 1.5f, "terrain: height continuous (1m step < 1.5m)");

    // --- terrain chunk streaming + budget ---
    std::vector<int64_t> dropped;
    auto todo = ter.update(Terrain::OX, Terrain::OZ, 1, 2, dropped);
    CHECK((int)todo.size() <= 2, "terrain: per-frame build budget respected");
    for (int i = 0; i < 40; i++) ter.update(Terrain::OX, Terrain::OZ, 1, 4, dropped);
    int expect = (2 * 5 + 1) * (2 * 5 + 1); // semiR=5 balanced -> 11x11
    CHECK((int)ter.loadedCount() == expect, "terrain: full semi ring loaded after enough frames");
    dropped.clear();
    ter.update(Terrain::OX + 2000, Terrain::OZ, 1, 4, dropped);
    CHECK(!dropped.empty(), "terrain: chunks dropped after player teleports away");
    // chunk mesh sanity
    std::vector<float> mesh;
    ter.buildChunkMesh(chunkCoord(Terrain::OX), chunkCoord(Terrain::OZ), 2, mesh);
    CHECK(mesh.size() % 18 == 0 && mesh.size() > 0, "terrain: chunk mesh vertex format (18 floats/vert)");
    std::vector<float> meshCoarse;
    ter.buildChunkMesh(chunkCoord(Terrain::OX), chunkCoord(Terrain::OZ), 8, meshCoarse);
    CHECK(meshCoarse.size() < mesh.size(), "terrain: semi LOD mesh smaller than active LOD");

    // --- chunk tiers: transitions + prop freeze/resume + permanent ---
    ChunkManager cm; cm.cfg = ChunkConfig::forQuality(1); // active 3, semi 5
    cm.keepActive(100, 100); // permanent chunk far away
    CHECK(cm.tierAt(100, 100, 0, 0) == ChunkTier::PERMANENT, "chunks: permanent chunk tier far from player");
    CHECK(cm.tierAt(1, 0, 0, 0) == ChunkTier::ACTIVE, "chunks: near chunk ACTIVE");
    CHECK(cm.tierAt(4, 0, 0, 0) == ChunkTier::SEMI, "chunks: mid chunk SEMI");
    CHECK(cm.tierAt(9, 0, 0, 0) == ChunkTier::UNLOADED, "chunks: far chunk UNLOADED");
    // simulate a dynamic prop in chunk (0,0): integrates only when its chunk ticks
    float propX = 0; const float vel = 2.0f, dt = 1.0f / 60;
    auto simFrames = [&](int pcx, int pcz, int frames) {
        for (int f = 0; f < frames; f++) {
            ChunkTier t = cm.tierAt(0, 0, pcx, pcz);
            if (ChunkManager::shouldTick(t, f)) propX += vel * ChunkManager::tickDt(t, dt);
        }
    };
    simFrames(0, 0, 60);
    float afterActive = propX;
    CHECK(afterActive > 1.9f && afterActive < 2.1f, "chunks: prop integrates at full rate in ACTIVE chunk");
    simFrames(20, 0, 120); // player far away -> chunk (0,0) UNLOADED
    CHECK(propX == afterActive, "chunks: prop frozen while player away (UNLOADED)");
    simFrames(0, 0, 60);   // player returns -> chunk restarts
    CHECK(propX > afterActive + 1.9f, "chunks: prop resumes when player returns");
    // semi: 120 frames at every-4th-frame * 4dt == same distance as 120 active frames
    float semiX = 0;
    for (int f = 0; f < 120; f++) { ChunkTier t = cm.tierAt(4, 0, 0, 0); if (ChunkManager::shouldTick(t, f)) semiX += vel * ChunkManager::tickDt(t, dt); }
    CHECK(std::abs(semiX - vel * 2.0f) < 0.05f, "chunks: SEMI throttled tick keeps correct total motion");
    // permanent: ticks every frame even with player at origin
    float permX = 0;
    for (int f = 0; f < 60; f++) { ChunkTier t = cm.tierAt(100, 100, 0, 0); if (ChunkManager::shouldTick(t, f)) permX += vel * ChunkManager::tickDt(t, dt); }
    CHECK(permX > 1.9f, "chunks: PERMANENT chunk keeps ticking while player far");

    // --- voxel ---
    VoxelWorld vox; vox.generate();
    CHECK(vox.get(10, 3, 10) == BLK_GRASS, "voxel: generated ground top is grass");
    CHECK(vox.get(10, 10, 10) == BLK_AIR, "voxel: air above ground");
    vox.set(10, 4, 10, BLK_PLANK);
    CHECK(vox.get(10, 4, 10) == BLK_PLANK, "voxel: set/get roundtrip");
    vox.set(10, 4, 10, BLK_AIR);
    CHECK(vox.get(10, 4, 10) == BLK_AIR, "voxel: dig (set air)");
    float gh = vox.groundHeightAt(VoxelWorld::OX + 10.5f, VoxelWorld::OZ + 10.5f);
    CHECK(gh == 4.0f, "voxel: ground height sampling = top block + 1");
    // raycast straight down onto ground
    VoxelHit h = vox.raycast({VoxelWorld::OX + 10.5f, 10, VoxelWorld::OZ + 10.5f}, {0, -1, 0}, 20);
    CHECK(h.hit && h.by == 3 && h.ny == 1, "voxel: raycast down hits ground top face");
    // raycast horizontal misses in open air
    VoxelHit hMiss = vox.raycast({VoxelWorld::OX + 10.5f, 12, VoxelWorld::OZ + 10.5f}, {1, 0, 0}, 6);
    CHECK(!hMiss.hit, "voxel: raycast in air misses");
    // place via hit normal (dig/place flow used by Engine demo)
    if (h.hit) vox.set(h.bx + h.nx, h.by + h.ny, h.bz + h.nz, BLK_PLANK);
    CHECK(vox.get(10, 4, 10) == BLK_PLANK, "voxel: place on hit face");
    std::vector<float> vm; vox.buildMesh(vm);
    CHECK(vm.size() % 18 == 0 && vm.size() > 0, "voxel: face-culled mesh built (18 floats/vert)");

    printf(fails ? "\n%d FAILURES\n" : "\nALL PASS\n", fails);
    return fails ? 1 : 0;
}
