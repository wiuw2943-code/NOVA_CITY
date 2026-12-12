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
    AABB box() const { return AABB::fromCenterHalf({pos.x,0.6f,pos.z},{1.0f,0.6f,2.1f}); }
    void drive(float throttle, float steer, float brake, bool handbrake, float dt);
};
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
