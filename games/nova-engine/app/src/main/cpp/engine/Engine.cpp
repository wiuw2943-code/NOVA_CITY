#include "Engine.h"
#include "AssetCrypt.h" // 0.9.9 encrypted shipped assets (in-memory decrypt)
#include <android/log.h>
#include <cmath>
#include <algorithm>
#include <cstdio>
#define NOVA_LOGI(...) __android_log_print(ANDROID_LOG_INFO,"NOVA_ENGINE",__VA_ARGS__)
namespace nova {
// ---- weapon table (ported from extraction_game GameRenderer) ----
struct WDef{ const char* id; float dmg,rate; int mag; float reload; bool auto_; };
static const WDef WDEFS[]={
 {"akm",34,0.10f,30,2.2f,true},{"m4a1",28,0.09f,30,2.0f,true},{"mp5",20,0.06f,32,1.8f,true},
 {"s12k",90,0.8f,6,2.6f,false},{"mosin",120,1.4f,5,2.8f,false},{"pistol",22,0.25f,12,1.4f,false},{"knife",55,0.45f,0,0,false},
};
static const WDef* wdef(const std::string& id){ for(auto&w:WDEFS) if(id==w.id) return &w; return &WDEFS[5]; }
// ---- tiny JSON helpers (extract by key; save JSON is produced by Java SaveManager) ----
static bool jhas(const std::string& j,const char* k){ return j.find(std::string("\"")+k+"\"")!=std::string::npos; }
static long jlong(const std::string& j,const char* k,long def){
    std::string pat=std::string("\"")+k+"\""; size_t p=j.find(pat); if(p==std::string::npos) return def;
    p=j.find(':',p+pat.size()); if(p==std::string::npos) return def; p++;
    while(p<j.size()&&(j[p]==' '||j[p]=='\t')) p++;
    return std::strtol(j.c_str()+p,nullptr,10);
}
static double jdouble(const std::string& j,const char* k,double def){
    std::string pat=std::string("\"")+k+"\""; size_t p=j.find(pat); if(p==std::string::npos) return def;
    p=j.find(':',p+pat.size()); if(p==std::string::npos) return def; p++;
    while(p<j.size()&&(j[p]==' '||j[p]=='\t')) p++;
    return std::strtod(j.c_str()+p,nullptr);
}
static bool jbool(const std::string& j,const char* k,bool def){
    std::string pat=std::string("\"")+k+"\""; size_t p=j.find(pat); if(p==std::string::npos) return def;
    p=j.find(':',p+pat.size()); if(p==std::string::npos) return def; p++;
    while(p<j.size()&&(j[p]==' '||j[p]=='\t')) p++;
    return j.compare(p,4,"true")==0;
}
static std::string jstr(const std::string& j,const char* k,const std::string& def){
    std::string pat=std::string("\"")+k+"\""; size_t p=j.find(pat); if(p==std::string::npos) return def;
    p=j.find(':',p+pat.size()); if(p==std::string::npos) return def;
    p=j.find('"',p); if(p==std::string::npos) return def; p++;
    size_t e=j.find('"',p); if(e==std::string::npos) return def;
    return j.substr(p,e-p);
}
static std::string jesc(const std::string& s){
    std::string o; for(char c:s){ if(c=='"') o+="\\\""; else if(c=='\\') o+="\\\\"; else o+=c; } return o;
}

bool Engine::initGL(int w,int h){
    winW_=w; winH_=h;
    NOVA_LOGI("Engine::initGL begin %dx%d initialized=%d safeMode=%d npcs=%d", w, h, initialized_?1:0, safeMode_?1:0, npcsEnabled_?1:0);
    if(!initialized_){
        world_.flatMode = (worldMode_==1); world_.arenaMode = true; // flat uses arena code paths
        world_.build(); skeleton_.buildHumanoid();
        arenaVoxel_.setOrigin(-64.0f,-64.0f);
        if(world_.flatMode) arenaVoxel_.generateFlat(8,8); else arenaVoxel_.generateEmpty(8,8); // 0.9.9 flat ground / 0.9.8 arena 搭方块
        NOVA_LOGI("world built: %zu boxes %zu doors %zu vehicles flat=%d", world_.boxes.size(), world_.doors.size(), world_.vehicles.size(), world_.flatMode?1:0);
        if(world_.flatMode){ placePlayer({0,0,0}); player_.pos.y = arenaVoxel_.groundHeightAt(0,0); } // flat spawn on voxel ground (y=4)
        else placePlayer({SPAWN_X,0,SPAWN_Z}); // 0.7: validated open spawn
        camYaw_ = 0; // faces +Z (open view)
        // 0.9.8 arena missions: m1 reach centre, m2 collect 3 loots, m3 reach far base
        missions_={{"m1",0,0,2000,0},{"m2",0,0,3000,1},{"m3",0,42,3000,0}};
        // default loadout by preset applied in applySaveJson; ensure mags
        for(int i=0;i<3;i++){ const WDef* d=wdef(slots_[i]); mag_[i]=d->mag; reserve_[i]=d->mag*4; }
    }
    initialized_=renderer_.initGL(w,h);
    NOVA_LOGI("merged engine initGL %s %dx%d", initialized_?"ready":"failed", w,h);
    return initialized_;
}
// 0.7 spawn safety: find nearest point (spiral rings up to 24m) where the player
// AABB overlaps no collider. Used for spawn, save-load position, respawns, car exit.
Vec3 Engine::findOpenPoint(Vec3 want) const {
    auto cols = world_.colliders(true);
    Body probe; probe.half = player_.half;
    auto freeAt = [&](float x, float z) {
        probe.pos = {x, 0, z};
        return !bodyOverlaps(probe, cols);
    };
    if (freeAt(want.x, want.z)) return {want.x, 0, want.z};
    for (float r = 1.0f; r <= 60.0f; r += 1.0f) { // 0.9: wider spiral for dense HK blocks
        const int N = 16;
        for (int i = 0; i < N; i++) {
            float a = i * 6.28318f / N;
            float bx = world_.arenaMode?58.0f:1480.0f, bz0 = world_.arenaMode?-53.0f:-1580.0f, bz1 = world_.arenaMode?53.0f:1680.0f;
            float x = clampf(want.x + std::cos(a) * r, -bx, bx);
            float z = clampf(want.z + std::sin(a) * r, bz0, bz1);
            if (freeAt(x, z)) return {x, 0, z};
        }
    }
    return {SPAWN_X, 0, SPAWN_Z};
}
void Engine::placePlayer(Vec3 want) {
    player_.pos = findOpenPoint(want);
    player_.vel = {};
    stuckT_ = 0;
}
void Engine::resetPosition() {
    world_.drivingIdx = -1;
    if(world_.flatMode){ placePlayer(hasBed_?Vec3{bedX_,0,bedZ_}:Vec3{0,0,0}); player_.pos.y = arenaVoxel_.groundHeightAt(player_.pos.x,player_.pos.z); }
    else placePlayer({SPAWN_X, 0, SPAWN_Z});
    camYaw_ = 0; fpPitch_ = 0;
    NOVA_LOGI("resetPosition to spawn");
}
void Engine::discard(const std::string& itemJson){
    // 0.9.3: toss an item forward; World::update flies it on an arc and lands it
    // as ground loot. Minimal field parsing (Java sends a fixed shape).
    auto jstr=[&](const char* k)->std::string{ std::string key=std::string("\"")+k+"\":\""; size_t p=itemJson.find(key); if(p==std::string::npos) return ""; p+=key.size(); size_t e=itemJson.find('"',p); return e==std::string::npos?"":itemJson.substr(p,e-p); };
    auto jint=[&](const char* k)->int{ std::string key=std::string("\"")+k+"\":"; size_t p=itemJson.find(key); if(p==std::string::npos) return 0; return std::atoi(itemJson.c_str()+p+key.size()); };
    auto jflt=[&](const char* k)->float{ std::string key=std::string("\"")+k+"\":"; size_t p=itemJson.find(key); if(p==std::string::npos) return 0; return (float)std::atof(itemJson.c_str()+p+key.size()); };
    Toss t; t.active=true;
    t.loot.name=jstr("name"); t.loot.value=jint("value"); t.loot.w=jflt("w");
    t.loot.gw=jint("gw"); t.loot.gh=jint("gh"); t.loot.rarity=jint("rarity"); t.loot.icon=jstr("icon");
    if (t.loot.name.empty() || world_.driving()) return;
    float s=std::sin(camYaw_), c=std::cos(camYaw_);
    t.pos={player_.pos.x+s*0.6f, 1.3f, player_.pos.z+c*0.6f};
    t.vel={s*5.5f, 3.2f, c*5.5f};
    t.spin=0;
    world_.tosses.push_back(t);
    NOVA_LOGI("discard toss %s", t.loot.name.c_str());
}
void Engine::setWaypoint(float x,float z,bool on){ if(world_.arenaMode){ x=clampf(x,-58,58); z=clampf(z,-53,53); } wpX_=x; wpZ_=z; wpOn_=on; }
void Engine::setPhoneOut(bool){ phoneOut_=false; } // 0.9.9: phone removed (Minecraft pivot); kept as no-op for old saves/UI
// 0.9.9 glTF: register a model; the bundled demo rifle gets two world
// instances in the arena (A-base display + central-building roof) with AABB
// colliders, so the user can see glTF rendering/collision on device. Gun
// models (gun_*) are used as FP viewmodels by the Renderer. Any failure is
// logged and ignored — procedural models remain the fallback.
bool Engine::loadGltfModel(const std::string& name, const std::vector<uint8_t>& mainIn,
                           const std::unordered_map<std::string, std::vector<uint8_t>>& auxIn){
    // 0.9.9: shipped assets are ChaCha20-encrypted (.cga); decrypt in memory.
    // Plain files (dev/source builds) pass through unchanged. A corrupt or
    // wrong-key asset simply fails glTF parsing below -> procedural fallback.
    std::vector<uint8_t> mainDec; const std::vector<uint8_t>* mainP=&mainIn;
    if(decryptAsset(mainIn,mainDec)) mainP=&mainDec;
    std::unordered_map<std::string, std::vector<uint8_t>> auxDec;
    const std::unordered_map<std::string, std::vector<uint8_t>>* auxP=&auxIn;
    { bool any=false; for(auto& kv: auxIn){ std::vector<uint8_t> d; if(decryptAsset(kv.second,d)){ auxDec[kv.first]=std::move(d); any=true; } else auxDec[kv.first]=kv.second; }
      if(any) auxP=&auxDec; }
    const std::vector<uint8_t>& main=*mainP;
    const std::unordered_map<std::string, std::vector<uint8_t>>& aux=*auxP;
    GltfModel m;
    if(!loadGltf(name, main, aux, m)){
        NOVA_LOGI("glTF %s failed: %s (procedural fallback)", name.c_str(), m.error.c_str());
        return false;
    }
    gltf_.models[name]=std::move(m);
    gltf_.version++;
    refreshGltfInstances();
    return true;
}
// 0.9.9: (re)place glTF demo instances for the current world mode, with AABB
// colliders, so the user can see glTF rendering/collision on device.
void Engine::refreshGltfInstances(){
    gltf_.instances.clear(); world_.extraColliders.clear();
    auto it=gltf_.models.find("cgte_rifle");
    if(it!=gltf_.models.end() && it->second.ok){
        const GltfModel& rm=it->second;
        auto place=[&](Vec3 pos,float yaw,float sc){
            GltfInstance inst; inst.model="cgte_rifle"; inst.pos=pos; inst.yaw=yaw; inst.scale=sc;
            inst.worldAabb=gltfInstanceAabb(rm,inst);
            gltf_.instances.push_back(inst);
            world_.extraColliders.push_back(inst.worldAabb);
        };
        if(world_.flatMode) place({4,4.0f,4},0.6f,1.4f);       // flat: on the voxel ground near spawn
        else { place({6,0,-30},0.6f,1.4f); place({0,7.3f,0},0.0f,1.4f); } // arena A-base + roof
    }
    gltf_.version++;
}
// 0.9.9 Minecraft pivot: world/game modes.
void Engine::applyWorldMode(){
    world_.flatMode = (worldMode_==1); world_.arenaMode = true;
    world_.build();
    if(world_.flatMode) arenaVoxel_.generateFlat(8,8); else arenaVoxel_.generateEmpty(8,8);
    renderer_.invalidateWorldBatches();
    refreshGltfInstances();
    world_.drivingIdx=-1;
    if(world_.flatMode){ placePlayer({0,0,0}); player_.pos.y = arenaVoxel_.groundHeightAt(0,0); }
    else placePlayer(world_.spawnA);
    camYaw_=0; fpPitch_=0; hp_=100; dyingT_=-1;
    NOVA_LOGI("world mode applied: %d (flat=%d)", worldMode_, world_.flatMode?1:0);
}
void Engine::setWorldMode(int mode){
    // 0.9.9 pre-delivery fix: may be called from the UI thread (settings).
    // Rebuilding the world + invalidating GL batches must happen on the GL
    // thread, so queue it; frame() applies it before stepping/rendering.
    mode = mode==1?1:0;
    if(!initialized_){ worldMode_=mode; return; }
    if(mode==worldMode_ && pendingWorldMode_<0) return;
    pendingWorldMode_=mode;
}
void Engine::setGameMode(int mode){
    gameMode_ = mode==1?1:0;
    if(gameMode_==1){ hp_=100; bleed_=false; fracture_=false; hunger_=100; }
}
// --- 0.9.9 LAN multiplayer ---
bool Engine::netHost(const std::string& name){
    std::string err; bool ok=lan_.startHost(name.empty()?"房主":name, worldMode_, gameMode_, err);
    if(ok) NOVA_LOGI("LAN host started"); else NOVA_LOGI("LAN host failed: %s", err.c_str());
    return ok;
}
bool Engine::netJoin(const std::string& ip, const std::string& name){
    std::string err; bool ok=lan_.join(ip, name.empty()?"玩家":name, err);
    if(ok) NOVA_LOGI("LAN joined %s", ip.c_str()); else NOVA_LOGI("LAN join failed: %s", err.c_str());
    return ok;
}
void Engine::netLeave(){ lan_.stop(); remotes_.clear(); }
std::string Engine::netDiscover(){
    auto hosts=LanSession::discover(900);
    std::string o;
    for(auto& h: hosts){ char t[256]; std::snprintf(t,sizeof(t),"%s|%s|%d|%d|%d\n",h.name.c_str(),h.ip.c_str(),h.players,h.worldMode,h.gameMode); o+=t; }
    return o;
}
uint8_t Engine::blockAt(float wx,float wy,float wz) const {
    int bx=(int)std::floor(wx-arenaVoxel_.originX()), by=(int)std::floor(wy), bz=(int)std::floor(wz-arenaVoxel_.originZ());
    return arenaVoxel_.get(bx,by,bz);
}
bool Engine::nearBlock(uint8_t t,float r) const {
    int px=(int)std::floor(player_.pos.x-arenaVoxel_.originX()), pz=(int)std::floor(player_.pos.z-arenaVoxel_.originZ());
    int py=(int)std::floor(player_.pos.y);
    int R=(int)std::ceil(r);
    for(int dz=-R;dz<=R;dz++) for(int dx=-R;dx<=R;dx++) for(int dy=-2;dy<=2;dy++)
        if(arenaVoxel_.get(px+dx,py+dy,pz+dz)==t) return true;
    return false;
}
int Engine::digPower() const {
    int p = (toolKind(curTool_)==0) ? toolTier(curTool_) : 0;
    if(curTool_>0 && ench_[curTool_].type==ENCH_EFFICIENCY) p += ench_[curTool_].level;
    return p;
}
void Engine::netStep(float dt){
    if(!lan_.active()){ if(!remotes_.empty()) remotes_.clear(); return; }
    netTime_ += dt;
    LanPlayer local; local.id=lan_.myId(); local.team=lan_.myTeam();
    local.x=player_.pos.x; local.y=player_.pos.y; local.z=player_.pos.z;
    local.yaw=camYaw_; local.pitch=fpPitch_; local.stance=(uint8_t)stance_;
    local.weapon=0; { const char* ids[7]={"akm","m4a1","mp5","s12k","mosin","pistol","knife"};
        for(int i=0;i<7;i++) if(slots_[slot_]==ids[i]) local.weapon=(uint8_t)i; }
    local.hp=(int16_t)hp_; local.dead = dyingT_>=0;
    std::vector<LanEvent> evs;
    lan_.tick(netTime_, local, evs);
    remotes_ = lan_.remotes();
    // host-owned hp: adopt snapshot hp for self when it drops (someone hit us)
    int sa,sb; lan_.scores(sa,sb); scoreA_=sa; scoreB_=sb;
    for(auto& e: evs){
        if(e.kind==2 && e.to==lan_.myId() && gameMode_!=1 && !adminGod_){
            // host already deducted in its table; mirror locally for HUD/death flow
            hp_ -= e.dmg; dmgFlash_=1.0f;
            if(hp_<=0 && dyingT_<0) dyingT_=0;
        }
        if(e.kind==3 && e.to==lan_.myId() && dyingT_<0 && hp_>0){ hp_=0; dyingT_=0; }
    }
    if(!lan_.active()) remotes_.clear(); // host left
}
void Engine::gyroCalibrate() {
    gyroSmX_ = gyroSmY_ = gyroSmZ_ = 0;
    gyroSteerVal_ = 0;
    NOVA_LOGI("gyro calibrated (native smoothing zeroed)");
}
void Engine::resize(int w,int h){ winW_=w; winH_=h; if(initialized_) renderer_.resize(w,h); }
void Engine::shutdown(){ renderer_.shutdown(); initialized_=false; }
void Engine::setAdmin(float walkMul,float sprintMul,float scale,bool fly,float flySpeed,float jumpMul,float gravMul,bool god,bool infAmmo){
    adminWalkMul_=clampf(walkMul,0.1f,5.0f); adminSprintMul_=clampf(sprintMul,0.1f,5.0f);
    adminScale_=clampf(scale,0.4f,2.5f); adminFly_=fly; adminFlySpeed_=clampf(flySpeed,2.0f,60.0f);
    adminJumpMul_=clampf(jumpMul,0.2f,4.0f); adminGravMul_=clampf(gravMul,0.05f,3.0f);
    adminGod_=god; adminInfAmmo_=infAmmo;
    // collider follows size (feet stay at pos.y, no ground clipping)
    player_.half={0.35f*adminScale_,0.9f*adminScale_,0.35f*adminScale_};
}
void Engine::setJoy(float x,float y){
    float len=std::sqrt(x*x+y*y);
    if(len<joyDeadzone_){ joyX_=0; joyY_=0; return; }
    float s=joySens_;
    joyX_=clampf(x*s,-1,1); joyY_=clampf(y*s,-1,1);
}
// Gyroscope aiming. Device coords (Android TYPE_GYROSCOPE): x=right(short edge, portrait),
// y=up(long edge, portrait), z=out of screen. Game is landscape (device rotated ~90deg):
// world-vertical (yaw) ~= device x axis; pitch (tilt up/down) ~= device y axis.
// Signs: rotating phone to look right must decrease camYaw (NOVA: yaw increase = look left),
// tilting top away (look up) must increase fpPitch. gyroInvert flips both for devices whose
// landscape rotation is the opposite direction.
// 0.8.1 FIX (JER-AN20 real-device report): pitch was INVERTED with the 0.6 sign guess
// (tilt up -> view down). Pitch sign flipped below (pitchRate = -gy); yaw unchanged
// (user reported pitch only). Gyro steering uses gz (screen-normal), NOT the pitch
// axis, so steering direction is unaffected by this fix. gyroInvert now flips both
// axes FROM the corrected default; 0.8 saves with gyroInvert=ON are reset to OFF on
// migration (saveVersion 10) because the default is now correct.
// 0.9.2 FIX (JER-AN20 real-device report): yaw LEFT/RIGHT was INVERTED (turn left ->
// view went right). Yaw sign flipped below (yawRate = -gx); pitch untouched (0.8.1
// fix stands, no pitch complaint since). Gyro steering still uses gz, NOT the yaw
// axis, so steering direction is unaffected by this fix too (user never reported
// steering reversed). gyroInvert flips both axes FROM the corrected default; saves
// before saveVersion 12 with gyroInvert=ON are reset to OFF on migration.
void Engine::gyro(float wx,float wy,float wz,float dt){
    if(dt<=0||dt>0.2f) return;
    // low-pass smoothing + deadzone (rad/s)
    const float a=0.35f;
    gyroSmX_+=(wx-gyroSmX_)*a; gyroSmY_+=(wy-gyroSmY_)*a; gyroSmZ_+=(wz-gyroSmZ_)*a;
    // 0.9.8 P0: deadzone 0.02 -> 0.05 rad/s so hand tremor / slow tilt while
    // walking cannot integrate into a constant pitch drift ("龙抬头").
    auto dz=[](float v){ return std::abs(v)<0.05f?0.0f:v; };
    float gx=dz(gyroSmX_), gy=dz(gyroSmY_), gz=dz(gyroSmZ_);
    // driving: tilt-steer (rotate around screen-normal z), spring-decay to center
    gyroSteerVal_=clampf(gyroSteerVal_*0.92f + gz*dt*1.6f*(gyroInvert_?-1:1), -1.0f, 1.0f);
    if(gyroMode_==0) return;
    if(gyroMode_==2 && !ads_) return;
    if(world_.driving()) return; // aiming gyro does not rotate chase cam; steering handled in step()
    if(touchLookActive_) return; // 0.9.8 P0: touch-look drag owns the camera; gyro must not fight it
    float s=(ads_?gyroSensAds_:gyroSens_)*(gyroInvert_?-1:1);
    float yawRate=-gx, pitchRate=-gy; // 0.8.1: pitch flipped; 0.9.2: yaw flipped (JER-AN20 verified both inverted)
    camYaw_ -= yawRate*dt*s;
    if(firstPerson_){
        fpPitch_ += pitchRate*dt*s*(invertY_?-1:1);
        fpPitch_=clampf(fpPitch_,-1.4f,1.4f);
    } else {
        camPitch_ = clampf(camPitch_ - pitchRate*dt*s*(invertY_?-1:1), 0.05f, 1.2f);
    }
}
void Engine::look(float dx,float dy){
    // 0.9.8 P0: clamp one event's delta so a mis-adopted pointer jump can
    // never slam the pitch; normal drags are far below this.
    dx=clampf(dx,-120.0f,120.0f); dy=clampf(dy,-120.0f,120.0f);
    float sm=ads_?sensAds_:sens_;
    // NOVA convention: forward=(sin yaw,cos yaw); yaw increase = turn LEFT (dF/dyaw=-Right).
    // Drag right (dx>0) must look right => yaw -= dx. Drag up (dy<0) must look up (FP) => fpPitch -= dy.
    camYaw_ -= dx*0.0042f*sm;
    if(firstPerson_ && !world_.driving()){
        fpPitch_ -= dy*0.0042f*sm*(invertY_?-1:1);
        fpPitch_=clampf(fpPitch_,-1.4f,1.4f);
    } else {
        camPitch_ = clampf(camPitch_ + dy*0.004f*sm*(invertY_?-1:1), 0.05f, 1.2f);
    }
}
void Engine::setBtn(const char* id,bool down){
    std::string s=id;
    if(s=="fire"){ firing_=down; if(down) phoneOut_=false; } // 0.9.9: firing stows the phone
    else if(s=="ads"){ if(down) ads_=!ads_; }
    else if(s=="jump"){ btnJump_=down; if(down) jumpQueued_=true; }
    else if(s=="act"){ btnAct_=down; if(down) actPressed_=true; }
    else if(s=="gas") gas_=down;
    else if(s=="brake") brakeBtn_=down;
    else if(s=="left") steerL_=down;
    else if(s=="right") steerR_=down;
    else if(s=="hand") handbrake_=down;
    else if(s=="horn"&&down){ soundEvent_="horn";
        for(auto& p: world_.peds){ float dx=p.pos.x-player_.pos.x, dz=p.pos.z-player_.pos.z;
            if(dx*dx+dz*dz<400) p.fleeTimer=2.5f; } }
    // 0.9.4 stance/lean buttons (toggle crouch/prone; sprint+prone = dive)
    else if(s=="crouch"&&down&&!world_.driving()){ stance_ = (stance_==1)?0:1; }
    else if(s=="prone"&&down&&!world_.driving()){
        float hsp=std::sqrt(player_.vel.x*player_.vel.x+player_.vel.z*player_.vel.z);
        if(hsp>6.0f && stance_==0 && player_.grounded && diveT_<0){
            float fs=std::sin(camYaw_), fc=std::cos(camYaw_);
            player_.vel.x=fs*9.0f; player_.vel.z=fc*9.0f; player_.vel.y=3.2f;
            player_.grounded=false; diveT_=0; stance_=2;
            if(soundEvent_.empty()) soundEvent_="jump";
        } else stance_ = (stance_==2)?0:2;
    }
    else if(s=="leanL") leanL_=down;
    else if(s=="leanR") leanR_=down;
}
void Engine::action(const char* id){
    std::string s=id;
    if(s=="door"||s=="act") actPressed_=true;
    else if(s=="car") actPressed_=true; // door-or-car handled in step (door first)
    else if(s=="loot"){
        int li=world_.nearestLoot(player_.pos,3.4f);
        if(li>=0 && !world_.driving()){
            auto& l=world_.loots[li]; l.taken=true;
            pickupAnimT_=0; // 0.9.3 reach-down animation
            bag_.push_back({l.name,l.value,l.w,l.gw,l.gh,l.rarity,l.icon});
            if(activeMission_=="m3") collectCount_++;
            NOVA_LOGI("loot %s", l.name.c_str());
        }
    }
    else if(s=="reload") doReload();
    // 0.9.9 phone/gun mutual exclusion (device bug: phone held like a gun
    // after swapping weapons): drawing/switching a weapon stows the phone.
    else if(s=="swap"){ slot_=(slot_+1)%3; reloadT_=0; phoneOut_=false; }
    else if(s=="slot0"){ slot_=0; phoneOut_=false; } else if(s=="slot1"){ slot_=1; phoneOut_=false; } else if(s=="slot2"){ slot_=2; phoneOut_=false; }
    else if(s=="med") useMed();
    else if(s=="view"){ firstPerson_=!firstPerson_; }
    else if(s=="heal"){ hp_=100; bleed_=false; fracture_=false; pain_=0; }
    else if(s=="repair"){ Vehicle* c=world_.curCar(); if(c) c->hp=100;
        for(auto& v: world_.vehicles) if(v.hp<100) v.hp=100; }
    else if(s=="shop"){ int si=world_.nearestShop(player_.pos,5.0f);
        pendingShop_ = si>=0 ? world_.shops[si].type : ""; }
    else if(s=="resetPos") resetPosition();
    else if(s=="gyroCalib") gyroCalibrate();
    else if(s=="mission"){ if(!activeMission_.empty()){} }
    // 0.9.8 arena block building: buttons queue place/dig; backpack selects type
    else if(s=="placeBlock") placeQueued_=true;
    else if(s=="digBlock") digQueued_=true;
    else if(s.rfind("selBlock",0)==0){ int n=std::atoi(s.c_str()+8); if(n>=1&&n<INV_SIZE&&n!=ITEM_STICK) selBlock_=n; }
    else if(s.rfind("craft",0)==0){ int n=std::atoi(s.c_str()+5);
        if(n>=0&&n<kRecipeCount){
            bool ok = gameMode_==1 || !kRecipes[n].needTable || nearBlock(BLK_TABLE,4.5f);
            if(ok && applyCraft(blockInv_,n)){ soundEvent_="craft";
                int out=kRecipes[n].outId; if(isTool(out)) toolDur_[out]=toolMaxDurability(out); }
            else soundEvent_="deny";
        } }
    else if(s.rfind("smelt",0)==0){ int n=std::atoi(s.c_str()+5);
        if((gameMode_==1 || nearBlock(BLK_FURNACE,4.5f)) && applySmelt(blockInv_,n)) soundEvent_="craft"; else soundEvent_="deny"; }
    else if(s.rfind("enchant",0)==0){ // "enchant<toolId>_<optIdx>_<level>"
        int tool=0,opt=0,lvl=1; std::sscanf(s.c_str()+7,"%d_%d_%d",&tool,&opt,&lvl);
        int opts[3]; int nopts=enchantOptions(tool,opts);
        bool near = gameMode_==1 || nearBlock(BLK_ENCHANT,4.5f);
        int cost = xpForLevel(xpLevel(xp_)) - xpForLevel(std::max(0,xpLevel(xp_)-lvl)); // xp cost of `lvl` levels
        if(near && isTool(tool) && blockInv_[tool]>0 && opt>=0 && opt<nopts && lvl>=1 && lvl<=3){
            if(gameMode_==1 || xpLevel(xp_)>=lvl){
                if(gameMode_==0) xp_=std::max(0,xp_-cost);
                ench_[tool]={opts[opt],lvl}; soundEvent_="enchant";
            } else soundEvent_="deny";
        } else soundEvent_="deny"; }
    else if(s.rfind("tool",0)==0){ int n=std::atoi(s.c_str()+4);
        if(n==0){ curTool_=0; }
        else if(isTool(n) && (gameMode_==1 || blockInv_[n]>0)){ curTool_=n; if(toolDur_[n]<=0) toolDur_[n]=toolMaxDurability(n); } }
    else if(s.rfind("eat",0)==0){ int n=std::atoi(s.c_str()+3);
        if(gameMode_==0 && n>0 && n<INV_SIZE && blockInv_[n]>0){ // 0.9.9 bounds hardening
            float gain = n==ITEM_PORK?30:(n==ITEM_BEEF?40:(n==ITEM_ROTTEN?15:0));
            if(gain>0){ blockInv_[n]--; hunger_=std::min(100.0f,hunger_+gain);
                if(n==ITEM_ROTTEN && rnd()<0.3f) hp_=std::max(1.0f,hp_-5);
                soundEvent_="eat"; } } }
    else if(s.rfind("chestPut",0)==0){ int n=std::atoi(s.c_str()+8);
        if(n>0&&n<INV_SIZE){ int mv=std::min(16,blockInv_[n]); blockInv_[n]-=mv; chestInv_[n]+=mv; soundEvent_="place"; } }
    else if(s.rfind("chestTake",0)==0){ int n=std::atoi(s.c_str()+9);
        if(n>0&&n<INV_SIZE){ int mv=std::min(16,chestInv_[n]); chestInv_[n]-=mv; blockInv_[n]+=mv; soundEvent_="place"; } }
    else if(s=="sleep"){ // bed: set respawn point (flat world)
        if(nearBlock(BLK_BED,4.5f)){ bedX_=player_.pos.x; bedZ_=player_.pos.z; hasBed_=true; soundEvent_="craft"; }
        else soundEvent_="deny"; }
}
void Engine::setSettings(float sens,bool invertY,bool invertMove,const char* quality,bool glassBlur,bool firstPerson){
    sens_=sens; invertY_=invertY; invertMove_=invertMove; quality_=quality?quality:"balanced";
    glassBlur_=glassBlur && quality_!="smooth"; firstPerson_=firstPerson;
    qualityTier_ = quality_=="smooth"?0:(quality_=="hd"?2:1);
    world_.chunks.cfg = ChunkConfig::forQuality(qualityTier_); // 0.9.6 chunk tier radii by quality
    renderer_.setQuality(qualityTier_);
}
void Engine::setSettingsEx(float sens,float sensAds,float gyroSens,float gyroSensAds,float joySens,float joyDeadzone,
                           int gyroMode,bool gyroSteer,bool gyroInvert,bool invertY,bool invertMove,
                           const char* quality,bool glassBlur,bool firstPerson){
    sensAds_=sensAds; gyroSens_=gyroSens; gyroSensAds_=gyroSensAds;
    joySens_=joySens; joyDeadzone_=clampf(joyDeadzone,0.0f,0.45f);
    gyroMode_=gyroMode; gyroSteer_=gyroSteer; gyroInvert_=gyroInvert;
    setSettings(sens,invertY,invertMove,quality,glassBlur,firstPerson);
}
void Engine::setSafeMode(bool on){
    safeMode_=on;
    renderer_.setSafeMode(on);
    if(on) glassBlur_=false;
    NOVA_LOGI("safeMode=%d", on?1:0);
}
void Engine::setNpcsEnabled(bool on){
    npcsEnabled_=on;
    NOVA_LOGI("npcsEnabled=%d", on?1:0);
}
void Engine::applySaveJson(const std::string& j){
    // 0.9.1: queue only. Java calls this from BOTH the GL thread (onSurfaceCreated)
    // and the UI thread (enterWorld, settings, shop buys). Applying inline mutated
    // world_.vehicles (push_back) and player state while the GL thread was stepping/
    // rendering -> use-after-free risk. The actual apply runs in frame() (GL thread).
    if(j.empty()) return;
    std::lock_guard<std::mutex> lk(saveMutex_);
    pendingSave_=j;
}
void Engine::applySaveJsonNow(const std::string& j){
    if(j.empty()) return;
    currency_=jlong(j,"currency",currency_); // 0.9.9: money removed from gameplay/UI; field kept only so old saves parse
    if(jhas(j,"koen")) currency_=jlong(j,"koen",currency_);
    // 0.9.9 Minecraft pivot fields (absent in old saves -> defaults: flat world, survival)
    { int wm=(int)jlong(j,"worldMode",worldMode_); if(wm!=worldMode_) setWorldMode(wm); }
    gameMode_=(int)jlong(j,"gameMode",gameMode_)==1?1:0;
    xp_=(int)jlong(j,"xp",xp_);
    auto parseInv=[&](const char* key,int* arr){
        std::string pat=std::string("\"")+key+"\":[";
        size_t p0=j.find(pat); if(p0==std::string::npos) return false;
        p0+=pat.size(); size_t p1=j.find(']',p0); if(p1==std::string::npos) return false;
        std::string body=j.substr(p0,p1-p0); int idx=0; size_t at=0;
        while(idx<INV_SIZE && at<body.size()){ arr[idx++]=std::atoi(body.c_str()+at); size_t c=body.find(',',at); if(c==std::string::npos) break; at=c+1; }
        return true; };
    if(!parseInv("blockInv",blockInv_) && !invInit_) giveStarterKit(blockInv_);
    parseInv("chestInv",chestInv_);
    parseInv("toolDur",toolDur_);
    invInit_=true;
    { // enchants: "ench":[[type,level],...] indexed by item id (sparse, only tools)
        size_t p0=j.find("\"ench\":[");
        if(p0!=std::string::npos){ std::string body=j.substr(p0,3000); size_t at=0; int idx=0;
            while(idx<INV_SIZE){ size_t b=body.find('[',at); if(b==std::string::npos) break;
                int t=0,l=0; std::sscanf(body.c_str()+b+1,"%d,%d",&t,&l); ench_[idx++]={t,l};
                size_t e=body.find(']',b); if(e==std::string::npos) break; at=e+1; } }
    }
    if(jhas(j,"bedX")){ bedX_=(float)jdouble(j,"bedX",bedX_); bedZ_=(float)jdouble(j,"bedZ",bedZ_); hasBed_=true; }
    kills_=(int)jlong(j,"kills",kills_);
    wanted_=(int)jlong(j,"wanted",wanted_);
    if(jhas(j,"playerX")&&jbool(j,"hasPos",false)){
        // 0.7: saved position may be inside a building/wall (quit indoors, old clinic
        // respawn bug) - relocate to nearest open point instead of spawning trapped.
        float sx=(float)jdouble(j,"playerX",player_.pos.x), sz=(float)jdouble(j,"playerZ",player_.pos.z);
        // 0.9.8: a Hong Kong-era saved position is outside the arena -> base spawn
        if(world_.flatMode){ if(std::abs(sx)>63||std::abs(sz)>63) placePlayer({0,0,0}); else placePlayer({sx,0,sz});
            player_.pos.y=arenaVoxel_.groundHeightAt(player_.pos.x,player_.pos.z); }
        else if(world_.arenaMode&&(std::abs(sx)>58||std::abs(sz)>53)) placePlayer(world_.spawnA);
        else placePlayer({sx, 0, sz});
    }
    // meds object {"bandage":n,...}
    size_t mp=j.find("\"meds\"");
    if(mp!=std::string::npos){ std::string sub=j.substr(mp,400);
        meds_[0]=(int)jlong(sub,"bandage",meds_[0]); meds_[1]=(int)jlong(sub,"painkiller",meds_[1]);
        meds_[2]=(int)jlong(sub,"surgery",meds_[2]); meds_[3]=(int)jlong(sub,"medkit",meds_[3]); }
    // attachments
    const char* at[6]={"reddot","scope4","silencer","grip","stock","extmag"};
    size_t ap=j.find("\"attachments\"");
    if(ap!=std::string::npos){ std::string sub=j.substr(ap,500); for(int i=0;i<6;i++) attach_[i]=jbool(sub,at[i],attach_[i]); }
    // completed missions (simple substring scan)
    for(auto& m: missions_) if(j.find("\""+m.id+"\"")!=std::string::npos){
        if(std::find(completed_.begin(),completed_.end(),m.id)==completed_.end()) completed_.push_back(m.id);
    }
    activeMission_=jstr(j,"activeMission",activeMission_);
    // loadout preset -> slots
    std::string lo=jstr(j,"loadout","assault");
    if(lo=="sniper"){ slots_[0]="mosin"; slots_[1]="pistol"; slots_[2]="knife"; armor_=30; }
    else if(lo=="scav"){ slots_[0]="knife"; slots_[1]="pistol"; slots_[2]="pistol"; armor_=20; }
    else { slots_[0]="m4a1"; slots_[1]="pistol"; slots_[2]="knife"; armor_=50; }
    // 0.9.8 admin values ride along in the save JSON (settings object is
    // flattened by SaveManager.exportText? no - parse defensively by key name)
    setAdmin((float)jdouble(j,"adminWalk",adminWalkMul_),(float)jdouble(j,"adminSprint",adminSprintMul_),
             (float)jdouble(j,"adminScale",adminScale_),jbool(j,"adminFly",adminFly_),
             (float)jdouble(j,"adminFlySpeed",adminFlySpeed_),(float)jdouble(j,"adminJump",adminJumpMul_),
             (float)jdouble(j,"adminGrav",adminGravMul_),jbool(j,"adminGod",adminGod_),jbool(j,"adminInfAmmo",adminInfAmmo_));
    // 0.9.8 WEAPON FIX: bought weapons live in the WAREHOUSE (ownedWeapons);
    // the warehouse 装备 button writes "equippedPrimary" and only then does
    // the primary slot change. Old code ignored ownedWeapons entirely, so a
    // bought akm/mp5/s12k could never be equipped or switched to.
    {
        auto owned=[&](const char* id){ return j.find(std::string("\"")+id+"\"")!=std::string::npos; };
        std::string eq=jstr(j,"equippedPrimary","");
        if(!eq.empty()&&wdef(eq)&&owned(eq.c_str())){ slots_[0]=eq; equippedPrimary_=eq; }
        else equippedPrimary_=slots_[0];
        // secondary/melee follow ownership when the preset ones are not owned
        if(!owned(slots_[1].c_str())&&owned("pistol")) slots_[1]="pistol";
        if(!owned(slots_[2].c_str())&&owned("knife")) slots_[2]="knife";
    }
    for(int i=0;i<3;i++){ const WDef* d=wdef(slots_[i]); mag_[i]=d->mag; reserve_[i]=d->mag*4; }
    slot_=0;
    // outfit / car color / upgrade / owned vehicles spawn at garage
    if(jhas(j,"outfitColor")){ int oc=(int)jlong(j,"outfitColor",0);
        static const float OC[6][3]={{0.12f,0.62f,0.78f},{0.85f,0.25f,0.2f},{0.2f,0.7f,0.3f},{0.95f,0.8f,0.2f},{0.6f,0.3f,0.85f},{0.15f,0.15f,0.18f}};
        oc=((oc%6)+6)%6; outfit_[0]=OC[oc][0]; outfit_[1]=OC[oc][1]; outfit_[2]=OC[oc][2];
        skeleton_.setOutfit(outfit_[0],outfit_[1],outfit_[2]); }
    carColorIdx_=(int)jlong(j,"carColor",-1);
    carUpgrade_=(int)jlong(j,"carUpgrade",0);
    { size_t ov=j.find("\"ownedVehicles\"");
      if(ov!=std::string::npos){ std::string sub=j.substr(ov,600);
        auto spawnOwned=[&](const char* type,const char* name,float r,float g,float b,float ms,float ox){
            for(auto& v: world_.vehicles) if(v.type==type && v.pos.x>-640 && v.pos.x<-560 && v.pos.z>-880 && v.pos.z<-820) return; // already spawned (SSP garage)
            Vehicle v; v.pos={-600+ox,0,-845}; v.yaw=1.57f; v.type=type; v.name=name; // 0.9 SSP garage front
            v.color[0]=r;v.color[1]=g;v.color[2]=b;v.color[3]=1; v.maxSpeed=ms+carUpgrade_*2.0f;
            if(carColorIdx_>=0){ static const float CC[6][3]={{0.8f,0.2f,0.15f},{0.2f,0.4f,0.9f},{0.15f,0.15f,0.18f},{0.9f,0.9f,0.92f},{0.95f,0.8f,0.2f},{0.2f,0.65f,0.3f}};
                int ci=((carColorIdx_%6)+6)%6; v.color[0]=CC[ci][0];v.color[1]=CC[ci][1];v.color[2]=CC[ci][2]; }
            world_.vehicles.push_back(v); };
        if(sub.find("\"sedan\"")!=std::string::npos) spawnOwned("sedan","我的轿车",0.8f,0.2f,0.15f,22,0);
        if(sub.find("\"pickup\"")!=std::string::npos) spawnOwned("pickup","我的皮卡",0.25f,0.45f,0.7f,20,3);
        if(sub.find("\"suv\"")!=std::string::npos) spawnOwned("suv","我的SUV",0.3f,0.3f,0.35f,21,-3);
        if(sub.find("\"moto\"")!=std::string::npos) spawnOwned("moto","我的摩托车",0.85f,0.35f,0.1f,28,1.5f);
        if(sub.find("\"taxi\"")!=std::string::npos) spawnOwned("taxi","我的出租车",0.95f,0.8f,0.2f,22,-1.5f);
      } }
    // settings nested
    size_t sp=j.find("\"settings\"");
    if(sp!=std::string::npos){ std::string sub=j.substr(sp,800);
        sens_=(float)jdouble(sub,"sens",sens_); invertY_=jbool(sub,"invertY",invertY_);
        invertMove_=jbool(sub,"invertMove",invertMove_); quality_=jstr(sub,"quality",quality_);
        glassBlur_=quality_!="smooth";
        if(jhas(sub,"firstPerson")) firstPerson_=jbool(sub,"firstPerson",firstPerson_);
        if(jhas(sub,"glassBlur")) glassBlur_=jbool(sub,"glassBlur",glassBlur_)&&quality_!="smooth";
        sensAds_=(float)jdouble(sub,"sensAds",sensAds_); gyroSens_=(float)jdouble(sub,"gyroSens",gyroSens_);
        gyroSensAds_=(float)jdouble(sub,"gyroSensAds",gyroSensAds_); joySens_=(float)jdouble(sub,"joySens",joySens_);
        joyDeadzone_=clampf((float)jdouble(sub,"joyDeadzone",joyDeadzone_),0.0f,0.45f);
        gyroMode_=(int)jlong(sub,"gyroMode",gyroMode_); gyroSteer_=jbool(sub,"gyroSteer",gyroSteer_);
        gyroInvert_=jbool(sub,"gyroInvert",gyroInvert_);
        if(jhas(sub,"npcsEnabled")) npcsEnabled_=jbool(sub,"npcsEnabled",npcsEnabled_); // 0.9.1, default OFF
        qualityTier_ = quality_=="smooth"?0:(quality_=="hd"?2:1); renderer_.setQuality(qualityTier_);
    }
    if(jhas(j,"firstPerson")) firstPerson_=jbool(j,"firstPerson",firstPerson_);
    NOVA_LOGI("save applied currency=%ld kills=%d", currency_, kills_);
}
const MissionDef* Engine::curMission(){
    for(auto& m: missions_) if(m.id==activeMission_) return &m;
    return nullptr;
}
void Engine::startMission(const std::string& id){
    activeMission_=id; collectCount_=0; missionTimer_= (id=="m4")?300.0f:((id=="m7")?240.0f:0); // 0.9: 1:1 distances need longer timers
    escortPed_=-1;
    if(id=="m6"){ // escort: nearest civilian follows player
        float bd=1e9f;
        for(size_t i=0;i<world_.peds.size();i++){ auto& p=world_.peds[i]; if(p.hostile||!p.alive) continue;
            float dx=p.pos.x-player_.pos.x, dz=p.pos.z-player_.pos.z; float d=dx*dx+dz*dz;
            if(d<bd){bd=d; escortPed_=(int)i;} }
    }
}
void Engine::doReload(){
    const WDef* d=wdef(slots_[slot_]);
    if(d->mag<=0||reloadT_>0||mag_[slot_]>=d->mag||reserve_[slot_]<=0) return;
    reloadT_=d->reload;
}
void Engine::useMed(){
    if(bleed_&&meds_[0]>0){ meds_[0]--; bleed_=false; }
    else if(fracture_&&meds_[2]>0){ meds_[2]--; fracture_=false; }
    else if(hp_<100&&meds_[3]>0){ meds_[3]--; hp_=std::min(100.0f,hp_+50); }
    else if(meds_[1]>0){ meds_[1]--; pain_=0; }
}
// 0.9.3 stylised blood spray + ground decal (counts quality-gated, hard caps)
static void spawnBlood(World& w, Vec3 at, int count, unsigned& rng){
    auto rnd2=[&](){ rng=rng*1664525u+1013904223u; return (rng>>8)/16777216.0f; };
    for(int i=0;i<count && (int)w.particles.size()<240;i++){
        Particle pt; pt.pos=at;
        pt.vel={(rnd2()-0.5f)*3.0f, rnd2()*2.5f, (rnd2()-0.5f)*3.0f};
        pt.life=0.5f+rnd2()*0.5f;
        w.particles.push_back(pt);
    }
    if((int)w.decals.size()<40){ Decal dc; dc.pos={at.x,0.06f,at.z}; dc.life=20.0f; dc.size=0.8f+rnd2()*0.7f; w.decals.push_back(dc); }
}
void Engine::damagePlayer(float dmg){
    if(adminGod_ || gameMode_==1) return; // 0.9.8 admin 无敌 / 0.9.9 创造模式无敌
    if(curTool_>0 && ench_[curTool_].type==ENCH_PROTECTION) dmg *= (1.0f - 0.08f*ench_[curTool_].level); // 保护附魔
    if(armor_>0){ float absorbed=std::min(armor_,dmg*0.6f); armor_-=absorbed; dmg-=absorbed; }
    hp_-=dmg; dmgFlash_=1.0f;
    spawnBlood(world_, {player_.pos.x,1.2f,player_.pos.z}, qualityTier_==0?5:12, rng_);
    if(rnd()<0.25f) bleed_=true;
    if(rnd()<0.15f) fracture_=true;
    // 0.9.4: death plays a short ragdoll-lite fall before the clinic respawn
    // (respawnClinic still does the fee/position work when the timer ends).
    if(hp_<=0 && dyingT_<0) dyingT_=0;
}
void Engine::respawnClinic(){
    hp_=100; bleed_=false; fracture_=false; pain_=0; hunger_=std::max(hunger_,60.0f);
    world_.drivingIdx=-1;
    if(world_.flatMode){ // 0.9.9 flat: respawn at bed if set, else world spawn
        deaths_++;
        placePlayer(hasBed_?Vec3{bedX_,0,bedZ_}:Vec3{0,0,0});
        player_.pos.y = arenaVoxel_.groundHeightAt(player_.pos.x,player_.pos.z);
        camYaw_=0; fpPitch_=0; NOVA_LOGI("flat respawn");
        return;
    }
    if(world_.arenaMode){ // 0.9.8 arena: respawn at own team base (LAN-aware)
        deaths_++;
        bool teamB = lan_.active() && lan_.myTeam()==1;
        if(!lan_.active()) scoreB_++; // solo arena: B target team scores (LAN scores are host-owned)
        placePlayer(teamB?world_.spawnB:world_.spawnA); camYaw_=teamB?3.14159f:0; fpPitch_=0;
        NOVA_LOGI("arena respawn at team base");
        return;
    }
    // 0.9.9: money removed — no respawn fee anywhere.
    // 0.7 FIX: old respawn {-32,0,8} was INSIDE the clinic building (footprint z -5..9),
    // camera facing the interior wall = "画面无法移动" screenshot. Respawn outside the door.
    placePlayer({420,0,592}); // 0.9 Wan Chai clinic door front
    NOVA_LOGI("respawn at clinic, fee 500");
}
void Engine::hitPed(Ped& p,float dmg,bool /*head*/){
    p.hp-=dmg; hitmark_=1.0f;
    spawnBlood(world_, {p.pos.x,1.2f,p.pos.z}, qualityTier_==0?6:14, rng_);
    if(p.hp<=0&&p.alive){
        p.alive=false; p.down=true; p.downTimer=8; kills_++;
        p.ragdollT=0; p.ragdollSeed=rnd()*10.0f; // 0.9.4 limp flail (Renderer)
        if(!p.hostile) wanted_=std::min(5,wanted_+1);
        if(world_.arenaMode&&p.team==1) scoreA_++; // 0.9.8 arena: downing a B target scores for A
    }
}
void Engine::hitMob(Mob& m, float dmg){
    if(!m.alive) return;
    m.hp-=dmg; m.hurtT=0.3f; hitmark_=1.0f;
    spawnBlood(world_, {m.pos.x,m.pos.y+0.7f,m.pos.z}, qualityTier_==0?4:8, rng_);
    // passive animals flee
    if(m.kind<3){ float dx=m.pos.x-player_.pos.x, dz=m.pos.z-player_.pos.z; float l=std::sqrt(dx*dx+dz*dz)+0.01f;
        m.tx=m.pos.x+dx/l*8; m.tz=m.pos.z+dz/l*8; m.retarget=2.0f; }
    if(m.hp<=0){
        m.alive=false; kills_++;
        if(gameMode_==0){ // survival drops + XP
            if(m.kind==0){ blockInv_[ITEM_PORK]+=1+(rnd()<0.5f?1:0); xp_+=1; }
            else if(m.kind==1){ blockInv_[ITEM_BEEF]+=1+(rnd()<0.5f?1:0); xp_+=1; }
            else if(m.kind==2){ blockInv_[BLK_WOOL]+=1; xp_+=1; }
            else if(m.kind==3){ blockInv_[ITEM_ROTTEN]+=1; xp_+=5; }
            else if(m.kind==4){ blockInv_[ITEM_BONE]+=1; xp_+=5; }
        }
        soundEvent_="hit";
    }
}
// 0.9.9 flat-world mobs: passive animals wander on grass by day; hostile
// night mobs spawn in survival at night and chase/attack the player.
// Caps by quality tier keep Kirin 985 frame rate safe.
void Engine::updateMobs(float dt){
    if(!world_.flatMode) return;
    bool night = dayTime_<6.5f || dayTime_>18.5f;
    int capPassive = qualityTier_==0?4:(qualityTier_==1?8:12);
    int capHostile = qualityTier_==0?2:(qualityTier_==1?4:6);
    mobSpawnT_-=dt;
    if(mobSpawnT_<=0){
        mobSpawnT_=2.0f;
        int np=0,nh=0; for(auto& m: world_.mobs) if(m.alive){ if(m.kind<3) np++; else nh++; }
        auto spawnAt=[&](int kind){
            float a=rnd()*6.283f, r=12+rnd()*20;
            float x=clampf(player_.pos.x+std::cos(a)*r,-60,60), z=clampf(player_.pos.z+std::sin(a)*r,-60,60);
            float gy=arenaVoxel_.groundHeightAt(x,z); if(gy<=0) return;
            Mob m; m.kind=kind; m.pos={x,gy,z}; m.tx=x; m.tz=z;
            m.hp = kind==0?10:(kind==1?12:(kind==2?8:(kind==3?20:16)));
            world_.mobs.push_back(m);
        };
        if(np<capPassive) spawnAt((int)(rnd()*3)%3);
        if(night && gameMode_==0 && nh<capHostile) spawnAt(3+(int)(rnd()*2)%2);
        // despawn far/dead
        world_.mobs.erase(std::remove_if(world_.mobs.begin(),world_.mobs.end(),[&](const Mob& m){
            if(!m.alive) return true;
            float dx=m.pos.x-player_.pos.x, dz=m.pos.z-player_.pos.z; return dx*dx+dz*dz>70*70;
        }),world_.mobs.end());
    }
    for(auto& m: world_.mobs){
        if(!m.alive) continue;
        m.hurtT=std::max(0.0f,m.hurtT-dt); m.atkCd-=dt; m.retarget-=dt;
        float dx=player_.pos.x-m.pos.x, dz=player_.pos.z-m.pos.z;
        float dist=std::sqrt(dx*dx+dz*dz);
        bool hostile = m.kind>=3;
        if(hostile && dist<28 && dyingT_<0){
            m.yaw=std::atan2(dx,dz);
            if(dist>1.6f){ m.pos.x+=dx/dist*2.6f*dt; m.pos.z+=dz/dist*2.6f*dt; m.walkPhase+=dt*8; }
            else if(m.atkCd<=0){ m.atkCd=1.0f; damagePlayer(m.kind==3?6:4); }
        } else {
            if(m.retarget<=0){ m.retarget=3+rnd()*4; m.tx=m.pos.x+(rnd()-0.5f)*16; m.tz=m.pos.z+(rnd()-0.5f)*16; }
            float wx=m.tx-m.pos.x, wz=m.tz-m.pos.z; float wl=std::sqrt(wx*wx+wz*wz);
            if(wl>0.5f){ m.yaw=std::atan2(wx,wz); m.pos.x+=wx/wl*1.2f*dt; m.pos.z+=wz/wl*1.2f*dt; m.walkPhase+=dt*6; }
        }
        m.pos.y=arenaVoxel_.groundHeightAt(m.pos.x,m.pos.z);
    }
}
void Engine::shoot(){
    const WDef* d=wdef(slots_[slot_]);
    if(slots_[slot_]=="knife"){
        fireCd_=d->rate; soundEvent_="swing";
        // 0.9.9: equipped sword/tool adds melee damage (+锋利 enchant)
        float mdmg=(float)d->dmg;
        if(curTool_>0){ mdmg += toolDamage(curTool_);
            if(ench_[curTool_].type==ENCH_SHARPNESS) mdmg += 2.0f*ench_[curTool_].level; }
        for(auto& p: world_.peds) if(p.alive&&!p.down){
            float dx=p.pos.x-player_.pos.x, dz=p.pos.z-player_.pos.z;
            if(dx*dx+dz*dz<4.8f) hitPed(p,mdmg,false);
        }
        for(auto& m: world_.mobs) if(m.alive){
            float dx=m.pos.x-player_.pos.x, dz=m.pos.z-player_.pos.z;
            if(dx*dx+dz*dz<4.8f) hitMob(m,mdmg);
        }
        if(lan_.active()) for(auto& rp: remotes_){ if(rp.dead) continue;
            float dx=rp.x-player_.pos.x, dz=rp.z-player_.pos.z;
            if(dx*dx+dz*dz<4.8f){ LanEvent he; he.kind=2; he.from=lan_.myId(); he.to=rp.id; he.dmg=(int16_t)mdmg; lan_.sendEvent(he); hitmark_=1.0f; }
        }
        return;
    }
    if(mag_[slot_]<=0){ doReload(); firing_=false; return; }
    if(!adminInfAmmo_) mag_[slot_]--; // 0.9.8 admin 无限弹药
    fireCd_=d->rate; gunKick_=0.03f; soundEvent_="shot";
    // 0.9.4: shell casing ejects right+up, arcs and bounces on the ground.
    if(qualityTier_>0 && (int)world_.particles.size()<300){
        float cs=std::sin(camYaw_), cc=std::cos(camYaw_);
        Particle cas; cas.kind=1; cas.life=1.6f;
        cas.pos={player_.pos.x+cs*0.4f-cc*0.25f, player_.pos.y+1.45f, player_.pos.z+cc*0.4f+cs*0.25f};
        cas.vel={-cc*(1.2f+rnd()*0.6f), 1.8f+rnd()*0.5f, cs*(1.2f+rnd()*0.6f)};
        world_.particles.push_back(cas);
    }
    for(auto& p: world_.peds){ float dx=p.pos.x-player_.pos.x, dz=p.pos.z-player_.pos.z;
        if(!p.hostile&&dx*dx+dz*dz<1600) p.fleeTimer=3.0f; }
    if(!d->auto_) firing_=false;
    // hitscan in NOVA convention: forward=(sin yaw*cosP, sinP, cos yaw*cosP)
    float cp=std::cos(fpPitch_), sp=std::sin(fpPitch_);
    float fx=std::sin(camYaw_)*cp, fy=sp, fz=std::cos(camYaw_)*cp;
    if(!firstPerson_){ // TP: aim along camera forward projected
        fx=std::sin(camYaw_); fz=std::cos(camYaw_); fy=0;
    }
    float spread = attach_[0]?0.997f:0.985f; // reddot improves cone
    // 0.9.4 stance stability: prone tightest, crouch in between (cone threshold)
    if (stance_==2) spread = std::min(0.999f, spread+0.008f);
    else if (stance_==1) spread = std::min(0.999f, spread+0.004f);
    if (diveT_>=0) spread = std::max(0.96f, spread-0.015f); // diving = wild shots
    Ped* best=nullptr; float bestD=1e9f; bool head=false;
    Vec3 eye{player_.pos.x,player_.pos.y+1.62f,player_.pos.z};
    for(auto& p: world_.peds){
        if(!p.alive||p.down) continue;
        float dx=p.pos.x-eye.x, dy=1.2f-eye.y, dz=p.pos.z-eye.z;
        float dist=std::sqrt(dx*dx+dy*dy+dz*dz);
        if(dist>90||dist<0.01f) continue;
        float dot=(dx*fx+dy*fy+dz*fz)/dist;
        if(dot>spread&&dist<bestD){ bestD=dist; best=&p; head=dot>0.995f; }
    }
    if(best) hitPed(*best, head?d->dmg*2.2f:d->dmg, head);
    // 0.9.9: LAN fire event + hitscan vs remote players (host owns hp/score)
    if(lan_.active()){
        LanEvent fe; fe.kind=1; fe.from=lan_.myId(); lan_.sendEvent(fe);
        LanPlayer* rb=nullptr; float rd=1e9f;
        for(auto& rp: remotes_){ if(rp.dead) continue;
            float dx=rp.x-eye.x, dy=(rp.y+1.2f)-eye.y, dz=rp.z-eye.z;
            float dist=std::sqrt(dx*dx+dy*dy+dz*dz);
            if(dist>90||dist<0.01f) continue;
            float dot=(dx*fx+dy*fy+dz*fz)/dist;
            if(dot>spread&&dist<rd){ rd=dist; rb=&rp; }
        }
        if(rb){ LanEvent he; he.kind=2; he.from=lan_.myId(); he.to=rb->id; he.dmg=(int16_t)d->dmg; lan_.sendEvent(he); hitmark_=1.0f; }
    }
    // 0.9.9: hitscan vs mobs (flat world animals/hostiles)
    {
        Mob* mb=nullptr; float md=1e9f;
        for(auto& m: world_.mobs){ if(!m.alive) continue;
            float dx=m.pos.x-eye.x, dy=(m.pos.y+0.7f)-eye.y, dz=m.pos.z-eye.z;
            float dist=std::sqrt(dx*dx+dy*dy+dz*dz);
            if(dist>60||dist<0.01f) continue;
            float dot=(dx*fx+dy*fy+dz*fz)/dist;
            if(dot>spread&&dist<md){ md=dist; mb=&m; }
        }
        if(mb) hitMob(*mb, (float)d->dmg);
    }
    // 0.9.4: bullets knock light props (cones/bins/light crates) + impact debris.
    {
        Prop* bp=nullptr; float bd=1e9f;
        for(auto& pr: world_.props){
            float dx=pr.pos.x-eye.x, dy=(pr.pos.y+pr.half.y)-eye.y, dz=pr.pos.z-eye.z;
            float dist=std::sqrt(dx*dx+dy*dy+dz*dz);
            if(dist>60||dist<0.01f) continue;
            float dotv=(dx*fx+dy*fy+dz*fz)/dist;
            if(dotv>0.985f&&dist<bd){ bd=dist; bp=&pr; }
        }
        if(bp && (!best || bd<bestD)){
            if(bp->mass<26.0f){
                float imp=140.0f/(bp->mass+6.0f);
                bp->vel.x+=fx*imp; bp->vel.z+=fz*imp; bp->vel.y+=1.2f;
                bp->yawVel+=(rnd()-0.5f)*6.0f;
                bp->tiltVX+=fz*1.4f; bp->tiltVZ+=-fx*1.4f;
                if(bp->kind==2) bp->tipTarget=1.35f;
                bp->sleeping=false; bp->sleepT=0;
            }
            if(qualityTier_>0) for(int i=0;i<5&&(int)world_.particles.size()<300;i++){
                Particle db; db.kind=2; db.life=0.7f+rnd()*0.5f;
                db.pos={bp->pos.x,bp->pos.y+bp->half.y,bp->pos.z};
                db.vel={(rnd()-0.5f)*3.5f, rnd()*3.0f, (rnd()-0.5f)*3.5f};
                world_.particles.push_back(db);
            }
        }
    }
}
void Engine::updatePeds(float dt){
    for(auto& p: world_.peds){
        if(p.down){ p.downTimer-=dt; p.ragdollT+=dt; if(p.downTimer<=0){ p.down=false; p.alive=true; p.hp=std::max(30.0f,p.hp);
            if(world_.arenaMode&&p.team==1){ p.hp=100; p.pos={world_.spawnB.x+(rnd()-0.5f)*10.0f,0,world_.spawnB.z+(rnd()-0.5f)*6.0f}; p.tx=p.pos.x; p.tz=p.pos.z; } // 0.9.8 arena bots respawn at B base
        } continue; }
        if(!p.alive) continue;
        float dx=player_.pos.x-p.pos.x, dz=player_.pos.z-p.pos.z;
        float dist=std::sqrt(dx*dx+dz*dz);
        if(p.hostile&&dist<34&&!world_.driving()){
            p.yaw=std::atan2(dx,dz);
            if(dist>12){ p.pos.x+=dx/dist*2.4f*dt; p.pos.z+=dz/dist*2.4f*dt; p.walkPhase+=dt*7; }
            p.shootCd-=dt;
            float detect = attach_[2]?0.6f:1.0f; // silencer reduces detection
            if(p.shootCd<=0&&dist<30*detect){ p.shootCd=0.8f+rnd()*0.7f;
                if(rnd()<std::max(0.08f,0.4f-dist*0.01f)) damagePlayer(5+rnd()*8); }
        } else if(p.fleeTimer>0 && dist<40) {
            p.fleeTimer-=dt;
            float fx=(p.pos.x-player_.pos.x), fz=(p.pos.z-player_.pos.z);
            float fl=std::sqrt(fx*fx+fz*fz); if(fl<0.1f){fx=1;fz=0;fl=1;}
            p.pos.x+=fx/fl*4.2f*dt; p.pos.z+=fz/fl*4.2f*dt; p.yaw=std::atan2(fx,fz); p.walkPhase+=dt*11;
        } else {
            p.retarget-=dt;
            if(p.retarget<=0){ p.retarget=3+rnd()*4; float bx=world_.arenaMode?55.0f:1470.0f, bz0=world_.arenaMode?-50.0f:-1570.0f, bz1=world_.arenaMode?50.0f:1670.0f; p.tx=clampf(p.pos.x+(rnd()-0.5f)*30,-bx,bx); p.tz=clampf(p.pos.z+(rnd()-0.5f)*30,bz0,bz1); }
            float wx=p.tx-p.pos.x, wz=p.tz-p.pos.z; float wl=std::sqrt(wx*wx+wz*wz);
            if(wl>0.5f){ p.pos.x+=wx/wl*1.4f*dt; p.pos.z+=wz/wl*1.4f*dt; p.yaw=std::atan2(wx,wz); p.walkPhase+=dt*7; }
        }
        if(world_.arenaMode){ p.pos.x=clampf(p.pos.x,-57,57); p.pos.z=clampf(p.pos.z,-52,52); }
        else { p.pos.x=clampf(p.pos.x,-1480,1480); p.pos.z=clampf(p.pos.z,-1580,1680); }
    }
}
void Engine::updatePolice(float dt){
    if(wanted_<=0) return;
    Vehicle& pc=world_.policeCar;
    float dx=player_.pos.x-pc.pos.x, dz=player_.pos.z-pc.pos.z;
    float dist=std::sqrt(dx*dx+dz*dz);
    // hiding: far from police for a while decays stars
    if(dist>45){ wantedDecayT_+=dt; if(wantedDecayT_>40){ wantedDecayT_=0; wanted_=std::max(0,wanted_-1); } }
    else wantedDecayT_=0;
    pc.yaw=std::atan2(dx,dz);
    float spd = dist>6 ? (13.0f + wanted_*2.5f) : 0;
    pc.pos.x+=std::sin(pc.yaw)*spd*dt; pc.pos.z+=std::cos(pc.yaw)*spd*dt;
    pc.speed=spd;
    if(dist<3.0f){
        policeCd_-=dt;
        if(policeCd_<=0){ policeCd_=5; long fine=800L*wanted_; currency_=std::max(0L,currency_-fine); wanted_=0;
            world_.drivingIdx=-1; placePlayer(world_.arenaMode?world_.spawnA:Vec3{120,0,-588}); soundEvent_="busted"; // 0.9.8 arena base / 0.9 TST police front
            NOVA_LOGI("busted, fine %ld",fine); }
    } else policeCd_=1.0f;
}
void Engine::updateMission(float dt){
    const MissionDef* m=curMission(); if(!m) return;
    if(m->kind==1){ // collect
        if(collectCount_>=3){
            currency_+=m->reward; completed_.push_back(m->id); activeMission_=""; collectCount_=0;
            NOVA_LOGI("mission %s complete", m->id.c_str());
        }
        return;
    }
    if(m->id=="m4"||m->id=="m7"){ missionTimer_-=dt; if(missionTimer_<=0){ activeMission_=""; return; } }
    if(m->kind==2 && escortPed_>=0 && escortPed_<(int)world_.peds.size()){
        auto& ep=world_.peds[escortPed_];
        float ex=player_.pos.x-ep.pos.x, ez=player_.pos.z-ep.pos.z;
        float el=std::sqrt(ex*ex+ez*ez);
        if(el>2.5f&&ep.alive&&!ep.down){ ep.pos.x+=ex/el*3.4f*dt; ep.pos.z+=ez/el*3.4f*dt; ep.yaw=std::atan2(ex,ez); ep.walkPhase+=dt*9; }
    }
    float dx=m->x-player_.pos.x, dz=m->z-player_.pos.z;
    if(dx*dx+dz*dz<16.0f){
        currency_+=m->reward; completed_.push_back(m->id); activeMission_="";
        NOVA_LOGI("mission %s complete", m->id.c_str());
    }
}
void Engine::setDemoMode(int mode, bool chunkDebug){
    chunkDebug_ = chunkDebug;
    if (mode == demoMode_) return;
    if (mode != 0 && demoMode_ == 0) { // entering a demo: remember HK spot
        hkSavedPos_ = player_.pos; hkPosSaved_ = true;
        world_.drivingIdx = -1; carAnimT_ = -1;
    }
    demoMode_ = mode;
    player_.vel = {}; player_.grounded = false; stance_ = 0; player_.half.y = 0.9f;
    if (mode == 1) {
        terrain_.chunks.keepActiveAt(Terrain::OX, Terrain::OZ); // spawn chunk = PERMANENT
        player_.pos = {Terrain::OX, terrain_.heightAt(Terrain::OX, Terrain::OZ) + 0.1f, Terrain::OZ};
        NOVA_LOGI("demo: procedural terrain on");
    } else if (mode == 2) {
        if (!voxel_.generated()) voxel_.generate();
        float cx = VoxelWorld::OX + 40.0f, cz = VoxelWorld::OZ + 40.0f;
        player_.pos = {cx, voxel_.groundHeightAt(cx, cz) + 0.1f, cz};
        NOVA_LOGI("demo: voxel blocks on");
    } else if (hkPosSaved_) {
        placePlayer(hkSavedPos_); hkPosSaved_ = false;
        NOVA_LOGI("demo off: back to HK");
    }
}
float Engine::demoGroundAt(float x, float z) const {
    if (demoMode_ == 1) return terrain_.heightAt(x, z);
    if (demoMode_ == 2) return voxel_.groundHeightAt(x, z);
    return 0.0f;
}
void Engine::demoStep(float dt){
    // Minimal on-foot controller for engine demos: same NOVA movement
    // convention as the HK game (F=(sin,cos), R=(-cos,sin)), velocity
    // accel/friction, gravity, jump; ground from the active module.
    dayTime_ += dt / 60.0f; if (dayTime_ >= 24) dayTime_ -= 24;
    float fwd = -joyY_, right = joyX_;
    if (invertMove_) fwd = -fwd;
    float len = std::sqrt(fwd * fwd + right * right);
    float speed = len > 0.92f ? 9.0f : 5.5f; // demo sprint = full stick push
    Vec3 wish{0, 0, 0};
    if (len > 0.05f) {
        float s = std::sin(camYaw_), c = std::cos(camYaw_);
        Vec3 w{fwd * s + right * (-c), 0, fwd * c + right * s};
        float wl = std::max(0.001f, w.length()); wish = {w.x / wl, 0, w.z / wl};
        playerYaw_ = firstPerson_ ? camYaw_ : std::atan2(w.x, w.z);
        animState_ = speed > 6 ? 2 : 1;
    } else { animState_ = 0; if (firstPerson_) playerYaw_ = camYaw_; }
    Vec3 target{wish.x * speed * std::min(1.0f, len), 0, wish.z * speed * std::min(1.0f, len)};
    if (len <= 0.05f) target = {0, 0, 0};
    float accel = player_.grounded ? 26.0f : 6.0f;
    float dvx = target.x - player_.vel.x, dvz = target.z - player_.vel.z;
    float dvLen = std::sqrt(dvx * dvx + dvz * dvz), maxDv = accel * dt;
    if (dvLen > maxDv && dvLen > 0.001f) { dvx *= maxDv / dvLen; dvz *= maxDv / dvLen; }
    player_.vel.x += dvx; player_.vel.z += dvz;
    if (jumpQueued_ && player_.grounded) { player_.vel.y = 8.5f; player_.grounded = false; }
    jumpQueued_ = false;
    player_.vel.y = std::max(player_.vel.y - 22.0f * dt, -38.0f);
    player_.pos.x += player_.vel.x * dt;
    player_.pos.z += player_.vel.z * dt;
    player_.pos.y += player_.vel.y * dt;
    float g = demoGroundAt(player_.pos.x, player_.pos.z);
    if (player_.pos.y <= g) { player_.pos.y = g; player_.vel.y = 0; player_.grounded = true; }
    else player_.grounded = false;
    if (!player_.grounded) animState_ = 3;
    promptCode_ = 0;
    if (demoMode_ == 1) {
        std::vector<int64_t> dropped;
        auto todo = terrain_.update(player_.pos.x, player_.pos.z, qualityTier_, 2, dropped);
        (void)todo; // Renderer syncs GL buffers from terrain_ each frame (same budget)
        demoChunksLoaded_ = (int)terrain_.loadedCount();
    } else if (demoMode_ == 2) {
        // dig = fire button edge, place = interact button edge (existing HUD buttons)
        Vec3 eye{player_.pos.x, player_.pos.y + stanceEye(), player_.pos.z};
        float cp = std::cos(fpPitch_), sp = std::sin(fpPitch_);
        Vec3 dir{std::sin(camYaw_) * cp, sp, std::cos(camYaw_) * cp};
        if (firing_ && !demoFirePrev_) {
            VoxelHit h = voxel_.raycast(eye, dir, 6.0f);
            if (h.hit && h.by > 0) voxel_.set(h.bx, h.by, h.bz, BLK_AIR);
        }
        if (actPressed_) {
            VoxelHit h = voxel_.raycast(eye, dir, 6.0f);
            if (h.hit) voxel_.set(h.bx + h.nx, h.by + h.ny, h.bz + h.nz, BLK_PLANK);
        }
    }
    demoFirePrev_ = firing_;
    actPressed_ = false;
}
void Engine::step(float dt){
    if (demoMode_ != 0) { demoStep(dt); return; } // 0.9.6 demos bypass HK gameplay entirely
    world_.chunkPlayerPos = player_.pos; // 0.9.6 chunk tiers for traffic/props
    world_.update(dt);
    dayTime_ += dt/60.0f; if(dayTime_>=24) dayTime_-=24; // 1 game hour per real minute
    weatherT_-=dt; if(weatherT_<=0){ weatherT_=120+rnd()*120; rain_ = rnd()<0.3f; }
    bool night = dayTime_<6.5f || dayTime_>18.5f;
    for(auto& v: world_.vehicles) v.headlights = night;
    world_.policeCar.headlights = night;
    dmgFlash_=std::max(0.0f,dmgFlash_-dt*1.5f);
    hitmark_=std::max(0.0f,hitmark_-dt*4.0f);
    gunKick_*=0.8f;
    if(bleed_ && gameMode_==0){ hp_-=1.2f*dt; if(hp_<=0 && dyingT_<0) dyingT_=0; }
    // 0.9.9 survival hunger: drains slowly (faster when sprinting); empty = hp drain, full = regen
    if(gameMode_==0 && world_.flatMode && dyingT_<0){
        hunger_=std::max(0.0f,hunger_-dt*(animState_==2?0.12f:0.04f));
        static float hungerTick=0; hungerTick+=dt;
        if(hungerTick>2.0f){ hungerTick=0;
            if(hunger_<=0 && hp_>1) hp_-=1;
            else if(hunger_>=80 && hp_<100) hp_=std::min(100.0f,hp_+1);
        }
    }
    digFailT_=std::max(0.0f,digFailT_-dt);
    updateMobs(dt);
    pain_=std::max(0.0f,pain_-dt);
    // 0.9.3 pickup/door-reach arm animation timer (0.5s sin curve in Renderer/Skeleton)
    if (pickupAnimT_>=0) { pickupAnimT_ += dt/0.5f; if (pickupAnimT_>=1.0f) pickupAnimT_=-1; }
    // 0.9.3 seagull cries near the harbour
    gullCryT_-=dt;
    if (gullCryT_<=0) { gullCryT_=7.0f+rnd()*8.0f; if (std::abs(player_.pos.z)<650.0f) soundEvent_="gull"; }
    // 0.9.3 enter/exit car animation (~0.6s): door swings, player slides in/out,
    // camera blends in Renderer via RenderState.carAnim. Input is ignored meanwhile.
    if (carAnimT_>=0) {
        carAnimT_ += dt/0.6f;
        float t = std::min(carAnimT_,1.0f);
        Vehicle& cv = world_.vehicles[carAnimIdx_];
        float d = t<0.35f ? t/0.35f : (t>0.7f ? (1.0f-t)/0.3f : 1.0f);
        cv.doorOpen = clampf(d,0.0f,1.0f);
        Vec3 seat{cv.pos.x,0,cv.pos.z};
        Vec3 start = carAnimEnter_ ? carAnimFrom_ : seat;
        Vec3 target = carAnimEnter_ ? seat : carAnimFrom_;
        float e = t*t*(3.0f-2.0f*t);
        player_.pos.x = start.x+(target.x-start.x)*e;
        player_.pos.z = start.z+(target.z-start.z)*e;
        player_.pos.y = 0; player_.vel = {0,0,0};
        playerYaw_ = cv.yaw; camYaw_ = cv.yaw;
        animState_=0; promptCode_=5;
        if (carAnimT_>=1.0f) {
            cv.doorOpen=0;
            if (carAnimEnter_) { world_.drivingIdx=carAnimIdx_; cv.speed=0; cv.traffic=false; }
            carAnimT_=-1; carAnimIdx_=-1;
        }
        actPressed_=false;
    } else if (world_.driving()) {
        Vehicle* car=world_.curCar();
        throttle_ = (gas_||btnJump_) ? 1.0f : 0.0f;
        brake_ = brakeBtn_ ? 1.0f : 0.0f;
        // Steering: yaw increase = turn LEFT in NOVA convention, so push-right (joyX>0 / steerR) => steer=-1.
        steer_ = (steerL_?1.0f:0.0f) + (steerR_?-1.0f:0.0f);
        if(steer_==0) steer_ = -joyX_;
        if(gyroSteer_ && gyroMode_!=0 && std::abs(gyroSteerVal_)>0.08f) steer_ = -gyroSteerVal_;
        // 0.8.1 anti-tunneling: substep driving so each substep moves <=~8cm; at
        // 28m/s with a frame spike a single step could jump through a thin wall.
        // Collision resolve runs after EVERY substep; cb.pos is refreshed per solid
        // (old code reused a stale box after pushing out).
        // 0.9.4: momentum collision — the velocity component into the wall is
        // reflected with restitution (bounce), tangential speed is kept (scrape),
        // and off-centre hits add yaw spin. Rain lowers grip (longer braking).
        {
            auto cols=world_.colliders(false);
            if(world_.arenaMode){ // 0.9.8: placed blocks also block cars
                int pbx=(int)std::floor(car->pos.x-arenaVoxel_.originX()), pbz=(int)std::floor(car->pos.z-arenaVoxel_.originZ());
                for(int dz=-1;dz<=1;dz++) for(int dx=-1;dx<=1;dx++)
                    for(int y=0;y<3;y++) if(arenaVoxel_.get(pbx+dx,y,pbz+dz)!=BLK_AIR)
                        cols.push_back(AABB::fromCenterHalf({arenaVoxel_.originX()+pbx+dx+0.5f,y+0.5f,arenaVoxel_.originZ()+pbz+dz+0.5f},{0.5f,0.5f,0.5f}));
            }
            float grip = rain_ ? 0.62f : 1.0f;
            int n=(int)std::ceil(car->vel.length()*dt/0.08f);
            n=std::max(n,(int)std::ceil(dt/(1.0f/120.0f)));
            n=std::max(1,std::min(n,32));
            float sdt=dt/n;
            for(int i=0;i<n;i++){
                car->drive(throttle_, steer_, brake_, handbrake_, sdt, grip);
                Body cb; cb.pos={car->pos.x,0,car->pos.z}; cb.half={1.0f,0.6f,1.6f}; cb.vel={0,0,0};
                for(auto& s: cols){
                    cb.pos={car->pos.x,0,car->pos.z}; // refresh after any push-out
                    if(!cb.box().overlaps(s)) continue;
                    // push out along smallest penetration axis (XZ); that axis is the hit normal
                    float px1=cb.box().max.x-s.min.x, px2=s.max.x-cb.box().min.x;
                    float pz1=cb.box().max.z-s.min.z, pz2=s.max.z-cb.box().min.z;
                    float m=std::min(std::min(px1,px2),std::min(pz1,pz2));
                    Vec3 nrm{0,0,0};
                    if(m==px1){ car->pos.x-=px1; nrm={-1,0,0}; } else if(m==px2){ car->pos.x+=px2; nrm={1,0,0}; }
                    else if(m==pz1){ car->pos.z-=pz1; nrm={0,0,-1}; } else { car->pos.z+=pz2; nrm={0,0,1}; }
                    float vn = car->vel.x*nrm.x + car->vel.z*nrm.z;
                    if(vn<0){
                        float impact=-vn;
                        car->vel.x -= nrm.x*vn*1.35f; // reflect with restitution 0.35
                        car->vel.z -= nrm.z*vn*1.35f;
                        car->vel.x*=0.92f; car->vel.z*=0.92f; // scrape loss
                        // off-centre hit -> spin (lever arm approx by hit side)
                        Vec3 f=car->fwdVec();
                        float side = f.x*nrm.z - f.z*nrm.x; // cross Y component
                        car->yawVel += side * impact * 0.06f;
                        car->suspYV += impact*0.12f; // suspension jolt
                        if(impact>4){ car->hp=std::max(0.0f,car->hp-impact*1.2f); soundEvent_="crash"; crashVol_=std::min(1.0f,0.25f+impact*0.06f);
                            if(qualityTier_>0) for(int di=0;di<6&&(int)world_.particles.size()<300;di++){
                                Particle db; db.kind=2; db.life=0.8f;
                                db.pos={car->pos.x,0.6f,car->pos.z};
                                db.vel={(rnd()-0.5f)*4.0f, rnd()*3.0f, (rnd()-0.5f)*4.0f};
                                world_.particles.push_back(db); } }
                        car->speed = car->fwdSpeed();
                    }
                }
                // 0.9.5 vehicle-vs-vehicle collision. Root cause of "cars pass
                // through each other": the driven car only tested statics
                // (colliders(false) excludes every vehicle). Now test the
                // yaw-AABB of every other vehicle each substep (no tunneling),
                // separate along the smallest penetration axis split by
                // inverse mass, exchange momentum along the normal with
                // restitution, spin from off-centre hits, damage both cars,
                // and scale the crash sound by impact speed.
                for (auto& ov : world_.vehicles) {
                    if (&ov == car) continue;
                    AABB a = car->box(), b = ov.box();
                    if (!a.overlaps(b)) continue;
                    float px1=a.max.x-b.min.x, px2=b.max.x-a.min.x;
                    float pz1=a.max.z-b.min.z, pz2=b.max.z-a.min.z;
                    float m=std::min(std::min(px1,px2),std::min(pz1,pz2));
                    Vec3 nrm{0,0,0}; float pen=m;
                    if(m==px1) nrm={-1,0,0}; else if(m==px2) nrm={1,0,0};
                    else if(m==pz1) nrm={0,0,-1}; else nrm={0,0,1};
                    float m1=car->massKg();
                    float m2=ov.massKg()*(ov.traffic?4.0f:1.0f); // scripted traffic: heavy
                    float tot=m1+m2;
                    car->pos.x += nrm.x*pen*(m2/tot); car->pos.z += nrm.z*pen*(m2/tot);
                    ov.pos.x  -= nrm.x*pen*(m1/tot); ov.pos.z  -= nrm.z*pen*(m1/tot);
                    // other car's velocity: traffic moves scripted, parked use vel
                    Vec3 ovVel = ov.traffic ? Vec3{std::sin(ov.yaw)*ov.speed,0,std::cos(ov.yaw)*ov.speed} : ov.vel;
                    float vrel = (car->vel.x-ovVel.x)*nrm.x + (car->vel.z-ovVel.z)*nrm.z;
                    if (vrel < 0) {
                        float e=0.25f;
                        float jimp = -(1.0f+e)*vrel/(1.0f/m1+1.0f/m2);
                        car->vel.x += nrm.x*jimp/m1; car->vel.z += nrm.z*jimp/m1;
                        if (!ov.traffic) { ov.vel.x -= nrm.x*jimp/m2; ov.vel.z -= nrm.z*jimp/m2; }
                        else ov.dwellT = std::max(ov.dwellT, 1.2f); // traffic stops after a hit
                        float impact=-vrel;
                        // spin from the lateral offset of the two centres
                        // (off-centre T-bone spins both cars; dead-centre doesn't)
                        Vec3 rel{car->pos.x-ov.pos.x,0,car->pos.z-ov.pos.z};
                        float off = rel.x*nrm.z - rel.z*nrm.x;
                        car->yawVel += off*impact*0.06f;
                        ov.yawVel  -= off*impact*0.06f*(m1/m2);
                        car->suspYV += impact*0.1f; ov.suspYV += impact*0.08f;
                        if (impact>2.5f) {
                            car->hp=std::max(0.0f,car->hp-impact*1.1f);
                            ov.hp=std::max(0.0f,ov.hp-impact*1.1f);
                            soundEvent_="crash";
                            crashVol_=std::min(1.0f,0.25f+impact*0.06f);
                            if(qualityTier_>0) for(int di=0;di<6&&(int)world_.particles.size()<300;di++){
                                Particle db; db.kind=2; db.life=0.8f;
                                db.pos={(car->pos.x+ov.pos.x)*0.5f,0.6f,(car->pos.z+ov.pos.z)*0.5f};
                                db.vel={(rnd()-0.5f)*4.0f, rnd()*3.0f, (rnd()-0.5f)*4.0f};
                                world_.particles.push_back(db); }
                        }
                        car->speed = car->fwdSpeed();
                        ov.speed = ov.fwdSpeed();
                    }
                }
            }
            // ground following for suspension (curbs, pier deck, bridge deck)
            float gy = groundHeightAt(car->pos.x, car->pos.z, cols, car->pos.y, 0.8f);
            car->groundY = gy>-1e8f ? gy : 0.0f;
            // heavy props slow the car a little (light ones just fly, in updateProps)
            for(auto& pr: world_.props){
                if(pr.mass>=30.0f && pr.box().overlaps(car->box()) && car->vel.length()>3.0f){
                    car->vel.x*=0.94f; car->vel.z*=0.94f; car->speed=car->fwdSpeed();
                }
            }
        }
        // hit peds (non-graphic: down, wanted+1)
        for(auto& p: world_.peds){
            if(p.alive&&!p.down&&std::abs(car->speed)>3){
                float dx=car->pos.x-p.pos.x, dz=car->pos.z-p.pos.z;
                if(dx*dx+dz*dz<4.8f){ p.down=true; p.downTimer=6; p.ragdollT=0; p.ragdollSeed=rnd()*10.0f; p.hp=std::max(10.0f,p.hp-30); if(!p.hostile) wanted_=std::min(5,wanted_+1); car->vel.x*=0.5f; car->vel.z*=0.5f; car->speed=car->fwdSpeed(); }
            }
        }
        if (actPressed_ && std::abs(car->speed) < 0.5f) {
            // 0.9.3: animated exit (door swing + step out), never into a wall
            int idx = world_.drivingIdx;
            world_.drivingIdx = -1;
            carAnimT_=0; carAnimEnter_=false; carAnimIdx_=idx;
            carAnimFrom_ = findOpenPoint({car->pos.x + 2.2f, 0, car->pos.z});
            soundEvent_="door";
        }
        if(world_.driving()){ player_.pos = car->pos; camYaw_ = car->yaw; }
        // 0.9.4 tire skid marks: hard lateral slide leaves fading streaks
        if (world_.driving() && std::abs(car->latSpeed())>3.5f && std::abs(car->fwdSpeed())>6.0f && (int)world_.decals.size()<160) {
            Decal sk; sk.kind=1; sk.life=14.0f; sk.size=1.6f; sk.yaw=car->yaw;
            Vec3 f=car->fwdVec(); Vec3 r=car->rightVec();
            sk.pos={car->pos.x - f.x*1.2f + r.x*0.7f, 0.07f, car->pos.z - f.z*1.2f + r.z*0.7f};
            world_.decals.push_back(sk);
            sk.pos={car->pos.x - f.x*1.2f - r.x*0.7f, 0.07f, car->pos.z - f.z*1.2f - r.z*0.7f};
            world_.decals.push_back(sk);
        }
        animState_ = 0; promptCode_=5;
    } else {
        // ---- FIXED movement (see test): F=(sin yaw,cos yaw), R=(-cos yaw,sin yaw) ----
        // joyY<0 (push up) => fwd>0. Old code used R=(+cos,-sin) = LEFT, inverting strafe.
        // 0.9.4: velocity-based movement — horizontal velocity accelerates toward
        // the input target (no instant start/stop), ground friction decelerates
        // when input is released, air control is weaker. Top speeds unchanged.
        float fwd = -joyY_, right = joyX_;
        if(invertMove_) fwd=-fwd;
        float len = std::sqrt(fwd*fwd+right*right);
        bool sprint = len>0.92f && stam_>5 && fwd>0 && !ads_ && stance_==0;
        float speed = (sprint?8.5f*adminSprintMul_:5.0f*adminWalkMul_)*(fracture_?0.6f:1.0f)*(ads_?0.55f:1.0f)*(slots_[slot_]=="knife"?1.15f:1.0f); // 0.9.8 admin speed
        // 0.9.4 stance: crouch slower+lower, prone crawl; collider height follows.
        // Standing back up is blocked if the taller box would hit a ceiling.
        {
            float wantHalf = stance_==2?0.28f:(stance_==1?0.55f:0.9f);
            if (wantHalf > player_.half.y) {
                Body probe=player_; probe.half.y=wantHalf;
                bool blocked=false;
                for (const auto& s2 : world_.colliders(true)) if (probe.box().overlaps(s2)) { blocked=true; break; }
                if (!blocked) player_.half.y=wantHalf; else stance_ = (player_.half.y>0.6f?0:(player_.half.y>0.35f?1:2));
            } else player_.half.y=wantHalf;
            speed *= stance_==2?0.25f:(stance_==1?0.5f:1.0f);
            if (diveT_>=0) { diveT_+=dt; if (player_.grounded && diveT_>0.25f) { if (diveT_>0.65f) diveT_=-1; } speed*=0.3f; }
            // lean: smooth toward held side, clamped later by wall raycast in render state
            float leanT = (leanR_?1.0f:0.0f) - (leanL_?1.0f:0.0f);
            leanAmt_ += (leanT-leanAmt_) * std::min(1.0f, dt*10.0f);
            if (stance_==2) leanAmt_=0; // no lean while prone
        }
        if(sprint&&len>0.12f) stam_=std::max(0.0f,stam_-18*dt); else stam_=std::min(100.0f,stam_+14*dt);
        auto cols = world_.colliders(true);
        // 0.9.8 arena 搭方块: solid blocks near the player become AABB
        // colliders (stand/climb on placed blocks via normal physics).
        if(world_.arenaMode){
            int pbx=(int)std::floor(player_.pos.x-arenaVoxel_.originX()), pbz=(int)std::floor(player_.pos.z-arenaVoxel_.originZ());
            for(int dz=-1;dz<=1;dz++) for(int dx=-1;dx<=1;dx++)
                for(int y=0;y<VoxelWorld::CY;y++) if(blockSolid(arenaVoxel_.get(pbx+dx,y,pbz+dz)))
                    cols.push_back(AABB::fromCenterHalf({arenaVoxel_.originX()+pbx+dx+0.5f,y+0.5f,arenaVoxel_.originZ()+pbz+dz+0.5f},{0.5f,0.5f,0.5f}));
            // place/dig (queued by HUD buttons; raycast 6m, else ground ahead).
            // 0.9.9 rules: survival place consumes inventory, dig yields drops
            // (tool-tier gated for stone/ores, bedrock unbreakable); creative is
            // unlimited + instant. Tool durability ticks in survival (耐久 enchant
            // gives a chance to skip the tick).
            if(placeQueued_||digQueued_){
                Vec3 eye{player_.pos.x, player_.pos.y+stanceEye(), player_.pos.z};
                float cp=std::cos(fpPitch_), sp=std::sin(fpPitch_);
                Vec3 dir{std::sin(camYaw_)*cp, sp, std::cos(camYaw_)*cp};
                VoxelHit h=arenaVoxel_.raycast(eye,dir,6.0f);
                auto useTool=[&](){
                    if(gameMode_!=0 || curTool_<=0) return;
                    if(ench_[curTool_].type==ENCH_UNBREAKING && rnd() < 0.25f*ench_[curTool_].level) return;
                    if(--toolDur_[curTool_]<=0){ blockInv_[curTool_]=0; toolDur_[curTool_]=0; curTool_=0; soundEvent_="break"; }
                };
                if(digQueued_){
                    if(h.hit){
                        uint8_t bt=arenaVoxel_.get(h.bx,h.by,h.bz);
                        int need=blockDigPowerNeeded(bt);
                        if(need>=99){ digFailT_=2.0f; } // bedrock
                        else if(gameMode_==0 && digPower()<need){ digFailT_=2.0f; soundEvent_="deny"; }
                        else {
                            arenaVoxel_.set(h.bx,h.by,h.bz,BLK_AIR);
                            int di,dc; blockDrop(bt,di,dc);
                            if(di>0 && dc>0){
                                int bonus=0;
                                if(curTool_>0 && ench_[curTool_].type==ENCH_FORTUNE && blockXp(bt)>0 && rnd()<0.25f*ench_[curTool_].level) bonus=dc;
                                blockInv_[di]=std::min(9999,blockInv_[di]+dc+bonus);
                            }
                            if(gameMode_==0) xp_+=blockXp(bt);
                            useTool(); soundEvent_="dig";
                        }
                    }
                } else {
                    int tx,ty,tz; bool have=false;
                    if(h.hit){ tx=h.bx+h.nx; ty=h.by+h.ny; tz=h.bz+h.nz; have=true; }
                    else { // no block targeted: place on the ground 2.5m ahead (first block)
                        float gx=player_.pos.x+std::sin(camYaw_)*2.5f, gz=player_.pos.z+std::cos(camYaw_)*2.5f;
                        tx=(int)std::floor(gx-arenaVoxel_.originX()); tz=(int)std::floor(gz-arenaVoxel_.originZ());
                        ty=(int)arenaVoxel_.groundHeightAt(gx,gz); have=true;
                    }
                    if(have && ty>=0 && ty<VoxelWorld::CY){
                        uint8_t cur=arenaVoxel_.get(tx,ty,tz);
                        if(cur==BLK_AIR || cur==BLK_WATER || cur==BLK_FLOWER){
                            if(gameMode_==1 || blockInv_[selBlock_]>0){
                                arenaVoxel_.set(tx,ty,tz,(uint8_t)selBlock_);
                                if(gameMode_==0) blockInv_[selBlock_]--;
                                soundEvent_="place";
                            } else { digFailT_=2.0f; soundEvent_="deny"; }
                        }
                    }
                }
                placeQueued_=digQueued_=false;
            }
        }
        // 0.9.4 slope handling: sample ground height ahead of the feet. Uphill
        // (>0.15m rise over 0.7m) slows the target speed; a steep drop/rise
        // across the body (>0.7m over 1m, terrace edges) slides the player
        // downhill. AABB tops are flat, so "slope" = height difference (honest
        // simplification, documented in README).
        float groundHere = groundHeightAt(player_.pos.x, player_.pos.z, cols, player_.pos.y);
        if (groundHere < -1e8f) groundHere = 0;
        float slopeFactor = 1.0f;
        Vec3 wishDir{0,0,0};
        if (len > 0.05f) { // 0.7: was 0.12, stacked with Java+native deadzones it ate small pushes
            float s = std::sin(camYaw_), c = std::cos(camYaw_);
            Vec3 wish{ fwd*s + right*(-c), 0, fwd*c + right*(s) };
            float wl = std::max(0.001f, wish.length());
            wishDir = {wish.x/wl, 0, wish.z/wl};
            float ahead = groundHeightAt(player_.pos.x + wishDir.x*0.7f, player_.pos.z + wishDir.z*0.7f, cols, player_.pos.y);
            if (ahead > -1e8f && ahead - groundHere > 0.15f) slopeFactor = 0.62f; // uphill slog
            playerYaw_ = firstPerson_ ? camYaw_ : std::atan2(wish.x, wish.z);
            animState_ = sprint ? 2 : 1;
        } else { animState_ = 0; if(firstPerson_) playerYaw_=camYaw_; }
        // 0.9.4 water wading: in the shallows (beach / pier edges) movement is
        // slowed and splashes spawn. Deep harbour entry stays blocked by the
        // seawalls; there is no swimming (documented honestly).
        // 0.9.4 dust/sand kicked up at the feet on the south beach + farm dirt
        if (qualityTier_>0 && player_.grounded && (player_.pos.z>1520.0f || player_.pos.x<-1000.0f)) {
            float hsp2 = std::sqrt(player_.vel.x*player_.vel.x + player_.vel.z*player_.vel.z);
            if (hsp2>2.0f && rnd()<0.35f && (int)world_.particles.size()<300) {
                Particle du; du.kind=4; du.life=0.5f;
                du.pos={player_.pos.x,0.15f,player_.pos.z};
                du.vel={(rnd()-0.5f)*0.8f, 0.5f+rnd()*0.5f, (rnd()-0.5f)*0.8f};
                world_.particles.push_back(du);
            }
        }
        inWater_ = world_.inWaterRect(player_.pos.x, player_.pos.z) && player_.pos.y < 0.35f;
        // 0.9.9 voxel water (flat ponds): swim = reduced gravity + hold jump to rise
        bool voxelWater = world_.flatMode && blockAt(player_.pos.x,player_.pos.y+0.3f,player_.pos.z)==BLK_WATER;
        bool onLadder = world_.flatMode && blockAt(player_.pos.x,player_.pos.y+0.3f,player_.pos.z)==BLK_LADDER;
        if(voxelWater) inWater_=true;
        if (inWater_) {
            slopeFactor *= 0.55f;
            splashT_ -= dt;
            float hsp = std::sqrt(player_.vel.x*player_.vel.x + player_.vel.z*player_.vel.z);
            if (splashT_ <= 0 && hsp > 0.8f) {
                splashT_ = 0.28f;
                if (soundEvent_.empty()) soundEvent_ = "splash";
                if (qualityTier_ > 0) for (int i = 0; i < 4 && (int)world_.particles.size() < 300; i++) {
                    Particle sp; sp.kind = 3; sp.life = 0.45f;
                    sp.pos = {player_.pos.x, 0.12f, player_.pos.z};
                    sp.vel = {(rnd()-0.5f)*1.6f, 1.0f+rnd()*0.8f, (rnd()-0.5f)*1.6f};
                    world_.particles.push_back(sp);
                }
            }
        }
        {
            float mag = speed * std::min(1.0f, len) * slopeFactor;
            Vec3 target{ wishDir.x * mag, 0, wishDir.z * mag };
            if (len <= 0.05f) target = {0,0,0};
            float accel = player_.grounded ? (len > 0.05f ? 26.0f : (rain_ ? 16.0f : 30.0f)) : 6.0f;
            float dvx = target.x - player_.vel.x, dvz = target.z - player_.vel.z;
            float dvLen = std::sqrt(dvx*dvx + dvz*dvz);
            float maxDv = accel * dt;
            if (dvLen > maxDv && dvLen > 0.001f) { dvx *= maxDv/dvLen; dvz *= maxDv/dvLen; }
            player_.vel.x += dvx; player_.vel.z += dvz;
            // steep-slope slide: strong height difference across 1m pushes downhill
            if (player_.grounded) {
                float gF = groundHeightAt(player_.pos.x + std::sin(camYaw_), player_.pos.z + std::cos(camYaw_), cols, player_.pos.y);
                float gB = groundHeightAt(player_.pos.x - std::sin(camYaw_), player_.pos.z - std::cos(camYaw_), cols, player_.pos.y);
                if (gF > -1e8f && gB > -1e8f && std::abs(gF - gB) > 0.7f) {
                    float dir = (gF < gB) ? 1.0f : -1.0f; // toward the lower side
                    player_.vel.x += std::sin(camYaw_) * dir * 6.0f * dt;
                    player_.vel.z += std::cos(camYaw_) * dir * 6.0f * dt;
                }
            }
        }
        if (jumpQueued_ && player_.grounded) { player_.vel.y = 8.5f*adminJumpMul_; player_.grounded = false; } // 0.9.8 admin jump
        jumpQueued_=false;
        if (adminFly_ || gameMode_==1) { // 0.9.8 admin 升空 / 0.9.9 创造模式飞行： jump held = rise, crouch = sink
            float fs = adminFly_?adminFlySpeed_:10.0f;
            player_.vel.y = btnJump_ ? fs : (stance_>=1 ? -fs : 0.0f);
            player_.grounded = false;
        } else if (voxelWater) { // swim: hold jump to rise, gentle sink otherwise
            player_.vel.y = btnJump_ ? 3.2f : std::max(player_.vel.y, -2.0f);
            player_.grounded = false;
        } else if (onLadder) { // climb: hold jump to go up
            if(btnJump_) player_.vel.y = 3.0f;
        }
        if (!player_.grounded) animState_ = 3;
        player_.landed = false; player_.landSpeed = 0; player_.hitHead = false;
        stepBody(player_, dt, cols, -22.0f*adminGravMul_*(voxelWater?0.22f:1.0f)); // 0.9.8 admin gravity / 0.9.9 swim buoyancy
        // 0.9.4 landing impact: camera dip + thud; falls above ~11 m/s hurt,
        // above ~16 m/s also risk a fracture (existing medical system).
        if (player_.landed && player_.landSpeed > 5.0f) {
            landDip_ = std::min(0.32f, player_.landSpeed * 0.018f);
            if (soundEvent_.empty()) soundEvent_ = "land";
            if (player_.landSpeed > 11.0f) {
                float dmg = (player_.landSpeed - 11.0f) * 4.0f;
                if(!adminGod_ && gameMode_==0 && !voxelWater) hp_ -= dmg; dmgFlash_ = 1.0f; // fall damage (creative/water immune)
                if (player_.landSpeed > 16.0f && rnd() < 0.5f) fracture_ = true;
                if (hp_ <= 0 && dyingT_ < 0) dyingT_ = 0;
            }
        }
        if (player_.hitHead && soundEvent_.empty()) soundEvent_ = "land";
        if(world_.flatMode){ player_.pos.x=clampf(player_.pos.x,-63,63); player_.pos.z=clampf(player_.pos.z,-63,63); } // 0.9.9 flat bounds
        else if(world_.arenaMode){ player_.pos.x=clampf(player_.pos.x,-58,58); player_.pos.z=clampf(player_.pos.z,-53,53); } // 0.9.8 arena bounds
        else { player_.pos.x=clampf(player_.pos.x,-1480,1480); player_.pos.z=clampf(player_.pos.z,-1580,1680); } // 0.9 HK bounds
        // 0.7 unstuck: still overlapping solid after depenetration for >0.5s -> teleport out
        if (bodyOverlaps(player_, cols)) {
            stuckT_ += dt;
            if (stuckT_ > 0.5f) {
                NOVA_LOGI("unstuck: teleporting player out of geometry");
                placePlayer(player_.pos);
            }
        } else stuckT_ = 0;
        // shooting / reload
        fireCd_-=dt;
        if(reloadT_>0){ reloadT_-=dt; if(reloadT_<=0){ const WDef* d=wdef(slots_[slot_]); int cap=d->mag; if(attach_[5]) cap=cap*3/2; int need=cap-mag_[slot_]; int take=std::min(need,reserve_[slot_]); mag_[slot_]+=take; reserve_[slot_]-=take; } }
        if(firing_&&fireCd_<=0&&reloadT_<=0) shoot();
        // prompt + interact
        promptCode_=0;
        Door* d = world_.nearestDoor(player_.pos, 3.2f);
        int vi = world_.nearestVehicle(player_.pos, 3.5f);
        int li = world_.nearestLoot(player_.pos, 3.4f);
        int si=world_.nearestShop(player_.pos,4.5f);
        if(si>=0) promptCode_=6;
        else if(d) promptCode_=d->open?2:1; else if(vi>=0) promptCode_=3; else if(li>=0) promptCode_=4;
        if (actPressed_) {
            if (si>=0) { pendingShop_=world_.shops[si].type; }
            else if (d) { d->open = !d->open; d->target = d->open ? 1.85f : 0.0f; pickupAnimT_=0; /* hand reach */ }
            else if (vi>=0) { carAnimT_=0; carAnimEnter_=true; carAnimIdx_=vi; carAnimFrom_=player_.pos; soundEvent_="door"; }
            else if (li>=0) action("loot");
        }
    }
    actPressed_ = false;
    // 0.9.4: dynamic props step (player/car impulses inside). Colliders here
    // exclude cars (props rest on static geometry only).
    {
        auto pcols = world_.colliders(false);
        const Vehicle* pcar = world_.driving() ? world_.curCar() : nullptr;
        world_.updateProps(dt, pcols, player_.pos, player_.vel, pcar);
    }
    // 0.9.4: walking into a door panel shoves it (momentum); the spring in
    // Door::update swings it back toward its open/closed target and settles.
    if (!world_.driving()) {
        Door* pd = world_.nearestDoor(player_.pos, 1.6f);
        if (pd && player_.box().overlaps(pd->box())) {
            float hsp = std::sqrt(player_.vel.x*player_.vel.x + player_.vel.z*player_.vel.z);
            if (hsp > 1.0f) pd->angVel += (pd->open ? -1.0f : 1.0f) * hsp * 0.55f;
        }
    }
    landDip_ = std::max(0.0f, landDip_ - dt * 1.4f);
    // 0.9.4 ragdoll-lite death: fall for ~1.1s (Skeleton flail via ragdoll
    // blend in frame()), then the clinic respawn runs as before.
    if (dyingT_ >= 0) {
        dyingT_ += dt;
        player_.vel.x = 0; player_.vel.z = 0;
        if (dyingT_ >= 1.1f) { dyingT_ = -1; respawnClinic(); }
    }
    // 0.9.1: NPCs (pedestrians, hostiles, police) are OFF by default for map testing.
    // Wanted stars may still accumulate from vehicle hits but no police spawns/chases
    // while disabled; re-enable via settings toggle 行人/NPC.
    if(npcsEnabled_){
        updatePeds(dt);
        updatePolice(dt);
    }
    updateMission(dt);
    animTime_ += dt;
    float speed01 = world_.driving() ? 0 : clampf(std::sqrt(player_.vel.x*player_.vel.x+player_.vel.z*player_.vel.z)/5.2f,0,1);
    float bend = pickupAnimT_>=0 ? std::sin(std::min(pickupAnimT_,1.0f)*3.14159f) : 0.0f;
    float limp = (fracture_ || hp_<35.0f) ? 1.0f : 0.0f; // 0.9.3 injured pose
    float rag = dyingT_ >= 0 ? clampf(dyingT_ * 2.2f, 0.0f, 1.0f) : 0.0f;
    skeleton_.update(animTime_, animState_, speed01, dt, bend, limp, rag, diveT_>=0?3:stance_);
}
void Engine::frame(float dt){
    if(!initialized_) return;
    { // 0.9.1: apply queued save on the GL thread (see applySaveJson)
        std::string pending;
        { std::lock_guard<std::mutex> lk(saveMutex_); pending.swap(pendingSave_); }
        if(!pending.empty()) applySaveJsonNow(pending);
    }
    if(pendingWorldMode_>=0){ // 0.9.9: queued world switch (GL thread)
        int m=pendingWorldMode_; pendingWorldMode_=-1;
        if(m!=worldMode_){ worldMode_=m; applyWorldMode(); }
    }
    dt=std::min(dt,0.05f);
    if(dt>0.0001f) fpsSmooth_ = fpsSmooth_*0.95f + (1.0f/dt)*0.05f;
    time_+=dt;
    // 0.9.4: fixed-timestep physics (60 Hz accumulator, max 4 steps/frame) so
    // movement/vehicle/prop physics feel identical at any render frame rate.
    // Rendering stays decoupled (one render per frame() call).
    physAcc_ += dt;
    const float FIXED = 1.0f / 60.0f;
    int steps = 0;
    while (physAcc_ >= FIXED && steps < 4) { step(FIXED); physAcc_ -= FIXED; steps++; }
    if (steps == 4) physAcc_ = 0; // drop backlog instead of spiralling
    RenderState st; st.time=time_; st.playerPos=player_.pos; st.playerYaw=playerYaw_;
    st.camYaw=camYaw_; st.camPitch=camPitch_; st.fpPitch=fpPitch_;
    st.firstPerson=firstPerson_; st.ads=ads_; st.gunKick=gunKick_;
    st.driving=world_.driving();
    st.joyX=joyX_; st.joyY=joyY_; st.joyActive=(joyX_!=0||joyY_!=0);
    st.btnJump=btnJump_; st.btnAct=btnAct_; st.fps=fpsSmooth_; st.glassBlur=glassBlur_;
    st.dmgFlash=dmgFlash_; st.hitmark=hitmark_;
    st.dayTime=dayTime_; st.rain=rain_ && quality_!="smooth"; st.qualityTier=qualityTier_;
    st.npcsEnabled=npcsEnabled_;
    st.weaponIdx=0; { const char* ids[7]={"akm","m4a1","mp5","s12k","mosin","pistol","knife"};
        for(int i=0;i<7;i++) if(slots_[slot_]==ids[i]) st.weaponIdx=i; }
    st.outfit[0]=outfit_[0]; st.outfit[1]=outfit_[1]; st.outfit[2]=outfit_[2];
    { const Vehicle* cc=world_.drivingIdx>=0?&world_.vehicles[world_.drivingIdx]:nullptr; st.carHp=cc?cc->hp:100; }
    const MissionDef* m=curMission();
    st.markerOn = m!=nullptr && m->kind==0;
    if(m){ st.markerX=m->x; st.markerZ=m->z; }
    // 0.9.3 animation/phone/waypoint state for the renderer
    st.phoneOut=false; // 0.9.9: phone removed st.pickupT=pickupAnimT_;
    st.carAnim=carAnimT_; st.carAnimEnter=carAnimEnter_; st.carAnimIdx=carAnimIdx_;
    st.wpOn=wpOn_; st.wpX=wpX_; st.wpZ=wpZ_;
    st.landDip=landDip_; st.dying=dyingT_>=0; // 0.9.4 landing dip + ragdoll fall
    // 0.9.4 stance/lean: eye height by stance; lean offset (m, right+) clamped
    // by sampling the lean path against colliders so the eye never enters a wall.
    st.stance=stance_; st.eyeH=stanceEye(); st.dive=diveT_>=0;
    st.demoMode=demoMode_; st.chunkDebug=chunkDebug_; // 0.9.6 CGTE demos
    st.terrain=&terrain_; st.voxel=&voxel_;
    st.arenaVoxel = world_.arenaMode ? &arenaVoxel_ : nullptr; // 0.9.8
    st.gltf = &gltf_; st.gltfEnabled = gltfEnabled_; // 0.9.9
    netStep(dt); // 0.9.9 LAN sync (no-op when offline)
    st.remotes = &remotes_; st.flatMode = world_.flatMode;
    st.playerScale = adminScale_; // 0.9.8 admin 人物大小
    {
        float want = leanAmt_*0.4f;
        float rx=-std::cos(camYaw_), rz=std::sin(camYaw_); // right=( -cos, sin )
        Vec3 eye0{player_.pos.x, player_.pos.y+stanceEye(), player_.pos.z};
        float allowed=want;
        auto cols2=world_.colliders(true);
        for (float t=0.1f;t<=1.01f;t+=0.15f){
            Vec3 p{eye0.x+rx*want*t, eye0.y, eye0.z+rz*want*t};
            bool hit=false;
            for (const auto& s2: cols2) if (p.x>s2.min.x-0.12f&&p.x<s2.max.x+0.12f&&p.y>s2.min.y&&p.y<s2.max.y&&p.z>s2.min.z-0.12f&&p.z<s2.max.z+0.12f){ hit=true; break; }
            if (hit){ allowed=want*(t-0.15f); break; }
        }
        st.lean=allowed;
    }
    renderer_.render(st, world_, skeleton_);
}
std::string Engine::stateJson(){
    char buf[4096];
    const Vehicle* car = world_.drivingIdx>=0?&world_.vehicles[world_.drivingIdx]:nullptr;
    float spd = car?std::abs(car->speed)*3.6f:0;
    int bagVal=0; for(auto& b:bag_) bagVal+=b.value;
    std::string o="{";
    auto addf=[&](const char* k,double v){ char t[128]; std::snprintf(t,sizeof(t),"\"%s\":%.2f,",k,v); o+=t; };
    auto addi=[&](const char* k,long v){ char t[128]; std::snprintf(t,sizeof(t),"\"%s\":%ld,",k,v); o+=t; };
    addf("hp",hp_); addf("armor",armor_); addf("stam",stam_);
    addi("bleed",bleed_?1:0); addi("fracture",fracture_?1:0); addf("pain",pain_);
    addi("wanted",wanted_); addi("currency",currency_); addi("kills",kills_);
    addi("mag",mag_[slot_]); addi("reserve",reserve_[slot_]); addf("reload",reloadT_);
    addi("ads",ads_?1:0); addi("driving",world_.driving()?1:0); addf("speed",spd);
    addf("px",player_.pos.x); addf("pz",player_.pos.z); addf("yaw",camYaw_); addf("fps",fpsSmooth_);
    addi("prompt",promptCode_); addi("bagValue",bagVal); addi("bagCount",(long)bag_.size());
    { long bc=0; for(auto& b:bag_) bc+=b.gw*b.gh; addi("bagCells",bc); }
    addi("firstPerson",firstPerson_?1:0); addi("slot",slot_); addi("gyroMode",gyroMode_); addf("gyroSteer",gyroSteerVal_);
    // 0.9.3: bridge detection for driving audio, phone/waypoint state for HUD
    addi("onBridge",(world_.driving()&&std::abs(player_.pos.x)<12.0f&&std::abs(player_.pos.z)<500.0f)?1:0);
    addi("phoneOut",phoneOut_?1:0); addi("wpOn",wpOn_?1:0); addf("wpX",wpX_); addf("wpZ",wpZ_);
    addf("dayTime",dayTime_); addi("rain",rain_?1:0); addf("crashVol",crashVol_);
    addi("demoMode",demoMode_); addi("demoChunks",demoChunksLoaded_); addi("chunkDebug",chunkDebug_?1:0);
    // 0.9.8 arena team-fight shell + map name + net stub state (never online)
    addi("scoreA",scoreA_); addi("scoreB",scoreB_); addi("deaths",deaths_);
    addi("arenaMode",world_.arenaMode?1:0); addi("netEnabled",net_.enabled()?1:0); addf("pitch",fpPitch_);
    addi("selBlock",selBlock_); addi("maxBuildH",VoxelWorld::CY);
    // 0.9.9 Minecraft pivot state for HUD/hotbar/crafting/LAN UI
    addi("worldMode",worldMode_); addi("gameMode",gameMode_); addi("flatMode",world_.flatMode?1:0);
    addf("hunger",hunger_); addi("xp",xp_); addi("xpLevel",xpLevel(xp_)); addi("curTool",curTool_);
    addi("digFail",digFailT_>0?1:0); addi("netActive",lan_.active()?1:0); addi("netHost",lan_.isHost()?1:0);
    addi("nearTable",nearBlock(BLK_TABLE,4.5f)?1:0); addi("nearFurnace",nearBlock(BLK_FURNACE,4.5f)?1:0);
    addi("nearEnchant",nearBlock(BLK_ENCHANT,4.5f)?1:0); addi("nearBed",nearBlock(BLK_BED,4.5f)?1:0);
    addi("nearChest",nearBlock(BLK_CHEST,4.5f)?1:0);
    { o+="\"blockInv\":["; for(int i=0;i<INV_SIZE;i++){ char t2[16]; std::snprintf(t2,sizeof(t2),"%d%s",blockInv_[i],i+1<INV_SIZE?",":""); o+=t2; } o+="],"; }
    { o+="\"chestInv\":["; for(int i=0;i<INV_SIZE;i++){ char t2[16]; std::snprintf(t2,sizeof(t2),"%d%s",chestInv_[i],i+1<INV_SIZE?",":""); o+=t2; } o+="],"; }
    { o+="\"toolDur\":["; for(int i=0;i<INV_SIZE;i++){ char t2[16]; std::snprintf(t2,sizeof(t2),"%d%s",toolDur_[i],i+1<INV_SIZE?",":""); o+=t2; } o+="],"; }
    { o+="\"ench\":["; for(int i=0;i<INV_SIZE;i++){ char t2[24]; std::snprintf(t2,sizeof(t2),"[%d,%d]%s",ench_[i].type,ench_[i].level,i+1<INV_SIZE?",":""); o+=t2; } o+="],"; }
    o+="\"netStatus\":\""+jesc(lan_.status())+"\",";
    { o+="\"netPlayers\":["; bool first=true;
      auto addP=[&](const LanPlayer& pp){ char t2[256]; std::snprintf(t2,sizeof(t2),"%s{\"id\":%d,\"team\":%d,\"name\":\"%s\",\"hp\":%d,\"dead\":%d}",first?"":",",pp.id,pp.team,jesc(pp.name).c_str(),pp.hp,pp.dead?1:0); o+=t2; first=false; };
      if(lan_.active()){ LanPlayer me; me.id=lan_.myId(); me.team=lan_.myTeam(); me.name="我"; me.hp=(int16_t)hp_; me.dead=dyingT_>=0; addP(me); for(auto& rp: remotes_) addP(rp); }
      o+="],"; }
    o+="\"map\":\""+std::string(world_.flatMode?"平地测试":World::MAP_NAME)+"\",";
    o+="\"netTransport\":\""+std::string(net_.transportName())+"\",";
    { const Vehicle* cc=world_.drivingIdx>=0?&world_.vehicles[world_.drivingIdx]:nullptr; addf("carHp",cc?cc->hp:100); }
    o+="\"shop\":\""+pendingShop_+"\","; pendingShop_="";
    o+="\"sound\":\""+soundEvent_+"\","; soundEvent_="";
    o+="\"weapon\":\""+slots_[slot_]+"\",";
    o+="\"activeMission\":\""+activeMission_+"\",";
    const MissionDef* m=curMission();
    addi("markerOn",(m&&m->kind==0)?1:0);
    if(m){ addf("markerX",m->x); addf("markerZ",m->z); }
    addf("missionTimer",missionTimer_); addi("collectCount",collectCount_);
    // meds
    char t[256]; std::snprintf(t,sizeof(t),"\"meds\":[%d,%d,%d,%d],",meds_[0],meds_[1],meds_[2],meds_[3]); o+=t;
    // vehicles [x,z,yaw,police]
    o+="\"vehicles\":[";
    for(size_t i=0;i<world_.vehicles.size();i++){ auto& v=world_.vehicles[i]; std::snprintf(t,sizeof(t),"[%.1f,%.1f,%.2f,%d]%s",v.pos.x,v.pos.z,v.yaw,v.police?1:0,i+1<world_.vehicles.size()?",":""); o+=t; }
    o+="],";
    std::snprintf(t,sizeof(t),"\"police\":[%.1f,%.1f],",world_.policeCar.pos.x,world_.policeCar.pos.z); o+=t;
    o+="\"peds\":[";
    for(size_t i=0;i<world_.peds.size();i++){ auto& p=world_.peds[i]; if(!p.alive&&!p.down) continue; std::snprintf(t,sizeof(t),"[%.1f,%.1f,%d],",p.pos.x,p.pos.z,p.hostile?1:0); o+=t; }
    if(o.back()==',') o.pop_back();
    o+="],";
    o+="\"completed\":[";
    for(size_t i=0;i<completed_.size();i++){ o+="\""+completed_[i]+"\""; if(i+1<completed_.size()) o+=","; }
    o+="]}";
    (void)buf;
    return o;
}
std::string Engine::exportGameplayJson(){
    std::string o="{";
    char t[256];
    std::snprintf(t,sizeof(t),"\"currency\":%ld,\"kills\":%d,\"wanted\":%d,\"playerX\":%.1f,\"playerZ\":%.1f,\"hasPos\":true,",currency_,kills_,wanted_,player_.pos.x,player_.pos.z); o+=t;
    std::snprintf(t,sizeof(t),"\"meds\":{\"bandage\":%d,\"painkiller\":%d,\"surgery\":%d,\"medkit\":%d},",meds_[0],meds_[1],meds_[2],meds_[3]); o+=t;
    o+="\"equippedPrimary\":\""+equippedPrimary_+"\",";
    o+="\"activeMission\":\""+activeMission_+"\",\"completedMissions\":[";
    for(size_t i=0;i<completed_.size();i++){ o+="\""+completed_[i]+"\""; if(i+1<completed_.size()) o+=","; }
    o+="],\"bagItems\":[";
    for(size_t i=0;i<bag_.size();i++){ auto& b=bag_[i];
        std::snprintf(t,sizeof(t),"{\"name\":\"%s\",\"value\":%d,\"w\":%.1f,\"gw\":%d,\"gh\":%d,\"rarity\":%d,\"icon\":\"%s\"}%s",
            jesc(b.name).c_str(),b.value,b.w,b.gw,b.gh,b.rarity,jesc(b.icon).c_str(),i+1<bag_.size()?",":""); o+=t; }
    o+="],";
    std::snprintf(t,sizeof(t),"\"worldMode\":%d,\"gameMode\":%d,\"xp\":%d,\"bedX\":%.1f,\"bedZ\":%.1f,",worldMode_,gameMode_,xp_,bedX_,bedZ_); o+=t;
    { o+="\"blockInv\":["; for(int i=0;i<INV_SIZE;i++){ char t2[16]; std::snprintf(t2,sizeof(t2),"%d%s",blockInv_[i],i+1<INV_SIZE?",":""); o+=t2; } o+="],"; }
    { o+="\"chestInv\":["; for(int i=0;i<INV_SIZE;i++){ char t2[16]; std::snprintf(t2,sizeof(t2),"%d%s",chestInv_[i],i+1<INV_SIZE?",":""); o+=t2; } o+="],"; }
    { o+="\"toolDur\":["; for(int i=0;i<INV_SIZE;i++){ char t2[16]; std::snprintf(t2,sizeof(t2),"%d%s",toolDur_[i],i+1<INV_SIZE?",":""); o+=t2; } o+="],"; }
    { o+="\"ench\":["; for(int i=0;i<INV_SIZE;i++){ char t2[24]; std::snprintf(t2,sizeof(t2),"[%d,%d]%s",ench_[i].type,ench_[i].level,i+1<INV_SIZE?",":""); o+=t2; } o+="]"; }
    o+="}";
    return o;
}
}
