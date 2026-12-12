// Host test for MapSites (map round 2026-12-05)
// Build: g++ -std=c++17 -I app/src/main/cpp -I app/src/main/cpp/engine tools/test_map_sites.cpp -o /tmp/test_map_sites
#include "MapSites.h"
#include "NavGraph.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
using namespace nova;
static bool near(float a, float b, float eps = 0.5f) { return std::fabs(a - b) <= eps; }
int main() {
    int n = 0, count = 0;
    const MapSite* sites = mapSites(count);
    // 1) Table sanity: >=17 sites, unique ids, all inside world bounds
    { assert(count >= 17);
      std::set<std::string> ids;
      for (int i = 0; i < count; i++) {
          assert(ids.insert(sites[i].id).second);
          assert(siteInWorldBounds(sites[i]));
      } n++; }
    // 2) Lookup by id: this round's new sites exist, unknown id -> nullptr
    { assert(siteById("gunshop_ct") && siteById("police_wc"));
      assert(siteById("hospital_ke") && siteById("school_ke"));
      assert(siteById("port_sw") && siteById("marina_s"));
      assert(siteById("gunshop_mk") && siteById("police_tst"));
      assert(siteById("airport")); // map-completion slice 1: airport exists now
      assert(siteById("interchange")); // slice 2: ring interchange
      assert(siteById("tunnel")); // slice 3: tunnel
      assert(siteById("escalator")); // slice 4: escalator
      assert(siteById("mall")); // slice 5: mall
      assert(siteById("university")); n++; } // slice 6: university
    // 3) Nearest gun shop: Kowloon point -> Mong Kok, island point -> Central
    { const MapSite* a = nearestSite(0, -700, SiteKind::GunShop);
      assert(a && std::string(a->id) == "gunshop_mk");
      const MapSite* b = nearestSite(100, 600, SiteKind::GunShop);
      assert(b && std::string(b->id) == "gunshop_ct");
      const MapSite* c = nearestSite(500, -600, SiteKind::Police);
      assert(c && std::string(c->id) == "police_tst"); n++; }
    // 4) Keeper stand points sit behind the counter (z - 4.2), same x
    { float kx, kz;
      gunShopKeeperPos(*siteById("gunshop_mk"), kx, kz);
      assert(near(kx, 0) && near(kz, -864.2f));
      gunShopKeeperPos(*siteById("gunshop_ct"), kx, kz);
      assert(near(kx, 230) && near(kz, 635.8f)); n++; }
    // 5) Harbour band: only bridge spawn + ferry piers may sit in |z|<500
    { for (int i = 0; i < count; i++) {
          if (!siteInHarbourBand(sites[i])) continue;
          std::string id = sites[i].id;
          assert(id == "spawn" || id == "pier_tst" || id == "pier_central");
      } n++; }
    // 6) Interior flags: enterable sites marked, outdoor landmarks not
    { assert(siteById("gunshop_mk")->interior && siteById("gunshop_ct")->interior);
      assert(siteById("hospital_ke")->interior && siteById("school_ke")->interior);
      assert(siteById("port_sw")->interior);
      assert(siteById("airport")->interior); // slice 1: terminal enterable
      assert(!siteById("interchange")->interior); // slice 2: outdoor junction
      assert(!siteById("tunnel")->interior); // slice 3: drive-through, no door
      assert(!siteById("escalator")->interior); // slice 4: outdoor stepped ramp
      assert(siteById("mall")->interior); // slice 5: enterable mall
      assert(siteById("university")->interior); // slice 6: enterable teaching block
      assert(!siteById("peak")->interior && !siteById("lake_bihu")->interior); n++; }
    // 7) Every site is within 200m of a NavGraph road node (story round can
    //    route NPCs/vehicles to all of them)
    NavGraph hk = buildHongKongNavGraph();
    { for (int i = 0; i < count; i++) {
          int id = hk.nearestNode(sites[i].x, sites[i].z);
          const NavNode* nd = hk.node(id); assert(nd);
          float dx = nd->x - sites[i].x, dz = nd->z - sites[i].z;
          float d = std::sqrt(dx * dx + dz * dz);
          if (d > 200.0f) std::printf("site %s is %.0fm from nearest node\n", sites[i].id, d);
          assert(d <= 200.0f);
      } n++; }
    // 8) Cross-harbour gun-shop route exists and must use the X=0 bridge
    { const MapSite* a = siteById("gunshop_mk");
      const MapSite* b = siteById("gunshop_ct");
      auto p = hk.findPathXZ(a->x, a->z, b->x, b->z);
      assert(p.size() > 10);
      bool onBridge = false;
      for (int id : p) { const NavNode* nd = hk.node(id);
          if (std::fabs(nd->z) < 500 && near(nd->x, 0, 0.01f)) onBridge = true; }
      assert(onBridge); n++; }
    // 9) New districts reachable from spawn (hospital east, port SW, marina S)
    { const MapSite* sp = siteById("spawn");
      for (const char* id : {"hospital_ke", "school_ke", "port_sw", "marina_s", "estate_ke", "airport", "interchange", "tunnel", "escalator", "mall", "university"}) {
          const MapSite* t = siteById(id);
          assert(!hk.findPathXZ(sp->x, sp->z, t->x, t->z).empty());
      } n++; }
    // 10) Estate -> hospital is a short hop on the new Z=-1000 road (<600m)
    { const MapSite* a = siteById("estate_ke");
      const MapSite* b = siteById("hospital_ke");
      auto p = hk.findPathXZ(a->x, a->z, b->x, b->z);
      assert(!p.empty() && hk.pathLength(p) < 600.0f); n++; }
    // 11) Slice 1: airport (island SE) -> hospital (Kowloon E) crosses the
    //     harbour only via the X=0 bridge (new spur creates no shortcut)
    { const MapSite* a = siteById("airport");
      const MapSite* b = siteById("hospital_ke");
      auto p = hk.findPathXZ(a->x, a->z, b->x, b->z);
      assert(p.size() > 10);
      bool onBridge = false;
      for (int id : p) { const NavNode* nd = hk.node(id);
          if (std::fabs(nd->z) < 500) { assert(near(nd->x, 0, 0.01f)); onBridge = true; } }
      assert(onBridge); n++; }
    std::printf("test_map_sites: %d checks passed (nav graph %d nodes, %d edges)\n",
                n, hk.nodeCount(), hk.edgeCount());
    return 0;
}
