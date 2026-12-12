// CGTE 0.9.9.1 hotfix host tests: startup-crash hardening.
// Covers the failure classes behind the 0.9.9 device crash report and the
// defensive paths added in 0.9.9.1:
//  - wrong-key / corrupt .cga asset -> decrypts to garbage -> loadGltf
//    returns false (no crash, no exception escape)
//  - malformed GLB (truncated, bad JSON, garbage) -> false, no crash
//  - shipped .cga still decrypts + parses (regression)
//  - flat world memory bounds (chunk count, mesh size ceiling)
//  - voxel edit across chunk border remeshes (face emitted at border)
// Build: g++ -std=c++17 -I app/src/main/cpp -I app/src/main/cpp/third_party \
//   tools/test_hotfix_0991.cpp app/src/main/cpp/engine/GltfLoader.cpp \
//   app/src/main/cpp/engine/Voxel.cpp -o /tmp/test_hotfix_0991
#include "engine/AssetCrypt.h"
#include "engine/GltfLoader.h"
#include "engine/Voxel.h"
#include <cstdio>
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
    auto orig = readFile("assets_src/models/cgte_rifle.glb");
    auto cga = readFile("app/src/main/assets/models/cgte_rifle.glb.cga");
    CHECK(!orig.empty() && !cga.empty(), "test assets readable");

    // 1. shipped .cga still decrypts + parses (0.9.9.1 regression guard)
    {
        std::vector<uint8_t> dec;
        CHECK(decryptAsset(cga, dec) && dec == orig, "shipped .cga decrypts byte-identical");
        GltfModel m;
        CHECK(loadGltf("cgte_rifle", dec, {}, m) && m.ok, "shipped GLB parses");
    }
    // 2. wrong-key .cga: flip ciphertext bytes -> parse must fail gracefully
    {
        std::vector<uint8_t> bad = cga;
        for (size_t i = 16; i < bad.size() && i < 200; i++) bad[i] ^= 0xFF;
        std::vector<uint8_t> dec;
        CHECK(decryptAsset(bad, dec), "corrupt .cga still 'decrypts' (stream cipher)");
        GltfModel m;
        bool ok = loadGltf("corrupt", dec, {}, m);
        CHECK(!ok && !m.ok, "corrupt asset rejected gracefully (procedural fallback)");
    }
    // 3. wrong nonce (simulates key mismatch) -> garbage -> rejected
    {
        std::vector<uint8_t> bad = cga;
        bad[4] ^= 0xFF; // nonce byte
        std::vector<uint8_t> dec;
        decryptAsset(bad, dec);
        GltfModel m;
        CHECK(!loadGltf("wrongnonce", dec, {}, m), "wrong-nonce asset rejected gracefully");
    }
    // 4. malformed GLBs: truncated, bad JSON chunk, pure garbage, empty
    {
        GltfModel m;
        std::vector<uint8_t> trunc(orig.begin(), orig.begin() + 40);
        CHECK(!loadGltf("trunc", trunc, {}, m), "truncated GLB rejected");
        std::vector<uint8_t> garbage(4096, 0xAB);
        CHECK(!loadGltf("garbage", garbage, {}, m), "garbage bytes rejected");
        CHECK(!loadGltf("empty", {}, {}, m), "empty input rejected");
        std::vector<uint8_t> badjson = orig;
        // corrupt the JSON chunk text (bytes after 20-byte header)
        for (size_t i = 20; i < badjson.size() && i < 120; i++) badjson[i] = '#';
        CHECK(!loadGltf("badjson", badjson, {}, m), "bad-JSON GLB rejected (no exception escape)");
        std::vector<uint8_t> huge(65u * 1024 * 1024, 0);
        CHECK(!loadGltf("huge", huge, {}, m), "oversized input rejected by size cap");
    }
    // 5. flat world memory bounds: 8x8 chunks, mesh float ceiling
    {
        VoxelWorld vw;
        vw.setOrigin(-64.0f, -64.0f); // same origin Engine uses for the flat world
        vw.generateFlat(8, 8);
        std::vector<float> mesh;
        vw.buildMesh(mesh);
        // 128x128 top faces + edges + trees/flowers: generous ceiling 4M floats
        CHECK(!mesh.empty() && mesh.size() < 4000000, "flat mesh size within bound");
        CHECK(mesh.size() % 18 == 0, "flat mesh vertex stride aligned (18 floats/vert)");
        CHECK(vw.groundHeightAt(0, 0) == 4.0f, "flat spawn ground height 4");
    }
    // 6. voxel edit across chunk border: place at x=15 and x=16 (border),
    //    remesh must include faces for both (chunk-edge remesh correctness)
    {
        VoxelWorld vw;
        vw.generateEmpty(2, 1);
        vw.set(15, 5, 8, BLK_STONE);
        vw.set(16, 5, 8, BLK_STONE);
        CHECK(vw.get(15, 5, 8) == BLK_STONE && vw.get(16, 5, 8) == BLK_STONE, "border blocks stored");
        std::vector<float> mesh;
        vw.buildMesh(mesh);
        // two adjacent cubes: shared face culled -> 10 faces * 6 verts * 18 floats
        CHECK(mesh.size() == 10u * 6u * 18u, "border remesh: shared face culled, 10 faces");
        vw.set(16, 5, 8, BLK_AIR);
        mesh.clear();
        vw.buildMesh(mesh);
        CHECK(mesh.size() == 6u * 6u * 18u, "border remesh after dig: single cube 6 faces");
    }
    // 7. out-of-range voxel access never crashes
    {
        VoxelWorld vw;
        vw.generateFlat(8, 8);
        CHECK(vw.get(-1000, 5, -1000) == BLK_AIR, "far negative get -> air");
        CHECK(vw.get(100000, 5, 100000) == BLK_AIR, "far positive get -> air");
        vw.set(5, -1, 5, BLK_STONE);
        vw.set(5, 1000, 5, BLK_STONE);
        CHECK(vw.get(5, 0, 5) == BLK_BEDROCK, "out-of-range set ignored, world intact");
    }
    std::printf("\n%d/%d passed\n", total - fails, total);
    return fails ? 1 : 0;
}
