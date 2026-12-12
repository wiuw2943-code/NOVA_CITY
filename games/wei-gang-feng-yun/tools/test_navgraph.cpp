// Host test for NavGraph (NEXT-GEN dormant module, plan step 5, 2026-12-05)
// Build: g++ -std=c++17 -I app/src/main/cpp -I app/src/main/cpp/engine tools/test_navgraph.cpp -o /tmp/test_navgraph
#include "NavGraph.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace nova;
static bool near(float a, float b, float eps = 0.5f) { return std::fabs(a - b) <= eps; }
int main() {
    int n = 0;
    // 1) Straight line A-B-C: path is exactly A,B,C and 200m long
    { NavGraph g; int A=g.addNode(0,0), B=g.addNode(100,0), C=g.addNode(200,0);
      g.addEdge(A,B); g.addEdge(B,C);
      auto p=g.findPath(A,C); assert(p.size()==3 && p[0]==A && p[1]==B && p[2]==C);
      assert(near(g.pathLength(p),200)); n++; }
    // 2) Detour choice: two routes S->T, short south road (200m) vs long
    //    north loop (400m); A* must pick the short one
    { NavGraph g; int S=g.addNode(0,0), T=g.addNode(200,0);
      int s1=g.addNode(100,10);                    // south: ~100.5 + ~100.5
      int n1=g.addNode(0,-200), n2=g.addNode(200,-200); // north loop: 200+200+200
      g.addEdge(S,s1); g.addEdge(s1,T);
      g.addEdge(S,n1); g.addEdge(n1,n2); g.addEdge(n2,T);
      auto p=g.findPath(S,T); assert(p.size()==3 && p[1]==s1);
      assert(g.pathLength(p) < 210); n++; }
    // 3) Unreachable: isolated node -> empty path; invalid ids -> empty
    { NavGraph g; int A=g.addNode(0,0), B=g.addNode(100,0), X=g.addNode(500,500);
      g.addEdge(A,B);
      assert(g.findPath(A,X).empty());
      assert(g.findPath(A,999).empty());
      assert(g.findPath(-1,B).empty()); n++; }
    // 4) start == goal -> single-node path
    { NavGraph g; int A=g.addNode(0,0); auto p=g.findPath(A,A);
      assert(p.size()==1 && p[0]==A); n++; }
    // 5) Nearest-node snap: point near B snaps to B; far point snaps to the
    //    closest endpoint, not just any node
    { NavGraph g; int A=g.addNode(0,0), B=g.addNode(100,0), C=g.addNode(200,0);
      g.addEdge(A,B); g.addEdge(B,C);
      assert(g.nearestNode(112, 5)==B);
      assert(g.nearestNode(-40, 3)==A);
      assert(g.nearestNode(260,-8)==C); n++; }
    // 6) Weighted main road preferred: side street 100m at factor 1.0
    //    (cost 100) vs main road 120m at factor 0.6 (cost 72) -> main wins
    { NavGraph g; int S=g.addNode(0,0), T=g.addNode(100,0);
      int side=g.addNode(50,0);                    // 50+50 = 100m, factor 1.0
      int main1=g.addNode(50,40);                  // ~64+~64 = 128m, factor 0.6 -> cost ~77
      g.addEdge(S,side,1.0f); g.addEdge(side,T,1.0f);
      g.addEdge(S,main1,0.6f); g.addEdge(main1,T,0.6f);
      auto p=g.findPath(S,T); assert(p.size()==3 && p[1]==main1);
      assert(g.pathLength(p) > 120);               // geometrically longer, cheaper
      assert(g.pathCost(p) < 100); n++; }
    // 7) Blocked edge reroutes: close the short road, A* takes the loop;
    //    reopening restores the short route
    { NavGraph g; int S=g.addNode(0,0), T=g.addNode(200,0);
      int s1=g.addNode(100,10), n1=g.addNode(0,-200), n2=g.addNode(200,-200);
      g.addEdge(S,s1); g.addEdge(s1,T); g.addEdge(S,n1); g.addEdge(n1,n2); g.addEdge(n2,T);
      assert(g.setEdgeBlocked(S,s1,true));
      auto p=g.findPath(S,T); assert(p.size()==4 && p[1]==n1);
      assert(g.setEdgeBlocked(S,s1,false));
      p=g.findPath(S,T); assert(p.size()==3 && p[1]==s1);
      assert(!g.setEdgeBlocked(S,n2,true));        // no such edge
      n++; }
    // 8) HK graph scale sanity: sampled grid yields a few hundred nodes/edges
    NavGraph hk = buildHongKongNavGraph();
    { std::printf("HK nav graph: %d nodes, %d edges\n", hk.nodeCount(), hk.edgeCount());
      assert(hk.nodeCount() > 150 && hk.nodeCount() < 600);
      assert(hk.edgeCount() > 150); n++; }
    // 9) Cross-bridge: Kowloon waterfront (0,-545) -> island shore (0,545)
    //    must travel the X=0 bridge: every path node inside the harbour
    //    band |Z|<500 sits on X=0, and the route is ~1090m
    { auto p = hk.findPathXZ(0,-545, 0,545);
      assert(!p.empty());
      bool onBridge=false;
      for (int id : p) { const NavNode* nd = hk.node(id); assert(nd);
          if (std::fabs(nd->z) < 500) { assert(near(nd->x, 0, 0.01f)); onBridge=true; } }
      assert(onBridge);
      assert(near(hk.pathLength(p), 1090, 5)); n++; }
    // 10) Harbour middle snaps onto the bridge (nearest node to (30,0) is a
    //     bridge node at X=0), not to a shore road
    { int id = hk.nearestNode(30, 0); const NavNode* nd = hk.node(id);
      assert(nd && near(nd->x, 0, 0.01f) && std::fabs(nd->z) < 500); n++; }
    // 11) Full cross-city route: NW Kowloon (-400,-1150) -> SE island
    //     (300,1150) exists, uses the bridge, and is longer than the
    //     straight-line distance (roads only, no harbour shortcut)
    { auto p = hk.findPathXZ(-400,-1150, 300,1150);
      assert(p.size() > 10);
      bool onBridge=false;
      for (int id : p) { const NavNode* nd = hk.node(id);
          if (std::fabs(nd->z) < 500 && near(nd->x, 0, 0.01f)) onBridge=true; }
      assert(onBridge);
      float straight = std::sqrt(700.0f*700.0f + 2300.0f*2300.0f);
      assert(hk.pathLength(p) > straight); n++; }
    // 12) No phantom harbour crossing: with the bridge edges blocked at
    //     mid-harbour, north and south banks disconnect (ferry pier X=-300
    //     is NOT a road edge)
    { NavGraph g2 = buildHongKongNavGraph();
      int mid = g2.nearestNode(0,0);
      // block every edge of the mid-harbour bridge node
      std::vector<int> nbrs;
      for (const auto& e : g2.edgesFrom(mid)) nbrs.push_back(e.to);
      assert(!nbrs.empty());
      for (int t : nbrs) g2.setEdgeBlocked(mid, t, true);
      assert(g2.findPathXZ(0,-545, 0,545).empty()); n++; }
    // 13) Intersection nodes exist where roads cross (dedupe merged them):
    //     (-400,-850) and (300,850) are nodes, and degree >= 3 (crossroads)
    { int a = hk.nearestNode(-400,-850); const NavNode* na = hk.node(a);
      assert(na && near(na->x,-400,1) && near(na->z,-850,1));
      assert(hk.edgesFrom(a).size() >= 3);
      int b = hk.nearestNode(300,850); const NavNode* nb = hk.node(b);
      assert(nb && near(nb->x,300,1) && near(nb->z,850,1));
      assert(hk.edgesFrom(b).size() >= 3); n++; }
    // 14) Map round 2026-12-05: new intersections exist (1000,-1000) Kowloon
    //     east and (-1000,1150) island west, both crossroads (degree >= 3)
    { int a = hk.nearestNode(1000,-1000); const NavNode* na = hk.node(a);
      assert(na && near(na->x,1000,1) && near(na->z,-1000,1));
      assert(hk.edgesFrom(a).size() >= 3);
      int b = hk.nearestNode(-1000,1150); const NavNode* nb = hk.node(b);
      assert(nb && near(nb->x,-1000,1) && near(nb->z,1150,1));
      assert(hk.edgesFrom(b).size() >= 3); n++; }
    // 15) Map round: estate (950,-1000) -> hospital (1240,-1020) short route
    //     on the new Z=-1000 access road; port (-1150,1220) reachable from
    //     Central (0,545) via island roads
    { auto p = hk.findPathXZ(950,-1000, 1240,-1020);
      assert(!p.empty() && hk.pathLength(p) < 600);
      auto q = hk.findPathXZ(0,545, -1150,1220);
      assert(q.size() > 10); n++; }
    // 16) Map-completion slice 1: airport spur junction (1100,1150) is a
    //     crossroads; Central (0,545) -> airport terminal (1060,1245) routes
    { int a = hk.nearestNode(1100,1150); const NavNode* na = hk.node(a);
      assert(na && near(na->x,1100,1) && near(na->z,1150,1));
      assert(hk.edgesFrom(a).size() >= 3);
      auto p = hk.findPathXZ(0,545, 1060,1245);
      assert(p.size() > 10); n++; }
    // 17) Map-completion slice 2: ring junctions (300,1450) interchange,
    //     (1400,1150) east link, (-1000,1450) west end are crossroads;
    //     full ring run (-1000,1450) -> (1400,1450) is ~2400m on the ring
    { int a = hk.nearestNode(300,1450); const NavNode* na = hk.node(a);
      assert(na && near(na->x,300,1) && near(na->z,1450,1));
      assert(hk.edgesFrom(a).size() >= 3);
      int b = hk.nearestNode(1400,1150); const NavNode* nb = hk.node(b);
      assert(nb && near(nb->x,1400,1) && near(nb->z,1150,1));
      assert(hk.edgesFrom(b).size() >= 2); // L-corner: EW road ends at X=1400, link turns south
      int c = hk.nearestNode(-1000,1450); const NavNode* nc = hk.node(c);
      assert(nc && near(nc->x,-1000,1) && near(nc->z,1450,1));
      assert(hk.edgesFrom(c).size() >= 3);
      auto p = hk.findPathXZ(-1000,1450, 1400,1450);
      assert(!p.empty() && near(hk.pathLength(p), 2400, 30)); n++; }
    // 18) Map-completion slice 3: X=1200 road + tunnel. (1200,850) is a
    //     crossroads; a node sits in-tunnel at (1200,750); the shore->south
    //     route along X=1200 passes through that tunnel node
    { int a = hk.nearestNode(1200,850); const NavNode* na = hk.node(a);
      assert(na && near(na->x,1200,1) && near(na->z,850,1));
      assert(hk.edgesFrom(a).size() >= 3);
      int t = hk.nearestNode(1200,750); const NavNode* nt = hk.node(t);
      assert(nt && near(nt->x,1200,1) && near(nt->z,750,1));
      assert(hk.edgesFrom(t).size() >= 2);
      auto p = hk.findPathXZ(1200,545, 1200,1150);
      assert(!p.empty());
      bool throughTunnel = false;
      for (int id : p) if (id == t) throughTunnel = true;
      assert(throughTunnel); n++; }
    // 19) Map-completion slice 5: mall district links — X=1200 south end
    //     (1200,1150) -> ring east end (1400,1450) via Z=1150 + X=1400
    //     link is ~500m; mall (1285,1090) snaps within 200m of a node
    { auto p = hk.findPathXZ(1200,1150, 1400,1450);
      assert(!p.empty() && near(hk.pathLength(p), 500, 40));
      int m = hk.nearestNode(1285,1090); const NavNode* nm = hk.node(m);
      assert(nm);
      float dx = nm->x - 1285, dz = nm->z - 1090;
      assert(std::sqrt(dx*dx + dz*dz) <= 200.0f); n++; }
    // 20) Map-completion slice 6: estate (950,-1000) -> university
    //     (620,-1090) is a short hop west on the Z=-1000 road
    { auto p = hk.findPathXZ(950,-1000, 620,-1090);
      assert(!p.empty() && hk.pathLength(p) < 600); n++; }
    std::printf("test_navgraph: %d checks passed\n", n);
    return 0;
}
