// Host tests: Frustum culling (Math.h) + chunkPriority (Chunk.h).
// Sight-driven rendering 2026-12-05. Build:
//   g++ -std=c++17 -Wall -Wextra -I app/src/main/cpp -I app/src/main/cpp/engine tools/test_frustum_priority.cpp -o /tmp/test_fp && /tmp/test_fp
#include "engine/Math.h"
#include "engine/Chunk.h"
#include <cstdio>
using namespace nova;
static int pass = 0, fail = 0;
#define CHECK(cond, name) do { if (cond) { pass++; } else { fail++; printf("FAIL: %s\n", name); } } while (0)
int main() {
    // Camera at origin looking down -Z (lookAt center -Z), fov 60deg, aspect 2, near 0.5 far 900.
    Mat4 vp = Mat4::perspective(1.047f, 2.0f, 0.5f, 900.0f) * lookAt({0,0,0}, {0,0,-1}, {0,1,0});
    Frustum fr = Frustum::fromVP(vp);
    CHECK(fr.sphereVisible({0,0,-10}, 1.0f), "sphere in front visible");
    CHECK(!fr.sphereVisible({0,0,10}, 1.0f), "sphere behind culled");
    CHECK(!fr.sphereVisible({100,0,-10}, 1.0f), "sphere far right culled");
    CHECK(!fr.sphereVisible({0,100,-10}, 1.0f), "sphere far above culled");
    CHECK(fr.sphereVisible({0,0,-10}, 50.0f), "large sphere overlapping frustum visible");
    CHECK(!fr.sphereVisible({0,0,-2000}, 10.0f), "sphere beyond far culled");
    AABB inBox = AABB::fromCenterHalf({0,0,-20}, {2,2,2});
    AABB outBox = AABB::fromCenterHalf({0,0,20}, {2,2,2});
    AABB edgeBox = AABB::fromCenterHalf({15,0,-20}, {8,2,2}); // partially in
    CHECK(fr.aabbVisible(inBox), "aabb in front visible");
    CHECK(!fr.aabbVisible(outBox), "aabb behind culled");
    CHECK(fr.aabbVisible(edgeBox), "aabb partially in visible");

    // chunkPriority: player chunk (0,0)
    CHECK(chunkPriority(1,0,0,0,0,0) < chunkPriority(3,0,0,0,0,0), "near before far (static)");
    CHECK(chunkPriority(2,0,0,0,0,0) == 2.0f, "static degenerates to distance");
    // moving +X: chunk ahead (+X) beats same-distance chunk behind (-X)
    CHECK(chunkPriority(2,0,0,0,5,0) < chunkPriority(-2,0,0,0,5,0), "ahead beats behind same dist");
    // side chunk neutral between ahead and behind
    float ahead = chunkPriority(2,0,0,0,5,0), side = chunkPriority(0,2,0,0,5,0), behind = chunkPriority(-2,0,0,0,5,0);
    CHECK(ahead < side && side < behind, "side neutral");
    // reverse direction flips order
    CHECK(chunkPriority(-2,0,0,0,-5,0) < chunkPriority(2,0,0,0,-5,0), "reverse flips order");
    // own chunk always first
    CHECK(chunkPriority(0,0,0,0,5,0) == 0.0f, "own chunk first");
    // slow drift below threshold = pure distance
    CHECK(chunkPriority(2,0,0,0,0.05f,0) == 2.0f, "slow = pure distance");

    printf("%d passed, %d failed\n", pass, fail);
    return fail ? 1 : 0;
}
