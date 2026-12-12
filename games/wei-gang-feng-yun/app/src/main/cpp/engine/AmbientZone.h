#pragma once
// HK city slice 4 (2026-12-05): ambient-sound zones (market / tram / pier).
// Pure zone判定 + gain, no audio deps -> host-testable
// (tools/test_ambient_zone.cpp). Engine exposes ambZone/ambVol in
// stateJson; Java updateAudio modulates the EXISTING procedural loops
// (city/sea) by zone. There are no dedicated market/tram samples yet
// (see slice-4 report) — this header does not fake them.
#include "Math.h"
#include <cmath>
namespace nova {

// 0 none, 1 market （街市）, 2 tram （電車路）, 3 pier （碼頭）
inline int ambientZoneAt(float x, float z) {
    // Pier: ferry piers at x=-300, both shores (|z| 420..545).
    if (x >= -335.0f && x <= -265.0f && std::abs(z) >= 420.0f && std::abs(z) <= 545.0f) return 3;
    // Tram: island north-shore road z=545 with tram tracks.
    if (std::abs(z - 545.0f) <= 28.0f && std::abs(x) <= 560.0f) return 2;
    // Market: TST stall row (x -130..-30, z -570..-540) + Mong Kok street.
    if (x >= -130.0f && x <= -30.0f && z >= -570.0f && z <= -540.0f) return 1;
    if (x >= -140.0f && x <= 140.0f && z >= -865.0f && z <= -835.0f) return 1;
    return 0;
}

// Base gain per zone (multiplies the mapped Java loop volume).
inline float ambientZoneGain(int zone) {
    switch (zone) {
        case 1: return 0.9f; // market bustle over city loop
        case 2: return 0.7f; // tram road over city loop
        case 3: return 0.8f; // pier over sea loop
        default: return 0.0f;
    }
}

// Distance from a point to an axis-aligned rect (0 inside).
inline float ambientRectDist(float x, float z, float x0, float x1, float z0, float z1) {
    float dx = x < x0 ? x0 - x : (x > x1 ? x - x1 : 0.0f);
    float dz = z < z0 ? z0 - z : (z > z1 ? z - z1 : 0.0f);
    return std::sqrt(dx * dx + dz * dz);
}

// Volume at a position: zone gain with a 40m edge fade outside the rect,
// so walking out of a zone fades instead of cutting. Zone reported is
// the nearest zone within fade range (0 when beyond all fades).
inline float ambientVolumeAt(float x, float z, int& zoneOut) {
    struct R { int zone; float x0, x1, z0, z1; };
    static const R rects[4] = {
        {3, -335, -265, 420, 545}, {3, -335, -265, -545, -420},
        {2, -560, 560, 517, 573},
        {1, -130, -30, -570, -540},
    };
    // Mong Kok market rect handled separately (second market rect).
    float best = 0.0f; int bz = 0;
    auto consider = [&](int zone, float d) {
        float v = ambientZoneGain(zone) * clampf(1.0f - d / 40.0f, 0.0f, 1.0f);
        if (v > best) { best = v; bz = zone; }
    };
    for (auto& r : rects) consider(r.zone, ambientRectDist(x, z, r.x0, r.x1, r.z0, r.z1));
    consider(1, ambientRectDist(x, z, -140, 140, -865, -835));
    zoneOut = bz;
    return best;
}

} // namespace nova
