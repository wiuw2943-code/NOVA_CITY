// Host test for WeatherRule (HK slice 5: state machine + parameter table).
// Build: g++ -std=c++17 -I app/src/main/cpp -I app/src/main/cpp/engine tools/test_weather.cpp -o /tmp/test_weather
#include "WeatherRule.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace nova;
static bool near(float a, float b, float eps = 1e-4f) { return std::abs(a - b) < eps; }
int main() {
    int n = 0;
    // Transitions from clear.
    { assert(weatherNext(0, 0.1f) == 0); assert(weatherNext(0, 0.7f) == 1);
      assert(weatherNext(0, 0.9f) == 2); assert(weatherNext(0, 0.99f) == 3); n++; }
    // Rain lingers / clears / fogs / escalates.
    { assert(weatherNext(1, 0.2f) == 1); assert(weatherNext(1, 0.6f) == 0);
      assert(weatherNext(1, 0.8f) == 2); assert(weatherNext(1, 0.95f) == 3); n++; }
    // Fog transitions.
    { assert(weatherNext(2, 0.2f) == 2); assert(weatherNext(2, 0.6f) == 0);
      assert(weatherNext(2, 0.9f) == 1); n++; }
    // Typhoon decays to rain/clear, never straight to fog.
    { assert(weatherNext(3, 0.1f) == 3); assert(weatherNext(3, 0.6f) == 1);
      assert(weatherNext(3, 0.95f) == 0);
      for (float r = 0; r < 1.0f; r += 0.05f) assert(weatherNext(3, r) != 2); n++; }
    // Invalid state recovers into the valid set; roll clamped.
    { int w = weatherNext(99, 0.1f); assert(w >= 0 && w <= 3);
      assert(weatherNext(0, 5.0f) == 3); assert(weatherNext(0, -1.0f) == 0); n++; }
    // Rain flag: rain + typhoon only.
    { assert(!weatherHasRain(0)); assert(weatherHasRain(1));
      assert(!weatherHasRain(2)); assert(weatherHasRain(3)); n++; }
    // Grip ordering: clear > fog > rain > typhoon; rain keeps legacy 0.62.
    { assert(near(weatherGrip(0), 1.0f)); assert(near(weatherGrip(1), 0.62f));
      assert(weatherGrip(2) > weatherGrip(1)); assert(weatherGrip(3) < weatherGrip(1));
      assert(weatherGrip(3) >= 0.35f); n++; }
    // Rain intensity + wind: typhoon denser and windier than rain.
    { assert(weatherRainIntensity(0) == 0.0f); assert(weatherRainIntensity(2) == 0.0f);
      assert(weatherRainIntensity(3) > weatherRainIntensity(1));
      assert(weatherWind(3) > weatherWind(1)); n++; }
    // Fog: clear 900 / rain 420 legacy values; fog & typhoon closer.
    { assert(near(weatherFogDist(0, 0), 900.0f)); assert(near(weatherFogDist(1, 0), 420.0f));
      assert(weatherFogDist(2, 0) < 420.0f); assert(weatherFogDist(3, 0) < weatherFogDist(2, 0)); n++; }
    // Altitude factor: sea level 1, Peak (~58m) reduced, floor 0.35.
    { assert(near(weatherAltitudeFactor(0), 1.0f));
      float peak = weatherAltitudeFactor(58);
      assert(peak < 1.0f && peak > 0.35f);
      assert(near(weatherAltitudeFactor(10000), 0.35f));
      assert(weatherFogDist(2, 58) < weatherFogDist(2, 0)); n++; }
    std::printf("test_weather: %d checks passed\n", n);
    return 0;
}
