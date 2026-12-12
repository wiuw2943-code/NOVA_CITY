// Host test for LaneRule (HK slice 2: left-hand traffic + taxi zones).
// Build: g++ -std=c++17 -I app/src/main/cpp -I app/src/main/cpp/engine tools/test_traffic_lane.cpp -o /tmp/test_traffic_lane
#include "LaneRule.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace nova;
static bool near(float a, float b, float eps = 1e-4f) { return std::abs(a - b) < eps; }
int main() {
    int n = 0;
    const float PI = 3.14159265f;
    // Straight southbound (yaw=0, fwd +Z): left is +X (east). Lane centre east of road centre.
    { Vec3 t = laneTarget(0, -700, 0); assert(near(t.x, LANE_HALF) && near(t.z, -700)); n++; }
    // Straight northbound (yaw=pi, fwd -Z): left is -X (west).
    { Vec3 t = laneTarget(0, -700, PI); assert(near(t.x, -LANE_HALF) && near(t.z, -700)); n++; }
    // Straight eastbound (yaw=pi/2, fwd +X): left is -Z (north).
    { Vec3 t = laneTarget(100, 545, PI / 2); assert(near(t.x, 100) && near(t.z, 545 - LANE_HALF)); n++; }
    // Straight westbound (yaw=-pi/2, fwd -X): left is +Z (south).
    { Vec3 t = laneTarget(100, 545, -PI / 2); assert(near(t.x, 100) && near(t.z, 545 + LANE_HALF)); n++; }
    // Bidirectional lanes do not overlap: centres 2*LANE_HALF apart > sedan width 1.84 + margin.
    { Vec3 a = laneTarget(0, 0, 0), b = laneTarget(0, 0, PI);
      float d = std::sqrt((a.x-b.x)*(a.x-b.x) + (a.z-b.z)*(a.z-b.z));
      assert(near(d, 2 * LANE_HALF) && d > 1.84f + 0.5f); n++; }
    // Legal-side predicate: lane centre is legal, mirror point is not.
    { Vec3 t = laneTarget(0, -700, 0);
      assert(laneIsLegalSide(t.x, t.z, 0, -700, 0));
      assert(!laneIsLegalSide(-t.x, t.z, 0, -700, 0)); n++; }
    // Correction drives a centred vehicle onto its lane, zero once centred.
    { assert(near(laneCorrection(0, -700, 0, -700, 0), LANE_HALF));
      Vec3 t = laneTarget(0, -700, 0);
      assert(near(laneCorrection(t.x, t.z, 0, -700, 0), 0.0f)); n++; }
    // After a 90-degree turn the (re-centred) lane is still on the legal side.
    { float y0 = 0; // southbound on Nathan Rd
      float yL = laneTurnYaw(y0, true);  // turn left -> eastbound
      Vec3 t = laneTarget(0, -850, yL);
      assert(laneIsLegalSide(t.x, t.z, 0, -850, yL));
      float yR = laneTurnYaw(y0, false); // turn right -> westbound
      Vec3 t2 = laneTarget(0, -850, yR);
      assert(laneIsLegalSide(t2.x, t2.z, 0, -850, yR)); n++; }
    // U-turn (boundary flip yaw+=pi) swaps lane side automatically: old lane
    // becomes illegal for the new heading, new target is the opposite lane.
    { Vec3 oldT = laneTarget(0, 0, 0);
      assert(!laneIsLegalSide(oldT.x, oldT.z, 0, 0, PI));
      Vec3 newT = laneTarget(0, 0, PI);
      assert(near(newT.x, -oldT.x)); n++; }
    // Taxi zones: urban red, NT green (north band), Lantau blue (west corridor).
    { assert(taxiZoneAt(0, -700) == 0);    // Nathan Rd urban
      assert(taxiZoneAt(0, 620) == 0);     // Central urban
      assert(taxiZoneAt(900, -1040) == 1); // public-housing estate -> green
      assert(taxiZoneAt(-100, -1200) == 1);
      assert(taxiZoneAt(-700, -850) == 2); // SSP west corridor -> blue
      assert(taxiZoneAt(-1150, -1320) == 2); n++; }
    // Zone boundary: x=-600 is not blue (strict <), z=-950 is not green.
    { assert(taxiZoneAt(-600, -700) == 0); assert(taxiZoneAt(0, -950) == 0);
      assert(taxiZoneAt(-601, -700) == 2); assert(taxiZoneAt(0, -951) == 1); n++; }
    // Colours distinct per zone.
    { float r0,g0,b0,r1,g1,b1,r2,g2,b2;
      taxiColorForZone(0,r0,g0,b0); taxiColorForZone(1,r1,g1,b1); taxiColorForZone(2,r2,g2,b2);
      assert(r0 > g0 && r0 > b0); assert(g1 > r1 && g1 > b1); assert(b2 > r2 && b2 > g2); n++; }
    std::printf("test_traffic_lane: %d checks passed\n", n);
    return 0;
}
