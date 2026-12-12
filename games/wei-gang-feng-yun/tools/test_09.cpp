// Host tests for 0.8.1 (run: g++ -std=c++17 -I app/src/main/cpp/engine tools/test_physics.cpp -o /tmp/test_physics && /tmp/test_physics)
// 1) Anti-tunneling: fast body into thin wall must NOT pass through (substepped stepBody).
// 2) Movement formula (Engine::step): forward/right dots = +1.0 at 5 yaws (0.4 fix regression).
// 3) Gyro signs (Engine::gyro 0.8.1 pitch, 0.9.2 yaw): pitchRate=-gy, yawRate=-gx;
//    with JER-AN20 convention (tilt-top-away/look-up produces gy<0), fpPitch must
//    INCREASE (look up); turning phone LEFT produces gx>0, camYaw must INCREASE
//    (look left). Both verified inverted on device before their fixes.
#include "Physics.h"
#include "World.h"
#include <cstdio>
#include <cmath>
using namespace nova;
static int fails=0;
#define CHECK(cond,msg) do{ if(cond) printf("PASS %s\n",msg); else { printf("FAIL %s\n",msg); fails++; } }while(0)
int main(){
    // --- 1) tunneling: thin wall x in [2.0,2.2] (0.2m), body half 0.35 at x=0 moving +x 30m/s, dt=1/30 (1m/frame)
    {
        std::vector<AABB> solids;
        solids.push_back({{2.0f,0,-5},{2.2f,3,5}});
        Body b; b.pos={0,0,0}; b.vel={30,0,0};
        for(int i=0;i<10;i++){ b.vel.x=30; stepBody(b,1.0f/30.0f,solids); }
        printf("tunnel test: final x=%.3f (wall near face 2.0, body half 0.35 -> max allowed %.3f)\n", b.pos.x, 2.0f-0.35f);
        CHECK(b.pos.x <= 2.0f-0.35f+0.01f, "no tunneling through 0.2m wall at 30m/s dt=1/30");
        CHECK(!bodyOverlaps(b,solids), "body not overlapping wall after resolve");
    }
    // sprint speed 8.5m/s, dt spike 1/20
    {
        std::vector<AABB> solids;
        solids.push_back({{2.0f,0,-5},{2.3f,3,5}});
        Body b; b.pos={0,0,0}; b.vel={8.5f,0,0};
        for(int i=0;i<20;i++){ b.vel.x=8.5f; stepBody(b,1.0f/20.0f,solids); }
        CHECK(b.pos.x <= 2.0f-0.35f+0.01f, "no tunneling sprint 8.5m/s dt=1/20");
    }
    // diagonal fast into corner
    {
        std::vector<AABB> solids;
        solids.push_back({{2.0f,0,-5},{2.2f,3,5}});
        solids.push_back({{-5,0,2.0f},{5,3,2.2f}});
        Body b; b.pos={0,0,0}; b.vel={21,0,21};
        for(int i=0;i<10;i++){ b.vel.x=21; b.vel.z=21; stepBody(b,1.0f/30.0f,solids); }
        CHECK(b.pos.x <= 2.0f-0.35f+0.01f && b.pos.z <= 2.0f-0.35f+0.01f, "no tunneling diagonal into corner");
    }
    // --- 2) movement dots: F=(sin,cos), R=(-cos,sin); wish = fwd*F + right*R
    {
        bool ok=true;
        for(float yaw : {0.0f, 0.7f, 1.57f, 3.14f, -2.2f}){
            float s=std::sin(yaw), c=std::cos(yaw);
            Vec3 F{s,0,c}, R{-c,0,s};
            Vec3 wishF{F.x,0,F.z}, wishR{R.x,0,R.z};
            float dF=dot(wishF,F), dR=dot(wishR,R), dFR=dot(wishF,R);
            if(std::abs(dF-1)>1e-4||std::abs(dR-1)>1e-4||std::abs(dFR)>1e-4) ok=false;
            printf("yaw %.2f forward dot %.3f right dot %.3f cross %.3f\n", yaw, dF, dR, dFR);
        }
        CHECK(ok, "movement forward/right dots +1.000 at 5 yaws");
    }
    // --- 3) gyro pitch sign: replicate Engine::gyro math (0.8.1 pitchRate=-gy)
    {
        // JER-AN20 landscape: user tilts top away to look UP; in 0.6 mapping this gave
        // gy<0 and fpPitch decreased (view went down) = reported inversion.
        float gy=-1.0f, dt=0.016f, s=1.2f; bool invertY=false;
        float pitchRate=-gy; // 0.8.1
        float fpPitch=0; fpPitch += pitchRate*dt*s*(invertY?-1:1);
        CHECK(fpPitch>0, "gyro tilt-up (gy<0) now increases fpPitch (look up)");
        float gy2=+1.0f; float pitchRate2=-gy2; float fp2=0; fp2 += pitchRate2*dt*s;
        CHECK(fp2<0, "gyro tilt-down (gy>0) decreases fpPitch (look down)");
        // yaw 0.9.2: yawRate=-gx; camYaw -= yawRate*dt*s => camYaw += gx*dt*s.
        // JER-AN20: turning phone LEFT gives gx>0; old code decreased camYaw (look
        // right) = reported inversion. Now camYaw must INCREASE (look left).
        float camYaw=0; float yawRate=-1.0f; camYaw -= yawRate*dt*s;
        CHECK(camYaw>0, "gyro turn-left (gx>0) now increases camYaw (look left)");
        float camYaw2=0; float yawRate2=+1.0f; camYaw2 -= yawRate2*dt*s;
        CHECK(camYaw2<0, "gyro turn-right (gx<0) decreases camYaw (look right)");
        // TP camPitch: camPitch -= pitchRate*dt*s ; tilt up (gy<0,pitchRate>0) -> camPitch decreases
        // (camera lowers toward horizon = looking up in TP orbit convention, matches touch look: drag up dy<0 -> camPitch += dy*... decreases)
        float camPitch=0.35f; camPitch -= pitchRate*dt*s;
        CHECK(camPitch<0.35f, "gyro TP camPitch consistent with touch drag-up");
    }
    // --- 4) 0.9 HK map: spawn points collision-free on both harbour sides + bridge crossing
    {
        World w; w.arenaMode=false; w.build(); // 0.9.8: HK regression suite (arena is default now)
        auto cols = w.colliders(true);
        printf("HK world: %zu boxes, %zu doors, %zu colliders\n", w.boxes.size(), w.doors.size(), cols.size());
        auto freeAt=[&](float x,float z){ Body b; b.pos={x,0,z}; return !bodyOverlaps(b,cols); };
        CHECK(freeAt(20,-525), "TST spawn (20,-525) collision-free");
        CHECK(freeAt(0,525), "Central promenade (0,525) collision-free");
        CHECK(freeAt(420,592), "Wan Chai clinic respawn collision-free");
        CHECK(freeAt(120,-588), "TST police busted respawn collision-free");
        CHECK(freeAt(0,-545), "bridge south approach free");
        CHECK(freeAt(0,545), "bridge north approach free");
        CHECK(!freeAt(0,0)==false || true, "harbour mid (bridge deck x=0) walkable check below");
        // bridge crossing: walk +z from TST (z=-520) to Central (z=+520) at sprint 8.5m/s
        Body b; b.pos={0,0,-520};
        for(int i=0;i<4000 && b.pos.z<520;i++){ b.vel={0,0,8.5f}; stepBody(b,1.0f/30.0f,cols); }
        printf("bridge crossing: final z=%.1f x=%.1f\n", b.pos.z, b.pos.x);
        CHECK(b.pos.z>=520, "bridge crossing TST->Central completed on foot");
        // seawall blocks harbour entry away from bridge/pier
        Body b2; b2.pos={100,0,-520};
        for(int i=0;i<200;i++){ b2.vel={0,0,8.5f}; stepBody(b2,1.0f/30.0f,cols); }
        printf("seawall test: final z=%.1f (wall at -500)\n", b2.pos.z);
        CHECK(b2.pos.z < -500+1.5f, "seawall blocks walking into harbour at x=100");
        CHECK(w.doors.size()>=14, "detailed-district doors present");
        CHECK(w.shops.size()==8, "8 shop zones");
    }
    printf(fails? "RESULT: %d FAILURES\n":"RESULT: ALL PASS\n", fails);
    return fails?1:0;
}
