#pragma once
#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <vector>
// NEXT-GEN (2026-12-05): road-node navigation graph + A* (plan step 5).
// Dormant module: pure logic, header-only, no rendering/physics/Android deps,
// host-testable (tools/test_navgraph.cpp). Engine/World do NOT include this yet;
// wiring points are documented in the step-5 report, not done here.
//
// Why a road graph and not a navmesh: the Hong Kong map's drivable/walkable
// network is a fixed, hand-placed road grid (see World::buildHongKong in
// World.cpp), so nodes sampled along those roads + A* give correct routes at
// near-zero runtime cost. Recast/Detour was evaluated and rejected for now
// (see step-5 report): heavyweight mesh baking, multi-layer interiors and
// chunk streaming conflict, and Kirin 985 budget.
//
// Coordinate system (same as World): meters, origin at harbour centre,
// X east, Z south. World 3000 (X -1500..1500) x 3200 (Z -1600..1600).
// Victoria Harbour Z -500..500; cross-harbour bridge along X=0.
namespace nova {

struct NavNode {
    int id{-1};
    float x{0}, z{0};
};

struct NavEdge {
    int to{-1};
    float dist{0};        // geometric length, meters
    float costFactor{1};  // <1 = preferred (main road), >1 = discouraged
    bool blocked{false};  // road closed / barrier; A* skips blocked edges
    float cost() const { return dist * costFactor; }
};

class NavGraph {
public:
    // Add a node; if an existing node is within eps meters, return its id
    // instead (segment intersections sampled from two roads merge into one).
    int addNode(float x, float z, float eps = 1.0f) {
        for (const auto& n : nodes_) {
            float dx = n.x - x, dz = n.z - z;
            if (dx * dx + dz * dz <= eps * eps) return n.id;
        }
        NavNode n; n.id = (int)nodes_.size(); n.x = x; n.z = z;
        nodes_.push_back(n);
        adj_.emplace_back();
        return n.id;
    }

    // Undirected edge. No-op on invalid ids or self-loop. Re-adding an
    // existing pair updates its costFactor instead of duplicating.
    void addEdge(int a, int b, float costFactor = 1.0f) {
        if (!valid(a) || !valid(b) || a == b) return;
        float d = distBetween(a, b);
        link(a, b, d, costFactor);
        link(b, a, d, costFactor);
        if (costFactor < minCostFactor_) minCostFactor_ = costFactor;
    }

    // Close/open an edge both ways (e.g. roadworks, barrier). Returns false
    // if the edge does not exist.
    bool setEdgeBlocked(int a, int b, bool blocked) {
        bool ok = setBlockedOneWay(a, b, blocked);
        return setBlockedOneWay(b, a, blocked) && ok;
    }

    int nodeCount() const { return (int)nodes_.size(); }
    int edgeCount() const { // undirected count
        int n = 0;
        for (const auto& v : adj_) n += (int)v.size();
        return n / 2;
    }
    bool valid(int id) const { return id >= 0 && id < (int)nodes_.size(); }
    const NavNode* node(int id) const { return valid(id) ? &nodes_[id] : nullptr; }
    const std::vector<NavEdge>& edgesFrom(int id) const {
        static const std::vector<NavEdge> kEmpty;
        return valid(id) ? adj_[id] : kEmpty;
    }

    float distBetween(int a, int b) const {
        if (!valid(a) || !valid(b)) return 0;
        float dx = nodes_[a].x - nodes_[b].x, dz = nodes_[a].z - nodes_[b].z;
        return std::sqrt(dx * dx + dz * dz);
    }

    // Snap an arbitrary world position to the nearest road node.
    // Linear scan: ~250 nodes on the HK graph, trivially cheap; callers that
    // snap every frame for many agents should cache (see wiring notes).
    int nearestNode(float x, float z) const {
        int best = -1; float bd = std::numeric_limits<float>::max();
        for (const auto& n : nodes_) {
            float dx = n.x - x, dz = n.z - z, d = dx * dx + dz * dz;
            if (d < bd) { bd = d; best = n.id; }
        }
        return best;
    }

    // A* shortest path (by weighted cost). Returns node ids start..goal
    // inclusive; empty if unreachable or either id invalid; {start} if
    // start == goal. Heuristic = Euclidean * minCostFactor (admissible
    // because every edge cost >= dist * minCostFactor).
    std::vector<int> findPath(int start, int goal) const {
        std::vector<int> path;
        if (!valid(start) || !valid(goal)) return path;
        if (start == goal) { path.push_back(start); return path; }
        const int n = nodeCount();
        const float INF = std::numeric_limits<float>::infinity();
        std::vector<float> g(n, INF);
        std::vector<int> came(n, -1);
        std::vector<char> closed(n, 0);
        struct Item { float f; int id; bool operator<(const Item& o) const { return f > o.f; } }; // min-heap
        std::priority_queue<Item> open;
        auto heuristic = [&](int id) {
            float dx = nodes_[id].x - nodes_[goal].x, dz = nodes_[id].z - nodes_[goal].z;
            return std::sqrt(dx * dx + dz * dz) * minCostFactor_;
        };
        g[start] = 0;
        open.push({heuristic(start), start});
        while (!open.empty()) {
            Item cur = open.top(); open.pop();
            if (closed[cur.id]) continue;
            closed[cur.id] = 1;
            if (cur.id == goal) break;
            for (const auto& e : adj_[cur.id]) {
                if (e.blocked) continue;
                float ng = g[cur.id] + e.cost();
                if (ng < g[e.to]) {
                    g[e.to] = ng;
                    came[e.to] = cur.id;
                    open.push({ng + heuristic(e.to), e.to});
                }
            }
        }
        if (came[goal] < 0 && goal != start) return path; // unreachable
        for (int at = goal; at >= 0; at = came[at]) path.push_back(at);
        std::reverse(path.begin(), path.end());
        return path;
    }

    // Convenience: snap both endpoints to the graph, then findPath.
    std::vector<int> findPathXZ(float sx, float sz, float gx, float gz) const {
        return findPath(nearestNode(sx, sz), nearestNode(gx, gz));
    }

    // Total geometric length (meters) of a node-id path. 0 for <2 nodes.
    float pathLength(const std::vector<int>& path) const {
        float sum = 0;
        for (size_t i = 1; i < path.size(); i++) sum += distBetween(path[i - 1], path[i]);
        return sum;
    }

    // Total weighted cost of a path (what A* minimized). INF if any hop is
    // not a real edge or is blocked.
    float pathCost(const std::vector<int>& path) const {
        float sum = 0;
        for (size_t i = 1; i < path.size(); i++) {
            const NavEdge* e = findEdge(path[i - 1], path[i]);
            if (!e || e->blocked) return std::numeric_limits<float>::infinity();
            sum += e->cost();
        }
        return sum;
    }

    const NavEdge* findEdge(int a, int b) const {
        if (!valid(a)) return nullptr;
        for (const auto& e : adj_[a]) if (e.to == b) return &e;
        return nullptr;
    }

private:
    void link(int from, int to, float d, float cf) {
        for (auto& e : adj_[from]) if (e.to == to) { e.dist = d; e.costFactor = cf; return; }
        adj_[from].push_back(NavEdge{to, d, cf, false});
    }
    bool setBlockedOneWay(int a, int b, bool blocked) {
        if (!valid(a)) return false;
        for (auto& e : adj_[a]) if (e.to == b) { e.blocked = blocked; return true; }
        return false;
    }

    std::vector<NavNode> nodes_;
    std::vector<std::vector<NavEdge>> adj_;
    float minCostFactor_{1.0f};
};

// Build the Hong Kong road graph from the hard-coded layout in
// World::buildHongKong() (World.cpp, "main roads" section). Roads there are
// flat boxes, not a route list, so this samples nodes along each road
// segment (every ~100m) and connects consecutive samples; intersections
// merge via addNode's epsilon dedupe. Source coordinates (meters):
//   E-W (2800m long, X -1400..1400): Z = 545 (island north-shore / tram),
//     -545 (Kowloon waterfront), -850, -1150 (Kowloon), 850, 1150 (island)
//   N-S Kowloon (1100m, Z -1600..-500): X = -400, 0, 400
//   N-S Island  (1100m, Z 500..1600):   X = -300, 0, 300
//   Bridge: X=0, Z -500..500 (deck box {0,0.05,0} size 16x1000)
// Cost factors: waterfront roads (Z=+-545), the X=0 axis and the bridge are
// main roads at 0.8 so A* prefers them over side streets at 1.0.
// Ferry pier (X=-300, Z=+-478 decks) is walkable-only and deliberately NOT
// a road edge across the harbour: the bridge is the only land crossing.
inline NavGraph buildHongKongNavGraph() {
    NavGraph g;
    const float kStep = 100.0f;      // node spacing along a road, meters
    const float kMain = 0.8f;        // main-road cost factor
    const float kSide = 1.0f;

    // Sample a straight road every ~kStep meters AND at every crossing with
    // a perpendicular road (breaks = coordinates along the varying axis).
    // Without the breaks, e.g. the X=0 axis sampled at Z=-500,-600 would
    // pass straight through the Z=-545 waterfront road without a node
    // there, leaving the bridge disconnected from the shore roads.
    auto addRoad = [&](float x0, float z0, float x1, float z1, float cf,
                       std::vector<float> breaks) {
        bool alongX = std::fabs(x1 - x0) > std::fabs(z1 - z0);
        float a0 = alongX ? x0 : z0, a1 = alongX ? x1 : z1;
        float lo = std::min(a0, a1), hi = std::max(a0, a1);
        int segs = std::max(1, (int)std::ceil((hi - lo) / kStep));
        std::vector<float> at;
        for (int i = 0; i <= segs; i++) at.push_back(a0 + (a1 - a0) * (float)i / (float)segs);
        for (float b : breaks) if (b >= lo && b <= hi) at.push_back(b);
        std::sort(at.begin(), at.end(), [&](float p, float q){ return a1 >= a0 ? p < q : p > q; });
        int prev = -1; float prevAt = 0;
        for (float v : at) {
            if (prev >= 0 && std::fabs(v - prevAt) < 1.0f) continue; // dedupe near-identical samples
            int id = alongX ? g.addNode(v, z0) : g.addNode(x0, v);
            if (prev >= 0 && id != prev) g.addEdge(prev, id, cf);
            prev = id; prevAt = v;
        }
    };

    const std::vector<float> kowloonNS = {-400, 0, 400};   // N-S x positions, Kowloon side
    const std::vector<float> islandNS  = {-300, 0, 300};   // N-S x positions, island side
    const std::vector<float> kowloonEW = {-545, -850, -1150};
    const std::vector<float> islandEW  = {545, 850, 1150};

    // E-W roads (World.cpp: box({0,0.01,545},{2800,...}) etc.)
    // Slice 3: island EW roads also break at the new X=1200 NS road.
    std::vector<float> islandNSx = islandNS; islandNSx.push_back(1200);
    addRoad(-1400,  545, 1400,  545, kMain, islandNSx);  // island north-shore (tram route)
    addRoad(-1400, -545, 1400, -545, kMain, kowloonNS);  // Kowloon waterfront
    addRoad(-1400, -850, 1400, -850, kSide, kowloonNS);  // Kowloon E-W (Mong Kok / SSP)
    addRoad(-1400,-1150, 1400,-1150, kSide, kowloonNS);
    addRoad(-1400,  850, 1400,  850, kSide, islandNSx);  // island E-W
    // Map-completion slice 1: Z=1150 also breaks at the airport spur X=1100.
    // Slice 2: + ring-highway east link X=1400. Slice 3: + X=1200 NS road.
    std::vector<float> islandEW1150 = islandNSx; islandEW1150.push_back(1100); islandEW1150.push_back(1400);
    addRoad(-1400, 1150, 1400, 1150, kSide, islandEW1150);
    // Map-completion slice 2: south ring highway Z=1450 (X -1000..1400),
    // main-road factor. Crosses X=-1000/-300/300 NS roads + X=1400 link.
    addRoad(-1000, 1450, 1400, 1450, kMain, {-1000, -300, 300, 1400});

    // N-S roads. Kowloon: box({-400,0.01,-1050},{10,0.04,1100}) -> Z -1600..-500.
    addRoad(-400,-1600, -400,-500, kSide, kowloonEW);
    addRoad( 400,-1600,  400,-500, kSide, kowloonEW);
    // Map round 2026-12-05: Kowloon-east NS road X=1000 (estate/hospital/
    // school access) + estate access EW Z=-1000 from X=400..1400 (green-taxi
    // line now has a real road box in World.cpp too).
    std::vector<float> kowloonEWx = kowloonEW; kowloonEWx.push_back(-1000);
    addRoad(1000,-1600, 1000,-500, kSide, kowloonEWx);
    addRoad(400,-1000, 1400,-1000, kSide, {400, 1000});
    // Island: box({300,0.01,1050},{10,0.04,1100}) -> Z 500..1600.
    // Slice 2: these three NS roads also break at the Z=1450 ring.
    std::vector<float> islandEWx = islandEW; islandEWx.push_back(1450);
    addRoad(-300, 500, -300,1600, kSide, islandEWx);
    addRoad( 300, 500,  300,1600, kSide, islandEWx);
    // Map round 2026-12-05: island-west NS road X=-1000 (container port access).
    addRoad(-1000, 500, -1000,1600, kSide, islandEWx);
    // Map-completion slice 2: ring east link X=1400 (Z 1150..1450).
    addRoad(1400, 1150, 1400, 1450, kSide, {1150, 1450});
    // Map-completion slice 3: island-east NS road X=1200 (Z 500..1150),
    // through the new tunnel hill at Z=750 (break keeps a node in-tunnel).
    std::vector<float> islandEW1200 = islandEW; islandEW1200.push_back(750);
    addRoad(1200, 500, 1200, 1150, kSide, islandEW1200);
    // Map-completion slice 1: airport access spur X=1100, Z 1150..1220
    // (terminal front; apron/runway are ground slabs, not road edges).
    addRoad(1100, 1150, 1100, 1220, kSide, {1150});
    // X=0 axis: box({0,0.01,0},{14,0.04,2800}) covers Nathan Rd + bridge +
    // Central axis in one box (Z -1400..1400); the harbour stretch
    // Z -500..500 is the drivable bridge deck. One road, main factor.
    std::vector<float> axisBreaks = kowloonEW;
    axisBreaks.insert(axisBreaks.end(), islandEW.begin(), islandEW.end());
    addRoad(0,-1400, 0,1400, kMain, axisBreaks);

    return g;
}

} // namespace nova
