// CGTE 0.9.9 host tests: glTF 2.0 loading via tinygltf + stb_image.
// Build (from repo root):
//   g++ -std=c++17 -I app/src/main/cpp -I app/src/main/cpp/third_party \
//       tools/test_099.cpp app/src/main/cpp/engine/GltfLoader.cpp -o /tmp/test_099
// Run: /tmp/test_099   (expects tools/testdata/* and the shipped GLB)
#include "engine/GltfLoader.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>
using namespace nova;
static int fails = 0, total = 0;
#define CHECK(cond, msg) do { total++; if (!(cond)) { fails++; std::printf("FAIL: %s\n", msg); } else std::printf("ok: %s\n", msg); } while (0)

static std::vector<uint8_t> readFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return {};
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

int main() {
    const std::string root = "tools/testdata/";
    const std::string glbPath = "assets_src/models/cgte_rifle.glb"; // plain copy (APK ships .cga)

    // 1. GLB (embedded PNG texture, node hierarchy)
    {
        auto bytes = readFile(glbPath);
        CHECK(!bytes.empty(), "GLB file readable");
        GltfModel m;
        bool ok = loadGltf("cgte_rifle", bytes, {}, m);
        CHECK(ok, "GLB parses via tinygltf");
        if (!ok) std::printf("  error: %s\n", m.error.c_str());
        CHECK(m.prims.size() == 3, "GLB has 3 primitives (metal/wood/stand)");
        CHECK(m.vertCount > 200, "GLB vertex count sane");
        CHECK(m.triCount > 100, "GLB triangle count sane");
        CHECK(m.mats.size() == 3, "GLB has 3 materials");
        CHECK(m.mats[0].baseTex == 0, "gunmetal material has baseColorTexture");
        CHECK(m.mats[0].metallic > 0.8f && m.mats[0].roughness < 0.4f, "metallic/roughness factors read");
        CHECK(m.mats[2].doubleSided, "stand material doubleSided read");
        CHECK(m.images.size() == 1 && m.images[0].decoded, "embedded PNG decoded by stb_image");
        CHECK(m.images[0].w == 128 && m.images[0].h == 128, "decoded image size 128x128");
        CHECK(m.images[0].rgba.size() == 128u * 128u * 4u, "decoded RGBA size");
        // AABB: rifle ~1.2m long (x), stand base at y=0, scope top ~0.8m
        float sx = m.aabb.max.x - m.aabb.min.x, sy = m.aabb.max.y - m.aabb.min.y;
        CHECK(sx > 0.9f && sx < 1.6f, "AABB x span ~ rifle length");
        CHECK(sy > 0.5f && sy < 1.1f, "AABB y span ~ stand+rifle height");
        CHECK(m.aabb.min.y > -0.05f, "AABB sits on ground (min.y ~ 0)");
        // Node transform baked: rifle group translated +0.62y, so metal prim verts are high
        bool highVert = false;
        for (auto& p : m.prims) for (size_t i = 1; i < p.pos.size(); i += 3) if (p.pos[i] > 0.7f) highVert = true;
        CHECK(highVert, "node hierarchy transform baked (rifle raised on stand)");
        // Normals present and unit-ish
        bool nrmOk = !m.prims[0].norm.empty();
        CHECK(nrmOk, "normals present");
        // Instance AABB: scale 2 at (10,0,20) -> centre x ~10, span doubled
        GltfInstance inst; inst.model = "cgte_rifle"; inst.pos = {10, 0, 20}; inst.yaw = 0; inst.scale = 2.0f;
        AABB wa = gltfInstanceAabb(m, inst);
        float wsx = wa.max.x - wa.min.x;
        CHECK(wsx > sx * 1.9f && wsx < sx * 2.1f, "instance AABB scales");
        float wcx = (wa.min.x + wa.max.x) * 0.5f;
        CHECK(wcx > 9.0f && wcx < 11.0f, "instance AABB positioned");
    }
    // 2. .gltf + external .bin + external PNG
    {
        auto main = readFile(root + "cgte_rifle.gltf");
        std::unordered_map<std::string, std::vector<uint8_t>> aux;
        aux["cgte_rifle.bin"] = readFile(root + "cgte_rifle.bin");
        aux["gunmetal.png"] = readFile(root + "gunmetal.png");
        GltfModel m;
        bool ok = loadGltf("cgte_rifle_gltf", main, aux, m);
        CHECK(ok, ".gltf + external bin parses");
        if (!ok) std::printf("  error: %s\n", m.error.c_str());
        CHECK(m.triCount > 100, ".gltf triangle count sane");
        CHECK(m.images.size() == 1 && m.images[0].decoded, "external PNG decoded");
    }
    // 3. Malformed inputs must fail gracefully (no crash, error set)
    {
        GltfModel m;
        std::vector<uint8_t> junk = {'n', 'o', 't', ' ', 'g', 'l', 't', 'f'};
        CHECK(!loadGltf("junk", junk, {}, m) && !m.error.empty(), "junk bytes rejected");
        std::vector<uint8_t> trunc = readFile(glbPath);
        trunc.resize(trunc.size() / 3);
        CHECK(!loadGltf("trunc", trunc, {}, m), "truncated GLB rejected");
        std::vector<uint8_t> empty;
        CHECK(!loadGltf("empty", empty, {}, m), "empty file rejected");
        // Valid JSON but no geometry
        std::string noGeom = "{\"asset\":{\"version\":\"2.0\"},\"scenes\":[{\"nodes\":[]}],\"nodes\":[]}";
        std::vector<uint8_t> ng(noGeom.begin(), noGeom.end());
        CHECK(!loadGltf("nogeom", ng, {}, m), "geometry-less glTF rejected");
        // Missing external bin
        auto main = readFile(root + "cgte_rifle.gltf");
        CHECK(!loadGltf("nobin", main, {}, m), "missing external .bin rejected");
    }
    // 4. stb_image direct decode (PNG + JPEG magic rejection sanity)
    {
        auto png = readFile(root + "gunmetal.png");
        int w = 0, h = 0; std::vector<uint8_t> rgba;
        CHECK(decodeImageBytes(png, w, h, rgba) && w == 128 && h == 128, "stb_image decodes PNG");
        std::vector<uint8_t> bad = {1, 2, 3, 4};
        CHECK(!decodeImageBytes(bad, w, h, rgba), "stb_image rejects junk");
    }
    // 8. CC0 gun models (Quaternius Ultimate Guns, assets_src plain copies)
    for (const char* g : {"gun_ak.glb", "gun_mp5.glb", "gun_pistol.glb", "gun_sniper.glb"}) {
        auto bytes = readFile(std::string("assets_src/models/") + g);
        CHECK(!bytes.empty(), (std::string(g) + " readable").c_str());
        GltfModel m;
        bool ok = loadGltf(g, bytes, {}, m);
        CHECK(ok, (std::string(g) + " parses").c_str());
        if (ok) {
            CHECK(!m.prims.empty() && m.triCount > 0 && m.vertCount > 0, (std::string(g) + " has geometry").c_str());
            float sx = m.aabb.max.x - m.aabb.min.x, sy = m.aabb.max.y - m.aabb.min.y, sz = m.aabb.max.z - m.aabb.min.z;
            CHECK(sx > 0 && sy > 0 && sz > 0, (std::string(g) + " AABB sane").c_str());
        }
    }

    std::printf("%s: %d/%d passed\n", fails ? "FAILURES" : "ALL PASS", total - fails, total);
    return fails ? 1 : 0;
}
