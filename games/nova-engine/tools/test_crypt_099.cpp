// CGTE 0.9.9 host tests: asset encryption (ChaCha20 CGA1 container).
// Verifies: python-produced .cga decrypts in C++ to the original bytes;
// C++ encrypt->decrypt round trip; corrupt/wrong-key data fails gracefully
// (glTF parse rejects it, no crash).
// Build: g++ -std=c++17 -I app/src/main/cpp -I app/src/main/cpp/third_party tools/test_crypt_099.cpp app/src/main/cpp/engine/GltfLoader.cpp -o /tmp/test_crypt_099
#include "engine/AssetCrypt.h"
#include "engine/GltfLoader.h"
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
    // 1. python-produced .cga (shipped in APK) decrypts to original GLB
    auto cga = readFile("app/src/main/assets/models/cgte_rifle.glb.cga");
    auto orig = readFile("assets_src/models/cgte_rifle.glb");
    CHECK(!cga.empty() && !orig.empty(), "shipped .cga + original readable");
    CHECK(cga.size() > 16 && cga[0] == 'C' && cga[1] == 'G' && cga[2] == 'A' && cga[3] == '1', "CGA1 magic present");
    std::vector<uint8_t> dec;
    CHECK(decryptAsset(cga, dec), "decryptAsset accepts shipped file");
    CHECK(dec == orig, "decrypted bytes identical to original GLB (python<->C++ keystream match)");
    // and the decrypted model parses
    GltfModel m;
    CHECK(loadGltf("cgte_rifle", dec, {}, m) && m.triCount > 0, "decrypted GLB parses via glTF loader");

    // 2. C++ round trip: encrypt with key+nonce, decrypt via container
    uint8_t key[32]; assetKey(key);
    std::vector<uint8_t> plain = orig;
    std::vector<uint8_t> enc = {'C', 'G', 'A', '1'};
    uint8_t nonce[12] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
    enc.insert(enc.end(), nonce, nonce + 12);
    std::vector<uint8_t> body = plain;
    chacha20Xor(key, nonce, body.data(), body.size());
    enc.insert(enc.end(), body.begin(), body.end());
    std::vector<uint8_t> back;
    CHECK(decryptAsset(enc, back) && back == plain, "C++ encrypt->decrypt round trip byte-identical");
    CHECK(enc != plain, "ciphertext differs from plaintext");

    // 3. corrupt / wrong-key fails gracefully
    std::vector<uint8_t> corrupt = cga;
    for (int i = 40; i < 80 && i < (int)corrupt.size(); i++) corrupt[i] ^= 0xFF; // smash JSON region
    std::vector<uint8_t> bad;
    bool decOk = decryptAsset(corrupt, bad); // stream cipher always "decrypts"...
    GltfModel m2;
    CHECK(!loadGltf("corrupt", bad, {}, m2), "corrupted asset rejected by glTF parser (fallback, no crash)");
    (void)decOk;
    std::vector<uint8_t> tiny = {'C', 'G'};
    CHECK(!decryptAsset(tiny, bad), "truncated container rejected");
    std::vector<uint8_t> notCga = orig;
    CHECK(!decryptAsset(notCga, bad), "plain GLB not mistaken for CGA1");

    // 4. all shipped .cga decrypt + parse
    for (const char* g : {"gun_ak", "gun_mp5", "gun_pistol", "gun_sniper"}) {
        auto c = readFile(std::string("app/src/main/assets/models/") + g + ".glb.cga");
        auto o = readFile(std::string("assets_src/models/") + g + ".glb");
        std::vector<uint8_t> d;
        CHECK(decryptAsset(c, d) && d == o, (std::string(g) + " shipped .cga decrypts to original").c_str());
    }

    std::printf("%s: %d/%d passed\n", fails ? "FAILURES" : "ALL PASS", total - fails, total);
    return fails ? 1 : 0;
}
