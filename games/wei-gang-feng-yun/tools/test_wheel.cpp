// Host test for WheelPhysics. Build: g++ -std=c++17 -I app/src/main/cpp -I app/src/main/cpp/engine tools/test_wheel.cpp -o /tmp/test_wheel
#include "WheelPhysics.h"
#include <cassert>
#include <cstdio>
using namespace nova;
int main(){
    int n=0;
    // Flat ground: all wheels compress equally, no roll
    { WheelPhysics w; float g[4]={0,0,0,0}; for(int i=0;i<30;i++) w.update(g,0.35f,0.016f);
      assert(std::abs(w.compression[0]-w.compression[3])<0.01f); assert(std::abs(w.bodyRoll)<0.01f); n++; }
    // Left wheels on curb: body rolls
    { WheelPhysics w; float g[4]={0.2f,0,0.2f,0}; for(int i=0;i<30;i++) w.update(g,0.35f,0.016f);
      assert(w.compression[0]>w.compression[1]); assert(w.bodyRoll!=0); n++; }
    // Blown tire cuts grip and pulls
    { WheelPhysics w; w.setTireBlown(0,true); assert(w.grip[0]<0.5f); assert(w.totalGrip()<1.0f); assert(w.gripPull()>0); n++; }
    // Steer clamped
    { WheelPhysics w; w.setSteer(2.0f); assert(w.steerAngle<=0.6f); n++; }
    std::printf("test_wheel: %d checks passed\n", n);
    return 0;
}
