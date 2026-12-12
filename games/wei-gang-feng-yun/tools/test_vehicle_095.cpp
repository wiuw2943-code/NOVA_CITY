// Host tests for 0.9.5 vehicle-vehicle collision (run: g++ -std=c++17 -I app/src/main/cpp/engine tools/test_vehicle_095.cpp app/src/main/cpp/engine/World.cpp app/src/main/cpp/engine/Skeleton.cpp -o /tmp/test_vehicle_095 && /tmp/test_vehicle_095)
// Covers: head-on impact (no interpenetration, momentum conserved, both
// damaged, pushed car moves), side impact (spin imparted), pushed parked car
// rolls with friction and stops (World::update), traffic car stops instead
// of passing through a parked car (World::update).
// The resolve function below mirrors Engine.cpp's 0.9.5 vehicle-vehicle
// block line-for-line (same math, same constants).
#include "World.h"
#include "Physics.h"
#include <cstdio>
#include <cmath>
using namespace nova;
static int fails=0;
#define CHECK(cond,msg) do{ if(cond) printf("PASS %s\n",msg); else { printf("FAIL %s\n",msg); fails++; } }while(0)

// Mirror of the Engine.cpp resolve (returns impact speed, 0 if none).
static float resolveVV(Vehicle& car, Vehicle& ov){
    AABB a = car.box(), b = ov.box();
    if (!a.overlaps(b)) return 0;
    float px1=a.max.x-b.min.x, px2=b.max.x-a.min.x;
    float pz1=a.max.z-b.min.z, pz2=b.max.z-a.min.z;
    float m=std::min(std::min(px1,px2),std::min(pz1,pz2));
    Vec3 nrm{0,0,0}; float pen=m;
    if(m==px1) nrm={-1,0,0}; else if(m==px2) nrm={1,0,0};
    else if(m==pz1) nrm={0,0,-1}; else nrm={0,0,1};
    float m1=car.massKg();
    float m2=ov.massKg()*(ov.traffic?4.0f:1.0f);
    float tot=m1+m2;
    car.pos.x += nrm.x*pen*(m2/tot); car.pos.z += nrm.z*pen*(m2/tot);
    ov.pos.x  -= nrm.x*pen*(m1/tot); ov.pos.z  -= nrm.z*pen*(m1/tot);
    Vec3 ovVel = ov.traffic ? Vec3{std::sin(ov.yaw)*ov.speed,0,std::cos(ov.yaw)*ov.speed} : ov.vel;
    float vrel = (car.vel.x-ovVel.x)*nrm.x + (car.vel.z-ovVel.z)*nrm.z;
    if (vrel < 0) {
        float e=0.25f;
        float jimp = -(1.0f+e)*vrel/(1.0f/m1+1.0f/m2);
        car.vel.x += nrm.x*jimp/m1; car.vel.z += nrm.z*jimp/m1;
        if (!ov.traffic) { ov.vel.x -= nrm.x*jimp/m2; ov.vel.z -= nrm.z*jimp/m2; }
        float impact=-vrel;
        Vec3 rel{car.pos.x-ov.pos.x,0,car.pos.z-ov.pos.z};
        float off = rel.x*nrm.z - rel.z*nrm.x;
        car.yawVel += off*impact*0.06f;
        ov.yawVel  -= off*impact*0.06f*(m1/m2);
        if (impact>2.5f) {
            car.hp=std::max(0.0f,car.hp-impact*1.1f);
            ov.hp=std::max(0.0f,ov.hp-impact*1.1f);
        }
        car.speed = car.fwdSpeed();
        ov.speed = ov.fwdSpeed();
        return impact;
    }
    return 0;
}

static float momentumZ(const Vehicle& a, const Vehicle& b){
    return a.massKg()*a.vel.z + b.massKg()*b.vel.z;
}

int main(){
    // --- 1) head-on: sedan at 12 m/s into parked sedan (yaw 0, facing +Z)
    {
        Vehicle car; car.type="sedan"; car.pos={0,0,0}; car.yaw=0; car.vel={0,0,12};
        Vehicle parked; parked.type="sedan"; parked.pos={0,0,3.6f}; parked.yaw=0; parked.vel={0,0,0};
        float p0 = momentumZ(car,parked);
        float impact=0; bool overlapped=false;
        for(int i=0;i<120;i++){ // 2s at 60Hz, substep like Engine (8cm max)
            int n=(int)std::ceil(car.vel.length()*(1.0f/60.0f)/0.08f); n=std::max(1,std::min(n,32));
            for(int s=0;s<n;s++){
                car.pos.x+=car.vel.x*(1.0f/60.0f)/n; car.pos.z+=car.vel.z*(1.0f/60.0f)/n;
                parked.pos.x+=parked.vel.x*(1.0f/60.0f)/n; parked.pos.z+=parked.vel.z*(1.0f/60.0f)/n;
                float im=resolveVV(car,parked); if(im>impact) impact=im;
                if(car.box().overlaps(parked.box())) overlapped=true;
            }
        }
        float p1 = momentumZ(car,parked);
        printf("head-on: impact=%.2f car.z=%.2f parked.z=%.2f car.vz=%.2f parked.vz=%.2f hp=%.0f/%.0f\n",
               impact, car.pos.z, parked.pos.z, car.vel.z, parked.vel.z, car.hp, parked.hp);
        CHECK(impact>8.0f, "head-on: impact registered (>8 m/s)");
        CHECK(!overlapped, "head-on: no interpenetration after resolve (substeps)");
        CHECK(parked.pos.z>4.5f, "head-on: parked car was pushed forward");
        CHECK(parked.vel.z>2.0f, "head-on: parked car gained velocity (momentum transfer)");
        CHECK(car.vel.z<8.0f, "head-on: striking car lost speed");
        CHECK(std::abs(p1-p0)<0.15f*std::abs(p0), "head-on: momentum ~conserved (<15% drift)");
        CHECK(car.hp<100 && parked.hp<100, "head-on: BOTH cars damaged");
    }
    // --- 2) side impact: sedan T-bones parked sedan -> spin on both
    {
        Vehicle car; car.type="sedan"; car.pos={-3.5f,0,1.0f}; car.yaw=1.5708f; car.vel={10,0,0};
        Vehicle parked; parked.type="sedan"; parked.pos={0,0,0}; parked.yaw=0; parked.vel={0,0,0};
        float impact=0;
        for(int i=0;i<30;i++){
            car.pos.x+=car.vel.x*(1.0f/60.0f); car.pos.z+=car.vel.z*(1.0f/60.0f);
            parked.pos.x+=parked.vel.x*(1.0f/60.0f); parked.pos.z+=parked.vel.z*(1.0f/60.0f);
            float im=resolveVV(car,parked); if(im>impact) impact=im;
        }
        printf("side: impact=%.2f car.yawVel=%.3f parked.yawVel=%.3f parked.vx=%.2f\n",
               impact, car.yawVel, parked.yawVel, parked.vel.x);
        CHECK(impact>5.0f, "side: impact registered");
        CHECK(std::abs(car.yawVel)>0.05f, "side: striking car spins (off-centre)");
        CHECK(parked.vel.x>1.0f, "side: struck car pushed sideways");
        CHECK(car.hp<100 && parked.hp<100, "side: BOTH cars damaged");
    }
    // --- 3) pushed parked car rolls & stops via World::update friction
    {
        World w;
        Vehicle v; v.type="sedan"; v.pos={0,0,0}; v.yaw=0; v.vel={0,0,6}; v.traffic=false;
        w.vehicles.push_back(v); w.drivingIdx=-1;
        for(int i=0;i<600;i++) w.update(1.0f/60.0f); // 10 s
        auto& r=w.vehicles[0];
        printf("roll: z=%.2f vz=%.3f\n", r.pos.z, r.vel.z);
        CHECK(r.pos.z>1.0f, "roll: pushed car travelled");
        CHECK(std::abs(r.vel.z)<0.1f, "roll: friction stops the car");
    }
    // --- 4) traffic car stops instead of passing through a parked car
    {
        World w;
        Vehicle parked; parked.type="sedan"; parked.pos={0,0,20}; parked.yaw=0; parked.traffic=false;
        Vehicle traf; traf.type="sedan"; traf.pos={0,0,0}; traf.yaw=0; traf.traffic=true;
        w.vehicles.push_back(parked); w.vehicles.push_back(traf); w.drivingIdx=-1;
        bool everOverlap=false;
        for(int i=0;i<600;i++){ // 10 s at 12 m/s would reach z=120 if unblocked
            w.update(1.0f/60.0f);
            if(w.vehicles[0].box().overlaps(w.vehicles[1].box())) everOverlap=true;
        }
        printf("traffic: z=%.2f speed=%.2f dwell=%.2f\n", w.vehicles[1].pos.z, w.vehicles[1].speed, w.vehicles[1].dwellT);
        CHECK(!everOverlap, "traffic: never overlaps parked car");
        CHECK(w.vehicles[1].pos.z<20.0f, "traffic: stopped before the parked car");
    }
    // --- 5) heavy bus barely moves when hit by sedan (mass ratio)
    {
        Vehicle car; car.type="sedan"; car.pos={0,0,0}; car.yaw=0; car.vel={0,0,14};
        Vehicle bus; bus.type="bus"; bus.pos={0,0,6.5f}; bus.yaw=0; bus.vel={0,0,0};
        for(int i=0;i<60;i++){
            car.pos.z+=car.vel.z*(1.0f/60.0f); bus.pos.z+=bus.vel.z*(1.0f/60.0f);
            resolveVV(car,bus);
        }
        printf("bus: bus.vz=%.2f car.vz=%.2f\n", bus.vel.z, car.vel.z);
        CHECK(bus.vel.z<3.0f, "bus: heavy vehicle barely budges");
        CHECK(car.vel.z<6.0f, "bus: sedan loses most speed");
    }
    printf("RESULT: %s\n", fails==0?"ALL PASS":"FAILURES");
    return fails?1:0;
}
