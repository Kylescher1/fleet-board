// Fleet Board: ways drawn by hand (see manual.h). The planner side (PlanManual, run on the planning thread) and the board side:
// the commands, the plan file, and what AskRoute hands the planner for a leg.
#include "manual.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <tuple>

namespace fb {
namespace {
V2 Unit(V2 d) { double l = Len(d); return l > 1e-9 ? d * (1 / l) : V2{0, 1}; }
double Ms() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
std::vector<V2> Dedupe(const std::vector<V2>& in) { std::vector<V2> o; for (V2 p : in) if (std::isfinite(p.x) && std::isfinite(p.z) && (o.empty() || Dist(o.back(), p) > 0.3)) o.push_back(p); return o; }
double LenOf(const std::vector<V2>& l) { double s = 0; for (size_t i = 1; i < l.size(); i++) s += Dist(l[i - 1], l[i]); return s; }
// the corner at l[i]: how far it turns (rad, unsigned), and the straight there is either side for rounding it
double Turn(const std::vector<V2>& l, size_t i) { V2 a = Unit(l[i] - l[i - 1]), b = Unit(l[i + 1] - l[i]); return std::acos(Cl(Dot(a, b), -1, 1)); }
double Room(const std::vector<V2>& l, size_t i) {
    const size_t n = l.size(); double a = Dist(l[i - 1], l[i]) * (i - 1 == 0 ? 1 : 0.5), b = Dist(l[i], l[i + 1]) * (i + 1 == n - 1 ? 1 : 0.5); return std::min(a, b);
}
// where p is nearest the line: metres along it, how far off it, and the way the line goes there
double Along(const std::vector<V2>& l, V2 p, double* off, V2* dir) {
    double best = 1e18, bs = 0, s = 0; V2 bd{0, 1};
    for (size_t i = 0; i + 1 < l.size(); i++) {
        double t = SegT(l[i], l[i + 1], p), L = Dist(l[i], l[i + 1]); V2 q = l[i] + (l[i + 1] - l[i]) * t; double d = Dist(p, q);
        if (d < best) { best = d; bs = s + t * L; bd = Unit(l[i + 1] - l[i]); }
        s += L;
    }
    if (off) *off = best;
    if (dir) *dir = bd;
    return bs;
}
std::vector<V2> From(const std::vector<V2>& l, double s0, V2 start) {   // the line from s0 on, starting at `start`
    std::vector<V2> o{start}; double s = 0;
    for (size_t i = 0; i + 1 < l.size(); i++) { s += Dist(l[i], l[i + 1]); if (s > s0 + 0.5) o.push_back(l[i + 1]); }
    return o;
}
std::vector<V2> OffsetRight(const std::vector<V2>& l, double off) {   // the line moved off to its right (a lane of a two-lane road)
    std::vector<V2> o; const size_t n = l.size();
    for (size_t i = 0; i < n; i++) { V2 d = Unit(l[std::min(n - 1, i + 1)] - l[i ? i - 1 : 0]); o.push_back(l[i] + V2{-d.z, d.x} * off); }
    return o;
}
V2 AtLine(const std::vector<V2>& l, double s, V2* dir = nullptr) {   // the point s metres along the line, and its way there
    for (size_t i = 0; i + 1 < l.size(); i++) { double L = Dist(l[i], l[i + 1]); if (s <= L || i + 2 == l.size()) { if (dir) *dir = Unit(l[i + 1] - l[i]); return l[i] + (l[i + 1] - l[i]) * (L > 1e-9 ? Cl(s / L, 0, 1) : 0); } s -= L; }
    if (dir) *dir = V2{0, 1};
    return l.empty() ? V2{0, 0} : l.back();
}
double EndH(const Path& P) { double L = P.Length(); return HeadingOf(P.At(L) - P.At(std::max(0.0, L - 3))); }
PathPt Pt(V2 p) { PathPt t; t.p = t.q = p; return t; }
// s along the points again, from scratch; whatever is kept by s (the ride's caps, where it leaves the roads, the waypoints) moved with it
void Reindex(Path& P) {
    if (P.pts.empty()) return;
    std::vector<double> o, n; double s = 0;
    for (size_t i = 0; i < P.pts.size(); i++) { if (i) s += Dist(P.pts[i - 1].p, P.pts[i].p); o.push_back(P.pts[i].s); n.push_back(s); P.pts[i].s = s; }
    auto map = [&](double x) {
        if (x <= o.front()) return x - o.front() + n.front();
        for (size_t i = 1; i < o.size(); i++) if (x <= o[i]) { double k = o[i] > o[i - 1] ? (x - o[i - 1]) / (o[i] - o[i - 1]) : 0; return n[i - 1] + k * (n[i] - n[i - 1]); }
        return x - o.back() + n.back();
    };
    for (auto& r : P.ride) r.first = map(r.first);
    if (P.sOffRoad >= 0) P.sOffRoad = map(P.sOffRoad);
    for (auto& v : P.viaS) v = map(v);
    if (P.manualS >= 0) P.manualS = map(P.manualS);
    if (P.routeS0 >= 0) { P.routeS0 = map(P.routeS0); P.routeS1 = map(P.routeS1); }
}
}  // namespace

double TurnRadius(const Geometry& G, Obs::Steer s) {
    if (s == Obs::Steer::Tracks) return 3.0;
    double r = s == Obs::Steer::Wheels ? G.lf / std::sin(G.gmax) : (G.lf * std::cos(G.gmax) + G.lr) / std::sin(G.gmax);
    return Cl(r, 3.0, 17.5);
}

std::vector<V2> SmoothLine(const std::vector<V2>& in, double R) {
    std::vector<V2> l = Dedupe(in); const size_t n = l.size(); if (n < 2) return l;
    std::vector<double> t(n, 0), th(n, 0);
    for (size_t i = 1; i + 1 < n; i++) { th[i] = Turn(l, i); if (th[i] > 1e-3) t[i] = std::min(R * std::tan(std::min(th[i], 2.6) / 2), Room(l, i)); }
    std::vector<V2> o{l[0]};
    auto straight = [&](V2 a, V2 b) { double L = Dist(a, b); int k = std::max(1, (int)std::ceil(L)); for (int j = 1; j <= k; j++) o.push_back(a + (b - a) * ((double)j / k)); };
    V2 at = l[0];
    for (size_t i = 0; i + 1 < n; i++) {
        V2 a = Unit(l[i + 1] - l[i]), end = l[i + 1] - a * t[i + 1];
        if (Dist(at, end) > 0.05) straight(at, end);
        at = end;
        if (i + 2 < n && t[i + 1] > 0) {   // the arc round corner i + 1: from `end`, tangent to a, to the far side
            V2 b = Unit(l[i + 2] - l[i + 1]), nrm{a.z, -a.x}; if (Dot(nrm, b) < 0) nrm = nrm * -1;
            double r = t[i + 1] / std::tan(th[i + 1] / 2); V2 c = end + nrm * r; int k = std::max(1, (int)std::ceil(r * th[i + 1]));
            for (int j = 1; j <= k; j++) { double f = th[i + 1] * j / k; o.push_back(c + (end - c) * std::cos(f) + a * (r * std::sin(f))); }
            at = o.back();
        }
    }
    return o;
}

LineCheck CheckLine(const std::vector<V2>& in, double R, const CostGrid* g, bool rev, bool loaded) {
    LineCheck c; std::vector<V2> l = Dedupe(in); char b[300];
    if (l.size() < 2) { c.ok = false; c.why = "a path needs two points or more"; return c; }
    for (size_t i = 1; i + 1 < l.size(); i++) {
        double th = Turn(l, i); if (th < 1e-3) continue;
        if (th > 120 * DEG) { snprintf(b, sizeof b, "at point %d it turns back on itself (%.0f deg): no truck turns like that", (int)i + 1, th / DEG);
            if (c.ok) c.why = b;
            c.ok = false; c.back = true; continue;
        }
        double fit = Room(l, i) / std::tan(th / 2); c.minR = std::min(c.minR, fit);
        if (fit < R - 0.05) {
            snprintf(b, sizeof b, "the bend at point %d (%.0f deg) is too tight: there is room for a turn of %.1f m there, the trucks need %.1f m. Move its points further apart or make the bend gentler", (int)i + 1, th / DEG, fit, R);
            if (c.ok) c.why = b;
            if (!c.tightPt) { c.tightPt = (int)i + 1; c.tightFit = fit; }
            c.ok = false;
        }
    }
    if (!g) return c;
    std::vector<V2> s = SmoothLine(l, R); bool side = false; const Load ld = loaded ? Load::Full : Load::Empty;
    for (size_t i = 0; i + 1 < s.size(); i++) {
        V2 d = Unit(s[i + 1] - s[i]), p = s[i];
        if (!g->In(p, 4)) { snprintf(b, sizeof b, "at %.0f, %.0f it runs off the map", p.x, p.z); c.groundBad = true; c.warn.push_back(b); break; }
        if (const int kz = g->KeepAt(p)) { snprintf(b, sizeof b, "at %.0f, %.0f it runs into keep-out zone %s", p.x, p.z, g->KeepName(kz).c_str()); c.groundBad = true; c.warn.push_back(b); break; }
        if (g->Mul(p, d, true, ld) < 0) { snprintf(b, sizeof b, "at %.0f, %.0f nothing can drive (water, a drop, trees or too steep)", p.x, p.z); c.groundBad = true; c.warn.push_back(b); break; }
        if (!side) for (double w : {-1.4, 1.4}) if (g->Mul(p + Left(HeadingOf(d)) * w, d, true, ld) < 0) { snprintf(b, sizeof b, "at %.0f, %.0f there is little room beside it for the truck's body", p.x, p.z); c.warn.push_back(b); side = true; break; }
    }
    (void)rev;
    return c;
}

void SnapExact(Path& P, const std::vector<std::vector<V2>>& exact) {
    if (exact.empty()) return;
    bool any = false;
    for (auto& t : P.pts) {
        if (!t.road || Dist(t.p, t.q) < 1e-3) continue;
        for (auto& l : exact) { double off = 1e9; Along(l, t.q, &off, nullptr); if (off < 0.6) { t.p = t.q; any = true; break; } }
    }
    if (any) Reindex(P);
}

// ---------------------------------------------------------------------------------------------------------------
// the pieces of a leg, each planned as any route is, and the drawn lines, as one path
static RouteAnswer PlanManualOnce(const RouteAsk& q0, const Net& n, const CostGrid& g) {
    const double t0 = Ms(); const ManualAsk& M = *q0.manual; RouteAsk q = q0; q.manual = nullptr;
    RouteAnswer A; A.name = q.name; A.id = q.id;
    auto fail = [&](const std::string& why) { A.ok = false; A.why = why; A.ms = Ms() - t0; return A; };
    const double Rmin = q.radius / 1.15, wb = std::max(2.5, q.wb);
    if (!M.badEntry.empty()) return fail(M.badEntry);
    if (M.via.empty() && M.entry.size() < 2 && M.exit.size() < 2 && M.route.size() < 2) {   // exact roads only
        A = PlanRoute(q, n, g); if (A.ok) { SnapExact(A.path, M.exact); MakeSpans(A.path, n); } A.ms = Ms() - t0; return A;
    }
    Path out; out.planned = true; out.direct = true; bool first = true; V2 cur = q.from; double curH = q.h;
    std::vector<std::pair<size_t, size_t>> drawn;   // ranges of out.pts that are drawn lines (their speeds are set at the end)
    auto addPts = [&](const std::vector<V2>& l) {   // a drawn line, driven forwards from where `out` ends
        size_t i0 = out.pts.size();
        for (V2 p : l) { if (!out.pts.empty() && Dist(out.pts.back().p, p) < 0.3) continue; PathPt t = Pt(p); t.s = out.pts.empty() ? 0 : out.pts.back().s + Dist(out.pts.back().p, p); out.pts.push_back(t); }
        drawn.push_back({i0 ? i0 - 1 : 0, out.pts.size()});
    };
    // the drawn way in, as it will be driven
    std::vector<V2> entry; const bool rev = M.entryRev;
    double entryFrom = -1, entryH = 0; V2 entryAt{0, 0};   // it comes onto the drawn way in this far along it (-1: at its start)
    if (M.entry.size() >= 2) {
        LineCheck c = CheckLine(M.entry, Rmin * (rev ? 1.1 : 1.0), &g, rev, q.loaded);
        if (!c.ok) return fail("its entry path: " + c.why);
        if (c.groundBad) return fail("its entry path: " + c.warn.back());
        entry = SmoothLine(M.entry, q.radius);
        // already on it (forwards): the rest of it, from where it is
        double off = 9; V2 d; double s = Along(entry, q.from, &off, &d), L = LenOf(entry);
        if (!rev && off < 2.5 && s > 2 && L - s > 2 && std::fabs(Wrap(HeadingOf(d) - q.h)) < 35 * DEG) {
            addPts(From(entry, s, q.from)); out.manualS = 0; out.direct = false;
            for (auto& t : out.pts) t.v = 99;
            MakeSpans(out, n); A.ok = true; A.path = std::move(out); A.ms = Ms() - t0; return A;
        }
        // By it and facing along it, but not on it: beside it, or its first point beside or behind it (a truck called from a waiting
        // spot that stands a little past where the line was started). Onto it further along, forwards. To its first point it would
        // have to back up or turn round. Live 23 Dec, Load 1: the first point 1 m along and 2 m to the side of a truck at waiting
        // spot 1: "cannot get onto the drawn way in", then its own way: 41 m and a turn in 5 goes to a mark 21 m ahead
        if (!rev && M.via.empty() && M.route.size() < 2 && off < 8 && L - s > 6 && std::fabs(Wrap(HeadingOf(d) - q.h)) < 50 * DEG && (s > 0.01 || Dist(q.from, entry[0]) < 12)) {
            bool onExit = false; if (M.exit.size() >= 2) { double eo = 9; Along(M.exit, q.from, &eo, nullptr); onExit = eo < 3; }   // (leaving a place by its drawn way out: that first)
            if (!onExit) for (double lead : {5.0, 8.0, 12.0, 16.0, 22.0}) {
                const double sj = s + lead; if (L - sj < 1.5) break;
                V2 dj; const V2 pj = AtLine(entry, sj, &dj);
                RouteAsk b = q; b.to = pj; b.toH = HeadingOf(dj); b.hasH = true; b.backFirst = false; b.mustBack = false;
                RouteAnswer P = PlanRoute(b, n, g);
                if (!P.ok || P.path.back > 0 || !P.path.backOut.empty() || !P.path.turn.empty() || !P.path.backIn.empty() || P.path.Length() > Dist(q.from, pj) * 1.4 + 3) continue;
                entryFrom = sj; entryAt = pj; entryH = HeadingOf(dj); break;
            }
        }
    }
    // the drawn way out, when it stands on it
    if (M.exit.size() >= 2) {
        LineCheck c = CheckLine(M.exit, Rmin * (M.exitRev ? 1.1 : 1.0), &g, M.exitRev, q.loaded);
        if (!c.ok) return fail("the exit path of " + M.exitPlace + ": " + c.why);
        if (c.groundBad) return fail("the exit path of " + M.exitPlace + ": " + c.warn.back());
        std::vector<V2> L = SmoothLine(M.exit, q.radius);
        V2 me = M.exitRev ? q.from - Dir(q.h) * wb : q.from; double off = 9; V2 d; double s = Along(L, me, &off, &d), len = LenOf(L);
        double want = M.exitRev ? q.h + PI : q.h;
        if (off < 3 && len - s > 2 && std::fabs(Wrap(HeadingOf(d) - want)) < 45 * DEG) {
            std::vector<V2> rest = From(L, s, me);
            if (!M.exitRev) { addPts(rest); cur = rest.back(); curH = HeadingOf(rest.back() - rest[rest.size() - 2]); }
            else {
                out.backOut = rest; out.back = LenOf(rest);
                double h = HeadingOf(rest[rest.size() - 2] - rest.back()); cur = rest.back() + Dir(h) * wb; curH = h;
            }
            first = false; out.direct = false;
        }
    }
    // the pieces: to each waypoint, then to the place (or to where its entry path starts). A drawn route instead of the waypoints:
    // to where it joins it, along it, and from its end on to the place
    struct Target { V2 p; double h = 0; bool hasH = false, via = false; std::string name; };
    Target fin{q0.to, q0.toH, q0.hasH, false, ""};
    if (!entry.empty()) {
        V2 e0 = entry[0], e1 = entry[std::min<size_t>(2, entry.size() - 1)];
        if (!rev && entryFrom >= 0) fin = {entryAt, entryH, true, false, "its entry path"};
        else if (!rev) fin = {e0, HeadingOf(e1 - e0), true, false, "the start of its entry path"};
        else { double h = HeadingOf(e0 - e1); fin = {e0 + Dir(h) * (wb + 1), h, true, false, "the start of its entry path"}; }
    }
    std::string err;
    auto go = [&](const Target& t, bool last) {   // a planned piece from where `out` ends to t
        RouteAsk b = q; b.from = cur; b.h = curH; b.to = t.p; b.toH = t.h; b.hasH = t.hasH; b.backFirst = last && entry.empty() && q.backFirst;
        if (!first) { b.noBackOut = true; b.mustBack = false; }
        if (Dist(cur, t.p) < 1.5 && (!t.hasH || std::fabs(Wrap(curH - t.h)) < 15 * DEG)) { if (t.via) out.viaS.push_back(out.Length()); return true; }   // there already
        RouteAnswer P = PlanRoute(b, n, g);
        std::string what = t.via ? "on the way to " + t.name : t.name.empty() ? "" : "on the way to " + t.name;
        if (!P.ok) { err = what.empty() ? P.why : what + ": " + P.why; return false; }
        if (!first && (P.path.back > 0 || !P.path.backOut.empty() || !P.path.turn.empty())) { err = (what.empty() ? std::string("from the last point it must pass") : what) + ": it would have to back up or turn round on the way, and it cannot do that half way"; return false; }
        if ((!last || !entry.empty()) && !P.path.backIn.empty()) { err = what + ": it cannot get there facing the way it should"; return false; }
        SnapExact(P.path, M.exact);
        if (first) { out.back = P.path.back; out.backOut = P.path.backOut; out.turn = P.path.turn; }
        const double off0 = out.pts.empty() ? 0 : out.pts.back().s; size_t i0 = 0;
        if (!out.pts.empty() && !P.path.pts.empty() && Dist(out.pts.back().p, P.path.pts[0].p) < 0.5) i0 = 1;
        for (size_t i = i0; i < P.path.pts.size(); i++) { PathPt t2 = P.path.pts[i]; t2.s = out.pts.empty() ? 0 : out.pts.back().s + Dist(out.pts.back().p, t2.p); out.pts.push_back(t2); }
        for (auto& r : P.path.ride) out.ride.push_back({r.first + off0, r.second});
        if (P.path.sOffRoad >= 0) out.sOffRoad = P.path.sOffRoad + off0;
        out.direct = out.direct && P.path.direct;
        if (last) out.backIn = P.path.backIn;
        if (t.via) out.viaS.push_back(out.Length());
        cur = out.pts.back().p; curH = t.hasH ? t.h : EndH(out); first = false;
        return true;
    };
    std::vector<V2> RL;   // the drawn route as it is driven: rounded, cut back near the places, to the right of it on two lanes
    if (M.route.size() >= 2) {
        char b[200]; const std::string rn = "its job's drawn route";
        LineCheck c = CheckLine(M.route, Rmin, &g, false, q.loaded);
        if (!c.ok) return fail(rn + ": " + c.why);
        if (c.groundBad) return fail(rn + ": " + c.warn.front());
        RL = SmoothLine(M.route, q.radius);
        for (auto& a : q.avoid) if (a.ground) { double off = 9; Along(RL, a.first, &off, nullptr); if (off < 3) { snprintf(b, sizeof b, "%s: a truck got stuck on it at %.0f, %.0f", rn.c_str(), a.first.x, a.first.z); return fail(b); } }
        if (M.routeTwo) RL = OffsetRight(RL, q.laneOffset);
        size_t k0 = 0, k1 = RL.size();   // (the planner takes it from a little way off each place: room to turn out of it, and into it)
        if (std::isfinite(M.routeFrom.x)) while (k0 < RL.size() && Dist(RL[k0], M.routeFrom) < 10) k0++;
        while (k1 > k0 && Dist(RL[k1 - 1], fin.p) < 15) k1--;
        RL = k1 > k0 ? std::vector<V2>(RL.begin() + k0, RL.begin() + k1) : std::vector<V2>();
        if (RL.size() < 2 || LenOf(RL) < 8) RL.clear();
    }
    double sJoin = 0;
    if (!RL.empty()) {
        // where it joins it: on ahead when it is by it already (never back along it to its start), its start when it has not got to it
        // yet; past it, or by its end (from a stand by the place, say): the rest of the way is the planner's
        double off = 1e9; V2 d; double s = Along(RL, cur, &off, &d), L = LenOf(RL); const double dh = std::fabs(Wrap(HeadingOf(d) - curH));
        bool onIt = false;
        if (off < 3 && L - s > 3 && dh < 40 * DEG) { sJoin = s; onIt = true; }
        else if (off < 25 && L - s > 30) sJoin = s + 20;
        else if (off >= 25 && Dist(cur, RL.front()) < Dist(cur, RL.back()) && Dist(cur, RL.front()) < Dist(cur, fin.p)) sJoin = 0;
        else RL.clear();
        if (!RL.empty() && !onIt) { V2 dj; V2 pj = AtLine(RL, sJoin, &dj); if (!go({pj, HeadingOf(dj), true, false, "its drawn route"}, false)) return fail(err); }
    }
    if (!RL.empty()) {
        out.routeS0 = out.Length(); addPts(From(RL, sJoin, out.pts.empty() ? cur : out.pts.back().p)); out.routeS1 = out.Length();
        cur = RL.back(); curH = HeadingOf(RL.back() - RL[RL.size() - 2]); first = false;
        if (!go(fin, true)) return fail(err);
    } else {
        std::vector<Target> ts;
        for (auto& v : M.via) ts.push_back({v.p, v.h, v.hasH, true, v.name});
        ts.push_back(fin);
        for (size_t k = 0; k < ts.size(); k++) if (!go(ts[k], k + 1 == ts.size())) return fail(err);
    }
    // the drawn way in
    if (!entry.empty()) {
        out.manualS = out.Length();
        if (!rev && entryFrom >= 0) addPts(From(entry, entryFrom, entryAt));
        else if (!rev) addPts(entry);
        else {   // backing: the back axle leads, from the stop on its first point to a wheelbase past the mark (the front then on it)
            auto& L = out.backIn; L.clear(); V2 d0 = Dir(curH);
            for (double s = wb + 1; s > 0.5; s -= 1) L.push_back(entry[0] + d0 * s);
            for (V2 p : entry) L.push_back(p);
            V2 d = Dir(q0.toH); for (double s = 1; s < wb; s += 1) L.push_back(q0.to - d * s); L.push_back(q0.to - d * wb);
        }
    }
    // how fast along the drawn lines: by the bend over 5 m, as planned routes are
    for (auto& r : drawn) for (size_t i = r.first; i < r.second && i < out.pts.size(); i++) {
        PathPt& t = out.pts[i]; V2 a = out.At(t.s - 5), c = out.At(t.s + 5); double L = out.Length();
        double k = t.s > 4 && t.s < L - 4 ? std::fabs(Wrap(HeadingOf(c - t.p) - HeadingOf(t.p - a))) / 5 : 0; t.v = Cl(std::sqrt(1.3 / std::max(k, 1e-3)), 2, 99);
    }
    if (out.pts.size() < 2) { V2 p = out.pts.empty() ? q.from : out.pts.back().p; out.pts.clear(); PathPt a = Pt(p), b = Pt(p + Dir(curH) * 0.5); b.s = 0.5; out.pts = {a, b}; }
    out.viaFrom = M.viaFrom; MakeSpans(out, n);
    A.ok = true; A.why.clear(); A.path = std::move(out); A.ms = Ms() - t0; return A;
}

// a job's drawn route that cannot be driven this time (the ground under it, a truck stuck on it, no way onto it or on from it): the
// planner's own way instead, and a line in the log saying why
static RouteAnswer PlanManualLeg(const RouteAsk& q0, const Net& n, const CostGrid& g) {
    if (q0.manual->route.size() < 2) return PlanManualOnce(q0, n, g);
    RouteAnswer A = PlanManualOnce(q0, n, g); if (A.ok) return A;
    auto M = std::make_shared<ManualAsk>(*q0.manual); M->route.clear(); RouteAsk q = q0; q.manual = M;
    RouteAnswer B = PlanManualLeg(q, n, g); B.ms += A.ms;
    B.note = "leaves the drawn route of " + q0.manual->routeName + " to the planner this time: " + A.why;
    return B;
}
// A drawn way in or out too tight for this truck was left out (Board::ManualFor): when its own way fails too, both are said
RouteAnswer PlanManual(const RouteAsk& q0, const Net& n, const CostGrid& g) {
    if (!q0.manual || !q0.manual->Any()) return PlanRoute(q0, n, g);
    RouteAnswer A = PlanManualLeg(q0, n, g);
    // No way to the start of the drawn way in from where it stands (it would have to back onto it, or turn round half way): its own
    // way in this time, and a line in the log. Live 22 Dec, Load 1: three trucks stood by the place at once, the one whose turn it
    // was among them, each "cannot get to Load 1: on the way to the start of its entry path", tried again every 30 s
    if (!A.ok && q0.manual->ownOk && q0.manual->entry.size() >= 2 && A.why.rfind("on the way to the start of its entry path", 0) == 0) {
        auto M = std::make_shared<ManualAsk>(*q0.manual); M->entry.clear(); M->ownOk = false;
        RouteAsk q = q0; q.manual = M; q.to = M->ownTo; q.toH = M->ownToH; q.hasH = M->ownHasH; q.backFirst = M->ownBackFirst;
        RouteAnswer B = PlanManualLeg(q, n, g);
        if (B.ok) { B.ms += A.ms; B.entryNote = "cannot get onto the drawn way in to " + q0.manual->place + " from where it stands (" + A.why.substr(43) + "): comes its own way this time"; return B; }
    }
    if (!A.ok && !q0.manual->tight.empty()) A.why += " (and " + q0.manual->tight + ")";   // (after the planner's: its reason is read from the front)
    return A;
}

std::vector<V2> RouteLine(const std::vector<V2>& drawn, double R) {
    std::vector<V2> l = SmoothLine(drawn, R), o; if (l.size() < 2) return l;
    double since = 0; o.push_back(l[0]);
    for (size_t i = 1; i < l.size(); i++) { since += Dist(l[i - 1], l[i]); if (since >= 3 || i + 1 == l.size()) { o.push_back(l[i]); since = 0; } }
    return o;
}

// ---------------------------------------------------------------------------------------------------------------
// the board side
static Json PtsJ(const std::vector<V2>& l) { Json a = Json::Arr(); for (V2 p : l) { Json q = Json::Arr(); q.Push(std::round(p.x * 100) / 100); q.Push(std::round(p.z * 100) / 100); a.Push(q); } return a; }
static std::vector<V2> PtsFrom(const Json& a) {
    std::vector<V2> l; for (size_t i = 0; i < a.Size() && l.size() < 200; i++) { V2 p{a[i][(size_t)0].Num(), a[i][(size_t)1].Num()}; if (std::isfinite(p.x) && std::isfinite(p.z) && (l.empty() || Dist(l.back(), p) > 0.3)) l.push_back(p); }
    return l;
}
void ReadPlacePaths(Place& x, const Json& q) { x.entry = PtsFrom(q["entry"]); x.exit = PtsFrom(q["exit"]); x.entryRev = q["entryRev"].Bool(); x.exitRev = q["exitRev"].Bool(); if (x.entry.size() < 2) x.entry.clear(); if (x.exit.size() < 2) x.exit.clear(); }
static double HaulerR() { return TurnRadius(GeometryOf(Kind::Hauler), Obs::Steer::Hinge); }
static std::vector<V2> Moved(const std::vector<V2>& l, V2 o, double oh, V2 p, double h) {   // a line kept with its place as that is moved and turned
    std::vector<V2> r; double a = h - oh, c = std::cos(a), s = std::sin(a);
    for (V2 q : l) { V2 d = q - o; V2 e{d.x * c + d.z * s, -d.x * s + d.z * c}; r.push_back(p + e); }   // (turning by a about the old place: Dir(oh) goes to Dir(h))
    return r;
}

void Board::PlacePathsMoved(Place& pl, V2 oldP, double oldH) {
    if (Dist(oldP, pl.p) < 1e-6 && std::fabs(Wrap(oldH - pl.h)) < 1e-9) return;
    if (!pl.entry.empty()) pl.entry = Moved(pl.entry, oldP, oldH, pl.p, pl.h);
    if (!pl.exit.empty()) pl.exit = Moved(pl.exit, oldP, oldH, pl.p, pl.h);
}
std::string Board::ManualPlaceRead(Place& pl, const Json& c, V2 oldP, double oldH, std::vector<std::string>& warn) {
    const bool moved = Dist(oldP, pl.p) > 1e-6 || std::fabs(Wrap(oldH - pl.h)) > 1e-9;
    if (moved && !c.Has("entry") && !pl.entry.empty()) pl.entry = Moved(pl.entry, oldP, oldH, pl.p, pl.h);
    if (moved && !c.Has("exit") && !pl.exit.empty()) pl.exit = Moved(pl.exit, oldP, oldH, pl.p, pl.h);
    if (c.Has("entryRev")) pl.entryRev = c["entryRev"].Bool();
    if (c.Has("exitRev")) pl.exitRev = c["exitRev"].Bool();
    const double R = HaulerR(); char b[200];
    if (c.Has("entry")) {
        std::vector<V2> l = c["entry"].t == Json::ARR ? PtsFrom(c["entry"]) : std::vector<V2>();
        if (l.size() == 1) return "an entry path needs two points or more";
        if (l.size() >= 2) {
            if (Dist(l.back(), pl.p) > 8) { snprintf(b, sizeof b, "an entry path ends on its place's mark: this one ends %.0f m from it", Dist(l.back(), pl.p)); return b; }
            l.back() = pl.p; if (l.size() >= 2 && Dist(l[l.size() - 2], pl.p) < 0.5) l.erase(l.end() - 2);
            if (l.size() < 2) return "an entry path needs two points or more";
        }
        if (l.size() >= 2) { LineCheck k = CheckLine(l, R * (pl.entryRev ? 1.1 : 1.0), nullptr, pl.entryRev, false); if (!k.ok) return "entry path: " + k.why; }
        pl.entry = l;
        if (l.size() >= 2) {   // the place faces the way its path comes in (backing: away from it), so the truck stands straight on the mark
            double h = pl.entryRev ? HeadingOf(l[l.size() - 2] - l.back()) : HeadingOf(l.back() - l[l.size() - 2]);
            if (std::fabs(Wrap(h - pl.h)) > 1 * DEG) { pl.exit = pl.exit.empty() || c.Has("exit") ? pl.exit : Moved(pl.exit, pl.p, pl.h, pl.p, h); pl.h = Wrap(h); }
        }
    }
    if (c.Has("exit")) {
        std::vector<V2> l = c["exit"].t == Json::ARR ? PtsFrom(c["exit"]) : std::vector<V2>();
        if (l.size() == 1) return "an exit path needs two points or more";
        if (l.size() >= 2) {
            if (Dist(l.front(), pl.p) > 8) { snprintf(b, sizeof b, "an exit path starts on its place's mark: this one starts %.0f m from it", Dist(l.front(), pl.p)); return b; }
            l.front() = pl.p; if (l.size() >= 2 && Dist(l[1], pl.p) < 0.5) l.erase(l.begin() + 1);
            if (l.size() < 2) return "an exit path needs two points or more";
            LineCheck k = CheckLine(l, R * (pl.exitRev ? 1.1 : 1.0), nullptr, pl.exitRev, false); if (!k.ok) return "exit path: " + k.why;
        }
        pl.exit = l;
    }
    // what is worth saying, the ground included
    if (pl.entry.size() >= 2) {
        LineCheck k = CheckLine(pl.entry, R * (pl.entryRev ? 1.1 : 1.0), ground.get(), pl.entryRev, false); for (auto& w : k.warn) warn.push_back("entry path: " + w);
        double last = Dist(pl.entry.back(), pl.entry[pl.entry.size() - 2]); if (last < 8) { snprintf(b, sizeof b, "entry path: its last stretch is %.0f m: with less than 8 m straight before the mark the truck may stand crooked", last); warn.push_back(b); }
    }
    if (pl.exit.size() >= 2) {
        LineCheck k = CheckLine(pl.exit, R * (pl.exitRev ? 1.1 : 1.0), ground.get(), pl.exitRev, false); for (auto& w : k.warn) warn.push_back("exit path: " + w);
        double h = HeadingOf(pl.exit[1] - pl.exit[0]), want = pl.exitRev ? pl.h + PI : pl.h;
        if (std::fabs(Wrap(h - want)) > 30 * DEG) warn.push_back(std::string("exit path: it starts ") + (pl.exitRev ? "backing" : "forwards") + " at an angle to the way trucks stand there: they cannot follow its first metres");
    }
    return "";
}
void Board::ManualPlaceJ(const Place& p, Json& o) const {
    if (p.entry.size() >= 2) { o.Set("entry", PtsJ(p.entry)); o.Set("entryRev", p.entryRev); }
    if (p.exit.size() >= 2) { o.Set("exit", PtsJ(p.exit)); o.Set("exitRev", p.exitRev); }
}
// a drawn way too tight for a truck that turns no tighter than rmin (backing: 10% more), though it can be driven by tighter ones: such a
// truck goes its own way instead (ManualFor), and the place's card says so
static bool TooTight(const std::vector<V2>& l, bool rev, double rmin, LineCheck& c) {
    c = CheckLine(l, rmin * (rev ? 1.1 : 1.0), nullptr, rev, false); return !c.ok && !c.back && c.tightPt > 0;
}
bool OwnWayIn(const Place& p, const Obs& o) { LineCheck c; return p.entry.size() >= 2 && TooTight(p.entry, p.entryRev, PlanRadius(o) / 1.15, c); }
void Board::ManualPlaceState(const Place& p, Json& o) const {
    if (p.entry.size() < 2 && p.exit.size() < 2) return;
    const double R = HaulerR(); Json w = Json::Arr();
    if (p.entry.size() >= 2) { LineCheck k = CheckLine(p.entry, R * (p.entryRev ? 1.1 : 1.0), ground.get(), p.entryRev, false); if (!k.ok) w.Push("entry path: " + k.why); for (auto& x : k.warn) w.Push("entry path: " + x); }
    if (p.exit.size() >= 2) { LineCheck k = CheckLine(p.exit, R * (p.exitRev ? 1.1 : 1.0), ground.get(), p.exitRev, false); if (!k.ok) w.Push("exit path: " + k.why); for (auto& x : k.warn) w.Push("exit path: " + x); }
    // the trucks on a job that uses it, each with its own turn: one that cannot follow a drawn way goes its own way there
    for (auto& kv : runs) {
        const TruckRun& r = kv.second; const Job* j = nullptr; for (auto& x : jobs) if (x.id == r.job) j = &x;
        if (r.goal != p.id && !(j && (j->load == p.id || j->dump == p.id))) continue;
        auto m = mach.find(kv.first); if (m == mach.end()) continue;
        const double rmin = PlanRadius(m->second.o) / 1.15; char b[300]; LineCheck c;
        if (p.entry.size() >= 2 && TooTight(p.entry, p.entryRev, rmin, c)) {
            snprintf(b, sizeof b, "entry path: the way in is too tight for %s (%.1f m, needs %.1f m): it comes its own way in. Move point %d out or delete it", kv.first.c_str(), c.tightFit, rmin * (p.entryRev ? 1.1 : 1.0), c.tightPt);
            w.Push(b);
        }
        if (p.exit.size() >= 2 && TooTight(p.exit, p.exitRev, rmin, c)) {
            snprintf(b, sizeof b, "exit path: the way out is too tight for %s (%.1f m, needs %.1f m): it leaves its own way. Move point %d out or delete it", kv.first.c_str(), c.tightFit, rmin * (p.exitRev ? 1.1 : 1.0), c.tightPt);
            w.Push(b);
        }
    }
    o.Set("pathWarn", w);
}
void Board::ManualJobJ(const Job& j, Json& o) const {
    auto ids = [](const std::vector<int>& v) { Json a = Json::Arr(); for (int i : v) a.Push(i); return a; };
    if (!j.viaLoad.empty()) o.Set("viaLoad", ids(j.viaLoad));
    if (!j.viaDump.empty()) o.Set("viaDump", ids(j.viaDump));
    if (j.route.Any()) {
        Json r = Json::Obj(); if (j.route.toDump.size() >= 2) r.Set("toDump", PtsJ(j.route.toDump)); if (j.route.toLoad.size() >= 2) r.Set("toLoad", PtsJ(j.route.toLoad));
        r.Set("both", j.route.both); r.Set("twoLane", j.route.twoLane); o.Set("route", r);
    }
}
void Board::ManualJobFrom(Job& j, const Json& q) const {
    for (auto [k, v] : {std::make_pair("viaLoad", &j.viaLoad), std::make_pair("viaDump", &j.viaDump)}) { v->clear(); for (size_t i = 0; i < q[k].Size() && v->size() < 16; i++) if (int id = (int)q[k][i].Num(); id > 0) v->push_back(id); }
    j.route = Job::Route(); const Json& r = q["route"];
    if (r.t == Json::OBJ) {
        j.route.toDump = PtsFrom(r["toDump"]); j.route.toLoad = PtsFrom(r["toLoad"]); j.route.both = r["both"].Bool(); j.route.twoLane = r["twoLane"].Bool();
        if (j.route.toDump.size() < 2) j.route.toDump.clear();
        if (j.route.toLoad.size() < 2) j.route.toLoad.clear();
    }
}
// job.set's route: {toDump: [[x, z]...] or null, toLoad: ..., both, twoLane}; the keys given are set, the rest kept; null: no route
static std::string ReadRoute(Job::Route& nr, const Json& R) {
    if (R.t == Json::NUL) { nr = Job::Route(); return ""; }
    if (R.t != Json::OBJ) return "route: {toDump: [[x, z], ...], toLoad: [...], both: true or false, twoLane: true or false}, or null";
    for (auto [k, l, what] : {std::make_tuple("toDump", &nr.toDump, "the route to the dump"), std::make_tuple("toLoad", &nr.toLoad, "the route back to the load")}) {
        if (!R.Has(k)) continue;
        if (R[k].t == Json::NUL) { l->clear(); continue; }
        if (R[k].t != Json::ARR) return std::string(what) + ": a list of [x, z] points, or null";
        if (R[k].Size() > 200) return std::string(what) + ": 200 points at most";
        for (size_t i = 0; i < R[k].Size(); i++) if (R[k][i].Size() < 2 || !std::isfinite(R[k][i][(size_t)0].Num()) || !std::isfinite(R[k][i][(size_t)1].Num())) return std::string(what) + ": point " + std::to_string(i + 1) + " is not [x, z]";
        std::vector<V2> p = PtsFrom(R[k]);
        if (p.empty() && R[k].Size() == 0) { l->clear(); continue; }
        if (p.size() < 2) return std::string(what) + ": two points or more";
        LineCheck c = CheckLine(p, HaulerR(), nullptr, false, false); if (!c.ok) return std::string(what) + ": " + c.why;
        *l = p;
    }
    if (R.Has("both")) nr.both = R["both"].Bool();
    if (R.Has("twoLane")) nr.twoLane = R["twoLane"].Bool();
    return "";
}
std::string Board::ManualJobRead(Job& j, const Json& c) {
    if (c.Has("route")) {
        Job::Route nr = j.route; if (std::string e = ReadRoute(nr, c["route"]); !e.empty()) return e;
        auto same = [](const std::vector<V2>& a, const std::vector<V2>& b) { if (a.size() != b.size()) return false; for (size_t i = 0; i < a.size(); i++) if (Dist(a[i], b[i]) > 1e-6) return false; return true; };
        const bool changed = !same(nr.toDump, j.route.toDump) || !same(nr.toLoad, j.route.toLoad) || nr.both != j.route.both || nr.twoLane != j.route.twoLane;
        j.route = nr;
        if (changed) { j.routeWarnGen = -1; RoadsChanged(); for (auto& kv : runs) if (kv.second.job == j.id) kv.second.routeOff = false; }   // (its roads in the net; and a new try at it)
    }
    for (auto [k, v] : {std::make_pair("viaLoad", &j.viaLoad), std::make_pair("viaDump", &j.viaDump)}) {
        if (!c.Has(k)) continue;
        std::vector<int> ids;
        for (size_t i = 0; i < c[k].Size(); i++) {
            int id = (int)c[k][i].Num(); bool known = false; for (auto& w : ways) if (w.id == id) known = true;
            if (!known) return std::string(k) + ": no waypoint " + std::to_string(id);
            if (ids.size() >= 16) return "16 waypoints a leg at most";
            ids.push_back(id);
        }
        *v = ids;
    }
    return "";
}
void Board::ManualJobState(const Job& j, Json& o) const {
    if (!j.route.Any()) return;
    if (j.routeWarnGen != groundGen || !ground) {   // (looked at again when the ground is new)
        j.routeWarn.clear(); j.routeWarnGen = groundGen; const double R = HaulerR(); char b[200];
        for (int leg = 0; leg < 2; leg++) {
            const std::vector<V2>& l = leg ? j.route.Back() : j.route.toDump; if (l.size() < 2) continue;
            const std::string name = leg ? (j.route.both ? "the way back (the same route)" : "the route back to the load") : "the route to the dump";
            LineCheck k = CheckLine(l, R, ground.get(), false, !leg);
            if (!k.ok) j.routeWarn.push_back(name + ": " + k.why);
            for (auto& w : k.warn) j.routeWarn.push_back(name + ": " + w);
            if (!ground) continue;
            Path P; double s = 0; std::vector<V2> sm = SmoothLine(l, R * 1.15);
            for (size_t i = 0; i < sm.size(); i++) { if (i) s += Dist(sm[i - 1], sm[i]); PathPt t; t.p = t.q = sm[i]; t.s = s; P.pts.push_back(t); }
            RouteLook lk = LookAt(P, *ground); const double steep = leg ? 0.20 : 0.12;
            if (lk.up > steep) { snprintf(b, sizeof b, "%s: it climbs %.0f%% at its steepest (%s)", name.c_str(), 100 * lk.up, leg ? "steep even empty" : "steep for a full truck: slow, it may spill or stall"); j.routeWarn.push_back(b); }
            if (lk.cross > 0.15) { snprintf(b, sizeof b, "%s: it leans %.0f%% sideways at the worst", name.c_str(), 100 * lk.cross); j.routeWarn.push_back(b); }
            if (lk.bog >= 3) { snprintf(b, sizeof b, "%s: %.0f m of it on soft ground", name.c_str(), lk.bog); j.routeWarn.push_back(b); }
        }
    }
    Json w = Json::Arr(); for (auto& x : j.routeWarn) w.Push(x); o.Set("routeWarn", w);
}
void Board::ManualRoads(std::vector<RoadIn>& in) const {
    const double R = HaulerR() * 1.15;
    for (auto& j : jobs) for (const std::vector<V2>* l : {&j.route.toDump, j.route.both ? nullptr : &j.route.toLoad})
        if (l && l->size() >= 2) in.push_back(RoadIn{RouteLine(*l, R), j.route.twoLane ? 2 : 1, true});
}
Json Board::WaysJ() const {
    Json a = Json::Arr();
    for (auto& w : ways) { Json x = Json::Obj(); x.Set("id", w.id); x.Set("name", w.name); x.Set("x", w.p.x); x.Set("z", w.p.z); x.Set("h", w.hasH ? Json(Wrap(w.h) / DEG) : Json()); if (w.bay) x.Set("bay", true); a.Push(x); }
    return a;
}
void Board::ManualToPlan(Json& plan) const { if (!ways.empty()) plan.Set("waypoints", WaysJ()); }
void Board::ManualFromPlan(const Json& plan) {
    ways.clear();
    for (size_t i = 0; i < plan["waypoints"].Size(); i++) {
        const Json& q = plan["waypoints"][i]; Waypoint w; w.id = (int)q["id"].Num(); w.p = {q["x"].Num(), q["z"].Num()};
        if (w.id <= 0 || !std::isfinite(w.p.x) || !std::isfinite(w.p.z)) continue;
        w.name = q["name"].Str("W").substr(0, 40); w.hasH = q["h"].t == Json::NUM && std::isfinite(q["h"].Num()); w.h = w.hasH ? Wrap(q["h"].Num() * DEG) : 0; w.bay = q["bay"].Bool();
        ways.push_back(w); nextId = std::max(nextId, w.id + 1);
    }
    for (auto& j : jobs) for (auto* v : {&j.viaLoad, &j.viaDump}) v->erase(std::remove_if(v->begin(), v->end(), [&](int id) { for (auto& w : ways) if (w.id == id) return false; return true; }), v->end());
}

static Json MOk() { Json o = Json::Obj(); o.Set("ok", true); return o; }
static Json MErr(const std::string& e) { Json o = Json::Obj(); o.Set("ok", false); o.Set("error", e); return o; }
Json Board::ManualCommand(const std::string& op, const Json& c) {
    if (op == "way.set") {
        Waypoint* w = nullptr; for (auto& x : ways) if (c.Has("id") && x.id == (int)c["id"].Num()) w = &x;
        if (!w && c.Has("id")) return MErr("no such waypoint");
        if (!w) {
            V2 p{c["x"].Num(), c["z"].Num()}; if (!c.Has("x") || !c.Has("z") || !std::isfinite(p.x) || !std::isfinite(p.z)) return MErr("x and z are needed");
            Waypoint n; n.id = nextId++; n.p = p;
            for (int k = 1;; k++) { std::string s = "W" + std::to_string(k); bool used = false; for (auto& x : ways) if (x.name == s) used = true; if (!used) { n.name = s; break; } }
            ways.push_back(n); w = &ways.back();
        } else if (c.Has("x") && c.Has("z")) { V2 p{c["x"].Num(), c["z"].Num()}; if (std::isfinite(p.x) && std::isfinite(p.z)) { if (w->bay && Dist(p, w->p) > 0.1) RoadsChanged(); w->p = p; } }
        if (c.Has("bay") && c["bay"].Bool() != w->bay) { w->bay = c["bay"].Bool(); RoadsChanged(); if (w->bay) Log(0, "%s: a passing place, the road by it is two lanes for %.0f m", w->name.c_str(), 2 * BAY_MARK); }
        if (c.Has("h")) { w->hasH = c["h"].t == Json::NUM && std::isfinite(c["h"].Num()); w->h = w->hasH ? Wrap(c["h"].Num() * DEG) : 0; }
        if (c.Has("name") && !c["name"].Str().empty()) w->name = c["name"].Str().substr(0, 40);
        Json o = MOk(); o.Set("id", w->id); return o;
    }
    if (op == "way.del") {
        int id = (int)c["id"].Num(); size_t n = ways.size(); for (auto& w : ways) if (w.id == id && w.bay) RoadsChanged();   // (a passing place: the road is as its ground has it again)
        ways.erase(std::remove_if(ways.begin(), ways.end(), [&](const Waypoint& w) { return w.id == id; }), ways.end());
        if (n == ways.size()) return MErr("no such waypoint");
        for (auto& j : jobs) for (auto* v : {&j.viaLoad, &j.viaDump}) v->erase(std::remove(v->begin(), v->end(), id), v->end());
        return MOk();
    }
    if (op == "path.check") {   // a line being drawn: can it be driven? (rev: backing along it)
        std::vector<V2> l = PtsFrom(c["pts"]); const bool rev = c["rev"].Bool(); LineCheck k = CheckLine(l, HaulerR() * (rev ? 1.1 : 1.0), ground.get(), rev, false);
        Json o = MOk(); o.Set("good", k.ok && !k.groundBad); o.Set("why", k.why); Json w = Json::Arr(); for (auto& x : k.warn) w.Push(x); o.Set("warnings", w);
        o.Set("radius", HaulerR() * (rev ? 1.1 : 1.0)); if (k.minR < 1e8) o.Set("minRadius", k.minR); return o;
    }
    return MErr("unknown op '" + op + "'");
}

std::shared_ptr<const ManualAsk> Board::ManualFor(const TruckRun& r, const MachineView& m, RouteAsk& q) {
    auto M = std::make_shared<ManualAsk>(); const double rmin = q.radius / 1.15; char b[300];   // (its tightest turn, as PlanManual has it)
    auto cannot = [&](const Place& pl, bool in, const std::vector<V2>& l, bool rev) {   // its ground undrivable for this truck as it is now (loaded: gentler climbs): its own way, said once
        if (!ground) return false; LineCheck k = CheckLine(l, rmin * (rev ? 1.1 : 1.0), ground.get(), rev, q.loaded); if (k.ok && !k.groundBad) return false;
        snprintf(b, sizeof b, "the drawn way %s %s cannot be driven by it%s (%s)", in ? "in to" : "out of", pl.name.c_str(), q.loaded ? " loaded" : "", k.groundBad ? k.warn.back().c_str() : k.why.c_str());
        const std::string why = b; if (M->tight.empty()) M->tight = why;
        snprintf(b, sizeof b, "%s|%d|%d|ground|%d", r.name.c_str(), pl.id, in ? 1 : 0, q.loaded ? 1 : 0);
        if (tightSaid.insert(b).second) Log(1, "%s: %s: comes its own way", r.name.c_str(), why.c_str());
        return true;
    };
    auto tight = [&](const Place& pl, bool in, const LineCheck& c, double need) {   // too tight for this truck: its own way, said once
        snprintf(b, sizeof b, "the drawn way %s %s is too tight for it (%.1f m, needs %.1f m)", in ? "in to" : "out of", pl.name.c_str(), c.tightFit, need);
        const std::string why = b; if (M->tight.empty()) M->tight = why;
        snprintf(b, sizeof b, "%s|%d|%d|%.1f|%.1f", r.name.c_str(), pl.id, in ? 1 : 0, c.tightFit, need);
        if (tightSaid.insert(b).second) Log(1, "%s: %s: comes its own way", r.name.c_str(), why.c_str());
    };
    for (auto& rd : roads) if (rd.exact && rd.pts.size() >= 2) M->exact.push_back(rd.pts);
    for (auto& x : jobs) if (!x.route.twoLane) for (const std::vector<V2>* l : {&x.route.toDump, &x.route.toLoad}) if (l->size() >= 2) M->exact.push_back(RouteLine(*l, HaulerR() * 1.15));
    const Job* j = nullptr; for (auto& x : jobs) if (x.id == r.job) j = &x;
    if (j) {
        const std::vector<int>* v = r.st == Run::ToLoad ? &j->viaLoad : r.st == Run::ToDump ? &j->viaDump : nullptr;
        if (v) for (size_t k = (size_t)std::max(0, r.viaDone); k < v->size(); k++) for (auto& w : ways) if (w.id == (*v)[k]) M->via.push_back({w.p, w.h, w.hasH, w.name});
        M->viaFrom = r.viaDone;
        // its drawn route for this leg (the waypoints stay for when it cannot be driven)
        const std::vector<V2>* rl = r.routeOff ? nullptr : r.st == Run::ToDump ? &j->route.toDump : r.st == Run::ToLoad ? &j->route.Back() : nullptr;
        if (rl && rl->size() >= 2) {
            M->route = *rl; if (r.st == Run::ToLoad && j->route.both) std::reverse(M->route.begin(), M->route.end());
            M->routeTwo = j->route.twoLane; M->routeName = j->name;
            if (const Place* from = FindPlace(r.st == Run::ToDump ? j->load : j->dump)) M->routeFrom = from->p;
        }
    }
    LineCheck c;
    if (const Place* pl = r.goal > 0 && !(r.queueFor && r.queueFor == r.goal) ? FindPlace(r.goal) : nullptr; pl && pl->kind != PlaceKind::FillSite && pl->entry.size() >= 2) {   // (not on its way to a waiting spot by it: the way in is for when its turn comes)
        if (Dist(pl->entry.back(), pl->p) > 0.5) M->badEntry = "its entry path no longer ends on its mark (the place was moved): draw it again";
        else if (TooTight(pl->entry, pl->entryRev, rmin, c)) tight(*pl, true, c, rmin * (pl->entryRev ? 1.1 : 1.0));   // (the planner's way in, as with none drawn)
        else if (cannot(*pl, true, pl->entry, pl->entryRev)) {}   // (and so with ground it cannot drive)
        else {
            M->entry = pl->entry; M->entryRev = pl->entryRev; M->place = pl->name;
            M->ownOk = r.st == Run::ToLoad; M->ownTo = q.to; M->ownToH = q.toH; M->ownHasH = q.hasH; M->ownBackFirst = q.backFirst;
            q.to = pl->p; q.toH = pl->h; q.hasH = true; q.backFirst = false;   // (the drawn way in, not the planner's: no staging of its own)
        }
    }
    for (auto& pl : places) {   // a place it stands at, or on whose way out it is (PlanManual looks at which way it faces)
        if (pl.id == r.goal || pl.exit.size() < 2) continue;
        double off = 9; Along(pl.exit, m.o.p, &off, nullptr); double off2 = 9; Along(pl.exit, m.o.p - Dir(m.o.h) * q.wb, &off2, nullptr);
        if (std::min(off, off2) >= 4) continue;
        if (TooTight(pl.exit, pl.exitRev, rmin, c)) { tight(pl, false, c, rmin * (pl.exitRev ? 1.1 : 1.0)); continue; }   // (the planner's way out)
        if (cannot(pl, false, pl.exit, pl.exitRev)) continue;
        M->exit = pl.exit; M->exitRev = pl.exitRev; M->exitPlace = pl.name; break;
    }
    if (!M->Any()) return nullptr;
    return M;
}
void Board::ViaPassed(TruckRun& r) const {
    for (size_t k = 0; k < r.path.viaS.size(); k++) if (r.s >= r.path.viaS[k] - 3) r.viaDone = std::max(r.viaDone, r.path.viaFrom + (int)k + 1);
}
}  // namespace fb
