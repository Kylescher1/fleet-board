// Fleet Board: the road graph, routes and one-lane sections.
//
// Roads are polylines. Their points become graph nodes (points within 2.5 m of each other are one node, which is how
// two roads join: the browser snaps a new road's point onto an existing one). A ONE-LANE stretch carries traffic both
// ways but one way at a time. One-lane stretches that follow each other through plain bends (nodes with two edges)
// form a SECTION; a section ends at a junction, at a two-lane stretch, or at the road's end, which is where trucks
// can wait and pass each other. A truck must hold a section before it enters it: the section is free, or held by
// trucks going the same way (they follow each other). Sections that follow each other on a route with no room to
// wait between them (under 30 m) are taken together or not at all, so two trucks can never meet nose to nose.
#include "nav.h"
#include <algorithm>
#include <cfloat>
#include <chrono>
#include <queue>

namespace fb {

V2 Path::At(double s) const {
    if (pts.empty()) return {};
    if (s <= 0) return pts.front().p;
    if (s >= pts.back().s) return pts.back().p;
    size_t i = 1;
    while (i < pts.size() && pts[i].s < s) i++;
    const PathPt &a = pts[i - 1], &b = pts[i];
    double k = b.s - a.s > 1e-9 ? (s - a.s) / (b.s - a.s) : 0;
    return a.p + (b.p - a.p) * k;
}
double Path::Project(V2 p, double from, double to, double* lateral) const {
    double best = DBL_MAX, bs = from, blat = 0;
    for (size_t i = 0; i + 1 < pts.size(); i++) {
        const PathPt &a = pts[i], &b = pts[i + 1];
        if (b.s < from || a.s > to) continue;
        double t = SegT(a.p, b.p, p); V2 q = a.p + (b.p - a.p) * t; double d = Dist(p, q);
        double s = a.s + (b.s - a.s) * t;
        if (s < from || s > to) { s = Cl(s, from, to); q = At(s); d = Dist(p, q); }
        if (d < best) {
            best = d; bs = s;
            V2 dir = b.p - a.p; double l = Len(dir);
            blat = l > 1e-9 ? ((p - q).x * dir.z - (p - q).z * dir.x) / l : 0;   // + = left of the path
        }
    }
    if (lateral) *lateral = best == DBL_MAX ? 0 : blat;
    return bs;
}

// ---------------------------------------------------------------------------------------------------------------
// the ground and the roads staked out in the game
void Board::SetNav(NavData d) {
    std::lock_guard<std::mutex> l(mu);
    bool same = d.roads.size() == staked.size();
    for (size_t i = 0; same && i < staked.size(); i++) {
        const GameRoad& a = d.roads[i]; const StakedRoad& b = staked[i]; same = a.key == b.key && a.pts.size() == b.pts.size() && a.name == b.name;
        for (size_t k = 0; same && k < a.pts.size(); k++) same = Dist(a.pts[k], b.pts[k]) < 0.05;
    }
    if (!same) {
        staked.clear();
        for (auto& r : d.roads) {
            if (r.pts.size() < 2) continue;
            RoadPref& p = prefs[r.key]; if (!p.id) p.id = -(++lastStaked);   // the number stays with the sticks
            staked.push_back(StakedRoad{r.key, r.name, p.id, r.pts});
        }
        RoadsChanged();
    }
    if (d.grid && d.grid != navGrid) { navGrid = d.grid; gridDirty = true; }
}
void Board::RoadsChanged() {
    graphDirty = true;
    if (ground) return;   // (with the ground known, routes that the change touches are found again when the new net is there)
    for (auto& kv : runs) { TruckRun& r = kv.second; if (r.st == Run::ToLoad || r.st == Run::ToDump || r.st == Run::ToPark) { ReleaseLocks(r, true); r.resume = r.st; r.st = Run::Blocked; r.t0 = now - 29.5; r.why = "roads changed: a new route"; } }
}
void Board::PlanOnOwnThread(bool on) { std::lock_guard<std::mutex> l(mu); ownThread = on; worker.reset(); }

void Board::PumpNav() {
    std::vector<RouteAnswer> got; std::shared_ptr<const Net> n; std::shared_ptr<const CostGrid> g; bool fresh = false;
    if (navOut) {
        std::lock_guard<std::mutex> l(navOut->mu); got.swap(navOut->routes);
        if (navOut->fresh) { fresh = true; navOut->fresh = false; n = navOut->net; g = navOut->grid; if (navOut->netId == netId) netBusy = false; navMs = navOut->ms; }
    }
    if (fresh) InstallNet(n, g);
    for (RouteAnswer& a : got) {
        auto it = runs.find(a.name); if (it == runs.end()) continue;
        TruckRun& r = it->second; if (!r.planning || r.planId != a.id) continue;   // an answer to a question that has gone
        r.planning = false; Place gp; std::string to = GoalOf(r, gp) ? gp.name : "there";
        if (!a.ok) {
            if (a.why != r.lastFail) Log(2, "%s: cannot get to %s: %s", r.name.c_str(), to.c_str(), a.why.c_str());
            r.lastFail = a.why; r.resume = r.st; r.st = Run::Blocked; r.t0 = now; r.why = "cannot get to " + to + ": " + a.why; continue;
        }
        for (auto& sp : a.path.spans) if ((sp.s0 < 3 || (sp.s0 < 40 && [&] { double side = 99, at = a.path.Project(a.path.pts.front().p, sp.s0, sp.s1, &side); return at > sp.s0 + 1 && std::fabs(side) < 5; }())) && !r.held.count(sp.sec)) { SecLock& k = locks[sp.sec]; if (k.users.empty()) k.entry = sp.entry; k.users.insert(r.name); r.held.insert(sp.sec); r.exits[sp.sec] = EndOf(a.path, sp); }   // it stands in this one
        r.lastFail.clear(); r.path = std::move(a.path); r.s = 0; r.lastMoveT = now; r.iv = 0; r.backing = r.path.back > 0; r.backingIn = false; r.backS = 0;
        if (ground) for (size_t i = 0; i + 1 < r.path.pts.size(); i++) { V2 d = r.path.pts[i + 1].p - r.path.pts[i].p; if (Len(d) > 0.3) r.path.pts[i].bad = ground->Mul(r.path.pts[i].p, d * (1 / Len(d)), true) < 0; }
        double on = 0; for (size_t i = 0; i + 1 < r.path.pts.size(); i++) if (r.path.pts[i].road) on += r.path.pts[i + 1].s - r.path.pts[i].s;
        RouteLook lk; if (ground) lk = LookAt(r.path, *ground);
        char hills[80] = ""; if (lk.climb > 3 || lk.up > 0.15) snprintf(hills, sizeof hills, ", climbs %.0f m, steepest %.0f%%", lk.climb, 100 * lk.up);
        Log(0, "%s: %s %s (%.0f m, %.0f%% by road%s%s)", r.name.c_str(), r.legWhy.c_str(), to.c_str(), r.path.Length(), 100 * on / std::max(1.0, r.path.Length()), hills, r.path.back > 0 ? ", backs out first" : r.path.backIn.size() ? ", backs in" : "");
    }
    if (!graphDirty && !gridDirty) return;
    std::vector<RoadIn> in;
    for (auto& r : staked) { auto p = prefs.find(r.key); in.push_back(RoadIn{r.pts, p == prefs.end() ? 0 : p->second.lanes}); }
    for (auto& r : roads) in.push_back(RoadIn{r.pts, r.oneLane ? 1 : 2});
    if (!navGrid) { for (auto& r : in) if (!r.lanes) r.lanes = 1; graphDirty = false; InstallNet(BuildNet(in, nullptr), nullptr); return; }
    if (netBusy) return;
    if (!worker) worker = std::make_unique<NavWorker>(ownThread);
    if (!navOut) navOut = std::make_shared<NavOut>();
    auto out = navOut; auto grid = navGrid; auto oldNet = ground ? net : nullptr; auto old = ground; bool newGrid = gridDirty || !ground, newRoads = graphDirty; int id = ++netId;
    graphDirty = gridDirty = false; netBusy = true;
    worker->Post([=]() mutable {
        auto t0 = std::chrono::steady_clock::now(); std::shared_ptr<const CostGrid> g = old; if (newGrid) g = MakeCostGrid(*grid);
        std::shared_ptr<const Net> n = oldNet; if (newRoads || !n || !g || !NetStillGood(*n, *g)) n = BuildNet(in, g.get());
        std::lock_guard<std::mutex> l(out->mu); out->fresh = true; out->grid = g; out->net = n; out->netId = id; out->ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    });
    if (!ownThread) PumpNav();
}

// a new net, or new ground under the same one. Trucks on their way keep going where their route is still good
void Board::InstallNet(std::shared_ptr<const Net> n, std::shared_ptr<const CostGrid> g) {
    if (g && ground && g != ground) ForgetChanged(*ground, *g);
    bool changed = n != net; net = n; ground = g;
    if (changed) { for (auto& kv : runs) kv.second.held.clear(), kv.second.exits.clear(); locks.clear(); }   // sections have other numbers now
    if (!ground) return;
    for (auto& kv : runs) {
        TruckRun& r = kv.second; if (r.planning) { if (changed) { r.planning = false; r.ask = true; } continue; }
        if (r.ask || !(r.st == Run::ToLoad || r.st == Run::ToDump || r.st == Run::ToPark)) continue;
        bool good = r.path.planned && (!changed || Retag(r.path, *net, r.s));
        double L = r.path.Length();   // and the ground ahead: dug away, flooded, a tree put there?
        for (size_t i = 0; good && i + 1 < r.path.pts.size(); i++) {
            const PathPt &a = r.path.pts[i], &b = r.path.pts[i + 1]; if (a.s < r.s + 3 || a.s > L - 8 || Dist(a.p, b.p) < 0.3) continue;
            V2 d = (b.p - a.p) * (1 / Dist(a.p, b.p)); if (a.s > r.s + 70) break;   // (further on it is looked at again when it gets there)
            // a wheel rut is no reason to look for another way: only when there is no getting by on either side of it as well
            V2 l{-d.z, d.x}; if (!a.bad && g->Mul(a.p, d, true) < 0 && g->Mul(a.p + l * 1.2, d, true) < 0 && g->Mul(a.p - l * 1.2, d, true) < 0) good = false;
        }
        if (!good) { r.ask = true; r.path = Path(); r.s = 0; r.backing = r.backingIn = false; r.legWhy = "the way changed, again to"; ReleaseLocks(r, true); continue; }
        if (changed) for (auto& sp : r.path.spans) if (r.s > sp.s0 - 1 && r.s < sp.s1 + 11) { SecLock& k = locks[sp.sec]; if (k.users.empty()) k.entry = sp.entry; k.users.insert(r.name); r.held.insert(sp.sec); }
    }
}

static bool Plant(const std::string& n) { for (const char* s : {"feeder", "crusher", "screener", "conveyor", "station"}) if (n.find(s) != std::string::npos) return true; return false; }

// A tip at a drop: the place as it was put down often has the back wheels metres short of the edge, and the load then lands on the
// pad and heaps up against the tailgate. At a built wall (the ground goes down a metre or more within one) with a feeder or crusher
// below, the place is moved along its own line until the last axle stands just before the edge. A loose bank is left as it was put.
bool Board::TipEdge(const MachineView& m, Place& gp, std::string* into) const {
    if (m.o.axleBack <= 0) return false;
    V2 d = Dir(gp.h), axle = gp.p - d * m.o.axleBack; const MachineView* pl = nullptr; std::string name;
    for (auto& kv : mach) if (Plant(kv.first) && now - kv.second.seen < 1) { V2 e = kv.second.o.p - axle; double back = -Dot(e, d), side = std::fabs(Dot(e, Left(gp.h))); if (back > -2 && back < 18 && side < 8) { pl = &kv.second; name = kv.first; } }
    if (!pl) return false;
    if (into) *into = name;
    if (!navGrid) return false;
    const NavGrid& g = *navGrid; auto Y = [&](V2 p, double& y) { int i = (int)std::lround((p.x - g.x0) / g.step), k = (int)std::lround((p.z - g.z0) / g.step); if (i < 0 || k < 0 || i >= g.w || k >= g.h) return false; y = g.y[(size_t)k * g.w + i]; return true; };
    double edge = 1e9;
    for (double w : {-1.4, 0.0, 1.4}) {   // the last level ground behind it, along both wheels and the middle
        double y0, y; if (!Y(axle + d * 3 + Left(gp.h) * w, y0)) return false; double last = -3, at = 1e9;
        for (double s = -3; s <= 8; s += 0.25) { if (!Y(axle - d * s + Left(gp.h) * w, y)) return false; if (std::fabs(y - y0) < 0.5) last = s; else if (y0 - y > 1.0) { if (s - last < 1.6) at = last; break; } }
        edge = std::min(edge, at);
    }
    if (edge > 8) return false;
    double by = edge - 1.1; if (by > 6.5) return false;   // how much further back it can stand
    gp.p = gp.p - d * by; return true;
}

void Board::AskRoute(TruckRun& r, const MachineView& m) {
    Place gp; if (!GoalOf(r, gp) || !ground || !net) return;
    Geometry G = GeometryOf(m.o); RouteAsk q; q.name = r.name; q.id = ++r.planId; q.from = m.o.p; q.h = m.o.h; q.to = gp.p; q.toH = gp.h; q.hasH = r.goal != -1 || r.dest.hasH;
    if (m.o.steer == Obs::Steer::Tracks) { q.radius = 3.5; q.canBack = false; }
    else if (m.o.steer == Obs::Steer::Wheels) q.radius = 1.15 * G.lf / std::sin(G.gmax);
    else q.radius = 1.15 * (G.lf * std::cos(G.gmax) + G.lr) / std::sin(G.gmax);
    q.radius = Cl(q.radius, 3.5, 20); q.wb = m.o.steer == Obs::Steer::Wheels ? G.lf : G.lf + G.lr; q.laneOffset = set.laneOffset; q.loaded = m.o.kind == Kind::Hauler && (r.loaded || r.st == Run::ToDump); const Job* j = FindJob(r.job);
    if (r.st == Run::ToDump && gp.kind == PlaceKind::Dump) { r.onEdge = TipEdge(m, gp, nullptr); q.to = gp.p; q.backFirst = true; }
    for (auto& kv : mach) {
        const MachineView& o = kv.second; if (kv.first == r.name || o.o.kind == Kind::Person || now - o.seen > 1) continue;
        if (std::fabs(o.o.v) > 0.3 && !(j && j->loader == kv.first)) continue;   // it will be gone; its own loader stays about
        auto it = runs.find(kv.first); if (it != runs.end() && it->second.controlling && it->second.st != Run::Parked && it->second.st != Run::Blocked && r.blockedBy != kv.first) continue;   // it moves off by itself
        if (Plant(kv.first)) { q.avoid.push_back({o.o.p, 7.5}); continue; }   // long, and which way it lies is not known
        Geometry og = GeometryOf(o.o); q.avoid.push_back({o.o.p, 5});
        if (o.o.headingKnown) { V2 hinge = o.o.p - Dir(o.o.h) * og.lf, b = Dir(o.o.h - o.o.g); q.avoid.push_back({hinge, 5}); q.avoid.push_back({hinge - b * (og.lr + 2), 5}); }
    }
    if (const Place* dig = j ? FindPlace(j->dig) : nullptr) q.avoid.push_back({dig->p - Dir(dig->h) * 5, 11});   // the loader's working ground
    { std::string what; q.noBackOut = now < r.noBackUntil || BehindLimit(m, what) < 1.0; }
    if (r.mustBack) { q.mustBack = q.canBack; r.mustBack = false; }
    for (auto& b : badSpots) q.avoid.push_back({b.p, r.strict ? 7.5 : b.r});   // ground trucks got stuck on, that the map does not show (the careful way: a wider berth)
    if (r.strict) q.loaded = true;                              // stuck more than once on this leg: the careful way, as if loaded
    r.ask = false; r.planning = true;
    if (!worker) worker = std::make_unique<NavWorker>(ownThread);
    if (!navOut) navOut = std::make_shared<NavOut>();
    auto out = navOut; auto n = net; auto g = ground;
    worker->Post([=] { RouteAnswer a = PlanRoute(q, *n, *g); std::lock_guard<std::mutex> l(out->mu); out->routes.push_back(std::move(a)); });
}

bool Board::GoalOf(const TruckRun& r, Place& out) const {
    if (r.goal == -1) { out = Place(); out.kind = PlaceKind::Park; out.id = -1; out.name = r.dest.name; out.p = r.dest.p; out.h = r.dest.h; return true; }
    const Place* p = FindPlace(r.goal); if (!p) return false;
    out = *p; return true;
}
Json Board::DestJ(const TruckRun& r) const {
    Place p; if (!GoalOf(r, p)) return Json();
    Json o = Json::Obj(); o.Set("x", p.p.x); o.Set("z", p.p.z); o.Set("h", r.goal == -1 && !r.dest.hasH ? Json() : Json(Wrap(p.h) / DEG)); o.Set("name", p.name); return o;
}

// ---------------------------------------------------------------------------------------------------------------
// (without the ground: the simulator, or a game build the survey does not know)
// A route from where the truck stands to the place: onto the nearest road, along the roads, off the road onto a
// straight run-in to the place (so it arrives facing the place's heading). With no road near either end: straight; but
// a road that joins both ends and is not much the longer way is taken all the same (a one-lane road is drawn where there
// is no other way through: straight across it would run along that road without its turn, into a truck coming on it).
Path Board::Route(V2 from, double heading, const Place& goal) {
    if (graphDirty || !net) { graphDirty = true; PumpNav(); }
    const auto& nodes = net->nodes; const auto& edges = net->edges;
    constexpr double RUNIN = 14, NEAR = 80, FAR = 250;
    V2 A = goal.p - Dir(goal.h) * RUNIN;
    struct Raw { V2 p; int sec; bool road2; int node; bool fixed = false; bool offRoad = false; bool road = false; };   // sec / road2 / road: of the stretch from here on; fixed: never moved to the right
    std::vector<Raw> raw;
    Path path;

    auto project = [&](V2 p, int& e, double& t, V2& q) {
        double best = DBL_MAX; e = -1;
        for (size_t i = 0; i < edges.size(); i++) {
            V2 a = nodes[edges[i].a].p, b = nodes[edges[i].b].p; double tt = SegT(a, b, p); V2 qq = a + (b - a) * tt;
            double d = Dist(p, qq); if (d < best) { best = d; e = (int)i; t = tt; q = qq; }
        }
        return best;
    };
    int eS = -1, eA = -1; double tS = 0, tA = 0; V2 PS, PA;
    double dS = edges.empty() ? DBL_MAX : project(from, eS, tS, PS);
    double dA = edges.empty() ? DBL_MAX : project(A, eA, tA, PA);
    bool direct = edges.empty() || dS > FAR || dA > FAR, far = dS > NEAR || dA > NEAR;
    std::vector<int> nodeSeq;
    bool sameEdge = false;
    if (!direct) {
        // Dijkstra from the projection of `from` to the projection of A, over the nodes. Leaving towards a node
        // behind the truck costs a turn round: 30 m more, so it keeps going the way it faces when it can.
        auto turnCost = [&](V2 p0, V2 p1) {
            if (Dist(p0, p1) < 1) return 0.0;
            return std::fabs(Wrap(HeadingOf(p1 - p0) - heading)) > 100 * DEG ? 30.0 : 0.0;
        };
        const Net::Edge& es = edges[eS]; const Net::Edge& ea = edges[eA];
        std::vector<double> dist(nodes.size(), DBL_MAX); std::vector<int> prev(nodes.size(), -1);
        using QE = std::pair<double, int>;
        std::priority_queue<QE, std::vector<QE>, std::greater<QE>> q;
        dist[es.a] = tS * es.len + turnCost(PS, nodes[es.a].p); q.push({dist[es.a], es.a});
        double cb = (1 - tS) * es.len + turnCost(PS, nodes[es.b].p);
        if (cb < dist[es.b]) { dist[es.b] = cb; q.push({cb, es.b}); }
        while (!q.empty()) {
            auto [d, n] = q.top(); q.pop();
            if (d > dist[n]) continue;
            for (int e : nodes[n].edges) {
                int m = edges[e].a == n ? edges[e].b : edges[e].a; double nd = d + edges[e].len;
                if (nd < dist[m]) { dist[m] = nd; prev[m] = n; q.push({nd, m}); }
            }
        }
        double viaA = dist[ea.a] + tA * ea.len, viaB = dist[ea.b] + (1 - tA) * ea.len;
        double same = eS == eA ? std::fabs(tS - tA) * es.len + turnCost(PS, PA) : DBL_MAX;
        double byRoad = dS + std::min(same, std::min(viaA, viaB)) + dA, straight = Dist(from, A);
        if (far && byRoad > 1.3 * straight + 40) direct = true;   // the road is a long way round: straight across
        else if (same <= viaA && same <= viaB) sameEdge = true;
        else {
            int last = viaA <= viaB ? ea.a : ea.b;
            if (dist[last] == DBL_MAX) direct = true;   // not connected
            else for (int n = last; n >= 0; n = prev[n]) nodeSeq.insert(nodeSeq.begin(), n);
        }
    }
    // the run-in: it must reach A going the place's way. Coming from the place's far side or from across it, it
    // first goes round: out to the side and back, then a turn onto a longer run-in line.
    auto runIn = [&](V2 prev) {
        V2 fwd = Dir(goal.h);
        if (Dist(prev, goal.p) < 3) { raw.push_back({goal.p, -1, false, -1, true}); return; }
        bool behind = Dot(A - prev, fwd) > 6 && std::fabs(Dot(A - prev, Left(goal.h))) < 1.5 * Dot(A - prev, fwd) + 4;
        if (!behind) {
            double side = Dot(prev - goal.p, Left(goal.h)) >= 0 ? 1 : -1;
            V2 B = A - fwd * 16, C = B + Left(goal.h) * (side * 16);
            if (Dot(prev - goal.p, fwd) > -RUNIN) raw.push_back({goal.p + Left(goal.h) * (side * 18), -1, false, -1});   // beside the place
            raw.push_back({C, -1, false, -1});
            raw.push_back({B, -1, false, -1});
        }
        raw.push_back({A, -1, false, -1, true});
        raw.push_back({goal.p, -1, false, -1, true});
    };
    if (direct) {
        raw.push_back({from, -1, false, -1});
        runIn(from);
        path.direct = true;
    } else {
        auto edgeBetween = [&](int a, int b) { for (int e : nodes[a].edges) if (edges[e].a == b || edges[e].b == b) return e; return -1; };
        auto tag = [&](int e) { return std::make_pair(edges[e].oneLane ? edges[e].sec : -1, !edges[e].oneLane); };
        raw.push_back({from, -1, false, -1});
        if (sameEdge) {
            auto [sec, r2] = tag(eS);
            raw.push_back({PS, sec, r2, -1, false, false, true});
        } else {
            auto [sec, r2] = tag(eS);
            raw.push_back({PS, sec, r2, -1, false, false, true});
            for (size_t i = 0; i < nodeSeq.size(); i++) {
                int e = i + 1 < nodeSeq.size() ? edgeBetween(nodeSeq[i], nodeSeq[i + 1]) : eA;
                auto [s2, rr] = tag(e);
                raw.push_back({nodes[nodeSeq[i]].p, s2, rr, nodeSeq[i], false, false, true});
            }
        }
        raw.push_back({PA, -1, false, -1, false, true});
        runIn(PA);
    }
    // keep right everywhere but on one-lane roads and the run-in (two trucks meeting off the roads pass each other),
    // then drop points that fall on each other
    raw.front().fixed = true;
    for (size_t i = 0; i + 1 < raw.size(); i++) {   // a long stretch between two fixed points: its middle keeps right too, or trucks that go and come meet head-on
        double l = Dist(raw[i].p, raw[i + 1].p); if (raw[i].sec >= 0 || !raw[i].fixed || !raw[i + 1].fixed || l < 36) continue;
        V2 d = (raw[i + 1].p - raw[i].p) * (1 / l); double k = std::min(16.0, l / 3); Raw a{raw[i].p + d * k, -1, false, -1}, b{raw[i + 1].p - d * k, -1, false, -1};
        raw.insert(raw.begin() + i + 1, {a, b}); i += 2;
    }
    for (size_t i = 0; i + 1 < raw.size(); i++) if (raw[i].sec < 0 && !(raw[i].fixed && raw[i + 1].fixed)) raw[i].road2 = true;
    std::vector<Raw> out;
    for (size_t i = 0; i < raw.size(); i++) {
        V2 off{0, 0}; int k = 0;
        auto right = [&](size_t a) { V2 d = raw[a + 1].p - raw[a].p; double l = Len(d); if (l < 0.5) return V2{0, 0}; d = d * (1 / l); return V2{-d.z, d.x}; };
        // Left(h) for d=(sin h, cos h) is (cos h, -sin h) = (d.z, -d.x); right is its negative
        if (i + 1 < raw.size() && raw[i].road2) { off = off + right(i); k++; }
        if (i > 0 && raw[i - 1].road2) { off = off + right(i - 1); k++; }
        Raw r = raw[i];
        if (k && !r.fixed) r.p = r.p + off * (set.laneOffset / k);
        if (!out.empty() && Dist(out.back().p, r.p) < 0.5 && i + 1 < raw.size()) { if (r.node >= 0) out.back().node = r.node; out.back().sec = r.sec; out.back().road2 = r.road2; out.back().road = r.road; out.back().offRoad |= r.offRoad; continue; }
        if (!out.empty() && Dist(out.back().p, r.p) < 0.5) { out.back().p = r.p; continue; }
        out.push_back(r);
    }
    // Off the road it may still run along a one-lane road, or over it (straight across, or onto a road part way along it):
    // those stretches are cut into short pieces, which MakeSpans gives that road's section, as it does on planned routes
    auto cross = [](V2 u, V2 v) { return u.x * v.z - u.z * v.x; };
    auto nearLane = [&](V2 a, V2 b) {
        for (auto& E : edges) {
            if (!E.oneLane || E.sec < 0) continue;
            V2 x = nodes[E.a].p, y = nodes[E.b].p;
            if (Dist(a, x + (y - x) * SegT(x, y, a)) < 6 || Dist(b, x + (y - x) * SegT(x, y, b)) < 6 || Dist(x, a + (b - a) * SegT(a, b, x)) < 6 || Dist(y, a + (b - a) * SegT(a, b, y)) < 6) return true;
            if (cross(b - a, x - a) * cross(b - a, y - a) < 0 && cross(y - x, a - x) * cross(y - x, b - x) < 0) return true;   // across it
        }
        return false;
    };
    double s = 0;
    for (size_t i = 0; i < out.size(); i++) {
        if (i) s += Dist(out[i - 1].p, out[i].p);
        PathPt q; q.p = out[i].p; q.s = s; q.sec = i + 1 < out.size() ? out[i].sec : -1; q.node = out[i].node; q.road = i + 1 < out.size() && out[i].road; path.pts.push_back(q);
        if (out[i].offRoad) path.sOffRoad = s;
        if (i + 1 < out.size() && !out[i].road && out[i].sec < 0) {
            double l = Dist(out[i].p, out[i + 1].p); int k = (int)std::ceil(l / 4);
            if (k > 1 && nearLane(out[i].p, out[i + 1].p)) for (int t = 1; t < k; t++) { PathPt c; c.p = out[i].p + (out[i + 1].p - out[i].p) * ((double)t / k); c.s = s + l * t / k; path.pts.push_back(c); }
        }
    }
    LaneSpans(path);
    return path;
}

// spans: stretches of one section; the entry is the section's end it comes in by. Stretches over the ground that run along
// a one-lane road get its section as well (MakeSpans), as on planned routes.
// Where it gets onto the road or off it, it keeps right of the road's line, so its points are not the end's own node: a stretch
// that begins (or ends) by an end of the section comes in by that end, and others may follow it in. Only one that comes on and
// goes off in the middle, over the ground, takes the whole section for itself
void Board::LaneSpans(Path& path) const {
    path.spans.clear(); if (!net) return;
    const auto& nodes = net->nodes; const auto& secEnds = net->secEnds;
    MakeSpans(path, *net);
    for (Span& sp : path.spans) {
        const auto& ends = secEnds[sp.sec]; if (sp.entry != -2 || ends.size() != 2) continue;
        auto nearest = [&](V2 p, double& dd) { int e = -1; dd = 1e9; for (int x : ends) if (double q = Dist(nodes[x].p, p); q < dd) { dd = q; e = x; } return e; };
        double d0, d1; int e0 = nearest(path.At(sp.s0), d0), e1 = nearest(path.At(sp.s1), d1);
        if (d0 < 12 && !(e1 == e0 && d1 < d0)) sp.entry = e0;
        else if (d1 < 12) sp.entry = ends[0] == e1 ? ends[1] : ends[0];
    }
}

V2 Board::EndOf(const Path& p, const Span& sp) const {
    V2 at = p.At(sp.s1), best = at; double bd = 45;
    if (!net) return best;
    const auto& nodes = net->nodes; const auto& secEnds = net->secEnds;
    if (sp.sec >= 0 && sp.sec < (int)secEnds.size()) for (int n : secEnds[sp.sec]) if (n >= 0 && n < (int)nodes.size() && n != sp.entry) if (double d = Dist(nodes[n].p, at); d < bd) { bd = d; best = nodes[n].p; }
    return best;
}
double Board::GoalHold(const TruckRun& r) const {
    double L = r.path.Length(), hold = L - set.waitDist;
    // where it backs in, the whole ground it turns on is left free, or the one coming out meets the one waiting
    if (!r.path.backIn.empty()) for (const PathPt& q : r.path.pts) {
        bool in = false; for (V2 b : r.path.backIn) if (Dist(b, q.p) < 24) { in = true; break; }
        if (in) { hold = std::min(hold, q.s - 4); break; }
    }
    double end = r.path.spans.empty() ? -1 : r.path.spans.back().s1;
    // on the road, in its lane, short of where it leaves the road for the place; but off a one-lane road that leads right up to it
    if (r.path.sOffRoad > 0 && L - r.path.sOffRoad < (r.path.planned ? 200 : 80) && !(end > r.path.sOffRoad - 25 && hold > end + GeometryOf(Kind::Hauler).len + 4)) hold = std::min(hold, r.path.sOffRoad - 10);
    return hold;
}
// A truck may only start down a one-lane stretch when it can get off it at the other end. Those already on the way there
// and the one at the place itself take up the room; without this, a truck that wants to come back waits for trucks that wait for it.
int Board::RoomAfter(const TruckRun& r, size_t last) const {
    const auto& sp = r.path.spans; const double len = GeometryOf(Kind::Hauler).len, slot = len + set.keepDist, end = sp[last].s1;
    const bool goal = last + 1 >= sp.size(); if (goal && r.st == Run::ToPark) return 99;
    // (between two one-lane stretches the first one waits where HoldBefore puts it, which is often further back than holdDist)
    const double h = goal ? GoalHold(r) : std::min(sp[last + 1].s0 - set.holdDist, HoldBefore(r, last + 1)); int room = h - end >= len + 3 ? 1 + (int)((h - end - len - 3) / slot) : 0;
    if (goal) room++;   // the one whose turn it is
    const double L = r.path.Length();
    for (auto& kv : runs) {
        const TruckRun& t = kv.second; if (t.name == r.name || !t.controlling) continue;
        const bool on = t.st == Run::ToLoad || t.st == Run::ToDump || t.st == Run::ToPark;
        if (goal) {
            if (t.goal == r.goal && !on && t.st != Run::Idle && t.st != Run::Parked) { room--; continue; }   // at the place
            if (t.leaving == r.goal) { room--; continue; }                                                    // just leaving it
            if (t.goal != r.goal || t.st != r.st) continue;
            bool in = false; for (auto& q : t.path.spans) if (q.sec == sp[last].sec && t.held.count(q.sec)) in = true;
            if (in || (!t.path.pts.empty() && t.path.Length() - t.s < L - end)) room--;
        } else if (on) {
            const int next = sp[last + 1].sec; if (t.held.count(next)) continue;   // it goes on
            for (size_t i = 0; i < t.path.spans.size(); i++) if (t.path.spans[i].sec == next && t.path.spans[i].entry == sp[last + 1].entry && t.s < t.path.spans[i].s0 + 2) {
                bool in = t.path.spans[i].s0 - t.s < sp[last + 1].s0 - end; if (i && t.path.spans[i - 1].sec == sp[last].sec && t.held.count(sp[last].sec)) in = true;
                if (in) { room--; break; }
            }
        }
    }
    return room;
}
double Board::HoldBefore(const TruckRun& r, size_t idx) const {
    const Span& sp = r.path.spans[idx]; const double at = sp.s0 - set.holdDist, len = GeometryOf(Kind::Hauler).len; double best = std::max(r.s, at);
    if (r.s > at) return best;
    const double from = std::max(r.s, idx ? r.path.spans[idx - 1].s1 + len + 2 : 0.0);
    std::vector<V2> theirs;   // where those who come out of it go
    for (auto& kv : runs) if (kv.first != r.name) for (auto& q : kv.second.path.spans) if (q.sec == sp.sec && q.entry != sp.entry && kv.second.s < q.s1 + 60)
        for (double s = q.s1; s < std::min(q.s1 + 70, kv.second.path.Length()); s += 2) theirs.push_back(kv.second.path.At(s));
    if (theirs.empty()) return std::max(from, at - 14);   // nobody comes yet: well back all the same, for when somebody does
    for (double s = at - 14; s >= std::max(from, at - 60); s -= 2) {   // (out of the way of the first metres they come out by, too)
        double d = 1e9; for (double k : {-2.0, 1.0, 4.0, 7.0, 10.0}) { V2 p = r.path.At(s - k); for (auto& q : theirs) d = std::min(d, Dist(p, q)); }
        if (d > 4.2) return s;
    }
    return std::max(from, at - 14);
}

// take the section at spans[idx] and every section that follows it too closely to wait between: all or none
bool Board::TryChain(TruckRun& r, size_t idx) {
    const auto& sp = r.path.spans;
    // (too close: one waiting between them would not be clear of both. HoldBefore puts it 14 m further back than holdDist even
    // when nobody comes, and RoomAfter wants its tail 3 m off the first: a shorter passing place has no room, and nobody went on)
    size_t k = idx; const double gap = std::max(30.0, set.holdDist + 14 + GeometryOf(Kind::Hauler).len + 3);
    while (k + 1 < sp.size() && sp[k + 1].s0 - sp[k].s1 < gap) k++;
    auto drop = [&] { for (size_t i = idx; i <= k; i++) locks[sp[i].sec].waiting.erase(r.name); };
    // one queue, in the order they stand: nobody takes the road from behind another that has yet to go in, and one that did gives it back
    const double mineLeft = sp[idx].s0 - r.s;
    for (auto& kv : runs) {
        TruckRun& t = kv.second; if (t.name == r.name || !t.controlling || (t.st != Run::ToLoad && t.st != Run::ToDump && t.st != Run::ToPark)) continue;
        for (auto& q : t.path.spans) if (q.sec == sp[idx].sec && q.entry == sp[idx].entry && t.s < q.s0 - 2) {
            const double left = q.s0 - t.s;
            if (left < mineLeft - 3 && !t.held.count(q.sec) && left < set.holdDist + 60) { drop(); r.noRoom = false; return false; }
            if (left > mineLeft + 3 && t.held.count(q.sec)) for (size_t i = idx; i <= k; i++) if (t.held.erase(sp[i].sec)) { SecLock& L = locks[sp[i].sec]; L.users.erase(t.name); if (L.users.empty()) L.entry = -1; }
            break;
        }
    }
    if (RoomAfter(r, k) <= 0) { drop(); r.noRoom = true; return false; }   // it does not ask for the road either: those who can go, go
    r.noRoom = false;
    bool ok = true;
    for (size_t i = idx; i <= k; i++) {
        SecLock& L = locks[sp[i].sec]; auto mine = L.waiting.find(r.name); const double since = mine == L.waiting.end() ? now : mine->second.since;
        if (L.users.count(r.name) && (L.users.size() == 1 || L.entry == sp[i].entry)) continue;
        bool same = L.users.empty() || (sp[i].entry >= 0 && L.entry == sp[i].entry);
        // fairness: an empty road goes to whoever has waited longest; and once a truck has waited 45 s at the other end, no more
        // trucks follow in this direction
        bool otherWaits = false;
        for (auto& w : L.waiting) if (w.first != r.name && w.second.entry != sp[i].entry && now - w.second.asked < 1 && (L.users.empty() ? w.second.since < since : now - w.second.since > 45)) otherWaits = true;
        if (!same || otherWaits) { ok = false; break; }
    }
    if (!ok) {
        for (size_t i = idx; i <= k; i++) { auto& W = locks[sp[i].sec].waiting; if (!W.count(r.name)) W[r.name] = {sp[i].entry, now, now}; W[r.name].asked = now; }
        return false;
    }
    for (size_t i = idx; i <= k; i++) {
        SecLock& L = locks[sp[i].sec];
        if (L.users.empty()) L.entry = sp[i].entry;
        L.users.insert(r.name); L.waiting.erase(r.name); L.lastEnter = now; r.held.insert(sp[i].sec); r.exits[sp[i].sec] = EndOf(r.path, sp[i]);
    }
    return true;
}

// It has come off a one-lane road, and those who wait to go on at that end stand on or by its way out: the road stays its
// own until it is past them. Were it given up, the first of them would set off into it, nose to nose, and neither could move.
bool Board::PassingWaiters(const TruckRun& r, const MachineView& m, int sec) const {
    auto x = r.exits.find(sec); auto k = locks.find(sec); if (x == r.exits.end() || k == locks.end() || Dist(m.o.p, x->second) > 60) return false;
    for (auto& w : k->second.waiting) {
        if (w.first == r.name || now - w.second.asked > 2) continue;
        if (std::fabs(m.o.v) < 0.3 && r.blockedBy != w.first) continue;   // it stands, and not for them: it waits for something else, not on its way past them
        const MachineView* o = Mach(w.first); if (!o || Dist(o->o.p, m.o.p) > 60) continue;
        if (Dist(o->o.p, m.o.p) < 14) return true;
        for (double s = r.s; s < std::min(r.s + 50, r.path.Length()); s += 2) if (Dist(r.path.At(s), o->o.p) < 9) return true;
    }
    return false;
}

void Board::ReleaseLocks(TruckRun& r, bool all) {
    Geometry G = GeometryOf(Kind::Hauler); const MachineView* m0 = Mach(r.name);
    for (auto it = r.held.begin(); it != r.held.end();) {
        int sec = *it; bool keep = false;
        for (auto& sp : r.path.spans) if (sp.sec == sec && r.s < sp.s1 + G.len && (!all || (r.s > sp.s0 - 2 && r.st != Run::Idle && r.st != Run::Parked))) keep = true;   // its tail is still in; and while it stands on one and looks for another way, that road stays its own
        if (const MachineView* m = Mach(r.name); !keep && m && r.st != Run::Idle && r.st != Run::Parked) {
            bool before = false; for (auto& sp : r.path.spans) before = before || (sp.sec == sec && r.s < sp.s0 - 2);
            auto x = r.exits.find(sec); if (!before && x != r.exits.end() && Dist(m->o.p, x->second) < G.len + 3) keep = true;
        }
        if (!keep && m0 && r.st != Run::Idle && r.st != Run::Parked && PassingWaiters(r, *m0, sec)) keep = true;
        if (keep) { ++it; continue; }
        SecLock& L = locks[sec]; L.users.erase(r.name); if (L.users.empty()) L.entry = -1;
        it = r.held.erase(it);
    }
    if (all) for (auto& kv : locks) kv.second.waiting.erase(r.name);
}

}  // namespace fb
