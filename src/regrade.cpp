// Fleet Board: regrading a road. A dozer smooths a stretch of road in passes: it cuts the heaps and ridges down to a
// target and carries what it cuts on to the potholes and ruts, then the ground is surveyed again, and so on until every
// point is within the tolerance (or it has done as many rounds as it may).
//
// The target: the road's surveyed line, smoothed along its length (a median over 17 m, then a mean over 21 m: a pothole,
// a rut or a heap is gone from it, the hills are not), flat or crowned across, and lowered only as far as is needed for
// the cuts to give the fills enough earth ("never deeper than needed"). Or, asked for, a depth to grade: the finished road
// that far below (or above) grade, where grade is that line or the grade sticks of a colour (Board::GradeOf along the
// road's middle). Then the line is not lowered for earth: the depth asked for is kept, and the job says how far the cuts
// and fills are from balancing (earth short for the fills, or spoil, pushed off the ends of the stretch). Within a few
// metres of the stretch's ends the target eases from the ground's line to that depth, as the ground beyond is not graded.
//
// The blade: written to the input set as "dozer blade input" in the mod's settings (the glue says whether one is set; the
// job will not start without). Its height comes from the "<dozer>_blade" part's place where the game lists one, else it is
// counted from the time the input is held (Settings::bladeRate). Either way it is found again before every pass by
// resting the blade on the ground where the dozer stands: the survey says how high that ground is.
#include "nav.h"
#include <cstdio>
#include <algorithm>

namespace fb {

namespace {
constexpr double BLADE_AHEAD = 3.0;   // m, from the dozer's place to its blade's cutting edge
constexpr double LEAD = 6, OVER = 6;
constexpr double REL_MIN = -0.3;      // m: the blade's edge below the ground under the tracks, at most, while its height is only counted  // m of line before and after the stretch: room to set the blade down and to feather it out
const char* PhName(Regrade::Ph p) {
    switch (p) { case Regrade::Ph::ToStart: return "to start"; case Regrade::Ph::Homing: return "setting the blade";
    case Regrade::Ph::Pass: return "grading"; case Regrade::Ph::Survey: return "surveying"; case Regrade::Ph::Done: return "done";
    case Regrade::Ph::Failed: return "failed"; default: return "off"; }
}
double Median(std::vector<double>& v) { if (v.empty()) return NAN; size_t k = v.size() / 2; std::nth_element(v.begin(), v.begin() + k, v.end()); return v[k]; }
}  // namespace

void ReadRegrade(Regrade& g, const Json& j) {
    auto num = [&](const char* k, double& v, double lo, double hi) { if (j.Has(k) && j[k].t == Json::NUM && std::isfinite(j[k].n)) v = Cl(j[k].n, lo, hi); };
    if (j.Has("name")) g.name = j["name"].Str().substr(0, 40);
    if (j.Has("machine")) g.machine = j["machine"].Str().substr(0, 60);
    if (j.Has("road") && j["road"].t == Json::NUM) g.road = (int)j["road"].Num();
    num("s0", g.s0, 0, 1e5); if (j.Has("s1") && j["s1"].t == Json::NUM) g.s1 = j["s1"].Num() < 0 ? -1 : Cl(j["s1"].Num(), 0, 1e5);
    num("width", g.width, 0, 20); num("crownPct", g.crownPct, 0, 6); num("tol", g.tol, 0.02, 0.5);
    double r = g.maxRounds; num("maxRounds", r, 1, 20); g.maxRounds = (int)r;
    if (j.Has("crown")) g.crown = j["crown"].Bool();
    num("depth", g.depth, -2, 3); if (std::fabs(g.depth) < 0.0005) g.depth = 0;
    if (j.Has("gradeGroup") && j["gradeGroup"].t == Json::NUM) { int k = (int)j["gradeGroup"].Num(); g.gradeGroup = k < 0 || k > 7 ? -1 : k; }
}

static const char* const STICKS[8] = {"red", "blue", "yellow", "green", "black", "purple", "pink", "cyan"};   // as the page's STICK_COLOURS
// the cuts and fills against each other, when they are far enough apart to say so ("" when they balance)
static std::string Balance(const Regrade& g) {
    char b[160];
    if (g.shortM3 > 0.5) snprintf(b, sizeof b, "about %.1f m3 of earth short for the fills: the low spots will be left low", g.shortM3);
    else if (g.spareM3 > 0.5) snprintf(b, sizeof b, "about %.1f m3 of spoil over: pushed off the ends of the stretch", g.spareM3);
    else return "";
    return b;
}

Regrade* Board::FindRegrade(int id) { for (auto& g : regrades) if (g.id == id) return &g; return nullptr; }
Regrade* Board::RegradeOf(const std::string& n) { for (auto& g : regrades) if (g.active && g.machine == n) return &g; return nullptr; }

double Board::GroundAt(V2 p) const {   // the survey's ground, between its samples
    if (!navGrid) return NAN;
    const NavGrid& g = *navGrid; double fx = (p.x - g.x0) / g.step, fz = (p.z - g.z0) / g.step; int i = (int)std::floor(fx), k = (int)std::floor(fz);
    if (i < 0 || k < 0 || i + 1 >= g.w || k + 1 >= g.h) return NAN;
    double a = fx - i, b = fz - k; auto Y = [&](int x, int z) { return (double)g.y[(size_t)z * g.w + x]; };
    return (Y(i, k) * (1 - a) + Y(i + 1, k) * a) * (1 - b) + (Y(i, k + 1) * (1 - a) + Y(i + 1, k + 1) * a) * b;
}

// the line a metre at a time (station u = index - lead), its heading there, and where a point is along and across it
static V2 LinePt(const Regrade& g, double u, double lat, double* head = nullptr) {
    double f = Cl(u + g.lead, 0, (double)g.line.size() - 1.001); size_t i = (size_t)f; double t = f - i;
    V2 a = g.line[i], b = g.line[i + 1]; double h = HeadingOf(b - a); if (head) *head = h;
    return a + (b - a) * t + Left(h) * lat;
}
static double Station(const Regrade& g, V2 p, double* lat) {
    double best = 1e18, bu = 0, bl = 0;
    for (size_t i = 0; i + 1 < g.line.size(); i++) {
        V2 a = g.line[i], b = g.line[i + 1]; double t = SegT(a, b, p); V2 q = a + (b - a) * t; double d = Dist(p, q);
        if (d < best) { best = d; bu = i + t - g.lead; bl = Dot(p - q, Left(HeadingOf(b - a))); }
    }
    if (lat) *lat = bl;
    return bu;
}
double Board::RegradeTarget(const Regrade& g, double u, double lat) const {
    double f = Cl(u, 0, g.L); size_t i = std::min((size_t)f, g.prof.size() - 2); double t = f - i;
    double c = g.prof[i] * (1 - t) + g.prof[i + 1] * t;
    return c + g.delta - (g.crown ? g.crownPct / 100 * std::fabs(lat) : 0);
}

bool Board::RegradeSetup(Regrade& g, std::string& err) {
    std::vector<V2> pts; bool oneLane = true;
    if (!RoadLine(g.road, pts, nullptr, &oneLane) || pts.size() < 2) { err = "pick a road"; return false; }
    std::vector<double> cum{0}; for (size_t i = 1; i < pts.size(); i++) cum.push_back(cum.back() + Dist(pts[i - 1], pts[i]));
    double RL = cum.back(), s1 = g.s1 < 0 || g.s1 > RL ? RL : g.s1, s0 = std::min(g.s0, RL);
    if (s1 - s0 < 10) { err = "the stretch is too short: 10 m at least"; return false; }
    auto at = [&](double q) {   // on the road, or on along its first or last stretch beyond its ends
        size_t i = 1; while (i + 1 < pts.size() && cum[i] < q) i++;
        V2 a = pts[i - 1], b = pts[i]; double l = std::max(1e-6, cum[i] - cum[i - 1]); return a + (b - a) * ((q - cum[i - 1]) / l);
    };
    g.L = s1 - s0; g.lead = LEAD; g.over = OVER; g.line.clear();
    int n = (int)std::floor(g.lead + g.L + g.over) + 1; for (int i = 0; i < n; i++) g.line.push_back(at(s0 - g.lead + i));
    double W = g.width > 0 ? g.width : oneLane ? 4.5 : 8;
    // the cross sections, a metre apart along, half a metre across
    int ns = (int)std::floor(g.L) + 1; std::vector<std::vector<double>> xs(ns);
    for (int i = 0; i < ns; i++) for (double lat = -W / 2 + 0.25; lat <= W / 2 - 0.2; lat += 0.5) { double y = GroundAt(LinePt(g, i, lat)); if (std::isfinite(y)) xs[i].push_back(y); }
    for (auto& x : xs) if (x.size() < 3) { err = "the stretch is not all on the surveyed ground"; return false; }
    std::vector<double> med(ns), prof(ns);
    for (int i = 0; i < ns; i++) { std::vector<double> v; for (int k = std::max(0, i - 8); k <= std::min(ns - 1, i + 8); k++) v.insert(v.end(), xs[k].begin(), xs[k].end()); med[i] = Median(v); }
    for (int i = 0; i < ns; i++) { double s = 0; int c = 0; for (int k = std::max(0, i - 10); k <= std::min(ns - 1, i + 10); k++) s += med[k], c++; prof[i] = s / c; }
    // grade: that line, or the grade sticks' (the plane through the nearest of the colour, at each metre along the middle);
    // the target that depth below it, eased in from the line over the stretch's first and last few metres
    bool asked = g.gradeGroup >= 0 || g.depth != 0;
    if (asked) {
        std::vector<double> want(ns);
        for (int i = 0; i < ns; i++) {
            double gy = prof[i];
            if (g.gradeGroup >= 0) {
                Place q; q.gradeGroup = g.gradeGroup; double h; q.p = LinePt(g, i, 0, &h); q.h = h; double sl;
                if (!GradeOf(q, gy, sl)) { char b[120]; snprintf(b, sizeof b, "no %s grade sticks within 80 m of the road %d m along the stretch", STICKS[g.gradeGroup], i); err = b; return false; }
            }
            want[i] = gy - g.depth;
        }
        auto ramp = [&](double off) { return Cl(std::fabs(off) / 0.12, 3.0, std::max(3.0, g.L / 3)); };   // no steeper than about 12% to the depth
        double R0 = ramp(want[0] - prof[0]), R1 = ramp(want[ns - 1] - prof[ns - 1]);
        for (int i = 0; i < ns; i++) prof[i] += (want[i] - prof[i]) * std::min({1.0, i / R0, (ns - 1 - i) / R1});
    }
    g.prof = prof; g.prof.push_back(prof.back());
    // lowered only as far as the fills need it to be (to the road's own line and no depth asked: else the depth is kept)
    auto balance = [&](double& cut, double& fill) {
        cut = fill = 0;
        for (int i = 0; i < ns; i++) { int k = 0; for (double lat = -W / 2 + 0.25; lat <= W / 2 - 0.2; lat += 0.5, k++) { if (k >= (int)xs[i].size()) break; double e = xs[i][k] - RegradeTarget(g, i, lat); (e > 0 ? cut : fill) += std::fabs(e) * 0.5; } }
    };
    g.delta = 0; double cut = 0, fill = 0;
    if (!asked) for (double d = 0; d >= -0.15 - 1e-9; d -= 0.005) { g.delta = d; balance(cut, fill); if (cut >= fill) break; }
    else balance(cut, fill);
    g.shortM3 = std::max(0.0, fill - cut); g.spareM3 = std::max(0.0, cut - fill);
    // lanes: as the grading job's passes (board_works.cpp): blade widths side by side, overlapping by 15% at least
    g.lanes.clear(); int nl = std::max(1, (int)std::ceil((W - set.bladeWidth) / (set.bladeWidth * 0.85) - 1e-6) + 1);
    for (int k = 0; k < nl; k++) g.lanes.push_back(nl == 1 ? 0 : -(W - set.bladeWidth) / 2 + std::max(0.0, W - set.bladeWidth) * k / (nl - 1));
    g.W = W;
    return true;
}

// how far off the target the stretch is now, and the passes of the next round: each lane that is out, the direction
// turned about from one pass to the next, starting at the end the dozer is nearer
void Board::RegradeEval(Regrade& g, bool plan) {
    double W = g.W, hi = 0, lo = 0; std::vector<bool> need(g.lanes.size(), false);
    for (int i = 1; i <= (int)g.L - 1; i++) for (double lat = -W / 2 + 0.4; lat <= W / 2 - 0.4; lat += 0.5) {
        double y = GroundAt(LinePt(g, i, lat)); if (!std::isfinite(y)) continue; double e = y - RegradeTarget(g, i, lat);
        hi = std::max(hi, e); lo = std::max(lo, -e);
        if (std::fabs(e) > g.tol) for (size_t k = 0; k < g.lanes.size(); k++) if (std::fabs(lat - g.lanes[k]) <= set.bladeWidth / 2 - 0.2) need[k] = true;
    }
    g.worstHi = hi; g.worstLo = lo; if (!plan) return;
    g.plan.clear(); g.pass = 0;
    int dir = 1; if (const MachineView* m = Mach(g.machine)) { double lat; dir = Station(g, m->o.p, &lat) > g.L / 2 ? -1 : 1; }
    // the lanes in order across, so that it steps over one lane at the end of each pass; from the side it is on
    std::vector<int> ls; for (size_t k = 0; k < g.lanes.size(); k++) if (need[k]) ls.push_back((int)k);
    if (g.round % 2 == 0) std::reverse(ls.begin(), ls.end());
    for (int k : ls) { g.plan.push_back({k, dir}); dir = -dir; }
    if (g.plan.size() == 1 && hi > g.tol && lo > g.tol) g.plan.push_back({g.plan[0].lane, -g.plan[0].dir});   // one lane, cuts and fills: there and back
    g.passes = (int)g.plan.size();
}

namespace {
// a short way straight there, for a dozer on its tracks (it turns where it stands): not round a loop through what is about
void DirectLeg(TruckRun& r, const MachineView& m, V2 to, double h, bool hasH, const char* name, const Net* net, double now) {
    Path P; auto add = [&](V2 q) { PathPt t; t.p = q; t.s = P.pts.empty() ? 0 : P.pts.back().s + Dist(P.pts.back().p, q); if (P.pts.empty() || t.s > P.pts.back().s + 0.05) P.pts.push_back(t); };
    double d = Dist(m.o.p, to); int n = std::max(1, (int)std::ceil(d / 2)); for (int i = 0; i <= n; i++) add(m.o.p + (to - m.o.p) * (i / (double)n));
    if (net) MakeSpans(P, *net);
    r.path = P; r.s = 0; r.st = Run::ToPark; r.goal = -1; r.dest = Dest{to, h, hasH, name};
    r.ask = r.planning = r.backing = r.backingIn = false; r.t0 = r.lastMoveT = now; r.lastMoveP = m.o.p; r.iv = 0; r.stuckT = 0;
}
}

// to the start of the next pass (or straight to setting the blade down, when it stands there already)
bool Board::RegradeLeg(Regrade& g, TruckRun& r, const MachineView& m) {
    const Regrade::PassPlan& pp = g.plan[g.pass]; double off = g.lanes[pp.lane], uA = pp.dir > 0 ? -4 : g.L + 4, h;
    V2 start = LinePt(g, uA, off, &h); if (pp.dir < 0) h = Wrap(h + PI);
    r.vCap = 0; char b[80]; snprintf(b, sizeof b, "the start of pass %d", g.pass + 1);
    if (Dist(m.o.p, start) < 1.5 && std::fabs(Wrap(m.o.h - h)) < 12 * DEG) { g.ph = Regrade::Ph::Homing; g.t0 = now; return true; }
    ReleaseLocks(r, true); r.dest = Dest{start, h, true, b}; StartLeg(r, m, Run::ToPark, -1, "regrading: to");
    g.ph = Regrade::Ph::ToStart; g.t0 = now; return true;
}

void Board::StopRegrade(Regrade& g, const char* why) {
    g.active = false; g.ph = Regrade::Ph::Off; g.why = why;
    auto it = runs.find(g.machine); if (it != runs.end()) { StopRun(it->second, why); it->second.vCap = 0; it->second.job = 0; }
    Log(1, "%s: %s", g.name.c_str(), why);
}

void Board::StepRegrade(Regrade& g, TruckRun& r, const MachineView& m, Controls& c, double dt) {
    if (!m.o.bladeCtl) { StopRegrade(g, "stopped: its blade input is not set (dozer blade input)"); c.blade = 0; return; }
    auto edge = [&] { return m.o.bladeKnown ? m.o.bladeY - g.calB : m.o.y - g.calY + g.rel; };
    auto carry = [&] { c.blade = !g.homed ? (now - g.t0 < 1.0 ? 1 : 0) : g.rel < 0.3 ? 1 : 0; };   // up off the ground while it drives about
    auto restOn = [&](double* spread = nullptr) {   // the highest ground under the blade, where it rests when set down (spread: how uneven it is there)
        double best = -1e9, low = 1e9, hiA = -1e9, h = m.o.h;
        for (double a = -0.5; a <= 0.51; a += 0.5) { V2 e = m.o.p + Dir(h) * (BLADE_AHEAD + a);
            for (double w = -set.bladeWidth / 2 + 0.2; w <= set.bladeWidth / 2 - 0.19; w += 0.4) { double y = GroundAt(e + Left(h) * w); if (std::isfinite(y)) { if (a == 0) best = std::max(best, y); low = std::min(low, y); hiA = std::max(hiA, y); } } }
        if (spread) *spread = hiA > low ? hiA - low : 0;
        return best;
    };
    // a truck that waits for this dozer while it waits for the truck: it steps off the road, to the side it is on, and tries again after 20 s
    auto blocking = [&] { for (auto& kv : runs) if (kv.first != g.machine && kv.second.waitingFor.rfind("waiting: " + g.machine + " ", 0) == 0) return true; return false; };
    auto stepAside = [&] {
        double lat, u = Cl(Station(g, m.o.p, &lat), -4.0, g.L + 4), h; V2 p = LinePt(g, u, (lat < 0 ? -1 : 1) * (g.W / 2 + 6), &h);
        if (!std::isfinite(GroundAt(p))) return false;
        c.blade = 1; ReleaseLocks(r, true); if (m.o.steer == Obs::Steer::Tracks) DirectLeg(r, m, p, 0, false, "off the road", net.get(), now); else { r.dest = Dest{p, m.o.h, false, "off the road"}; StartLeg(r, m, Run::ToPark, -1, "regrading: out of the way to"); }
        r.vCap = 1.0;
        g.ph = Regrade::Ph::ToStart; g.asideT = now + 1e6; Log(0, "%s: off the road to let a truck by", g.name.c_str()); return true;
    };
    if (!r.controlling) { c.blade = 0; g.why = r.why; return; }   // you sit in it: it is yours
    char b[160];
    switch (g.ph) {
    case Regrade::Ph::ToStart:
        carry(); g.why = r.why;
        if (r.st == Run::Parked && g.asideT >= 0) { g.why = r.why = "off the road, letting a truck by"; g.asideT = std::min(g.asideT, now); if (now - g.asideT > 20) { g.asideT = -1; RegradeLeg(g, r, m); } break; }
        if (r.st == Run::Parked) { g.ph = Regrade::Ph::Homing; g.t0 = now; }
        else if (g.asideT < 0 && now - g.t0 > 20 && std::fabs(m.o.v) < 0.1 && !r.waitingFor.empty() && blocking()) stepAside();
        break;
    case Regrade::Ph::Homing: {
        c.drive = 0; c.brake = 1; c.blade = -1;
        double T = g.homed ? Cl((g.rel + 0.3) / set.bladeRate + 1, 1.5, 8) : Cl(1.6 / set.bladeRate + 1, 2, 10);
        snprintf(b, sizeof b, "round %d, pass %d of %d: setting the blade on the ground", g.round, g.pass + 1, g.passes); g.why = r.why = b;
        if (now - g.t0 < T) break;
        double spread, y = restOn(&spread); if (y < -1e8) { StopRegrade(g, "stopped: no surveyed ground under its blade"); return; }
        // the blade's read height needs setting once, from flat ground: where it rests on a ridge or a ramp the survey's height under it is less sure
        if (!(m.o.bladeKnown && g.calFlat)) { g.calB = m.o.bladeY - y; g.calFlat = spread < 0.03; }
        g.calY = m.o.y - y; g.rel = 0; g.homed = true; c.blade = 0;
        // the pass: along its lane to 4 m past the stretch, slowly; one-lane sections are taken as by any truck
        const Regrade::PassPlan& pp = g.plan[g.pass]; double off = g.lanes[pp.lane], uB = pp.dir > 0 ? g.L + 4 : -4, h;
        Path P; auto add = [&](V2 q) { PathPt t; t.p = q; t.s = P.pts.empty() ? 0 : P.pts.back().s + Dist(P.pts.back().p, q); if (P.pts.empty() || t.s > P.pts.back().s + 0.05) P.pts.push_back(t); };
        add(m.o.p); double lat0, u0 = Station(g, m.o.p, &lat0);
        for (double u = u0 + 2 * pp.dir; (uB - u) * pp.dir > 0; u += 2 * pp.dir) add(LinePt(g, u, off));
        V2 end = LinePt(g, uB, off, &h); add(end); if (pp.dir < 0) h = Wrap(h + PI);
        if (net) MakeSpans(P, *net);
        ReleaseLocks(r, true); r.path = P; r.s = 0; r.st = Run::ToPark; r.goal = -1; snprintf(b, sizeof b, "the end of pass %d", g.pass + 1); r.dest = Dest{end, h, true, b};
        r.ask = r.planning = r.backing = r.backingIn = false; r.t0 = r.lastMoveT = now; r.lastMoveP = m.o.p; r.iv = 0; r.vCap = set.gradeSpeed / 3.6; r.stuckT = 0;
        g.ph = Regrade::Ph::Pass; g.passOn = true;
        Log(0, "%s: round %d, pass %d of %d (lane %+.1f m, %s)", g.name.c_str(), g.round, g.pass + 1, g.passes, off, pp.dir > 0 ? "along the road" : "back along it");
        break; }
    case Regrade::Ph::Pass: {
        if (r.ask || r.planning || r.backing || r.st == Run::Blocked) {   // it had to leave its lane (off its line, stuck): up with the blade, and this pass again
            carry(); g.why = r.why; if (r.st == Run::Blocked || r.ask || r.planning) { if (r.ask || r.planning) { r.ask = r.planning = false; } RegradeLeg(g, r, m); Log(1, "%s: pass %d broken off (%s): again from its start", g.name.c_str(), g.pass + 1, r.why.c_str()); }
            break;
        }
        if (r.s < 3 && r.waitingFor.rfind("giving way", 0) == 0 || r.s < 3 && r.waitingFor.rfind("waiting before a one-lane", 0) == 0) {
            // waiting at its start for the lane, on the road itself: if the truck it waits for is held up by it, it steps off the road
            if (blocking() && stepAside()) break;
        }
        if (r.st == Run::Parked) {   // at the end of the pass
            c.blade = 1; g.pass++;
            if (g.pass < (int)g.plan.size()) { RegradeLeg(g, r, m); break; }
            g.ph = Regrade::Ph::Survey; g.t0 = now; g.gridSeen = navGrid.get(); r.vCap = 0;
            snprintf(b, sizeof b, "round %d done: waiting for the survey", g.round); g.why = r.why = b; break;
        }
        // the blade to the target under it; never pushed down into ground it stands on
        double lat, u = Station(g, m.o.p + Dir(m.o.h) * BLADE_AHEAD, &lat), want = -1e9;
        if (u >= 0 && u <= g.L) for (double w = -set.bladeWidth / 2 + 0.2; w <= set.bladeWidth / 2 - 0.19; w += 0.4) { double l = lat + w; if (std::fabs(l) <= g.W / 2) want = std::max(want, RegradeTarget(g, u, l)); }
        if (want < -1e8 || u < 0 || u > g.L) {   // before the stretch: just over the ground. Past it: feathered out, what it carries spread thin
            V2 e = m.o.p + Dir(m.o.h) * BLADE_AHEAD; double top = -1e9; for (double w = -set.bladeWidth / 2 + 0.2; w <= set.bladeWidth / 2 - 0.19; w += 0.4) { double y = GroundAt(e + Left(m.o.h) * w); if (std::isfinite(y)) top = std::max(top, y); }
            double past = u < 0 ? -u : u - g.L; want = std::max(top + 0.03, RegradeTarget(g, u, lat)) + (r.s > 3 ? 0.08 * past : 0);
        }
        // the tracks ride on the ground the blade left: where that steps up or down the blade goes with it. So, where its height is read, slow
        // down there and move the blade against it as it comes (the survey says when). (Counted, every move it makes is one more to count wrong)
        double slope = 0, steep = 0; V2 fw = Dir(m.o.h);
        for (double a = 0; a <= 1.51; a += 0.5) { double y1 = GroundAt(m.o.p + fw * (a + 0.5)), y0 = GroundAt(m.o.p + fw * (a - 0.5)); if (!std::isfinite(y1) || !std::isfinite(y0)) continue; if (a == 0) slope = y1 - y0; steep = std::max(steep, std::fabs(y1 - y0)); }
        if (m.o.bladeKnown) r.vCap = std::min(set.gradeSpeed / 3.6, std::max(0.3, 0.4 * set.bladeRate / std::max(steep, 1e-3)));
        double e = want - edge(), ff = m.o.bladeKnown ? -slope * std::max(0.0, m.o.v) / set.bladeRate : 0;
        c.blade = std::fabs(e) < 0.012 && std::fabs(ff) < 0.05 ? 0 : Cl(e / 0.06 + ff, -1, 1);
        if (std::fabs(m.o.v) < 0.1 && c.blade < 0) c.blade = 0;
        if (!m.o.bladeKnown && g.rel <= REL_MIN && c.blade < 0) c.blade = 0;   // counted, not seen: never past where it surely still goes, or the count is lost
        snprintf(b, sizeof b, "round %d, pass %d of %d: grading%s", g.round, g.pass + 1, g.passes, r.waitingFor.empty() ? "" : (" (" + r.waitingFor + ")").c_str());
        g.why = r.why = b; break; }
    case Regrade::Ph::Survey: {
        carry(); c.drive = 0; c.brake = 1;
        if (!(navGrid.get() != g.gridSeen && now - g.t0 > 2) && now - g.t0 < 30) break;   // (the survey comes again every few seconds; nothing new after 30 s: nothing changed)
        RegradeEval(g, false);
        Log(0, "%s: round %d: %.0f cm high, %.0f cm low at worst (within %.0f cm wanted)", g.name.c_str(), g.round, g.worstHi * 100, g.worstLo * 100, g.tol * 100);
        if (g.worstHi <= g.tol && g.worstLo <= g.tol) {   // the road is as good as graded: its wear (board_works.cpp) starts again from nothing
            RoadWear& w = wear[g.road]; w.metres = 0; w.slow = 1; w.slowN = 0; w.roughOf = nullptr; w.graded = now; w.jobs++;
            g.ph = Regrade::Ph::Done; g.active = false; g.why = "done: within " + std::to_string((int)std::lround(g.tol * 100)) + " cm after " + std::to_string(g.round) + (g.round == 1 ? " round" : " rounds"); Log(0, "%s: %s", g.name.c_str(), g.why.c_str()); r.why = g.why; break; }
        if (g.round >= g.maxRounds) {
            snprintf(b, sizeof b, "stopped after %d rounds: still %.0f cm high, %.0f cm low at worst%s", g.round, g.worstHi * 100, g.worstLo * 100,
                     g.shortM3 > 0.5 ? ": the road has too little earth for its holes" : g.spareM3 > 0.5 && (g.gradeGroup >= 0 || g.depth != 0) ? ": more spoil than it can push off the ends" : "");
            g.ph = Regrade::Ph::Failed; g.active = false; g.why = b; r.why = b; Log(2, "%s: %s", g.name.c_str(), b); break;
        }
        g.round++; RegradeEval(g, true); if (g.plan.empty()) { g.ph = Regrade::Ph::Done; g.active = false; g.why = "done"; break; }
        RegradeLeg(g, r, m); break; }
    default: break;
    }
    g.rel = Cl(g.rel + c.blade * set.bladeRate * dt, m.o.bladeKnown ? -1.0 : REL_MIN, 2.0);
}

Json Board::RegradeJ(const Regrade& g, bool run) const {
    Json o = Json::Obj(); o.Set("id", g.id); o.Set("name", g.name); o.Set("machine", g.machine); o.Set("road", g.road); o.Set("s0", g.s0); o.Set("s1", g.s1);
    o.Set("width", g.width); o.Set("crown", g.crown); o.Set("crownPct", g.crownPct); o.Set("tol", g.tol); o.Set("maxRounds", g.maxRounds);
    o.Set("gradeGroup", g.gradeGroup); o.Set("depth", g.depth);
    if (!run) return o;
    o.Set("active", g.active); o.Set("phase", PhName(g.ph)); o.Set("why", g.why); o.Set("round", g.round); o.Set("pass", g.pass); o.Set("passes", g.passes);
    {   // the road's condition, as the grading jobs keep it (board_works.cpp)
        std::vector<V2> line; if (RoadLine(g.road, line)) { auto it = wear.find(g.road); double len = 0; for (size_t i = 1; i < line.size(); i++) len += Dist(line[i - 1], line[i]); o.Set("cond", Condition(g.road, it != wear.end() ? it->second : RoadWear(), len)); }
    }
    if (!g.prof.empty()) { o.Set("hi", g.worstHi); o.Set("lo", g.worstLo); o.Set("firstHi", g.firstHi); o.Set("firstLo", g.firstLo); o.Set("lowered", -g.delta); o.Set("shortM3", g.shortM3); o.Set("spareM3", g.spareM3); o.Set("balance", Balance(g)); o.Set("length", g.L); o.Set("lanes", (int)g.lanes.size()); }
    return o;
}

bool Board::RegradeCommand(const std::string& op, const Json& c, Json& out) {
    auto err = [&](const std::string& e) { out = Json::Obj(); out.Set("ok", false); out.Set("error", e); return true; };
    auto ok = [&](int id) { out = Json::Obj(); out.Set("ok", true); out.Set("id", id); return true; };
    Regrade* g = FindRegrade((int)c["id"].Num());
    if (op == "regrade.set") {
        if (g && g->active) return err("it is running: stop it first");
        if (!g) { regrades.push_back(Regrade{}); g = &regrades.back(); g->id = nextId++; g->name = "Regrade " + std::to_string(g->id); }
        ReadRegrade(*g, c); return ok(g->id);
    }
    if (!g) return err("no such regrade job");
    if (op == "regrade.del") { if (g->active) StopRegrade(*g, "deleted"); int id = g->id; regrades.erase(std::remove_if(regrades.begin(), regrades.end(), [&](const Regrade& x) { return x.id == id; }), regrades.end()); return ok(id); }
    if (op == "regrade.stop") { if (g->active) StopRegrade(*g, "stopped from the board"); return ok(g->id); }
    if (op != "regrade.start") return false;
    if (g->active) return err("it is running already");
    const std::string& n = g->machine; const MachineView* m = Mach(n);
    if (n.empty()) return err("pick a dozer for it");
    if (!m || now - m->seen > 1) return err(n + " is not on the site");
    if (!host) return err("only the host's game drives machines");
    if (m->o.kind != Kind::Dozer && !m->o.bladeCtl) return err("only a dozer can regrade a road (the game has no grader)");
    if (!m->o.drivable) return err(m->o.whyNot.empty() ? "the board cannot drive this machine" : m->o.whyNot);
    if (!m->o.bladeCtl || m->o.bladeInput < 0 || m->o.bladeInput != set.bladeOk) return err("The dozer's blade input has not been checked yet, so the board will not cut the road with it. Open the dozer's Controls lab: "
                                   "get in, raise and lower the blade yourself and note the line that moves. Put it in mod_configs\\fleet_board.ini as  dozer blade input = +XX  "
                                   "(the default +08 is a guess; add  dozer blade reversed = true  if Blade up lowers it) and restart the game. Then get out, press Blade up and "
                                   "Blade down in the lab, and when the blade goes the way it says, press \"The blade works\" there.");
    if (auto gr = grades.find(n); gr != grades.end() && gr->second.controlling) return err(n + " is grading a road: stop that first");
    if (n == seated && !set.driveWhileSeated) return err("you are in it: get out first");
    if (RegradeOf(n)) return err(n + " is on another regrade job");
    if (!navGrid) return err("the ground has not been surveyed yet: open the map and wait a moment");
    std::string e; if (!RegradeSetup(*g, e)) return err(e);
    // off any other work
    for (auto& j : jobs) { j.trucks.erase(std::remove(j.trucks.begin(), j.trucks.end(), n), j.trucks.end()); if (j.loader == n && j.active) { j.active = false; loaders[n].orderVersion++; } }
    if (auto t = tests.find(n); t != tests.end()) t->second.until = 0;
    TruckRun& r = runs[n]; r.name = n; StopRun(r, ""); r.job = 0; r.releaseOnce = false;
    g->round = 1; g->homed = g->calFlat = false; g->asideT = -1; g->rel = 0; g->t0 = now; RegradeEval(*g, true); g->firstHi = g->worstHi; g->firstLo = g->worstLo;
    char b[220]; snprintf(b, sizeof b, "%s: %s on %.0f m of road, %zu lanes; %.0f cm high and %.0f cm low at worst%s", g->name.c_str(), n.c_str(), g->L, g->lanes.size(), g->worstHi * 100, g->worstLo * 100,
                          g->delta < -0.004 ? (", the line lowered " + std::to_string((int)std::lround(-g->delta * 100)) + " cm to have earth enough for the holes").c_str() : "");
    Log(0, "%s", b);
    if (g->gradeGroup >= 0 || g->depth != 0) Log(0, "%s: to %s, %.0f cm %s it", g->name.c_str(), g->gradeGroup >= 0 ? (std::string(STICKS[g->gradeGroup]) + " grade sticks").c_str() : "the road's line", std::fabs(g->depth) * 100, g->depth >= 0 ? "below" : "above");
    if (g->gradeGroup >= 0 || g->depth != 0) { if (std::string bal = Balance(*g); !bal.empty()) Log(1, "%s: cut and fill do not balance: %s", g->name.c_str(), bal.c_str()); }
    else if (g->shortM3 > 0.5) Log(1, "%s: about %.1f m3 of earth short for the holes even so: they will be left a little low", g->name.c_str(), g->shortM3);
    if (g->plan.empty()) { g->ph = Regrade::Ph::Done; g->why = "already within " + std::to_string((int)std::lround(g->tol * 100)) + " cm: nothing to do"; Log(0, "%s: %s", g->name.c_str(), g->why.c_str()); return ok(g->id); }
    g->active = true; RegradeLeg(*g, r, *m);
    return ok(g->id);
}

}  // namespace fb
