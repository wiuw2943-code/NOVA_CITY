// Host test for InteriorRule (HK slice 3: house types, load cap, room visibility).
// Build: g++ -std=c++17 -I app/src/main/cpp -I app/src/main/cpp/engine tools/test_interior.cpp -o /tmp/test_interior
#include "InteriorRule.h"
#include <cassert>
#include <cstdio>
using namespace nova;
int main() {
    int n = 0;
    // Hash deterministic + neighbours differ.
    { assert(interiorPosHash(10, -20) == interiorPosHash(10, -20));
      assert(interiorPosHash(10, -20) != interiorPosHash(11, -20)); n++; }
    // Public housing (style 7) always normal flats.
    { for (int i = 0; i < 20; i++) assert(interiorHouseType(i * 37.0f, -1040, 7) == 1); n++; }
    // Tong-lau (style 6) skews subdivided over a street of houses.
    { int sub = 0; for (int i = 0; i < 60; i++) if (interiorHouseType(i * 17.0f, -700, 6) == 0) sub++;
      assert(sub > 25); n++; }
    // Other styles produce both types.
    { bool seen0 = false, seen1 = false;
      for (int i = 0; i < 40; i++) { int t = interiorHouseType(i * 13.0f, 600, 2); if (t == 0) seen0 = true; else seen1 = true; }
      assert(seen0 && seen1); n++; }
    // Room counts: subdivided has more (smaller) rooms than normal.
    { assert(interiorRoomCount(0) > interiorRoomCount(1)); n++; }
    // Stairs: 10 steps of 0.32 reach the 3.2m floor.
    { assert(interiorStairSteps() == 10);
      assert(interiorStairSteps() * INTERIOR_STAIR_RISE >= INTERIOR_FLOOR_Y - 1e-4f); n++; }
    // Distance cap boundary inclusive.
    { assert(interiorShouldLoad(0)); assert(interiorShouldLoad(INTERIOR_LOAD_DIST));
      assert(!interiorShouldLoad(INTERIOR_LOAD_DIST + 0.1f)); n++; }
    // Room visibility: inside always; far never; open door yes; closed door only close.
    { assert(interiorRoomVisible(500, true, 0));
      assert(!interiorRoomVisible(500, false, 1));
      assert(interiorRoomVisible(50, false, 1));
      assert(interiorRoomVisible(50, false, 0.3f));
      assert(!interiorRoomVisible(50, false, 0));
      assert(interiorRoomVisible(10, false, 0));
      assert(!interiorRoomVisible(50, false, 0.25f)); n++; }
    // Box budget bounded (Kirin 985 guard): subdivided costs more but stays small.
    { assert(interiorBoxBudget(0) > interiorBoxBudget(1));
      assert(interiorBoxBudget(0) <= 30); n++; }
    std::printf("test_interior: %d checks passed\n", n);
    return 0;
}
