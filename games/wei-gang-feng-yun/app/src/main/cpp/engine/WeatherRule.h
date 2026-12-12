#pragma once
// HK city slice 5 (2026-12-05): weather state machine (clear/rain/fog/typhoon).
// Pure logic, no GL/Android deps -> host-testable (tools/test_weather.cpp).
// Engine owns the timer and feeds rnd() rolls; Renderer only consumes the
// resulting fog distance / rain intensity / wind via RenderState (minimal
// slice-5 fog wiring, see report). Rain grip 0.62 preserves the existing
// wet-road value; typhoon drops it further. No sign/tree sway mechanism
// exists in the renderer, so wind only slants/densifies rain streaks.
#include "Math.h"
namespace nova {

// 0 clear, 1 rain, 2 fog, 3 typhoon
inline int weatherNext(int cur, float roll01) {
    float r = clampf(roll01, 0.0f, 0.9999f);
    switch (cur) {
        case 1: // rain: linger, clear up, drift to fog, rare escalation
            if (r < 0.45f) return 1;
            if (r < 0.75f) return 0;
            if (r < 0.88f) return 2;
            return 3;
        case 2: // fog: linger, clear, turn to rain, rare typhoon
            if (r < 0.50f) return 2;
            if (r < 0.80f) return 0;
            if (r < 0.97f) return 1;
            return 3;
        case 3: // typhoon: decay to rain, then clear (never straight to fog)
            if (r < 0.35f) return 3;
            if (r < 0.85f) return 1;
            return 0;
        default: // clear (and any invalid state recovers to clear-biased)
            if (r < 0.60f) return 0;
            if (r < 0.85f) return 1;
            if (r < 0.97f) return 2;
            return 3;
    }
}

inline bool weatherHasRain(int w) { return w == 1 || w == 3; }

// Tyre grip multiplier (Vehicle::drive clamps to [0.35, 1]).
inline float weatherGrip(int w) {
    switch (w) {
        case 1: return 0.62f; // existing wet-road value
        case 2: return 0.85f; // damp fog
        case 3: return 0.45f; // typhoon: standing water + gusts
        default: return 1.0f;
    }
}

// Rain streak density multiplier for Renderer (0 = no streaks).
inline float weatherRainIntensity(int w) {
    switch (w) {
        case 1: return 1.0f;
        case 3: return 1.8f; // typhoon rain curtain
        default: return 0.0f;
    }
}

// Wind slant speed for rain streaks (m/s-ish, Renderer gust base is 2.2).
inline float weatherWind(int w) {
    switch (w) {
        case 1: return 2.2f;
        case 2: return 0.5f;
        case 3: return 9.0f;
        default: return 0.0f;
    }
}

// Base fog distance per state (m), before the altitude factor.
inline float weatherFogBase(int w) {
    switch (w) {
        case 1: return 420.0f; // existing rain fog
        case 2: return 260.0f;
        case 3: return 180.0f;
        default: return 900.0f; // existing clear fog
    }
}

// Altitude factor: higher ground (the Peak) sits deeper in the murk.
// factor = clamp(1 - alt/250, 0.35, 1); sea level = 1.
inline float weatherAltitudeFactor(float altitudeY) {
    float a = altitudeY > 0.0f ? altitudeY : 0.0f;
    return clampf(1.0f - a / 250.0f, 0.35f, 1.0f);
}

inline float weatherFogDist(int w, float altitudeY) {
    return weatherFogBase(w) * weatherAltitudeFactor(altitudeY);
}

// Sun multiplier (param table; Renderer rain dimming already covers
// rain/typhoon via the rain flag, fog uses this only if wired later).
inline float weatherSunMul(int w) {
    switch (w) {
        case 1: return 0.7f;
        case 2: return 0.85f;
        case 3: return 0.55f;
        default: return 1.0f;
    }
}

} // namespace nova
