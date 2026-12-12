#pragma once
// HK city slice 4 (2026-12-05): shop opening hours + rush-hour density.
// Pure logic, no GL/Android deps -> host-testable (tools/test_shop_hours.cpp).
// World::update drives dynamic door shutters from shopIsOpen(); Engine
// scales traffic/ped speed by rushFactor(). Sign emissive is computed
// here too, but static sign boxes are baked into Renderer batches, so
// per-shop sign switching is exposed via stateJson only (see slice-4
// report) — the visible state change in-world is the shutter.
#include <cstring>
namespace nova {

// Shop kinds (period templates, hours in dayTime 0..24):
//  0 convenience 24h | 1 restaurant 06-22 | 2 retail 10-20
//  3 night venue 18-02 (crosses midnight) | 4 clinic/pharmacy 08-18
//  5 office 09-18
inline void shopPeriod(int kind, float& openH, float& closeH) {
    switch (kind) {
        case 0: openH = 0.0f;  closeH = 24.0f; break;
        case 1: openH = 6.0f;  closeH = 22.0f; break;
        case 3: openH = 18.0f; closeH = 2.0f;  break; // cross-night
        case 4: openH = 8.0f;  closeH = 18.0f; break;
        case 5: openH = 9.0f;  closeH = 18.0f; break;
        default: openH = 10.0f; closeH = 20.0f; break; // retail
    }
}

// Open test, [open, close): opening instant counts as open, closing
// instant counts as closed. Cross-night periods wrap past 24.
inline bool shopIsOpen(int kind, float dayTime) {
    float o, c; shopPeriod(kind, o, c);
    float t = dayTime;
    while (t < 0.0f) t += 24.0f;
    while (t >= 24.0f) t -= 24.0f;
    if (o == 0.0f && c == 24.0f) return true;
    if (c > o) return t >= o && t < c;
    return t >= o || t < c; // cross-night
}

// Map a building/shop name (UTF-8 bytes) to a kind. Unknown -> retail,
// with a hash fallback so unnamed tong-lau shops still vary.
inline int shopKindFromName(const char* name) {
    if (!name) return 2;
    if (std::strstr(name, "便利店")) return 0;
    if (std::strstr(name, "茶餐") || std::strstr(name, "酒樓") ||
        std::strstr(name, "餐廳") || std::strstr(name, "腸粉") ||
        std::strstr(name, "燒臘") || std::strstr(name, "雲吞")) return 1;
    if (std::strstr(name, "藥房") || std::strstr(name, "診所")) return 4;
    if (std::strstr(name, "寫字樓")) return 5;
    if (std::strstr(name, "酒吧")) return 3;
    return 2;
}

// Hash-varied kind for generic shopfronts (by shop type hash).
inline int shopKindFromHash(unsigned h) {
    static const int kinds[6] = {2, 2, 1, 4, 2, 3};
    return kinds[h % 6];
}

// Shutter target: 1 = rolled up (open), 0 = down (closed).
inline float shopShutterTarget(bool open) { return open ? 1.0f : 0.0f; }

// Sign glow multiplier: full when open, dim pilot light when closed.
inline float shopSignEmissive(bool open) { return open ? 1.0f : 0.15f; }

// Rush-hour density factor by time of day (piecewise-linear anchors).
// Peaks 07-09 and 17-19 = 1.5, deep night = 0.4, normal day = 1.0.
inline float rushFactor(float dayTime) {
    float t = dayTime;
    while (t < 0.0f) t += 24.0f;
    while (t >= 24.0f) t -= 24.0f;
    static const float H[9] = {0, 5, 7, 9, 16, 17, 19, 22, 24};
    static const float F[9] = {0.4f, 0.4f, 1.5f, 1.0f, 1.0f, 1.5f, 0.8f, 0.5f, 0.4f};
    for (int i = 0; i < 8; i++) {
        if (t >= H[i] && t <= H[i + 1]) {
            float span = H[i + 1] - H[i];
            float k = span > 0 ? (t - H[i]) / span : 0.0f;
            return F[i] + (F[i + 1] - F[i]) * k;
        }
    }
    return 1.0f;
}

} // namespace nova
