#pragma once
#include <algorithm>
#include <cmath>
// NEXT-GEN (2026-12-05): GTA4-style NPC emotion + memory + utility decision.
// Dormant module: pure logic, no rendering/physics deps, host-testable.
// Engine wires it in later (updatePeds feeds events, reads decided state).
// No empty stubs: every function below changes state that tests can observe.
namespace nova {

enum class NpcState { Idle, Flee, Angry, Curious, CallPolice };

struct NpcMind {
    // Emotions 0..1
    float fear{0}, anger{0}, curiosity{0};
    // Memory (seconds since event, -1 = none). Decays in update().
    float sinceAttackedByPlayer{-1};
    float sinceWitnessedCrime{-1};
    int lastSeenPlayerVehicleType{-1}; // vehicle type id the player was driving, -1 unknown
    float vehicleMemoryT{-1};
    NpcState state{NpcState::Idle};

    static float clamp01(float v){ return std::max(0.0f, std::min(1.0f, v)); }

    // --- Events (distance in meters; nearer = stronger) ---
    void onGunshot(float dist){
        float s = clamp01(1.0f - dist / 60.0f);
        fear = clamp01(fear + 0.7f * s);
        curiosity = clamp01(curiosity + 0.2f * s);
    }
    void onExplosion(float dist){
        float s = clamp01(1.0f - dist / 80.0f);
        fear = clamp01(fear + 0.9f * s);
    }
    void onCrash(float dist){
        float s = clamp01(1.0f - dist / 30.0f);
        curiosity = clamp01(curiosity + 0.6f * s);
        fear = clamp01(fear + 0.3f * s);
    }
    void onThreatened(){ fear = clamp01(fear + 0.4f); anger = clamp01(anger + 0.2f); }
    void onAttackedByPlayer(){
        sinceAttackedByPlayer = 0;
        fear = clamp01(fear + 0.6f);
        anger = clamp01(anger + 0.5f);
    }
    void onWitnessCrime(){ sinceWitnessedCrime = 0; }
    void onSeePlayerVehicle(int typeId){ lastSeenPlayerVehicleType = typeId; vehicleMemoryT = 0; }

    // --- Utility scoring (behavior-tree leaves scored, highest wins) ---
    float scoreFlee() const { return fear * 1.2f; }
    float scoreAngry() const { return anger * (sinceAttackedByPlayer >= 0 ? 1.0f : 0.4f); }
    float scoreCurious() const { return curiosity * (1.0f - fear); }
    float scoreCallPolice() const {
        float s = 0;
        if (sinceWitnessedCrime >= 0 && sinceWitnessedCrime < 30) s += 0.8f;
        if (fear > 0.5f) s += 0.3f;
        return s;
    }
    NpcState decide(){
        float best = 0.25f; NpcState bs = NpcState::Idle; // idle baseline
        if (scoreFlee() > best){ best = scoreFlee(); bs = NpcState::Flee; }
        if (scoreAngry() > best){ best = scoreAngry(); bs = NpcState::Angry; }
        if (scoreCurious() > best){ best = scoreCurious(); bs = NpcState::Curious; }
        if (scoreCallPolice() > best){ best = scoreCallPolice(); bs = NpcState::CallPolice; }
        state = bs;
        return bs;
    }

    // Memory decays: emotions fade ~0.05/s, event memories expire.
    void update(float dt){
        fear = clamp01(fear - 0.05f * dt);
        anger = clamp01(anger - 0.04f * dt);
        curiosity = clamp01(curiosity - 0.06f * dt);
        if (sinceAttackedByPlayer >= 0){ sinceAttackedByPlayer += dt; if (sinceAttackedByPlayer > 120) sinceAttackedByPlayer = -1; }
        if (sinceWitnessedCrime >= 0){ sinceWitnessedCrime += dt; if (sinceWitnessedCrime > 60) sinceWitnessedCrime = -1; }
        if (vehicleMemoryT >= 0){ vehicleMemoryT += dt; if (vehicleMemoryT > 180){ vehicleMemoryT = -1; lastSeenPlayerVehicleType = -1; } }
    }
    bool remembersPlayerAttack() const { return sinceAttackedByPlayer >= 0; }
};

// Police wanted system: witness by sight/hearing, decay out of sight, search last known pos.
struct WantedSystem {
    int level{0};               // 0..5 stars
    float sinceSeen{0};         // seconds since police/player witness last saw player
    float lastKnownX{0}, lastKnownZ{0};
    bool hasLastKnown{false};

    void onCrimeWitnessed(float px, float pz, bool seen, bool heard){
        if (!seen && !heard) return;
        level = std::min(5, level + 1);
        sinceSeen = 0;
        lastKnownX = px; lastKnownZ = pz; hasLastKnown = true;
    }
    void onPlayerSeen(float px, float pz){ sinceSeen = 0; lastKnownX = px; lastKnownZ = pz; hasLastKnown = true; }
    void update(float dt){
        sinceSeen += dt;
        // Out of sight: lose one star every 20s, clear search after 60s.
        if (sinceSeen > 20 && level > 0){ level--; sinceSeen = 0; }
        if (sinceSeen > 60) hasLastKnown = false;
    }
    bool searching() const { return level > 0 && hasLastKnown && sinceSeen > 3; }
};
} // namespace nova
