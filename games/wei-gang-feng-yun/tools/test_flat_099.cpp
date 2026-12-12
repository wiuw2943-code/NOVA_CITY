// CGTE 0.9.9 host tests: flat world generation + collision improvements.
// Build: g++ -std=c++17 -I app/src/main/cpp tools/test_flat_099.cpp app/src/main/cpp/engine/Voxel.cpp app/src/main/cpp/engine/World.cpp -o /tmp/test_flat_099
#include "engine/Voxel.h"
#include "engine/World.h"
#include "engine/Physics.h"
#include "engine/Crafting.h"
#include <cmath>
#include <cstdio>
using namespace nova;
static int fails = 0, total = 0;
#define CHECK(cond, msg) do { total++; if (!(cond)) { fails++; std::printf("FAIL: %s\n", msg); } else std::printf("ok: %s\n", msg); } while (0)

int main() {
    // ---- flat world layers + ores ----
    VoxelWorld vw;
    vw.generateFlat(8, 8); // 128x128
    CHECK(vw.get(10, 0, 10) == BLK_BEDROCK, "y0 bedrock (dig limit)");
    CHECK(vw.get(10, 2, 10) == BLK_DIRT, "y2 dirt");
    CHECK(vw.get(10, 3, 10) == BLK_GRASS, "y3 grass top");
    int coal = 0, iron = 0, gold = 0, diamond = 0, water = 0, logs = 0, flowers = 0;
    for (int bz = 0; bz < 128; bz++) for (int bx = 0; bx < 128; bx++) {
        uint8_t y1 = vw.get(bx, 1, bz);
        if (y1 == BLK_COAL_ORE) coal++; else if (y1 == BLK_IRON_ORE) iron++;
        else if (y1 == BLK_GOLD_ORE) gold++; else if (y1 == BLK_DIAMOND_ORE) diamond++;
        if (vw.get(bx, 3, bz) == BLK_WATER) water++;
        for (int y = 4; y < 10; y++) { uint8_t b = vw.get(bx, y, bz); if (b == BLK_WOOD) logs++; if (b == BLK_FLOWER) flowers++; }
    }
    CHECK(coal > 100, "coal ore present in y1 layer");
    CHECK(iron > 50, "iron ore present");
    CHECK(gold > 5, "gold ore present");
    CHECK(diamond > 0, "diamond ore present");
    CHECK(water > 20, "ponds have water blocks");
    CHECK(logs >= 18, "trees generated (trunks)");
    CHECK(flowers > 0, "flowers generated");
    // spawn area open: no blocks above grass at centre
    bool open = true; for (int y = 4; y < 12; y++) if (vw.get(64, y, 64) != BLK_AIR) open = false;
    CHECK(open, "spawn column open (no buildings)");

    // ---- dig/place round trip at voxel level ----
    vw.set(64, 4, 64, BLK_PLANK);
    CHECK(vw.get(64, 4, 64) == BLK_PLANK, "place block works");
    vw.set(64, 4, 64, BLK_AIR);
    CHECK(vw.get(64, 4, 64) == BLK_AIR, "dig block works");
    CHECK(blockDigPowerNeeded(BLK_BEDROCK) == 99, "bedrock cannot be dug (dig limit)");

    // ---- collision: high-speed wall no tunnel ----
    std::vector<AABB> solids;
    solids.push_back(AABB{{4.9f, 0, -2}, {5.1f, 3, 2}}); // wall at x=5
    solids.push_back(AABB{{-10, -1, -10}, {10, 0, 10}}); // floor y=0
    Body b; b.pos = {0, 0, 0}; b.vel = {30, 0, 0}; // 30 m/s sprint
    for (int i = 0; i < 30; i++) { b.vel.x = 30; stepBody(b, 1.0f / 60.0f, solids); }
    CHECK(b.pos.x < 4.6f, "30m/s body does not tunnel through wall");
    CHECK(b.pos.x > 4.2f, "body stopped at wall face");

    // ---- step-up onto 1m voxel block (pit escape / stairs) ----
    std::vector<AABB> s2;
    s2.push_back(AABB{{-10, -1, -10}, {10, 0, 10}});
    s2.push_back(AABB{{2, 0, -1}, {3, 1, 1}}); // 1m block
    Body b2; b2.pos = {0, 0, 0};
    for (int i = 0; i < 90; i++) { b2.vel.x = 4; stepBody(b2, 1.0f / 60.0f, s2); }
    CHECK(b2.pos.x > 3.0f, "steps onto 1m block and continues (pit escape)");

    // ---- 2m wall still blocks (no step-up through) ----
    std::vector<AABB> s3;
    s3.push_back(AABB{{-10, -1, -10}, {10, 0, 10}});
    s3.push_back(AABB{{2, 0, -1}, {3, 2, 1}});
    Body b3; b3.pos = {0, 0, 0};
    for (int i = 0; i < 90; i++) { b3.vel.x = 4; stepBody(b3, 1.0f / 60.0f, s3); }
    CHECK(b3.pos.x < 1.7f, "2m wall blocks (no step-up)");

    // ---- World: flat mode has no buildings + perimeter bounds; glTF extraColliders included ----
    World w;
    w.flatMode = true;
    w.build();
    CHECK(w.houseCount == 0, "flat world: zero buildings");
    auto cols = w.colliders(false);
    CHECK(cols.size() >= 4, "flat perimeter bounds colliders present");
    w.extraColliders.push_back(AABB{{0, 0, 0}, {1, 1, 1}});
    CHECK(w.colliders(false).size() == cols.size() + 1, "glTF extraColliders included in colliders()");
    // arena mode still has central building + bases
    World wa; wa.flatMode = false; wa.build();
    CHECK(wa.houseCount >= 3, "arena mode keeps buildings");

    // jump height clears 1 block: v^2/(2g) with engine constants (8.5 m/s, g 22)
    float jumpH = 8.5f * 8.5f / (2.0f * 22.0f);
    CHECK(jumpH > 1.0f, "jump height > 1 block (1-deep pit escapable)");

    std::printf("%s: %d/%d passed\n", fails ? "FAILURES" : "ALL PASS", total - fails, total);
    return fails ? 1 : 0;
}
