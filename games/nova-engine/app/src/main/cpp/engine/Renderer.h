#pragma once
#include <GLES3/gl3.h>
#include "Math.h"
#include "World.h"
#include "Skeleton.h"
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
};
// Procedural texture ids (generated in C++, no asset files)
enum TexId { TEX_NONE=0, TEX_ASPHALT=1, TEX_CONCRETE=2, TEX_BRICK=3, TEX_PLASTER=4, TEX_ROOF=5, TEX_GRASS=6, TEX_WOOD=7, TEX_METAL=8, TEX_SAND=9, TEX_DIRT=10, TEX_TILE=11, TEX_SIGN0=12, TEX_SIGN1=13, TEX_SIGN2=14, TEX_SIGN3=15, TEX_SIGN4=16, TEX_SIGN5=17, TEX_SIGN6=18, TEX_SIGN7=19, TEX_COUNT=20 }; // 0.9: +dirt/tile/8 Chinese neon signs (Signs.h, generated)
class Renderer {
public:
    bool initGL(int width, int height);
    void resize(int width, int height);
    void setQuality(int tier); // recreates FBOs if MSAA/sample count changes
    void render(const RenderState& st, const World& world, const Skeleton& skel);
    void shutdown();
private:
    int width_{0}, height_{0}; bool ready_{false};
    int qualityTier_{1}; int msaaSamples_{0};
    GLuint sceneProg_{0}, blurProg_{0}, glassProg_{0}, blitProg_{0}, skyProg_{0};
    GLuint cubeVao_{0}, cubeVbo_{0}, quadVao_{0}, quadVbo_{0}, cylVao_{0}, cylVbo_{0};
    GLuint sceneFbo_{0}, sceneTex_{0}, sceneDepth_{0};
    GLuint msaaFbo_{0}, msaaColor_{0}, msaaDepth_{0};
    GLuint blurFbo_{0}, blurTex_{0}, blurFbo2_{0}, blurTex2_{0};
    GLuint tex_[TEX_COUNT]{0};
    int blurW_{0}, blurH_{0};
    GLint uMvp_{-1}, uTint_{-1}, uLight_{-1};
    bool makeFbos();
    void makeTextures();
    void drawBox(const Mat4& vp, const Mat4& model, const float* tint);
    void drawBoxTex(const Mat4& vp, const Mat4& model, const float* tint, int tex, float uvScale);
    void drawBoxE(const Mat4& vp, const Mat4& model, const float* tint, int tex, float uvScale, float emissive, const float* emColor);
    void drawCyl(const Mat4& vp, const Mat4& model, const float* tint, int tex);
    void drawGlass(float x, float y, float w, float h, float r, float g, float b, float a, float t, bool blur);
    void blit(GLuint tex);
    void blurPass(GLuint src, GLuint dstFbo, int w, int h, float dx, float dy);
    void drawVehicle(const Mat4& vp, const Vehicle& c);
    void drawPed(const Mat4& vp, const Ped& p, float time);
};
}
