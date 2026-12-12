// Host test for NpcMind + VehicleDamage (NEXT-GEN dormant modules, 2026-12-05)
// Build: g++ -std=c++17 -I app/src/main/cpp -I app/src/main/cpp/engine tools/test_npc_vehicle.cpp -o /tmp/test_npc_vehicle
#include "NpcMind.h"
#include "VehicleDamage.h"
#include <cassert>
#include <cstdio>
using namespace nova;
int main(){
    int n=0;
    // NPC: gunshot near -> flee wins
    { NpcMind m; m.onGunshot(5); assert(m.decide()==NpcState::Flee); n++; }
    // NPC: crash far -> curious
    { NpcMind m; m.onCrash(10); assert(m.decide()==NpcState::Curious); n++; }
    // NPC: attacked -> memory + angry/flee (either high score, memory must hold)
    { NpcMind m; m.onAttackedByPlayer(); assert(m.remembersPlayerAttack()); m.decide(); assert(m.state==NpcState::Flee||m.state==NpcState::Angry); n++; }
    // NPC: witness crime -> call police score present
    { NpcMind m; m.onWitnessCrime(); assert(m.scoreCallPolice()>0.5f); n++; }
    // NPC: memory decays after 121s
    { NpcMind m; m.onAttackedByPlayer(); m.update(121); assert(!m.remembersPlayerAttack()); n++; }
    // NPC: vehicle memory expires after 181s
    { NpcMind m; m.onSeePlayerVehicle(3); assert(m.lastSeenPlayerVehicleType==3); m.update(181); assert(m.lastSeenPlayerVehicleType==-1); n++; }
    // Wanted: crime witnessed raises level, out of sight decays
    { WantedSystem w; w.onCrimeWitnessed(10,20,true,false); assert(w.level==1); w.update(21); assert(w.level==0); n++; }
    // Wanted: unseen crime does nothing
    { WantedSystem w; w.onCrimeWitnessed(0,0,false,false); assert(w.level==0); n++; }
    // Vehicle: front impacts -> white smoke -> black -> fire, power drops
    { VehicleDamage v; v.applyImpact(DamageZone::Front, 50, 1.0f); assert(v.engine==EngineState::WhiteSmoke); assert(v.powerMultiplier()<1.0f); n++; }
    { VehicleDamage v; v.applyImpact(DamageZone::Front, 90, 1.0f); assert(v.engine==EngineState::Fire); assert(!v.drivable()); n++; }
    // Vehicle: side damage detaches door
    { VehicleDamage v; v.applyImpact(DamageZone::Left, 80, 1.0f); assert(v.doorDetached[0]); n++; }
    // Vehicle: rear damage -> fuel leak, fire+leak -> delayed explosion
    { VehicleDamage v; v.applyImpact(DamageZone::Rear, 70, 1.0f); assert(v.fuelLeak); v.applyImpact(DamageZone::Front, 90, 1.0f); assert(v.explosionTimer>0); v.update(9); assert(v.engine==EngineState::Exploded); n++; }
    // Vehicle: blown tires cut grip, dent capped at 1
    { VehicleDamage v; v.blowTire(0); v.blowTire(1); assert(v.gripMultiplier()<0.7f); v.applyImpact(DamageZone::Front, 1000, 0.2f); assert(v.dent[0]<=1.0f); n++; }
    // Vehicle: steering pull from asymmetric side damage
    { VehicleDamage v; v.applyImpact(DamageZone::Right, 60, 1.0f); assert(v.steeringPull()>0); n++; }
    std::printf("test_npc_vehicle: %d checks passed\n", n);
    return 0;
}
