// Fleet Board: ore sites. Kyle draws an area on the map and gives it to a loader; the board then moves the job's dig place
// through it, one point after another, so Steady Loader digs the whole area without a new "Dig here" for every face.
//
// The points: rows across the way the loader digs (DigSite::h), the row at the edge the loader comes from first, each row
// walked end to end and the next one back the other way, so the loader never has far to go and always digs into a face
// with the dug-out ground behind it (where its trucks stand). A point is done when the survey's ground over it has come
// down by the site's depth (or to its grade), or, where the ground is not known or does not seem to change, after a set
// number of truckloads from it.
#include "nav.h"
#include <cstdio>
#include <cstring>
#include <algorithm>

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
    s.cur = -1; s.y0 = NAN; s.loadsAt = 0;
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
        if (s->cur < 0) { s->cur = 0; while (s->cur < (int)s->cells.size() && s->done[s->cur]) s->cur++; if (s->cur < (int)s->cells.size()) SiteGo(j, *s, "to dig first"); continue; }
        if (s->cur >= (int)s->cells.size()) continue;
        if (const Place* d = FindPlace(j.dig); !d || d->kind != PlaceKind::Dig) { SiteGo(j, *s, "to dig (its dig place had gone)"); continue; }
        double y = SiteGround(*s, s->cur);
        if (std::isnan(s->y0) && !std::isnan(y)) s->y0 = y;
        bool down = !std::isnan(y) && (s->hasGrade ? y <= s->grade + 0.25 : !std::isnan(s->y0) && y <= s->y0 - s->depth);
        if (!down && s->loadsAt < s->loads) continue;
        s->done[s->cur] = 1;
        Log(0, "%s: %s point %d dug (%s)", j.name.c_str(), s->name.c_str(), s->cur + 1, down ? "the ground is down" : (std::to_string(s->loadsAt) + " truckloads").c_str());
        // the next one not yet done; with a grade, any that are down to it already are passed over
        int n = (int)s->cells.size(), next = s->cur + 1;
        for (; next < n; next++) {
            if (s->done[next]) continue;
            double yn = SiteGround(*s, next);
            if (s->hasGrade && !std::isnan(yn) && yn <= s->grade + 0.25) { s->done[next] = 1; continue; }
            break;
        }
        if (next >= n) for (next = 0; next < n && s->done[next]; next++) {}   // one skipped earlier on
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
    for (s->cur = 0; s->cur < (int)s->cells.size() && s->done[s->cur]; s->cur++) {}
    if (s->cur >= (int)s->cells.size()) Log(1, "%s is dug out already: press Start over on it to dig it again", s->name.c_str());
    else SiteGo(j, *s, "to dig first");
    return "";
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
            if (j) { int cur = 0; while (cur < (int)s->cells.size() && s->done[cur]) cur++; s->cur = cur; if (cur < (int)s->cells.size()) SiteGo(*j, *s, "to dig (the site changed)"); }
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
        s->done.assign(s->cells.size(), 0); s->cur = j ? 0 : -1; s->y0 = NAN; s->loadsAt = 0;
        if (j) SiteGo(*j, *s, "to dig (started over)");
        return ok(s->id);
    }
    return err("unknown op '" + op + "'");
}

}  // namespace fb
