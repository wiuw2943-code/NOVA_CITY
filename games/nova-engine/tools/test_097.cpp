// Host tests for 0.9.7: rounded-box mesh generation (bounds, unit normals,
// outward winding, corners pulled in, face centres stay flat), realistic
// human proportions from Skeleton::buildHumanoid (~7.5 heads, limb ratios),
// and the azure-sky colour math mirrored from Renderer::render.
// Run: g++ -std=c++17 -I app/src/main/cpp/engine tools/test_097.cpp \
//   app/src/main/cpp/engine/Skeleton.cpp -o /tmp/test_097 && /tmp/test_097
#include "RoundedBox.h"
#include "Skeleton.h"
#include <cstdio>
#include <cmath>
using namespace nova;
static int fails = 0;
#define CHECK(cond, msg) do { if (cond) printf("PASS %s\n", msg); else { printf("FAIL %s\n", msg); fails++; } } while (0)

int main() {
    // --- rounded box: seg=3, r=0.16 (dynamic primitive settings) ---
    std::vector<float> v;
    genRoundedBox(v, 0.16f, 0.16f, 0.16f, 3);
    CHECK(v.size() == (size_t)6*3*3*6*8, "rbox: vertex count = 6 faces x seg^2 x 6 verts");
    bool inBounds = true, unitN = true, outward = true, cornerIn = false, faceFlat = false;
    for (size_t i = 0; i < v.size()/8; i++) {
        float x=v[i*8], y=v[i*8+1], z=v[i*8+2];
        float nx=v[i*8+3], ny=v[i*8+4], nz=v[i*8+5];
        if (std::abs(x)>0.5001f || std::abs(y)>0.5001f || std::abs(z)>0.5001f) inBounds = false;
        float nl = std::sqrt(nx*nx+ny*ny+nz*nz);
        if (std::abs(nl-1.0f) > 0.01f) unitN = false;
        // a vertex near a corner direction must be pulled inside the sharp corner
        if (std::abs(x)>0.40f && std::abs(y)>0.40f && std::abs(z)>0.40f &&
            std::abs(x)<0.499f && std::abs(y)<0.499f && std::abs(z)<0.499f) cornerIn = true;
        // face-centre vertices stay on the flat face plane
        if (std::abs(x)<0.17f && std::abs(y)<0.17f && std::abs(std::abs(z)-0.5f)<0.001f) faceFlat = true; // seg=3 grid: innermost ring at +-1/6
    }
    for (size_t t = 0; t < v.size()/24; t++) {
        float* a=&v[t*24]; float* b=&v[t*24+8]; float* c=&v[t*24+16];
        Vec3 e1{b[0]-a[0],b[1]-a[1],b[2]-a[2]}, e2{c[0]-a[0],c[1]-a[1],c[2]-a[2]};
        Vec3 cr = cross(e1,e2);
        Vec3 cen{(a[0]+b[0]+c[0])/3,(a[1]+b[1]+c[1])/3,(a[2]+b[2]+c[2])/3};
        if (cr.length() > 1e-9f && dot(cr, cen) < -1e-9f) outward = false;
    }
    CHECK(inBounds, "rbox: all vertices inside unit box [-0.5,0.5]");
    CHECK(unitN, "rbox: all normals unit length (smooth shading)");
    CHECK(outward, "rbox: all triangles wound outward");
    CHECK(cornerIn, "rbox: corner vertices pulled in (rounded corners, not sharp)");
    CHECK(faceFlat, "rbox: face centres stay flat on the face plane");

    // --- rounded box: per-axis radius (batch path, world radius on a 10x3x2 box) ---
    std::vector<float> v2;
    float r = 0.3f; // world metres, capped like buildBatches
    genRoundedBox(v2, r/10.0f, r/3.0f, r/2.0f, 2);
    CHECK(v2.size() == (size_t)6*2*2*6*8, "rbox(batch): vertex count seg=2");
    bool inB2 = true;
    for (size_t i = 0; i < v2.size()/8; i++)
        if (std::abs(v2[i*8])>0.5001f || std::abs(v2[i*8+1])>0.5001f || std::abs(v2[i*8+2])>0.5001f) inB2 = false;
    CHECK(inB2, "rbox(batch): per-axis radius stays in bounds");

    // --- human proportions (Skeleton) ---
    Skeleton sk; sk.buildHumanoid(); sk.update(0.0f, 0, 0.0f, 0.016f);
    auto find = [&](const char* n) -> const Bone* {
        for (auto& b : sk.bones()) if (b.name == n) return &b; return nullptr; };
    const Bone* head = find("head"); const Bone* pelvis = find("pelvis");
    const Bone* legL = find("legL"); const Bone* shinL = find("shinL");
    const Bone* armL = find("armL"); const Bone* foreL = find("foreL"); const Bone* handL = find("handL");
    CHECK(head && pelvis && legL && shinL && armL && foreL && handL, "human: all proportion bones exist (incl. neck/hand/foot)");
    CHECK(find("neck") && find("footL") && find("footR"), "human: neck + feet bones added");
    float headH = head->partScale.y;
    float headTop = head->world.m[13] + head->partOffset.y + headH/2;
    float ratio = headTop / headH;
    printf("INFO human height=%.3fm head=%.3fm ratio=%.2f heads\n", headTop, headH, ratio);
    // 0.9.9: BLOCKY proportions supersede 0.9.7 realistic (Minecraft pivot)
    CHECK(std::abs(head->partScale.x-0.5f)<0.01f && std::abs(head->partScale.y-0.5f)<0.01f && std::abs(head->partScale.z-0.5f)<0.01f,
          "human: cubic head 0.5m (blocky)");
    CHECK(ratio > 3.8f && ratio < 4.6f, "human: height ~4.2 heads (blocky proportions)");
    CHECK(headTop > 1.9f && headTop < 2.2f, "human: total height ~2.09m blocky (visual; collision stays 1.8m)");
    float hipY = pelvis->world.m[13] + legL->offset.y;
    float kneeY = shinL->world.m[13];
    float ankleY = find("footL")->world.m[13];
    printf("INFO hip=%.2f knee=%.2f ankle=%.2f\n", hipY, kneeY, ankleY);
    CHECK(std::abs(hipY-0.92f)<0.04f && std::abs(kneeY-0.52f)<0.04f && std::abs(ankleY-0.16f)<0.05f,
          "human: hip/knee/ankle heights blocky (0.92/0.52/0.16)");
    float wristY = handL->world.m[13];
    float fingertipY = wristY + handL->partOffset.y - handL->partScale.y/2;
    printf("INFO wrist=%.2f fingertip=%.2f (mid-thigh ~0.70)\n", wristY, fingertipY);
    CHECK(std::abs(fingertipY-0.78f)<0.09f, "human: fingertips reach thigh (blocky)");
    float shoulderY = armL->world.m[13];
    CHECK(shoulderY > 1.3f && shoulderY < 1.6f, "human: shoulder height blocky range");
    // stance poses still run without NaN (crouch/prone/dive/ragdoll paths)
    bool finite = true;
    for (int st = 0; st <= 3; st++) {
        sk.update(1.0f, 1, 0.5f, 0.5f, 0.0f, 0.0f, 0.0f, st);
        for (auto& b : sk.bones()) for (int k = 0; k < 16; k++) if (!std::isfinite(b.world.m[k])) finite = false;
    }
    sk.update(2.0f, 0, 0.0f, 0.5f, 1.0f, 1.0f, 1.0f, 0);
    for (auto& b : sk.bones()) for (int k = 0; k < 16; k++) if (!std::isfinite(b.world.m[k])) finite = false;
    CHECK(finite, "human: stance/bend/limp/ragdoll poses produce finite matrices");

    // --- azure sky math (mirror of Renderer::render sky colours) ---
    auto sky = [&](float t, float& R, float& G, float& B, float& tR, float& tG, float& tB) {
        float dayF = clampf(std::sin((t-6.0f)/12.0f*3.14159f),0.0f,1.0f);
        float duskF = clampf(1.0f-std::abs(t-18.5f)/1.5f,0.0f,1.0f)+clampf(1.0f-std::abs(t-6.0f)/1.2f,0.0f,1.0f);
        R=0.03f+0.55f*dayF+0.18f*duskF; G=0.05f+0.68f*dayF+0.06f*duskF; B=0.12f+0.78f*dayF+0.02f*duskF;
        tR=0.02f+0.10f*dayF; tG=0.04f+0.28f*dayF; tB=0.10f+0.62f*dayF;
    };
    float R,G,B,tR,tG,tB;
    sky(12.0f, R,G,B,tR,tG,tB); // noon
    printf("INFO noon horizon=(%.2f,%.2f,%.2f) zenith=(%.2f,%.2f,%.2f)\n", R,G,B,tR,tG,tB);
    CHECK(B>G && G>R, "sky: noon is azure (blue > green > red, not purple)");
    CHECK(tB>0.6f && tR<0.2f, "sky: noon zenith is deep blue");
    sky(10.0f, R,G,B,tR,tG,tB); // default start time 10:00
    CHECK(B>G && G>R, "sky: 10:00 default start reads azure blue");
    sky(0.0f, R,G,B,tR,tG,tB); // midnight
    CHECK(B<0.2f && B>=R, "sky: night stays dark blue");

    printf("RESULT: %s\n", fails==0 ? "ALL PASS" : "FAILURES");
    return fails ? 1 : 0;
}
