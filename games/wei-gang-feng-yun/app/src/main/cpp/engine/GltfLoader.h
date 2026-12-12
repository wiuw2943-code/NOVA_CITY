#pragma once
// CGTE 0.9.9: glTF 2.0 model loading.
// Parsing uses tinygltf v2.9.7 (MIT, vendored in ../third_party/, see
// LICENSE_tinygltf) with its bundled nlohmann json.hpp (MIT); texture decoding
// uses stb_image v2.34 (public domain / MIT dual, vendored, see LICENSE_stb).
// The engine-side conversion below (meshes/nodes/materials -> renderer batch
// format, AABB collision, graceful failure) is original CGTE code.
//
// Supported:
//  - .glb binary container (JSON + BIN chunks) and .gltf JSON with external
//    .bin buffers / external images, plus data-URI (base64) buffers/images.
//  - Meshes: POSITION, NORMAL, TEXCOORD_0, COLOR_0 (optional), indices
//    (UNSIGNED_BYTE/SHORT/INT), non-indexed primitives, multiple primitives,
//    interleaved bufferViews (byteStride), normalized integer attributes.
//  - Node hierarchy: TRS (quaternion rotation) or matrix, default scene.
//  - Materials: pbrMetallicRoughness (baseColorFactor, metallicFactor,
//    roughnessFactor, baseColorTexture), emissiveFactor, doubleSided.
//  - Images: embedded (bufferView) or external; PNG and JPEG decoded via
//    stb_image (tinygltf's default image loader) into RGBA8.
//  - Model AABB computed in model space (fed into the engine AABB collision).
// Not supported (documented limitations, loaded as static pose / ignored):
//  - Skinning, animations, morph targets, sparse accessors, Draco, KTX2.
// Robustness: every offset/count is bounds-checked; malformed files set
// GltfModel::error and return false instead of crashing.
#include "Math.h"
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>
namespace nova {

struct GltfMaterial {
    std::string name;
    float baseColor[4]{1, 1, 1, 1};
    float metallic{0}, roughness{1};
    int baseTex{-1}; // index into GltfModel::images, -1 = none
    float emissive[3]{0, 0, 0};
    bool doubleSided{false};
};

struct GltfImage {
    std::string name;
    std::string mime;                 // e.g. image/png, image/jpeg
    std::vector<uint8_t> data;        // encoded bytes as stored in the file
    int w{0}, h{0};
    std::vector<uint8_t> rgba;        // decoded RGBA8 (PNG only), w*h*4
    bool decoded{false};
};

struct GltfPrim {
    std::vector<float> pos;   // xyz per vertex (model space, node transform baked)
    std::vector<float> norm;  // xyz per vertex (may be empty -> flat computed)
    std::vector<float> uv;    // uv per vertex (may be empty -> zeros)
    std::vector<float> col;   // rgba per vertex (may be empty -> material color)
    std::vector<uint32_t> idx;
    int material{-1};
};

struct GltfModel {
    std::string name;
    std::vector<GltfPrim> prims;
    std::vector<GltfMaterial> mats;
    std::vector<GltfImage> images;
    AABB aabb{{0, 0, 0}, {0, 0, 0}};
    bool ok{false};
    std::string error;
    int vertCount{0}, triCount{0};
    bool hasSkinOrAnim{false}; // informational: loaded as static pose
};

struct GltfInstance {
    std::string model; // registry key
    Vec3 pos{0, 0, 0};
    float yaw{0};
    float scale{1};
    AABB worldAabb{{0, 0, 0}, {0, 0, 0}};
};

// Registry of loaded models + placed instances. Engine owns one; Renderer
// reads it through RenderState and uploads GPU buffers per instance.
struct GltfScene {
    std::unordered_map<std::string, GltfModel> models;
    std::vector<GltfInstance> instances;
    int version{0}; // bumped on any change; Renderer rebuilds when it differs
};

// Parse a glTF asset. `main` is the .glb or .gltf bytes; `aux` maps external
// file names (as referenced by uri, matched by basename) to their bytes.
// Returns true and fills `out` on success; on failure returns false and sets
// out.error (never throws, never crashes on malformed input).
bool loadGltf(const std::string& name, const std::vector<uint8_t>& main,
              const std::unordered_map<std::string, std::vector<uint8_t>>& aux,
              GltfModel& out);

// Decode an encoded image (PNG/JPEG/...) via stb_image into RGBA8.
// Returns false on unsupported/corrupt data.
bool decodeImageBytes(const std::vector<uint8_t>& bytes, int& w, int& h, std::vector<uint8_t>& rgba);

// World-space AABB of an instance (yaw rotation + uniform scale applied).
AABB gltfInstanceAabb(const GltfModel& m, const GltfInstance& inst);

} // namespace nova
