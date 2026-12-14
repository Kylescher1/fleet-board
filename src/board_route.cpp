// Fleet Board: the road graph, routes and one-lane sections.
//
// Roads are polylines. Their points become graph nodes (points within 2.5 m of each other are one node, which is how
// two roads join: the browser snaps a new road's point onto an existing one). A ONE-LANE stretch carries traffic both
// ways but one way at a time. One-lane stretches that follow each other through plain bends (nodes with two edges)
// form a SECTION; a section ends at a junction, at a two-lane stretch, or at the road's end, which is where trucks
// can wait and pass each other. A truck must hold a section before it enters it: the section is free, or held by
// trucks going the same way (they follow each other). Sections that follow each other on a route with no room to
// wait between them (under 30 m) are taken together or not at all, so two trucks can never meet nose to nose.
#include "board.h"
#include <algorithm>
#include <cfloat>
#include <queue>

namespace fb {

V2 Path::At(double s) const {
    if (pts.empty()) return {};
    if (s <= 0) return pts.front().p;
    if (s >= pts.back().s) return pts.back().p;
    auto it = std::lower_bound(pts.begin() + 1, pts.end(), s, [](const PathPt& pt, double val) { return pt.s < val; });
    size_t i = (size_t)(it - pts.begin());
    if (i >= pts.size()) return pts.back().p;
    const PathPt &a = pts[i - 1], &b = pts[i];
    double k = b.s - a.s > 1e-9 ? (s - a.s) / (b.s - a.s) : 0;
    return a.p + (b.p - a.p) * k;
}
double Path::Project(V2 p, double from, double to, double* lateral) const {
    double best2 = DBL_MAX, bs = from;
    size_t bestIdx = 0;
    V2 bestQ{};
    bool found = false;
    size_t i0 = 0;
    if (from > 0 && pts.size() > 4) {
        auto it = std::lower_bound(pts.begin(), pts.end(), from, [](const PathPt& pt, double val) { return pt.s < val; });
        size_t idx = (size_t)(it - pts.begin());
        i0 = idx > 0 ? idx - 1 : 0;
    }
    for (size_t i = i0; i + 1 < pts.size(); i++) {
        const PathPt &a = pts[i], &b = pts[i + 1];
        if (a.s > to) break;
        if (b.s < from) continue;
        double t = SegT(a.p, b.p, p);
        V2 q = a.p + (b.p - a.p) * t;
        double s = a.s + (b.s - a.s) * t;
        if (s < from || s > to) { s = Cl(s, from, to); q = At(s); }
        double d2 = DistSq(p, q);
        if (d2 < best2) {
            best2 = d2; bs = s; bestIdx = i; bestQ = q; found = true;
        }
    }
    if (lateral) {
        if (!found) *lateral = 0;
        else {
            V2 dir = pts[bestIdx + 1].p - pts[bestIdx].p;
            double l = Len(dir);
            *lateral = l > 1e-9 ? ((p - bestQ).x * dir.z - (p - bestQ).z * dir.x) / l : 0;   // + = left of the path
        }
    }
    return bs;
}

void Board::BuildGraph() {
    graphDirty = false;
    nodes.clear(); edges.clear(); nSec = 0; secEnds.clear();
    // locks keep their section numbers only while the roads stay the same; a road edit clears them (trucks re-take)
    for (auto& kv : runs) kv.second.held.clear();
    locks.clear();
    auto nodeAt = [&](V2 p) {
        for (size_t i = 0; i < nodes.size(); i++) if (Dist(nodes[i].p, p) < 2.5) return (int)i;
        nodes.push_back(Node{p, {}}); return (int)nodes.size() - 1;
    };
    for (auto& r : roads) {
        for (size_t i = 0; i + 1 < r.pts.size(); i++) {
            int a = nodeAt(r.pts[i]), b = nodeAt(r.pts[i + 1]);
            if (a == b) continue;
            bool dup = false;
            for (int e : nodes[a].edges) if ((edges[e].a == b || edges[e].b == b)) dup = true;
            if (dup) continue;
            edges.push_back(Edge{a, b, Dist(nodes[a].p, nodes[b].p), r.oneLane});
            nodes[a].edges.push_back((int)edges.size() - 1); nodes[b].edges.push_back((int)edges.size() - 1);
        }
    }
    for (size_t e0 = 0; e0 < edges.size(); e0++) {
        if (!edges[e0].oneLane || edges[e0].sec >= 0) continue;
        int sec = nSec++; secEnds.emplace_back();
        std::vector<int> stack{(int)e0}; edges[e0].sec = sec;
        while (!stack.empty()) {
            int e = stack.back(); stack.pop_back();
            for (int n : {edges[e].a, edges[e].b}) {
                const Node& nd = nodes[n];
                int other = -1;
                if (nd.edges.size() == 2) other = nd.edges[0] == e ? nd.edges[1] : nd.edges[0];
                if (other >= 0 && edges[other].oneLane) {
                    if (edges[other].sec < 0) { edges[other].sec = sec; stack.push_back(other); }
                } else if (std::find(secEnds[sec].begin(), secEnds[sec].end(), n) == secEnds[sec].end()) secEnds[sec].push_back(n);
            }
        }
    }
    // cache each road segment's section id once here so State(true) does not rescan all edges every 2.5 s
    roadSecs.clear();
    roadSecs.reserve(roads.size());
    for (const auto& r : roads) {
        std::vector<int> secs;
        if (r.pts.size() > 1) secs.reserve(r.pts.size() - 1);
        for (size_t i = 0; i + 1 < r.pts.size(); i++) {
            int s = -1;
            for (const auto& e : edges) {
                V2 A = nodes[e.a].p, B = nodes[e.b].p;
                if ((DistSq(A, r.pts[i]) < 6.25 && DistSq(B, r.pts[i + 1]) < 6.25) ||
                    (DistSq(B, r.pts[i]) < 6.25 && DistSq(A, r.pts[i + 1]) < 6.25)) { s = e.sec; break; }
            }
            secs.push_back(s);
        }
        roadSecs.push_back(std::move(secs));
    }
}

// A route from where the truck stands to the place: onto the nearest road, along the roads, off the road onto a
// straight run-in to the place (so it arrives facing the place's heading). With no road near either end: straight.
Path Board::Route(V2 from, double heading, const Place& goal) {
    if (graphDirty) BuildGraph();
    constexpr double RUNIN = 14, NEAR = 80;
    V2 A = goal.p - Dir(goal.h) * RUNIN;
    struct Raw { V2 p; int sec; bool road2; int node; bool fixed = false; bool offRoad = false; };   // sec / road2: of the stretch from here on; fixed: never moved to the right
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
    bool direct = edges.empty() || dS > NEAR || dA > NEAR;
    std::vector<int> nodeSeq;
    bool sameEdge = false;
    if (!direct) {
        // Dijkstra from the projection of `from` to the projection of A, over the nodes. Leaving towards a node
        // behind the truck costs a turn round: 30 m more, so it keeps going the way it faces when it can.
        auto turnCost = [&](V2 p0, V2 p1) {
            if (Dist(p0, p1) < 1) return 0.0;
            return std::fabs(Wrap(HeadingOf(p1 - p0) - heading)) > 100 * DEG ? 30.0 : 0.0;
        };
        const Edge& es = edges[eS]; const Edge& ea = edges[eA];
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
        if (same <= viaA && same <= viaB) sameEdge = true;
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
            raw.push_back({PS, sec, r2, -1});
        } else {
            auto [sec, r2] = tag(eS);
            raw.push_back({PS, sec, r2, -1});
            for (size_t i = 0; i < nodeSeq.size(); i++) {
                int e = i + 1 < nodeSeq.size() ? edgeBetween(nodeSeq[i], nodeSeq[i + 1]) : eA;
                auto [s2, rr] = tag(e);
                raw.push_back({nodes[nodeSeq[i]].p, s2, rr, nodeSeq[i]});
            }
        }
        raw.push_back({PA, -1, false, -1, false, true});
        runIn(PA);
    }
    // keep right everywhere but on one-lane roads and the run-in (two trucks meeting off the roads pass each other),
    // then drop points that fall on each other
    raw.front().fixed = true;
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
        if (!out.empty() && Dist(out.back().p, r.p) < 0.5 && i + 1 < raw.size()) { if (r.node >= 0) out.back().node = r.node; out.back().sec = r.sec; out.back().road2 = r.road2; out.back().offRoad |= r.offRoad; continue; }
        if (!out.empty() && Dist(out.back().p, r.p) < 0.5) { out.back().p = r.p; continue; }
        out.push_back(r);
    }
    double s = 0;
    for (size_t i = 0; i < out.size(); i++) {
        if (i) s += Dist(out[i - 1].p, out[i].p);
        path.pts.push_back({out[i].p, s, i + 1 < out.size() ? out[i].sec : -1});
        if (out[i].offRoad) path.sOffRoad = s;
    }
    // spans: stretches of one section; the entry is the section's end it comes in by
    for (size_t i = 0; i + 1 < out.size();) {
        int sec = out[i].sec;
        if (sec < 0) { i++; continue; }
        size_t j = i; while (j + 1 < out.size() && out[j].sec == sec) j++;
        Span sp{sec, -1, path.pts[i].s, path.pts[j].s};
        const auto& ends = secEnds[sec];
        auto isEnd = [&](int n) { return n >= 0 && std::find(ends.begin(), ends.end(), n) != ends.end(); };
        if (isEnd(out[i].node)) sp.entry = out[i].node;
        else if (isEnd(out[j].node) && ends.size() == 2) sp.entry = ends[0] == out[j].node ? ends[1] : ends[0];
        else sp.entry = -2;   // it starts and ends inside the section: it takes the whole section for itself
        path.spans.push_back(sp);
        i = j;
    }
    return path;
}

// take the section at spans[idx] and every section that follows it too closely to wait between: all or none
bool Board::TryChain(TruckRun& r, size_t idx) {
    const auto& sp = r.path.spans;
    size_t k = idx;
    while (k + 1 < sp.size() && sp[k + 1].s0 - sp[k].s1 < 30) k++;
    bool ok = true;
    for (size_t i = idx; i <= k; i++) {
        SecLock& L = locks[sp[i].sec];
        if (L.users.empty() || (L.users.size() == 1 && L.users.count(r.name))) continue;
        if (L.users.count(r.name) && L.entry == sp[i].entry) continue;
        bool same = sp[i].entry >= 0 && L.entry == sp[i].entry;
        // fairness: once a truck has waited 45 s at the other end, no more trucks follow in this direction
        bool otherWaits = false;
        for (auto& w : L.waiting) if (w.first != r.name && w.second.first != sp[i].entry && now - w.second.second > 45) otherWaits = true;
        if (!same || otherWaits) { ok = false; break; }
    }
    if (!ok) {
        for (size_t i = idx; i <= k; i++) { auto& W = locks[sp[i].sec].waiting; if (!W.count(r.name)) W[r.name] = {sp[i].entry, now}; }
        return false;
    }
    for (size_t i = idx; i <= k; i++) {
        SecLock& L = locks[sp[i].sec];
        if (L.users.empty()) L.entry = sp[i].entry;
        L.users.insert(r.name); L.waiting.erase(r.name); L.lastEnter = now; r.held.insert(sp[i].sec);
    }
    return true;
}

void Board::ReleaseLocks(TruckRun& r, bool all) {
    Geometry G = GeometryOf(Kind::Hauler);
    for (auto it = r.held.begin(); it != r.held.end();) {
        int sec = *it; bool keep = false;
        if (!all) for (auto& sp : r.path.spans) if (sp.sec == sec && r.s < sp.s1 + G.len) keep = true;   // its tail is still in
        if (keep) { ++it; continue; }
        SecLock& L = locks[sec]; L.users.erase(r.name); if (L.users.empty()) L.entry = -1;
        it = r.held.erase(it);
    }
    if (all) for (auto& kv : locks) kv.second.waiting.erase(r.name);
}

}  // namespace fb
