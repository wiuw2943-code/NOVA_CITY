#pragma once
#include "Math.h"
#include <vector>
#include <algorithm>
namespace nova {
// Simple AABB physics: gravity, ground detection, axis-separated collision resolve.
// 0.7: depenetration pass (push out along smallest-penetration axis) runs before AND
// after axis movement, so a body spawned/teleported inside solid geometry always
// escapes instead of staying trapped (root cause of the 0.6 "画面无法移动" report:
// clinic respawn was inside the building and vel==0 never resolved overlap).
// Y resolve now only lands on top when the feet were above the solid last frame;
// side overlaps resolve horizontally instead of teleporting the player onto roofs.
struct Body {
    Vec3 pos;            // feet position (bottom center)
    Vec3 vel;
    Vec3 half{0.35f, 0.9f, 0.35f}; // half extents, height 1.8
    bool grounded{false};
    AABB box() const { return AABB::fromCenterHalf({pos.x, pos.y + half.y, pos.z}, half); }
};
// Push body out of every solid it overlaps, along the axis of least penetration.
// Returns true if the body overlapped anything (used by unstuck detection).
inline bool depenetrate(Body& b, const std::vector<AABB>& solids) {
    bool hit = false;
    for (int iter = 0; iter < 4; iter++) {
        bool any = false;
        for (const auto& s : solids) {
            AABB bb = b.box();
            if (!bb.overlaps(s)) continue;
            any = true; hit = true;
            float px1 = bb.max.x - s.min.x, px2 = s.max.x - bb.min.x;
            float pz1 = bb.max.z - s.min.z, pz2 = s.max.z - bb.min.z;
            float py2 = s.max.y - bb.min.y;
            float m = std::min(std::min(px1, px2), std::min(pz1, pz2));
            // Vertical escape only when it is clearly the smallest (e.g. sunk into floor)
            if (py2 < m && py2 < 0.6f) { b.pos.y = s.max.y; b.vel.y = std::max(b.vel.y, 0.0f); }
            else if (m == px1) { b.pos.x -= px1 + 0.001f; if (b.vel.x > 0) b.vel.x = 0; }
            else if (m == px2) { b.pos.x += px2 + 0.001f; if (b.vel.x < 0) b.vel.x = 0; }
            else if (m == pz1) { b.pos.z -= pz1 + 0.001f; if (b.vel.z > 0) b.vel.z = 0; }
            else { b.pos.z += pz2 + 0.001f; if (b.vel.z < 0) b.vel.z = 0; }
        }
        if (!any) break;
    }
    return hit;
}
inline bool bodyOverlaps(const Body& b, const std::vector<AABB>& solids) {
    for (const auto& s : solids) if (b.box().overlaps(s)) return true;
    return false;
}
inline void stepBody(Body& b, float dt, const std::vector<AABB>& solids, float gravity = -22.0f) {
    depenetrate(b, solids); // escape first if we start the frame inside geometry
    b.vel.y += gravity * dt;
    // X axis
    b.pos.x += b.vel.x * dt;
    for (const auto& s : solids) if (b.box().overlaps(s)) {
        if (b.vel.x > 0) b.pos.x = s.min.x - b.half.x - 0.001f;
        else if (b.vel.x < 0) b.pos.x = s.max.x + b.half.x + 0.001f;
        b.vel.x = 0;
    }
    // Z axis
    b.pos.z += b.vel.z * dt;
    for (const auto& s : solids) if (b.box().overlaps(s)) {
        if (b.vel.z > 0) b.pos.z = s.min.z - b.half.z - 0.001f;
        else if (b.vel.z < 0) b.pos.z = s.max.z + b.half.z + 0.001f;
        b.vel.z = 0;
    }
    // Y axis: land only if feet were at/above the solid top before this move
    float prevFeet = b.pos.y;
    b.pos.y += b.vel.y * dt;
    b.grounded = false;
    for (const auto& s : solids) if (b.box().overlaps(s)) {
        if (b.vel.y <= 0 && prevFeet >= s.max.y - 0.05f) { b.pos.y = s.max.y; b.grounded = true; b.vel.y = 0; }
        else if (b.vel.y > 0 && prevFeet + b.half.y * 2 <= s.min.y + 0.05f) { b.pos.y = s.min.y - b.half.y * 2 - 0.001f; b.vel.y = 0; }
        // else: side overlap - depenetrate below resolves it horizontally
    }
    if (b.pos.y <= 0) { b.pos.y = 0; b.vel.y = 0; b.grounded = true; }
    depenetrate(b, solids);
}
}
