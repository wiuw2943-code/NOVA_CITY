#pragma once
#include <algorithm>
// NEXT-GEN (2026-12-05): GTA4-style vehicle zone damage + engine state machine.
// Dormant module: pure logic, host-testable. Renderer reads dent/glass/light
// states later; physics reads power/steering/grip multipliers.
// Existing 0.9.3 damage stages (dent<75, cracks<50, smoke<45, fire<15 by hp)
// are superseded by this zone model when wired in; hp kept for save compat.
namespace nova {

enum class DamageZone { Front, Rear, Left, Right, Roof };
enum class EngineState { Normal, WhiteSmoke, BlackSmoke, Fire, Exploded };

struct VehicleDamage {
    float zone[5]{0,0,0,0,0};        // 0..100 accumulated per zone
    float dent[5]{0,0,0,0,0};        // 0..1 visual dent depth per zone (capped)
    bool doorDetached[2]{false,false}; // left, right
    bool hoodDetached{false}, trunkDetached{false}, bumperDetached{false};
    int glassLevel{0};               // 0 intact, 1 cracked, 2 holed, 3 gone
    bool headlightBroken[2]{false,false};
    bool taillightBroken[2]{false,false};
    bool tireBlown[4]{false,false,false,false}; // FL FR RL RR
    bool fuelLeak{false};
    float explosionTimer{-1};        // seconds to explosion when fuelLeak+fire, -1 none
    EngineState engine{EngineState::Normal};

    static float clamp100(float v){ return std::max(0.0f, std::min(100.0f, v)); }
    static int zi(DamageZone z){ return static_cast<int>(z); }

    // impulse: impact strength (e.g. relative speed * mass factor).
    // bodyStrength: higher = stiffer body, less dent.
    float applyImpact(DamageZone z, float impulse, float bodyStrength){
        if (engine == EngineState::Exploded) return 0;
        float dmg = impulse / std::max(0.2f, bodyStrength);
        int i = zi(z);
        zone[i] = clamp100(zone[i] + dmg);
        float newDent = std::min(1.0f, dent[i] + dmg / 120.0f); // capped dent
        float added = newDent - dent[i];
        dent[i] = newDent;
        if (z == DamageZone::Left && zone[i] > 70) doorDetached[0] = true;
        if (z == DamageZone::Right && zone[i] > 70) doorDetached[1] = true;
        if (z == DamageZone::Front && zone[i] > 60) hoodDetached = true;
        if (z == DamageZone::Rear && zone[i] > 60) trunkDetached = true;
        if ((z == DamageZone::Front || z == DamageZone::Rear) && zone[i] > 50) bumperDetached = true;
        if (z == DamageZone::Front || z == DamageZone::Roof)
            glassLevel = std::min(3, glassLevel + (dmg > 25 ? 1 : 0));
        if (z == DamageZone::Front && dmg > 20) headlightBroken[0] = true;
        if (z == DamageZone::Rear && dmg > 20) taillightBroken[0] = true;
        if (z == DamageZone::Rear && zone[i] > 65) fuelLeak = true;
        updateEngineState();
        return added;
    }
    void blowTire(int wheel){ if (wheel >= 0 && wheel < 4) tireBlown[wheel] = true; }

    void updateEngineState(){
        float front = zone[zi(DamageZone::Front)];
        if (engine == EngineState::Exploded) return;
        if (front > 85) engine = EngineState::Fire;
        else if (front > 65) engine = EngineState::BlackSmoke;
        else if (front > 40) engine = EngineState::WhiteSmoke;
        else engine = EngineState::Normal;
        if (fuelLeak && engine == EngineState::Fire && explosionTimer < 0)
            explosionTimer = 8.0f; // delayed explosion after fuel leak + fire
    }
    void update(float dt){
        if (explosionTimer >= 0){
            explosionTimer -= dt;
            if (explosionTimer <= 0){ engine = EngineState::Exploded; explosionTimer = -1; }
        }
    }
    float totalDamage() const { float s=0; for (float v: zone) s += v; return s / 5.0f; }
    // Front damage cuts power; blown tires cut grip; side damage pulls steering.
    float powerMultiplier() const {
        if (engine == EngineState::Exploded || engine == EngineState::Fire) return 0.0f;
        return std::max(0.25f, 1.0f - zone[zi(DamageZone::Front)] / 130.0f);
    }
    float gripMultiplier() const {
        int blown = 0; for (bool b: tireBlown) blown += b ? 1 : 0;
        return std::max(0.35f, 1.0f - 0.18f * blown);
    }
    float steeringPull() const { // -1..1, positive = pulls right
        return (zone[zi(DamageZone::Right)] - zone[zi(DamageZone::Left)]) / 200.0f;
    }
    bool drivable() const { return engine != EngineState::Exploded && engine != EngineState::Fire; }
};
} // namespace nova
