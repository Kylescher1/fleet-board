// Fleet Board: roll jobs. A roller (the game's compactor, or any machine the board can drive) goes slowly back and forth
// along a stretch of road: forward one pass, backwards the next, never turning, in strips across the road's width that
// overlap a little, N passes over each strip. It works one piece of the stretch (a bay) at a time.
//
// Traffic: while it rolls a bay, the bay is its own. Trucks wait short of it (RollHold) and it holds the one-lane sections
// in it as a truck would. At the end of each pass, if a truck waits, it pulls aside, off the road's edge, gives the bay up
// and stands there until the trucks have gone by (at most Settings::rollYield seconds, then it takes the bay back as soon
// as nothing is on it). So a truck waits for one pass at most.
//
// It is road works, as a dozer's grading is (board_works.cpp), and uses what that has: the road's line (RoadLine), strips
// laid out as grading passes are (PassCount, PassOffset), and the works hooks: roll.* commands come through WorksCommand,
// STOP ALL through WorksStopAll, machine.stop/goto and truck.park through WorksRelease, and the plan's jobs through
// WorksLoad. Unlike the dozer it never turns round, so its passes are driven here: forward one, backwards along the
// next (BackAlong, as trucks back to a dump), and the roller keeps its TruckRun in runs[] the whole time (st Rolling)
// so that the one-lane sections it holds stay in the same queues as the trucks'.
//
// Coordinates: u runs along the stretch the way the roller faces, 0 at the end it starts from; offsets are to the left.
#include "nav.h"
#include <cstdio>
#include <cstring>

namespace fb {

static double PolyLen(const std::vector<V2>& p) { double s = 0; for (size_t i = 1; i < p.size(); i++) s += Dist(p[i - 1], p[i]); return s; }
static V2 PolyAt(const std::vector<V2>& p, double s) {   // beyond the ends: straight on
    if (p.size() < 2) return p.empty() ? V2{} : p[0];
    if (s <= 0) { V2 d = p[1] - p[0]; double l = Len(d); return l > 1e-6 ? p[0] + d * (s / l) : p[0]; }
    for (size_t i = 1; i < p.size(); i++) { double l = Dist(p[i - 1], p[i]); if (s <= l || i + 1 == p.size()) return l > 1e-6 ? p[i - 1] + (p[i] - p[i - 1]) * (s / l) : p[i]; s -= l; }
    return p.back();
}
static double Smooth(double t) { t = Cl(t, 0, 1); return t * t * (3 - 2 * t); }
static double DistToLine(const std::vector<V2>& z, V2 p) {
    double best = 1e9; for (size_t i = 0; i + 1 < z.size(); i++) best = std::min(best, Dist(p, z[i] + (z[i + 1] - z[i]) * SegT(z[i], z[i + 1], p)));
    return best;
}
// the road at u, and the way the roller faces there
static V2 RoadP(const RollJob::Work& w, double u) { return PolyAt(w.pts, w.s0 + w.dir * u); }
static double RoadH(const RollJob::Work& w, double u) { return HeadingOf(RoadP(w, u + 2) - RoadP(w, u - 2)); }
// how long a sideways move of d metres takes, for a machine that turns no tighter than about 6 m
static double BlendLen(double d) { return std::max(10.0, std::sqrt(6 * std::fabs(d) * 6 * 1.6)); }
static double Wheelbase(const MachineView& m) { Geometry G = GeometryOf(m.o); return m.o.steer == Obs::Steer::Hinge ? G.lf + G.lr : G.lf; }

RollJob* Board::FindRoll(int id) { for (auto& r : rolls) if (r.id == id) return &r; return nullptr; }
RollJob* Board::RollOf(const std::string& roller) { for (auto& r : rolls) if (r.active && r.roller == roller) return &r; return nullptr; }

std::vector<V2> Board::RollLine(const RollJob& rj, double ua, double ub, double offA, double offB, double shiftBack) const {
    const RollJob::Work& w = rj.w; std::vector<V2> out; double L = std::fabs(ub - ua), sg = ub >= ua ? 1 : -1;
    double B = std::min(BlendLen(offB - offA), std::max(4.0, L - 2));
    int n = std::max(2, (int)std::ceil(L)); for (int i = 0; i <= n; i++) {
        double d = L * i / n, u = ua + sg * d - shiftBack, off = offA + (offB - offA) * Smooth(d / B);
        out.push_back(RoadP(w, u) + Left(RoadH(w, u)) * off);
    }
    return out;
}
// the bay being rolled, as a line: from behind the roller's tail at its start to past its nose at its far end
std::vector<V2> Board::RollZone(const RollJob& rj) const {
    const RollJob::Work& w = rj.w; std::vector<V2> z; if (w.bays <= 0) return z;
    const MachineView* m = Mach(rj.roller); double len = m ? GeometryOf(m->o).len : 6;
    double a = w.bayU[w.bay] - len - 1, b = w.bayU[w.bay + 1] + 3;
    for (double u = a; u < b + 1.9; u += 2) z.push_back(RoadP(w, std::min(u, b)));
    return z;
}
double Board::RollHalf(const RollJob& rj) const { return rj.w.W / 2 + 2.5; }

std::string Board::RollPlan(RollJob& rj, const MachineView& m) {
    RollJob::Work w; bool oneLane = true;
    if (!RoadLine(rj.road, w.pts, nullptr, &oneLane)) return "pick a road";
    double L = PolyLen(w.pts), a = Cl(rj.from, 0, L), b = rj.to < 0 ? L : Cl(rj.to, 0, L);
    if (b - a < 10) return "the stretch to roll is shorter than 10 m";
    w.W = rj.width > 0.5 ? rj.width : oneLane ? 4.5 : 8.0;
    double D = Cl(rj.drum, 0.8, 4), ov = Cl(rj.overlap, 0, D / 2);
    int n = PassCount(w.W, D, ov);   // laid out as the dozer's grading passes are (board_works.cpp)
    for (int j = 0; j < n; j++) w.strips.push_back(PassOffset(w.W, D, j, n));   // right edge first
    // from the end it is nearer to, facing along the road
    bool fromB = Dist(m.o.p, PolyAt(w.pts, b)) < Dist(m.o.p, PolyAt(w.pts, a));
    w.dir = fromB ? -1 : 1; w.s0 = fromB ? b : a; w.len = b - a;
    int nb = std::max(1, (int)std::lround(w.len / Cl(rj.bayLen, 20, 300))); while (nb > 1 && w.len / nb < 20) nb--;
    w.bays = nb; for (int i = 0; i <= nb; i++) w.bayU.push_back(w.len * i / nb);
    w.cnt.assign(nb, std::vector<int>(n, 0));
    rj.w = w; return "";
}

// the one-lane sections of the bay (net->info has the roads in State's order: staked, then drawn)
void Board::RollSecs(RollJob& rj) {
    RollJob::Work& w = rj.w; w.secsOn = net.get(); w.secs.clear(); if (!net || w.bays <= 0) return;
    size_t k = 0; bool found = false;
    for (auto& r : staked) { if (r.id == rj.road) { found = true; break; } k++; }
    if (!found) for (auto& r : roads) { if (r.id == rj.road) { found = true; break; } k++; }
    if (!found || k >= net->info.size() || net->info[k].secs.size() + 1 != w.pts.size()) return;
    double a = w.s0 + w.dir * w.bayU[w.bay], b = w.s0 + w.dir * w.bayU[w.bay + 1], lo = std::min(a, b) - 6, hi = std::max(a, b) + 6, s = 0;
    for (size_t i = 0; i + 1 < w.pts.size(); i++) { double e = s + Dist(w.pts[i], w.pts[i + 1]); if (e > lo && s < hi && net->info[k].secs[i] >= 0) w.secs.insert(net->info[k].secs[i]); s = e; }
}
// nothing on the bay or about to come onto it that the roller would drive into
bool Board::RollClear(const RollJob& rj) const {
    std::vector<V2> z = RollZone(rj); double half = RollHalf(rj);
    for (auto& kv : mach) {
        const MachineView& o = kv.second; if (kv.first == rj.roller || o.o.kind == Kind::Person || IsPart(kv.first) || now - o.seen > 1) continue;
        auto it = runs.find(kv.first); bool driven = it != runs.end() && it->second.controlling && (it->second.st == Run::ToLoad || it->second.st == Run::ToDump || it->second.st == Run::ToPark);
        if (std::fabs(o.o.v) > 0.3 || driven) {
            Geometry G = GeometryOf(o.o);
            for (V2 p : {o.o.p, o.o.p - Dir(o.o.h) * (G.lf + G.lr + 2)}) if (DistToLine(z, p) < half + 1) return false;
        }
        if (driven && std::fabs(o.o.v) > 0.5) {   // it could not stop before it
            const TruckRun& t = it->second; double look = o.o.v * o.o.v / 1.8 + 6;
            for (double s = t.s; s < std::min(t.s + look, t.path.Length()); s += 2) if (DistToLine(z, t.path.At(s)) < half) return false;
        }
    }
    return true;
}
bool Board::RollWanted(RollJob& rj) {
    for (auto it = rj.w.waiting.begin(); it != rj.w.waiting.end();) { if (now - it->second > 2.5) it = rj.w.waiting.erase(it); else return true; }
    for (int sec : rj.w.secs) { auto k = locks.find(sec); if (k == locks.end()) continue; for (auto& wt : k->second.waiting) if (wt.first != rj.roller && now - wt.second.asked < 2) return true; }
    // and trucks whose way runs onto it in the next 30 m (one let by may not have moved off yet)
    std::vector<V2> z = RollZone(rj); double half = RollHalf(rj);
    for (auto& kv : runs) {
        const TruckRun& t = kv.second; if (kv.first == rj.roller || !t.controlling || t.ask || t.planning || !(t.st == Run::ToLoad || t.st == Run::ToDump || t.st == Run::ToPark)) continue;
        for (double s = t.s; s < std::min(t.s + 30, t.path.Length()); s += 2) if (DistToLine(z, t.path.At(s)) < half) return true;
    }
    return false;
}
bool Board::RollTake(RollJob& rj, bool force) {
    if (rj.w.secsOn != net.get()) RollSecs(rj);
    if (!RollClear(rj) || (!force && RollWanted(rj))) return false;
    for (int sec : rj.w.secs) {   // a truck on it: it waits its turn, in the same queue as the trucks (it counts as coming from neither end)
        SecLock& L = locks[sec]; bool other = false; for (auto& u : L.users) if (u != rj.roller) other = true;
        if (other) { for (int s2 : rj.w.secs) { auto& W = locks[s2].waiting; if (!W.count(rj.roller)) W[rj.roller] = {-2, now, now}; W[rj.roller].asked = now; } return false; }
    }
    TruckRun* r = runs.count(rj.roller) ? &runs[rj.roller] : nullptr;
    for (int sec : rj.w.secs) { SecLock& L = locks[sec]; if (L.users.empty() || (L.users.size() == 1 && L.users.count(rj.roller))) L.entry = -2; L.users.insert(rj.roller); L.waiting.erase(rj.roller); L.lastEnter = now; if (r) r->held.insert(sec); }
    rj.w.zone = true; return true;
}
void Board::RollRelease(RollJob& rj) {
    for (auto& kv : locks) {
        if (kv.second.users.erase(rj.roller) && kv.second.users.empty()) kv.second.entry = -1;
        kv.second.waiting.erase(rj.roller);
    }
    auto it = runs.find(rj.roller); if (it != runs.end()) it->second.held.clear();
    rj.w.zone = false;
}
void Board::EndRoll(RollJob& rj, const char* why) {
    RollRelease(rj);
    auto it = runs.find(rj.roller);
    if (it != runs.end() && it->second.roll == rj.id) { StopRun(it->second, why); it->second.roll = 0; it->second.job = 0; }
    if (rj.active) Log(rj.w.done ? 0 : 1, "%s: %s", rj.name.c_str(), why);
    rj.active = false; rj.paused = false; rj.w.why = why;
}

// a truck: where it waits short of a bay that a roller has (1e9: it need not)
double Board::RollHold(TruckRun& r, std::string& why) {
    double best = 1e9; if (r.path.pts.size() < 2) return best;
    for (auto& rj : rolls) {
        if (!rj.active || !rj.w.zone || rj.roller == r.name) continue;
        std::vector<V2> z = RollZone(rj); double half = RollHalf(rj), first = -1;
        for (double s = r.s; s < std::min(r.s + 160, r.path.Length()); s += 2) if (DistToLine(z, r.path.At(s)) < half) { first = s; break; }
        if (first < 0 || first < r.s + 1.5) continue;   // not its way; or it is on it already: it goes on (the roller waits for it)
        double at = first - 1.5 - set.keepDist;
        if (at - r.s < 40) rj.w.waiting[r.name] = now;
        if (at < best) { best = at; why = "waiting: " + rj.roller + " is rolling the road ahead (it pulls aside after this pass)"; }
    }
    return best;
}

void Board::StepRoll(TruckRun& r, const MachineView& m, Controls& c) {
    RollJob* rp = FindRoll(r.roll);
    if (!rp || !rp->active) { StopRun(r, "roll job stopped"); r.roll = 0; return; }
    RollJob& rj = *rp; RollJob::Work& w = rj.w;
    if (!m.o.drivable || !m.o.headingKnown) { r.controlling = false; r.why = w.why = m.o.whyNot.empty() ? "the board cannot drive this machine" : m.o.whyNot; return; }
    if (m.o.name == seated && !set.driveWhileSeated) { r.controlling = false; r.why = w.why = "you are driving it: the board waits"; return; }
    if (w.phase == 0) {   // on its way to the start: as any machine sent somewhere
        StepTruck(r, m, c); w.why = r.why;
        if (r.st == Run::Parked) {
            r.st = Run::Rolling; r.path = Path(); r.s = 0; ReleaseLocks(r, true); w.phase = 1; w.since = now; w.atEnd = false;
            RollTake(rj, true);   // (in the same step: what it held as a truck on its way becomes its bay, if nothing else is on it)
            double lat = 0; Path P; for (V2 p : {RoadP(w, -5), RoadP(w, 5)}) { PathPt t; t.p = p; t.s = P.pts.empty() ? 0 : 10; P.pts.push_back(t); } P.Project(m.o.p, 0, 10, &lat); w.off = Cl(lat, -w.W / 2, w.W / 2);
            Log(0, "%s: at the start of %s, %d strips, %d passes each, %d piece%s", rj.roller.c_str(), rj.name.c_str(), (int)w.strips.size(), rj.passes, w.bays, w.bays == 1 ? "" : "s");
        }
        return;
    }
    r.controlling = true; r.st = Run::Rolling;
    if (rj.paused) { c.brake = 1; c.park = std::fabs(m.o.v) < 0.1 ? 1 : 0; r.why = w.why = "paused"; return; }
    if (w.secsOn != net.get()) { RollSecs(rj); if (w.zone) { w.zone = false; RollTake(rj, true); w.zone = true; } }   // a new net: other section numbers
    const int nS = (int)w.strips.size(), passes = std::max(1, rj.passes), T = nS * passes;
    const double u0 = w.bayU[w.bay], u1 = w.bayU[w.bay + 1], v = rj.speed / 3.6, wb = Wheelbase(m);
    auto strip = [&](int k) { return w.strips[std::min(nS - 1, k / passes)]; };
    auto begin = [&](int phase, std::vector<V2> line, bool back) {
        w.phase = phase; w.line = std::move(line); w.back = back; r.s = 0; r.backS = 0; r.iv = 0; w.lastMoveT = now; w.lastMoveP = m.o.p;
        Path P; P.planned = true; for (V2 p : w.line) { PathPt t; t.p = p; t.s = P.pts.empty() ? 0 : P.pts.back().s + Dist(P.pts.back().p, p); if (P.pts.empty() || t.s > P.pts.back().s + 1e-3) P.pts.push_back(t); }
        r.path = back ? Path() : P;
    };
    auto pass = [&]() {   // pass k of the bay: forward from its start, or backward from its far end
        bool fwd = !w.atEnd; begin(2, fwd ? RollLine(rj, u0, u1, w.off, strip(w.k), 0) : RollLine(rj, u1, u0, w.off, strip(w.k), wb), !fwd);
    };
    // drives the line; true once it is at its end and stands
    auto drive = [&]() -> bool {
        double vNow = m.o.v; std::string what; bool rolling = w.phase == 2 || w.phase == 6;
        if (!w.back) {
            double vObs = ObstacleLimit(r, m, what), lat = 0; double left = Follow(r, m, r.path.Length(), c, std::min(v, vObs));
            r.path.Project(m.o.p, std::max(0.0, r.s - 3), r.s + 3, &lat);
            if (std::fabs(lat) > 5) { rj.paused = true; Log(2, "%s: %.0f m off its line: paused, look at it", rj.roller.c_str(), std::fabs(lat)); c.drive = 0; c.brake = 1; return false; }
            r.why = vObs < 0.3 ? "waiting: " + what + " in the way" : rolling ? "rolling" : w.phase == 3 ? "pulling aside for trucks" : "back onto the road";
            if (left < 0.6) { c.drive = 0; c.brake = 1; return std::fabs(vNow) < 0.15; }
        } else {
            double lat = 0, hr = 0, want = 0; double left = BackAlong(r, m, w.line, c, lat, hr, want, what);
            if (std::fabs(lat) > 4) { rj.paused = true; Log(2, "%s: %.0f m off its line backing: paused, look at it", rj.roller.c_str(), std::fabs(lat)); c.drive = 0; c.brake = 1; return false; }
            want = std::min(want, v);
            if (left < 0.3) { c.drive = 0; c.brake = 1; return std::fabs(vNow) < 0.1; }
            r.why = want < 0.15 && !what.empty() ? "waiting: " + what + " behind it" : rolling ? "rolling (backwards)" : w.phase == 3 ? "pulling aside for trucks" : "back onto the road";
            if (want < 0.15) { c.drive = 0; c.brake = 1; w.lastMoveT = now; } else BackTo(r, vNow, want, 0.7, c);
        }
        if (Dist(m.o.p, w.lastMoveP) > 1) { w.lastMoveP = m.o.p; w.lastMoveT = now; }
        if (std::fabs(c.drive) < 0.25) w.lastMoveT = std::max(w.lastMoveT, now - 1);
        if (now - w.lastMoveT > 30) { rj.paused = true; Log(2, "%s: does not move: %s paused", rj.roller.c_str(), rj.name.c_str()); c.drive = 0; c.brake = 1; }
        return false;
    };
    // off the road's edge, on the side it is nearer to, where the ground allows: into the bay from the end it stands at
    auto aside = [&]() -> bool {
        double A = w.W / 2 + 2.0, La = std::min(u1 - u0 - 2, BlendLen(A + std::fabs(w.off)) + 6); int sides[2] = {w.off >= 0 ? 1 : -1, w.off >= 0 ? -1 : 1};
        for (int sg : sides) {
            std::vector<V2> line = w.atEnd ? RollLine(rj, u1, u1 - La, w.off, sg * A, wb) : RollLine(rj, u0, u0 + La, w.off, sg * A, 0);
            bool good = true;
            if (ground) for (size_t i = line.size() > 10 ? line.size() - 10 : 0; i + 1 < line.size() && good; i++) { V2 d = line[i + 1] - line[i]; if (Len(d) < 0.2) continue; d = d * (1 / Len(d)); good = ground->In(line[i], 3) && ground->Mul(line[i], d, false) >= 0 && ground->Mul(line[i] + Left(HeadingOf(d)) * 1.4, d, false) >= 0 && ground->Mul(line[i] - Left(HeadingOf(d)) * 1.4, d, false) >= 0; }
            if (!good) continue;
            w.asideSide = w.atEnd; w.asideLen = La; w.asideOff = sg * A;   // (it stands inside the bay then; back to the end it came from afterwards)
            begin(3, std::move(line), w.asideSide); return true;
        }
        return false;
    };
    auto finish = [&]() {
        w.bay = w.bays - 1; w.done = true; char b[160]; snprintf(b, sizeof b, "done: %d passes over %.0f m of %s", passes, w.len, rj.name.c_str());
        EndRoll(rj, b);
    };
    auto nextBay = [&]() {
        if (w.bay + 1 >= w.bays) {   // the last one: off the road before it stops, so that nothing has to go round it
            w.finish = true; if (!aside()) finish(); return;
        }
        // it stands at the new bay's start, on the road: it keeps the road from one bay to the next, or a truck could come
        // onto a one-lane section between the two and meet it head on
        std::set<int> was = w.secs; bool had = w.zone;
        w.bay++; w.k = 0; w.atEnd = false; RollSecs(rj); w.phase = 1; w.since = now;
        if (had) {
            bool free = true;
            for (int sec : w.secs) for (auto& u : locks[sec].users) if (u != rj.roller) free = false;
            if (!free) { RollRelease(rj); return; }   // (a truck in one of the new bay's sections: it waits its turn)
            for (int sec : was) if (!w.secs.count(sec)) { SecLock& L = locks[sec]; L.waiting.erase(rj.roller); if (L.users.erase(rj.roller) && L.users.empty()) L.entry = -1; r.held.erase(sec); }
            for (int sec : w.secs) { SecLock& L = locks[sec]; if (!L.users.count(rj.roller)) { L.entry = -2; L.users.insert(rj.roller); L.lastEnter = now; r.held.insert(sec); } }
            w.zone = true;
        }
    };
    switch (w.phase) {
    case 1: case 4: {   // it wants the bay: to start on it, or back from standing aside
        c.brake = 1; c.park = std::fabs(m.o.v) < 0.1 ? 1 : 0;
        bool force = now - w.since > set.rollYield;
        if (w.phase == 4 && now - w.since < 5) { r.why = "aside: letting trucks by"; break; }
        if (!(w.phase == 1 && w.zone) && !RollTake(rj, force)) { r.why = w.phase == 4 ? "aside: letting trucks by" : "waiting for the road to be clear of trucks"; break; }
        if (w.phase == 1) { pass(); break; }
        // back from aside to where it left off
        bool fromEnd = w.asideSide; double ua = fromEnd ? u1 - w.asideLen : u0 + w.asideLen;
        begin(5, fromEnd ? RollLine(rj, ua, u1, w.off, strip(w.k), 0) : RollLine(rj, ua, u0, w.off, strip(w.k), wb), !fromEnd);
        break; }
    case 2: case 3: case 5: case 6: {
        if (w.zone && w.phase != 3) for (int sec : w.secs) { SecLock& L = locks[sec]; if (!L.users.count(rj.roller)) { if (L.users.empty()) L.entry = -2; L.users.insert(rj.roller); r.held.insert(sec); } }   // (after a new net)
        if (w.phase == 2 && rj.vibrate && set.vibInput >= 0) { c.aux = set.vibInput; c.auxV = std::fabs(m.o.v) > 0.1 ? set.vibValue : 0; }
        if (!drive()) break;
        if (w.phase == 6) { w.off = w.strips[0]; w.atEnd = true; nextBay(); break; }
        if (w.phase == 3) {   // aside: the bay is the trucks' until they have gone by
            if (w.finish) { finish(); break; }
            RollRelease(rj); w.phase = 4; w.since = now; w.off = w.asideOff;
            Log(0, "%s: aside on %s, trucks go by", rj.roller.c_str(), rj.name.c_str()); break;
        }
        if (w.phase == 5) { w.off = strip(w.k); pass(); break; }
        // a pass done
        int j = std::min(nS - 1, w.k / passes); w.cnt[w.bay][j]++; w.traversals++; w.off = strip(w.k); w.atEnd = !w.atEnd; w.k++;
        if (w.k >= T) {
            if (w.atEnd) { nextBay(); break; }
            begin(6, RollLine(rj, u0, u1, w.off, w.strips[0], 0), false); break;   // on to the next bay, rolling it once more on the way
        }
        if (RollWanted(rj) && !w.noRoom) {   // a truck waits: aside
            if (aside()) break;
            w.noRoom = true; Log(1, "%s: no room to pull aside on %s: trucks wait until each piece is done", rj.roller.c_str(), rj.name.c_str());
        }
        pass(); break; }
    }
    w.why = r.why;
}

// ---- the page
Json Board::RollJ(const RollJob& rj, bool full) const {
    Json o = Json::Obj();
    o.Set("id", rj.id); o.Set("name", rj.name); o.Set("roller", rj.roller); o.Set("road", rj.road); o.Set("from", rj.from); o.Set("to", rj.to);
    o.Set("passes", rj.passes); o.Set("speed", rj.speed); o.Set("width", rj.width); o.Set("drum", rj.drum); o.Set("overlap", rj.overlap); o.Set("bayLen", rj.bayLen); o.Set("vibrate", rj.vibrate);
    if (!full) return o;
    const RollJob::Work& w = rj.w;
    o.Set("active", rj.active); o.Set("paused", rj.paused); o.Set("why", w.why); o.Set("done", w.done); o.Set("phase", w.phase); o.Set("zone", w.zone);
    o.Set("W", w.W); o.Set("strips", (int)w.strips.size()); o.Set("len", w.len); o.Set("noRoom", w.noRoom);
    int need = 0, got = 0; Json bays = Json::Arr();
    for (int b = 0; b < w.bays && b < (int)w.cnt.size(); b++) {
        int least = 1 << 20; for (int c : w.cnt[b]) { least = std::min(least, c); got += std::min(c, rj.passes); need += rj.passes; }
        Json x = Json::Obj(), pts = Json::Arr();
        for (double u = w.bayU[b];; u += 4) { V2 p = RoadP(w, std::min(u, w.bayU[b + 1])); Json q = Json::Arr(); q.Push(p.x); q.Push(p.z); pts.Push(q); if (u >= w.bayU[b + 1]) break; }
        x.Set("pts", pts); x.Set("done", least == (1 << 20) ? 0 : least); x.Set("now", rj.active && b == w.bay); bays.Push(x);
    }
    o.Set("bays", bays); o.Set("need", need); o.Set("got", got);
    return o;
}

Json Board::RollCommand(const std::string& op, const Json& c) {
    auto Err = [](const std::string& e) { Json o = Json::Obj(); o.Set("ok", false); o.Set("error", e); return o; };
    auto Ok = [](int id) { Json o = Json::Obj(); o.Set("ok", true); if (id) o.Set("id", id); return o; };
    if (op == "machine.mark") {   // the user says this machine is a roller (or not): only for the page's lists
        std::string n = c["name"].Str(); if (n.empty()) return Err("which machine?");
        set.rollers.erase(std::remove(set.rollers.begin(), set.rollers.end(), n), set.rollers.end());
        if (c["roller"].Bool(true)) { if (set.rollers.size() >= 32) return Err("32 marked rollers at most"); set.rollers.push_back(n.substr(0, 60)); }
        return Ok(0);
    }
    RollJob* rj = c.Has("id") && c["id"].t == Json::NUM ? FindRoll((int)c["id"].Num()) : nullptr;
    if (op == "roll.set") {
        if (!rj) {
            if (c.Has("id") && c["id"].t == Json::NUM) return Err("no such roll job");
            rolls.push_back(RollJob()); rj = &rolls.back(); int keep = (int)c["keepId"].Num(); rj->id = keep > 0 && !FindRoll(keep) ? keep : nextId++; nextId = std::max(nextId, rj->id + 1); rj->name = "Roll " + std::to_string(rj->id);
        }
        bool where = false; auto num = [&](const char* k, double& v, double lo, double hi) { if (c.Has(k) && c[k].t == Json::NUM) { double n = Cl(c[k].n, lo, hi); if (n != v) where = true; v = n; } };
        RollJob before = *rj;
        if (c.Has("roller") && c["roller"].Str() != rj->roller) { rj->roller = c["roller"].Str().substr(0, 60); where = true; }
        if (c.Has("road") && (int)c["road"].Num() != rj->road) { rj->road = (int)c["road"].Num(); where = true; }
        num("from", rj->from, 0, 1e5); num("to", rj->to, -1, 1e5); num("width", rj->width, 0, 20); num("drum", rj->drum, 0.8, 4); num("overlap", rj->overlap, 0, 1); num("bayLen", rj->bayLen, 20, 300);
        if (where && rj->active) { RollJob keep = before; *rj = keep; return Err("stop it first to change the road, the stretch or the roller"); }
        if (c.Has("name") && !c["name"].Str().empty()) rj->name = c["name"].Str().substr(0, 40);
        if (c.Has("passes")) rj->passes = (int)Cl(c["passes"].Num(4), 1, 20);
        if (c.Has("speed")) rj->speed = Cl(c["speed"].Num(4), 1, 12);
        if (c.Has("vibrate")) rj->vibrate = c["vibrate"].Bool();
        return Ok(rj->id);
    }
    if (!rj) return Err("no such roll job");
    if (op == "roll.start") {
        if (rj->active) return Err("it is rolling already");
        const MachineView* m = Mach(rj->roller); if (rj->roller.empty()) return Err("pick a roller"); if (!m || now - m->seen > 1) return Err("that roller is not on the site");
        if (!host) return Err("only the host's game drives machines");
        if (!m->o.drivable) return Err(m->o.whyNot.empty() ? "the board cannot drive this machine" : m->o.whyNot);
        if (rj->roller == seated && !set.driveWhileSeated) return Err("you are in it: get out first");
        if (RollOf(rj->roller)) return Err("that roller is on another roll job");
        { auto gr = grades.find(rj->roller); GradeJob* gj = gr != grades.end() ? FindGradeJob(gr->second.job) : nullptr; if (gj && gj->active) return Err("it is grading a road: stop that first"); }
        std::string e = RollPlan(*rj, *m); if (!e.empty()) return Err(e);
        for (auto& j : jobs) {   // off any haul job, as when it is sent somewhere
            size_t k = j.trucks.size(); j.trucks.erase(std::remove(j.trucks.begin(), j.trucks.end(), rj->roller), j.trucks.end());
            if (k != j.trucks.size()) { Log(1, "%s: taken off %s to roll", rj->roller.c_str(), j.name.c_str()); if (!j.loader.empty()) loaders[j.loader].orderVersion++; }
            if (j.loader == rj->roller && j.active) { j.active = false; loaders[j.loader].orderVersion++; }
        }
        auto t = tests.find(rj->roller); if (t != tests.end()) t->second.until = 0;
        TruckRun& r = runs[rj->roller]; r.name = rj->roller; StopRun(r, ""); r.job = 0; r.releaseOnce = false; r.loaded = false; r.roll = rj->id;
        r.dest = Dest{RoadP(rj->w, 0), RoadH(rj->w, 0), true, "the start of " + rj->name};
        rj->active = true; rj->paused = false; rj->w.phase = 0; rj->w.why = "on its way";
        StartLeg(r, *m, Run::ToPark, -1, "to roll, to");
        Log(1, "%s started: %s rolls %.0f m, %.1f m wide, %d passes", rj->name.c_str(), rj->roller.c_str(), rj->w.len, rj->w.W, rj->passes);
        return Ok(rj->id);
    }
    if (op == "roll.pause") { if (rj->active) { rj->paused = true; Log(1, "%s paused", rj->name.c_str()); } return Ok(rj->id); }
    if (op == "roll.resume") { if (rj->active) { rj->paused = false; rj->w.lastMoveT = now; Log(1, "%s goes on", rj->name.c_str()); } return Ok(rj->id); }
    if (op == "roll.stop") { if (rj->active) EndRoll(*rj, "stopped"); return Ok(rj->id); }
    if (op == "roll.del") { if (rj->active) EndRoll(*rj, "deleted"); int id = rj->id; rolls.erase(std::remove_if(rolls.begin(), rolls.end(), [&](const RollJob& x) { return x.id == id; }), rolls.end()); return Ok(0); }
    return Err("unknown op '" + op + "'");
}

}  // namespace fb
