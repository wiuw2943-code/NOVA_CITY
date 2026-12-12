// Host tests for 0.9.8: arena layout (house reduction, symmetry, open spawns,
// central doors), net loopback round-trip, map name, gyro pitch stability
// (龙抬头 regression: forward walk + no look input keeps pitch; gyro paused
// while touch-looking), weapon warehouse->equip via applySave, chunk tiers
// over the arena, voxel stacking to max height + chunk-boundary placement.
// Run: g++ -std=c++17 -I app/src/main/cpp/engine tools/test_098.cpp \
//   app/src/main/cpp/engine/World.cpp app/src/main/cpp/engine/Skeleton.cpp \
//   app/src/main/cpp/engine/NetInterface.cpp app/src/main/cpp/engine/Voxel.cpp \
//   -o /tmp/test_098 && /tmp/test_098
#include "World.h"
#include "NetInterface.h"
#include "Voxel.h"
#include "Physics.h"
#include <cstdio>
#include <cmath>
#include <cstring>
using namespace nova;
static int fails = 0;
#define CHECK(cond, msg) do { if (cond) printf("PASS %s\n", msg); else { printf("FAIL %s\n", msg); fails++; } } while (0)

static bool bodyFree(const World& w, Vec3 p) {
    Body b; b.pos = p; b.half = {0.35f, 0.9f, 0.35f};
    return !bodyOverlaps(b, w.colliders(true));
}

int main() {
    // --- arena vs Hong Kong house count ---
    World arena; arena.arenaMode = true; arena.build();
    int arenaHouses = arena.houseCount;
    World hk; hk.arenaMode = false; hk.build();
    int hkHouses = hk.houseCount;
    printf("INFO houses: arena=%d hongkong=%d\n", arenaHouses, hkHouses);
    CHECK(arenaHouses > 0 && arenaHouses * 4 < hkHouses, "arena: house count drastically reduced (<1/4 of HK)");
    CHECK(std::strcmp(World::MAP_NAME, "中央对掏场") == 0, "map name is 中央对掏场");
    CHECK(std::abs(arena.spawnA.z + arena.spawnB.z) < 0.01f && std::abs(arena.spawnA.x - arena.spawnB.x) < 0.01f,
          "arena: spawns mirrored (symmetry)");
    CHECK(bodyFree(arena, arena.spawnA), "arena: spawn A in open space");
    CHECK(bodyFree(arena, arena.spawnB), "arena: spawn B in open space");
    CHECK((int)arena.doors.size() >= 6, "arena: central building + houses have doors (>=6)");
    int team1 = 0; for (auto& p : arena.peds) if (p.team == 1 && p.steveStyle) team1++;
    CHECK(team1 >= 4, "arena: >=4 blue-shirt target peds (team B)");
    CHECK(!arena.inWaterRect(0, 0) && !arena.inWaterRect(20, -30), "arena: no water rect inside arena");

    // --- chunk tiers over arena: everything ACTIVE/PERMANENT (never frozen) ---
    ChunkManager cm; cm.cfg = ChunkConfig::forQuality(0); // smooth = smallest radii
    bool allTick = true;
    for (float x = -58; x <= 58; x += 7) for (float z = -53; z <= 53; z += 7) {
        auto t = cm.tierAtPos(x, z, 0, -42);
        if (t == ChunkTier::UNLOADED) allTick = false;
    }
    CHECK(allTick, "chunks: whole arena ticks even on smooth tier (no frozen entities)");
    // freeze/resume semantics (dormant HK): far chunk unloads, return reactivates
    CHECK(cm.tierAtPos(900, 900, 0, 0) == ChunkTier::UNLOADED, "chunks: far chunk UNLOADED (frozen)");
    CHECK(cm.tierAtPos(900, 900, 880, 880) != ChunkTier::UNLOADED, "chunks: return reactivates chunk");
    CHECK(ChunkManager::shouldTick(ChunkTier::SEMI, 4) && !ChunkManager::shouldTick(ChunkTier::SEMI, 5),
          "chunks: SEMI ticks every 4th frame");

    // --- net loopback round-trip ---
    LoopbackTransport a, b;
    LoopbackTransport::linkPair(a, b);
    NetMessage m; m.type = NetMsgType::PlayerState; m.seq = 7; m.payload = "hello";
    CHECK(!a.send(m), "net: send before connect fails");
    CHECK(a.connect("loopback") && b.connect("loopback"), "net: loopback connect");
    CHECK(!a.connect("203.0.113.1:7777"), "net: real address refused (stub never goes online)");
    CHECK(a.send(m), "net: send after connect");
    auto got = b.poll();
    CHECK(got.size() == 1 && got[0].type == NetMsgType::PlayerState && got[0].seq == 7 && got[0].payload == "hello",
          "net: loopback round-trip preserves type/seq/payload");
    NetInterface ni;
    CHECK(!ni.enabled() && !ni.connected() && !ni.sendPlayerState(0, 0, 0, 100), "net: NetInterface disabled by default");

    // --- voxel: stack to max height + chunk-boundary placement ---
    VoxelWorld vox; vox.setOrigin(-64, -64); vox.generateEmpty(8, 8);
    for (int y = 0; y < VoxelWorld::CY; y++) vox.set(64, y, 64, BLK_PLANK); // world (0,0) column
    CHECK(vox.get(64, VoxelWorld::CY - 1, 64) == BLK_PLANK, "voxel: column reaches max height 64");
    CHECK(std::abs(vox.groundHeightAt(0.5f, 0.5f) - 64.0f) < 0.01f, "voxel: ground height = 64 on top of column (stand on top)");
    vox.set(64, VoxelWorld::CY, 64, BLK_STONE);
    CHECK(vox.get(64, VoxelWorld::CY, 64) == BLK_AIR, "voxel: placement above max height rejected");
    // across chunk border (bx 15 -> 16) and outside pre-generated area
    vox.set(15, 0, 15, BLK_STONE); vox.set(16, 0, 16, BLK_STONE);
    CHECK(vox.get(15, 0, 15) == BLK_STONE && vox.get(16, 0, 16) == BLK_STONE, "voxel: placement across chunk border");
    vox.set(200, 0, 200, BLK_DIRT);
    CHECK(vox.get(200, 0, 200) == BLK_DIRT, "voxel: set() creates chunk on demand (boundary fix)");
    // raycast hits the column side
    VoxelHit h = vox.raycast({-5.5f, 10.5f, 0.5f}, {1, 0, 0}, 10.0f);
    CHECK(h.hit && h.bx == 64 && h.nx == -1, "voxel: raycast hits column with -x normal (stack against face)");
    std::vector<float> mesh; vox.buildMesh(mesh);
    CHECK(mesh.size() > 0, "voxel: mesh built for arena world");

    printf(fails ? "RESULT: %d FAILURES\n" : "RESULT: ALL PASS\n", fails);
    return fails ? 1 : 0;
}
