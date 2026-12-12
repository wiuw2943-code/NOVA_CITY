#pragma once
#include <GLES3/gl3.h>
#include "Math.h"
#include "World.h"
#include "Skeleton.h"
#include "Terrain.h"
#include "Voxel.h"
#include "GltfLoader.h"
#include "LanNet.h" // 0.9.9 LAN remote players
#include <unordered_map>
namespace nova {
struct RenderState {
    float time{0};
    Vec3 playerPos; float playerYaw{0};
    float camYaw{0}, camPitch{0.35f};
    float fpPitch{0};
    bool firstPerson{true};
    bool ads{false};
    float gunKick{0};
    bool driving{false};
    float joyX{0}, joyY{0}; bool joyActive{false};
    bool btnJump{false}, btnAct{false};
    float fps{60};
    bool glassBlur{true};
    float dmgFlash{0};
    float hitmark{0};
    bool showCrosshair{true};
    float markerX{0}, markerZ{0}; bool markerOn{false};
    float dayTime{10}; bool rain{false}; int weaponIdx{1};
    float outfit[3]{0.12f,0.62f,0.78f}; float carHp{100};
    int qualityTier{1}; // 0 smooth, 1 balanced, 2 hd (0.6)
    bool npcsEnabled{false}; // 0.9.1: pedestrians/police/hostiles off by default (map testing)
    // 0.9.3 additions
    bool phoneOut{false};    // phone raised in hand (FP viewmodel / TP hand prop)
    float pickupT{-1};       // pickup reach animation 0..1, -1 = inactive
    float carAnim{-1};       // enter/exit car animation 0..1, -1 = inactive
    bool carAnimEnter{true}; // true = entering (FP->chase cam), false = exiting
    int carAnimIdx{-1};      // vehicle index for the animation (camera blend target)
    float wpX{0}, wpZ{0}; bool wpOn{false}; // big-map waypoint beam
    // 0.9.4 additions
    float landDip{0};   // landing camera dip (m, subtract from eye height)
    bool dying{false};  // ragdoll-lite death fall (camera drops with the body)
    int stance{0};      // 0 stand, 1 crouch, 2 prone
    float eyeH{1.62f};  // eye height above feet by stance
    float lean{0};      // lean offset in metres (right+), wall-clamped by Engine
    bool dive{false};   // mid-dive (sprint+prone lunge)
    // 0.9.6 CGTE engine demos (dormant unless demoMode != 0)
    int demoMode{0};        // 0 HK game, 1 procedural terrain, 2 voxel blocks
    bool chunkDebug{false}; // tier-coloured chunk borders
    const Terrain* terrain{nullptr};
    const VoxelWorld* voxel{nullptr};
    const VoxelWorld* arenaVoxel{nullptr}; // 0.9.8 arena placed blocks (demoMode 0)
    float playerScale{1.0f}; // 0.9.8 admin 人物大小 (TP body + skeleton scale)
    const GltfScene* gltf{nullptr}; // 0.9.9 glTF 2.0 models (registry + instances)
    bool gltfEnabled{true};         // 0.9.9 settings toggle "glTF 模型"
    const std::vector<LanPlayer>* remotes{nullptr}; // 0.9.9 LAN remote players (drawn as humanoids)
    bool flatMode{false};           // 0.9.9 flat test world (voxel ground at y=4)
};
// Procedural texture ids (generated in C++, no asset files)
enum TexId { TEX_NONE=0, TEX_ASPHALT=1, TEX_CONCRETE=2, TEX_BRICK=3, TEX_PLASTER=4, TEX_ROOF=5, TEX_GRASS=6, TEX_WOOD=7, TEX_METAL=8, TEX_SAND=9, TEX_DIRT=10, TEX_TILE=11, TEX_SIGN0=12, TEX_SIGN1=13, TEX_SIGN2=14, TEX_SIGN3=15, TEX_SIGN4=16, TEX_SIGN5=17, TEX_SIGN6=18, TEX_SIGN7=19, TEX_SIGN8=20, TEX_SIGN9=21, TEX_SIGN10=22, TEX_SIGN11=23, TEX_SIGN12=24, TEX_SIGN13=25, TEX_SIGN14=26, TEX_SIGN15=27, TEX_COUNT=28 }; // 0.9: +dirt/tile/8 signs; 0.9.4: 16 Traditional Chinese neon signs (Signs.h, generated)
class Renderer {
public:
    bool initGL(int width, int height);
    void resize(int width, int height);
    void setQuality(int tier); // 0.9.1: record-only, applied on GL thread in render()
    void setSafeMode(bool on); // 0.9.1 crash-loop protection: 256 textures, no MSAA, no 512 upgrade
    void render(const RenderState& st, const World& world, const Skeleton& skel);
    void shutdown();
    void invalidateWorldBatches(); // 0.9.9: world switch (arena<->flat) forces static batch rebuild
private:
    int width_{0}, height_{0}; bool ready_{false};
    int qualityTier_{1}; int msaaSamples_{0};
    // 0.9.1 startup safety: textures always start at 256 (fast, proven); 512 upgrade is
    // progressive (one texture per frame after frame 30) and aborts on any GL error.
    bool safeMode_{false};
    int texSize_{256};            // current procedural texture resolution
    int pendingTier_{-1};         // -1 = none; set by setQuality(), applied in render()
    int frameCount_{0};
    int upgradeIdx_{0};           // next texture id to upgrade to 512; >TEX_TILE = done
    bool upgradeFailed_{false};
    int effectiveTier() const { return safeMode_ ? 0 : qualityTier_; }
    void applyPendingQuality();   // GL thread only
    void makeTexture(int id, int S);
    void makeAllTextures(int S);
    void uploadSigns();
    void upgradeOneTexture();     // GL thread only, one 512 upgrade per call
    // cached uniform locations (0.9.1: per-box glGetUniformLocation was a first-frame hotspot)
    GLint uModel_{-1}, uFog_{-1}, uSun_{-1}, uCam_{-1}, uUvScale_{-1}, uEmissive_{-1}, uEmissiveColor_{-1}, uUseTex_{-1}, uTex_{-1}, uFogDist_{-1};
    GLuint sceneProg_{0}, blurProg_{0}, glassProg_{0}, blitProg_{0}, skyProg_{0};
    // 0.9.1 static batching (own implementation; concept reference: Unity static
    // batching / SRP Batcher grouping by material, Unreal HLOD at coarse level —
    // public documentation concepts only, no engine source used). All static world
    // boxes are baked once into merged meshes grouped by texture id, with per-box
    // tint/uvScale/emissive baked into vertex attributes; the night factor stays a
    // uniform. ~2983 draw calls -> <=TEX_COUNT. Falls back to per-box draws on any
    // GL error (batchFailed_).
    GLuint batchProg_{0};
    GLint bVP_{-1}, bLight_{-1}, bCam_{-1}, bFog_{-1}, bSun_{-1}, bTex_{-1}, bUseTex_{-1}, bNight_{-1}, bFogDist_{-1};
    GLint bTime_{-1}, bRain_{-1}, bNightF_{-1}, bLampPos_{-1}, bLampN_{-1}; // 0.9.4 materials + dynamic lamps
    GLint bLampW_{-1}; // 0.9.5 per-lamp fade weights (anti-popping)
    // 0.9.5 dynamic-lamp slot state: lamps fade in/out instead of popping
    // when the nearest-6 set changes (device report: light points flicker).
    int lampSlotIdx_[6]{-1,-1,-1,-1,-1,-1}; float lampSlotW_[6]{0,0,0,0,0,0};
    float rainF_{0}; const World* worldPtr_{nullptr};
    struct BatchGroup { GLuint vao{0}, vbo{0}; int count{0}; int tex{0}; };
    std::vector<BatchGroup> batches_;
    bool batchBuilt_{false}, batchFailed_{false};
    void buildBatches(const World& world); // GL thread, first render()
    void drawBatches(const Mat4& vp, const Vec3& eye);
    GLuint cubeVao_{0}, cubeVbo_{0}, quadVao_{0}, quadVbo_{0}, cylVao_{0}, cylVbo_{0}, sphVao_{0}, sphVbo_{0}; // 0.9.5 sphere primitive
    GLuint rboxVao_{0}, rboxVbo_{0}; int rboxCount_{0}; // 0.9.7 rounded/beveled box primitive (user: 方块变圆、边缘圆角)
    GLuint sceneFbo_{0}, sceneTex_{0}, sceneDepth_{0};
    GLuint msaaFbo_{0}, msaaColor_{0}, msaaDepth_{0};
    GLuint blurFbo_{0}, blurTex_{0}, blurFbo2_{0}, blurTex2_{0};
    GLuint tex_[TEX_COUNT]{0};
    int blurW_{0}, blurH_{0};
    GLint uMvp_{-1}, uTint_{-1}, uLight_{-1};
    bool makeFbos();
    void drawBox(const Mat4& vp, const Mat4& model, const float* tint);
    void drawBoxTex(const Mat4& vp, const Mat4& model, const float* tint, int tex, float uvScale);
    void drawBoxE(const Mat4& vp, const Mat4& model, const float* tint, int tex, float uvScale, float emissive, const float* emColor);
    void drawCyl(const Mat4& vp, const Mat4& model, const float* tint, int tex);
    void drawCylE(const Mat4& vp, const Mat4& model, const float* tint, int tex, float emissive, const float* emColor); // 0.9.3 ellipse pools/shadows
    void drawSphere(const Mat4& vp, const Mat4& model, const float* tint, int tex); // 0.9.5 rounded geometry
    void drawSphereE(const Mat4& vp, const Mat4& model, const float* tint, int tex, float emissive, const float* emColor);
    void drawGlass(float x, float y, float w, float h, float r, float g, float b, float a, float t, bool blur);
    void blit(GLuint tex);
    void blurPass(GLuint src, GLuint dstFbo, int w, int h, float dx, float dy);
    // 0.9.6 CGTE demo rendering (terrain chunk meshes + voxel mesh, batch format)
    std::unordered_map<int64_t, BatchGroup> terrainBufs_;
    std::unordered_map<int64_t, int> terrainLod_;
    BatchGroup voxelBuf_; bool voxelBufBuilt_{false}; int voxelVerSeen_{-1};
    BatchGroup arenaVoxelBuf_; bool arenaVoxelBufBuilt_{false}; int arenaVoxelVerSeen_{-1}; // 0.9.8
    void drawBatchGroup(const BatchGroup& g, const Mat4& vp, const Vec3& eye);
    BatchGroup uploadBatchMesh(const std::vector<float>& data);
    void drawDemo(const Mat4& vp, const Vec3& eye, const RenderState& st);
    void drawArenaVoxel(const Mat4& vp, const Vec3& eye, const RenderState& st); // 0.9.9: extracted from drawDemo (was unreachable in arena mode)
    // 0.9.9 glTF GPU side: per-instance world-space baked batch meshes grouped
    // by texture image; per-model viewmodel meshes (model space) for guns.
    struct GltfGpuGroup { BatchGroup g; GLuint tex{0}; bool doubleSided{false}; };
    std::vector<GltfGpuGroup> gltfWorld_;
    std::unordered_map<std::string, std::vector<GltfGpuGroup>> gltfView_;
    std::unordered_map<std::string, GLuint> gltfTexCache_;
    int gltfVerSeen_{-1};
    void buildGltfGpu(const GltfScene& scene);
    void drawGltfWorld(const Mat4& vp, const Vec3& eye, const RenderState& st);
    void drawGltfGroup(const Mat4& vp, const Vec3& eye, const GltfGpuGroup& gg);
    bool drawGltfViewmodel(const Mat4& vp, const Mat4& gunBase, const RenderState& st);
    GLuint gltfTexture(const GltfModel& m, int imageIdx, const std::string& modelName);
    void drawChunkDebug(const Mat4& vp, const RenderState& st);
    void drawVehicle(const Mat4& vp, const Vehicle& c);
    void drawPed(const Mat4& vp, const Ped& p, float time);
    void drawMob(const Mat4& vp, const Mob& m, float time); // 0.9.9 blocky animals/hostiles
};
}
