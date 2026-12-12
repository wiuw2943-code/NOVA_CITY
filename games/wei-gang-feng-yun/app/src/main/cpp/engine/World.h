#pragma once
#include "Math.h"
#include "Chunk.h"
#include "NpcMind.h" // NEXT-GEN GTA4-style NPC mind
#include "VehicleDamage.h" // NEXT-GEN GTA4-style vehicle damage
#include "WheelPhysics.h" // NEXT-GEN per-wheel suspension (WheelCollider/Chaos/VehicleBody3D equiv)
#include <vector>
#include <string>
namespace nova {
struct StaticBox { Vec3 center, size; float color[4]; bool collider{true}; float rotX{0}, rotY{0}; int tex{0}; float uvScale{1.0f}; float emissive{0}; float emissiveNight{0}; float mat{0}; }; // tex: Renderer TexId (0.6); emissive: constant glow (neon signs, 0.8); emissiveNight: glow scaled by night factor (lit windows); mat (0.9.4): 0 default, 1 glass, 2 concrete-rough, 3 asphalt/puddle, 4 water
struct Door {
    Vec3 hinge; float width{1.1f}, height{2.2f};
    float angle{0}, target{0}; bool open{false};
    float angVel{0}; // 0.9.4: swing momentum (spring-damper toward target, overshoots + settles)
    Vec3 color{0.45f,0.3f,0.16f};
    std::string name{"门"};
    // 0.9.4: damped spring (k=42, c=7) replaces the old exponential approach so
    // doors swing with momentum, overshoot slightly and settle. Push impulses
    // (player walking into the panel) add to angVel. Still substepped by
    // World::update (<=1/60 chunks) so a fast swing cannot snap through the
    // player; the door AABB collides at every angle (0.8.1 rule kept).
    void update(float dt){
        float acc = (target - angle) * 42.0f - angVel * 7.0f;
        angVel += acc * dt;
        angle += angVel * dt;
        if (std::abs(target - angle) < 0.002f && std::abs(angVel) < 0.02f) { angle = target; angVel = 0; }
        angle = clampf(angle, -0.25f, 2.1f);
    }
    AABB box() const {
        float c=std::cos(angle), s=std::sin(angle);
        Vec3 mid{hinge.x + c*width*0.5f, hinge.y+height*0.5f, hinge.z - s*width*0.5f};
        Vec3 half{std::abs(c)*width*0.5f+0.06f, height*0.5f, std::abs(s)*width*0.5f+0.06f};
        return AABB::fromCenterHalf(mid, half);
    }
};
struct Vehicle {
    Vec3 pos{8,0,10}; float yaw{0}; float speed{0};
    // 0.9.4 vehicle physics: world-space velocity vector (drift = lateral part),
    // yaw spin from off-centre impacts, and a spring suspension (pitch/roll/bounce).
    Vec3 vel{};          // m/s, world XZ (y unused; ground height drives pos.y)
    float yawVel{0};     // rad/s spin imparted by collisions / handbrake slides
    float suspPitch{0}, suspRoll{0}, suspY{0};       // rendered body attitude (rad, rad, m)
    float suspPitchV{0}, suspRollV{0}, suspYV{0};    // spring velocities
    float groundY{0};    // sampled ground height under the car (Engine updates)
    float prevFwd{0};    // last frame forward speed (accel -> pitch)
    float color[4]{0.8f,0.2f,0.15f,1};
    std::string type{"sedan"}; std::string name{"轿车"};
    float maxSpeed{22}; bool police{false}; bool traffic{false};
    float steerVis{0}; float wheelRot{0}; float hp{100}; bool headlights{false}; int colorIdx{-1};
    float doorOpen{0}; // 0.9.3: driver-door swing 0..1 during enter/exit animation
    VehicleDamage dmg; // NEXT-GEN zone damage (hp kept for save compat)
    WheelPhysics wheels; // NEXT-GEN per-wheel suspension/grip
    float dwellT{0}; int lastStop{-1}; // 0.9.4 tram/ferry timetable dwell at stops
    // 0.9.3 collision boxes per type, rotated by yaw (old fixed axis-aligned
    // {1.0,0.6,2.1} box was wrong for bus/tram/ferry/moto and ignored heading,
    // so the player could clip through long vehicles parked sideways).
    // 0.9.5 mass per type for vehicle-vehicle momentum exchange.
    float massKg() const {
        if(type=="bus") return 9000.0f;
        if(type=="tram") return 14000.0f;
        if(type=="ferry") return 30000.0f;
        if(type=="moto") return 180.0f;
        if(type=="minibus") return 2800.0f; // HK slice 2: public light bus
        if(type=="pickup") return 1900.0f;
        if(type=="suv") return 1700.0f;
        return 1200.0f; // sedan/taxi/police
    }
    Vec3 halfExtents() const {
        if(type=="bus") return {1.3f,1.8f,5.3f};
        if(type=="tram") return {1.2f,1.8f,4.6f};
        if(type=="ferry") return {3.1f,2.4f,8.1f};
        if(type=="moto") return {0.35f,0.6f,1.0f};
        if(type=="minibus") return {1.0f,1.0f,2.6f}; // HK slice 2: public light bus
        if(type=="pickup") return {0.95f,0.7f,2.35f};
        if(type=="suv") return {0.95f,0.85f,2.15f};
        return {0.92f,0.65f,2.12f}; // sedan/taxi/police
    }
    AABB box() const {
        Vec3 h=halfExtents();
        float c=std::abs(std::cos(yaw)), s=std::abs(std::sin(yaw));
        Vec3 rh{h.x*c+h.z*s, h.y, h.x*s+h.z*c}; // AABB of the yaw-rotated box
        return AABB::fromCenterHalf({pos.x,h.y,pos.z}, rh);
    }
    // grip: 1.0 dry, ~0.62 wet (rain). Default keeps old host-test calls valid.
    void drive(float throttle, float steer, float brake, bool handbrake, float dt, float grip = 1.0f);
    // 0.9.4: forward/lateral velocity split in the car frame (drift model).
    Vec3 fwdVec() const { return {std::sin(yaw), 0, std::cos(yaw)}; }
    Vec3 rightVec() const { return {-std::cos(yaw), 0, std::sin(yaw)}; }
    float fwdSpeed() const { return dot(vel, fwdVec()); }
    float latSpeed() const { return dot(vel, rightVec()); }
};
// 0.9.4 dynamic props: pushable/knockable street furniture with velocity,
// friction, restitution, spin/tilt and sleep. kind: 0 crate, 1 barrel,
// 2 traffic cone, 3 bin. Props never join the static collider list (the
// player pushes through them); heavy crates still slow a car that hits them.
struct Prop {
    Vec3 pos, vel;
    Vec3 half{0.4f,0.4f,0.4f};
    float yaw{0}, yawVel{0};
    float tiltX{0}, tiltZ{0}, tiltVX{0}, tiltVZ{0};
    float tipTarget{0};      // cones stay tipped (~1.35 rad) once knocked hard
    float mass{10};          // kg (push/impact feel)
    float restitution{0.3f};
    int kind{0};
    float color[3]{0.6f,0.45f,0.28f};
    bool sleeping{true};
    float sleepT{0};
    bool inWater{false};
    AABB box() const { return AABB::fromCenterHalf({pos.x, pos.y + half.y, pos.z}, half); }
};
// 0.9.3: seagulls circling over the harbour (procedural, positions from time)
struct Gull { Vec3 center; float radius{60}; float height{26}; float phase{0}; float speed{0.25f}; };
struct Ped {
    Vec3 pos; float yaw{0}; float hp{100}; bool alive{true}; bool down{false};
    float downTimer{0}; bool hostile{false}; float shootCd{0}; float walkPhase{0};
    float ragdollT{0}; float ragdollSeed{0}; // 0.9.4: limp-flail timer/phase after death
    float tx{0}, tz{0}; float retarget{0}; float color[3]{0.7f,0.5f,0.4f}; float fleeTimer{0};
    int team{0};            // 0.9.8 arena: 0 = team A / neutral, 1 = team B target
    bool steveStyle{false}; // 0.9.8 arena: blue-shirt blocky-man target (original procedural homage)
    NpcMind mind; // NEXT-GEN emotion/memory/utility state
};
// 0.9.9 mobs (original blocky animals/hostiles, Minecraft-inspired concepts).
// kind: 0 pig, 1 cow, 2 sheep (passive), 3 zombie-like, 4 skeleton-like (hostile).
struct Mob {
    Vec3 pos; float yaw{0}; float hp{10}; int kind{0}; bool alive{true};
    float walkPhase{0}; float tx{0}, tz{0}; float retarget{0}; float atkCd{0};
    float hurtT{0}; // red flash timer
};
struct Loot {
    Vec3 pos; bool taken{false};
    std::string name; int value{500}; float w{1}; int gw{1}, gh{1}, rarity{0}; std::string icon{"📦"};
};
struct ShopZone { float x{0}, z{0}, r{4}; std::string type; std::string name; };
// HK slice 4: dynamic roller shutter over a shop door (drawn per-frame by
// Renderer like doors; static batch boxes cannot toggle). open01: 0 down
// (closed) .. 1 rolled up (open), driven by ShopHours in World::update.
struct ShopShutter { Vec3 pos; float w{1.6f}, h{2.2f}; int kind{2}; float open01{1}; };
// 0.9.3: discarded item tossed from the player (arc, lands, becomes pickup loot)
struct Toss { Vec3 pos, vel; bool active{false}; float spin{0}; Loot loot; };
// 0.9.3 hit effects (stylised): blood spray particles + fading ground decals
// 0.9.4: kind 0 blood, 1 shell casing (bounces), 2 impact debris (bounces),
// 3 water splash. Gravity + ground bounce handled in World::update.
struct Particle { Vec3 pos, vel; float life{0}; int kind{0}; float spin{0}; };
struct Decal { Vec3 pos; float life{0}; float size{1}; int kind{0}; float yaw{0}; }; // 0 blood, 1 tire skid (0.9.4)
// 0.9.5 rounded static geometry (visual only; colliders stay AABB boxes).
// kind 0 = sphere, 1 = cylinder (Y axis). Drawn per-frame with distance
// culling by Renderer (low segment counts, Kirin 985 safe).
struct Round { Vec3 pos; Vec3 scale{1,1,1}; float color[4]{1,1,1,1}; int kind{0}; float emissive{0}; };
class World {
public:
    // 0.9.8: default playable map is the central-duel arena ("中央对掏场"):
    // one central building, two symmetric spawn sides, only simple houses as
    // cover (user: too many houses, they block the view). The Hong Kong world
    // stays in source as buildHongKong() (dormant, not default) so nothing is lost.
    bool arenaMode{false}; // NEXT-GEN: arena removed, kept false for compatibility
    bool flatMode{false}; // kept false for compat (flat test world removed; HK-only base)
    int houseCount{0};            // house/building objects in CURRENT build (test_098 compares modes)
    Vec3 spawnA{0,0,-42};         // arena team-A spawn (open ground, faces central building)
    Vec3 spawnB{0,0,42};          // arena team-B spawn (mirrored)
    static constexpr const char* MAP_NAME = "香港"; // 2026-12-05: HK-only base (arena name retired)
    void build();
    void buildHongKong();
    void update(float dt);
    std::vector<AABB> colliders(bool includeCar) const;
    std::vector<AABB> extraColliders; // 0.9.9: glTF instance AABBs (registered by Engine)
    std::vector<AABB> boundsColliders; // 0.9.9: invisible world bounds (flat test world perimeter)
    std::vector<StaticBox> boxes;
    std::vector<Door> doors;
    std::vector<Vehicle> vehicles;
    std::vector<Ped> peds;
    std::vector<Mob> mobs; // 0.9.9 flat-world animals + night hostiles
    std::vector<Loot> loots;
    std::vector<ShopZone> shops;
    std::vector<ShopShutter> shutters; // HK slice 4: shop door shutters
    float shopDayTime{10.0f};          // HK slice 4: set by Engine each step
    float trafficDensity{1.0f};        // HK slice 4: rush factor from Engine
    std::vector<Vec3> lamps;
    std::vector<Vec3> trafficLights;
    std::vector<Gull> gulls;   // 0.9.3 harbour seagulls
    std::vector<Toss> tosses;  // 0.9.3 discarded items in flight
    std::vector<Particle> particles; // 0.9.3 blood spray (capped, quality-gated spawns)
    std::vector<Decal> decals;       // 0.9.3 fading ground blood decals
    std::vector<Prop> props;         // 0.9.4 dynamic props (pushable street furniture)
    std::vector<Round> rounds;       // 0.9.5 rounded static geometry (visual only)
    // 0.9.4 water: harbour (z -500..500) + south sea (z>1600). Shore wading only;
    // seawalls still block deep-water entry (documented honestly in README).
    static constexpr float WATER_Y = 0.05f;
    // 0.9.8: arena has no water; the old static harbour test would have put
    // the whole arena "underwater", so it is mode-aware now.
    bool inWaterRect(float x, float z) const {
        (void)x;
        if (arenaMode) return false;
        if (x > -270.0f && x < -30.0f && z > -1055.0f && z < -945.0f) return true; // NEXT-GEN Bihu lake
        return (z > -500.0f && z < 500.0f) || z > 1595.0f;
    }
    // 0.9.4 prop physics step. cols = static colliders (+doors); player/car
    // interaction impulses applied here. Props >80m from the player sleep.
    void updateProps(float dt, const std::vector<AABB>& cols, Vec3 playerPos, Vec3 playerVel,
                     const Vehicle* car);
    void addProp(float x, float z, int kind);
    // 0.9.6 CGTE chunk ticking tiers: PERMANENT chunks (spawn + shops) always
    // tick; ACTIVE full tick; SEMI tick every 4th frame (4x dt); UNLOADED
    // frozen in place (state preserved, resumes on return). Engine sets
    // chunkPlayerPos each step. Radii from ChunkConfig (quality-scaled in Engine).
    ChunkManager chunks;
    Vec3 chunkPlayerPos{};
    int tickFrame{0};
    Vehicle policeCar;
    int drivingIdx{-1}; // index into vehicles, -1 on foot
    bool driving() const { return drivingIdx>=0; }
    Vehicle* curCar(){ return (drivingIdx>=0&&drivingIdx<(int)vehicles.size())?&vehicles[drivingIdx]:nullptr; }
    Door* nearestDoor(Vec3 p, float maxDist);
    int nearestVehicle(Vec3 p, float maxDist);
    int nearestLoot(Vec3 p, float maxDist);
    int nearestShop(Vec3 p, float maxDist);
private:
    void building(float x, float z, float w, float d, float h, float r, float g, float b, bool withDoor, const char* name);
    void box(Vec3 c, Vec3 s, float r, float g, float b, bool col=true);
    void boxR(Vec3 c, Vec3 s, float r, float g, float b, float rotX, float rotY, bool col=false);
    void addLoot(float x,float z,const char* n,int v,float w,int gw,int gh,int r,const char* ic);
};
}
