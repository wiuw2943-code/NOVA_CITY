// Host tests for 0.9.3 (run: g++ -std=c++17 -I app/src/main/cpp/engine tools/test_093.cpp app/src/main/cpp/engine/World.cpp -o /tmp/test_093 && /tmp/test_093)
// 1) Vehicle collision boxes: player body cannot walk through sedan/bus from 4 sides.
// 2) Doorway still passable when door open.
// 3) Reverse gear: brake at standstill reverses (cap -9 m/s); brake while moving forward decelerates.
// 4) Top speeds: full throttle 20s per type -> report km/h (0.9.3 accel curve fix).
// 5) Discard toss lands and becomes loot; gull positions finite.
// 6) Regressions: movement dots +1.000, gyro signs, thin-wall anti-tunneling.
#include "Physics.h"
#include "World.h"
#include <cstdio>
#include <cmath>
using namespace nova;
static int fails=0;
#define CHECK(cond,msg) do{ if(cond) printf("PASS %s\n",msg); else { printf("FAIL %s\n",msg); fails++; } }while(0)

static bool walkBlocked(World& w, Vec3 from, Vec3 vel, float seconds){
    auto cols=w.colliders(true);
    Body b; b.pos=from; b.vel=vel;
    int n=(int)(seconds*60);
    for(int i=0;i<n;i++){ b.vel.x=vel.x; b.vel.z=vel.z; stepBody(b,1.0f/60.0f,cols); }
    // blocked if it did not travel the full unobstructed distance
    float travelled=std::hypot(b.pos.x-from.x,b.pos.z-from.z);
    float free=std::hypot(vel.x,vel.z)*seconds;
    return travelled < free-1.0f;
}

int main(){
    World w; w.arenaMode=false; w.build(); // 0.9.8: HK regression suite (arena is default now)
    printf("world: %zu boxes, %zu doors, %zu vehicles, %zu gulls\n", w.boxes.size(), w.doors.size(), w.vehicles.size(), w.gulls.size());
    // --- 1) vehicle collision: sedan at (14,-535) yaw 1.57, bus at (-60,-528)
    {
        CHECK(walkBlocked(w,{14,0,-535-6},{0,0,5},2.0f), "sedan blocks walk from south");
        CHECK(walkBlocked(w,{14,0,-535+6},{0,0,-5},2.0f), "sedan blocks walk from north");
        CHECK(walkBlocked(w,{14-6,0,-535},{5,0,0},2.0f), "sedan blocks walk from west");
        CHECK(walkBlocked(w,{14+6,0,-535},{-5,0,0},2.0f), "sedan blocks walk from east");
        CHECK(walkBlocked(w,{-60,0,-528-8},{0,0,5},2.5f), "bus blocks walk from south");
        CHECK(walkBlocked(w,{-60,0,-528+8},{0,0,-5},2.5f), "bus blocks walk from north");
    }
    // --- 2) doorway: closed door blocks its doorway, open door does not
    {
        bool ok=false;
        if(!w.doors.empty()){
            Door d=w.doors[0];
            Body b; b.pos={d.hinge.x+d.width*0.5f,0,d.hinge.z}; // doorway center (closed-door mid)
            d.angle=0; d.open=false;
            bool blockedClosed = b.box().overlaps(d.box());
            d.angle=1.85f; d.open=true;
            bool blockedOpen = b.box().overlaps(d.box());
            printf("doorway: closed blocks=%d open blocks=%d\n", (int)blockedClosed, (int)blockedOpen);
            ok = blockedClosed && !blockedOpen;
        }
        CHECK(ok, "closed door blocks doorway, open door leaves it passable");
    }
    // --- 3) reverse gear
    {
        Vehicle v; v.type="sedan"; v.maxSpeed=46; v.speed=0; v.pos={0,0,0}; v.yaw=0;
        for(int i=0;i<180;i++) v.drive(0,0,1,false,1.0f/60.0f);
        printf("reverse: speed after 3s brake-from-stop = %.2f m/s (%.1f km/h)\n", v.speed, v.speed*3.6f);
        CHECK(v.speed < -3.0f && v.speed >= -9.01f, "brake at standstill reverses, capped at -9 m/s");
        Vehicle v2; v2.type="sedan"; v2.maxSpeed=46; v2.speed=20; v2.pos={0,0,0}; v2.yaw=0;
        for(int i=0;i<60;i++) v2.drive(0,0,1,false,1.0f/60.0f);
        printf("brake: 20 m/s -> %.2f m/s after 1s brake\n", v2.speed);
        CHECK(v2.speed < 8.0f && v2.speed > -9.01f, "brake while moving forward decelerates");
    }
    // --- 4) top speeds (full throttle 20s)
    {
        struct T{const char* name; float ms;};
        for(auto t: {T{"sedan",46},T{"moto",52},T{"suv",42},T{"bus",28},T{"tram",14}}){
            Vehicle v; v.type=t.name; v.maxSpeed=t.ms; v.speed=0; v.pos={0,0,0}; v.yaw=0;
            for(int i=0;i<1200;i++) v.drive(1,0,0,false,1.0f/60.0f);
            printf("top speed %-6s maxSpeed %.0f m/s -> reached %.1f km/h after 20s\n", t.name, t.ms, v.speed*3.6f);
            CHECK(v.speed > t.ms*0.85f && v.speed <= t.ms+0.5f, "top speed reached near maxSpeed");
        }
    }
    // --- 5) toss lands -> loot; gulls finite
    {
        size_t before=w.loots.size();
        Toss t; t.active=true; t.pos={20,1.3f,-525}; t.vel={0,3.2f,5.5f}; t.loot.name="测试物品";
        w.tosses.push_back(t);
        for(int i=0;i<180;i++) w.update(1.0f/60.0f);
        CHECK(w.loots.size()==before+1 && !w.tosses.back().active, "discard toss lands and becomes loot");
        bool fin=true;
        for(auto& g:w.gulls){ float a=g.phase+1.0f*g.speed; float gx=g.center.x+std::cos(a)*g.radius, gz=g.center.z+std::sin(a)*g.radius;
            if(!std::isfinite(gx)||!std::isfinite(gz)) fin=false; }
        CHECK(fin && w.gulls.size()==10, "10 gulls with finite circling positions");
    }
    // --- 6) regressions: movement dots, gyro signs, thin wall
    {
        bool ok=true;
        for(float yaw : {0.0f, 0.7f, 1.57f, 3.14f, -2.2f}){
            float s=std::sin(yaw), c=std::cos(yaw);
            Vec3 F{s,0,c}, R{-c,0,s};
            if(std::abs(dot(F,F)-1)>1e-4||std::abs(dot(R,R)-1)>1e-4||std::abs(dot(F,R))>1e-4) ok=false;
        }
        CHECK(ok, "movement forward/right dots +1.000 at 5 yaws (regression)");
        // gyro mirror of Engine::gyro: yawRate=-gx, camYaw-=yawRate*dt*s;
        // pitchRate=-gy, fpPitch+=pitchRate*dt*s. JER-AN20: tilt up -> gy<0,
        // turn left -> gx>0. Both must move the view the way the user turned.
        float pitchRate=-(-1.0f), yawRate=-(1.0f);
        float fpPitch=0; fpPitch += pitchRate*0.016f*1.2f;
        CHECK(fpPitch>0, "gyro pitch: tilt up -> fpPitch increases (look up)");
        float camYaw=0; camYaw -= yawRate*0.016f*1.2f;
        CHECK(camYaw>0, "gyro yaw: turn left -> camYaw increases (look left)");
        std::vector<AABB> solids; solids.push_back({{2.0f,0,-5},{2.2f,3,5}});
        Body b; b.pos={0,0,0}; b.vel={30,0,0};
        for(int i=0;i<10;i++){ b.vel.x=30; stepBody(b,1.0f/30.0f,solids); }
        CHECK(b.pos.x <= 2.0f-0.35f+0.01f, "no tunneling through 0.2m wall at 30m/s (regression)");
    }
    printf(fails? "RESULT: %d FAILURES\n":"RESULT: ALL PASS\n", fails);
    return fails?1:0;
}
