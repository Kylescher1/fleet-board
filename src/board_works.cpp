// Fleet Board: road works. A dozer grades a road in passes, and the board keeps an eye on how worn each road is.
//
// A GRADING JOB is a dozer and a road (one drawn on the board, or one staked out in the game with grade sticks), and
// how wide a strip of it to grade. The strip is cut into passes side by side, each one blade wide less an overlap.
// For each pass the dozer:
//   1. lifts its blade (Raise), so that it never drags it on the way;
//   2. drives to the pass's start through the board's own routes, as "machine.goto" would (ToStart);
//   3. lowers the blade (Lower), drives the pass at grading speed (Pass), and lifts the blade at its end (Lift).
// Passes go up and down the road in turn: a tracked machine turns round on the spot between them. The person and
// machine rules of the haul trucks hold here as well (ObstacleLimit): it keeps its distance to anything ahead on
// its pass, and nothing moves, not even the blade, while someone stands near it.
//
// WEAR: each road keeps
//   - the metres haul trucks have driven over it since it was last graded (loaded: counted twice), against its length
//     times `gradeEveryTrips`;
//   - how fast trucks on it really go against what their route planned for there (a rough road slows them down);
//   - what its surface is like: the road condition's score (roadcond.h: potholes, ruts, heaps, washboard and side slope
//     found in the surveyed heights, at 0.25 m along the roads); without it, the mean bumps of the 1 m ground along it.
// Its CONDITION (0 worn out .. 100 just graded) is a mix of the three. A job set to UPKEEP waits once it is done and
// starts again by itself when the road's condition falls below its mark.
//
// FEEDING a dig face is the same machinery pointed the other way: the dozer starts `reach` m beyond the loader's dig
// face (on the far side of the pile, from the loader), pushes towards the face with the blade down and stops
// keepDist + 3 m short of it (outside the loader's room, so the two never meet), lifts the blade, goes back, and does
// the next lane over, round and round. With the ground known it waits while the pile at the face already stands
// `feedBelow` m or more over the loader's ground.
//
// CLEARING a road of trees: the survey gives every standing tree. Those on the road's strip, and `side` m beyond each
// of its edges (not past its ends), are taken in stands (trees under 10 m apart along the road), and the dozer drives
// through each stand along the road with its blade down, from 8 m before it to 4 m past it, on the stand's side of the
// line. A dozer knocks trees down in the game. Beside the road the ground is not built: a pass there that would cross
// water or a bank steeper than 1 in 2 is left out, and its trees are reported as out of reach.
// Rocks (the game's boulders) are not cleared: they are objects of their own that the board cannot read yet (no
// offset of their list is known; the ground's "rock" layer is bedrock, and the heights run under a boulder, not over it).
// Once over them all it looks at the survey again and goes over what still stands, twice at most. Wet ground on
// a road is only reported: a dozer cannot build it up without fill brought in.
//
// Not known yet, from the game: which control input moves a dozer's blade ("dozer blade input", default +08, the
// lift lever every machine has), and how far the blade is down. So the blade is driven down and up for a set time
// (`bladeSeconds` up, 1.6 times that down, so that it surely meets the ground whatever height it starts from) and then held; the controls lab's "blade down" and "blade up" tests show what the input does.
#include "board.h"
#include "nav.h"
#include "roadcond.h"
#include <algorithm>
#include <cmath>

namespace fb {

const char* GradeName(Grade g) {
    switch (g) {
    case Grade::Idle: return "idle"; case Grade::Raise: return "lifting the blade"; case Grade::ToStart: return "to the pass";
    case Grade::Lower: return "lowering the blade"; case Grade::Pass: return "grading"; case Grade::Lift: return "lifting the blade";
    case Grade::Done: return "done"; case Grade::Back: return "backing off"; case Grade::Full: return "pile is high enough"; default: return "waiting for wear";
    }
}

static Json WErr(const std::string& e) { Json o = Json::Obj(); o.Set("ok", false); o.Set("error", e); return o; }
static Json WOk() { Json o = Json::Obj(); o.Set("ok", true); return o; }
static double LineLen(const std::vector<V2>& p) { double l = 0; for (size_t i = 1; i < p.size(); i++) l += Dist(p[i - 1], p[i]); return l; }
static double DistToLine(const std::vector<V2>& p, V2 q) {
    double best = 1e18;
    for (size_t i = 1; i < p.size(); i++) { double t = SegT(p[i - 1], p[i], q); best = std::min(best, Dist(q, p[i - 1] + (p[i] - p[i - 1]) * t)); }
    return best;
}

bool Board::RoadLine(int id, std::vector<V2>& pts, std::string* name, bool* oneLane) const {
    if (id > 0) for (auto& r : roads) if (r.id == id) { pts = r.pts; if (name) *name = r.name; if (oneLane) *oneLane = r.oneLane; return pts.size() >= 2; }
    size_t k = 0;   // (net->info has the staked roads first, in this order)
    if (id < 0) for (auto& r : staked) if (k++, r.id == id) {
        if (Removed(r.key)) return false;
        pts = r.pts;
        if (oneLane) {   // as set on the board, or else as the board's road graph took it
            auto p = prefs.find(r.key); int lanes = p == prefs.end() ? 0 : p->second.lanes;
            *oneLane = lanes != 2; if (lanes == 0 && net && !graphDirty && k - 1 < net->info.size()) *oneLane = net->info[k - 1].oneLane;
        }
        if (name) { auto it = prefs.find(r.key); *name = it != prefs.end() && !it->second.name.empty() ? it->second.name : !r.name.empty() ? r.name : "staked road " + std::to_string(-id); }
        return pts.size() >= 2;
    }
    return false;
}
GradeJob* Board::FindGradeJob(int id) { for (auto& j : gradeJobs) if (j.id == id) return &j; return nullptr; }

// passes side by side over a strip `width` wide round a road's line, for a tool (blade, drum) `tool` wide whose passes
// overlap by `overlap` at least; and pass k's offset to the left of the line: the outer passes reach the strip's edges,
// the first one on the right. (A dozer's grading passes, and a roller's strips: board_roll.cpp)
int PassCount(double width, double tool, double overlap) {
    if (width <= tool + 0.05) return 1;
    return 1 + (int)std::ceil((width - tool) / std::max(0.1, tool - overlap) - 1e-6);
}
double PassOffset(double width, double tool, int pass, int passes) {
    double step = passes > 1 ? std::max(0.0, width - tool) / (passes - 1) : 0;
    return -step * (passes - 1) / 2 + step * pass;
}

// the strip is `width` wide round the road's line, its passes spread evenly over it (they overlap by 15% at least);
// pass k runs `off` to the left of the line as the road is drawn,
// even passes the way it is drawn and odd ones back
Path Board::PassPath(const GradeJob& j, int pass, int passes) const {
    Path P; std::vector<V2> line;
    if (j.feed) {   // from `reach` beyond the face towards it, stopping short of the loader's room; lanes side by side
        const Place* d = FindPlace(j.dig); if (!d) return P;
        double step = passes > 1 ? std::max(0.0, j.width - set.bladeWidth) / (passes - 1) : 0, off = -step * (passes - 1) / 2 + step * pass;
        V2 in = Dir(d->h), side = Left(d->h), stopAt = d->p + in * (set.keepDist + 3) + side * off;
        line = {stopAt + in * j.reach, stopAt};
        double s = 0; for (size_t i = 0; i < line.size(); i++) { if (i) s += Dist(line[i - 1], line[i]); PathPt q; q.p = line[i]; q.s = s; P.pts.push_back(q); }
        P.direct = true; return P;
    }
    if (!RoadLine(j.road, line)) return P;
    double off = PassOffset(j.width, set.bladeWidth, pass, passes);
    std::vector<V2> pts;
    for (size_t i = 0; i < line.size(); i++) {
        V2 a = line[i > 0 ? i - 1 : 0], b = line[std::min(i + 1, line.size() - 1)];
        V2 d = b - a; double l = Len(d); if (l < 1e-6) continue;
        V2 left{d.z / l, -d.x / l};   // Left(HeadingOf(d))
        pts.push_back(line[i] + left * off);
    }
    if (pass % 2) std::reverse(pts.begin(), pts.end());
    double s = 0;
    for (size_t i = 0; i < pts.size(); i++) { if (i) s += Dist(pts[i - 1], pts[i]); PathPt q; q.p = pts[i]; q.s = s; P.pts.push_back(q); }
    P.direct = true;
    return P;
}

std::vector<Path> Board::TreePasses(int road, double width, int* count, double side, int* away) const {
    std::vector<Path> out; if (count) *count = 0; if (away) *away = 0;
    std::vector<V2> line; if (!navGrid || !RoadLine(road, line)) return out;
    Path R; double s = 0;
    for (size_t i = 0; i < line.size(); i++) { if (i) s += Dist(line[i - 1], line[i]); PathPt q; q.p = line[i]; q.s = s; R.pts.push_back(q); }
    const double L = R.Length(), road2 = width / 2, half = road2 + std::max(0.0, side);   // the road's half, and the cleared strip's
    struct T { double s, lat; }; std::vector<T> ts;
    for (V2 t : navGrid->trees) {
        double lat = 0, ss = R.Project(t, 0, L, &lat), d = Dist(R.At(ss), t);
        // on the strip: the road's own (round its ends too, as before), or the margins beside it (not past its ends: no pass goes there)
        if (d <= road2 + 0.5 || (d <= half + 0.5 && ss > 0.01 && ss < L - 0.01)) ts.push_back({ss, lat});
    }
    if (count) *count = (int)ts.size();
    std::sort(ts.begin(), ts.end(), [](const T& a, const T& b) { return a.s < b.s; });
    auto leftAt = [&](double at) { V2 d = R.At(std::min(L, at + 0.5)) - R.At(std::max(0.0, at - 0.5)); double l = Len(d); return l > 1e-6 ? V2{d.z / l, -d.x / l} : V2{0, 0}; };
    const NavGrid& G = *navGrid;
    auto cell = [&](V2 p) -> long { long i = std::lround((p.x - G.x0) / G.step), k = std::lround((p.z - G.z0) / G.step); return i < 0 || k < 0 || i >= G.w || k >= G.h ? -1 : k * G.w + i; };
    for (size_t i = 0; i < ts.size();) {
        // a stand: trees under 10 m apart along the road AND within one blade's reach across it (so trees on
        // opposite sides of a wide road get a pass each, not one down the middle that misses both)
        size_t k = i; double lat = ts[i].lat, lo = ts[i].lat, hi = ts[i].lat;
        while (k + 1 < ts.size() && ts[k + 1].s - ts[k].s < 10 && std::max(hi, ts[k + 1].lat) - std::min(lo, ts[k + 1].lat) <= set.bladeWidth * 0.75) {
            k++; lat += ts[k].lat; lo = std::min(lo, ts[k].lat); hi = std::max(hi, ts[k].lat);
        }
        lat /= (double)(k - i + 1); double off = half > 1.2 ? Cl(lat, -(half - 1.2), half - 1.2) : 0;
        double s0 = std::max(0.0, ts[i].s - 8), s1 = std::min(L, ts[k].s + 4); if (s1 - s0 < 6) s1 = std::min(L, s0 + 6);
        Path P; double ps = 0; V2 prev;
        for (double a = s0; ; a = std::min(s1, a + 2)) {
            PathPt q; q.p = R.At(a) + leftAt(a) * off; if (!P.pts.empty()) ps += Dist(prev, q.p); q.s = ps; prev = q.p; P.pts.push_back(q);
            if (a >= s1) break;
        }
        // off the road (in the margins) the ground is not built: a pass through water, or up or down a bank a dozer
        // should not take with its blade down, is left out and its trees reported as out of reach
        bool ok = true;
        if (std::fabs(off) > road2 - 1.2 + 0.01)
            for (size_t n = 0; ok && n < P.pts.size(); n++) {
                long c = cell(P.pts[n].p); if (c < 0) { ok = false; break; }
                if ((size_t)c < G.water.size() && G.water[c] > 0.3f) ok = false;
                if (n && (size_t)c < G.y.size()) { long b = cell(P.pts[n - 1].p); double run = P.pts[n].s - P.pts[n - 1].s; if (b >= 0 && run > 0.5 && std::fabs(G.y[c] - G.y[b]) / run > 0.5) ok = false; }
            }
        if (!ok) { if (away) *away += (int)(k - i + 1); }
        else { P.direct = true; if (P.pts.size() >= 2) out.push_back(P); }
        i = k + 1;
    }
    return out;
}

double Board::PileAt(const GradeJob& j) const {
    const Place* d = FindPlace(j.dig); if (!d || !ground) return -1;
    V2 in = Dir(d->h), side = Left(d->h), stand = d->p - in * 4;
    if (!ground->In(stand, 1)) return -1;
    double sum = 0; int n = 0;
    for (double a = 1; a <= 8; a += 1) for (double b = -j.width / 2; b <= j.width / 2 + 1e-6; b += 1) { V2 q = d->p + in * a + side * b; if (ground->In(q, 1)) { sum += ground->y[ground->At(q)]; n++; } }
    return n ? sum / n - ground->y[ground->At(stand)] : -1;
}

double Board::Condition(int road, const RoadWear& w, double len, Json* parts) const {
    double traffic = Cl(w.metres / std::max(1.0, len * set.gradeEveryTrips), 0, 1);
    double slow = w.slowN >= 20 ? Cl((0.9 - w.slow) / 0.4, 0, 1) : 0;
    double rough = w.surface >= 0 ? Cl((w.surface - 10) / 50, 0, 1) : w.rough >= 0 ? Cl((w.rough - 0.04) / 0.16, 0, 1) : -1;   // surface 10: good, 60: bad
    double bad = rough >= 0 ? 0.45 * traffic + 0.2 * slow + 0.35 * rough : 0.7 * traffic + 0.3 * slow;
    if (parts) { parts->Set("traffic", traffic); parts->Set("slow", slow); parts->Set("rough", rough >= 0 ? Json(rough) : Json()); }
    return 100 * (1 - Cl(bad, 0, 1));
}

// ---------------------------------------------------------------------------------------------------------------
// wear: twice a second, from where the haul trucks went and how fast
void Board::WearTick() {
    if (wearT >= 0 && now - wearT < 0.5) return;
    wearT = now;
    struct L { int id; std::vector<V2> pts; double len; };
    std::vector<L> ls;
    for (auto& r : roads) if (r.pts.size() >= 2) ls.push_back({r.id, r.pts, LineLen(r.pts)});
    for (auto& r : staked) if (r.pts.size() >= 2 && !LeftOut(r.key)) ls.push_back({r.id, r.pts, LineLen(r.pts)});
    for (auto& l : ls) {
        RoadWear& w = wear[l.id];
        double shape = l.pts.size(); for (size_t i = 0; i < l.pts.size(); i++) shape += (l.pts[i].x * 1.31 + l.pts[i].z * 2.17) * (i + 1);
        if (shape != w.shape) { w.shape = shape; w.roughOf = nullptr; w.treesOf = nullptr; }   // redrawn or moved: what is on it is read again
        if (ground && w.roughOf != ground.get()) {   // new ground: the bumps along it, every 2 m
            double sum = 0; int n = 0;
            for (size_t i = 1; i < l.pts.size(); i++) {
                double sl = Dist(l.pts[i - 1], l.pts[i]);
                for (double a = 0; a < sl; a += 2) { V2 q = l.pts[i - 1] + (l.pts[i] - l.pts[i - 1]) * (a / sl); if (ground->In(q, 1)) { sum += ground->rough[ground->At(q)]; n++; } }
            }
            w.rough = n ? sum / n : -1; w.roughOf = ground.get();
            double wet = 0; bool in = false; w.wetAt.clear();   // and how much of it is in water or soft wet ground, and where
            for (size_t i = 1; i < l.pts.size(); i++) {
                double sl = Dist(l.pts[i - 1], l.pts[i]);
                for (double a = 0; a < sl; a += 2) {
                    V2 q = l.pts[i - 1] + (l.pts[i] - l.pts[i - 1]) * (a / sl); bool isWet = false;
                    if (ground->In(q, 1)) { int k = ground->At(q); isWet = ground->water[k] > 0.3 || ground->bog[k] > 0.5; }
                    if (isWet) { wet += std::min(2.0, sl - a); if (!in) w.wetAt.push_back({q, q}); w.wetAt.back().second = q; }
                    in = isWet;
                }
            }
            w.wet = wet;
        }
        if (navGrid && w.treesOf != navGrid.get()) { int n = 0; TreePasses(l.id, 7, &n); w.trees = n; w.treesOf = navGrid.get(); }
        const RoadCondition* c = conds ? conds->Find(l.id) : nullptr;
        if (c && c->known) { w.surface = c->score; w.spots = (int)c->spots.size(); } else { w.surface = -1; w.spots = 0; }
    }
    for (auto& kv : mach) {
        const MachineView& m = kv.second;
        if (now - m.seen > 1 || (m.o.kind != Kind::Hauler && m.o.kind != Kind::Truck)) { wearPrev.erase(kv.first); continue; }
        auto pv = wearPrev.find(kv.first);
        if (pv == wearPrev.end()) { wearPrev[kv.first] = m.o.p; continue; }
        double d = Dist(m.o.p, pv->second); pv->second = m.o.p;
        if (d < 0.2 || d > 30) continue;   // standing, or put somewhere else
        auto rn = runs.find(kv.first); bool loaded = (rn != runs.end() && rn->second.loaded) || (m.o.kgKnown && m.o.kg > 2000);
        for (auto& l : ls) {
            if (DistToLine(l.pts, m.o.p) > 4) continue;
            RoadWear& w = wear[l.id]; w.metres += d * (loaded ? 2 : 1);
            // its speed against the route's plan for here, on the open part of a route, not held up by anything
            if (rn == runs.end()) continue;
            const TruckRun& r = rn->second; const Path& P = r.path;
            if (!r.controlling || !P.planned || P.pts.empty() || !(r.st == Run::ToLoad || r.st == Run::ToDump) || r.backing || r.yielding || !r.waitingFor.empty() || !r.blockedBy.empty()) continue;
            if (r.s < 15 || P.Length() - r.s < 25) continue;
            double plan = set.maxSpeed / 3.6;
            for (const PathPt& q : P.pts) if (q.s > r.s - 5 && q.s < r.s + 10) plan = std::min(plan, q.v);
            for (const Span& sp : P.spans) if (r.s >= sp.s0 && r.s <= sp.s1) plan = std::min(plan, set.laneSpeed / 3.6);
            if (plan < 1.5) continue;
            double ratio = Cl(std::fabs(m.o.v) / plan, 0, 1.2);
            w.slowN++; w.slow += (ratio - w.slow) / std::min(w.slowN, 60);
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------
void Board::StopGrade(GradeRun& g, const char* why) {
    if (g.transit) {   // its trip to the pass is a run of the board's own: end that too
        auto it = runs.find(g.tr.name);
        if (it != runs.end() && it->second.job == 0) StopRun(it->second, why);
        g.transit = false;
    }
    if (g.controlling) g.releaseOnce = true;
    g.controlling = false; g.st = Grade::Idle; g.why = why; g.tr.path = Path(); g.tr.s = 0;
}
void Board::WorksStopAll() {
    for (auto& rj : rolls) if (rj.active) EndRoll(rj, "everything stopped");
    for (auto& j : gradeJobs) j.active = false;
    for (auto& kv : grades) if (kv.second.st != Grade::Idle) StopGrade(kv.second, "everything stopped");
}
void Board::WorksRelease(const std::string& machine, const char* why) {
    if (RollJob* rj = RollOf(machine)) EndRoll(*rj, why);   // a roller (board_roll.cpp)
    auto it = grades.find(machine); if (it == grades.end()) return;
    GradeJob* j = FindGradeJob(it->second.job); if (j) j->active = false;
    if (it->second.st != Grade::Idle) { StopGrade(it->second, why); if (j) Log(1, "%s stopped: %s", j->name.c_str(), why); }
}

void Board::WorksTick(std::vector<Controls>& out) {
    WearTick();
    for (auto& j : gradeJobs) {
        if (j.dozer.empty()) continue;
        GradeRun& g = grades[j.dozer];
        if (g.job != j.id) { if (g.st != Grade::Idle && g.job) continue; g = GradeRun(); g.job = j.id; g.tr.name = j.dozer; }
        // upkeep: a finished job waits for its road to wear, and starts again
        if (j.upkeep && !j.feed && !j.clear && !j.active && (g.st == Grade::Done || g.st == Grade::Waiting || g.st == Grade::Idle) && g.why != "everything stopped") {
            std::vector<V2> line; RoadLine(j.road, line);
            auto wi = wear.find(j.road);
            if (!line.empty() && wi != wear.end() && wi->second.graded >= 0) {
                double cond = Condition(j.road, wi->second, LineLen(line));
                if (cond < j.below) {
                    const MachineView* m = Mach(j.dozer); auto rn = runs.find(j.dozer);
                    bool free = m && now - m->seen < 1 && j.dozer != seated && (rn == runs.end() || (!rn->second.controlling && rn->second.st == Run::Idle));
                    if (free) { j.active = true; g.st = Grade::Idle; Log(0, "%s: the road is worn (%.0f%%), %s grades it again", j.name.c_str(), cond, j.dozer.c_str()); }
                    else g.why = "the road is worn: waiting for " + j.dozer;
                } else { g.st = Grade::Waiting; char b[80]; snprintf(b, sizeof b, "road at %.0f%%, grades again below %.0f%%", cond, j.below); g.why = b; }
            }
        }
    }
    for (auto& kv : grades) {
        GradeRun& g = kv.second; GradeJob* j = FindGradeJob(g.job);
        if (!j || j->dozer != kv.first) { if (g.st != Grade::Idle) StopGrade(g, "its job was deleted"); }
        else if (!j->active && g.st != Grade::Idle && g.st != Grade::Done && g.st != Grade::Waiting) StopGrade(g, "job stopped");
        Controls c; c.name = kv.first;
        const MachineView* m = Mach(kv.first);
        if (j && j->active && j->dozer == kv.first) {
            if (!m || now - m->seen > 1) { g.why = "not on the site"; g.controlling = false; }
            else StepGrade(g, *j, *m, c);
        }
        if (!host) { g.controlling = false; g.releaseOnce = false; continue; }
        if (g.controlling) out.push_back(c);
        else if (g.releaseOnce) { Controls z; z.name = kv.first; z.brake = 1; z.park = 1; out.push_back(z); g.releaseOnce = false; }
    }
}

void Board::StepGrade(GradeRun& g, GradeJob& j, const MachineView& m, Controls& c) {
    g.controlling = false;
    if (!m.o.drivable || !m.o.headingKnown) { g.why = m.o.whyNot.empty() ? "the board cannot drive this machine" : m.o.whyNot; return; }
    if (m.o.name == seated && !set.driveWhileSeated) { g.why = "you are driving it: the board waits"; if (g.transit) { auto it = runs.find(m.o.name); if (it != runs.end()) StopRun(it->second, ""); g.transit = false; g.st = Grade::ToStart; } return; }
    std::vector<V2> line; std::string rname;
    if (j.feed) { const Place* d = FindPlace(j.dig); if (!d) { j.active = false; StopGrade(g, "its dig place was deleted"); Log(1, "%s stopped: its dig place is gone", j.name.c_str()); return; } rname = "the face at " + d->name; }
    else if (!RoadLine(j.road, line, &rname)) { j.active = false; StopGrade(g, "its road was deleted"); Log(1, "%s stopped: its road is gone", j.name.c_str()); return; }
    // someone near it: nothing moves, not even the blade
    bool person = false;
    for (auto& kv : mach) if (kv.second.o.kind == Kind::Person && now - kv.second.seen < 1 && Dist(kv.second.o.p, m.o.p) < 6) person = true;
    // sent somewhere else from the board, or put on a haul job: the grading ends
    auto rn = runs.find(m.o.name);
    if (rn != runs.end() && !g.transit && (rn->second.controlling || rn->second.st != Run::Idle)) { j.active = false; StopGrade(g, "sent elsewhere"); g.releaseOnce = false; Log(1, "%s stopped: %s was given something else to do", j.name.c_str(), m.o.name.c_str()); return; }
    double v = m.o.v;
    auto hold = [&](const std::string& why) { c.brake = 1; c.park = std::fabs(v) < 0.1 ? 1 : 0; g.why = why; };
    // feeding: the face already has enough? Looked at once on the way into a push (it reads the survey: not every tick)
    auto pileFull = [&]() {
        if (!j.feed) return false;
        double pile = PileAt(j); if (pile < set.feedBelow) return false;
        g.controlling = true; g.st = Grade::Full; g.t0 = now; char pb[100]; snprintf(pb, sizeof pb, "the pile stands %.1f m at the face: waiting", pile); hold(pb); return true;
    };

    switch (g.st) {
    case Grade::Idle: case Grade::Done: case Grade::Waiting: {   // (re)starting: the passes it takes for the width
        g.passes = PassCount(j.width, set.bladeWidth, set.bladeWidth * 0.15);
        g.pass = 0; g.metres = 0; g.pushes = 0; g.rounds = 0; g.plan.clear();
        if (j.clear) {
            int n = 0, away = 0; g.plan = TreePasses(j.road, j.width, &n, j.side, &away); g.passes = (int)g.plan.size();
            if (g.plan.empty()) {
                j.active = false; g.st = Grade::Done; g.controlling = false;
                g.why = !navGrid ? "the ground is not surveyed: no trees known" : away ? std::to_string(away) + " tree" + (away == 1 ? "" : "s") + " beside " + rname + " where the dozer cannot go (water or a steep bank)" : "no trees on " + rname;
                Log(away ? 1 : 0, "%s: %s", j.name.c_str(), g.why.c_str()); return;
            }
            Log(0, "%s: %s clears %d tree%s on %s and %.0f m each side of it, %d stand%s%s", j.name.c_str(), m.o.name.c_str(), n, n == 1 ? "" : "s", rname.c_str(), j.side, g.passes, g.passes == 1 ? "" : "s",
                away ? (", " + std::to_string(away) + " beside it out of reach (water or a steep bank)").c_str() : "");
        }
        g.st = Grade::Raise; g.t0 = now; g.controlling = true;
        if (j.feed) Log(0, "%s: %s feeds %s, %d lane%s", j.name.c_str(), m.o.name.c_str(), rname.c_str(), g.passes, g.passes == 1 ? "" : "s");
        else if (!j.clear) Log(0, "%s: %s grades %s in %d pass%s", j.name.c_str(), m.o.name.c_str(), rname.c_str(), g.passes, g.passes == 1 ? "" : "es");
        hold("starting"); return;
    }
    case Grade::Raise:
        g.controlling = true;
        if (person) { hold("waiting: a person is near"); g.t0 = now; return; }
        hold("lifting the blade"); c.blade = 1;
        if (now - g.t0 >= set.bladeSeconds) { g.st = Grade::ToStart; g.t0 = now; }
        return;
    case Grade::ToStart: {
        g.tr.path = !g.plan.empty() ? g.plan[std::min(g.pass, (int)g.plan.size() - 1)] : PassPath(j, g.pass, g.passes);
        if (g.tr.path.pts.size() < 2) { j.active = false; StopGrade(g, j.feed ? "no dig place" : "the road is too short"); return; }
        if (!g.transit && pileFull()) return;   // (before it sets off: nothing to do yet)
        V2 a = g.tr.path.pts.front().p, b = g.tr.path.pts[1].p;
        if (!g.transit && Dist(m.o.p, a) > 8) {   // far off: the board's routes take it there, braked while it works out the way
            TruckRun& r = runs[m.o.name]; r.name = m.o.name; StopRun(r, ""); r.job = 0; r.releaseOnce = false;
            r.dest = Dest{a, HeadingOf(b - a), true, rname + ", pass " + std::to_string(g.pass + 1)};
            StartLeg(r, m, Run::ToPark, -1, j.feed ? "to feed" : "to grade");
            g.transit = true; g.why = "on its way to " + rname; return;
        }
        if (g.transit) {
            auto it = runs.find(m.o.name);
            if (it == runs.end()) { g.transit = false; return; }
            TruckRun& r = it->second;
            if (r.st == Run::Parked || (r.st == Run::Idle && Dist(m.o.p, a) < 8)) {   // there: the board's run lets go, the job takes it on
                runs.erase(it); g.transit = false;
            } else { g.why = r.why.empty() ? "on its way to " + rname : r.why; return; }   // runs[] drives it meanwhile
        }
        if (pileFull()) return;   // (it may have filled while the dozer drove over)
        g.controlling = true; g.tr.s = 0; g.tr.iv = 0; g.st = Grade::Lower; g.t0 = now;
        hold("at the pass"); return;
    }
    case Grade::Lower: {
        g.controlling = true;
        if (person) { hold("waiting: a person is near"); g.t0 = now; return; }
        // first turned to the pass's way (it turns on the spot), then the blade comes down
        V2 a = g.tr.path.pts.front().p, b = g.tr.path.pts[1].p; double off = Wrap(HeadingOf(b - a) - m.o.h);
        if (std::fabs(off) > 12 * DEG && m.o.steer == Obs::Steer::Tracks) { c.steer = Cl(-off / (30 * DEG), -1, 1); c.drive = 0; c.brake = 0; g.why = "turning to the pass"; g.t0 = now; return; }
        hold("lowering the blade"); c.blade = -1;
        if (now - g.t0 >= 1.6 * set.bladeSeconds) { g.st = Grade::Pass; g.t0 = now; g.tr.lastMoveT = now; g.tr.lastMoveP = m.o.p; }
        return;
    }
    case Grade::Pass: {
        g.controlling = true;
        std::string what; double lim = ObstacleLimit(g.tr, m, what);
        if (person) lim = 0, what = "a person";
        double s0 = g.tr.s;
        double left = Follow(g.tr, m, g.tr.path.Length(), c, std::min(set.gradeSpeed / 3.6, lim));
        if (g.tr.s > s0) g.metres += g.tr.s - s0;
        char b[120]; snprintf(b, sizeof b, "grading %s: pass %d of %d", rname.c_str(), g.pass + 1, g.passes); g.why = b;
        if (lim < 0.3) g.why = "waiting: " + what + " ahead";
        if (Dist(m.o.p, g.tr.lastMoveP) > 1) { g.tr.lastMoveP = m.o.p; g.tr.lastMoveT = now; }
        else if (lim >= 0.3 && now - g.tr.lastMoveT > 25) { g.why = "stuck on the pass: lifting the blade"; g.st = Grade::Lift; g.t0 = now; Log(1, "%s: %s does not move on pass %d: lifts its blade and goes on", j.name.c_str(), m.o.name.c_str(), g.pass + 1); return; }
        if (j.feed) { snprintf(b, sizeof b, "pushing to %s: lane %d of %d", rname.c_str(), g.pass + 1, g.passes); if (lim >= 0.3) g.why = b; }
        if (j.feed && lim < 0.3 && left < 8 && std::fabs(v) < 0.1 && now - g.tr.lastMoveT > 5) { g.st = Grade::Lift; g.t0 = now; return; }   // held short of the face: that push is done
        if (left < 0.8 && std::fabs(v) < 0.3) { g.st = Grade::Lift; g.t0 = now; }
        return;
    }
    case Grade::Back: {   // feeding: back to the start of the lanes, blade up (it turns round on the spot)
        g.controlling = true;
        std::string what; double lim = ObstacleLimit(g.tr, m, what); if (person) lim = 0, what = "a person";
        double left = Follow(g.tr, m, g.tr.path.Length(), c, std::min(set.gradeSpeed * 1.6 / 3.6, lim));
        g.why = lim < 0.3 ? "waiting: " + what + " ahead" : "back for the next push";
        if (Dist(m.o.p, g.tr.lastMoveP) > 1) { g.tr.lastMoveP = m.o.p; g.tr.lastMoveT = now; }
        if ((left < 1.5 && std::fabs(v) < 0.3) || (lim >= 0.3 && now - g.tr.lastMoveT > 25)) {
            g.pass = (g.pass + 1) % g.passes; g.tr.path = PassPath(j, g.pass, g.passes); g.tr.s = 0; g.tr.iv = 0;
            g.st = g.tr.path.pts.empty() || Dist(m.o.p, g.tr.path.pts.front().p) > 8 ? Grade::ToStart : Grade::Lower; g.t0 = now;
            if (g.st == Grade::Lower && !pileFull()) hold("lining up for the next push");
        }
        return;
    }
    case Grade::Full: {   // feeding: the face has enough; look again every 5 s
        g.controlling = true;
        c.brake = 1; c.park = std::fabs(v) < 0.1 ? 1 : 0;   // (g.why kept from when it last looked)
        if (now - g.t0 > 5) {
            g.t0 = now; double pile = PileAt(j);
            if (pile < set.feedBelow) { g.st = Grade::ToStart; return; }   // dug down, or the ground is no longer known: back to work
            char b[100]; snprintf(b, sizeof b, "the pile stands %.1f m at the face: waiting", pile); g.why = b;
        }
        return;
    }
    case Grade::Lift:
        g.controlling = true;
        if (person) { hold("waiting: a person is near"); g.t0 = now; return; }
        hold("lifting the blade"); c.blade = 1;
        if (now - g.t0 < set.bladeSeconds) return;
        if (j.feed) {   // a push done: back along the same lane
            g.pushes++; Path back;   // from where the push actually ended (it may have stopped short) back to the lane's start
            std::vector<PathPt> pts(2); pts[0].p = m.o.p; pts[1].p = g.tr.path.pts.front().p; pts[1].s = Dist(pts[0].p, pts[1].p);
            back.pts = pts; back.direct = true; g.tr.path = back; g.tr.s = 0; g.tr.iv = 0; g.tr.lastMoveT = now; g.tr.lastMoveP = m.o.p; g.st = Grade::Back; g.t0 = now; return;
        }
        if (++g.pass < g.passes) { g.st = Grade::ToStart; g.t0 = now; return; }
        if (j.clear) {   // over them all: what does the survey say now?
            int n = 0; std::vector<Path> left = TreePasses(j.road, j.width, &n, j.side);
            if (!left.empty() && g.rounds < 2) { g.rounds++; g.plan = left; g.passes = (int)left.size(); g.pass = 0; g.st = Grade::ToStart; g.t0 = now; Log(0, "%s: %d tree%s still standing on %s: over them again", j.name.c_str(), n, n == 1 ? "" : "s", rname.c_str()); return; }
            j.active = false; g.st = Grade::Done; g.controlling = false; g.releaseOnce = true; wear[j.road].treesOf = nullptr;
            g.why = n ? std::to_string(n) + " tree" + (n == 1 ? "" : "s") + " still standing on " + rname : "cleared " + rname;
            Log(n ? 1 : 0, "%s: %s", j.name.c_str(), g.why.c_str()); return;
        }
        {   // the road is graded: its wear starts again from nothing
            RoadWear& w = wear[j.road]; w.metres = 0; w.slow = 1; w.slowN = 0; w.roughOf = nullptr; w.graded = now; w.jobs++;
            j.active = false; g.st = j.upkeep ? Grade::Waiting : Grade::Done; g.why = "graded " + rname; g.controlling = false; g.releaseOnce = true;
            Log(0, "%s: %s finished grading %s (%d passes, %.0f m)", j.name.c_str(), m.o.name.c_str(), rname.c_str(), g.passes, g.metres);
        }
        return;
    }
}

// ---------------------------------------------------------------------------------------------------------------
Json Board::GradeJobsJ() const {
    Json a = Json::Arr();
    for (auto& j : gradeJobs) {
        Json x = Json::Obj(); x.Set("id", j.id); x.Set("name", j.name); x.Set("dozer", j.dozer); x.Set("road", j.road);
        x.Set("width", j.width); x.Set("upkeep", j.upkeep); x.Set("below", j.below); x.Set("feed", j.feed); x.Set("dig", j.dig); x.Set("reach", j.reach); x.Set("clear", j.clear); x.Set("side", j.side); a.Push(x);
    }
    return a;
}
Json Board::WorksJ() const {
    Json o = Json::Obj(), a = Json::Arr();
    for (auto& j : gradeJobs) {
        Json x = Json::Obj(); x.Set("id", j.id); x.Set("name", j.name); x.Set("dozer", j.dozer); x.Set("road", j.road);
        x.Set("width", j.width); x.Set("upkeep", j.upkeep); x.Set("below", j.below); x.Set("active", j.active);
        x.Set("feed", j.feed); x.Set("dig", j.dig); x.Set("reach", j.reach); x.Set("clear", j.clear); x.Set("side", j.side);
        if (j.feed) { double pile = PileAt(j); x.Set("pile", pile >= 0 ? Json(pile) : Json()); }
        auto it = grades.find(j.dozer);
        if (it != grades.end() && it->second.job == j.id) {
            const GradeRun& g = it->second; x.Set("st", GradeName(g.st)); x.Set("why", g.why); x.Set("pass", g.pass); x.Set("passes", g.passes); x.Set("metres", g.metres); x.Set("pushes", g.pushes);
            if (g.st == Grade::Pass && !g.tr.path.pts.empty()) { Json pp = Json::Arr(); for (auto& p : g.tr.path.pts) { Json q = Json::Arr(); q.Push(p.p.x); q.Push(p.p.z); pp.Push(q); } x.Set("path", pp); }
        }
        a.Push(x);
    }
    o.Set("jobs", a);
    Json r = Json::Arr();
    auto one = [&](int id) {
        std::vector<V2> line; std::string name; if (!RoadLine(id, line, &name)) return;
        auto it = wear.find(id); RoadWear w = it != wear.end() ? it->second : RoadWear(); double len = LineLen(line);
        Json x = Json::Obj(), parts = Json::Obj(); x.Set("road", id); x.Set("name", name); x.Set("len", len);
        x.Set("cond", Condition(id, w, len, &parts)); x.Set("parts", parts);
        x.Set("trips", w.metres / std::max(1.0, len)); x.Set("slow", w.slowN >= 20 ? Json(w.slow) : Json()); x.Set("rough", w.rough >= 0 ? Json(w.rough) : Json());
        x.Set("surface", w.surface >= 0 ? Json(std::round(w.surface)) : Json()); x.Set("spots", w.spots);
        x.Set("graded", w.graded >= 0 ? Json(now - w.graded) : Json()); x.Set("timesGraded", w.jobs);
        x.Set("trees", w.treesOf ? Json(w.trees) : Json()); x.Set("wet", w.roughOf ? Json(w.wet) : Json());
        Json wa = Json::Arr(); for (auto& e : w.wetAt) { auto xz = [](V2 v) { Json a = Json::Arr(); a.Push(v.x); a.Push(v.z); return a; }; Json q = Json::Obj(); q.Set("from", xz(e.first)); q.Set("to", xz(e.second)); wa.Push(q); }
        x.Set("wetAt", wa);   // shape kept stable: fb15/fill-sites takes these as fill targets
        r.Push(x);
    };
    for (auto& rd : roads) one(rd.id);
    for (auto& rd : staked) one(rd.id);
    o.Set("roads", r);
    return o;
}

void Board::WorksLoad(const Json& plan) {
    for (auto& kv : grades) if (kv.second.st != Grade::Idle) StopGrade(kv.second, "plan replaced");
    gradeJobs.clear(); grades.clear(); wear.clear(); wearPrev.clear();
    for (auto& rj : rolls) if (rj.active) EndRoll(rj, "plan replaced");
    rolls.clear();
    for (size_t i = 0; i < plan["rolls"].Size(); i++) {   // roll jobs (board_roll.cpp), by way of roll.set
        const Json& q = plan["rolls"][i]; Json c2 = q; c2.Set("id", Json()); c2.Set("keepId", (int)q["id"].Num());
        RollCommand("roll.set", c2);
    }
    for (size_t i = 0; i < plan["gradeJobs"].Size(); i++) {
        const Json& q = plan["gradeJobs"][i]; GradeJob x;
        x.id = (int)q["id"].Num(); x.name = q["name"].Str().substr(0, 40); x.dozer = q["dozer"].Str(); x.road = (int)q["road"].Num();
        x.width = Cl(q["width"].Num(7), 1, 40); x.upkeep = q["upkeep"].Bool(); x.below = Cl(q["below"].Num(60), 5, 95);
        x.feed = q["feed"].Bool(); x.dig = (int)q["dig"].Num(); x.reach = Cl(q["reach"].Num(25), 8, 80); x.clear = !x.feed && q["clear"].Bool();
        x.side = Cl(q["side"].Num(0), 0, 15);   // (a plan from before the margins: the road's strip only, as it was)
        if (x.id <= 0) continue;
        gradeJobs.push_back(x); nextId = std::max(nextId, x.id + 1);
    }
}

Json Board::WorksCommand(const Json& c) {
    std::string op = c["op"].Str();
    if (op.rfind("roll.", 0) == 0 || op == "machine.mark") return RollCommand(op, c);   // rollers (board_roll.cpp)
    if (op == "grade.set") {   // {id?, name?, dozer?, road?, width?, upkeep?, below?}
        GradeJob* j = c.Has("id") ? FindGradeJob((int)c["id"].Num()) : nullptr;
        if (c.Has("id") && !j) return WErr("no such grading job");
        GradeJob nj; bool fresh = !j; if (fresh) { nj.id = nextId++; nj.name = "Grading " + std::to_string((int)gradeJobs.size() + 1); j = &nj; }
        if (j->active && (c.Has("dozer") || c.Has("road") || c.Has("width") || c.Has("feed") || c.Has("dig") || c.Has("reach") || c.Has("clear") || c.Has("side"))) return WErr("stop the job first");
        if (c.Has("feed")) { j->feed = c["feed"].Bool(); if (fresh && j->feed) j->name = "Feeding " + std::to_string((int)gradeJobs.size() + 1); }
        if (c.Has("clear")) { j->clear = c["clear"].Bool() && !j->feed; if (fresh && j->clear) j->name = "Clearing " + std::to_string((int)gradeJobs.size() + 1); }
        if (c.Has("dig")) { const Place* d = FindPlace((int)c["dig"].Num()); if (!d || d->kind != PlaceKind::Dig) return WErr("that is not a dig place"); j->dig = d->id; }
        if (c.Has("reach")) j->reach = Cl(c["reach"].Num(25), 8, 80);
        if (c.Has("side")) j->side = Cl(c["side"].Num(3), 0, 15);
        if (c.Has("name")) { std::string n = c["name"].Str().substr(0, 40); if (!n.empty()) j->name = n; }
        if (c.Has("road")) { std::vector<V2> l; int id = (int)c["road"].Num(); if (!RoadLine(id, l)) return WErr("no such road"); j->road = id; }
        if (c.Has("dozer")) {
            std::string d = c["dozer"].Str();
            if (!d.empty()) {
                const MachineView* m = Mach(d); if (m && m->o.kind != Kind::Dozer) return WErr(d + " is not a dozer");
                for (auto& o : gradeJobs) if (o.id != j->id && o.dozer == d && o.active) return WErr(d + " is on " + o.name + " already");
            }
            j->dozer = d;
        }
        if (c.Has("width")) j->width = Cl(c["width"].Num(7), 1, 40);
        if (c.Has("upkeep")) j->upkeep = c["upkeep"].Bool();
        if (c.Has("below")) j->below = Cl(c["below"].Num(60), 5, 95);
        if (fresh) gradeJobs.push_back(nj);
        Json o = WOk(); o.Set("id", fresh ? nj.id : j->id); return o;
    }
    if (op == "grade.start" || op == "grade.stop" || op == "grade.delete") {
        GradeJob* j = FindGradeJob((int)c["id"].Num()); if (!j) return WErr("no such grading job");
        if (op == "grade.start") {
            if (!host) return WErr("only the host's game drives machines");
            if (j->dozer.empty()) return WErr("pick a dozer first");
            std::vector<V2> l;
            if (j->feed) { const Place* d = FindPlace(j->dig); if (!d) return WErr("pick the dig place to feed first"); }
            else if (!RoadLine(j->road, l)) return WErr("pick a road first");
            const MachineView* m = Mach(j->dozer); if (!m || now - m->seen > 1) return WErr(j->dozer + " is not on the site");
            if (!m->o.drivable) return WErr(m->o.whyNot.empty() ? "the board cannot drive " + j->dozer : m->o.whyNot);
            if (j->dozer == seated && !set.driveWhileSeated) return WErr("you are in it: get out first");
            for (auto& o : gradeJobs) if (o.id != j->id && o.dozer == j->dozer && o.active) return WErr(j->dozer + " is on " + o.name + " already");
            auto rn = runs.find(j->dozer);
            if (rn != runs.end() && (rn->second.controlling || (rn->second.st != Run::Idle && rn->second.st != Run::Parked))) return WErr(j->dozer + " is busy: stop it first");
            if (rn != runs.end()) runs.erase(rn);
            auto t = tests.find(j->dozer); if (t != tests.end()) t->second.until = 0;
            GradeRun& g = grades[j->dozer]; if (g.st != Grade::Idle) StopGrade(g, ""); g = GradeRun(); g.job = j->id; g.tr.name = j->dozer;
            j->active = true; Log(0, "%s started", j->name.c_str());
            return WOk();
        }
        if (op == "grade.stop") {
            j->active = false; auto it = grades.find(j->dozer);
            if (it != grades.end() && it->second.job == j->id) { StopGrade(it->second, "job stopped"); if (j->upkeep) it->second.why = "everything stopped"; }   // (no upkeep restart until started again)
            Log(0, "%s stopped", j->name.c_str()); return WOk();
        }
        auto it = grades.find(j->dozer);
        if (it != grades.end() && it->second.job == j->id) { StopGrade(it->second, "job deleted"); it->second.job = 0; }
        gradeJobs.erase(std::remove_if(gradeJobs.begin(), gradeJobs.end(), [&](const GradeJob& x) { return x.id == j->id; }), gradeJobs.end());
        return WOk();
    }
    if (op == "grade.wear") {   // forget a road's wear (it was graded by hand): {road}
        int id = (int)c["road"].Num(); std::vector<V2> l; if (!RoadLine(id, l)) return WErr("no such road");
        RoadWear& w = wear[id]; w.metres = 0; w.slow = 1; w.slowN = 0; w.roughOf = nullptr; w.graded = now; return WOk();
    }
    return WErr("unknown op '" + op + "'");
}

}  // namespace fb
