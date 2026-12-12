// Host test for AmbientZone (HK slice 4: market/tram/pier zones + fade).
// Build: g++ -std=c++17 -I app/src/main/cpp -I app/src/main/cpp/engine tools/test_ambient_zone.cpp -o /tmp/test_ambient_zone
#include "AmbientZone.h"
#include <cassert>
#include <cstdio>
using namespace nova;
int main() {
    int n = 0;
    // Zone hits at known map spots.
    { assert(ambientZoneAt(-80, -556) == 1);   // TST market stalls
      assert(ambientZoneAt(0, -850) == 1);     // Mong Kok street
      assert(ambientZoneAt(100, 545) == 2);    // tram road
      assert(ambientZoneAt(-300, 496) == 3);   // island pier
      assert(ambientZoneAt(-300, -496) == 3);  // Kowloon pier
      assert(ambientZoneAt(0, -700) == 0);     // Nathan Rd mid: none
      assert(ambientZoneAt(0, 0) == 0); n++; } // harbour centre: none
    // Gains ordered, none = 0.
    { assert(ambientZoneGain(0) == 0.0f);
      assert(ambientZoneGain(1) > ambientZoneGain(2));
      assert(ambientZoneGain(3) > 0.0f); n++; }
    // Volume inside = full gain; fades outside; zero far away.
    { int z = -1; float v = ambientVolumeAt(-80, -556, z);
      assert(z == 1 && v > 0.85f);
      int z2 = -1; float v2 = ambientVolumeAt(-80, -520, z2); // 20m north of market rect
      assert(z2 == 1 && v2 > 0.0f && v2 < v);
      int z3 = -1; float v3 = ambientVolumeAt(0, -700, z3);
      assert(z3 == 0 && v3 == 0.0f); n++; }
    // Pier beats tram near the pier/tram overlap corner (x=-300, z=520).
    { int z = -1; ambientVolumeAt(-300, 520, z); assert(z == 3); n++; }
    // Rect distance: inside 0, outside euclidean.
    { assert(ambientRectDist(0, 0, -10, 10, -10, 10) == 0.0f);
      assert(ambientRectDist(13, 14, -10, 10, -10, 10) > 4.9f); n++; }
    std::printf("test_ambient_zone: %d checks passed\n", n);
    return 0;
}
