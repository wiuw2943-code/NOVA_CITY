#include "Voxel.h"
#include <cmath>
namespace nova {
static inline int divFloor(int a, int b) { int q = a / b; if ((a % b != 0) && ((a < 0) != (b < 0))) q--; return q; }
void VoxelWorld::generate() {
    chunks_.clear();
    for (int cz = -RAD; cz <= RAD; cz++) for (int cx = -RAD; cx <= RAD; cx++) chunks_[key(cx, cz)] = Chunk{};
    int W = (2 * RAD + 1) * CX;
    for (int bz = 0; bz < W; bz++) for (int bx = 0; bx < W; bx++) {
        // gentle hill in one corner, flat elsewhere
        float dx = (bx - W * 0.75f) / 14.0f, dz = (bz - W * 0.7f) / 14.0f;
        int hill = (int)std::max(0.0f, 5.0f * (1.0f - (dx * dx + dz * dz)));
        int top = 4 + hill;
        for (int y = 0; y < top; y++) set(bx, y, bz, y == top - 1 ? BLK_GRASS : (y >= top - 3 ? BLK_DIRT : BLK_STONE));
    }
    // a few blocky trees (trunk + leaf cube), deterministic positions
    const int trees[4][2] = {{18, 20}, {30, 44}, {52, 26}, {64, 58}};
    for (auto& t : trees) {
        int bx = t[0], bz = t[1]; if (bx >= W || bz >= W) continue;
        int gy = 4; while (get(bx, gy, bz) != BLK_AIR && gy < CY - 6) gy++;
        for (int y = gy; y < gy + 3; y++) set(bx, y, bz, BLK_WOOD);
        for (int y = gy + 3; y <= gy + 4; y++)
            for (int x = bx - 1; x <= bx + 1; x++) for (int z = bz - 1; z <= bz + 1; z++)
                if (get(x, y, z) == BLK_AIR) set(x, y, z, BLK_LEAVES);
        set(bx, gy + 5, bz, BLK_LEAVES);
    }
    generated_ = true; version_++;
}
uint8_t VoxelWorld::get(int bx, int by, int bz) const {
    if (by < 0 || by >= CY) return BLK_AIR;
    int cx = divFloor(bx, CX), cz = divFloor(bz, CZ);
    auto it = chunks_.find(key(cx, cz)); if (it == chunks_.end()) return BLK_AIR;
    int lx = bx - cx * CX, lz = bz - cz * CZ;
    return it->second.b[(by * CZ + lz) * CX + lx];
}
void VoxelWorld::generateEmpty(int chunksX, int chunksZ) {
    chunks_.clear();
    for (int cz = 0; cz < chunksZ; cz++) for (int cx = 0; cx < chunksX; cx++) chunks_[key(cx, cz)] = Chunk{};
    generated_ = true; version_++;
}
void VoxelWorld::generateFlat(int chunksX, int chunksZ) {
    chunks_.clear();
    for (int cz = 0; cz < chunksZ; cz++) for (int cx = 0; cx < chunksX; cx++) chunks_[key(cx, cz)] = Chunk{};
    int W = chunksX * CX, D = chunksZ * CZ;
    // deterministic hash for ore scatter (same world every load)
    auto hash = [](int x, int z, int salt) {
        uint32_t h = (uint32_t)(x * 374761393 + z * 668265263 + salt * 974634211);
        h = (h ^ (h >> 13)) * 1274126177u; return (h ^ (h >> 16)) % 10000;
    };
    for (int bz = 0; bz < D; bz++) for (int bx = 0; bx < W; bx++) {
        set(bx, 0, bz, BLK_BEDROCK);
        uint8_t stone = BLK_STONE; // ore layer (y=1)
        int r = hash(bx, bz, 7);
        if (r < 15) stone = BLK_DIAMOND_ORE;        // 0.15%
        else if (r < 45) stone = BLK_GOLD_ORE;      // 0.30%
        else if (r < 145) stone = BLK_IRON_ORE;     // 1.0%
        else if (r < 345) stone = BLK_COAL_ORE;     // 2.0%
        else if (r < 545) stone = BLK_GRAVEL;       // 2.0%
        set(bx, 1, bz, stone);
        set(bx, 2, bz, BLK_DIRT);
        set(bx, 3, bz, BLK_GRASS);
    }
    // two small ponds (water replaces grass, dirt floor stays)
    const int ponds[2][3] = {{30, 90, 5}, {95, 35, 4}};
    for (auto& pd : ponds)
        for (int dz = -pd[2]; dz <= pd[2]; dz++) for (int dx = -pd[2]; dx <= pd[2]; dx++)
            if (dx * dx + dz * dz <= pd[2] * pd[2]) set(pd[0] + dx, 3, pd[1] + dz, BLK_WATER);
    // a few voxel trees (trunk + leaf cube) away from spawn centre (64,64)
    const int trees[6][2] = {{20, 25}, {105, 20}, {25, 105}, {100, 100}, {50, 15}, {110, 70}};
    for (auto& t : trees) {
        int bx = t[0], bz = t[1]; if (bx >= W - 2 || bz >= D - 2) continue;
        for (int y = 4; y < 7; y++) set(bx, y, bz, BLK_WOOD);
        for (int y = 7; y <= 8; y++)
            for (int x = bx - 1; x <= bx + 1; x++) for (int z = bz - 1; z <= bz + 1; z++)
                if (get(x, y, z) == BLK_AIR) set(x, y, z, BLK_LEAVES);
        set(bx, 9, bz, BLK_LEAVES);
    }
    // flower tufts scattered on grass
    for (int bz = 2; bz < D - 2; bz++) for (int bx = 2; bx < W - 2; bx++)
        if (hash(bx, bz, 99) < 120 && get(bx, 3, bz) == BLK_GRASS) set(bx, 4, bz, BLK_FLOWER);
    generated_ = true; version_++;
}
void VoxelWorld::set(int bx, int by, int bz, uint8_t t) {
    if (by < 0 || by >= CY) return;
    int cx = divFloor(bx, CX), cz = divFloor(bz, CZ);
    // 0.9.8 chunk-boundary fix: create the chunk on demand instead of
    // silently dropping edits that land outside pre-generated chunks
    // (placing across a chunk border used to vanish).
    auto it = chunks_.find(key(cx, cz));
    if (it == chunks_.end()) { if (t == BLK_AIR) return; it = chunks_.emplace(key(cx, cz), Chunk{}).first; }
    int lx = bx - cx * CX, lz = bz - cz * CZ;
    it->second.b[(by * CZ + lz) * CX + lx] = t;
    version_++;
}
float VoxelWorld::groundHeightAt(float wx, float wz) const {
    int bx = (int)std::floor(wx - ox_), bz = (int)std::floor(wz - oz_);
    for (int y = CY - 1; y >= 0; y--) if (blockSolid(get(bx, y, bz))) return (float)(y + 1); // 0.9.9: water/flowers are not ground
    return 0.0f;
}
VoxelHit VoxelWorld::raycast(Vec3 origin, Vec3 dir, float maxDist) const {
    VoxelHit h;
    // work in block space
    Vec3 o{origin.x - ox_, origin.y, origin.z - oz_};
    Vec3 d = dir.normalized(); if (d.length() < 0.01f) return h;
    int bx = (int)std::floor(o.x), by = (int)std::floor(o.y), bz = (int)std::floor(o.z);
    int sx = d.x > 0 ? 1 : -1, sy = d.y > 0 ? 1 : -1, sz = d.z > 0 ? 1 : -1;
    auto tDelta = [](float v) { return std::abs(v) > 1e-6f ? std::abs(1.0f / v) : 1e9f; };
    float tdx = tDelta(d.x), tdy = tDelta(d.y), tdz = tDelta(d.z);
    auto tMax = [&](float p, int b, float v, float td) {
        if (std::abs(v) < 1e-6f) return 1e9f;
        float frac = p - b; return (v > 0 ? (1.0f - frac) : frac) * td;
    };
    float tmx = tMax(o.x, bx, d.x, tdx), tmy = tMax(o.y, by, d.y, tdy), tmz = tMax(o.z, bz, d.z, tdz);
    float t = 0; int nx = 0, ny = 0, nz = 0;
    for (int i = 0; i < 256 && t <= maxDist; i++) {
        { uint8_t bt = get(bx, by, bz); if (bt != BLK_AIR && bt != BLK_WATER) { h.hit = true; h.bx = bx; h.by = by; h.bz = bz; h.nx = nx; h.ny = ny; h.nz = nz; h.dist = t; return h; } }
        if (tmx < tmy && tmx < tmz) { bx += sx; t = tmx; tmx += tdx; nx = -sx; ny = 0; nz = 0; }
        else if (tmy < tmz) { by += sy; t = tmy; tmy += tdy; ny = -sy; nx = 0; nz = 0; }
        else { bz += sz; t = tmz; tmz += tdz; nz = -sz; nx = 0; ny = 0; }
    }
    return h;
}
void VoxelWorld::blockColor(uint8_t t, int face, float out[3]) {
    float c[3] = {1, 1, 1};
    switch (t) {
        case BLK_GRASS: if (face == 0) { c[0]=0.35f;c[1]=0.65f;c[2]=0.28f; } else if (face == 2) { c[0]=0.45f;c[1]=0.32f;c[2]=0.2f; } else { c[0]=0.5f;c[1]=0.42f;c[2]=0.26f; } break;
        case BLK_DIRT: c[0]=0.45f;c[1]=0.32f;c[2]=0.2f; break;
        case BLK_STONE: c[0]=0.5f;c[1]=0.5f;c[2]=0.52f; break;
        case BLK_WOOD: c[0]=0.42f;c[1]=0.3f;c[2]=0.18f; break;
        case BLK_LEAVES: c[0]=0.25f;c[1]=0.5f;c[2]=0.2f; break;
        case BLK_SAND: c[0]=0.8f;c[1]=0.72f;c[2]=0.5f; break;
        case BLK_PLANK: c[0]=0.65f;c[1]=0.5f;c[2]=0.3f; break;
        case BLK_GLASS: c[0]=0.75f;c[1]=0.88f;c[2]=0.95f; break;
        case BLK_BRICK: c[0]=0.62f;c[1]=0.35f;c[2]=0.28f; break;
        case BLK_BEDROCK: c[0]=0.18f;c[1]=0.18f;c[2]=0.2f; break;
        case BLK_COBBLE: c[0]=0.45f;c[1]=0.45f;c[2]=0.47f; break;
        case BLK_GRAVEL: c[0]=0.55f;c[1]=0.5f;c[2]=0.46f; break;
        case BLK_SANDSTONE: c[0]=0.78f;c[1]=0.7f;c[2]=0.5f; break;
        case BLK_STONEBRICK: c[0]=0.5f;c[1]=0.5f;c[2]=0.53f; break;
        case BLK_WOOL: c[0]=0.92f;c[1]=0.92f;c[2]=0.9f; break;
        case BLK_WOOL_RED: c[0]=0.75f;c[1]=0.2f;c[2]=0.18f; break;
        case BLK_WOOL_BLUE: c[0]=0.2f;c[1]=0.35f;c[2]=0.75f; break;
        case BLK_WOOL_YELLOW: c[0]=0.9f;c[1]=0.78f;c[2]=0.2f; break;
        case BLK_WOOL_GREEN: c[0]=0.25f;c[1]=0.6f;c[2]=0.28f; break;
        case BLK_CONCRETE: c[0]=0.68f;c[1]=0.68f;c[2]=0.7f; break;
        case BLK_WATER: c[0]=0.2f;c[1]=0.45f;c[2]=0.85f; break;
        case BLK_TORCH: c[0]=1.0f;c[1]=0.8f;c[2]=0.35f; break;
        case BLK_LADDER: c[0]=0.6f;c[1]=0.45f;c[2]=0.25f; break;
        case BLK_FENCE: c[0]=0.55f;c[1]=0.42f;c[2]=0.26f; break;
        case BLK_DOOR: c[0]=0.5f;c[1]=0.36f;c[2]=0.2f; break;
        case BLK_COAL_ORE: c[0]=0.35f;c[1]=0.35f;c[2]=0.37f; break;
        case BLK_IRON_ORE: c[0]=0.6f;c[1]=0.48f;c[2]=0.4f; break;
        case BLK_GOLD_ORE: c[0]=0.75f;c[1]=0.62f;c[2]=0.25f; break;
        case BLK_DIAMOND_ORE: c[0]=0.45f;c[1]=0.8f;c[2]=0.85f; break;
        case BLK_TABLE: c[0]=0.62f;c[1]=0.48f;c[2]=0.3f; break;
        case BLK_FURNACE: c[0]=0.42f;c[1]=0.42f;c[2]=0.45f; break;
        case BLK_CHEST: c[0]=0.65f;c[1]=0.48f;c[2]=0.24f; break;
        case BLK_BED: c[0]=0.8f;c[1]=0.3f;c[2]=0.3f; break;
        case BLK_ENCHANT: c[0]=0.3f;c[1]=0.2f;c[2]=0.45f; break;
        case BLK_OBSIDIAN: c[0]=0.12f;c[1]=0.1f;c[2]=0.18f; break;
        case BLK_FLOWER: c[0]=0.9f;c[1]=0.4f;c[2]=0.55f; break;
        default: break;
    }
    out[0]=c[0]; out[1]=c[1]; out[2]=c[2];
}
void VoxelWorld::buildMesh(std::vector<float>& out) const {
    // face-culled: emit a quad only where the neighbour cell is air
    struct F { int d[3]; float n[3]; float v[4][3]; int face; };
    static const F faces[6] = {
        {{1,0,0}, {1,0,0}, {{1,0,1},{1,0,0},{1,1,0},{1,1,1}}, 1},
        {{-1,0,0},{-1,0,0},{{0,0,0},{0,0,1},{0,1,1},{0,1,0}}, 1},
        {{0,1,0}, {0,1,0}, {{0,1,1},{1,1,1},{1,1,0},{0,1,0}}, 0},
        {{0,-1,0},{0,-1,0},{{0,0,0},{1,0,0},{1,0,1},{0,0,1}}, 2},
        {{0,0,1}, {0,0,1}, {{0,0,1},{1,0,1},{1,1,1},{0,1,1}}, 1},
        {{0,0,-1},{0,0,-1},{{1,0,0},{0,0,0},{0,1,0},{1,1,0}}, 1},
    };
    static const int idx[6] = {0, 1, 2, 0, 2, 3};
    // 0.9.8: iterate actual chunks (arena world has chunks beyond the demo
    // RAD square; the old fixed 0..W loop missed them entirely).
    for (auto& kv : chunks_) {
      int cx = (int)(kv.first >> 32) - 32768, cz = (int)(uint32_t)kv.first - 32768;
      for (int by = 0; by < CY; by++) for (int lz = 0; lz < CZ; lz++) for (int lx = 0; lx < CX; lx++) {
        int bx = cx * CX + lx, bz = cz * CZ + lz;
        uint8_t t = get(bx, by, bz); if (t == BLK_AIR) continue;
        for (auto& f : faces) {
            { uint8_t nb = get(bx + f.d[0], by + f.d[1], bz + f.d[2]); if (nb == t) continue; if (blockSolid(nb)) continue; if (nb != BLK_AIR && blockSolid(t)) continue; } // 0.9.9 face culling vs non-solid
            float col[3]; blockColor(t, f.face, col);
            float shade = f.face == 0 ? 1.0f : (f.face == 2 ? 0.55f : 0.8f);
            for (int i = 0; i < 6; i++) {
                auto& v = f.v[idx[i]];
                out.push_back(ox_ + bx + v[0]); out.push_back(by + v[1]); out.push_back(oz_ + bz + v[2]);
                out.push_back(f.n[0]); out.push_back(f.n[1]); out.push_back(f.n[2]);
                out.push_back(0); out.push_back(0);
                out.push_back(col[0] * shade); out.push_back(col[1] * shade); out.push_back(col[2] * shade); out.push_back(1.0f);
                if (t == BLK_TORCH) { out.push_back(0.9f); out.push_back(0.9f); out.push_back(1.0f); out.push_back(0.75f); out.push_back(0.35f); } // torch glow
                else { out.push_back(0); out.push_back(0); out.push_back(0); out.push_back(0); out.push_back(0); }
                out.push_back(0);
            }
        }
      }
    }
}
} // namespace nova
