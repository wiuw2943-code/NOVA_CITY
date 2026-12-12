#pragma once
// CGTE engine module: seeded value noise + fractal Brownian motion (own
// implementation, no third-party code). Deterministic per seed: the same
// seed + coordinates always produce the same value, on any device, so
// procedural terrain is reproducible and host-testable (test_096).
#include <cstdint>
#include <cmath>
namespace nova {
inline uint32_t noiseHash(uint32_t seed, int32_t x, int32_t y) {
    uint32_t h = seed ^ (uint32_t)(x * 0x27d4eb2d) ^ (uint32_t)(y * 0x165667b1);
    h ^= h >> 15; h *= 0x85ebca6b; h ^= h >> 13; h *= 0xc2b2ae35; h ^= h >> 16;
    return h;
}
// Smooth value noise in [0,1): bilinear interpolation of hashed lattice
// points with smoothstep easing.
inline float valueNoise(uint32_t seed, float x, float y) {
    int32_t ix = (int32_t)std::floor(x), iy = (int32_t)std::floor(y);
    float fx = x - ix, fy = y - iy;
    float sx = fx * fx * (3 - 2 * fx), sy = fy * fy * (3 - 2 * fy);
    auto lat = [&](int32_t a, int32_t b) { return (noiseHash(seed, a, b) >> 8) * (1.0f / 16777216.0f); };
    float v00 = lat(ix, iy), v10 = lat(ix + 1, iy), v01 = lat(ix, iy + 1), v11 = lat(ix + 1, iy + 1);
    return (v00 * (1 - sx) + v10 * sx) * (1 - sy) + (v01 * (1 - sx) + v11 * sx) * sy;
}
// Fractal sum of octaves, output roughly [0,1).
inline float fbmNoise(uint32_t seed, float x, float y, int octaves = 4, float lacunarity = 2.0f, float gain = 0.5f) {
    float amp = 1.0f, freq = 1.0f, sum = 0.0f, norm = 0.0f;
    for (int i = 0; i < octaves; i++) {
        sum += amp * valueNoise(seed + (uint32_t)(i * 1013904223u), x * freq, y * freq);
        norm += amp; amp *= gain; freq *= lacunarity;
    }
    return norm > 0 ? sum / norm : 0.0f;
}
} // namespace nova
