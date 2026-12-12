#pragma once
#include "Math.h"
#include <vector>
#include <string>
namespace nova {
struct StaticBox { Vec3 center, size; float color[4]; bool collider{true}; float rotX{0}, rotY{0}; int tex{0}; float uvScale{1.0f}; float emissive{0}; float emissiveNight{0}; }; // tex: Renderer TexId (0.6); emissive: constant glow (neon signs, 0.8); emissiveNight: glow scaled by night factor (lit windows)
struct Door {
    Vec3 hinge; float width{1.1f}, height{2.2f};
    float angle{0}, target{0}; bool open{false};
    Vec3 color{0.45f,0.3f,0.16f};
    std::string name{"门"};
    void update(float dt){ angle += (target-angle)*std::min(1.0f,dt*6.0f); }
    AABB box() const {
        float c=std::cos(angle), s=std::sin(angle);
        Vec3 mid{hinge.x + c*width*0.5f, hinge.y+height*0.5f, hinge.z - s*width*0.5f};
        Vec3 half{std::abs(c)*width*0.5f+0.06f, height*0.5f, std::abs(s)*width*0.5f+0.06f};
        return AABB::fromCenterHalf(mid, half);
    }
};
struct Vehicle {
    Vec3 pos{8,0,10}; float yaw{0}; float speed{0};
    float color[4]{0.8f,0.2f,0.15f,1};
    std::string type{"sedan"}; std::string name{"轿车"};
    float maxSpeed{22}; bool police{false}; bool traffic{false};
    float steerVis{0}; float wheelRot{0}; float hp{100}; bool headlights{false}; int colorIdx{-1};
    float doorOpen{0}; // 0.9.3: driver-door swing 0..1 during enter/exit animation
    // 0.9.3 collision boxes per type, rotated by yaw (old fixed axis-aligned
    // {1.0,0.6,2.1} box was wrong for bus/tram/ferry/moto and ignored heading,
    // so the player could clip through long vehicles parked sideways).
    Vec3 halfExtents() const {
        if(type=="bus") return {1.3f,1.8f,5.3f};
        if(type=="tram") return {1.2f,1.8f,4.6f};
        if(type=="ferry") return {3.1f,2.4f,8.1f};
        if(type=="moto") return {0.35f,0.6f,1.0f};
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
    void drive(float throttle, float steer, float brake, bool handbrake, float dt);
};
// 0.9.3: seagulls circling over the harbour (procedural, positions from time)
struct Gull { Vec3 center; float radius{60}; float height{26}; float phase{0}; float speed{0.25f}; };
struct Ped {
    Vec3 pos; float yaw{0}; float hp{100}; bool alive{true}; bool down{false};
    float downTimer{0}; bool hostile{false}; float shootCd{0}; float walkPhase{0};
    float tx{0}, tz{0}; float retarget{0}; float color[3]{0.7f,0.5f,0.4f}; float fleeTimer{0};
};
struct Loot {
    Vec3 pos; bool taken{false};
    std::string name; int value{500}; float w{1}; int gw{1}, gh{1}, rarity{0}; std::string icon{"📦"};
};
struct ShopZone { float x{0}, z{0}, r{4}; std::string type; std::string name; };
// 0.9.3: discarded item tossed from the player (arc, lands, becomes pickup loot)
struct Toss { Vec3 pos, vel; bool active{false}; float spin{0}; Loot loot; };
// 0.9.3 hit effects (stylised): blood spray particles + fading ground decals
struct Particle { Vec3 pos, vel; float life{0}; };
struct Decal { Vec3 pos; float life{0}; float size{1}; };
class World {
public:
    void build();
    void update(float dt);
    std::vector<AABB> colliders(bool includeCar) const;
    std::vector<StaticBox> boxes;
    std::vector<Door> doors;
    std::vector<Vehicle> vehicles;
    std::vector<Ped> peds;
    std::vector<Loot> loots;
    std::vector<ShopZone> shops;
    std::vector<Vec3> lamps;
    std::vector<Vec3> trafficLights;
    std::vector<Gull> gulls;   // 0.9.3 harbour seagulls
    std::vector<Toss> tosses;  // 0.9.3 discarded items in flight
    std::vector<Particle> particles; // 0.9.3 blood spray (capped, quality-gated spawns)
    std::vector<Decal> decals;       // 0.9.3 fading ground blood decals
    Vehicle policeCar;
    int drivingIdx{-1}; // index into vehicles, -1 on foot
    bool driving() const { return drivingIdx>=0; }
    Vehicle* curCar(){ return drivingIdx>=0?&vehicles[drivingIdx]:nullptr; }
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
