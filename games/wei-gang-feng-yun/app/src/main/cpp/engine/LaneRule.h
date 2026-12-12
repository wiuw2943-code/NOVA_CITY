#pragma once
// HK city slice 2 (2026-12-05): left-hand traffic pure logic.
// Hong Kong drives on the LEFT. Given a road centre line and a travel
// heading (yaw), the legal lane centre is offset to the LEFT of travel.
// Conventions match Vehicle: forward = (sin yaw, cos yaw),
// right = (-cos yaw, sin yaw), so left = -right = (cos yaw, -sin yaw).
// Pure logic, no GL/Android deps -> host-testable (tools/test_traffic_lane.cpp).
// World::update uses laneTarget() to pull scripted traffic onto its lane;
// trams (rails) and the ferry (water) are exempt by the caller.
#include "Math.h"
#include <cmath>
namespace nova {

// Half the separation between opposing lane centres (m). Two lanes =>
// centres are 2*LANE_HALF apart; a sedan is ~1.84m wide, so 2.2 keeps
// opposing bodies clear with margin.
inline constexpr float LANE_HALF = 2.2f;

// Left vector for a heading (unit, XZ plane).
inline Vec3 laneLeftVec(float yaw) { return {std::cos(yaw), 0, -std::sin(yaw)}; }
inline Vec3 laneRightVec(float yaw) { return {-std::cos(yaw), 0, std::sin(yaw)}; }

// Legal lane centre for a vehicle travelling at `yaw` on a road whose
// centre line passes through (cx, cz). Only the lateral component of the
// centre matters; the along-track coordinate is the caller's.
inline Vec3 laneTarget(float cx, float cz, float yaw, float laneHalf = LANE_HALF) {
    Vec3 l = laneLeftVec(yaw);
    return {cx + l.x * laneHalf, 0, cz + l.z * laneHalf};
}

// Signed lateral offset of point (px,pz) from the centre line through
// (cx,cz) for heading `yaw`: positive = LEFT of centre (legal side for
// left-hand traffic), negative = right (oncoming side).
inline float laneLateral(float px, float pz, float cx, float cz, float yaw) {
    Vec3 l = laneLeftVec(yaw);
    return (px - cx) * l.x + (pz - cz) * l.z;
}

// True when the point is on the legal (left) side for the heading.
inline bool laneIsLegalSide(float px, float pz, float cx, float cz, float yaw) {
    return laneLateral(px, pz, cx, cz, yaw) > 0.0f;
}

// Lateral correction (m, along left vector) needed to reach the lane
// centre from the current lateral offset. Clamped per-call by caller.
inline float laneCorrection(float px, float pz, float cx, float cz, float yaw,
                            float laneHalf = LANE_HALF) {
    return laneHalf - laneLateral(px, pz, cx, cz, yaw);
}

// Heading after a 90-degree turn at an intersection. Turning does not
// change which side is legal: the left vector rotates with the heading,
// so a vehicle that was legal before the turn is legal after it as long
// as it re-centres on the new lane (laneCorrection drives that).
inline float laneTurnYaw(float yaw, bool turnLeft) {
    const float PI = 3.14159265f;
    return yaw + (turnLeft ? PI * 0.5f : -PI * 0.5f);
}

// --- Taxi operating zones (HK: red = urban, green = New Territories,
// blue = Lantau). Map partition by coordinates (World metres, harbour
// z -500..500, Kowloon z<-500, Island z>500):
//   blue  (2): far-west corridor x < -600 (Lantau/airport direction)
//   green (1): far-north band z < -950 with x >= -600 (NT direction,
//              covers the public-housing estate row at z=-1040)
//   red   (0): everywhere else (urban Kowloon + HK Island)
inline int taxiZoneAt(float x, float z) {
    if (x < -600.0f) return 2;
    if (z < -950.0f) return 1;
    return 0;
}

// Body colour per zone (matches existing red taxi 0.78,0.07,0.07).
inline void taxiColorForZone(int zone, float& r, float& g, float& b) {
    if (zone == 1) { r = 0.10f; g = 0.62f; b = 0.25f; }       // green NT taxi
    else if (zone == 2) { r = 0.15f; g = 0.35f; b = 0.80f; }  // blue Lantau taxi
    else { r = 0.78f; g = 0.07f; b = 0.07f; }                 // red urban taxi
}

} // namespace nova
