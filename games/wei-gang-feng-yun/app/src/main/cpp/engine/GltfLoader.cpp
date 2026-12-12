// CGTE 0.9.9 glTF 2.0 integration.
// Parsing: tinygltf v2.9.7 (MIT, ../third_party/tiny_gltf.h + json.hpp).
// Image decoding: stb_image v2.34 (public domain/MIT, ../third_party/stb_image.h),
// used through tinygltf's default image loader — tinygltf hands us decoded
// pixels in Image::image, so we never re-decode (the classic double-decode bug).
// Structure follows the user-supplied NovaModel/NovaMesh/NovaMaterial framework
// reference, adapted to CGTE: engine Math types (no glm), full node-hierarchy
// transform accumulation, per-primitive meshes with byteStride-aware accessor
// reads, graceful failure (no exceptions), Android/engine logging.
#define TINYGLTF_IMPLEMENTATION
#define TINYGLTF_NO_STB_IMAGE_WRITE // engine never writes images; drops stb_image_write
#define STB_IMAGE_IMPLEMENTATION
#include "../third_party/tiny_gltf.h"
#include "GltfLoader.h"
#include <algorithm>
#include <cstring>
#ifdef __ANDROID__
#include <android/log.h>
#define GLTF_LOG(...) __android_log_print(ANDROID_LOG_INFO, "CGTE_GLTF", __VA_ARGS__)
#else
#include <cstdio>
#define GLTF_LOG(...) do { std::fprintf(stderr, "[CGTE_GLTF] " __VA_ARGS__); std::fprintf(stderr, "\n"); } while (0)
#endif
namespace nova {
namespace {

constexpr size_t kMaxVerts = 600000;
constexpr size_t kMaxBytes = 64u * 1024 * 1024;

std::string baseName(const std::string& uri) {
    size_t s = uri.find_last_of("/\\");
    std::string b = (s == std::string::npos) ? uri : uri.substr(s + 1);
    size_t q = b.find('?'); if (q != std::string::npos) b = b.substr(0, q);
    return b;
}

// tinygltf filesystem callbacks backed by the in-memory aux file map
// (APK assets read by the Java side; matched by basename).
using AuxMap = std::unordered_map<std::string, std::vector<uint8_t>>;
const std::vector<uint8_t>* auxFind(void* ud, const std::string& path) {
    auto* m = static_cast<const AuxMap*>(ud);
    if (!m) return nullptr;
    auto it = m->find(path);
    if (it != m->end()) return &it->second;
    it = m->find(baseName(path));
    return it != m->end() ? &it->second : nullptr;
}
bool fsExists(const std::string& path, void* ud) { return auxFind(ud, path) != nullptr; }
std::string fsExpand(const std::string& path, void*) { return path; }
bool fsRead(std::vector<unsigned char>* out, std::string* err, const std::string& path, void* ud) {
    const auto* v = auxFind(ud, path);
    if (!v) { if (err) *err = "aux file not found: " + path; return false; }
    out->assign(v->begin(), v->end());
    return true;
}
bool fsWrite(std::string* err, const std::string&, const std::vector<unsigned char>&, void*) {
    if (err) *err = "read-only asset fs"; return false;
}
bool fsSize(size_t* out, std::string* err, const std::string& path, void* ud) {
    const auto* v = auxFind(ud, path);
    if (!v) { if (err) *err = "aux file not found: " + path; return false; }
    *out = v->size(); return true;
}

Vec3 xformPoint(const Mat4& m, Vec3 v) {
    return {m.m[0] * v.x + m.m[4] * v.y + m.m[8] * v.z + m.m[12],
            m.m[1] * v.x + m.m[5] * v.y + m.m[9] * v.z + m.m[13],
            m.m[2] * v.x + m.m[6] * v.y + m.m[10] * v.z + m.m[14]};
}
Vec3 xformNormal(const Mat4& m, Vec3 v) {
    float a = m.m[0], b = m.m[4], c = m.m[8];
    float d = m.m[1], e = m.m[5], f = m.m[9];
    float g = m.m[2], h = m.m[6], i = m.m[10];
    float A = e * i - f * h, B = f * g - d * i, C = d * h - e * g;
    float det = a * A + b * B + c * C;
    if (std::abs(det) < 1e-12f) return v;
    float s = 1.0f / det;
    float c00 = A * s, c01 = (c * h - b * i) * s, c02 = (b * f - c * e) * s;
    float c10 = B * s, c11 = (a * i - c * g) * s, c12 = (c * d - a * f) * s;
    float c20 = C * s, c21 = (b * g - a * h) * s, c22 = (a * e - b * d) * s;
    Vec3 r{c00 * v.x + c10 * v.y + c20 * v.z, c01 * v.x + c11 * v.y + c21 * v.z, c02 * v.x + c12 * v.y + c22 * v.z};
    return r.normalized();
}
Mat4 quatMat(double x, double y, double z, double w) {
    Mat4 r = Mat4::identity();
    float xx = (float)(x * x), yy = (float)(y * y), zz = (float)(z * z);
    float xy = (float)(x * y), xz = (float)(x * z), yz = (float)(y * z);
    float wx = (float)(w * x), wy = (float)(w * y), wz = (float)(w * z);
    r.m[0] = 1 - 2 * (yy + zz); r.m[1] = 2 * (xy + wz);     r.m[2] = 2 * (xz - wy);
    r.m[4] = 2 * (xy - wz);     r.m[5] = 1 - 2 * (xx + zz); r.m[6] = 2 * (yz + wx);
    r.m[8] = 2 * (xz + wy);     r.m[9] = 2 * (yz - wx);     r.m[10] = 1 - 2 * (xx + yy);
    return r;
}

// Bounds-checked, byteStride-aware accessor read into floats.
bool readAccessor(const tinygltf::Model& m, int accIdx, std::vector<float>& out, int& comps, std::string& err) {
    if (accIdx < 0 || accIdx >= (int)m.accessors.size()) { err = "accessor index"; return false; }
    const tinygltf::Accessor& a = m.accessors[accIdx];
    if (a.bufferView < 0 || a.bufferView >= (int)m.bufferViews.size()) { err = "bufferView index"; return false; }
    const tinygltf::BufferView& bv = m.bufferViews[a.bufferView];
    if (bv.buffer < 0 || bv.buffer >= (int)m.buffers.size()) { err = "buffer index"; return false; }
    const std::vector<unsigned char>& buf = m.buffers[bv.buffer].data;
    comps = tinygltf::GetNumComponentsInType(a.type);
    int cs = tinygltf::GetComponentSizeInBytes(a.componentType);
    if (comps <= 0 || cs <= 0 || a.count == 0 || a.count > 4000000) { err = "accessor fields"; return false; }
    size_t elem = (size_t)cs * comps;
    size_t stride = bv.byteStride ? bv.byteStride : elem;
    if (stride < elem) { err = "stride"; return false; }
    size_t need = a.byteOffset + stride * (a.count - 1) + elem;
    if (bv.byteOffset + need > buf.size() || need > bv.byteLength) { err = "accessor out of bounds"; return false; }
    out.resize(a.count * comps);
    const uint8_t* base = buf.data() + bv.byteOffset + a.byteOffset;
    for (size_t i = 0; i < a.count; i++) {
        const uint8_t* e = base + i * stride;
        for (int c = 0; c < comps; c++) {
            const uint8_t* p = e + c * cs;
            float v = 0;
            switch (a.componentType) {
                case TINYGLTF_COMPONENT_TYPE_FLOAT: std::memcpy(&v, p, 4); break;
                case TINYGLTF_COMPONENT_TYPE_BYTE: { int8_t x = (int8_t)*p; v = a.normalized ? std::max(x / 127.0f, -1.0f) : (float)x; break; }
                case TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE: { uint8_t x = *p; v = a.normalized ? x / 255.0f : (float)x; break; }
                case TINYGLTF_COMPONENT_TYPE_SHORT: { int16_t x; std::memcpy(&x, p, 2); v = a.normalized ? std::max(x / 32767.0f, -1.0f) : (float)x; break; }
                case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT: { uint16_t x; std::memcpy(&x, p, 2); v = a.normalized ? x / 65535.0f : (float)x; break; }
                case TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT: { uint32_t x; std::memcpy(&x, p, 4); v = a.normalized ? x / 4294967295.0f : (float)x; break; }
                default: err = "componentType"; return false;
            }
            out[i * comps + c] = v;
        }
    }
    return true;
}

bool readIndices(const tinygltf::Model& m, int accIdx, std::vector<uint32_t>& out, std::string& err) {
    if (accIdx < 0 || accIdx >= (int)m.accessors.size()) { err = "index accessor"; return false; }
    int ct = m.accessors[accIdx].componentType;
    if (ct != TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE && ct != TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT &&
        ct != TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT) { err = "index componentType"; return false; }
    std::vector<float> tmp; int comps = 0;
    if (!readAccessor(m, accIdx, tmp, comps, err) || comps != 1) return false;
    out.resize(tmp.size());
    for (size_t i = 0; i < tmp.size(); i++) out[i] = (uint32_t)tmp[i];
    return true;
}

Mat4 nodeLocal(const tinygltf::Node& n) {
    if (n.matrix.size() == 16) {
        Mat4 r; for (int i = 0; i < 16; i++) r.m[i] = (float)n.matrix[i]; return r;
    }
    Mat4 t = Mat4::identity(), rot = Mat4::identity(), s = Mat4::identity();
    if (n.translation.size() == 3) t = Mat4::translation((float)n.translation[0], (float)n.translation[1], (float)n.translation[2]);
    if (n.rotation.size() == 4) rot = quatMat(n.rotation[0], n.rotation[1], n.rotation[2], n.rotation[3]);
    if (n.scale.size() == 3) s = Mat4::scale((float)n.scale[0], (float)n.scale[1], (float)n.scale[2]);
    return t * rot * s;
}

bool convertPrim(const tinygltf::Model& m, const tinygltf::Primitive& prim, const Mat4& world,
                 GltfModel& out, std::string& err) {
    if (prim.mode != TINYGLTF_MODE_TRIANGLES && prim.mode != TINYGLTF_MODE_TRIANGLE_STRIP &&
        prim.mode != TINYGLTF_MODE_TRIANGLE_FAN) { err = "primitive mode not triangles"; return false; }
    auto itP = prim.attributes.find("POSITION");
    if (itP == prim.attributes.end()) { err = "primitive without POSITION"; return false; }
    GltfPrim gp;
    gp.material = prim.material;
    std::vector<float> pos; int comps = 0;
    if (!readAccessor(m, itP->second, pos, comps, err) || comps != 3) { err = "POSITION: " + err; return false; }
    size_t vcount = pos.size() / 3;
    if (vcount == 0 || out.vertCount + (int)vcount > (int)kMaxVerts) { err = "vertex count"; return false; }
    gp.pos.resize(pos.size());
    for (size_t i = 0; i < vcount; i++) {
        Vec3 v = xformPoint(world, {pos[i * 3], pos[i * 3 + 1], pos[i * 3 + 2]});
        gp.pos[i * 3] = v.x; gp.pos[i * 3 + 1] = v.y; gp.pos[i * 3 + 2] = v.z;
        out.aabb.min.x = std::min(out.aabb.min.x, v.x); out.aabb.max.x = std::max(out.aabb.max.x, v.x);
        out.aabb.min.y = std::min(out.aabb.min.y, v.y); out.aabb.max.y = std::max(out.aabb.max.y, v.y);
        out.aabb.min.z = std::min(out.aabb.min.z, v.z); out.aabb.max.z = std::max(out.aabb.max.z, v.z);
    }
    auto itN = prim.attributes.find("NORMAL");
    if (itN != prim.attributes.end()) {
        std::vector<float> nrm;
        if (readAccessor(m, itN->second, nrm, comps, err) && comps == 3 && nrm.size() == pos.size()) {
            gp.norm.resize(nrm.size());
            for (size_t i = 0; i < vcount; i++) {
                Vec3 v = xformNormal(world, {nrm[i * 3], nrm[i * 3 + 1], nrm[i * 3 + 2]});
                gp.norm[i * 3] = v.x; gp.norm[i * 3 + 1] = v.y; gp.norm[i * 3 + 2] = v.z;
            }
        } else err.clear(); // bad NORMAL: fall back to flat shading below
    }
    auto itT = prim.attributes.find("TEXCOORD_0");
    if (itT != prim.attributes.end()) {
        std::vector<float> uv;
        if (readAccessor(m, itT->second, uv, comps, err) && comps == 2 && uv.size() == vcount * 2) gp.uv = uv;
        else err.clear();
    }
    auto itC = prim.attributes.find("COLOR_0");
    if (itC != prim.attributes.end()) {
        std::vector<float> col;
        if (readAccessor(m, itC->second, col, comps, err) && (comps == 3 || comps == 4) && col.size() == vcount * comps) {
            gp.col.resize(vcount * 4);
            for (size_t i = 0; i < vcount; i++) {
                gp.col[i * 4] = col[i * comps]; gp.col[i * 4 + 1] = col[i * comps + 1];
                gp.col[i * 4 + 2] = col[i * comps + 2]; gp.col[i * 4 + 3] = comps == 4 ? col[i * comps + 3] : 1.0f;
            }
        } else err.clear();
    }
    if (prim.indices >= 0) {
        if (!readIndices(m, prim.indices, gp.idx, err)) return false;
    } else {
        gp.idx.resize(vcount);
        for (size_t i = 0; i < vcount; i++) gp.idx[i] = (uint32_t)i;
    }
    // Expand strip/fan to a plain triangle list.
    if (prim.mode == TINYGLTF_MODE_TRIANGLE_STRIP || prim.mode == TINYGLTF_MODE_TRIANGLE_FAN) {
        std::vector<uint32_t> tri;
        if (prim.mode == TINYGLTF_MODE_TRIANGLE_STRIP) {
            for (size_t i = 2; i < gp.idx.size(); i++) {
                if (i % 2 == 0) { tri.push_back(gp.idx[i - 2]); tri.push_back(gp.idx[i - 1]); tri.push_back(gp.idx[i]); }
                else { tri.push_back(gp.idx[i - 1]); tri.push_back(gp.idx[i - 2]); tri.push_back(gp.idx[i]); }
            }
        } else {
            for (size_t i = 2; i < gp.idx.size(); i++) { tri.push_back(gp.idx[0]); tri.push_back(gp.idx[i - 1]); tri.push_back(gp.idx[i]); }
        }
        gp.idx = std::move(tri);
    }
    for (uint32_t ix : gp.idx) if (ix >= vcount) { err = "index out of range"; return false; }
    if (gp.norm.empty()) { // flat normals from triangles
        gp.norm.assign(pos.size(), 0.0f);
        for (size_t t = 0; t + 2 < gp.idx.size(); t += 3) {
            Vec3 a{gp.pos[gp.idx[t] * 3], gp.pos[gp.idx[t] * 3 + 1], gp.pos[gp.idx[t] * 3 + 2]};
            Vec3 b{gp.pos[gp.idx[t + 1] * 3], gp.pos[gp.idx[t + 1] * 3 + 1], gp.pos[gp.idx[t + 1] * 3 + 2]};
            Vec3 c{gp.pos[gp.idx[t + 2] * 3], gp.pos[gp.idx[t + 2] * 3 + 1], gp.pos[gp.idx[t + 2] * 3 + 2]};
            Vec3 n = cross(b - a, c - a);
            for (int k = 0; k < 3; k++) {
                size_t vi = gp.idx[t + k] * 3;
                gp.norm[vi] += n.x; gp.norm[vi + 1] += n.y; gp.norm[vi + 2] += n.z;
            }
        }
        for (size_t i = 0; i < vcount; i++) {
            Vec3 n{gp.norm[i * 3], gp.norm[i * 3 + 1], gp.norm[i * 3 + 2]};
            n = n.length() > 1e-8f ? n.normalized() : Vec3{0, 1, 0};
            gp.norm[i * 3] = n.x; gp.norm[i * 3 + 1] = n.y; gp.norm[i * 3 + 2] = n.z;
        }
    }
    out.vertCount += (int)vcount;
    out.triCount += (int)(gp.idx.size() / 3);
    out.prims.push_back(std::move(gp));
    return true;
}

bool convertNode(const tinygltf::Model& m, int nodeIdx, const Mat4& parent, GltfModel& out, std::string& err, int depth) {
    if (depth > 64 || nodeIdx < 0 || nodeIdx >= (int)m.nodes.size()) { err = "node index/depth"; return false; }
    const tinygltf::Node& n = m.nodes[nodeIdx];
    Mat4 world = parent * nodeLocal(n);
    if (n.mesh >= 0) {
        if (n.mesh >= (int)m.meshes.size()) { err = "mesh index"; return false; }
        for (const auto& prim : m.meshes[n.mesh].primitives)
            if (!convertPrim(m, prim, world, out, err)) return false;
    }
    for (int child : n.children)
        if (!convertNode(m, child, world, out, err, depth + 1)) return false;
    return true;
}

} // namespace

bool decodeImageBytes(const std::vector<uint8_t>& bytes, int& w, int& h, std::vector<uint8_t>& rgba) {
    w = h = 0; rgba.clear();
    if (bytes.empty() || bytes.size() > kMaxBytes) return false;
    int comp = 0;
    unsigned char* px = stbi_load_from_memory(bytes.data(), (int)bytes.size(), &w, &h, &comp, 4);
    if (!px || w <= 0 || h <= 0) return false;
    rgba.assign(px, px + (size_t)w * h * 4);
    stbi_image_free(px);
    return true;
}

// 0.9.9.1 hardening: tinygltf/nlohmann can THROW on malformed input, and an
// exception escaping into JNI aborts the whole app. The real work lives in
// loadGltfImpl below; this wrapper guarantees the documented contract
// ("never throws, never crashes on malformed input") even for corrupt or
// wrong-key-decrypted assets. Callers fall back to procedural models.
static bool loadGltfImpl(const std::string& name, const std::vector<uint8_t>& main,
              const std::unordered_map<std::string, std::vector<uint8_t>>& aux,
              GltfModel& out);
bool loadGltf(const std::string& name, const std::vector<uint8_t>& main,
              const std::unordered_map<std::string, std::vector<uint8_t>>& aux,
              GltfModel& out) {
    try {
        return loadGltfImpl(name, main, aux, out);
    } catch (const std::exception& e) {
        out = GltfModel{}; out.name = name;
        out.error = std::string("exception during parse: ") + e.what();
        GLTF_LOG("%s FAILED (exception): %s", name.c_str(), e.what());
        return false;
    } catch (...) {
        out = GltfModel{}; out.name = name;
        out.error = "unknown exception during parse";
        GLTF_LOG("%s FAILED (unknown exception)", name.c_str());
        return false;
    }
}
static bool loadGltfImpl(const std::string& name, const std::vector<uint8_t>& main,
              const std::unordered_map<std::string, std::vector<uint8_t>>& aux,
              GltfModel& out) {
    out = GltfModel{};
    out.name = name;
    out.aabb = {{1e30f, 1e30f, 1e30f}, {-1e30f, -1e30f, -1e30f}};
    if (main.empty() || main.size() > kMaxBytes) { out.error = "empty/oversized file"; return false; }
    tinygltf::Model model;
    tinygltf::TinyGLTF loader;
    tinygltf::FsCallbacks fs;
    fs.FileExists = &fsExists; fs.ExpandFilePath = &fsExpand; fs.ReadWholeFile = &fsRead;
    fs.WriteWholeFile = &fsWrite; fs.GetFileSizeInBytes = &fsSize;
    fs.user_data = const_cast<AuxMap*>(&aux);
    std::string err, warn;
    if (!loader.SetFsCallbacks(fs, &err)) { out.error = "fs callbacks: " + err; return false; }
    bool isGlb = main.size() >= 4 && main[0] == 'g' && main[1] == 'l' && main[2] == 'T' && main[3] == 'F';
    bool ok;
    if (isGlb) {
        ok = loader.LoadBinaryFromMemory(&model, &err, &warn, main.data(), (unsigned int)main.size());
    } else {
        std::string text(main.begin(), main.end());
        ok = loader.LoadASCIIFromString(&model, &err, &warn, text.c_str(), (unsigned int)text.size(), "");
    }
    if (!warn.empty()) GLTF_LOG("%s warn: %s", name.c_str(), warn.c_str());
    if (!ok) { out.error = err.empty() ? "tinygltf parse failed" : err; GLTF_LOG("%s FAILED: %s", name.c_str(), out.error.c_str()); return false; }
    out.hasSkinOrAnim = !model.skins.empty() || !model.animations.empty();
    // Images: tinygltf already decoded them via stb_image (image.image = RGBA/RGB pixels).
    for (const auto& im : model.images) {
        GltfImage gi;
        gi.name = im.name; gi.mime = im.mimeType; gi.w = im.width; gi.h = im.height;
        if (im.width > 0 && im.height > 0 && im.width <= 8192 && im.height <= 8192 && !im.image.empty()) {
            int comp = im.component > 0 ? im.component : 4;
            // 0.9.9.1: never read past the decoded pixel buffer
            if (comp >= 1 && comp <= 4 && im.image.size() >= (size_t)im.width * im.height * comp) {
            gi.rgba.resize((size_t)im.width * im.height * 4);
            for (size_t i = 0; i < (size_t)im.width * im.height; i++) {
                const unsigned char* s = im.image.data() + i * comp;
                uint8_t* d = &gi.rgba[i * 4];
                if (comp == 1) { d[0] = d[1] = d[2] = s[0]; d[3] = 255; }
                else if (comp == 2) { d[0] = d[1] = d[2] = s[0]; d[3] = s[1]; }
                else if (comp == 3) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; d[3] = 255; }
                else { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; d[3] = s[3]; }
            }
            gi.decoded = true;
            }
        }
        out.images.push_back(std::move(gi));
    }
    // Materials.
    for (const auto& mt : model.materials) {
        GltfMaterial gm;
        gm.name = mt.name;
        const auto& pbr = mt.pbrMetallicRoughness;
        if (pbr.baseColorFactor.size() == 4)
            for (int i = 0; i < 4; i++) gm.baseColor[i] = (float)pbr.baseColorFactor[i];
        gm.metallic = (float)pbr.metallicFactor;
        gm.roughness = (float)pbr.roughnessFactor;
        if (pbr.baseColorTexture.index >= 0 && pbr.baseColorTexture.index < (int)model.textures.size()) {
            int src = model.textures[pbr.baseColorTexture.index].source;
            if (src >= 0 && src < (int)out.images.size()) gm.baseTex = src;
        }
        if (mt.emissiveFactor.size() == 3)
            for (int i = 0; i < 3; i++) gm.emissive[i] = (float)mt.emissiveFactor[i];
        gm.doubleSided = mt.doubleSided;
        out.mats.push_back(gm);
    }
    // Scene traversal with accumulated world transforms.
    int sceneIdx = model.defaultScene >= 0 ? model.defaultScene : 0;
    std::string cerr;
    if (sceneIdx < (int)model.scenes.size()) {
        for (int rootNode : model.scenes[sceneIdx].nodes)
            if (!convertNode(model, rootNode, Mat4::identity(), out, cerr, 0)) { out.error = cerr; return false; }
    } else {
        for (size_t i = 0; i < model.nodes.size(); i++)
            if (!convertNode(model, (int)i, Mat4::identity(), out, cerr, 0)) { out.error = cerr; return false; }
    }
    if (out.prims.empty() || out.triCount == 0) { out.error = "no triangle geometry"; return false; }
    if (out.aabb.min.x > out.aabb.max.x) out.aabb = {{0, 0, 0}, {0, 0, 0}};
    out.ok = true;
    GLTF_LOG("%s loaded: %d verts, %d tris, %zu prims, %zu mats, %zu images%s",
             name.c_str(), out.vertCount, out.triCount, out.prims.size(), out.mats.size(), out.images.size(),
             out.hasSkinOrAnim ? " (skin/anim present: static pose)" : "");
    return true;
}

AABB gltfInstanceAabb(const GltfModel& m, const GltfInstance& inst) {
    Mat4 w = Mat4::translation(inst.pos) * Mat4::rotationY(inst.yaw) * Mat4::scale(inst.scale, inst.scale, inst.scale);
    AABB r{{1e30f, 1e30f, 1e30f}, {-1e30f, -1e30f, -1e30f}};
    for (int i = 0; i < 8; i++) {
        Vec3 c{(i & 1) ? m.aabb.max.x : m.aabb.min.x, (i & 2) ? m.aabb.max.y : m.aabb.min.y, (i & 4) ? m.aabb.max.z : m.aabb.min.z};
        Vec3 v = xformPoint(w, c);
        r.min.x = std::min(r.min.x, v.x); r.max.x = std::max(r.max.x, v.x);
        r.min.y = std::min(r.min.y, v.y); r.max.y = std::max(r.max.y, v.y);
        r.min.z = std::min(r.min.z, v.z); r.max.z = std::max(r.max.z, v.z);
    }
    return r;
}

} // namespace nova
