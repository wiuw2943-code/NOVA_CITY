#pragma once
// GtaGameplay.h — GTA3-benchmark gameplay logic missing from CGTE 1.0.
// Pure header, no Android/GL/World deps, host-testable
// (tools/test_gta_gameplay.cpp). ADDITIVE ONLY: nothing includes this yet;
// wiring points are listed at the bottom. Complements, not duplicates:
//   VehicleDamage.h  zone dents/doors/glass (but: no health-stage fire
//                    countdown unless fuelLeak, no wheel detachment, and
//                    Engine never calls dmg.update() so its explosion
//                    timer never ticks in-game)
//   NpcMind.h        emotion/memory (but movement = flee straight away
//                    from the player; peds never dodge oncoming traffic)
//   LaneRule.h       left-hand lane centre (but traffic is constant-speed,
//                    stops only by overlapping, lights are decoration)
//   WantedSystem     0..5 stars, +1/crime (but one homing policeCar, no
//                    spawn ring / roadblock / busted meter; GTA3 has 6)
#include <algorithm>
#include <cmath>
#include <limits>

namespace nova {
namespace gta {

inline float clampf_(float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); }
inline constexpr float kInf = std::numeric_limits<float>::infinity();

// ---------------------------------------------------------------------------
// 1) Vehicle condition, GTA3 style: one health pool drives visible stages
//    intact -> dented -> white smoke -> black smoke -> FIRE -> explosion
//    after a fixed burn countdown (GTA3: fire always explodes, leak or not;
//    driver gets a few seconds to bail). Wheels: intact -> flat (puncture)
//    -> detached after sustained driving on the flat. Stage/wheel state
//    feeds power / top-speed / grip / steering-pull multipliers.
// ---------------------------------------------------------------------------
enum class VehStage { Intact, Dented, WhiteSmoke, BlackSmoke, Fire, Exploded };
enum class WheelState { Intact, Flat, Detached };

struct VehicleCondition {
    float health{1000.0f};            // GTA3-ish pool; thresholds below
    static constexpr float kMaxHealth = 1000.0f;
    static constexpr float kFireSeconds = 6.0f;   // burn time before boom
    static constexpr float kFlatDetachMetres = 400.0f; // driving on a flat
    float fireTimer{-1.0f};           // >=0 while burning
    WheelState wheel[4]{WheelState::Intact, WheelState::Intact,
                        WheelState::Intact, WheelState::Intact}; // FL FR RL RR
    float flatMetres[4]{0, 0, 0, 0};
    bool justExploded{false};         // one-shot event, consume via takeExplosion()

    VehStage stage() const {
        if (health <= 0.0f) return VehStage::Exploded;
        if (health < 100.0f) return VehStage::Fire;
        if (health < 250.0f) return VehStage::BlackSmoke;
        if (health < 450.0f) return VehStage::WhiteSmoke;
        if (health < 700.0f) return VehStage::Dented;
        return VehStage::Intact;
    }
    bool burning() const { return stage() == VehStage::Fire; }
    bool drivable() const { return stage() != VehStage::Exploded; }
    bool takeExplosion() { bool e = justExploded; justExploded = false; return e; }

    // amount in health points (caller scales impact speed / bullet / fire).
    void applyDamage(float amount) {
        if (amount <= 0.0f || health <= 0.0f) return;
        health = std::max(0.0f, health - amount);
        if (health == 0.0f) { justExploded = true; fireTimer = -1.0f; }
        else if (burning() && fireTimer < 0.0f) fireTimer = kFireSeconds;
    }
    void puncture(int w) {
        if (w >= 0 && w < 4 && wheel[w] == WheelState::Intact) wheel[w] = WheelState::Flat;
    }
    // Pay'n'Spray / garage repair. Refuses a wreck (GTA3: exploded = gone).
    bool repair(float toHealth = kMaxHealth) {
        if (health <= 0.0f) return false;
        health = clampf_(toHealth, 1.0f, kMaxHealth);
        if (!burning()) fireTimer = -1.0f;
        for (int i = 0; i < 4; i++) { wheel[i] = WheelState::Intact; flatMetres[i] = 0; }
        return true;
    }
    // speed = |forward speed| m/s (flat wear only accrues while rolling).
    void update(float dt, float speed) {
        if (dt <= 0.0f) return;
        if (fireTimer >= 0.0f && health > 0.0f) {
            fireTimer -= dt;
            if (fireTimer <= 0.0f) { health = 0.0f; fireTimer = -1.0f; justExploded = true; }
        }
        for (int i = 0; i < 4; i++) {
            if (wheel[i] != WheelState::Flat) continue;
            flatMetres[i] += std::fabs(speed) * dt;
            if (flatMetres[i] >= kFlatDetachMetres) wheel[i] = WheelState::Detached;
        }
    }
    int wheelsLost() const { // flat + detached
        int n = 0; for (auto w : wheel) n += (w != WheelState::Intact) ? 1 : 0; return n;
    }
    float powerMultiplier() const {
        switch (stage()) {
            case VehStage::Exploded: return 0.0f;
            case VehStage::Fire:     return 0.35f; // limping, bail out now
            case VehStage::BlackSmoke: return 0.55f;
            case VehStage::WhiteSmoke: return 0.8f;
            default: return 1.0f;
        }
    }
    float topSpeedMultiplier() const {
        float m = powerMultiplier();
        for (auto w : wheel) {
            if (w == WheelState::Flat) m *= 0.85f;
            if (w == WheelState::Detached) m *= 0.6f; // grinding on the hub
        }
        return m;
    }
    float gripMultiplier() const {
        float m = 1.0f;
        for (auto w : wheel) {
            if (w == WheelState::Flat) m -= 0.15f;
            if (w == WheelState::Detached) m -= 0.25f;
        }
        return std::max(0.2f, m);
    }
    // -1..1, positive pulls right: the side that lost wheels drags.
    float steeringPull() const {
        auto drag = [](WheelState w) {
            return w == WheelState::Detached ? 0.30f : (w == WheelState::Flat ? 0.15f : 0.0f);
        };
        float left = drag(wheel[0]) + drag(wheel[2]);
        float right = drag(wheel[1]) + drag(wheel[3]);
        return clampf_(right - left, -1.0f, 1.0f); // right drag -> pulls right
    }
};

// ---------------------------------------------------------------------------
// 2) Pedestrian threat avoidance. NpcMind decides *feelings*; this decides
//    *feet*: an oncoming vehicle whose path corridor covers the ped inside
//    a time-to-collision window triggers a lateral dive out of the corridor
//    (GTA3 peds jump aside), a slow/stopped vehicle just makes them step
//    around, and a panic source (gunshot/explosion position) makes them
//    flee away from it for a few seconds. Output is a desired velocity the
//    caller integrates (collision with statics stays Physics.h's job).
// ---------------------------------------------------------------------------
enum class PedMode { Calm, StepAside, Dodge, Flee };

struct PedAvoidance {
    PedMode mode{PedMode::Calm};
    float dodgeT{0}, fleeT{0};
    float fleeDirX{1}, fleeDirZ{0};
    float dodgeDirX{0}, dodgeDirZ{0};

    struct Result { PedMode mode; float vx, vz; float ttc; }; // ttc=inf if none

    void onPanicSource(float pedX, float pedZ, float srcX, float srcZ, float seconds = 3.0f) {
        float dx = pedX - srcX, dz = pedZ - srcZ;
        float l = std::sqrt(dx * dx + dz * dz);
        if (l < 0.01f) { dx = 1; dz = 0; l = 1; }
        fleeDirX = dx / l; fleeDirZ = dz / l;
        fleeT = std::max(fleeT, seconds);
    }

    // threatHalfWidth: half width of vehicle + ped radius margin (m).
    Result update(float dt, float pedX, float pedZ,
                  float thX, float thZ, float thVx, float thVz,
                  float threatHalfWidth = 1.4f) {
        if (dodgeT > 0) dodgeT -= dt;
        if (fleeT > 0) fleeT -= dt;
        float relX = pedX - thX, relZ = pedZ - thZ;
        float thSpeed = std::sqrt(thVx * thVx + thVz * thVz);
        float ttc = kInf, lateral = 0.0f, along = 0.0f;
        if (thSpeed > 0.1f) {
            float fx = thVx / thSpeed, fz = thVz / thSpeed;   // threat forward
            along = relX * fx + relZ * fz;                    // >0 ahead of threat
            lateral = relX * -fz + relZ * fx;                 // signed, left of path
            if (along > 0.0f) ttc = along / thSpeed;
        }
        bool inCorridor = std::fabs(lateral) < threatHalfWidth && along > 0.0f;
        // Fast + about to be hit -> dive sideways, away from path centre.
        if (inCorridor && thSpeed > 4.0f && ttc < 1.2f) {
            float side = (lateral >= 0.0f) ? 1.0f : -1.0f;
            float fx = thVx / thSpeed, fz = thVz / thSpeed;
            dodgeDirX = -fz * side; dodgeDirZ = fx * side;    // perpendicular, outward
            dodgeT = std::max(dodgeT, 0.55f);
        }
        if (dodgeT > 0) {
            mode = PedMode::Dodge;
            return {mode, dodgeDirX * 5.5f, dodgeDirZ * 5.5f, ttc};
        }
        if (fleeT > 0) {
            mode = PedMode::Flee;
            return {mode, fleeDirX * 4.6f, fleeDirZ * 4.6f, ttc};
        }
        // Slow vehicle bearing down / stopped in the way: walk around it.
        float dist = std::sqrt(relX * relX + relZ * relZ);
        if (dist < 3.0f && (inCorridor || thSpeed <= 4.0f) && dist > 0.01f) {
            mode = PedMode::StepAside;
            float side = (lateral >= 0.0f) ? 1.0f : -1.0f;
            float px, pz;
            if (thSpeed > 0.1f) { px = -thVz / thSpeed * side; pz = thVx / thSpeed * side; }
            else { px = relX / dist; pz = relZ / dist; }
            return {mode, px * 1.8f, pz * 1.8f, ttc};
        }
        mode = PedMode::Calm;
        return {mode, 0.0f, 0.0f, ttc};
    }
};

// Crowd separation: push a ped out of another ped's personal space.
// Returns correction velocity to ADD to the ped's desired velocity.
inline void pedSeparation(float ax, float az, float bx, float bz,
                          float personalSpace, float& outVx, float& outVz) {
    float dx = ax - bx, dz = az - bz;
    float d2 = dx * dx + dz * dz;
    outVx = 0; outVz = 0;
    if (d2 >= personalSpace * personalSpace || d2 < 1e-6f) return;
    float d = std::sqrt(d2);
    float push = (personalSpace - d) / personalSpace * 2.0f; // m/s, max ~2
    outVx = dx / d * push; outVz = dz / d * push;
}

// ---------------------------------------------------------------------------
// 3) Traffic: signal cycle + car-following. World::update currently pins
//    traffic to a constant speed and stops it by overlap-backout; the four
//    trafficLights are renderer decoration with no state. This gives each
//    junction a real NS/EW cycle (green -> yellow -> all-red -> cross) and
//    each driver an IDM-flavoured controller: accelerate to cruise, keep a
//    speed-scaled gap to the leader, brake smoothly to a red stop line,
//    honk when boxed in behind a stopped leader. Caller feeds gap /
//    leaderSpeed / stop-line distance (kInf = none) and integrates speed.
// ---------------------------------------------------------------------------
enum class LightColor { Red, Yellow, Green };
enum class Axis { NS, EW };

struct TrafficLight {
    float greenSec{14.0f}, yellowSec{3.0f}, allRedSec{1.0f};
    float t{0.0f}; // seconds into cycle
    float cycleSec() const { return 2.0f * (greenSec + yellowSec + allRedSec); }
    void update(float dt) {
        t = std::fmod(t + dt, cycleSec());
        if (t < 0) t += cycleSec();
    }
    LightColor colorFor(Axis axis) const {
        float half = greenSec + yellowSec + allRedSec;
        float local = (axis == Axis::NS) ? t : std::fmod(t + half, cycleSec());
        if (local < greenSec) return LightColor::Green;
        if (local < greenSec + yellowSec) return LightColor::Yellow;
        return LightColor::Red; // all-red + cross green/yellow
    }
    // Yellow dilemma: stop only if comfortable braking reaches the line.
    bool mustStop(Axis axis, float distToStop, float speed) const {
        LightColor c = colorFor(axis);
        if (c == LightColor::Green) return false;
        if (c == LightColor::Red) return true;
        float brakeDist = speed * speed / (2.0f * 3.0f); // 3 m/s^2 comfort
        return distToStop > brakeDist + 1.0f;
    }
};

struct TrafficBrain {
    float cruise{12.0f};       // m/s desired (matches World's 12 m/s cars)
    float speed{0.0f};
    float blockedT{0.0f};
    bool brakeLight{false};
    bool honk{false};          // one-frame pulse

    static constexpr float kAccel = 2.2f, kBrake = -6.0f, kComfortBrake = -3.2f;
    float desiredGap() const { return 2.5f + speed * 0.9f; } // bumper-bumper

    // gap: bumper-to-bumper metres to leader (kInf = clear road).
    // stopDist: metres to a stop line that must be obeyed (kInf = none /
    // green). Returns acceleration applied this step.
    float update(float dt, float gap, float leaderSpeed, float stopDist) {
        honk = false;
        float target = cruise;
        // Leader: match speed early enough to hold the desired gap.
        if (gap < kInf * 0.5f) {
            float room = gap - 2.0f;                    // keep 2 m at standstill
            float followCap = leaderSpeed + std::sqrt(std::max(0.0f, 2.0f * 2.5f * std::max(0.0f, room)));
            if (gap < desiredGap()) followCap = std::min(followCap, leaderSpeed);
            target = std::min(target, std::max(0.0f, followCap));
            if (gap < 1.2f) target = 0.0f;              // tailgate: full stop
        }
        // Red/yellow stop line: sqrt profile -> smooth arrival at the line.
        if (stopDist < kInf * 0.5f) {
            float room = std::max(0.0f, stopDist - 0.8f);
            target = std::min(target, std::sqrt(2.0f * 2.5f * room));
            if (stopDist < 0.8f) target = 0.0f;
        }
        float accel;
        if (target > speed) accel = std::min(kAccel, (target - speed) / std::max(dt, 1e-3f));
        else accel = std::max(kBrake, (target - speed) / std::max(dt, 1e-3f));
        // Never let comfort braking be exceeded unless gap is critical.
        if (accel < kComfortBrake && gap > 3.0f && stopDist > 3.0f) accel = kComfortBrake;
        speed = std::max(0.0f, speed + accel * dt);
        brakeLight = accel < -0.4f;
        // Boxed in behind a stopped leader -> honk after 3 s (GTA flavour).
        if (speed < 0.5f && gap < desiredGap() + 2.5f && leaderSpeed < 0.5f) {
            blockedT += dt;
            if (blockedT >= 3.0f) { honk = true; blockedT = 0.0f; }
        } else blockedT = 0.0f;
        return accel;
    }
};

// ---------------------------------------------------------------------------
// 4) Wanted director, GTA3 scale: heat points -> 0..6 stars (existing
//    WantedSystem caps at 5 and every crime is +1 star). Crime severity
//    differs, unwitnessed crime counts for less, stars flash and decay
//    while unseen (modernisation; GTA3 only cleared via bribe/respray,
//    both provided), and a spawn plan replaces the single homing policeCar:
//    how many units, ring distance (off-screen but close), roadblock /
//    helicopter / SWAT / FBI / army tiers, despawn radius, and a busted
//    meter that only fills when police are close AND the player is slow.
// ---------------------------------------------------------------------------
enum class Crime { HitPedestrian, KillPedestrian, HitVehicle, StealVehicle,
                   Assault, Gunfire, KillPolice, ExplodeVehicle };
inline float crimeHeat(Crime c) {
    switch (c) {
        case Crime::HitPedestrian: return 45.0f;
        case Crime::KillPedestrian: return 90.0f;
        case Crime::HitVehicle: return 25.0f;
        case Crime::StealVehicle: return 40.0f;
        case Crime::Assault: return 50.0f;
        case Crime::Gunfire: return 60.0f;
        case Crime::KillPolice: return 160.0f;
        case Crime::ExplodeVehicle: return 120.0f;
    }
    return 0.0f;
}

struct SpawnPlan {
    int policeCars{0}, footPolice{0};
    bool roadblock{false}, helicopter{false}, swat{false}, fbi{false}, army{false};
    float spawnDistMin{55.0f}, spawnDistMax{90.0f}; // ring around player
    float despawnDist{150.0f};
    float respawnCooldownSec{4.0f};
};

struct WantedDirector {
    float heat{0.0f};
    float unseenT{0.0f};
    float bustedMeter{0.0f}; // 0..1
    // Heat needed per star (index = stars). GTA3 escalates non-linearly.
    static constexpr float kStarHeat[7] = {0, 40, 130, 300, 550, 900, 1400};

    int stars() const {
        int s = 0;
        for (int i = 1; i <= 6; i++) if (heat >= kStarHeat[i]) s = i;
        return s;
    }
    bool flashing() const { return stars() > 0 && unseenT > 4.0f; } // losing them
    void addCrime(Crime c, bool witnessed) {
        heat = std::min(kStarHeat[6] + 400.0f,
                        heat + crimeHeat(c) * (witnessed ? 1.0f : 0.25f));
        if (witnessed) unseenT = 0.0f;
    }
    void onSeen() { unseenT = 0.0f; }
    // Police bribe pickup: one star off. Respray: clear, only while unseen.
    void bribe() {
        int s = stars();
        if (s > 0) heat = (s >= 2) ? kStarHeat[s - 1] : 0.0f;
    }
    bool respray() {
        if (unseenT < 2.0f && stars() > 0) return false; // they saw you enter
        heat = 0.0f; bustedMeter = 0.0f;
        return true;
    }
    void clear() { heat = 0.0f; unseenT = 0.0f; bustedMeter = 0.0f; }

    // seen: any police/witness currently has eyes on the player.
    void update(float dt, bool seen) {
        if (seen) { unseenT = 0.0f; return; }
        unseenT += dt;
        if (unseenT > 5.0f && heat > 0.0f) {
            // Decay accelerates the longer you stay hidden; high stars
            // still take minutes, 1 star sheds in ~half a minute.
            float rate = 4.0f + std::min(20.0f, (unseenT - 5.0f) * 0.5f);
            heat = std::max(0.0f, heat - rate * dt);
        }
    }
    SpawnPlan plan() const {
        SpawnPlan p;
        switch (stars()) {
            case 0: break;
            case 1: p.policeCars = 1; p.footPolice = 1; break;
            case 2: p.policeCars = 2; p.footPolice = 2; break;
            case 3: p.policeCars = 3; p.footPolice = 2;
                    p.roadblock = true; p.helicopter = true; break;
            case 4: p.policeCars = 4; p.footPolice = 4;
                    p.roadblock = true; p.helicopter = true; p.swat = true; break;
            case 5: p.policeCars = 5; p.footPolice = 4;
                    p.roadblock = true; p.helicopter = true; p.swat = true; p.fbi = true; break;
            default: p.policeCars = 6; p.footPolice = 6;
                    p.roadblock = true; p.helicopter = true; p.swat = true;
                    p.fbi = true; p.army = true; break;
        }
        if (stars() >= 4) { p.spawnDistMin = 45.0f; p.respawnCooldownSec = 2.5f; }
        return p;
    }
    // Deterministic ring spawn point; caller snaps to nearest road node
    // (NavGraph::nearestNode) and rejects points in view / in water.
    static void spawnPoint(float px, float pz, float angleRad, float dist,
                           float& outX, float& outZ) {
        outX = px + std::sin(angleRad) * dist;
        outZ = pz + std::cos(angleRad) * dist;
    }
    // Busted only when cornered slow; driving fast past police never busts.
    // Returns true on the frame the meter fills.
    bool updateBusted(float dt, float nearestPoliceDist, float playerSpeed,
                      bool inVehicle) {
        float speedLimit = inVehicle ? 2.0f : 1.0f;
        if (stars() > 0 && nearestPoliceDist < 6.0f && playerSpeed < speedLimit)
            bustedMeter += dt / 2.5f;      // ~2.5 s pinned -> busted
        else
            bustedMeter -= dt / 1.5f;
        bustedMeter = clampf_(bustedMeter, 0.0f, 1.0f);
        return bustedMeter >= 1.0f;
    }
};

} // namespace gta
} // namespace nova

// Wiring points (not done here, additive header only):
// 1. VehicleCondition: add `gta::VehicleCondition cond;` beside Vehicle::dmg
//    in World.h; Engine crash sites call cond.applyDamage(impact*k) and
//    cond.puncture(wheel) on spike/bullet; per-frame cond.update(dt,
//    |car->fwdSpeed()|) — this also fixes dmg.update() never being called
//    (call both); drive() throttle *= cond.powerMultiplier(), grip *=
//    cond.gripMultiplier(), steer += cond.steeringPull(); Renderer reads
//    stage() for smoke/fire sprites, wheel[] to hide detached wheels;
//    cond.takeExplosion() -> explosion particles + hp=0 + wanted crime.
// 2. PedAvoidance: add to Ped beside mind; Engine::updatePeds feeds the
//    nearest moving vehicle (or player car) and, when mode != Calm, uses
//    Result velocity instead of wander/flee velocity; gunshot/explosion
//    handlers call onPanicSource(). Fixes peds standing in the road.
// 3. Traffic: one TrafficLight per junction in World (replace bare
//    trafficLights positions), TrafficBrain per traffic Vehicle; World::
//    update computes gap to leader ahead on same lane + stopDist when
//    light.mustStop(), sets v.speed = brain.speed instead of constant 12,
//    brakeLight -> Renderer tail-light emissive, honk -> sound event.
//    Removes overlap-backout as the normal stopping mechanism.
// 4. WantedDirector: replace/augment wantedSys_ + wanted_ (two sources of
//    truth today: car-hit-ped bumps wanted_ only, busted zeroes wanted_
//    but level restores it next updatePolice). Crimes call addCrime();
//    updatePolice spawns/despawns units per plan() at spawnPoint() snapped
//    via NavGraph, roadblock ahead of player heading at 3+ stars;
//    updateBusted() replaces the dist<3 instant-bust timer.
