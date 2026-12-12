#pragma once
#include "Math.h"
#include <vector>
namespace nova {
// Simple AABB physics: gravity, ground detection, axis-separated collision resolve.
struct Body {
    Vec3 pos;            // feet position (bottom center)
    Vec3 vel;
    Vec3 half{0.35f, 0.9f, 0.35f}; // half extents, height 1.8
    bool grounded{false};
    AABB box() const { return AABB::fromCenterHalf({pos.x, pos.y + half.y, pos.z}, half); }
};
inline void stepBody(Body& b, float dt, const std::vector<AABB>& solids, float gravity = -22.0f) {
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
    // Y axis
    b.pos.y += b.vel.y * dt;
    b.grounded = false;
    for (const auto& s : solids) if (b.box().overlaps(s)) {
        if (b.vel.y <= 0) { b.pos.y = s.max.y; b.grounded = true; }
        else b.pos.y = s.min.y - b.half.y * 2 - 0.001f;
        b.vel.y = 0;
    }
    if (b.pos.y <= 0) { b.pos.y = 0; b.vel.y = 0; b.grounded = true; }
}
}
