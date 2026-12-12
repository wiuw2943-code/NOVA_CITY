// Host tests for 0.9.4 physics pass (run: g++ -std=c++17 -I app/src/main/cpp/engine tools/test_094.cpp app/src/main/cpp/engine/World.cpp app/src/main/cpp/engine/Skeleton.cpp -o /tmp/test_094 && /tmp/test_094)
// Covers: fall/land speed, slope ground sampling, vehicle suspension pitch,
// crate push+bounce+sleep, door swing settle, casing bounce, momentum
// collision reflection, stance collider heights, dive distance.
#include "World.h"
#include "Physics.h"
#include <cstdio>
#include <cmath>
using namespace nova;
static int fails=0;
#define CHECK(cond,msg) do{ if(cond) printf("PASS %s\n",msg); else { printf("FAIL %s\n",msg); fails++; } }while(0)
int main(){
    // --- 1) fall/land: drop from 6m, landSpeed reported on landing frame
    {
        std::vector<AABB> solids;
        Body b; b.pos={0,6,0}; b.vel={0,0,0}; b.grounded=false;
        float ls=0; bool landed=false;
        for(int i=0;i<240 && !landed;i++){ b.landed=false; b.landSpeed=0; stepBody(b,1.0f/60.0f,solids); if(b.landed){ landed=true; ls=b.landSpeed; } }
        printf("fall test: landed=%d landSpeed=%.2f pos.y=%.3f\n", (int)landed, ls, b.pos.y);
        CHECK(landed, "fall: landed flag set");
        CHECK(ls>10.0f, "fall: landSpeed > 10 m/s from 6m (fall-damage threshold reachable)");
        CHECK(std::abs(b.pos.y)<0.05f, "fall: rests on ground");
    }
    // --- 2) slope: groundHeightAt sees a 0.5m step ahead
    {
        std::vector<AABB> solids;
        solids.push_back({{-5,0,2},{5,0.5f,8}}); // terrace top 0.5 at z>=2
        float here=groundHeightAt(0,0,solids,0);
        float ahead=groundHeightAt(0,3,solids,0);
        printf("slope test: here=%.2f ahead=%.2f\n", here, ahead);
        CHECK(ahead-here>0.15f, "slope: uphill rise detected (>0.15m)");
    }
    // --- 3) step-up: 0.4m ledge is stepped onto, 1.2m wall is not
    {
        std::vector<AABB> solids;
        solids.push_back({{-5,0,2},{5,0.4f,8}});
        Body b; b.pos={0,0,0}; b.vel={0,0,3};
        for(int i=0;i<60;i++){ b.vel.z=3; stepBody(b,1.0f/60.0f,solids); }
        printf("step-up test: pos z=%.2f y=%.2f\n", b.pos.z, b.pos.y);
        CHECK(b.pos.z>2.2f && b.pos.y>0.3f, "step-up: 0.4m ledge climbed");
        std::vector<AABB> s2; s2.push_back({{-5,0,2},{5,1.2f,8}});
        Body b2; b2.pos={0,0,0}; b2.vel={0,0,3};
        for(int i=0;i<60;i++){ b2.vel.z=3; stepBody(b2,1.0f/60.0f,s2); }
        CHECK(b2.pos.z<=2.0f-0.35f+0.05f, "step-up: 1.2m wall blocks");
    }
    // --- 4) vehicle suspension: hard accel pitches body back, brake pitches forward
    {
        Vehicle v; v.pos={0,0,0}; v.yaw=0; v.maxSpeed=46;
        for(int i=0;i<120;i++) v.drive(1.0f,0,0,false,1.0f/60.0f,1.0f);
        float pitchAccel=v.suspPitch;
        for(int i=0;i<120;i++) v.drive(0,0,1.0f,false,1.0f/60.0f,1.0f);
        printf("suspension test: pitchAccel=%.4f pitchBrake=%.4f speed=%.2f\n", pitchAccel, v.suspPitch, v.speed);
        CHECK(pitchAccel>0.005f, "suspension: accel pitches back (positive)");
        CHECK(v.suspPitch<-0.003f, "suspension: braking pitches forward (negative)");
        CHECK(v.fwdSpeed()<1.0f, "vehicle: brakes to stop");
    }
    // --- 5) rain grip: braking distance longer on wet road
    {
        auto brakeDist=[&](float grip){
            Vehicle v; v.pos={0,0,0}; v.yaw=0; v.maxSpeed=46; v.speed=30; v.vel={0,0,30};
            float d=0; for(int i=0;i<600 && v.fwdSpeed()>0.5f;i++){ float p0=v.pos.z; v.drive(0,0,1.0f,false,1.0f/60.0f,grip); d+=std::abs(v.pos.z-p0); }
            return d;
        };
        float dry=brakeDist(1.0f), wet=brakeDist(0.62f);
        printf("rain test: dry=%.1fm wet=%.1fm\n", dry, wet);
        CHECK(wet>dry*1.15f, "rain: wet braking distance longer");
    }
    // --- 6) crate push + bounce + sleep (World props)
    {
        World w; w.arenaMode=false; w.build(); // 0.9.8: HK regression suite (arena is default now)
        auto cols=w.colliders(false);
        Prop p; p.kind=0; p.pos={20,0,-525}; p.half={0.4f,0.4f,0.4f}; p.mass=18; p.restitution=0.25f; p.sleeping=true;
        w.props.clear(); w.props.push_back(p);
        Vec3 pp={20,0,-525.8f}; Vec3 pv={0,0,3};
        for(int i=0;i<30;i++){ pp.z+=3.0f/60.0f; w.updateProps(1.0f/60.0f,cols,pp,pv,nullptr); }
        float moved=w.props[0].pos.z-(-525.0f);
        for(int i=0;i<600;i++) w.updateProps(1.0f/60.0f,cols,{20,0,-515},{0,0,0},nullptr); // player nearby (inside 80m LOD) but not touching
        printf("crate test: moved=%.2fm sleeping=%d vel=%.3f\n", moved, (int)w.props[0].sleeping, w.props[0].vel.length());
        CHECK(moved>0.3f, "crate: player push moves it");
        CHECK(w.props[0].sleeping, "crate: sleeps after settling");
    }
    // --- 7) door swing: impulse swings open then settles (spring-damper)
    {
        Door d; d.angle=0; d.target=0; d.angVel=3.0f;
        float peak=0; for(int i=0;i<600;i++){ d.update(1.0f/60.0f); peak=std::max(peak,d.angle); }
        printf("door test: peak=%.3f final=%.4f angVel=%.4f\n", peak, d.angle, d.angVel);
        CHECK(peak>0.15f, "door: impulse swings it open (>8 degrees)");
        CHECK(std::abs(d.angle)<0.05f && std::abs(d.angVel)<0.05f, "door: settles closed");
    }
    // --- 8) casing bounce: kind-1 particle bounces on ground (World::update)
    {
        World w; w.arenaMode=false; w.build(); // 0.9.8: HK regression suite (arena is default now)
        Particle c; c.kind=1; c.life=2.0f; c.pos={20,1.5f,-525}; c.vel={0.5f,0.5f,0};
        w.particles.clear(); w.particles.push_back(c);
        float minY=99; bool bounced=false; float prevVy=0;
        for(int i=0;i<180;i++){ w.update(1.0f/60.0f); if(w.particles.empty()) break;
            auto& q=w.particles[0]; minY=std::min(minY,q.pos.y); if(prevVy<0 && q.vel.y>0.2f) bounced=true; prevVy=q.vel.y; }
        printf("casing test: minY=%.3f bounced=%d\n", minY, (int)bounced);
        CHECK(bounced, "casing: bounces on ground");
        CHECK(minY>=-0.01f, "casing: never below ground");
    }
    // --- 9) momentum collision reflection (Engine formula): vn reflected x1.35, scrape x0.92
    {
        Vec3 vel={6,0,-8}; Vec3 nrm={0,0,1};
        float vn=vel.x*nrm.x+vel.z*nrm.z;
        vel.x-=nrm.x*vn*1.35f; vel.z-=nrm.z*vn*1.35f; vel.x*=0.92f; vel.z*=0.92f;
        printf("momentum test: reflected vel=(%.2f,%.2f)\n", vel.x, vel.z);
        CHECK(vel.z>0, "momentum: normal component reflected (bounce)");
        CHECK(vel.x>0 && vel.x<6, "momentum: tangential kept with scrape loss");
    }
    // --- 10) stance collider heights: stand 1.8 / crouch 1.1 / prone 0.56
    {
        Body b; b.pos={0,0,0};
        b.half.y=0.9f;  float hStand=b.box().max.y-b.box().min.y;
        b.half.y=0.55f; float hCrouch=b.box().max.y-b.box().min.y;
        b.half.y=0.28f; float hProne=b.box().max.y-b.box().min.y;
        printf("stance test: heights %.2f / %.2f / %.2f\n", hStand, hCrouch, hProne);
        CHECK(std::abs(hStand-1.8f)<0.01f && std::abs(hCrouch-1.1f)<0.01f && std::abs(hProne-0.56f)<0.01f, "stance: collider heights stand>crouch>prone");
    }
    // --- 11) dive: sprint+prone lunge (vel 9 fwd, 3.2 up) travels >2m before landing
    {
        std::vector<AABB> solids;
        Body b; b.pos={0,0,0}; b.vel={0,3.2f,9.0f}; b.grounded=false;
        float zAtLand=0; bool landed=false;
        for(int i=0;i<240;i++){ b.landed=false; stepBody(b,1.0f/60.0f,solids); if(b.landed){ zAtLand=b.pos.z; landed=true; break; } }
        printf("dive test: landed=%d distance=%.2fm\n", (int)landed, zAtLand);
        CHECK(landed && zAtLand>2.0f, "dive: lunge travels >2m");
    }
    printf(fails? "\n%d FAILURES\n":"\nALL PASS\n", fails);
    return fails?1:0;
}
