// Fleet Board: fill sites. An area marked on the map that a job's loads are spread over, instead of one dump spot where
// every load lands on the same heap. The area gets a grid of tip spots about a body length apart; each truck is given the
// next one (lowest ground first where the ground is known, else the far side first, so that no truck drives over fresh
// heaps), backs up to it facing the way the trucks come from, tips, and the spot counts as used. With a target height
// a spot takes loads until the surveyed ground there is up to it. Several trucks tip at once only at spots well apart.
#include "nav.h"
#include <algorithm>
#include <cmath>

namespace fb {

static constexpr double STAND = 10;    // m from where the load lands to the truck's front: its body and a little more (the page draws the same)
static constexpr int MAX_SPOTS = 1000, MAX_CORNERS = 64;
static Json FErr(const std::string& e) { Json o = Json::Obj(); o.Set("ok", false); o.Set("error", e); return o; }
static Json FOk() { Json o = Json::Obj(); o.Set("ok", true); return o; }

static bool Inside(const std::vector<V2>& a, V2 p) {   // even-odd rule
    bool in = false;
    for (size_t i = 0, j = a.size() - 1; i < a.size(); j = i++)
        if ((a[i].z > p.z) != (a[j].z > p.z) && p.x < a[j].x + (a[i].x - a[j].x) * (p.z - a[j].z) / (a[i].z - a[j].z)) in = !in;
    return in;
}
static double EdgeDist(const std::vector<V2>& a, V2 p) {
    double d = 1e9; for (size_t i = 0, j = a.size() - 1; i < a.size(); j = i++) d = std::min(d, Dist(p, a[j] + (a[i] - a[j]) * SegT(a[j], a[i], p))); return d;
}
static double AreaOf(const std::vector<V2>& a) { double s = 0; for (size_t i = 0, j = a.size() - 1; i < a.size(); j = i++) s += a[j].x * a[i].z - a[i].x * a[j].z; return s / 2; }
static V2 Middle(const std::vector<V2>& a) {
    double A = AreaOf(a), x = 0, z = 0;
    if (std::fabs(A) < 1e-6) { for (V2 p : a) x += p.x, z += p.z; return {x / a.size(), z / a.size()}; }
    for (size_t i = 0, j = a.size() - 1; i < a.size(); j = i++) { double k = a[j].x * a[i].z - a[i].x * a[j].z; x += (a[j].x + a[i].x) * k; z += (a[j].z + a[i].z) * k; }
    return {x / (6 * A), z / (6 * A)};
}
static double Sep(const Place& s) { return std::max(25.0, 2.5 * s.spacing); }   // spots closer than this are not tipped at the same time

// ---------------------------------------------------------------------------------------------------------------
// the spots
void Board::AimSite(Place& s, const Job* j) {
    if (!s.autoH) return;
    // towards the job's load spot; else the nearest load spot, else the nearest road: that is where the trucks come from
    const Place* lp = j ? FindPlace(j->load) : nullptr; V2 to; double bd = 1e18;
    if (!lp) for (auto& p : places) if (p.kind == PlaceKind::Load && Dist(p.p, s.p) < bd) { bd = Dist(p.p, s.p); lp = &p; }
    if (lp) to = lp->p;
    else {
        auto line = [&](const std::vector<V2>& pts) { for (size_t i = 0; i + 1 < pts.size(); i++) { V2 q = pts[i] + (pts[i + 1] - pts[i]) * SegT(pts[i], pts[i + 1], s.p); if (Dist(q, s.p) < bd) { bd = Dist(q, s.p); to = q; } } };
        for (auto& r : roads) line(r.pts);
        for (auto& r : staked) if (!Adopted(r.key)) line(r.pts);
        if (bd > 1e17) return;
    }
    if (Dist(to, s.p) > 1) s.h = HeadingOf(to - s.p);
}
bool Board::LaySpots(Place& s, const std::vector<FillSpot>& old) {
    s.spots.clear(); if (s.area.size() < 3) return true;
    const V2 f = Dir(s.h), l = Left(s.h); const double sp = s.spacing, edge = std::min(2.0, sp * 0.3);
    double d0 = 1e9, d1 = -1e9, l0 = 1e9, l1 = -1e9;
    for (V2 q : s.area) { double d = Dot(q - s.p, f), w = Dot(q - s.p, l); d0 = std::min(d0, d); d1 = std::max(d1, d); l0 = std::min(l0, w); l1 = std::max(l1, w); }
    // a grid in the trucks' own frame, centred on the area: rows across the way they come, the far row first
    const int nd = (int)std::ceil((d1 - d0) / sp / 2) + 1, nl = (int)std::ceil((l1 - l0) / sp / 2) + 1; const double dm = (d0 + d1) / 2, lm = (l0 + l1) / 2;
    if ((2.0 * nd + 1) * (2.0 * nl + 1) > 40 * MAX_SPOTS) return false;
    for (int a = -nd; a <= nd; a++) for (int b = -nl; b <= nl; b++) {
        V2 q = s.p + f * (dm + a * sp) + l * (lm + b * sp);
        if (!Inside(s.area, q) || EdgeDist(s.area, q) < edge) continue;
        if (s.spots.size() >= (size_t)MAX_SPOTS) return false;
        FillSpot x; x.p = q; s.spots.push_back(x);
    }
    if (s.spots.empty()) { FillSpot x; x.p = Inside(s.area, s.p) ? s.p : Middle(s.area); s.spots.push_back(x); }   // a small area: one spot in its middle
    std::stable_sort(s.spots.begin(), s.spots.end(), [&](const FillSpot& a, const FillSpot& b) {
        double da = Dot(a.p - s.p, f), db = Dot(b.p - s.p, f); if (std::fabs(da - db) > 0.01) return da < db; return Dot(a.p - s.p, l) < Dot(b.p - s.p, l); });
    for (auto& x : s.spots) for (const FillSpot& o : old) if (o.tips && Dist(o.p, x.p) < sp * 0.5) { x.tips = o.tips; x.gen = o.gen; break; }   // what was tipped stays tipped
    return true;
}
FillSpot* Board::SpotOf(int goal) {
    if (!IsSpot(goal)) return nullptr;
    Place* s = FindPlace(SiteOf(goal)); size_t i = (goal - SPOT0) % 1024;
    return s && s->kind == PlaceKind::FillSite && i < s->spots.size() ? &s->spots[i] : nullptr;
}
const FillSpot* Board::SpotOf(int goal) const { return const_cast<Board*>(this)->SpotOf(goal); }
bool Board::SpotPlace(int goal, Place& out) const {
    const FillSpot* x = SpotOf(goal); if (!x) return false; const Place* s = FindPlace(SiteOf(goal));
    out = Place(); out.id = goal; out.kind = PlaceKind::Dump; out.h = s->h; out.p = x->p + Dir(s->h) * STAND;
    out.name = s->name + " · spot " + std::to_string((goal - SPOT0) % 1024 + 1); return true;
}
const Place* Board::PlaceOrSpot(int id, Place& tmp) const { if (!IsSpot(id)) return FindPlace(id); return SpotPlace(id, tmp) ? &tmp : nullptr; }

// the ground where a load lands, as surveyed (NAN: not known)
static double HeapY(const CostGrid* g, V2 p) {
    if (!g || !g->In(p, 3)) return NAN;
    double y = 0; int n = 0;
    for (V2 d : {V2{0, 0}, V2{1.5, 0}, V2{-1.5, 0}, V2{0, 1.5}, V2{0, -1.5}}) { y += g->Y(p + d); n++; } return y / n;
}
bool Board::SpotOpen(const Place& s, const FillSpot& x) const {
    if (x.fails >= 2) return false;   // no way there
    double y = s.hasTarget ? HeapY(ground.get(), x.p) : NAN;
    if (std::isnan(y)) return x.tips == 0;
    return y < s.target - 0.1 && (x.tips == 0 || x.gen != groundGen);   // up to the height; once more only after the survey has seen the last load
}
int Board::PickSpot(const TruckRun& r, const Place& s) const {
    const int base = SPOT0 + s.id * 1024; const V2 f = Dir(s.h), l = Left(s.h);
    std::vector<V2> busy;   // spots others go to, tip at, or are leaving
    auto taken = [&](int g) { for (auto& kv : runs) { const TruckRun& o = kv.second; if (kv.first != r.name && ((o.st != Run::Idle && o.goal == g) || o.leaving == g)) return true; } return false; };
    for (auto& kv : runs) if (kv.first != r.name) for (int g : {kv.second.st != Run::Idle ? kv.second.goal : 0, kv.second.leaving}) if (IsSpot(g) && SiteOf(g) == s.id) if (const FillSpot* x = SpotOf(g)) busy.push_back(x->p);
    struct C { int i; double bin, d, w; }; std::vector<C> cs;
    for (size_t i = 0; i < s.spots.size(); i++) {
        const FillSpot& x = s.spots[i]; if (!SpotOpen(s, x) || taken(base + (int)i)) continue;
        double y = HeapY(ground.get(), x.p); cs.push_back({(int)i, std::isnan(y) ? 0 : std::floor(y / 0.75), Dot(x.p - s.p, f), Dot(x.p - s.p, l)});
    }
    if (cs.empty()) return 0;
    std::stable_sort(cs.begin(), cs.end(), [](const C& a, const C& b) { if (a.bin != b.bin) return a.bin < b.bin; if (std::fabs(a.d - b.d) > 0.01) return a.d < b.d; return a.w < b.w; });
    auto clear = [&](const C& c) { for (V2 b : busy) if (Dist(b, s.spots[c.i].p) < Sep(s)) return false; return true; };
    if (!clear(cs[0]))   // another truck tips close by: one in the same row or further back that is clear of it, else wait for this one
        for (const C& c : cs) if (c.bin == cs[0].bin && c.d <= cs[0].d + s.spacing * 0.5 && clear(c)) return base + c.i;
    return base + cs[0].i;
}
bool Board::FillWait(const TruckRun& r, std::string* who) const {
    const FillSpot* mine = SpotOf(r.goal); if (!mine) return false; const Place* s = FindPlace(SiteOf(r.goal));
    for (auto& kv : runs) {
        const TruckRun& o = kv.second; if (kv.first == r.name) continue;
        // one that has tipped and has stood a while since, waiting for something else (a one-lane road, its turn at the load spot), is not
        // waited for any more: it could be waiting for this very truck, a ring of trucks that each wait for the next
        const MachineView* om = Mach(kv.first); bool still = o.leaving && om && std::fabs(om->o.v) < 0.3 && (o.yielding || !o.waitingFor.empty());
        if (!still) fillStand.erase(kv.first); else if (!fillStand.count(kv.first)) fillStand[kv.first] = now;
        bool parked = still && now - fillStand[kv.first] > 20;
        for (int g : {o.holdsGoal ? o.goal : 0, parked ? 0 : o.leaving}) {
            if (!IsSpot(g) || g == r.goal || SiteOf(g) != SiteOf(r.goal)) continue;
            const FillSpot* x = SpotOf(g); if (x && Dist(x->p, mine->p) < Sep(*s)) { if (who) *who = kv.first; return true; }
        }
    }
    return false;
}
void Board::SpotTipped(int goal) {
    FillSpot* x = SpotOf(goal); if (!x) return; x->tips++; x->gen = groundGen; dirty = true;
    const Place* s = FindPlace(SiteOf(goal)); int open = 0; for (auto& q : s->spots) if (SpotOpen(*s, q)) open++;
    if (!open) Log(1, "%s is full: %s", s->name.c_str(), s->hasTarget && ground ? "the ground is up to the height everywhere it was looked at" : "every spot has had its load");
}
void Board::SpotFailed(int goal) {
    FillSpot* x = SpotOf(goal); if (!x) return;
    if (++x->fails == 2) { Place tmp; SpotPlace(goal, tmp); Log(1, "%s: no way there, it is left out", tmp.name.c_str()); }
}
std::string Board::FillFull(const Place& s) const {
    for (auto& x : s.spots) if (SpotOpen(s, x)) return "";
    return s.name + " is full";
}
void Board::FillRelaid(int site, const std::vector<FillSpot>& old) {
    const Place* s = FindPlace(site); if (!s) return; const int base = SPOT0 + site * 1024;
    auto remap = [&](int g) {   // the new spot where the old one was, or 0
        size_t i = (g - SPOT0) % 1024; if (i >= old.size()) return 0;
        for (size_t k = 0; k < s->spots.size(); k++) if (Dist(s->spots[k].p, old[i].p) < s->spacing * 0.5) return base + (int)k;
        return 0;
    };
    auto move = [&](TruckRun& r, int& slot, bool lock) {
        int was = slot, to = remap(was); auto it = goalLock.find(was); bool mine = it != goalLock.end() && it->second == r.name;
        if (mine) goalLock.erase(it);
        slot = to ? to : site; if (lock && mine && to) goalLock[to] = r.name; else if (lock) r.holdsGoal = false;
    };
    for (auto& kv : runs) {
        TruckRun& r = kv.second;
        if (IsSpot(r.leaving) && SiteOf(r.leaving) == site) move(r, r.leaving, false);
        if (!IsSpot(r.goal) || SiteOf(r.goal) != site) continue;
        if (r.st == Run::Tipping || r.st == Run::Lowering) { move(r, r.goal, true); continue; }   // it tips where it stands
        ReleaseGoal(r); ReleaseLocks(r, true); r.goal = site; r.path = Path(); r.s = 0; r.ask = r.planning = r.backing = r.backingIn = false;
        if (r.st == Run::ToDump || r.st == Run::Blocked) { r.resume = Run::ToDump; r.st = Run::Blocked; r.t0 = now - 29.5; r.why = s->name + " changed: it picks a new spot"; }
    }
}
void Board::FillForJob(const Job& j) {
    Place* s = FindPlace(j.dump); if (!s || s->kind != PlaceKind::FillSite || !s->autoH) return;
    for (auto& x : s->spots) if (x.tips) return;   // begun already: it stays as it is
    double h = s->h; AimSite(*s, &j); if (std::fabs(Wrap(h - s->h)) < 1e-9) return;
    std::vector<FillSpot> old = s->spots; if (!LaySpots(*s, old)) { s->h = h; LaySpots(*s, old); } FillRelaid(s->id, old);
}

// ---------------------------------------------------------------------------------------------------------------
// the browser and the plan file
void Board::FillPlaceJ(const Place& p, Json& o) const {
    Json a = Json::Arr(); for (V2 q : p.area) { Json x = Json::Arr(); x.Push(q.x); x.Push(q.z); a.Push(x); } o.Set("pts", a);
    o.Set("step", p.spacing); o.Set("target", p.hasTarget ? Json(p.target) : Json()); o.Set("autoH", p.autoH);
    Json s = Json::Arr(); for (auto& x : p.spots) { Json q = Json::Arr(); q.Push(x.p.x); q.Push(x.p.z); q.Push(x.tips); s.Push(q); } o.Set("spots", s);
}
void Board::FillFromJ(Place& x, const Json& q) {
    for (size_t k = 0; k < q["pts"].Size() && x.area.size() < (size_t)MAX_CORNERS; k++) { V2 p{q["pts"][k][(size_t)0].Num(), q["pts"][k][(size_t)1].Num()}; if (std::isfinite(p.x) && std::isfinite(p.z)) x.area.push_back(p); }
    x.spacing = Cl(q["step"].Num(10), 4, 40); x.hasTarget = q["target"].t == Json::NUM; x.target = q["target"].Num(); x.autoH = q["autoH"].Bool(true);
    for (size_t k = 0; k < q["spots"].Size() && k < (size_t)MAX_SPOTS; k++) { FillSpot s; s.p = {q["spots"][k][(size_t)0].Num(), q["spots"][k][(size_t)1].Num()}; s.tips = (int)Cl(q["spots"][k][(size_t)2].Num(), 0, 1000); x.spots.push_back(s); }
    if (x.spots.empty() && x.area.size() >= 3) LaySpots(x, {});
}
// for the page: each spot's state (0 open, 1 done, 2 next, 3 a truck goes there or tips there, 4 left out), and who
Json Board::FillState(const Place& s) const {
    TruckRun none; int next = PickSpot(none, s), base = SPOT0 + s.id * 1024, open = 0, done = 0;
    std::map<int, std::string> by; for (auto& kv : runs) { const TruckRun& o = kv.second; if (o.st != Run::Idle && IsSpot(o.goal) && SiteOf(o.goal) == s.id) by[o.goal] = kv.first; }
    Json st = Json::Arr(), busy = Json::Arr();
    for (size_t i = 0; i < s.spots.size(); i++) {
        const FillSpot& x = s.spots[i]; int g = base + (int)i, k = x.fails >= 2 ? 4 : by.count(g) ? 3 : g == next ? 2 : SpotOpen(s, x) ? 0 : 1;
        if (k == 0 || k == 2) open++;
        if (x.tips) done++;
        st.Push(k);
        if (k == 3) { Json b = Json::Obj(); b.Set("i", (int)i); b.Set("truck", by[g]); busy.Push(b); }
    }
    Json o = Json::Obj(); o.Set("state", st); o.Set("busy", busy); o.Set("next", next ? next - base : -1); o.Set("open", open); o.Set("tipped", done);
    int loads = 0; for (auto& x : s.spots) loads += x.tips; o.Set("loads", loads); o.Set("full", FillFull(s));
    if (ground) { Json y = Json::Arr(); for (auto& x : s.spots) { double v = HeapY(ground.get(), x.p); y.Push(std::isnan(v) ? Json() : Json(std::round(v * 10) / 10)); } o.Set("y", y); }
    return o;
}

// place.set for a fill site (kind "fill") or fill.set, fill.del, fill.reset, fill.spot
Json Board::FillCommand(const std::string& op, const Json& c) {
    Place* pl = c.Has("id") ? FindPlace((int)c["id"].Num()) : nullptr;
    if (pl && pl->kind != PlaceKind::FillSite && op != "place.set") return FErr("no such fill site");
    if (op == "fill.reset" || op == "fill.spot") {
        if (!pl) return FErr("no such fill site");
        if (op == "fill.reset") { for (auto& x : pl->spots) x = FillSpot{x.p}; Log(0, "%s: every spot is free again", pl->name.c_str()); return FOk(); }
        int i = (int)c["i"].Num(-1); if (i < 0 || i >= (int)pl->spots.size()) return FErr("no such spot");
        FillSpot& x = pl->spots[i]; if (c["used"].Bool()) { x.tips = std::max(1, x.tips); x.gen = groundGen; } else x = FillSpot{x.p};
        return FOk();
    }
    if (op == "fill.del") { if (!pl || pl->kind != PlaceKind::FillSite) return FErr("no such fill site"); return CommandLocked([&] { Json d = Json::Obj(); d.Set("op", "place.del"); d.Set("id", pl->id); return d; }()); }
    if (op == "fill.set" && !pl && c.Has("id")) return FErr("no such fill site");
    if (op != "place.set" && op != "fill.set") return FErr("unknown op '" + op + "'");   // (fill.set: the same as place.set with kind "fill", as site.set is for ore sites)
    const bool fresh = !pl; Place np = fresh ? Place() : *pl;
    if (fresh) { np.kind = PlaceKind::FillSite; np.spacing = 10; }
    bool relay = fresh;
    if (c.Has("pts")) {
        std::vector<V2> a;
        for (size_t i = 0; i < c["pts"].Size(); i++) { const Json& q = c["pts"][i]; V2 p{q[(size_t)0].Num(NAN), q[(size_t)1].Num(NAN)}; if (!std::isfinite(p.x) || !std::isfinite(p.z)) return FErr("the area's corners need x and z"); if (a.empty() || Dist(a.back(), p) > 0.5) a.push_back(p); }
        if (a.size() > 2 && Dist(a.front(), a.back()) <= 0.5) a.pop_back();
        if (a.size() < 3) return FErr("a fill site needs an area: three corners or more");
        if (a.size() > (size_t)MAX_CORNERS) return FErr("64 corners at most");
        double x0 = 1e18, x1 = -1e18, z0 = 1e18, z1 = -1e18; for (V2 p : a) { x0 = std::min(x0, p.x); x1 = std::max(x1, p.x); z0 = std::min(z0, p.z); z1 = std::max(z1, p.z); }
        if (std::fabs(AreaOf(a)) < 25) return FErr("the area is too small: 5 by 5 m at least");
        if (x1 - x0 > 800 || z1 - z0 > 800) return FErr("the area is too big: 800 m across at most");
        np.area = a; relay = true;
    } else if (fresh) return FErr("a fill site needs an area: three corners or more");
    if (c.Has("step")) { double v = c["step"].Num(NAN); if (!std::isfinite(v) || v < 4 || v > 40) return FErr("step must be 4 to 40 m"); if (v != np.spacing) relay = true; np.spacing = v; }
    if (c.Has("target")) {
        if (c["target"].t == Json::NUL) np.hasTarget = false;
        else if (c["target"].t == Json::NUM && std::isfinite(c["target"].n)) { np.hasTarget = true; np.target = c["target"].n; }
        else return FErr("target must be a height in m, or null");
    }
    if (c.Has("name") && !c["name"].Str().empty()) np.name = c["name"].Str().substr(0, 40);
    if (fresh && np.name.empty()) for (int n = 1;; n++) { std::string s = "Fill " + std::to_string(n); bool used = false; for (auto& p : places) if (p.name == s) used = true; if (!used) { np.name = s; break; } }
    if (!c.Has("pts") && !fresh && c.Has("x") && c.Has("z")) {   // moved as it is: the area, its spots and what was tipped there
        V2 to{c["x"].Num(NAN), c["z"].Num(NAN)}; if (!std::isfinite(to.x) || !std::isfinite(to.z)) return FErr("x and z must be numbers");
        V2 d = to - np.p; for (V2& q : np.area) q = q + d; for (auto& x : np.spots) x.p = x.p + d;
    }
    np.p = Middle(np.area);
    if (c.Has("h") && c["h"].t == Json::NUM && std::isfinite(c["h"].n)) { double h = Wrap(c["h"].n * DEG); if (std::fabs(Wrap(h - np.h)) > 1e-9 || np.autoH) relay = true; np.h = h; np.autoH = false; }
    else if (c.Has("h") && c["h"].t == Json::NUL) { np.autoH = true; relay = true; }   // back to facing where the trucks come from
    if (np.autoH && relay) { const Job* uj = nullptr; for (auto& j : jobs) if (!fresh && j.dump == np.id) uj = &j; AimSite(np, uj); }
    std::vector<FillSpot> old = np.spots;
    if (relay && !LaySpots(np, old)) return FErr("too many spots: make the spacing wider or the area smaller (1000 at most)");
    if (fresh) { np.id = nextId++; places.push_back(np); pl = &places.back(); Log(0, "%s marked: %d tip spots", np.name.c_str(), (int)np.spots.size()); }
    else { *pl = np; if (relay) FillRelaid(pl->id, old); }
    for (auto& j : jobs) if (j.dump == pl->id) JobChanged(j);
    Json o = FOk(); o.Set("id", pl->id); o.Set("spots", (int)pl->spots.size()); return o;
}

}  // namespace fb
