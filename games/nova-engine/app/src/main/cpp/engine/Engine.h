#pragma once
#include "Renderer.h"
#include "Scene.h"
#include "World.h"
#include "NetInterface.h"
#include "Skeleton.h"
#include "Physics.h"
#include "Terrain.h"
#include "Voxel.h"
#include <string>
#include <vector>
#include <mutex>
namespace nova {
// Merged game core (NOVA C++ engine + extraction_game first-person gameplay).
// Java layer owns EGL (GLSurfaceView), menus/text/save UI; this class owns 3D + gameplay.
struct BagItem { std::string name; int value; float w; int gw,gh,rarity; std::string icon; };
struct MissionDef { std::string id; float x,z; int reward; int kind; }; // kind 0=reach,1=collect
class Engine {
public:
    bool initGL(int w,int h);
    void resize(int w,int h);
    void frame(float dt);
    void shutdown();
    // input from Java
    void setJoy(float x,float y);            // joyY<0 = push up = forward
    void look(float dx,float dy);            // drag deltas (pixels)
    void setBtn(const char* id,bool down);   // fire,ads,jump,act,gas,brake,left,right,hand
    void action(const char* id);             // door,car,loot,reload,swap,med,pause...
    void setSettings(float sens,bool invertY,bool invertMove,const char* quality,bool glassBlur,bool firstPerson);
    // 0.6 extended settings + gyroscope
    void setSettingsEx(float sens,float sensAds,float gyroSens,float gyroSensAds,float joySens,float joyDeadzone,
                       int gyroMode,bool gyroSteer,bool gyroInvert,bool invertY,bool invertMove,
                       const char* quality,bool glassBlur,bool firstPerson);
    void gyro(float wx,float wy,float wz,float dt);
    // 0.9.8 P0 touch fix: while a touch-look drag is active, gyro aiming must
    // not fight it (Java reports look-pointer state every frame).
    void setTouchLookActive(bool on){ touchLookActive_=on; }
    // 0.9.8 admin ("最高权限"): live tuning, defaults = normal play.
    void setAdmin(float walkMul,float sprintMul,float scale,bool fly,float flySpeed,float jumpMul,float gravMul,bool god,bool infAmmo);
    float adminWalkMul_{1}, adminSprintMul_{1}, adminScale_{1}, adminFlySpeed_{12}, adminJumpMul_{1}, adminGravMul_{1};
    bool adminFly_{false}, adminGod_{false}, adminInfAmmo_{false}; // rad/s device coords, landscape-mapped in Engine
    void gyroCalibrate(); // 0.7: zero smoothed gyro + steering (Java also zeroes sensor bias)
    void resetPosition(); // 0.7: teleport to safe spawn (设置/暂停「重置位置」)
    void applySaveJson(const std::string& json); // 0.9.1: queued, applied on GL thread in frame()
    void setSafeMode(bool on); // 0.9.1 crash-loop protection (Java launch flag)
    void setNpcsEnabled(bool on); // 0.9.1: pedestrians/police/hostiles, default OFF for map testing
    void startMission(const std::string& id);
    void discard(const std::string& itemJson);   // 0.9.3: toss item forward (arc) -> ground loot
    void setWaypoint(float x,float z,bool on);   // 0.9.3: big-map waypoint marker
    void setPhoneOut(bool on);                   // 0.9.3: raise/lower phone viewmodel
    // 0.9.6 CGTE engine demos: 0=HK game (default), 1=procedural terrain, 2=voxel blocks.
    // Dormant modules: zero cost while mode==0. Entering a demo saves the HK
    // position; leaving restores it. chunkDebug draws tier-coloured borders.
    void setDemoMode(int mode, bool chunkDebug);
    std::string stateJson();
    std::string exportGameplayJson(); // currency/kills/bag/completed for Java to merge into save
private:
    Renderer renderer_;
    Scene scene_;
    World world_;
    NetInterface net_; // 0.9.8 multiplayer interface stub (disabled, loopback only)
    bool touchLookActive_{false};
    int scoreA_{0}, scoreB_{0}, deaths_{0}; // 0.9.8 arena team-fight shell
    std::string equippedPrimary_{"m4a1"};   // 0.9.8 warehouse-equipped primary (persisted via save)
    // 0.9.6 CGTE dormant engine modules (terrain/chunks/voxel demos)
    Terrain terrain_;
    VoxelWorld voxel_;
    // 0.9.8 arena block building (搭方块): separate empty voxel world over the
    // arena (origin -64,-64, 8x8 chunks), max build height CY=64 blocks=64m.
    // Edits are session-only (not saved) - stated honestly in README/help.
    VoxelWorld arenaVoxel_;
    int selBlock_{7}; // BLK_PLANK default; backpack UI selects 1..8
    bool placeQueued_{false}, digQueued_{false};
    int demoMode_{0};            // 0 HK, 1 terrain, 2 voxel
    bool chunkDebug_{false};
    Vec3 hkSavedPos_{}; bool hkPosSaved_{false};
    bool demoFirePrev_{false};
    int demoChunksLoaded_{0};
    void demoStep(float dt);
    float demoGroundAt(float x, float z) const;
    Skeleton skeleton_;
    Body player_;
    bool initialized_{false};
    bool safeMode_{false};
    bool npcsEnabled_{false}; // 0.9.1 default OFF (map testing); settings toggle re-enables
    std::mutex saveMutex_;
    std::string pendingSave_; // applied on GL thread at frame() start
    void applySaveJsonNow(const std::string& json);
    int winW_{0}, winH_{0};
    float joyX_{0}, joyY_{0};
    float camYaw_{0}, camPitch_{0.35f}, fpPitch_{0};
    float playerYaw_{0};
    bool btnJump_{false}, btnAct_{false}, actPressed_{false};
    bool firing_{false}, ads_{false}, gas_{false}, brakeBtn_{false}, steerL_{false}, steerR_{false}, handbrake_{false};
    bool jumpQueued_{false};
    float throttle_{0}, steer_{0}, brake_{0};
    float fpsSmooth_{60}, time_{0};
    float animTime_{0}; int animState_{0};
    bool glassBlur_{true}; bool firstPerson_{true};
    float sens_{1.4f}; bool invertY_{false}, invertMove_{false};
    // 0.6 sensitivities / gyro
    float sensAds_{1.0f}, gyroSens_{1.2f}, gyroSensAds_{0.9f}, joySens_{1.0f}, joyDeadzone_{0.08f};
    int gyroMode_{1}; // 0 off, 1 always, 2 ADS only
    bool gyroSteer_{false}, gyroInvert_{false};
    float gyroSmX_{0}, gyroSmY_{0}, gyroSmZ_{0}, gyroSteerVal_{0};
    float stuckT_{0}; // 0.7 unstuck timer: overlapping solid continuously >0.5s -> teleport out
    static constexpr float SPAWN_X{0.0f}, SPAWN_Z{-42.0f}; // 0.9.8 arena team-A spawn (open ground, host-tested)
    Vec3 findOpenPoint(Vec3 want) const; // nearest point whose player AABB overlaps no collider
    void placePlayer(Vec3 want); // set pos to findOpenPoint(want), zero vel
    int qualityTier_{1}; // 0 smooth, 1 balanced, 2 hd
    std::string quality_{"balanced"};
    // gameplay (ported from extraction_game)
    float hp_{100}, armor_{50}, stam_{100};
    bool bleed_{false}, fracture_{false}; float pain_{0};
    int wanted_{0}; long currency_{20000}; int kills_{0};
    std::string slots_[3]{"m4a1","pistol","knife"}; int slot_{0};
    int mag_[3]{30,12,0}; int reserve_[3]{120,48,0};
    float fireCd_{0}, reloadT_{0}, gunKick_{0}, dmgFlash_{0}, hitmark_{0};
    int meds_[4]{0,0,0,0}; // bandage,painkiller,surgery,medkit
    bool attach_[6]{false,false,false,false,false,false}; // reddot,scope4,silencer,grip,stock,extmag
    std::vector<BagItem> bag_;
    std::vector<MissionDef> missions_;
    std::string activeMission_; std::vector<std::string> completed_;
    float missionTimer_{0}; int collectCount_{0};
    int promptCode_{0}; // 0 none 1 door-open 2 door-close 3 car 4 loot 5 driving
    float policeCd_{0};
    float dayTime_{10.0f}; bool rain_{false}; float weatherT_{90}; // 0.9.7: azure morning default (user: 真正天空的蔚蓝色； cover art unchanged)
    std::string pendingShop_; std::string soundEvent_;
    float crashVol_{0.6f}; // 0.9.5 crash loudness 0..1 from impact speed (Java scales sndCrash)
    float outfit_[3]{0.12f,0.62f,0.78f}; int carColorIdx_{-1}; int carUpgrade_{0};
    float wantedDecayT_{0}; int escortPed_{-1};
    // 0.9.4 physics pass state
    float physAcc_{0};      // fixed-timestep accumulator (60 Hz physics)
    float landDip_{0};      // landing camera dip (decays, fed to Renderer)
    float dyingT_{-1};      // ragdoll-lite death fall timer before clinic respawn
    // 0.9.4 stance/lean/dive
    int stance_{0}; // 0 stand, 1 crouch, 2 prone
    bool leanL_{false}, leanR_{false};
    float leanAmt_{0}; // smoothed -1..1 (right positive)
    float diveT_{-1};  // >=0 while diving (airtime + slide + recovery)
    float stanceEye() const { return (stance_==2?0.45f:(stance_==1?1.05f:1.62f))*adminScale_; } // 0.9.8 admin size scales eye height
    bool inWater_{false};   // player wading (shore shallows)
    float splashT_{0};      // splash particle/sound cadence while wading
    // 0.9.3 interaction animations + phone + waypoint + gull cries
    float carAnimT_{-1}; bool carAnimEnter_{true}; int carAnimIdx_{-1}; Vec3 carAnimFrom_{};
    float pickupAnimT_{-1};
    bool phoneOut_{false};
    bool wpOn_{false}; float wpX_{0}, wpZ_{0};
    float gullCryT_{6};
    unsigned rng_{12345};
    float rnd(){ rng_=rng_*1664525u+1013904223u; return (rng_>>8)/16777216.0f; }
    void step(float dt);
    void shoot();
    void doReload();
    void useMed();
    void hitPed(Ped& p,float dmg,bool head);
    void damagePlayer(float dmg);
    void respawnClinic();
    void updatePeds(float dt);
    void updatePolice(float dt);
    void updateMission(float dt);
    const MissionDef* curMission();
};
}
