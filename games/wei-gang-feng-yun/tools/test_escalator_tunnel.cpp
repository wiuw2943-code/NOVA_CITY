// Host test for map-completion slices 3-4 geometry/physics contracts.
// Build: g++ -std=c++17 -I app/src/main/cpp/engine tools/test_escalator_tunnel.cpp -o /tmp/test_escalator_tunnel
// Replicates the exact AABB geometry World::buildHongKong() emits for the
// Peak escalator (slice 4) and the X=1200 tunnel hill (slice 3), then
// drives Physics.h stepBody through it: the escalator must be walkable
// up AND down (0.45m rises < STEP_H 1.02), the tunnel channel must pass
// a player and the Engine vehicle collision body (pos.y=0, half
// {1.0,0.6,1.6}) while its walls block both.
#include "Physics.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace nova;
static AABB boxAt(float cx, float cy, float cz, float sx, float sy, float sz) {
    return AABB::fromCenterHalf({cx, cy, cz}, {sx / 2, sy / 2, sz / 2});
}
int main() {
    int n = 0;
    // ---- Escalator (World.cpp slice 4 numbers) ----
    std::vector<AABB> esc;
    esc.push_back(boxAt(150, 3.5f, 1000, 420, 7, 336)); // Peak hill base (collider, south face Z=1168)
    for (int i = 0; i < 60; i++) {
        float top = 0.45f * (i + 1);
        esc.push_back(boxAt(140, top - 0.15f, 1232.7f - i * 2.57f, 3.2f, 0.3f, 2.7f));
    }
    esc.push_back(boxAt(140, 26.85f, 1077, 8, 0.3f, 8));       // top landing (top y=27)
    esc.push_back(boxAt(145.75f, 26.85f, 1077, 3.5f, 0.3f, 6)); // connector to Peak stairs
    // 1) Walk up: ground south of the hill -> landing at y=27
    { Body b; b.pos = {140, 0, 1245};
      bool reached = false;
      for (int f = 0; f < 60 * 45; f++) {
          b.vel.z = -5.0f; // walk north (input re-applied each frame, like Engine)
          stepBody(b, 1.0f / 60.0f, esc);
          if (b.pos.z <= 1082.0f && b.pos.y >= 26.5f) { reached = true; break; }
      }
      assert(reached); n++; }
    // 2) Walk down: landing -> ground south
    { Body b; b.pos = {140, 27, 1077};
      bool reached = false;
      for (int f = 0; f < 60 * 45; f++) {
          b.vel.z = 5.0f;
          stepBody(b, 1.0f / 60.0f, esc);
          if (b.pos.z >= 1235.0f && b.pos.y <= 0.5f) { reached = true; break; }
      }
      assert(reached); n++; }
    // 3) Connector step: landing (top 27) -> Peak stair tread at Z~1077
    //    (top 27.85) is a 0.85m step-up, within STEP_H
    { std::vector<AABB> s = esc;
      s.push_back(boxAt(150, 27.85f - 0.15f, 1077.5f, 5, 0.3f, 2.6f)); // existing stair tread i=29
      Body b; b.pos = {140, 27, 1077};
      bool reached = false;
      for (int f = 0; f < 60 * 10; f++) {
          b.vel.x = 4.0f; // walk east onto the stairs
          stepBody(b, 1.0f / 60.0f, s);
          if (b.pos.x >= 149.0f && b.pos.y >= 27.8f) { reached = true; break; }
      }
      assert(reached); n++; }
    // ---- Tunnel (World.cpp slice 3 numbers) ----
    std::vector<AABB> tun;
    tun.push_back(boxAt(1167, 9, 750, 54, 18, 100));   // west mass  X 1140..1194
    tun.push_back(boxAt(1233, 9, 750, 54, 18, 100));   // east mass  X 1206..1260
    tun.push_back(boxAt(1200, 11.5f, 750, 12, 13, 100)); // roof slab Y 5..18 (clear height 5m)
    // 4) Player walks through the channel south -> north
    { Body b; b.pos = {1200, 0, 820};
      bool through = false;
      for (int f = 0; f < 60 * 40; f++) {
          b.vel.z = -5.0f;
          stepBody(b, 1.0f / 60.0f, tun);
          if (b.pos.z <= 680.0f) { through = true; break; }
      }
      assert(through && b.pos.y <= 0.01f); n++; }
    // 5) Player inside the channel is blocked by the west wall (X=1194)
    { Body b; b.pos = {1200, 0, 750};
      for (int f = 0; f < 60 * 5; f++) { b.vel.x = -5.0f; stepBody(b, 1.0f / 60.0f, tun); }
      assert(b.pos.x > 1194.3f && b.pos.x < 1195.0f); n++; }
    // 6) Vehicle collision body (Engine: pos.y=0, half {1.0,0.6,1.6}) fits
    //    the channel centred, and overlaps the wall when offset into it
    { Body cb; cb.half = {1.0f, 0.6f, 1.6f}; cb.pos = {1200, 0, 750};
      assert(!bodyOverlaps(cb, tun));
      cb.pos = {1194.5f, 0, 750};
      assert(bodyOverlaps(cb, tun)); n++; }
    std::printf("test_escalator_tunnel: %d checks passed\n", n);
    return 0;
}
