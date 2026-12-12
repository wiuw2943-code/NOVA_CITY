#pragma once
#include <algorithm>
#include <cmath>
// NEXT-GEN (2026-12-05): per-wheel suspension/grip, Unity WheelCollider /
// UE5 Chaos Vehicles / Godot VehicleBody3D equivalent (logic only).
// Existing Vehicle::drive uses one body spring (suspPitch/Roll/Y); this module
// adds four independent wheels: spring compression from ground height,
// anti-roll coupling, per-wheel grip (blown tire = that wheel loses grip).
// Dormant pure logic, host-testable. World::Vehicle holds one instance.
namespace nova {

struct WheelPhysics {
    // wheel order: 0 FL, 1 FR, 2 RL, 3 RR
    float compression[4]{0,0,0,0};   // 0..1 spring compression
    float grip[4]{1,1,1,1};          // per-wheel grip multiplier
    float steerAngle{0};             // front wheels only
    float springK{28.0f};            // spring stiffness
    float damper{4.0f};
    float restLength{0.35f};         // m
    float antiRoll{0.4f};            // couples left/right compression
    float bodyRoll{0}, bodyPitch{0}; // outputs for renderer (rad approx)

    // groundY[i]: ground height under each wheel; bodyY: chassis height.
    // Returns average suspension force factor 0..1 (1 = fully supported).
    float update(const float groundY[4], float bodyY, float dt){
        float sum = 0;
        for (int i = 0; i < 4; i++){
            float dist = bodyY - groundY[i];
            float target = std::max(0.0f, std::min(1.0f, (restLength - dist) / restLength + 0.5f));
            // critically-damped-ish approach toward target
            compression[i] += (target - compression[i]) * std::min(1.0f, damper * dt);
            sum += compression[i];
        }
        // anti-roll: push left/right toward each other
        float rollDiff = (compression[0] + compression[2]) - (compression[1] + compression[3]);
        bodyRoll = -rollDiff * antiRoll * 0.1f;
        float pitchDiff = (compression[0] + compression[1]) - (compression[2] + compression[3]);
        bodyPitch = pitchDiff * 0.05f;
        return sum / 4.0f;
    }
    void setTireBlown(int wheel, bool blown){
        if (wheel < 0 || wheel > 3) return;
        grip[wheel] = blown ? 0.35f : 1.0f;
        if (blown) compression[wheel] = std::min(1.0f, compression[wheel] + 0.3f); // corner sags
    }
    float totalGrip() const { return (grip[0]+grip[1]+grip[2]+grip[3]) / 4.0f; }
    // Steering pull from asymmetric grip (blown left tire pulls left).
    float gripPull() const {
        float left = (grip[0] + grip[2]) / 2.0f, right = (grip[1] + grip[3]) / 2.0f;
        return (right - left) * 0.5f; // positive = pulls right (more grip on right)
    }
    void setSteer(float steer){ steerAngle = std::max(-0.6f, std::min(0.6f, steer)); }
};
} // namespace nova
