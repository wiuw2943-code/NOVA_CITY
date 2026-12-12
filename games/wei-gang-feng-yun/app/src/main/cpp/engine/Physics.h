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
    // 0.9.4 physics feedback (set by stepBodyOnce, read by Engine):
    bool hitHead{false};   // upward motion blocked by a ceiling this step
    bool landed{false};    // transitioned airborne -> grounded this step
    float landSpeed{0};    // downward speed at landing (m/s, positive)
    AABB box() const { return AABB::fromCenterHalf({pos.x, pos.y + half.y, pos.z}, half); }
};
// 0.9.4: highest solid top at (x,z) that is at or below refY+stepTol. Used for
// slope sampling (player uphill slowdown / steep slide) and vehicle ground
// following (suspension over curbs). Returns -1e9 when nothing is below.
inline float groundHeightAt(float x, float z, const std::vector<AABB>& solids, float refY, float stepTol = 0.65f) {
    float best = -1e9f;
    for (const auto& s : solids) {
        if (x < s.min.x || x > s.max.x || z < s.min.z || z > s.max.z) continue;
        if (s.max.y <= refY + stepTol && s.max.y > best) best = s.max.y;
    }
    return best;
}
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
// 0.9.4 step-up: when horizontal motion is blocked by a solid whose top is at
// most STEP_H above the feet (curb / stair tread / pier deck edge), lift the
// body onto it if the lifted position is free. Returns true when stepped up.
inline bool tryStepUp(Body& b, const AABB& s, const std::vector<AABB>& solids) {
    const float STEP_H = 1.02f; // 0.9.9: step onto 1m voxel blocks (was 0.55 curb/stair); taller walls still block
    if (s.max.y - b.pos.y > STEP_H || s.max.y <= b.pos.y) return false;
    if (b.vel.y > 1.0f) return false; // jumping into a ledge stays blocked
    Body probe = b; probe.pos.y = s.max.y + 0.002f; // +2mm: float rounding made the probe box min.y land a hair below the top
    for (const auto& o : solids) if (probe.box().overlaps(o)) return false;
    b.pos.y = s.max.y; b.grounded = true;
    if (b.vel.y < 0) b.vel.y = 0;
    return true;
}
inline void stepBodyOnce(Body& b, float dt, const std::vector<AABB>& solids, float gravity = -22.0f) {
    depenetrate(b, solids); // escape first if we start the frame inside geometry
    bool wasGrounded = b.grounded;
    float fallSpeed = -b.vel.y;
    b.vel.y += gravity * dt;
    b.vel.y = std::max(b.vel.y, -38.0f); // 0.9.4 terminal velocity
    // X axis
    b.pos.x += b.vel.x * dt;
    for (const auto& s : solids) if (b.box().overlaps(s)) {
        if (s.max.y - b.pos.y < 0.02f) continue; // standing on top of it (hairline overlap), Y resolve owns it
        if (tryStepUp(b, s, solids)) continue;
        if (b.vel.x > 0) b.pos.x = s.min.x - b.half.x - 0.001f;
        else if (b.vel.x < 0) b.pos.x = s.max.x + b.half.x + 0.001f;
        b.vel.x = 0;
    }
    // Z axis
    b.pos.z += b.vel.z * dt;
    for (const auto& s : solids) if (b.box().overlaps(s)) {
        if (s.max.y - b.pos.y < 0.02f) continue; // standing on top of it (hairline overlap), Y resolve owns it
        if (tryStepUp(b, s, solids)) continue;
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
        else if (b.vel.y > 0 && prevFeet + b.half.y * 2 <= s.min.y + 0.05f) { b.pos.y = s.min.y - b.half.y * 2 - 0.001f; b.vel.y = 0; b.hitHead = true; }
        // else: side overlap - depenetrate below resolves it horizontally
    }
    if (b.pos.y <= 0) { b.pos.y = 0; b.vel.y = 0; b.grounded = true; }
    depenetrate(b, solids);
    if (b.grounded && !wasGrounded) { b.landed = true; b.landSpeed = std::max(b.landSpeed, fallSpeed); }
}
// 0.8.1 anti-tunneling （穿模 fix): split the frame step into substeps so no substep
// moves more than ~5cm horizontally (thin walls are ~0.2-0.3m; a sprinting player at
// 8.5m/s with a 33ms frame spike moves 0.28m and could tunnel). Depenetration runs at
// the start AND end of every substep (inside stepBodyOnce). Host-tested: 30m/s into a
// 0.2m wall at dt=1/30 does not tunnel.
inline void stepBody(Body& b, float dt, const std::vector<AABB>& solids, float gravity = -22.0f) {
    if (dt <= 0) return;
    float hdist = std::sqrt(b.vel.x * b.vel.x + b.vel.z * b.vel.z) * dt;
    float vdist = std::abs(b.vel.y) * dt;
    int n = (int)std::ceil(std::max(hdist, vdist) / 0.05f);
    n = std::max(n, (int)std::ceil(dt / (1.0f / 120.0f)));
    n = std::max(1, std::min(n, 32));
    float sdt = dt / n;
    for (int i = 0; i < n; i++) stepBodyOnce(b, sdt, solids, gravity);
}
}
