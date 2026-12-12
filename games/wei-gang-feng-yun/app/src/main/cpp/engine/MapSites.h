#pragma once
#include <cmath>
#include <cstring>
// Map round (2026-12-05): canonical story/gameplay site table for the HK map.
// Pure logic, header-only, host-testable (tools/test_map_sites.cpp).
// Coordinates must match World::buildHongKong() placements; the host test
// cross-checks every site against the NavGraph road network (reachable,
// near a road node) so the story round can rely on these points.
// Coordinate system: meters, origin at harbour centre, X east, Z south.
// World 3000 (X -1500..1500) x 3200 (Z -1600..1600), bridge along X=0.
namespace nova {

enum class SiteKind : int {
    Spawn = 0, GunShop, Police, Hospital, School, Pier,
    Estate, Sports, Lake, Peak, Port, Marina, Safehouse, Garage,
    Airport, // map-completion round slice 1 (appended; existing values unchanged)
    Highway, // map-completion round slice 2: ring highway interchange
    Tunnel,  // map-completion round slice 3: road tunnel through new hill
    Escalator, // map-completion round slice 4: Mid-Levels escalator (Peak)
    Mall,      // map-completion round slice 5: shopping mall (island east)
    University // map-completion round slice 6: university campus (Kowloon east)
};

struct MapSite {
    const char* id;
    const char* name;   // Traditional Chinese display name
    float x, z;
    SiteKind kind;
    bool interior;      // enterable building (building() with door)
};

inline const MapSite* mapSites(int& count) {
    static const MapSite kSites[] = {
        // id, name, x, z, kind, interior
        {"spawn",        "出生點·維港大橋",     0.0f,   -42.0f, SiteKind::Spawn,     false},
        {"landing",      "上岸點·碧湖西岸",   -285.0f, -1000.0f, SiteKind::Spawn,     false}, // story round: 1989 smuggler landing (west shore, land side of the lake)
        {"mainland",     "大陸岸邊·偷渡準備", -430.0f, -1450.0f, SiteKind::Spawn,     false}, // story round: mainland-side start (north edge, off X=-400 road)
        {"snakehead",    "蛇頭接頭點",        -370.0f, -1380.0f, SiteKind::Safehouse, false}, // story round: smuggler contact point
        {"boat",         "上船點·北岸",       -460.0f, -1520.0f, SiteKind::Pier,      false}, // story round: boarding point (crossing = teleport to landing)
        {"gunshop_mk",   "槍店·旺角",           0.0f,  -860.0f, SiteKind::GunShop,   true},
        {"gunshop_ct",   "槍店·中環",         230.0f,   640.0f, SiteKind::GunShop,   true},
        {"police_tst",   "警局·尖沙咀",       120.0f,  -600.0f, SiteKind::Police,    true},
        {"police_wc",    "警局·灣仔",         540.0f,   640.0f, SiteKind::Police,    true},
        {"hospital_ke",  "醫院·九龍東",      1240.0f, -1020.0f, SiteKind::Hospital,  true},
        {"school_ke",    "學校·九龍東",      1240.0f,  -880.0f, SiteKind::School,    true},
        {"pier_tst",     "渡輪碼頭·尖沙咀",  -300.0f,  -478.0f, SiteKind::Pier,      false},
        {"pier_central", "渡輪碼頭·中環",    -300.0f,   478.0f, SiteKind::Pier,      false},
        {"estate_ke",    "公屋屋邨·九龍東",   950.0f, -1020.0f, SiteKind::Estate,    true},
        {"sports",       "體育中心",         -450.0f,   960.0f, SiteKind::Sports,    false},
        {"lake_bihu",    "碧湖",             -150.0f, -1000.0f, SiteKind::Lake,      false},
        {"peak",         "太平山頂觀景台",    150.0f,  1000.0f, SiteKind::Peak,      false},
        {"port_sw",      "貨櫃碼頭·西南",   -1150.0f,  1220.0f, SiteKind::Port,      true},
        {"marina_s",     "遊艇碼頭·南海岸",  -200.0f,  1590.0f, SiteKind::Marina,    false},
        {"safehouse",    "安全屋·尖沙咀",    -160.0f,  -620.0f, SiteKind::Safehouse, true},
        {"garage_ssp",   "車庫·深水埗",      -600.0f,  -860.0f, SiteKind::Garage,    true},
        {"airport",      "國際機場·東南海邊", 1060.0f,  1245.0f, SiteKind::Airport,   true}, // map-completion slice 1: terminal centre, island SE reclamation (总体规划 §三.9); access spur X=1100 off Z=1150 road
        {"interchange",  "環城高速立交·南海岸", 300.0f,  1450.0f, SiteKind::Highway,   false}, // map-completion slice 2: Z=1450 ring x X=300 NS, elevated deck over the junction
        {"tunnel",       "穿山隧道·港島東",  1200.0f,   750.0f, SiteKind::Tunnel,    false}, // map-completion slice 3: X=1200 road through new hill, channel 12m wide x 5m high
        {"escalator",    "半山扶手電梯·太平山", 140.0f,  1157.0f, SiteKind::Escalator, false}, // map-completion slice 4: stepped escalator Z 1234->1080 rising 27m, joins Peak stairs at top
        {"mall",         "購物中心·港島東",  1285.0f,  1090.0f, SiteKind::Mall,      true}, // map-completion slice 5: 90x60 mall, ground shop units + slice-3 upper floor; door faces Z=1150 road
        {"university",   "大學·九龍東",      620.0f, -1090.0f, SiteKind::University, true}, // map-completion slice 6: teaching block centre; campus gate faces Z=-1000 estate road
    };
    count = (int)(sizeof(kSites) / sizeof(kSites[0]));
    return kSites;
}

inline const MapSite* siteById(const char* id) {
    int n = 0; const MapSite* s = mapSites(n);
    for (int i = 0; i < n; i++) if (std::strcmp(s[i].id, id) == 0) return &s[i];
    return nullptr;
}

inline bool siteInWorldBounds(const MapSite& s) {
    return s.x >= -1500.0f && s.x <= 1500.0f && s.z >= -1600.0f && s.z <= 1700.0f;
}

inline const MapSite* nearestSite(float x, float z, SiteKind kind) {
    int n = 0; const MapSite* s = mapSites(n);
    const MapSite* best = nullptr; float bd = 1e30f;
    for (int i = 0; i < n; i++) {
        if (s[i].kind != kind) continue;
        float dx = s[i].x - x, dz = s[i].z - z, d = dx * dx + dz * dz;
        if (d < bd) { bd = d; best = &s[i]; }
    }
    return best;
}

// Shopkeeper stand point inside a gun shop: behind the counter that
// World::building() places at z - d/2 + 1.3 (d=10 for both gun shops),
// i.e. 4.2m north of the building centre, door side is +Z.
inline void gunShopKeeperPos(const MapSite& s, float& kx, float& kz) {
    kx = s.x; kz = s.z - 4.2f;
}

// Harbour band test: story sites must not sit in open water except the
// bridge spawn and the two ferry pier decks (x=-300, |z|=478 < 500).
inline bool siteInHarbourBand(const MapSite& s) {
    return s.z > -500.0f && s.z < 500.0f;
}

} // namespace nova
