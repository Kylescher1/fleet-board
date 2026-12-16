// Fleet Board: ore sites. Kyle draws an area on the map and gives it to a loader; the board then moves the job's dig place
// through it, one point after another, so Steady Loader digs the whole area without a new "Dig here" for every face.
//
// The points: rows across the way the loader digs (DigSite::h), the row at the edge the loader comes from first, each row
// walked end to end and the next one back the other way, so the loader never has far to go and always digs into a face
// with the dug-out ground behind it (where its trucks stand). A point is done when the survey's ground over it has come
// down by the site's depth (or to its grade), or, where the ground is not known or does not seem to change, after a set
// number of truckloads from it.
//
// Ore first: where the survey knows the ground's material (OreGrid: the top layer's material, and how much ore lies from the
// surface down), a site with ore on top anywhere passes over its points with none, and a point is done once its ore is dug out
// (under 15% of its cell still shows ore on top). A job's own dig place (OreTick) moves onto ore within 25 m when it digs none,
// and a grade is not cut below the ore's bottom. Settings::oreFirst turns all of it off. Material not known: as before.
//
// What a loader gets is what its bucket cuts, not what shows up the bank (CutOre). At NE-ORE (December 2026) one dig place, at
// (404.1, -542.5) facing 128, had ore on top of the samples from 4 m up its line on ("11.9 m of it" on the card) and its loads
// sold as 95% dirt: Steady Loader cuts to the grade from where the ground first stands above it (its "foot", up to 5 m SHORT of
// the dig point), and the first metres there were the pit's dirt floor. (The next place, at (404, -546) facing 120, with ore
// on top from the point on, sold 98% ore.) So the card tells the ore's share by volume of the first truckloads the loader cuts: along the dig line from 6 m short of the point, what stands above the
// cut (the grade; without one, the floor it comes in on), each sample's column taken from its layers (ore on top, what is not
// ore under it, ore under that). And what did come out is watched (OreBites): where the ground came down between two surveys
// along the dig line, and what those columns were made of: "last bites ~x% ore" on the card, as advice (the board moves no dig
// place for it, and whether it stays or moves onto ore goes by the samples with ore on top, as before). NOT YET CHECKED against
// the game: that the layers are what they are taken for (GET /api/layers shows them). By the top material alone the two places
// above came out as 68% and 84..93% in what is cut first, and 44% (sold: about 13%) and 91% (sold: 98%) in what came down. The depth of the ore is read up to 12.7 m only: more than that is "over 12 m".
#include "nav.h"
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <cctype>
#include <map>

namespace fb {

static bool Inside(const std::vector<V2>& poly, V2 p) {   // even-odd rule
    bool in = false;
    for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
        const V2 &a = poly[i], &b = poly[j];
        if ((a.z > p.z) != (b.z > p.z) && p.x < (b.x - a.x) * (p.z - a.z) / (b.z - a.z) + a.x) in = !in;
    }
    return in;
}
static double Area(const std::vector<V2>& poly) {
    double s = 0; for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) s += poly[j].x * poly[i].z - poly[i].x * poly[j].z;
    return std::fabs(s) / 2;
}
static V2 Middle(const std::vector<V2>& poly) { V2 c; for (auto& p : poly) c = c + p; return poly.empty() ? c : c * (1.0 / poly.size()); }
static Json Pt(V2 p) { Json q = Json::Arr(); q.Push(p.x); q.Push(p.z); return q; }

DigSite* Board::FindSite(int id) { for (auto& s : sites) if (s.id == id) return &s; return nullptr; }
Job* Board::JobOfSite(int id) { for (auto& j : jobs) if (id && j.site == id) return &j; return nullptr; }

void Board::SiteCells(DigSite& s, const V2* from) {
    // what was dug before stays dug (the outline, the spacing or the way it is dug changed): a new cell whose middle is on an old one that was done
    std::vector<V2> oldMid; for (size_t k = 0; k < s.cells.size() && k < s.done.size(); k++) if (s.done[k]) oldMid.push_back(s.cells[k] + Dir(s.oldH) * (s.oldStep / 2));
    double oldStep = s.oldStep;
    V2 u = Dir(s.h), v = Left(s.h);
    double a0 = 1e18, a1 = -1e18, b0 = 1e18, b1 = -1e18;
    for (auto& p : s.pts) { a0 = std::min(a0, Dot(p, u)); a1 = std::max(a1, Dot(p, u)); b0 = std::min(b0, Dot(p, v)); b1 = std::max(b1, Dot(p, v)); }
    s.step = std::max(s.step, std::sqrt((a1 - a0) * (b1 - b0) / 600));   // 600 points at most: a big area gets a coarser grid
    double st = s.step;
    int rows = std::max(1, (int)std::ceil((a1 - a0) / st - 1e-6)), cols = std::max(1, (int)std::ceil((b1 - b0) / st - 1e-6));
    // the grid is centred on the area, so a narrow strip gets its points down its middle
    double ra = a0 + ((a1 - a0) - rows * st) / 2, rb = b0 + ((b1 - b0) - cols * st) / 2;
    s.cells.clear();
    bool fromHigh = from && Dot(*from, v) > (b0 + b1) / 2;   // the first row starts at the end nearer the loader
    V2 last; bool any = false;
    for (int i = 0; i < rows; i++) {
        std::vector<V2> row;
        for (int k = 0; k < cols; k++) {
            V2 c = u * (ra + st * (i + 0.5)) + v * (rb + st * (k + 0.5));
            if (Inside(s.pts, c)) row.push_back(c - u * (st / 2));   // where the bucket meets the face: its cell is ahead of it
        }
        if (row.empty()) continue;
        bool rev = any ? Dist(row.back(), last) < Dist(row.front(), last) : fromHigh;
        if (rev) std::reverse(row.begin(), row.end());
        for (auto& p : row) s.cells.push_back(p);
        last = s.cells.back(); any = true;
    }
    if (s.cells.empty()) s.cells.push_back(Middle(s.pts) - u * (st / 2));   // too small or too thin for the grid: one point in its middle
    s.done.assign(s.cells.size(), 0);
    for (size_t i = 0; i < s.cells.size(); i++) for (V2 m : oldMid) if (Dist(s.cells[i] + u * (st / 2), m) < 0.5 * std::max(st, oldStep)) s.done[i] = 1;
    s.oldH = s.h; s.oldStep = st;
    s.cur = -1; s.y0 = NAN; s.loadsAt = 0; s.hasOre = -1;
}

double Board::SiteGround(const DigSite& s, int i) const {
    if (!navGrid || i < 0 || i >= (int)s.cells.size()) return NAN;
    const NavGrid& g = *navGrid; if (g.w < 2 || g.h < 2 || g.step <= 0 || (int)g.y.size() < g.w * g.h) return NAN;
    V2 u = Dir(s.h), v = Left(s.h), c = s.cells[i] + u * (s.step / 2); double r = s.step / 2 + 0.01;
    int i0 = std::max(0, (int)std::floor((c.x - r - g.x0) / g.step)), i1 = std::min(g.w - 1, (int)std::ceil((c.x + r - g.x0) / g.step));
    int k0 = std::max(0, (int)std::floor((c.z - r - g.z0) / g.step)), k1 = std::min(g.h - 1, (int)std::ceil((c.z + r - g.z0) / g.step));
    double sum = 0; int n = 0;
    for (int k = k0; k <= k1; k++) for (int ii = i0; ii <= i1; ii++) {
        V2 p{g.x0 + ii * g.step, g.z0 + k * g.step}, d = p - c;
        if (std::fabs(Dot(d, u)) > r || std::fabs(Dot(d, v)) > r) continue;
        sum += g.y[(size_t)k * g.w + ii]; n++;
    }
    if (!n) {   // a grid coarser than the cell: the nearest sample
        int ii = (int)std::lround((c.x - g.x0) / g.step), k = (int)std::lround((c.z - g.z0) / g.step);
        if (ii < 0 || k < 0 || ii >= g.w || k >= g.h) return NAN;
        return g.y[(size_t)k * g.w + ii];
    }
    return sum / n;
}

void Board::SiteGo(Job& j, DigSite& s, const char* why) {
    if (s.cur < 0 || s.cur >= (int)s.cells.size()) return;
    V2 p = s.cells[s.cur]; double h = s.h;
    Place* dig = FindPlace(j.dig);
    auto freeName = [&](const char* base) { for (int n = 1;; n++) { std::string t = std::string(base) + " " + std::to_string(n); bool used = false; for (auto& q : places) if (q.name == t) used = true; if (!used) return t; } };
    if (!dig || dig->kind != PlaceKind::Dig) { places.push_back(Place{nextId++, PlaceKind::Dig, freeName("Dig"), p, h}); dig = &places.back(); j.dig = dig->id; }
    else if (!s.loadForSet) { s.loadFor = dig->p; s.loadForH = dig->h; s.loadForSet = FindPlace(j.load) != nullptr; }   // the load spot so far went with the old dig place
    dig->p = p; dig->h = h; dig->hasGrade = s.hasGrade; dig->grade = s.grade;
    j.oreFloor = j.oreFloorSeen = NAN; j.oreAt = -1e9;   // the ore's bottom: found again at this point (OreTick)
    s.y0 = SiteGround(s, s.cur); s.loadsAt = 0;
    // the load spot: where it stood against the dig point it was put for, against this one. Only once the loader has gone
    // a good way, so the trucks are not sent somewhere new for every few metres
    Place* lp = FindPlace(j.load); if (lp && lp->kind != PlaceKind::Load) lp = nullptr;
    auto fresh = [&](Place& q) {   // as dig.here: across the dig line, 17 m back, its body over the line; on better ground when that is known
        q.p = p - Dir(h) * 17 + Left(h) * 4.8; q.h = Wrap(h + PI / 2);
        if (ground) { Spot sp = PlanLoad(*ground, net.get(), p, h); q.p = sp.p; q.h = sp.h; }
    };
    if (!lp) { Place q{nextId++, PlaceKind::Load, freeName("Load"), {}, 0}; fresh(q); places.push_back(q); j.load = q.id; s.loadFor = p; s.loadForH = h; s.loadForSet = true; }
    else if (!s.loadForSet || Dist(p, s.loadFor) > 12 || std::fabs(Wrap(h - s.loadForH)) > 1 * DEG) {
        V2 d = lp->p - s.loadFor; double along = Dot(d, Dir(s.loadForH)), side = Dot(d, Left(s.loadForH));
        V2 was = lp->p;
        if (!s.loadForSet || Len(d) > 40) fresh(*lp);
        else {
            V2 o = lp->p; double oh = lp->h; lp->p = p + Dir(h) * along + Left(h) * side; lp->h = Wrap(lp->h + h - s.loadForH); PlacePathsMoved(*lp, o, oh);
            if (ground && CheckSpot(*ground, PlaceKind::Load, lp->p, lp->h).level >= 2) fresh(*lp);   // it would stand on bad ground there
        }
        // not back onto a spot where trucks could not be loaded for their lean (board_level.cpp), nor one a truck would lean too far at
        bool failed = false; for (V2 f : j.loadFailed) failed = failed || Dist(f, lp->p) < 4;
        if (ground && (failed || LeanRatio(*ground, lp->p, lp->h) > 1)) { V2 at; double lh, ln; if (FindLevelLoad(j, *lp, 1.0, at, lh, ln)) { V2 o = lp->p; double oh = lp->h; lp->p = at; lp->h = lh; PlacePathsMoved(*lp, o, oh); } }
        s.loadFor = p; s.loadForH = h; s.loadForSet = true;
        if (Dist(was, lp->p) > 0.5) Log(0, "%s: %s moved %.0f m along with the digging", j.name.c_str(), lp->name.c_str(), Dist(was, lp->p));
    }
    if (!j.loader.empty()) loaders[j.loader].orderVersion++;
    int left = 0; for (char d : s.done) left += !d;
    Log(0, "%s: %s point %d of %d %s (%d to dig)", j.name.c_str(), s.name.c_str(), s.cur + 1, (int)s.cells.size(), why, left);
}

void Board::SiteTick() {
    for (auto& j : jobs) {
        if (!j.site) continue;
        DigSite* s = FindSite(j.site); if (!s) { j.site = 0; continue; }
        if (s->cells.empty()) continue;
        if (s->done.size() != s->cells.size()) s->done.resize(s->cells.size(), 0);
        // truckloads: each truck's dumped loads and the one it carries (so a load counts when it leaves the loader)
        int sum = 0; for (auto& t : j.trucks) { auto it = runs.find(t); if (it != runs.end() && it->second.job == j.id) sum += it->second.loads + (it->second.loaded ? 1 : 0); }
        if (s->lastSum < 0 || sum < s->lastSum) s->lastSum = sum;   // (trucks taken off, a plan loaded: counted afresh)
        if (sum > s->lastSum) { s->loadsAt += sum - s->lastSum; s->lastSum = sum; }
        if (s->cur < 0) { s->cur = SiteNext(j, *s, 0); if (s->cur < (int)s->cells.size()) SiteGo(j, *s, "to dig first"); continue; }
        if (s->cur >= (int)s->cells.size()) continue;
        if (const Place* d = FindPlace(j.dig); !d || d->kind != PlaceKind::Dig) { SiteGo(j, *s, "to dig (its dig place had gone)"); continue; }
        double y = SiteGround(*s, s->cur);
        if (std::isnan(s->y0) && !std::isnan(y)) s->y0 = y;
        bool down = !std::isnan(y) && (s->hasGrade ? y <= s->grade + 0.25 : !std::isnan(s->y0) && y <= s->y0 - s->depth);
        bool noOre = false;   // ore first: the ore over this point is dug out (or it never had any), or dug down to its bottom (OreTick)
        if (!down && SiteOreKnown(*s)) {
            OreLook L = SiteOre(*s, s->cur); noOre = L.known && L.frac < 0.15;
            if (!std::isnan(j.oreFloorSeen) && !std::isnan(y) && y <= j.oreFloorSeen + 0.25) noOre = true;
        }
        if (!down && !noOre && s->loadsAt < s->loads) continue;
        s->done[s->cur] = 1;
        Log(0, "%s: %s point %d dug (%s)", j.name.c_str(), s->name.c_str(), s->cur + 1, down ? "the ground is down" : noOre ? "no ore left on top" : (std::to_string(s->loadsAt) + " truckloads").c_str());
        // the next one not yet done; any down to the grade already, or with no ore on top, are passed over
        int n = (int)s->cells.size(), next = SiteNext(j, *s, s->cur + 1);
        if (next >= n) {
            s->cur = n;
            Log(1, "%s: %s is dug out%s", j.name.c_str(), s->name.c_str(), j.active ? ", the job stopped" : "");
            if (j.active) { j.active = false; j.paused = false; }
            if (!j.loader.empty()) loaders[j.loader].orderVersion++;
            continue;
        }
        s->cur = next; SiteGo(j, *s, "next");
    }
    // a truck on its way to a load spot that has moved: to where it is now (not while it holds a one-lane road: once it is off it)
    for (auto& j : jobs) {
        const Place* lp = j.site ? FindPlace(j.load) : nullptr; if (!lp) continue;
        for (auto& t : j.trucks) {
            auto it = runs.find(t); if (it == runs.end()) continue; TruckRun& r = it->second; const MachineView* m = Mach(t);
            if (!m || r.st != Run::ToLoad || r.goal != lp->id || r.path.pts.empty() || r.ask || r.planning || r.backing || r.backingIn || !r.held.empty()) continue;
            if (Dist(r.path.pts.back().p, lp->p) > 3) StartLeg(r, *m, Run::ToLoad, lp->id, "the load spot moved, to");
        }
    }
}

std::string Board::SetJobSite(Job& j, int id) {
    if (id == 0) { if (j.site) Log(0, "%s: no longer works through an ore site", j.name.c_str()); j.site = 0; return ""; }
    DigSite* s = FindSite(id); if (!s) return "no such ore site";
    if (j.site == id) return "";
    for (auto& o : jobs) if (&o != &j && o.site == id) { o.site = 0; Log(1, "%s moved from %s to %s", s->name.c_str(), o.name.c_str(), j.name.c_str()); }
    j.site = id; s->lastSum = -1;
    if (s->cur >= 0 && s->cur < (int)s->cells.size() && !s->done[s->cur]) { SiteGo(j, *s, "to dig"); return ""; }
    s->cur = SiteNext(j, *s, 0);
    if (s->cur >= (int)s->cells.size()) Log(1, "%s is dug out already: press Start over on it to dig it again", s->name.c_str());
    else SiteGo(j, *s, "to dig first");
    return "";
}

// ---- ore first
bool IsOre(const std::string& m) {
    std::string s; for (char c : m) s += (char)std::tolower((unsigned char)c);
    return s.find("ore") != std::string::npos || s.rfind("quartz", 0) == 0;   // rusty_ore, rusty_ore_2, blue_ore_2; quartz, quartz_gravel
}

Board::OreLook Board::OreIn(V2 p, double h, double a0, double a1, double half) const {
    OreLook o; if (!oreGrid) return o;
    const OreGrid& g = *oreGrid; size_t N = (size_t)g.w * g.h;
    if (g.w < 1 || g.h < 1 || !(g.step > 0) || g.top.size() < N || g.ore.size() < N) return o;
    V2 u = Dir(h), v = Left(h); double lo[2] = {1e18, 1e18}, hi[2] = {-1e18, -1e18};
    for (double a : {a0, a1}) for (double b : {-half, half}) { V2 c = p + u * a + v * b; lo[0] = std::min(lo[0], c.x); hi[0] = std::max(hi[0], c.x); lo[1] = std::min(lo[1], c.z); hi[1] = std::max(hi[1], c.z); }
    int i0 = std::max(0, (int)std::floor((lo[0] - g.x0) / g.step)), i1 = std::min(g.w - 1, (int)std::ceil((hi[0] - g.x0) / g.step));
    int k0 = std::max(0, (int)std::floor((lo[1] - g.z0) / g.step)), k1 = std::min(g.h - 1, (int)std::ceil((hi[1] - g.z0) / g.step));
    std::map<int, int> all, ores; int ore = 0, ny = 0, deepN = 0; double th = 0, fl = 0, sy = 0; int nfl = 0;
    auto take = [&](size_t i) {
        o.n++; int m = g.top[i]; all[m]++; float t = g.ore[i]; if (i < g.y.size()) { sy += g.y[i]; ny++; }
        if (t > 0) { ore++; ores[m]++; th += t; if (t >= OreGrid::CAP) deepN++; else if (i < g.y.size()) { fl += g.y[i] - t; nfl++; } }   // (ore at the cap: deeper than is read, its bottom not known)
    };
    for (int k = k0; k <= k1; k++) for (int i = i0; i <= i1; i++) {
        V2 d = V2{g.x0 + i * g.step, g.z0 + k * g.step} - p; double a = Dot(d, u), b = Dot(d, v);
        if (a < a0 - 1e-6 || a > a1 + 1e-6 || std::fabs(b) > half + 1e-6) continue;
        take((size_t)k * g.w + i);
    }
    if (!o.n) {   // samples further apart than the strip is wide: the nearest one to its middle
        V2 c = p + u * ((a0 + a1) / 2); int i = (int)std::lround((c.x - g.x0) / g.step), k = (int)std::lround((c.z - g.z0) / g.step);
        if (i < 0 || k < 0 || i >= g.w || k >= g.h) return o;
        take((size_t)k * g.w + i);
    }
    o.known = true; o.frac = o.onTop = (double)ore / o.n; o.thick = ore ? th / ore : 0; o.deep = deepN * 2 > ore; o.floor = nfl && !o.deep ? fl / nfl : NAN; o.y = ny ? sy / ny : NAN;
    const std::map<int, int>& from = o.frac >= 0.2 ? ores : all; int best = -1, bn = 0;
    for (auto& kv : from) if (kv.second > bn) { bn = kv.second; best = kv.first; }
    o.top = best >= 0 && best < (int)g.mats.size() && !g.mats[best].empty() ? g.mats[best] : "material " + std::to_string(best);
    return o;
}
// how much of the top c m of a sample's column is ore (m): its layers from the top down
static double OreOfCut(const OreGrid& g, size_t i, double c) {
    double r0 = g.ore[i], gap = 1e9, under = 0;
    if (i < g.gap.size() && i < g.under.size()) { gap = g.gap[i] == 255 ? 1e9 : g.gap[i] * OreGrid::STEP; under = g.under[i] == 255 ? 1e9 : g.under[i] * OreGrid::STEP; }
    if (r0 >= OreGrid::CAP) r0 = 1e9;
    return std::min(c, r0) + Cl(c - r0 - gap, 0.0, under);
}
// What a loader digging at p, facing h, cuts first: the look along the dig line as OreIn (0..8 m), with frac made the ore's share
// by volume of the first 30 m3 (two or three truckloads) that stand above its cut, from 6 m short of the point on, 1.75 m each
// side. The cut: the grade (gy at p, rising gs a metre); without one, the floor it comes in on (the ground 3 to 6 m short of the
// point). Where the ground it comes in on is 1.25 m or more above the grade (at NE-ORE it was 0.6), where its bucket meets the
// ground is not known from the map: taken as at the point. Nothing above the cut (flat ground, no grade): as OreIn.
Board::OreLook Board::CutOre(V2 p, double h, bool graded, double gy, double gs) const {
    OreLook o = OreIn(p, h, 0, 8, 2); if (!o.known || !oreGrid) return o;
    const OreGrid& g = *oreGrid; size_t N = (size_t)g.w * g.h; if (g.y.size() < N) return o;
    V2 u = Dir(h), v = Left(h); const double A0 = -6, A1 = 8, HALF = 1.75, VOL = 30;
    struct C { double a; size_t i; }; std::vector<C> cs; double in = 0; int nin = 0;
    int i0 = std::max(0, (int)std::floor((p.x - 10 - g.x0) / g.step)), i1 = std::min(g.w - 1, (int)std::ceil((p.x + 10 - g.x0) / g.step));
    int k0 = std::max(0, (int)std::floor((p.z - 10 - g.z0) / g.step)), k1 = std::min(g.h - 1, (int)std::ceil((p.z + 10 - g.z0) / g.step));
    for (int k = k0; k <= k1; k++) for (int i = i0; i <= i1; i++) {
        V2 d = V2{g.x0 + i * g.step, g.z0 + k * g.step} - p; double a = Dot(d, u), b = Dot(d, v);
        if (a < A0 - 1e-6 || a > A1 + 1e-6 || std::fabs(b) > HALF + 1e-6) continue;
        size_t n = (size_t)k * g.w + i; cs.push_back({a, n}); if (a <= -3) { in += g.y[n]; nin++; }
    }
    if (cs.empty() || !nin) return o;
    in /= nin; double from = A0;
    double least = graded && !std::isnan(o.floor) && o.onTop >= 0.5 ? o.floor : -1e18;   // (a grade is not cut below the ore's bottom: OreTick)
    if (!graded) { gy = in; gs = 0; } else if (in - std::max(gy + gs * -4.5, least) >= 1.25) from = -0.51;
    std::sort(cs.begin(), cs.end(), [](const C& x, const C& y) { return x.a < y.a; });
    double vol = 0, ore = 0, cell = g.step * g.step; std::map<int, int> dirt;
    for (auto& c : cs) {
        if (c.a < from) continue;
        double d = g.y[c.i] - std::max(gy + gs * c.a, least); if (d < 0.1) continue;
        double oc = OreOfCut(g, c.i, d); vol += d * cell; ore += oc * cell; if (oc < d / 2) dirt[g.ore[c.i] > 0 ? -1 : g.top[c.i]]++;
        if (vol >= VOL) break;
    }
    if (vol < 2) return o;
    o.cutVol = vol; o.frac = ore / vol;
    if (o.frac < 0.35 && IsOre(o.top)) {   // ore up the bank, but not in what it cuts: named by what it does cut
        int best = -1, bn = 0; for (auto& kv : dirt) if (kv.first >= 0 && kv.second > bn) { bn = kv.second; best = kv.first; }
        o.top = best >= 0 && best < (int)g.mats.size() && !g.mats[best].empty() ? g.mats[best] : "what lies under a skin of " + o.top;
    }
    return o;
}
// What came out of the ground along the dig line since the survey before: the samples that came down 5 cm or more (from 8 m
// short of the point to 8 m on, 2.5 m each side), each by what its column was made of then. Kept for the last 15 m3 or so.
void Board::OreBites(Job& j, const Place* dig) {
    if (!dig || Dist(dig->p, j.biteAt) > 0.1 || std::fabs(Wrap(dig->h - j.biteH)) > 0.01) { j.biteVol = j.biteOre = 0; if (dig) { j.biteAt = dig->p; j.biteH = dig->h; } j.biteSeq = oreSeq; return; }
    if (j.biteSeq == oreSeq) return;
    bool next = oreSeq == j.biteSeq + 1; j.biteSeq = oreSeq;
    if (!next || !oreGrid || !orePrev) return;
    const OreGrid &a = *orePrev, &b = *oreGrid; size_t N = (size_t)b.w * b.h;
    if (a.w != b.w || a.h != b.h || a.step != b.step || a.x0 != b.x0 || a.z0 != b.z0 || a.y.size() < N || b.y.size() < N || a.ore.size() < N) return;
    V2 u = Dir(dig->h), v = Left(dig->h); double cell = b.step * b.step, vol = 0, ore = 0;
    int i0 = std::max(0, (int)std::floor((dig->p.x - 10 - b.x0) / b.step)), i1 = std::min(b.w - 1, (int)std::ceil((dig->p.x + 10 - b.x0) / b.step));
    int k0 = std::max(0, (int)std::floor((dig->p.z - 10 - b.z0) / b.step)), k1 = std::min(b.h - 1, (int)std::ceil((dig->p.z + 10 - b.z0) / b.step));
    for (int k = k0; k <= k1; k++) for (int i = i0; i <= i1; i++) {
        V2 d = V2{b.x0 + i * b.step, b.z0 + k * b.step} - dig->p; double al = Dot(d, u), si = Dot(d, v);
        if (al < -8 || al > 8 || std::fabs(si) > 2.5) continue;
        size_t n = (size_t)k * b.w + i; double c = a.y[n] - b.y[n]; if (c < 0.05) continue;
        vol += c * cell; ore += OreOfCut(a, n, c) * cell;
    }
    if (vol <= 0 || vol > 60) return;   // (more than any bucket takes between two surveys: not digging, the map read afresh)
    j.biteVol += vol; j.biteOre += ore;
    if (j.biteVol > 15) { double k = 15 / j.biteVol; j.biteVol *= k; j.biteOre *= k; }
}
Board::OreLook Board::SiteOre(const DigSite& s, int i) const {
    if (i < 0 || i >= (int)s.cells.size()) return OreLook();
    return OreIn(s.cells[i], s.h, 0, s.step, s.step / 2);   // its cell: ahead of the point, a step each way
}
bool Board::SiteOreKnown(DigSite& s) {
    if (!set.oreFirst || !oreGrid) return false;
    if (s.hasOre == 1) return true;   // once seen it stays so: when all the ore is dug, what is left is not dug for its dirt
    if (s.hasOre < 0 || now - s.oreAt > 5 || now < s.oreAt) {
        s.oreAt = now; bool any = false, known = false;
        for (int i = 0; i < (int)s.cells.size() && !any; i++) { OreLook L = SiteOre(s, i); known = known || L.known; any = L.known && L.frac >= 0.2; }
        s.hasOre = any ? 1 : known ? 0 : -1;
        if (any) Log(0, "%s: ore on top in places: the points with none are passed over", s.name.c_str());
    }
    return s.hasOre == 1;
}
int Board::SiteNext(Job& j, DigSite& s, int from) {
    int n = (int)s.cells.size(), passed = 0; bool ore = SiteOreKnown(s);
    auto pick = [&](int a, int b) {
        for (int i = a; i < b; i++) {
            if (s.done[i]) continue;
            if (s.hasGrade) { double yn = SiteGround(s, i); if (!std::isnan(yn) && yn <= s.grade + 0.25) { s.done[i] = 1; continue; } }
            if (ore) { OreLook L = SiteOre(s, i); if (L.known && L.frac < 0.15) { s.done[i] = 1; passed++; continue; } }
            return i;
        }
        return -1;
    };
    int r = pick(std::max(0, from), n); if (r < 0) r = pick(0, n);   // (one skipped earlier on)
    if (passed) Log(0, "%s: %s: %d point%s with no ore on top passed over", j.name.c_str(), s.name.c_str(), passed, passed == 1 ? "" : "s");
    return r < 0 ? n : r;
}

// the nearest a point comes to a stretch
static double SegDist(V2 p, V2 a, V2 b) { V2 d = b - a; double l2 = Dot(d, d), t = l2 > 0 ? Cl(Dot(p - a, d) / l2, 0.0, 1.0) : 0; return Dist(p, a + d * t); }

double Board::FaceAt(V2 p, double h) const {
    if (!navGrid) return NAN;
    const NavGrid& g = *navGrid; if (g.w < 2 || g.h < 2 || !(g.step > 0) || (int)g.y.size() < g.w * g.h) return NAN;
    auto at = [&](V2 q) { int i = (int)std::lround((q.x - g.x0) / g.step), k = (int)std::lround((q.z - g.z0) / g.step); return i < 0 || k < 0 || i >= g.w || k >= g.h ? NAN : (double)g.y[(size_t)k * g.w + i]; };
    double foot = at(p); if (std::isnan(foot)) return NAN;
    V2 u = Dir(h), v = Left(h); double top = -1e9; int n = 0;
    for (double a = 2; a <= 8.01; a += 1) for (double b = -1.5; b <= 1.51; b += 1.5) { double y = at(p + u * a + v * b); if (!std::isnan(y)) { top = std::max(top, y - foot); n++; } }
    return n ? top : NAN;
}
bool Board::DigTried(const Job& j, V2 p) const { for (V2 q : j.digFailed) if (Dist(p, q) < 4) return true; return false; }
V2 Board::DigHome(Job& j, const Place& dig) {   // where the user last put the dig place: the board's own moves are measured from there
    if (j.oreMoved && Dist(dig.p, j.oreSetTo) <= 0.1) return j.oreHome;
    if (Dist(dig.p, j.oreHome) > 0.1) j.digFailed.clear();   // put somewhere new by hand: what was found empty before is the user's to judge again
    j.oreMoved = false; j.oreHome = dig.p; return dig.p;
}
void Board::DigMovedTo(Job& j, Place& dig, V2 to, double h) {   // the board moves the dig place (the loader takes it as a new order)
    V2 was = dig.p; double wasH = dig.h; DigHome(j, dig); dig.p = to; dig.h = h; PlacePathsMoved(dig, was, wasH);
    j.oreMoved = true; j.oreSetTo = to;
    if (!j.loader.empty()) loaders[j.loader].orderVersion++;
}
// The face has gone back as it was dug: Steady Loader finds the pile's foot further along the dig line at every dig, and asks to
// move the dig place `by` m along its own heading (core.h FollowFace). Moved: it goes on from there, no new order (x, z: where it is
// now). Kept: on ground the place's check calls poor, off the ore onto dirt (ore first: OreTick and DigFailTick find it the ore
// elsewhere), more than 8 m further from the load spot than where it was put (the load spot stays: the trips to the truck grow,
// and Steady Loader's way back from it gets tight), or an ore site's point (the site moves it).
int Board::DigAdvance(const char* loader, double by, double* x, double* z) {
    if (!loader || !x || !z || !std::isfinite(by) || std::fabs(by) > 12 || std::fabs(by) < 0.05) return 0;
    std::lock_guard<std::mutex> l(mu);
    Job* j = JobOfLoader(loader); if (!j || IsDigger(loader) || j->site) return 0;
    Place* dig = FindPlace(j->dig); if (!dig || dig->kind != PlaceKind::Dig) return 0;
    const V2 to = dig->p + Dir(dig->h) * by; const Place* lp = FindPlace(j->load); if (lp && lp->kind != PlaceKind::Load) lp = nullptr;
    DigHome(*j, *dig); char b[200]; std::string no;
    if (!(Dist(dig->p, j->advAt) < 0.1)) j->advFrom = dig->p;   // put or moved there some other way: it follows the face from there
    if (ground && CheckSpot(*ground, PlaceKind::Dig, to, dig->h).level >= 2) no = "the ground there is poor";
    else if (lp && Dist(to, lp->p) > Dist(dig->p, lp->p) && Dist(to, lp->p) > Dist(j->advFrom, lp->p) + 8) { snprintf(b, sizeof b, "that is more than 8 m further from %s than where it was put (move the load spot along)", lp->name.c_str()); no = b; }
    else if (set.oreFirst && oreGrid) { OreLook now = DigOre(*dig), there = OreIn(to, dig->h, 0, 8, 2); if (now.known && now.onTop >= 0.35 && there.known && there.frac < 0.35) no = "the ore ends there"; }
    if (!no.empty()) {
        if (no != j->advNo) Log(1, "%s: %s's face has gone back %.0f m along its line, but %s stays where it is: %s", j->name.c_str(), loader, by, dig->name.c_str(), no.c_str());
        j->advNo = no; return 0;
    }
    j->advNo.clear();
    const V2 was = dig->p; const double wasH = dig->h; dig->p = to; PlacePathsMoved(*dig, was, wasH);
    if (dig->hasGrade && dig->onGrade && dig->gradeGroup < 0) dig->grade += dig->gradeSlope / 100 * by;   // a grade set by hand is given at the place, rising along its line: the same plane from where it is now (Steady Loader keeps it too, core.h FollowFace)
    j->oreMoved = true; j->oreSetTo = to; if (Dist(j->oreFloorAt, was) < 0.1) j->oreFloorAt = to;   // (home stays where it was set; the ore's bottom found there holds)
    snprintf(b, sizeof b, "moved %.0f m along its line %s", std::fabs(by), by > 0 ? "to the face as it was dug back" : "back toward a spill");
    Log(0, "%s: %s moves %s %.0f m along its line %s", j->name.c_str(), loader, dig->name.c_str(), std::fabs(by), by > 0 ? "to the face" : "back toward the spill");
    j->digMoved = b; j->digMovedAt = now; j->advAt = to; dirty = true;
    *x = to.x; *z = to.z; return 1;
}
bool Board::Diggable(V2 p, double h, bool graded) const {   // a loader gets something there: cut to a grade, or a face (ground not known: taken as so)
    if (graded) return true;
    double f = FaceAt(p, h); return std::isnan(f) || f >= 0.8;
}

// A new dig place for a job (ore first, nothing to dig): where a loader can stand on firm, flat ground at the TOE of a bank and cut
// into it, facing up the bank (not standing on it): its own ground check (CheckSpot, as the page's) good, or only fair when
// nothing good is in reach; the way there from the load spot drivable (CostGrid::Line, as the trucks' planner judges ground);
// the line clear of the load spot's truck; not back where it found nothing before. minOre > 0: that much ore along the line,
// else a face or ore (preferOre: ore first). Within `near` m of the dig place and `near` + 10 of home, and no more than
// reachLoad m from the load spot.
bool Board::FindDigSpot(const Job& j, const Place& dig, V2 home, double near, double reachLoad, double minOre, bool preferOre, DigSpot& out, bool* inWay) const {
    double gy, gs; bool graded = GradeOf(dig, gy, gs) && (dig.hasGrade || dig.gradeGroup >= 0);
    const Place* lp = FindPlace(j.load); if (lp && lp->kind != PlaceKind::Load) lp = nullptr;
    double step = navGrid ? std::max(1.0, navGrid->step) : oreGrid ? std::max(1.0, oreGrid->step) : 1;
    bool any = false; double best = 1e18;
    for (double x = -near; x <= near + 1e-6; x += step) for (double z = -near; z <= near + 1e-6; z += step) {
        V2 q = dig.p + V2{x, z}; double d = Dist(q, dig.p);
        if (d > near || d < 1 || Dist(q, home) > near + 10 || DigTried(j, q) || (lp && Dist(q, lp->p) > reachLoad)) continue;
        // which way it faces: up the steepest bank ahead (a face), else as the dig place faced
        double h = dig.h, rise = FaceAt(q, h);
        if (navGrid) for (int k = 0; k < 8; k++) { double hk = Wrap(k * PI / 4), r = FaceAt(q, hk); if (!std::isnan(r) && (std::isnan(rise) || r > rise + 0.3)) { rise = r; h = hk; } }
        bool face = !std::isnan(rise) && rise >= 0.8;
        if (!graded && !std::isnan(rise) && !face) continue;   // without a grade to cut to a loader needs a face (ground not known: as it is)
        OreLook o = (minOre > 0 || preferOre) && oreGrid ? OreIn(q, h, 0, 8, 2) : OreLook();
        bool ore = o.known && o.frac >= std::max(minOre, 0.6);
        if (minOre > 0 ? o.frac < minOre : !face && !ore) continue;
        V2 u = Dir(h);
        if (lp) { V2 bed = lp->p - Dir(lp->h) * 4.8, a = q - u * 6, e = q + u * 8; if (SegDist(lp->p, a, e) < 6 || SegDist(bed, a, e) < 6) { if (inWay) *inWay = true; continue; } }
        int level = 0;
        if (ground) {
            level = CheckSpot(*ground, PlaceKind::Dig, q, h).level; if (level >= 2) continue;
            V2 in = q - u * 6;   // it comes up to the face from 6 m back: from the load spot to there, and on to the face, over ground it can drive
            if (!ground->Line(in, q - u * 1, false) || (lp && !ground->Line(lp->p, in, false))) continue;
        }
        double score = level * 1000 + (preferOre && !ore ? 500 : 0) + d;
        if (score < best) { best = score; any = true; out.p = q; out.h = h; out.ore = o; out.level = level; out.face = face; out.isOre = ore; }
    }
    return any;
}

void Board::DigFailTick() {
    const double REACH = 40;   // m it looks about the dig place
    for (auto& j : jobs) {
        if (j.loader.empty() || !j.active || IsDigger(j.loader)) continue;
        auto lit = loaders.find(j.loader); if (lit == loaders.end()) continue;
        LoaderRun& lr = lit->second;
        Place* dig = FindPlace(j.dig); if (!dig || dig->kind != PlaceKind::Dig) continue;
        // a new "nothing to dig" from the loader; or the same words still there a while after the dig place moved (Steady Loader can
        // find nothing at the new place in the same tick it is told of it, so its words never change)
        bool fresh = lr.failAt >= 0 && lr.failAt > lr.failSeen;
        bool still = lr.failNow && lr.repT >= now - 1 && now - lr.failSeenT > 3 && now - j.digMovedAt > 3 && !DigTried(j, dig->p);
        if (!fresh && !still) continue;
        lr.failSeen = std::max(lr.failSeen, lr.failAt); lr.failSeenT = now;
        std::string why = lr.rep.problem;
        V2 home = DigHome(j, *dig);
        j.digFailed.push_back(dig->p); if (j.digFailed.size() > 32) j.digFailed.erase(j.digFailed.begin());
        if (DigSite* s = j.site ? FindSite(j.site) : nullptr) {   // an ore site: that point is done with, on to the next
            if (s->cur >= 0 && s->cur < (int)s->cells.size()) {
                s->done[s->cur] = 1; Log(1, "%s: %s point %d: nothing to dig there (%s), on to the next", j.name.c_str(), s->name.c_str(), s->cur + 1, why.c_str());
                int next = SiteNext(j, *s, s->cur + 1);
                if (next < (int)s->cells.size()) { s->cur = next; SiteGo(j, *s, "next"); j.digMoved = "nothing to dig at the last point: on to the next"; j.digMovedAt = now; continue; }
                s->cur = (int)s->cells.size(); Log(1, "%s: %s has nothing more to dig", j.name.c_str(), s->name.c_str());
            }
            continue;
        }
        // the nearest good face, ore first; reachable from the same load spot (no more than 25 m further than from where the user put it)
        const Place* lp = FindPlace(j.load); if (lp && lp->kind != PlaceKind::Load) lp = nullptr;
        DigSpot sp; bool done = FindDigSpot(j, *dig, home, REACH, lp ? Dist(home, lp->p) + 25 : 1e18, 0, set.oreFirst, sp, nullptr);
        if (done) {
            double d = Dist(sp.p, dig->p); const char* what = sp.isOre ? "an ore face" : "a face"; DigMovedTo(j, *dig, sp.p, sp.h);
            char b[200]; snprintf(b, sizeof b, "moved %.0f m to %s: nothing to dig where it was", d, what);
            Log(1, "%s: %s moves its dig place %.0f m to %s (where it was: %s)", j.name.c_str(), j.loader.c_str(), d, what, why.c_str());
            j.digMoved = b; j.digMovedAt = now;
        }
        if (!done) {
            Log(2, "%s: %s found nothing to dig and there is no face within %.0f m it can dig from its load spot: move the dig place", j.name.c_str(), j.loader.c_str(), REACH);
            j.digMoved = "nothing to dig there, and no face within 40 m: move the dig place"; j.digMovedAt = now;
        }
    }
}

void Board::OreTick() {
    const double REACH = 25, STAY = 0.35, GO = 0.6;   // m from where the dig place was set; ore on top along the dig line to stay, and to move there
    for (auto& j : jobs) {
        if (now - j.oreAt < 2 && now >= j.oreAt) continue;
        j.oreAt = now;
        Place* dig = FindPlace(j.dig); if (dig && dig->kind != PlaceKind::Dig) dig = nullptr;
        std::string note; char b[200];
        OreLook L = dig ? DigOre(*dig) : OreLook();
        OreBites(j, dig);
        // what the last bites were (once 8 m3, a truckload's half, or more of them was seen): told on the card, as advice. The board
        // moves nothing for it: where the loader digs is the user's to say
        bool bites = j.biteVol >= 8; double biteShare = bites ? j.biteOre / j.biteVol : 1; bool poor = bites && biteShare < 0.6;   // (0.6: between the two places at NE-ORE, 44% where the loads sold as dirt and 91% where they sold as ore)
        if (poor && !j.bitePoorSaid && j.active) { j.bitePoorSaid = true; Log(1, "%s: the last bites at %s were ~%.0f%% ore (%.0f m3 seen come out of the ground): the ore is not where the bucket cuts", j.name.c_str(), dig->name.c_str(), 100 * biteShare, j.biteVol); }
        if (!bites || biteShare >= 0.75) j.bitePoorSaid = false;
        auto thickWords = [&](const OreLook& K) { char t[48]; if (K.deep) snprintf(t, sizeof t, "over %.0f m of it", std::floor(OreGrid::CAP)); else snprintf(t, sizeof t, "%.1f m of it", K.thick); return std::string(t); };
        auto biteWords = [&] { char t[96] = ""; if (bites) snprintf(t, sizeof t, "; last bites ~%.0f%% ore%s", 100 * biteShare, poor ? ": move the dig place onto the ore?" : ""); return std::string(t); };
        // the ore's bottom along the dig line: found while it is mostly ore, and kept for that dig place while it is dug (as the ore
        // goes, less of the line shows it, but the bottom is where it was)
        if (!dig || !L.known || Dist(dig->p, j.oreFloorAt) > 0.1) j.oreFloorSeen = NAN;
        if (L.known && L.onTop >= 0.5 && !std::isnan(L.floor)) j.oreFloorSeen = L.floor;   // (onTop: by the samples up the line, as the bottom is)
        if (dig) j.oreFloorAt = dig->p;
        double floor = j.oreFloorSeen;
        bool atFloor = !std::isnan(floor) && !std::isnan(L.y) && L.y <= floor + 0.25;   // dug down to the ore's bottom: what is left is under it
        if (L.known && L.onTop >= STAY && !atFloor) {   // (by the samples with ore on top, as before: what it cuts is for the card only)
            if (L.cutVol > 0 && L.frac < STAY) snprintf(b, sizeof b, "digging %s (~%.0f%% ore in what it cuts first there: the ore is further up the bank)", L.top.c_str(), 100 * L.frac);
            else if (L.cutVol > 0) snprintf(b, sizeof b, "digging %s (%s; ~%.0f%% ore in what it cuts first)", L.top.c_str(), thickWords(L).c_str(), 100 * L.frac);
            else snprintf(b, sizeof b, "digging %s (%s)", L.top.c_str(), thickWords(L).c_str());
            note = b;
            if (j.oreMoved && Dist(dig->p, j.oreSetTo) < 0.1) { snprintf(b, sizeof b, ": moved %.0f m onto it from where it was set", Dist(dig->p, j.oreHome)); note += b; }
            note += biteWords();
        } else if (L.known) {
            note = atFloor ? "down to the bottom of the " + L.top : "digging " + L.top;
            note += biteWords();
            if (set.oreFirst && !j.site) {
                // where the dig place was set: the board's own moves are measured from there, so it never wanders off step by step
                V2 home = DigHome(j, *dig); double gy, gs; bool graded = GradeOf(*dig, gy, gs) && (dig->hasGrade || dig->gradeGroup >= 0); const Place* lp = FindPlace(j.load); if (lp && lp->kind != PlaceKind::Load) lp = nullptr;
                double reach = lp ? Dist(home, lp->p) + 15 : 1e18;   // and no further from the load spot than that
                // the nearest good toe of an ore bank (FindDigSpot); looked for again every 10 s at most while it cannot move there
                bool inWay = false, found = false; DigSpot sp; OreLook& T = sp.ore; V2& to = sp.p;
                if (now - j.oreLookAt >= 10 || now < j.oreLookAt || (j.active && !j.paused && now - j.oreMovedAt >= 20)) {
                    j.oreLookAt = now; found = FindDigSpot(j, *dig, home, REACH, reach, GO, true, sp, &inWay);
                    j.oreFound = found; j.oreFoundSpot = sp; j.oreInWay = inWay;
                } else { found = j.oreFound; sp = j.oreFoundSpot; inWay = j.oreInWay; }
                bool canMove = j.active && !j.paused && !j.loader.empty() && !IsDigger(j.loader);   // (an excavator never drives its tracks)
                if (!found) { snprintf(b, sizeof b, inWay ? " \xe2\x80\x94 the ore within %.0f m is where the trucks stand to load" : " \xe2\x80\x94 no ore within %.0f m", REACH); note += b; }
                else if (canMove && (now - j.oreMovedAt >= 20 || now < j.oreMovedAt)) {
                    double d = Dist(to, dig->p); DigMovedTo(j, *dig, to, sp.h); j.oreFound = false;
                    j.oreMovedAt = now; j.oreFloorAt = to; j.oreFloorSeen = T.floor;
                    Log(0, "%s: %s moved %.0f m onto %s (it was %s %s)", j.name.c_str(), dig->name.c_str(), d, T.top.c_str(), atFloor ? "down to the bottom of the" : "digging", L.top.c_str());
                    snprintf(b, sizeof b, "digging %s (%.1f m of it): moved %.0f m onto it from where it was set", T.top.c_str(), T.thick, Dist(to, j.oreHome)); note = b;
                } else {
                    snprintf(b, sizeof b, " \xe2\x80\x94 %s %.0f m away%s", T.top.c_str(), Dist(to, dig->p), canMove ? "" : j.loader.empty() || IsDigger(j.loader) ? "" : ": the dig place moves onto it when the job runs");
                    note += b;
                }
            }
        }
        // a grade is not cut below the ore's bottom (LoaderOrder). Changed by more than 15 cm only, so the loader is not told a new
        // grade at every survey
        floor = j.oreFloorSeen;
        double nf = set.oreFirst && !std::isnan(floor) ? std::ceil(floor * 10 - 1e-6) / 10 : NAN;
        if (std::isnan(nf) != std::isnan(j.oreFloor) || (!std::isnan(nf) && std::fabs(nf - j.oreFloor) > 0.15)) {
            double was = j.oreFloor; j.oreFloor = nf;
            if (dig && !j.loader.empty()) {   // told again only when the height it cuts to changes (a new one makes it start that dig afresh)
                double gy, gs;
                if (GradeOf(*dig, gy, gs) && (dig->hasGrade || dig->gradeGroup >= 0)) {
                    double a = std::isnan(was) ? gy : std::max(gy, was), c = std::isnan(nf) ? gy : std::max(gy, nf);
                    if (std::fabs(a - c) > 0.02) loaders[j.loader].orderVersion++;
                }
            }
        }
        j.oreNote = note;
    }
}

Json Board::SiteJ(const DigSite& s, bool progress) const {
    Json o = Json::Obj(); o.Set("id", s.id); o.Set("name", s.name);
    Json pts = Json::Arr(); for (auto& p : s.pts) pts.Push(Pt(p)); o.Set("pts", pts);
    o.Set("h", Wrap(s.h) / DEG); o.Set("step", s.step); o.Set("depth", s.depth); o.Set("loads", s.loads);
    o.Set("grade", s.hasGrade ? Json(s.grade) : Json());
    Json cs = Json::Arr(); for (auto& p : s.cells) cs.Push(Pt(p)); o.Set("cells", cs);
    std::string d; for (size_t i = 0; i < s.cells.size(); i++) d += i < s.done.size() && s.done[i] ? '1' : '0'; o.Set("done", d);
    o.Set("cur", s.cur); o.Set("loadsAt", s.loadsAt); o.Set("y0", s.y0);
    if (s.loadForSet) { Json f = Pt(s.loadFor); f.Push(Wrap(s.loadForH) / DEG); o.Set("loadFor", f); }
    if (progress) {   // for the page: its job, and how far the ground over the current point has come down
        int job = 0; for (auto& j : jobs) if (j.site == s.id) job = j.id; o.Set("job", job);
        double y = SiteGround(s, s.cur); o.Set("down", !std::isnan(y) && !std::isnan(s.y0) ? Json(s.y0 - y) : Json()); o.Set("y", y);
    }
    return o;
}

void Board::SitesToPlan(Json& plan) const { Json a = Json::Arr(); for (auto& s : sites) a.Push(SiteJ(s, false)); plan.Set("sites", a); }
void Board::SitesFromPlan(const Json& p) {   // (plan files from before ore sites have none)
    sites.clear();
    for (size_t i = 0; i < p["sites"].Size(); i++) {
        const Json& q = p["sites"][i]; DigSite s; s.id = (int)q["id"].Num(); s.name = q["name"].Str("Ore site").substr(0, 40);
        for (size_t k = 0; k < q["pts"].Size() && k < 64; k++) { V2 v{q["pts"][k][(size_t)0].Num(NAN), q["pts"][k][(size_t)1].Num(NAN)}; if (std::isfinite(v.x) && std::isfinite(v.z)) s.pts.push_back(v); }
        if (s.id <= 0 || s.pts.size() < 3 || FindSite(s.id)) continue;
        s.h = Wrap(q["h"].Num() * DEG); s.step = Cl(q["step"].Num(6), 2, 50); s.depth = Cl(q["depth"].Num(1.5), 0.2, 20); s.loads = (int)Cl(q["loads"].Num(8), 1, 200);
        s.hasGrade = q["grade"].t == Json::NUM; s.grade = q["grade"].Num();
        for (size_t k = 0; k < q["cells"].Size() && k < 2000; k++) { V2 v{q["cells"][k][(size_t)0].Num(NAN), q["cells"][k][(size_t)1].Num(NAN)}; if (std::isfinite(v.x) && std::isfinite(v.z)) s.cells.push_back(v); }
        s.oldH = s.h; s.oldStep = s.step; if (s.cells.empty()) SiteCells(s, nullptr);
        std::string d = q["done"].Str(); s.done.assign(s.cells.size(), 0); for (size_t k = 0; k < d.size() && k < s.cells.size(); k++) s.done[k] = d[k] == '1';
        s.cur = (int)Cl(q["cur"].Num(-1), -1, (double)s.cells.size()); s.loadsAt = (int)Cl(q["loadsAt"].Num(), 0, 1000); s.y0 = q["y0"].Num(NAN);
        if (q["loadFor"].Size() == 3) { s.loadFor = {q["loadFor"][(size_t)0].Num(), q["loadFor"][(size_t)1].Num()}; s.loadForH = q["loadFor"][(size_t)2].Num() * DEG; s.loadForSet = true; }
        sites.push_back(s); nextId = std::max(nextId, s.id + 1);
    }
}

Json Board::SiteCommand(const std::string& op, const Json& c) {
    auto err = [](const std::string& e) { Json o = Json::Obj(); o.Set("ok", false); o.Set("error", e); return o; };
    auto ok = [](int id) { Json o = Json::Obj(); o.Set("ok", true); if (id) o.Set("id", id); return o; };
    if (op == "site.set") {
        DigSite* s = c.Has("id") ? FindSite((int)c["id"].Num()) : nullptr;
        if (c.Has("id") && !s) return err("no such ore site");
        std::vector<V2> pts;
        if (c.Has("pts")) {
            for (size_t i = 0; i < c["pts"].Size(); i++) { const Json& q = c["pts"][i]; V2 p{q[(size_t)0].Num(NAN), q[(size_t)1].Num(NAN)}; if (!std::isfinite(p.x) || !std::isfinite(p.z)) return err("the outline's points need x and z"); if (pts.empty() || Dist(pts.back(), p) > 0.5) pts.push_back(p); }
            if (pts.size() > 2 && Dist(pts.front(), pts.back()) <= 0.5) pts.pop_back();   // closed by clicking the first point again
            if (pts.size() < 3) return err("an ore site needs three corners or more");
            if (pts.size() > 64) return err("64 corners at most");
            if (Area(pts) < 16) return err("that area is too small to dig");
        } else if (!s) return err("pts (the outline) is needed");
        if (c.Has("h") && c["h"].t != Json::NUM && c["h"].t != Json::NUL) return err("h must be a heading in degrees");
        for (const char* k : {"step", "depth", "loads"}) if (c.Has(k) && (c[k].t != Json::NUM || !std::isfinite(c[k].n) || c[k].n <= 0)) return err(std::string(k) + " must be a number above 0");
        if (c.Has("grade") && c["grade"].t != Json::NUM && c["grade"].t != Json::NUL) return err("grade must be a height or null");
        std::string loader = c["loader"].Str(); if (c.Has("loader") && loader.empty()) return err("loader: which loader digs it");
        Job* toJob = nullptr; if (c.Has("job") && c["job"].Num() != 0) { toJob = FindJob((int)c["job"].Num()); if (!toJob) return err("no such job"); }
        bool isNew = !s;
        if (isNew) {
            DigSite n; n.id = nextId++;
            for (int k = 1;; k++) { std::string t = "Ore site " + std::to_string(k); bool used = false; for (auto& q : sites) if (q.name == t) used = true; if (!used) { n.name = t; break; } }
            sites.push_back(n); s = &sites.back();
        }
        if (c.Has("name") && !c["name"].Str().empty()) s->name = c["name"].Str().substr(0, 40);
        if (c.Has("step")) s->step = Cl(c["step"].Num(), 2, 50);
        if (c.Has("depth")) s->depth = Cl(c["depth"].Num(), 0.2, 20);
        if (c.Has("loads")) s->loads = (int)Cl(std::round(c["loads"].Num()), 1, 200);
        if (c.Has("grade")) { s->hasGrade = c["grade"].t == Json::NUM; s->grade = c["grade"].Num(); }
        // which way it is dug: as asked, else from where its loader stands into the middle of the area (so the first row is the
        // edge nearest the loader)
        const MachineView* lm = Mach(!loader.empty() ? loader : toJob ? toJob->loader : JobOfSite(s->id) ? JobOfSite(s->id)->loader : "");
        bool newH = false;
        if (c["h"].t == Json::NUM) { s->h = Wrap(c["h"].Num() * DEG); newH = true; }
        else if (isNew || (c.Has("h") && c["h"].t == Json::NUL)) { V2 mid = Middle(pts.empty() ? s->pts : pts); s->h = lm && Dist(lm->o.p, mid) > 1 ? HeadingOf(mid - lm->o.p) : 0; newH = true; }
        bool remake = isNew || !pts.empty() || newH || c.Has("step");
        if (!pts.empty()) s->pts = pts;
        Job* j = JobOfSite(s->id);
        if (remake) {
            V2 from = lm ? lm->o.p : V2{}; SiteCells(*s, lm ? &from : nullptr);
            if (j) { s->cur = SiteNext(*j, *s, 0); if (s->cur < (int)s->cells.size()) SiteGo(*j, *s, "to dig (the site changed)"); }
        } else if (j && c.Has("grade") && s->cur >= 0 && s->cur < (int)s->cells.size()) SiteGo(*j, *s, "to dig");
        if (!loader.empty()) {   // as dig.here: the loader's job, made when it has none
            Job* lj = JobOfLoader(loader);
            if (!lj) { jobs.push_back(Job{nextId++}); lj = &jobs.back(); lj->loader = loader; lj->name = "Job " + std::to_string(lj->id); Log(0, "%s: new job %s", loader.c_str(), lj->name.c_str()); JobChanged(*lj); }
            toJob = lj;
        }
        if (toJob) SetJobSite(*toJob, s->id);
        if (isNew) Log(0, "%s: %d dig points, %.0f m apart", s->name.c_str(), (int)s->cells.size(), s->step);
        Json o = ok(s->id); if (Job* jj = JobOfSite(s->id)) o.Set("job", jj->id); return o;
    }
    DigSite* s = FindSite((int)c["id"].Num()); if (!s) return err("no such ore site");
    Job* j = JobOfSite(s->id);
    if (op == "site.del") {
        if (j) j->site = 0;   // its dig place stays where it is
        int id = s->id; sites.erase(std::remove_if(sites.begin(), sites.end(), [&](const DigSite& x) { return x.id == id; }), sites.end());
        return ok(0);
    }
    if (op == "site.skip") {   // this point is no good (or done): on to the next
        if (s->cur < 0 || s->cur >= (int)s->cells.size()) return err("no point is being dug");
        s->loadsAt = s->loads; s->y0 = NAN;   // done at the next tick, the same way as one dug out
        if (!j) { s->done[s->cur] = 1; while (s->cur < (int)s->cells.size() && s->done[s->cur]) s->cur++; }
        return ok(s->id);
    }
    if (op == "site.reset") {   // all of it again (it was dug, but not deep enough)
        s->done.assign(s->cells.size(), 0); s->cur = j ? 0 : -1; s->y0 = NAN; s->loadsAt = 0; s->hasOre = -1;
        if (j) SiteGo(*j, *s, "to dig (started over)");   // (a point with no ore on top is passed over at the next tick)
        return ok(s->id);
    }
    return err("unknown op '" + op + "'");
}

}  // namespace fb
