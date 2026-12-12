#pragma once
#include "Math.h"
#include <vector>
#include <string>
namespace nova {
// Hierarchical bone skeleton with procedural poses and blending.
// Bones form a tree; each bone has a local offset + rotation, world
// matrices are computed top-down. Character parts are boxes attached
// to bones (hierarchical transform skinning substitute, documented honestly:
// no external model-file skinning in 0.3).
struct Bone {
    std::string name;
    int parent{-1};
    Vec3 offset;      // local translation from parent joint
    float rx{0}, ry{0}, rz{0}; // local euler rotation (radians)
    Vec3 partScale{0.2f,0.2f,0.2f}; // box size drawn for this bone
    Vec3 partOffset;  // box center offset in bone space
    float color[4]{1,1,1,1};
    Mat4 world = Mat4::identity();
};
class Skeleton {
public:
    void buildHumanoid();
    void setOutfit(float r, float g, float b);
    // state: 0 idle, 1 walk, 2 run, 3 jump ; speed01 for blend
    // 0.9.3: bend 0..1 = pickup bend-over pose (spine pitches forward, arms reach down)
    // 0.9.4: ragdoll 0..1 = ragdoll-lite death flail (limbs go limp with
    // joint-limited decaying oscillation; stylised, no constraint solver)
    // 0.9.4: stance 0 stand, 1 crouch, 2 prone, 3 dive (pelvis height + poses)
    void update(float time, int state, float speed01, float dt, float bend = 0.0f, float limp = 0.0f, float ragdoll = 0.0f, int stance = 0);
    const std::vector<Bone>& bones() const { return bones_; }
private:
    std::vector<Bone> bones_;
    float blend_{0};      // 0 idle .. 1 locomotion
    float airBlend_{0};   // 0 ground .. 1 airborne
    float pelvisY_{0.97f}; // 0.9.4 smoothed pelvis height by stance (0.9.7: 0.97 for realistic proportions)
    float stanceBlend_{0}; // 0 stand .. 1 stance pose
    int idx(const char* n) const;
    void setRot(const char* n, float rx, float ry, float rz);
};
}
