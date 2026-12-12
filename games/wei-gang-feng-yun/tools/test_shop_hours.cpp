// Host test for ShopHours (HK slice 4: opening hours, cross-night, rush factor).
// Build: g++ -std=c++17 -I app/src/main/cpp -I app/src/main/cpp/engine tools/test_shop_hours.cpp -o /tmp/test_shop_hours
#include "ShopHours.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace nova;
static bool near(float a, float b, float eps = 1e-4f) { return std::abs(a - b) < eps; }
int main() {
    int n = 0;
    // 24h convenience always open.
    { assert(shopIsOpen(0, 0)); assert(shopIsOpen(0, 3.5f)); assert(shopIsOpen(0, 23.99f)); n++; }
    // Restaurant 06-22: boundaries [open, close).
    { assert(!shopIsOpen(1, 5.99f)); assert(shopIsOpen(1, 6.0f));
      assert(shopIsOpen(1, 21.99f)); assert(!shopIsOpen(1, 22.0f)); n++; }
    // Retail 10-20.
    { assert(!shopIsOpen(2, 9.99f)); assert(shopIsOpen(2, 10.0f));
      assert(shopIsOpen(2, 19.99f)); assert(!shopIsOpen(2, 20.0f)); n++; }
    // Night venue 18-02 cross-night: evening + after midnight open, midday closed.
    { assert(shopIsOpen(3, 18.0f)); assert(shopIsOpen(3, 23.5f));
      assert(shopIsOpen(3, 0.5f)); assert(shopIsOpen(3, 1.99f));
      assert(!shopIsOpen(3, 2.0f)); assert(!shopIsOpen(3, 12.0f)); n++; }
    // Clinic 08-18, office 09-18.
    { assert(shopIsOpen(4, 8.0f)); assert(!shopIsOpen(4, 18.0f));
      assert(!shopIsOpen(5, 8.5f)); assert(shopIsOpen(5, 9.0f)); n++; }
    // dayTime wrap: 25.0 behaves as 01:00 (night venue open, retail closed).
    { assert(shopIsOpen(3, 25.0f)); assert(!shopIsOpen(2, 25.0f)); n++; }
    // Name mapping.
    { assert(shopKindFromName("便利店") == 0); assert(shopKindFromName("茶餐廳") == 1);
      assert(shopKindFromName("藥房") == 4); assert(shopKindFromName("寫字樓") == 5);
      assert(shopKindFromName("唐樓") == 2); assert(shopKindFromName(nullptr) == 2); n++; }
    // Shutter/sign helpers.
    { assert(shopShutterTarget(true) == 1.0f); assert(shopShutterTarget(false) == 0.0f);
      assert(shopSignEmissive(true) > shopSignEmissive(false)); n++; }
    // Rush factor: peaks, night trough, normal day, ramps monotonic.
    { assert(near(rushFactor(7), 1.5f)); assert(near(rushFactor(17), 1.5f));
      assert(rushFactor(8) > 1.0f && rushFactor(8) < 1.5f);
      assert(near(rushFactor(2), 0.4f)); assert(near(rushFactor(12), 1.0f));
      assert(rushFactor(6) > rushFactor(5) && rushFactor(6) < rushFactor(7)); n++; }
    std::printf("test_shop_hours: %d checks passed\n", n);
    return 0;
}
