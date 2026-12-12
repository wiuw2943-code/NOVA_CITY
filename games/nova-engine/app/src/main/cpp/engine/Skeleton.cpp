#include "Skeleton.h"
#include <cstring>
namespace nova {
int Skeleton::idx(const char* n) const {
    for (int i = 0; i < (int)bones_.size(); i++) if (bones_[i].name == n) return i;
    return -1;
}
void Skeleton::setRot(const char* n, float rx, float ry, float rz) {
    int i = idx(n); if (i < 0) return;
    bones_[i].rx = rx; bones_[i].ry = ry; bones_[i].rz = rz;
}
static void col(Bone& b, float r, float g, float bl) { b.color[0]=r; b.color[1]=g; b.color[2]=bl; b.color[3]=1; }
void Skeleton::buildHumanoid() {
    bones_.clear();
    auto add = [&](const char* n, int parent, Vec3 off, Vec3 ps, Vec3 po, float r, float g, float b) {
        Bone bone; bone.name = n; bone.parent = parent; bone.offset = off;
        bone.partScale = ps; bone.partOffset = po; col(bone, r, g, b);
        bones_.push_back(bone); return (int)bones_.size() - 1;
    };
    float skinR=0.88f,skinG=0.69f,skinB=0.52f;
    // 0.9.7 realistic human proportions (~1.79m tall, ~7.6 heads; user: 人物要像
    // 真正的人物一样，比例要对）. Measured layout (metres from ground):
    // ankle 0.09, knee 0.49, hip 0.92, pelvis centre 0.97, shoulder 1.47,
    // neck 1.49-1.57, head centre 1.67 (head 0.155w x 0.235h x 0.19d), top 1.79.
    // Arms: shoulder 1.47, elbow 1.17, wrist 0.90, fingertips ~0.73 (mid-thigh).
    int pelvis = add("pelvis", -1, {0,0.97f,0}, {0.34f,0.18f,0.22f}, {0,0,0}, 0.12f,0.19f,0.31f);
    int spine  = add("spine", pelvis, {0,0.12f,0}, {0.42f,0.46f,0.24f}, {0,0.19f,0}, 0.12f,0.62f,0.78f);
    int neck   = add("neck", spine, {0,0.40f,0}, {0.09f,0.09f,0.09f}, {0,0.03f,0}, skinR,skinG,skinB);
    add("head", neck, {0,0.08f,0}, {0.155f,0.235f,0.19f}, {0,0.10f,0}, skinR,skinG,skinB);
    int armL = add("armL", spine, {-0.24f,0.38f,0}, {0.09f,0.30f,0.10f}, {0,-0.14f,0}, skinR,skinG,skinB);
    int foreL = add("foreL", armL, {0,-0.30f,0}, {0.08f,0.27f,0.09f}, {0,-0.125f,0}, skinR,skinG,skinB);
    add("handL", foreL, {0,-0.27f,0}, {0.07f,0.17f,0.03f}, {0,-0.07f,0}, skinR,skinG,skinB);
    int armR = add("armR", spine, {0.24f,0.38f,0}, {0.09f,0.30f,0.10f}, {0,-0.14f,0}, skinR,skinG,skinB);
    int foreR = add("foreR", armR, {0,-0.30f,0}, {0.08f,0.27f,0.09f}, {0,-0.125f,0}, skinR,skinG,skinB);
    add("handR", foreR, {0,-0.27f,0}, {0.07f,0.17f,0.03f}, {0,-0.07f,0}, skinR,skinG,skinB);
    int legL = add("legL", pelvis, {-0.10f,-0.05f,0}, {0.14f,0.43f,0.15f}, {0,-0.20f,0}, 0.12f,0.19f,0.31f);
    int shinL = add("shinL", legL, {0,-0.43f,0}, {0.11f,0.40f,0.12f}, {0,-0.19f,0}, 0.12f,0.19f,0.31f);
    add("footL", shinL, {0,-0.40f,0}, {0.09f,0.07f,0.24f}, {0,-0.035f,0.05f}, 0.10f,0.10f,0.12f);
    int legR = add("legR", pelvis, {0.10f,-0.05f,0}, {0.14f,0.43f,0.15f}, {0,-0.20f,0}, 0.12f,0.19f,0.31f);
    int shinR = add("shinR", legR, {0,-0.43f,0}, {0.11f,0.40f,0.12f}, {0,-0.19f,0}, 0.12f,0.19f,0.31f);
    add("footR", shinR, {0,-0.40f,0}, {0.09f,0.07f,0.24f}, {0,-0.035f,0.05f}, 0.10f,0.10f,0.12f);
}
void Skeleton::setOutfit(float r, float g, float b) {
    for (auto& bone : bones_) {
        if (bone.name=="spine"||bone.name=="armL"||bone.name=="armR") col(bone, r, g, b);
        if (bone.name=="pelvis"||bone.name=="legL"||bone.name=="legR"||bone.name=="shinL"||bone.name=="shinR")
            col(bone, r*0.45f, g*0.45f, b*0.5f);
    }
}
void Skeleton::update(float time, int state, float speed01, float dt, float bend, float limp, float ragdoll, int stance) {
    float target = (state == 1 || state == 2) ? 1.0f : 0.0f;
    blend_ += (target - blend_) * std::min(1.0f, dt * 8.0f);
    float airTarget = state == 3 ? 1.0f : 0.0f;
    airBlend_ += (airTarget - airBlend_) * std::min(1.0f, dt * 10.0f);
    float freq = state == 2 ? 11.0f : 8.0f;
    float ph = std::sin(time * freq);
    float ph2 = std::sin(time * freq + 3.14159f);
    float amp = blend_ * (0.5f + 0.5f * speed01);
    float idle = std::sin(time * 1.6f) * 0.03f;
    // legs / arms swing (walk-run), tucked in air
    setRot("legL", lerpf(ph * 0.7f * amp, -0.5f, airBlend_), 0, 0.03f);
    setRot("legR", lerpf(ph2 * 0.7f * amp, 0.35f, airBlend_), 0, -0.03f);
    setRot("shinL", lerpf(std::max(0.0f, -ph) * 0.8f * amp, 0.9f, airBlend_), 0, 0);
    setRot("shinR", lerpf(std::max(0.0f, -ph2) * 0.8f * amp, 0.5f, airBlend_), 0, 0);
    setRot("armL", lerpf(ph2 * 0.6f * amp + idle, -2.4f, airBlend_), 0, 0.12f);
    setRot("armR", lerpf(ph * 0.6f * amp - idle, -2.4f, airBlend_), 0, -0.12f);
    setRot("foreL", lerpf(-0.3f - std::max(0.0f, ph2) * 0.4f * amp, -0.4f, airBlend_), 0, 0);
    setRot("foreR", lerpf(-0.3f - std::max(0.0f, ph) * 0.4f * amp, -0.4f, airBlend_), 0, 0);
    setRot("spine", 0.08f * amp + idle * 0.5f, ph * 0.06f * amp, 0);
    setRot("head", -0.05f * amp, -ph * 0.05f * amp, 0);
    // 0.9.4 stance poses: pelvis height eases to the stance; crouch = bent
    // knees + forward spine; prone = body horizontal, head up, arms forward;
    // dive = airborne lunge. Blended over locomotion (stylised).
    {
        float targetY = stance==2?0.30f:(stance==1?0.58f:(stance==3?0.72f:0.97f)); // 0.9.7 pelvis height for new proportions
        pelvisY_ += (targetY-pelvisY_) * std::min(1.0f, dt*9.0f);
        int pi = idx("pelvis"); if (pi>=0) bones_[pi].offset.y = pelvisY_;
        float sbT = stance==0?0.0f:1.0f;
        stanceBlend_ += (sbT-stanceBlend_) * std::min(1.0f, dt*9.0f);
        if (stanceBlend_ > 0.001f) {
            float b = stanceBlend_;
            auto mixS = [&](const char* n, float rx, float ry, float rz) {
                int i = idx(n); if (i < 0) return;
                bones_[i].rx = lerpf(bones_[i].rx, rx, b);
                bones_[i].ry = lerpf(bones_[i].ry, ry, b);
                bones_[i].rz = lerpf(bones_[i].rz, rz, b);
            };
            if (stance==1) { // crouch
                mixS("legL", -1.45f, 0, 0.05f); mixS("legR", -1.25f, 0, -0.05f);
                mixS("shinL", 1.65f, 0, 0); mixS("shinR", 1.45f, 0, 0);
                mixS("spine", 0.30f, 0, 0); mixS("head", -0.15f, 0, 0);
            } else if (stance==2) { // prone
                mixS("spine", -1.40f, 0, 0); mixS("head", 0.95f, 0, 0);
                mixS("armL", -1.30f, 0, 0.15f); mixS("armR", -1.30f, 0, -0.15f);
                mixS("foreL", -0.5f, 0, 0); mixS("foreR", -0.5f, 0, 0);
                mixS("legL", 0.12f, 0, 0.05f); mixS("legR", 0.12f, 0, -0.05f);
                mixS("shinL", 0.1f, 0, 0); mixS("shinR", 0.1f, 0, 0);
            } else if (stance==3) { // dive
                mixS("spine", -0.85f, 0, 0); mixS("head", 0.4f, 0, 0);
                mixS("armL", -1.8f, 0, 0.1f); mixS("armR", -1.8f, 0, -0.1f);
                mixS("legL", 0.25f, 0, 0.05f); mixS("legR", 0.4f, 0, -0.05f);
                mixS("shinL", 0.3f, 0, 0); mixS("shinR", 0.5f, 0, 0);
            }
        }
    }
    // 0.9.3 pickup bend: spine pitches forward, both arms reach down-forward,
    // head looks down; blended over the locomotion pose (bend 0..1).
    if (bend > 0.001f) {
        float b = clampf(bend, 0.0f, 1.0f);
        auto mixRot = [&](const char* n, float rx, float ry, float rz) {
            int i = idx(n); if (i < 0) return;
            bones_[i].rx = lerpf(bones_[i].rx, rx, b);
            bones_[i].ry = lerpf(bones_[i].ry, ry, b);
            bones_[i].rz = lerpf(bones_[i].rz, rz, b);
        };
        mixRot("spine", 0.85f, 0, 0);
        mixRot("head", 0.45f, 0, 0);
        mixRot("armL", -1.15f, 0, 0.1f);
        mixRot("armR", -1.15f, 0, -0.1f);
        mixRot("foreL", -0.25f, 0, 0);
        mixRot("foreR", -0.25f, 0, 0);
    }
    // 0.9.3 injured pose (fracture / low HP): right arm hangs limp, right leg
    // drags (reduced swing), spine lists slightly. Stylised, no dismemberment.
    if (limp > 0.001f) {
        float b = clampf(limp, 0.0f, 1.0f);
        auto mixRot2 = [&](const char* n, float rx, float ry, float rz) {
            int i = idx(n); if (i < 0) return;
            bones_[i].rx = lerpf(bones_[i].rx, rx, b);
            bones_[i].ry = lerpf(bones_[i].ry, ry, b);
            bones_[i].rz = lerpf(bones_[i].rz, rz, b);
        };
        mixRot2("armR", 0.15f, 0, -0.35f);
        mixRot2("foreR", -0.1f, 0, 0);
        mixRot2("legR", bones_[idx("legR")].rx * 0.35f, 0, -0.06f);
        mixRot2("spine", bones_[idx("spine")].rx + 0.12f, 0, 0.08f);
    }
    // 0.9.4 ragdoll-lite: limbs go limp — each joint gets a decaying flail
    // oscillation around a collapsed pose, clamped to joint limits. This is a
    // procedural approximation (no constraint solver), documented honestly.
    if (ragdoll > 0.001f) {
        float b = clampf(ragdoll, 0.0f, 1.0f);
        float decay = std::exp(-time * 0.0f); // time here is anim clock; amplitude handled by caller blend
        (void)decay;
        auto flail = [&](const char* n, float base, float amp, float ph) {
            int i = idx(n); if (i < 0) return;
            float v = base + std::sin(time * 11.0f + ph) * amp;
            bones_[i].rx = lerpf(bones_[i].rx, clampf(v, -2.6f, 2.6f), b);
        };
        flail("armL", -0.4f, 1.1f, 0.0f); flail("armR", 0.5f, 1.2f, 1.7f);
        flail("foreL", -0.8f, 0.9f, 3.1f); flail("foreR", -0.5f, 1.0f, 4.4f);
        flail("legL", 0.3f, 0.8f, 2.2f); flail("legR", -0.2f, 0.85f, 5.0f);
        flail("shinL", 0.7f, 0.7f, 0.9f); flail("shinR", 0.5f, 0.75f, 3.8f);
        flail("spine", 0.55f, 0.35f, 1.2f); flail("head", 0.4f, 0.4f, 2.8f);
        // splay arms/legs outward (rz) as the body collapses
        auto splay = [&](const char* n, float rz) { int i = idx(n); if (i >= 0) bones_[i].rz = lerpf(bones_[i].rz, rz, b); };
        splay("armL", 0.85f); splay("armR", -0.95f); splay("legL", 0.3f); splay("legR", -0.38f);
    }
    // world matrices top-down (bones are stored parent-first)
    for (auto& b : bones_) {
        Mat4 local = Mat4::translation(b.offset) * Mat4::rotationX(b.rx) * Mat4::rotationY(b.ry) * Mat4::rotationZ(b.rz);
        b.world = b.parent >= 0 ? bones_[b.parent].world * local : local;
    }
}
}
