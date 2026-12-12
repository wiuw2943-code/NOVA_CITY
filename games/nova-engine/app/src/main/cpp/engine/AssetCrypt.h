#pragma once
// CGTE 0.9.9 asset protection: shipped model/texture assets inside the APK
// are encrypted with ChaCha20 (RFC 8439 algorithm, implemented here from the
// spec — original code) so casually unzipping the APK does not yield usable
// models. HONEST LIMIT: this is obfuscation-grade protection, NOT unbreakable
// DRM — anyone with the APK and reverse-engineering skill can recover the key
// from the native library. It stops casual extraction only.
//
// File format: "CGA1" magic (4) + nonce (12) + ChaCha20 ciphertext.
// The key is assembled at runtime from split/obfuscated constants below
// (never stored as a plain string in Java or assets). Decryption happens in
// memory only; no plaintext is written to storage. User saves are NOT
// encrypted (they must stay user-readable/exportable).
#include <cstdint>
#include <cstring>
#include <vector>
namespace nova {

inline void assetKey(uint8_t key[32]) {
    // Key material split into two halves, XOR-folded with a per-byte mask.
    static const uint8_t a[16] = {0x3A,0x91,0x0C,0xF7,0x55,0xB2,0x6D,0xE8,0x14,0xA9,0x7C,0x02,0xD5,0x48,0x9E,0x61};
    static const uint8_t b[16] = {0xC4,0x27,0x8F,0x19,0xAE,0x70,0xD3,0x5B,0x96,0x04,0xF1,0x6A,0x2D,0xB8,0x53,0x7E};
    static const uint8_t m[32] = {0xA5,0x3C,0x71,0x09,0xE2,0x84,0x1D,0xF6,0x4B,0x97,0x20,0xD8,0x63,0xAC,0x15,0xE9,
                                  0x58,0xB0,0x2E,0x76,0xC1,0x8D,0x34,0xFA,0x6F,0x17,0x9A,0xE4,0x51,0xB6,0x0B,0x83};
    for (int i = 0; i < 16; i++) key[i] = a[i] ^ m[i];
    for (int i = 0; i < 16; i++) key[16 + i] = b[i] ^ m[16 + i] ^ a[i];
}

inline uint32_t rotl32(uint32_t v, int n) { return (v << n) | (v >> (32 - n)); }
inline void chachaBlock(const uint32_t st[16], uint8_t out[64]) {
    uint32_t x[16]; std::memcpy(x, st, sizeof(x));
    auto qr = [&](int a, int b, int c, int d) {
        x[a] += x[b]; x[d] ^= x[a]; x[d] = rotl32(x[d], 16);
        x[c] += x[d]; x[b] ^= x[c]; x[b] = rotl32(x[b], 12);
        x[a] += x[b]; x[d] ^= x[a]; x[d] = rotl32(x[d], 8);
        x[c] += x[d]; x[b] ^= x[c]; x[b] = rotl32(x[b], 7);
    };
    for (int i = 0; i < 10; i++) {
        qr(0,4,8,12); qr(1,5,9,13); qr(2,6,10,14); qr(3,7,11,15);
        qr(0,5,10,15); qr(1,6,11,12); qr(2,7,8,13); qr(3,4,9,14);
    }
    for (int i = 0; i < 16; i++) {
        uint32_t v = x[i] + st[i];
        out[i*4] = v & 0xFF; out[i*4+1] = (v >> 8) & 0xFF; out[i*4+2] = (v >> 16) & 0xFF; out[i*4+3] = (v >> 24) & 0xFF;
    }
}
// ChaCha20 stream XOR (encrypt == decrypt). counter starts at 0.
inline void chacha20Xor(const uint8_t key[32], const uint8_t nonce[12], uint8_t* data, size_t len) {
    uint32_t st[16];
    st[0] = 0x61707865; st[1] = 0x3320646e; st[2] = 0x79622d32; st[3] = 0x6b206574; // "expand 32-byte k"
    for (int i = 0; i < 8; i++) st[4 + i] = key[i*4] | (key[i*4+1] << 8) | (key[i*4+2] << 16) | ((uint32_t)key[i*4+3] << 24);
    st[12] = 0;
    for (int i = 0; i < 3; i++) st[13 + i] = nonce[i*4] | (nonce[i*4+1] << 8) | (nonce[i*4+2] << 16) | ((uint32_t)nonce[i*4+3] << 24);
    uint8_t ks[64]; size_t off = 0;
    while (off < len) {
        chachaBlock(st, ks); st[12]++;
        size_t n = len - off < 64 ? len - off : 64;
        for (size_t i = 0; i < n; i++) data[off + i] ^= ks[i];
        off += n;
    }
}
// If `in` carries the CGA1 header, decrypt into `out` and return true.
// Plain (unencrypted) input returns false and leaves out untouched.
inline bool decryptAsset(const std::vector<uint8_t>& in, std::vector<uint8_t>& out) {
    if (in.size() < 16 || in[0] != 'C' || in[1] != 'G' || in[2] != 'A' || in[3] != '1') return false;
    uint8_t key[32]; assetKey(key);
    out.assign(in.begin() + 16, in.end());
    chacha20Xor(key, in.data() + 4, out.data(), out.size());
    return true;
}
} // namespace nova
