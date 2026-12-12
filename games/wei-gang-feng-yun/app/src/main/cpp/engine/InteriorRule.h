#pragma once
// HK city slice 3 (2026-12-05): first-floor interior module pure logic.
// Ground floor stays the existing shop (counter/shelves in building());
// the added module is ONE residential floor above it (Kirin 985 budget:
// far = facade only, near = ground + 1 floor, landmarks hand-built).
// House types: 0 = subdivided flat （劏房， many small partitions),
//              1 = normal two-room flat （居屋）.
// Portal/occlusion is APPROXIMATED (see roomVisible): static boxes are
// baked into Renderer batches once, so true per-room portal culling
// would need a batch split (coordinator follow-up). What is enforced
// here: generation-time distance cap (only detailed-district buildings
// with doors get interiors) + a room-visibility predicate (distance +
// door state) ready for a future dynamic pass. This header does NOT
// claim full occlusion culling.
// Pure logic, no GL/Android deps -> host-testable (tools/test_interior.cpp).
#include <cstdint>
#include <cmath>
namespace nova {

// Interior detail is only generated/shown within this range (m).
inline constexpr float INTERIOR_LOAD_DIST = 90.0f;
// First-floor slab height (m) and stair rise (matches footbridge 0.32m steps).
inline constexpr float INTERIOR_FLOOR_Y = 3.2f;
inline constexpr float INTERIOR_STAIR_RISE = 0.32f;

// Deterministic position hash (same spirit as building() style hash
// abs(int(x*3+z*7))%8, mixed better so neighbouring houses differ).
inline uint32_t interiorPosHash(float x, float z) {
    int ix = (int)std::floor(x), iz = (int)std::floor(z);
    uint32_t h = (uint32_t)(ix * 374761393 + iz * 668265263);
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

// House type by position + facade style (6=tong-lau, 7=public housing).
// Tong-lau skews subdivided; public housing is always normal flats.
inline int interiorHouseType(float x, float z, int style) {
    uint32_t h = interiorPosHash(x, z);
    if (style == 7) return 1;                 // public housing: normal
    if (style == 6) return (h % 3 == 0) ? 1 : 0; // tong-lau: mostly subdivided
    return (int)(h % 2);
}

// Room count per type (partitions the builder creates).
inline int interiorRoomCount(int houseType) { return houseType == 0 ? 4 : 3; }

// Stair steps to reach the first floor (10 x 0.32 = 3.2m).
inline int interiorStairSteps() {
    return (int)std::ceil(INTERIOR_FLOOR_Y / INTERIOR_STAIR_RISE - 1e-4f);
}

// Distance cap: interior detail beyond this is facade-only.
inline bool interiorShouldLoad(float dist) { return dist <= INTERIOR_LOAD_DIST; }

// Room visibility approximation (distance + door state + inside test).
//  - player inside the building: its rooms are visible
//  - beyond INTERIOR_LOAD_DIST: never
//  - door open (>0.25): visible through the doorway
//  - door closed: only a close-range glimpse (<12m, doorway gap)
// True portal occlusion (wall-behind-wall culling) is NOT done here.
inline bool interiorRoomVisible(float dist, bool playerInside, float doorOpen01) {
    if (playerInside) return true;
    if (!interiorShouldLoad(dist)) return false;
    if (doorOpen01 > 0.25f) return true;
    return dist < 12.0f;
}

// Rough static-box budget per interior (slab + stairs + partitions +
// furniture). Used as a build-time guard so interiors stay cheap.
inline int interiorBoxBudget(int houseType) {
    int base = 2 + interiorStairSteps();      // slab pieces + stair treads
    return base + (houseType == 0 ? 14 : 9);  // partitions + furniture
}

} // namespace nova
