#pragma once
// 0.9.7 CGTE: rounded/beveled box mesh generator (user brief: 方块变圆、边缘画圆，
// 不要正正方方). Generates a unit box in [-0.5,0.5]^3 with rounded edges/corners
// and smooth normals. Method: each face is a subdivided grid; every vertex is
// projected onto a rounded box (clamp to inner box + ellipsoid corner offset),
// so flat face centres stay flat and edges/corners curve. Radius is given as a
// fraction of the unit size per axis (rx,ry,rz in (0,0.5)), which lets callers
// request a constant world-space radius for non-uniformly scaled boxes.
// Vertex format matches the existing primitives: pos(3) + norm(3) + uv(2).
// Collision is NOT affected: physics keeps using the original AABB.
#include "Math.h"
#include <vector>
namespace nova {
inline void genRoundedBox(std::vector<float>& out, float rx, float ry, float rz, int seg) {
    if (seg < 1) seg = 1;
    float r[3] = { clampf(rx, 0.01f, 0.49f), clampf(ry, 0.01f, 0.49f), clampf(rz, 0.01f, 0.49f) };
    for (int axis = 0; axis < 3; axis++) for (int sgn = -1; sgn <= 1; sgn += 2) {
        int u = (axis + 1) % 3, v = (axis + 2) % 3;
        auto vert = [&](int iu, int iv, float* P, float* N, float* UV) {
            float p[3]; p[axis] = sgn * 0.5f; p[u] = -0.5f + iu / (float)seg; p[v] = -0.5f + iv / (float)seg;
            float q[3], d[3];
            for (int k = 0; k < 3; k++) { float inner = 0.5f - r[k]; q[k] = clampf(p[k], -inner, inner); d[k] = p[k] - q[k]; }
            float dl = std::sqrt((d[0]/r[0])*(d[0]/r[0]) + (d[1]/r[1])*(d[1]/r[1]) + (d[2]/r[2])*(d[2]/r[2]));
            if (dl > 1e-6f) {
                float n[3]; for (int k = 0; k < 3; k++) n[k] = (d[k] / r[k]) / dl;
                for (int k = 0; k < 3; k++) P[k] = q[k] + n[k] * r[k];
                float nl = std::sqrt((n[0]/r[0])*(n[0]/r[0]) + (n[1]/r[1])*(n[1]/r[1]) + (n[2]/r[2])*(n[2]/r[2]));
                for (int k = 0; k < 3; k++) N[k] = (n[k] / r[k]) / nl;
            } else {
                for (int k = 0; k < 3; k++) { P[k] = p[k]; N[k] = 0; }
                N[axis] = (float)sgn;
            }
            UV[0] = p[u] + 0.5f; UV[1] = p[v] + 0.5f;
        };
        // winding: flip the whole face if the first quad faces inward
        float P0[3], N0[3], U0[2], P1[3], N1[3], U1[2], P2[3], N2[3], U2[2];
        vert(0, 0, P0, N0, U0); vert(1, 0, P1, N1, U1); vert(0, 1, P2, N2, U2);
        float e1[3] = {P1[0]-P0[0], P1[1]-P0[1], P1[2]-P0[2]}, e2[3] = {P2[0]-P0[0], P2[1]-P0[1], P2[2]-P0[2]};
        float cr[3] = {e1[1]*e2[2]-e1[2]*e2[1], e1[2]*e2[0]-e1[0]*e2[2], e1[0]*e2[1]-e1[1]*e2[0]};
        bool flip = (cr[axis] * sgn < 0);
        auto push = [&](int iu, int iv) {
            float P[3], N[3], UV[2]; vert(iu, iv, P, N, UV);
            out.insert(out.end(), {P[0], P[1], P[2], N[0], N[1], N[2], UV[0], UV[1]});
        };
        for (int iv = 0; iv < seg; iv++) for (int iu = 0; iu < seg; iu++) {
            if (!flip) { push(iu,iv); push(iu+1,iv); push(iu+1,iv+1); push(iu,iv); push(iu+1,iv+1); push(iu,iv+1); }
            else       { push(iu,iv); push(iu+1,iv+1); push(iu+1,iv); push(iu,iv); push(iu,iv+1); push(iu+1,iv+1); }
        }
    }
}
} // namespace nova
