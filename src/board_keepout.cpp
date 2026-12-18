// Fleet Board: keep-out zones. Polygons the user draws on the map that no machine may drive into: a crew at work, a soft
// bank, a building, a spot kept for later.
//
//  - The board's own machines (haul trucks, rollers, graders, dozers, sent to a point or parked): the zones that are on are
//    stamped on the ground the planner reads (CostGrid::keep, with KEEP_MARGIN m round them for the machine's half width and
//    its line's offsets), where they count as ground nothing can drive: no route, no turn in several goes, no lay-by, no
//    stand goes there, and a road through one is not used there. A machine already standing in one drives out of it the
//    shortest way. When a zone is drawn, moved or switched on, every route that crosses it is asked again, and a route
//    that cannot be had says which zone is in the way.
//  - Road works drive passes along a road, not planned routes: a roll job, a grading or clearing job or a regrade whose
//    stretch runs into a zone is stopped, saying which zone (KeepOutWorks, looked at every second).
//  - Steady Loader learns them through FleetBoardKeepOuts (fleet_link.h) and keeps its loader out of them.
//  - A place or a road in a zone is not moved or hidden: the zone's card (and the place's or the road's) says so.
#include "nav.h"
#include <cstring>
#include <cstdio>

namespace fb {

static Json KErr(const std::string& e) { Json o = Json::Obj(); o.Set("ok", false); o.Set("error", e); return o; }
// the stretch of a line from a to b metres along it (b < 0: to its end)
static std::vector<V2> Stretch(const std::vector<V2>& p, double a, double b) {
    std::vector<V2> o; double s = 0; if (b < 0) b = 1e18; if (a > b) std::swap(a, b);
    for (size_t i = 1; i < p.size(); i++) {
        const double l = Dist(p[i - 1], p[i]), s1 = s + l;
        if (s1 >= a && s <= b && l > 1e-9) {
            if (o.empty()) o.push_back(p[i - 1] + (p[i] - p[i - 1]) * ((std::max(a, s) - s) / l));
            o.push_back(p[i - 1] + (p[i] - p[i - 1]) * ((std::min(b, s1) - s) / l));
        }
        s = s1;
    }
    return o;
}
static double Area(const std::vector<V2>& p) { double a = 0; for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) a += (p[j].x + p[i].x) * (p[j].z - p[i].z); return std::fabs(a) / 2; }

KeepOut* Board::FindKeepOut(int id) { for (auto& k : keepOuts) if (k.id == id) return &k; return nullptr; }

const KeepOut* Board::KeepOutAt(V2 p, double margin) const {
    for (auto& k : keepOuts) if (k.on && k.pts.size() >= 3 && PolyDist(k.pts, p) <= margin) return &k;
    return nullptr;
}
const KeepOut* Board::KeepOutOnLine(const std::vector<V2>& line, double half) const {
    if (line.empty()) return nullptr;
    for (size_t i = 0; i < line.size(); i++) {
        const V2 a = line[i], b = i + 1 < line.size() ? line[i + 1] : line[i]; const int n = std::max(1, (int)std::ceil(Dist(a, b) / 0.5));
        for (int k = 0; k <= n; k++) if (const KeepOut* z = KeepOutAt(a + (b - a) * ((double)k / n), half)) return z;
    }
    return nullptr;
}
// ---- a change: the planner's ground again, the routes that cross a zone asked again, road works in one stopped
void Board::KeepOutsChanged() {
    keepSeq++; keepDirty = true; graphDirty = true; condDirty = true;
    for (auto& kv : runs) {
        TruckRun& r = kv.second;
        if (r.planning || r.peeking) { r.planning = r.peeking = false; r.peekWay = false; if (r.st == Run::ToLoad || r.st == Run::ToDump || r.st == Run::ToPark) r.ask = true; }   // (an answer from the old ground is not taken)
        if (!(r.st == Run::ToLoad || r.st == Run::ToDump || r.st == Run::ToPark)) { if (r.st == Run::Blocked && !r.stuckBlocked) r.t0 = std::min(r.t0, now - 29.5); continue; }   // (stopped for want of a way: tries again at once)
        if (r.path.pts.size() < 2) continue;
        std::vector<V2> ahead; const double L = r.path.Length();
        for (double s = std::max(0.0, r.s + 2); s <= L; s += 1) ahead.push_back(r.path.At(s));
        ahead.push_back(r.path.pts.back().p);
        if (const KeepOut* z = KeepOutOnLine(ahead, KEEP_CLEAR)) {
            ReleaseLocks(r, true); r.path = Path(); r.s = 0; r.backing = r.backingIn = false; r.legWhy = "round keep-out zone " + z->name + ", again to";
            if (ground || navGrid) r.ask = true; else { r.resume = r.st; r.st = Run::Blocked; r.t0 = now - 29.5; r.why = "its way crosses keep-out zone " + z->name; }   // (no ground: StartLeg looks at the roads again)
            Log(1, "%s: its way crosses keep-out zone %s: a new one", r.name.c_str(), z->name.c_str());
        }
    }
    KeepOutWorks();
}
// road works whose stretch runs into a zone: stopped, and why
void Board::KeepOutWorks() {
    if (keepOuts.empty()) return;
    auto why = [](const KeepOut* z) { return "stopped: its stretch runs into keep-out zone " + z->name + " (move or switch off the zone, or shorten the stretch)"; };
    for (auto& rj : rolls) if (rj.active) {
        std::vector<V2> line; double half = 0;
        if (rj.w.len > 0 && rj.w.pts.size() >= 2) { line = Stretch(rj.w.pts, rj.w.s0, rj.w.s0 + rj.w.dir * rj.w.len); half = RollHalf(rj); }
        else { std::vector<V2> pts; if (!RoadLine(rj.road, pts)) continue; line = Stretch(pts, rj.from, rj.to); half = (rj.width > 0 ? rj.width : 8) / 2 + 2.5; }
        if (const KeepOut* z = KeepOutOnLine(line, half)) { std::string w = why(z); EndRoll(rj, w.c_str()); }
    }
    for (auto& j : gradeJobs) if (j.active) {
        const KeepOut* z = nullptr;
        if (j.feed) { if (const Place* d = FindPlace(j.dig)) z = KeepOutAt(d->p, j.reach * 0.5); }
        else { std::vector<V2> pts; if (RoadLine(j.road, pts)) z = KeepOutOnLine(pts, j.width / 2 + (j.clear ? j.side : 0) + 1.5); }
        if (!z) continue;
        std::string w = why(z); j.active = false; Log(1, "%s %s", j.name.c_str(), w.c_str());
        for (auto& kv : grades) if (kv.second.job == j.id) { if (kv.second.st != Grade::Idle) StopGrade(kv.second, w.c_str()); if (j.upkeep) kv.second.why = "everything stopped"; }   // (upkeep: not started again by itself until the user does)
    }
    for (auto& g : regrades) if (g.active) {
        std::vector<V2> line = g.line; double half = (g.W > 0 ? g.W : 8) / 2 + 1.5;
        if (line.size() < 2) { std::vector<V2> pts; if (!RoadLine(g.road, pts)) continue; line = Stretch(pts, g.s0, g.s1); }
        if (const KeepOut* z = KeepOutOnLine(line, half)) { std::string w = why(z); StopRegrade(g, w.c_str()); }
    }
}

// ---- commands: keepout.set {id?, pts?, name?, on?}, keepout.del {id}
Json Board::KeepOutCommand(const std::string& op, const Json& c) {
    if (op == "keepout.del") {
        KeepOut* k = FindKeepOut((int)c["id"].Num()); if (!k) return KErr("no such keep-out zone");
        const bool was = k->on; std::string name = k->name;
        keepOuts.erase(keepOuts.begin() + (k - keepOuts.data()));
        Log(0, "%s: deleted, machines may go there again", name.c_str());
        if (was) KeepOutsChanged(); else keepSeq++;
        Json o = Json::Obj(); o.Set("ok", true); return o;
    }
    if (op != "keepout.set") return KErr("unknown op '" + op + "'");
    KeepOut* k = c.Has("id") ? FindKeepOut((int)c["id"].Num()) : nullptr;
    if (c.Has("id") && !k) return KErr("no such keep-out zone");
    std::vector<V2> pts; const bool hasPts = c.Has("pts");
    if (hasPts) {
        const Json& a = c["pts"]; if (a.t != Json::ARR) return KErr("pts: a list of [x, z] corners");
        for (size_t i = 0; i < a.Size(); i++) {
            const Json& q = a[i]; double x = q.t == Json::ARR ? q[(size_t)0].Num() : q["x"].Num(), z = q.t == Json::ARR ? q[(size_t)1].Num() : q["z"].Num();
            if (!std::isfinite(x) || !std::isfinite(z)) return KErr("a corner is not a number");
            if (!pts.empty() && Dist(pts.back(), {x, z}) < 0.05) continue;   // (a double click's corner twice)
            pts.push_back({x, z});
        }
        if (pts.size() > 3 && Dist(pts.front(), pts.back()) < 0.05) pts.pop_back();
        if (pts.size() < 3) return KErr("a keep-out zone needs 3 corners or more");
        if (pts.size() > 64) return KErr("a keep-out zone has 64 corners at most");
        if (Area(pts) < 2) return KErr("that zone has no area: draw it wider");
    } else if (!k) return KErr("pts are needed for a new keep-out zone");
    const bool isNew = !k;
    if (isNew) {
        std::string name; for (int n = 1; name.empty(); n++) { std::string s = "Keep out " + std::to_string(n); bool used = false; for (auto& x : keepOuts) used |= x.name == s; if (!used) name = s; }
        if (keepOuts.size() >= FLEET_KEEPOUT_MAX) return KErr("200 keep-out zones at most");
        keepOuts.push_back(KeepOut{nextId++, name, pts, true}); k = &keepOuts.back();
    }
    bool geom = isNew;
    if (hasPts && !isNew) { geom = geom || pts.size() != k->pts.size(); for (size_t i = 0; !geom && i < pts.size(); i++) geom = Dist(pts[i], k->pts[i]) > 0.01; k->pts = pts; }
    if (c.Has("name") && !c["name"].Str().empty()) { std::string n = c["name"].Str().substr(0, 40); if (n != k->name) { k->name = n; keepSeq++; } }
    if (c.Has("on")) { bool on = c["on"].Bool(true); if (on != k->on) { k->on = on; geom = true; Log(0, "%s: %s", k->name.c_str(), on ? "on again, no machine goes there" : "switched off, machines may go there"); } }
    if (isNew) Log(0, "%s: drawn (%.0f m2), no machine goes there", k->name.c_str(), Area(k->pts));
    if (geom) {
        if (k->on) {   // what is in it now: said once, not moved
            for (auto& p : places) if (PolyDist(k->pts, p.p) <= KEEP_MARGIN) Log(1, "%s is in keep-out zone %s: no machine gets to it while the zone is on", p.name.c_str(), k->name.c_str());
            if (!ground) Log(1, "%s: the ground is not surveyed yet, the zone is kept from when it is", k->name.c_str());
        }
        KeepOutsChanged();
    }
    Json o = Json::Obj(); o.Set("ok", true); o.Set("id", k->id); return o;
}

// ---- the plan and the state
Json Board::KeepOutsJ(bool state) const {
    Json a = Json::Arr();
    for (auto& k : keepOuts) {
        Json o = Json::Obj(); o.Set("id", k.id); o.Set("name", k.name); o.Set("on", k.on);
        Json pts = Json::Arr(); for (V2 p : k.pts) { Json q = Json::Arr(); q.Push(std::round(p.x * 100) / 100); q.Push(std::round(p.z * 100) / 100); pts.Push(q); } o.Set("pts", pts);
        if (state) {
            if (const Ver* v = VerOf("keepout:" + std::to_string(k.id))) { o.Set("ver", v->v); if (!v->by.empty() && !v->by.back().second.name.empty()) o.Set("by", v->by.back().second.name); }
            Json pl = Json::Arr(); for (auto& p : places) {
                bool in = PolyDist(k.pts, p.p) <= KEEP_MARGIN; for (size_t i = 0; !in && i < p.spots.size(); i++) in = PolyDist(k.pts, p.spots[i].p) <= KEEP_MARGIN;
                if (in) pl.Push(p.id);
            }
            o.Set("places", pl);
            auto crosses = [&](const std::vector<V2>& line) { for (size_t i = 0; i < line.size(); i++) { V2 a = line[i], b = i + 1 < line.size() ? line[i + 1] : a; int n = std::max(1, (int)std::ceil(Dist(a, b))); for (int s = 0; s <= n; s++) if (PolyDist(k.pts, a + (b - a) * ((double)s / n)) <= KEEP_MARGIN) return true; } return false; };
            Json rd = Json::Arr(); for (auto& r : staked) if (!Adopted(r.key) && crosses(r.pts)) rd.Push(r.id); for (auto& r : roads) if (crosses(r.pts)) rd.Push(r.id);
            o.Set("roads", rd);
        }
        a.Push(o);
    }
    return a;
}
void Board::KeepOutsToPlan(Json& plan) const { plan.Set("keepOuts", KeepOutsJ(false)); }
void Board::KeepOutsFromPlan(const Json& p) {
    const bool had = !keepOuts.empty(); keepOuts.clear();
    for (size_t i = 0; i < p["keepOuts"].Size(); i++) {
        const Json& q = p["keepOuts"][i]; KeepOut k; k.id = (int)q["id"].Num(); if (k.id <= 0 || FindKeepOut(k.id)) continue;
        k.name = q["name"].Str("Keep out").substr(0, 40); k.on = q["on"].Bool(true);
        for (size_t j = 0; j < q["pts"].Size() && k.pts.size() < 64; j++) { double x = q["pts"][j][(size_t)0].Num(), z = q["pts"][j][(size_t)1].Num(); if (std::isfinite(x) && std::isfinite(z)) k.pts.push_back({x, z}); }
        if (k.pts.size() < 3) continue;
        keepOuts.push_back(k); nextId = std::max(nextId, k.id + 1);
    }
    if (had || !keepOuts.empty()) KeepOutsChanged();
}

// ---- Steady Loader (fleet_link.h): the i-th zone that is on
int Board::KeepOuts(int i, FleetKeepOut* out) {
    if (!out || i < 0) return 0;
    std::lock_guard<std::mutex> l(mu);
    const size_t cap = out->size > 0 ? std::min(sizeof(FleetKeepOut), (size_t)out->size) : 0; if (cap < offsetof(FleetKeepOut, name)) return 0;
    const KeepOut* k = nullptr; int n = 0; for (auto& z : keepOuts) if (z.on && z.pts.size() >= 3 && n++ == i) { k = &z; break; }
    if (!k) return 0;
    FleetKeepOut w; std::memset(&w, 0, sizeof w); w.size = sizeof w; w.version = FLEET_KEEPOUT_VERSION; w.seq = keepSeq; w.id = k->id;
    std::snprintf(w.name, sizeof w.name, "%s", k->name.c_str());
    if ((int)k->pts.size() <= FLEET_KEEPOUT_PTS) { for (V2 p : k->pts) { w.x[w.count] = (float)p.x; w.z[w.count] = (float)p.z; w.count++; } }
    else { Box b; for (V2 p : k->pts) b.Add(p); const V2 c[4] = {{b.x0, b.z0}, {b.x1, b.z0}, {b.x1, b.z1}, {b.x0, b.z1}}; for (V2 p : c) { w.x[w.count] = (float)p.x; w.z[w.count] = (float)p.z; w.count++; } }   // (the box round it covers it)
    std::memcpy(out, &w, cap); out->size = (int)cap; return 1;
}

}  // namespace fb
