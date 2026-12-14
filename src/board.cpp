// Fleet Board: machines, trucks on jobs, the loader link, the browser's commands and state.
#include "board.h"
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <algorithm>

namespace fb {

// ---------------------------------------------------------------------------------------------------------------
// names
const char* KindName(Kind k) {
    switch (k) {
    case Kind::Loader: return "loader"; case Kind::Hauler: return "hauler"; case Kind::Truck: return "truck";
    case Kind::Dozer: return "dozer"; case Kind::Excavator: return "excavator"; case Kind::Person: return "person";
    default: return "other";
    }
}
static bool Has(const std::string& s, const char* w) { return s.find(w) != std::string::npos; }
Kind KindFromName(const std::string& n0) {
    std::string n = n0; for (auto& c : n) c = (char)tolower((unsigned char)c);
    if (n.rfind("delivered_", 0) == 0) n = n.substr(10);
    if (Has(n, "walker")) return Kind::Person;
    if (Has(n, "loader")) return Kind::Loader;
    if (Has(n, "hauler") || Has(n, "dumper") || Has(n, "articulated")) return Kind::Hauler;
    if (Has(n, "dozer")) return Kind::Dozer;
    if (Has(n, "excavator") || Has(n, "r9350") || Has(n, "digger") || Has(n, "rock_claw")) return Kind::Excavator;
    if (Has(n, "truck") || Has(n, "hooklift") || Has(n, "tipper") || Has(n, "maz")) return Kind::Truck;
    return Kind::Other;
}
bool IsPart(const std::string& n) {
    return Has(n, "_bucket") || Has(n, "pipe") || Has(n, "station") || Has(n, "_blade") || Has(n, "_ripper");
}
const char* PlaceKindName(PlaceKind k) {
    switch (k) { case PlaceKind::Dig: return "dig"; case PlaceKind::Load: return "load"; case PlaceKind::Dump: return "dump"; default: return "park"; }
}
static bool PlaceKindFrom(const std::string& s, PlaceKind& k) {
    if (s == "dig") k = PlaceKind::Dig; else if (s == "load") k = PlaceKind::Load; else if (s == "dump") k = PlaceKind::Dump;
    else if (s == "park") k = PlaceKind::Park; else return false;
    return true;
}
const char* RunName(Run r) {
    switch (r) {
    case Run::Idle: return "idle"; case Run::ToLoad: return "to load"; case Run::Loading: return "loading";
    case Run::ToDump: return "to dump"; case Run::Tipping: return "tipping"; case Run::Lowering: return "lowering";
    case Run::ToPark: return "to park"; case Run::Parked: return "parked"; default: return "blocked";
    }
}
// lf: front axle to the hinge, lr: hinge to the rear axle(s), gmax: full lock, len: nose to tail.
// Loader from large_loader.toml (axles 0.44 / -0.88, hinges -1.32 / 0.88); hauler from hauler.toml (hinges -1.75 /
// 2.525, its rear bogie about half a metre behind the rear frame's origin).
Geometry GeometryOf(Kind k) {
    switch (k) {
    case Kind::Loader: return {1.76, 1.76, 40 * DEG, 9.0};
    case Kind::Hauler: return {1.90, 3.00, 40 * DEG, 10.5};
    case Kind::Truck: return {4.20, 0.0, 35 * DEG, 9.5};   // a rigid truck: lr 0 makes the same formula a wheelbase
    default: return {2.0, 2.0, 35 * DEG, 6.0};
    }
}
// the articulation that drives a curve of curvature k (1/m) in steady state: k = sin g / (lf cos g + lr)
// Closed-form solution: sin(g) - k*lf*cos(g) = k*lr => sin(g - atan2(k*lf, 1)) = k*lr / sqrt(1 + (k*lf)^2)
static double GammaFor(double k, const Geometry& G) {
    double fhi = std::sin(G.gmax) / (G.lf * std::cos(G.gmax) + G.lr);
    if (k >= fhi) return G.gmax;
    if (k <= -fhi) return -G.gmax;
    double klf = k * G.lf;
    double R = std::sqrt(1.0 + klf * klf);
    return Cl(std::asin(Cl(k * G.lr / R, -1.0, 1.0)) + std::atan2(klf, 1.0), -G.gmax, G.gmax);
}

static int64_t SteadyMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

// ---------------------------------------------------------------------------------------------------------------
Board::Board() {
    TouchBrowser();
    Log(0, "Fleet Board ready");
}

void Board::TouchBrowser() {
    lastBrowserMs.store(SteadyMs(), std::memory_order_relaxed);
}
bool Board::BrowserActive() const {
    int64_t last = lastBrowserMs.load(std::memory_order_relaxed);
    return last > 0 && (SteadyMs() - last) < 5000;
}
void Board::UpdateWorkFlags() {
    bool work = !runs.empty() || !tests.empty();
    if (!work) for (const auto& j : jobs) if (j.active) { work = true; break; }
    if (!work) for (const auto& kv : mach) if (kv.second.recording) { work = true; break; }
    activeWork.store(work, std::memory_order_relaxed);
    labWatching.store(!labWatch.empty(), std::memory_order_relaxed);
}

void Board::Log(int level, const char* fmt, ...) {
    char b[400]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
    logSeq++;
    log.push_back({logSeq, now, level, b});
    while (log.size() > 300) log.pop_front();
    if (logFn) logFn(b);
}
Place* Board::FindPlace(int id) { for (auto& p : places) if (p.id == id) return &p; return nullptr; }
Job* Board::FindJob(int id) { for (auto& j : jobs) if (j.id == id) return &j; return nullptr; }
Job* Board::JobOfTruck(const std::string& t) { for (auto& j : jobs) for (auto& n : j.trucks) if (n == t) return &j; return nullptr; }
Job* Board::JobOfLoader(const std::string& l) { for (auto& j : jobs) if (!l.empty() && j.loader == l) return &j; return nullptr; }
const MachineView* Board::Mach(const std::string& n) const { auto it = mach.find(n); return it == mach.end() ? nullptr : &it->second; }

// ---------------------------------------------------------------------------------------------------------------
// the tick
std::vector<Controls> Board::Tick(const Snapshot& snap) {
    std::lock_guard<std::mutex> l(mu);
    double dt = Cl(snap.t - now, 0, 0.5); (void)dt;
    now = snap.t; seated = snap.seated;
    if (host != snap.host) { host = snap.host; Log(1, host ? "this game drives the site again" : "a guest's game: the board watches, the host's game drives"); }
    for (const Obs& o : snap.m) {
        if (IsPart(o.name)) continue;
        MachineView& mv = mach[o.name];
        if (mv.seen < 0) mv.prevP = o.p, mv.prevT = now;
        mv.o = o; mv.seen = now;
        if (now - mv.prevT >= 0.25) {   // speed and way of travel from where it went, for machines the game gives no speed for
            V2 d = o.p - mv.prevP; double dd = Len(d), tt = now - mv.prevT;
            double hh = o.headingKnown ? o.h : (mv.hMotionKnown ? mv.hMotion : HeadingOf(d));
            mv.vEst = dd / tt * (Dot(d, Dir(hh)) >= 0 ? 1 : -1);
            if (dd > 0.4) { mv.hMotion = HeadingOf(d); mv.hMotionKnown = true; }
            mv.prevP = o.p; mv.prevT = now;
        }
        if (!o.vKnown) mv.o.v = mv.vEst;
        if (!o.headingKnown && mv.hMotionKnown) mv.o.h = mv.hMotion;   // shown on the map; never driven by this
        if (mv.trail.empty() || Dist(mv.trail.back(), o.p) > 3) { mv.trail.push_back(o.p); if (mv.trail.size() > 700) mv.trail.erase(mv.trail.begin(), mv.trail.begin() + 100); }
        if (mv.recording && (mv.rec.empty() || Dist(mv.rec.back(), o.p) > 4)) mv.rec.push_back(o.p);
    }
    for (auto it = mach.begin(); it != mach.end();) { if (now - it->second.seen > 10 || it->second.seen > now + 1) it = mach.erase(it); else ++it; }
    if (graphDirty) BuildGraph();
    BuildPathSamples();

    std::vector<Controls> out;
    for (auto& kv : runs) {
        TruckRun& r = kv.second;
        const MachineView* m = Mach(r.name);
        Controls c; c.name = r.name;
        if (!m || now - m->seen > 1) {
            if (r.st != Run::Idle) r.why = "not on the site";
            r.controlling = false; continue;
        }
        StepTruck(r, *m, c);
        if (!host) { r.controlling = false; r.releaseOnce = false; continue; }
        if (r.controlling) out.push_back(c);
        else if (r.releaseOnce) { Controls z; z.name = r.name; z.brake = 1; z.park = 1; out.push_back(z); r.releaseOnce = false; }
    }
    for (auto it = tests.begin(); it != tests.end();) {   // hand tests from the controls lab
        Test& t = it->second; const MachineView* m = Mach(it->first);
        auto rn = runs.find(it->first);
        bool stop = !m || !host || (it->first == seated) || (rn != runs.end() && rn->second.controlling);
        if (!stop && now < t.until) { out.push_back(t.c); ++it; continue; }
        Controls z; z.name = it->first; z.brake = 1; z.park = 1; if (m && host) out.push_back(z);
        if (m && !t.done) {
            V2 d = m->o.p - t.p0; double along = t.hKnown ? Dot(d, Dir(t.h0)) : 0;
            std::string r;
            char buf[200];
            if (t.what == "creep" || t.what == "back")
                snprintf(buf, sizeof buf, "moved %.2f m (%.2f m %s)", Len(d), std::fabs(along), along >= 0 ? "forward" : "backward"), r = buf;
            else if (t.what == "left" || t.what == "right")
                snprintf(buf, sizeof buf, "hinge went from %.1f to %.1f degrees (left is +)", t.g0 / DEG, m->o.g / DEG), r = buf;
            else
                snprintf(buf, sizeof buf, m->o.bedKnown ? "body went from %.1f to %.1f degrees" : "the body angle is not known here", t.bed0, m->o.bedDeg), r = buf;
            Log(stop && now < t.until ? 1 : 0, "test %s on %s%s: %s", t.what.c_str(), it->first.c_str(), stop && now < t.until ? " (cut short)" : "", r.c_str());
            t.done = true;
        }
        it = tests.erase(it);
    }
    for (auto it = runs.begin(); it != runs.end();)   // runs of trucks taken off every job, once their brakes are on
        if (it->second.job == 0 && !it->second.releaseOnce && (it->second.st == Run::Idle || it->second.st == Run::Parked) && !it->second.controlling) it = runs.erase(it); else ++it;
    UpdateWorkFlags();
    return out;
}

void Board::BuildPathSamples() {
    samples.clear();
    for (const auto& kv : runs) {
        const TruckRun& r = kv.second;
        if (r.path.pts.size() < 2 || !(r.st == Run::ToLoad || r.st == Run::ToDump || r.st == Run::ToPark)) continue;
        PathSample& ps = samples[kv.first];
        const auto& pts = r.path.pts;
        double L = r.path.Length();
        // incremental walk along pts instead of O(N) Path::At from index 1 per sample
        size_t idx = 1;
        double s0 = r.s;
        if (s0 > 0 && pts.size() > 4) {
            auto it = std::lower_bound(pts.begin() + 1, pts.end(), s0, [](const PathPt& pt, double val) { return pt.s < val; });
            idx = (size_t)(it - pts.begin());
            if (idx >= pts.size()) idx = pts.size() - 1;
        }
        auto evalAt = [&](double s) -> std::pair<V2, V2> {
            if (s <= 0) {
                V2 d = pts[1].p - pts[0].p; double l = Len(d);
                return {pts[0].p, l > 1e-6 ? d * (1.0 / l) : V2{0, 0}};
            }
            if (s >= L) {
                V2 d = pts.back().p - pts[pts.size() - 2].p; double l = Len(d);
                return {pts.back().p, l > 1e-6 ? d * (1.0 / l) : V2{0, 0}};
            }
            while (idx + 1 < pts.size() && pts[idx].s < s) idx++;
            const PathPt &a = pts[idx - 1], &b = pts[idx];
            double ds = b.s - a.s;
            double k = ds > 1e-9 ? (s - a.s) / ds : 0;
            V2 d = b.p - a.p; double l = Len(d);
            return {a.p + d * k, l > 1e-6 ? d * (1.0 / l) : V2{0, 0}};
        };
        double minX = 1e30, maxX = -1e30, minZ = 1e30, maxZ = -1e30;
        for (int i = 0; i < 21; i++) {
            double s = r.s + i * 2.0;
            if (s > L) break;
            auto [pt, dir] = evalAt(s);
            ps.pts[ps.count] = pt;
            ps.dirs[ps.count] = dir;
            ps.count++;
            if (pt.x < minX) minX = pt.x;
            if (pt.x > maxX) maxX = pt.x;
            if (pt.z < minZ) minZ = pt.z;
            if (pt.z > maxZ) maxZ = pt.z;
        }
        ps.minX = minX; ps.maxX = maxX; ps.minZ = minZ; ps.maxZ = maxZ;
    }
}

// the controls lab's hand test: two seconds of one input, then the brakes; the log says what changed
std::string Board::StartTest(const std::string& name, const std::string& what) {
    const MachineView* m = Mach(name);
    if (!m) return "no such machine";
    if (!host) return "only the host's game drives machines";
    if (!m->o.drivable) return "the board cannot drive this machine";
    if (name == seated) return "you are in it: get out first";
    auto rn = runs.find(name);
    if (rn != runs.end() && (rn->second.controlling || rn->second.st != Run::Idle)) return "it is running a job: stop it first";
    double drive = 0, steer = 0, tip = 0;
    if (what == "creep") drive = 0.35; else if (what == "back") drive = -0.35;
    else if (what == "left") steer = -0.6; else if (what == "right") steer = 0.6;
    else if (what == "tip") tip = 1; else if (what == "lower") tip = -1;
    else return "what: creep, back, left, right, tip or lower";
    if (drive != 0)
        for (auto& kv : mach) {
            if (kv.first == name || IsPart(kv.first) || now - kv.second.seen > 1) continue;
            if (Dist(kv.second.o.p, m->o.p) < 10) return kv.first + " is within 10 m: move it first";
        }
    Test t; t.what = what; t.t0 = now; t.until = now + (tip != 0 ? 3 : 2);
    t.c.name = name; t.c.drive = drive; t.c.steer = steer; t.c.tip = tip;
    t.p0 = m->o.p; t.h0 = m->o.h; t.hKnown = m->o.headingKnown || m->hMotionKnown; t.g0 = m->o.g; t.bed0 = m->o.bedDeg; t.bedKnown = m->o.bedKnown;
    tests[name] = t;
    Log(0, "test %s on %s: %s for %.0f s", what.c_str(), name.c_str(), drive != 0 ? "throttle" : steer != 0 ? "steering" : "body", t.until - now);
    return "";
}

void Board::StopRun(TruckRun& r, const char* why) {
    ReleaseLocks(r, true); ReleaseGoal(r); ReleaseLeaving(r);
    if (r.controlling) r.releaseOnce = true;
    r.controlling = false; r.st = Run::Idle; r.why = why; r.path = Path(); r.s = 0; r.yielding = false; r.waitingFor.clear();
}
void Board::ReleaseGoal(TruckRun& r) {
    if (!r.holdsGoal) return;
    auto it = goalLock.find(r.goal);
    if (it != goalLock.end() && it->second == r.name) goalLock.erase(it);
    r.holdsGoal = false;
}
void Board::ReleaseLeaving(TruckRun& r) {
    if (!r.leaving) return;
    auto it = goalLock.find(r.leaving);
    if (it != goalLock.end() && it->second == r.name) goalLock.erase(it);
    r.leaving = 0;
}
void Board::StartLeg(TruckRun& r, const MachineView& m, Run st, int goal, const char* why) {
    const Place* p = FindPlace(goal);
    ReleaseLocks(r, true);
    if (goal != r.goal || st == Run::ToPark) {
        // leaving a load or dump place: its turn there is kept until it is clear of the place (it may have to turn
        // round there first), so the next truck does not drive into the space it turns in
        if (r.holdsGoal && (r.st == Run::Loading || r.st == Run::Lowering || r.st == Run::Tipping)) { ReleaseLeaving(r); r.leaving = r.goal; r.holdsGoal = false; }
        else ReleaseGoal(r);
    }
    if (!p) { r.st = Run::Idle; r.why = "no place to drive to"; return; }
    r.path = Route(m.o.p, m.o.h, *p); r.s = 0; r.goal = goal; r.st = st; r.t0 = now; r.stuckT = 0;
    r.lastMoveT = now; r.lastMoveP = m.o.p; r.iv = 0; r.why = why;
    Log(0, "%s: %s %s (%.0f m%s)", r.name.c_str(), why, p->name.c_str(), r.path.Length(), r.path.direct ? ", straight across" : " by road");
}

void Board::SpeedTo(TruckRun& r, double v, double want, Controls& c) {
    if (want <= 0.05) { c.drive = 0; c.brake = std::fabs(v) > 0.05 ? 1 : 0.7; r.iv = 0; return; }
    if (v < -0.3) { c.drive = 0; c.brake = 0.8; r.iv = 0; return; }   // rolling back: stop first
    double e = want - v; r.iv = Cl(r.iv + e * 0.3 / 60, -0.4, 0.4);
    double u = 0.12 * want + 0.45 * e + r.iv;
    if (u < 0) { c.drive = 0; c.brake = Cl(-u * 1.2, 0, 1); r.iv *= 0.97; }
    else { c.drive = Cl(u, 0, 1); c.brake = 0; }
}

// what is in the way ahead on the route: the speed that still stops `keepDist` short of it. Every machine counts
// with its whole body (nose, hinge, tail), so one swinging round in front of a truck is seen, not just its nose.
double Board::ObstacleLimit(TruckRun& r, const MachineView& m, std::string& what) {
    double lim = 1e9; const double LOOK = 45; std::string by;
    constexpr double COARSE_R2 = (45.0 + 18.0) * (45.0 + 18.0);
    Geometry mine = GeometryOf(m.o.kind);
    V2 mDir = Dir(m.o.h), mLeft = Left(m.o.h);
    // two trucks that each wait for the other: the one first in name order goes on, slowly, with a hard 3 m stop
    bool mutual = false;
    if (!r.blockedBy.empty() && now - r.blockedSince > 2.5) {
        auto it = runs.find(r.blockedBy);
        if (it != runs.end() && it->second.blockedBy == r.name && now - it->second.blockedSince > 2.5 && r.name < r.blockedBy) mutual = true;
    }
    for (auto& kv : mach) {
        const MachineView& o = kv.second;
        if (kv.first == r.name || now - o.seen > 1) continue;
        if (DistSq(o.o.p, m.o.p) > COARSE_R2) continue;
        bool person = o.o.kind == Kind::Person;
        V2 body[4]; int nb = 1; body[0] = o.o.p;
        if (!person && o.o.kind != Kind::Other) {
            Geometry G = GeometryOf(o.o.kind);
            double hr = o.o.h - o.o.g; V2 oDir = Dir(o.o.h), rDir = Dir(hr);
            V2 hinge = o.o.p - oDir * G.lf;
            body[nb++] = hinge;
            body[nb++] = hinge - rDir * (G.lr * 0.5 + 1);
            body[nb++] = hinge - rDir * (G.lr + 2.2);
        }
        if (person) {   // someone right beside or under any part of the truck: do not move at all
            V2 hinge = m.o.p - mDir * mine.lf; double hr = m.o.h - m.o.g;
            const V2 own[4] = {m.o.p + mDir * 1.5, m.o.p, hinge, hinge - Dir(hr) * (mine.lr + 2.2)};
            bool close = false;
            for (const V2& q : own) if (DistSq(q, o.o.p) < 16.0) { close = true; break; }
            if (close) { lim = 0; what = "a person"; by = ""; continue; }
        }
        double near = 1e9;
        double maxFx = 6 + 1.5 * std::fabs(m.o.v) + (person ? 4 : 0);
        double maxFy = person ? 3.0 : 2.8;
        double maxLat = person ? 3.2 : 3.0;
        for (int bi = 0; bi < nb; bi++) {
            V2 bp = body[bi];
            double lat = 0, s = r.path.Project(bp, r.s, r.s + LOOK, &lat);
            if (s > r.s + 0.2 && s < r.s + LOOK - 0.1 && std::fabs(lat) <= maxLat) near = std::min(near, s - r.s);
            // and straight ahead of the nose as it points now (it may not be on its route yet, or cutting a bend)
            V2 d = bp - m.o.p; double fx = Dot(d, mDir), fy = Dot(d, mLeft);
            if (fx > 0.2 && fx < maxFx && std::fabs(fy) < maxFy) near = std::min(near, fx);
        }
        if (near > 1e8) continue;
        double gap = near - 1.5;   // our nose is about 1.5 m ahead of our position
        double keep = person ? set.keepDist + 4 : set.keepDist;
        if (mutual && kv.first == r.blockedBy) keep = 3;
        double v = gap < keep ? 0 : std::sqrt(2 * 0.9 * (gap - keep));
        if (v < lim) { lim = v; what = person ? "a person" : kv.first; by = person ? "" : kv.first; }
    }
    // crossings and merges: where another truck's route comes within 3.8 m of ours in the next 40 m, whichever gets
    // there later gives way (equal: the name later in order), stopping short of the crossing
    auto mySampIt = samples.find(r.name);
    if (mySampIt != samples.end() && mySampIt->second.count > 1) {
        const PathSample& ms = mySampIt->second;
        constexpr double CROSS_R2 = 3.8 * 3.8;
        double vm = std::max(std::fabs(m.o.v), 1.5);
        for (auto& kv : runs) {
            const TruckRun& o = kv.second;
            if (kv.first == r.name || o.path.pts.size() < 2 || !(o.st == Run::ToLoad || o.st == Run::ToDump || o.st == Run::ToPark)) continue;
            const MachineView* om = Mach(kv.first); if (!om || now - om->seen > 1) continue;
            if (DistSq(om->o.p, m.o.p) > 90.0 * 90.0) continue;
            auto oSampIt = samples.find(kv.first);
            if (oSampIt == samples.end() || oSampIt->second.count == 0) continue;
            const PathSample& os = oSampIt->second;
            // AABB reject before checking 20x21 pairs
            if (ms.maxX + 3.8 < os.minX || os.maxX + 3.8 < ms.minX ||
                ms.maxZ + 3.8 < os.minZ || os.maxZ + 3.8 < ms.minZ) continue;
            double vo = std::max(std::fabs(om->o.v), 1.5);
            bool found = false;
            for (int ia = 1; ia < ms.count && !found; ia++) {
                V2 pm = ms.pts[ia], dm = ms.dirs[ia];
                double a = ia * 2.0;
                for (int ib = 0; ib < os.count; ib++) {
                    if (DistSq(pm, os.pts[ib]) > CROSS_R2) continue;
                    // the same way along the same road is following, not crossing: the body check handles it
                    V2 dd = os.dirs[ib];
                    if (LenSq(dm) > 0.01 && LenSq(dd) > 0.01 && std::fabs(Dot(dm, dd)) > 0.85) continue;   // parallel / oncoming: keep checking ahead for a real crossing
                    double b = ib * 2.0;
                    double tm = a / vm, to = b / vo;
                    bool yield = to < tm - 0.5 || (std::fabs(to - tm) <= 0.5 && r.name > kv.first);
                    if (o.held.size() && r.held.empty() && std::fabs(to - tm) < 2) yield = true;
                    if (yield) {
                        double gap = a - 1.5 - 3.8, keep = 2;
                        double v = gap < keep ? 0 : std::sqrt(2 * 0.9 * (gap - keep));
                        if (v < lim) { lim = v; what = kv.first + " (crossing)"; by = kv.first; }
                    }
                    found = true; break;
                }
            }
        }
    }
    if (lim < 0.3 && !by.empty()) { if (r.blockedBy != by) { r.blockedBy = by; r.blockedSince = now; } }
    else r.blockedBy.clear();
    return lim;
}

// drive along the path, stopping at sStop (path metres). Returns the metres left to sStop.
double Board::Follow(TruckRun& r, const MachineView& m, double sStop, Controls& c, double vmax, double* outLat) {
    Geometry G = GeometryOf(m.o.kind);
    const Path& P = r.path; double L = P.Length(), v = m.o.v;
    double lat = 0; r.s = P.Project(m.o.p, std::max(0.0, r.s - 3), r.s + 25, &lat);
    if (outLat) *outLat = lat;
    double Ld = Cl(4.5 + 1.1 * std::fabs(v), 5.0, 13.0);
    V2 T;
    if (r.s + Ld <= L || P.pts.size() < 2) T = P.At(r.s + Ld);
    else {   // past the end: aim along the last stretch, so it arrives straight
        V2 a = P.pts[P.pts.size() - 2].p, b = P.pts.back().p; double l = Dist(a, b);
        V2 d = l > 1e-6 ? (b - a) * (1 / l) : Dir(m.o.h);
        T = b + d * (r.s + Ld - L);
    }
    V2 d = T - m.o.p; double ly = Dot(d, Left(m.o.h)), lx = Dot(d, Dir(m.o.h));
    double k = 2 * ly / std::max(1.0, ly * ly + lx * lx);
    if (lx < 0) k = ly >= 0 ? 0.5 : -0.5;   // the aim is behind: turn round as tight as it goes
    double g = GammaFor(k, G);
    c.steer = Cl(-g / G.gmax, -1, 1);
    double left = sStop - r.s;
    double vCurve = std::sqrt(1.3 / std::max(std::fabs(k), 1e-3));
    double vStop = std::sqrt(2 * 0.9 * std::max(0.0, left - 0.4));
    double want = std::min({vmax, vCurve, vStop});
    if (std::fabs(m.o.g - g) > 20 * DEG && std::fabs(v) < 1.0) want = std::min(want, 0.6);   // let the hinge come round
    if (left < 0.4) want = 0;
    SpeedTo(r, v, want, c);
    return left;
}

void Board::StepTruck(TruckRun& r, const MachineView& m, Controls& c) {
    Job* j = FindJob(r.job);
    if (!j || !j->active) {
        if (r.st != Run::Idle && r.st != Run::Parked && r.st != Run::ToPark) StopRun(r, j ? "job stopped" : "no job");
        if (r.st != Run::ToPark) { r.controlling = false; return; }
    }
    if (!m.o.drivable || !m.o.headingKnown) { r.controlling = false; r.why = "the board cannot drive this machine (no pose for its kind)"; return; }
    if (m.o.name == seated && !set.driveWhileSeated) { r.controlling = false; r.why = "you are driving it: the board waits"; return; }
    r.controlling = true;
    if (j && j->paused && r.st != Run::ToPark) { c.brake = 1; c.park = std::fabs(m.o.v) < 0.1 ? 1 : 0; r.why = "paused"; return; }

    double vmaxRoad = set.maxSpeed / 3.6, vmaxLane = set.laneSpeed / 3.6;
    switch (r.st) {
    case Run::Idle:
        if (!j) { r.controlling = false; return; }
        // trucks set off one at a time, a few seconds apart, so a row of them does not all pull out at once
        if (now - lastSetOff < 4) { c.brake = 1; r.why = "waiting to set off"; return; }
        lastSetOff = now;
        if (r.loaded) StartLeg(r, m, Run::ToDump, j->dump, "loaded, to");
        else StartLeg(r, m, Run::ToLoad, j->load, "empty, to");
        if (r.cycleStart < 0) r.cycleStart = now;
        c.brake = 1; return;
    case Run::ToLoad: case Run::ToDump: case Run::ToPark: {
        double L = r.path.Length(), sStop = L;
        r.yielding = false; r.waitingFor.clear();
        if (r.leaving) { const Place* lp = FindPlace(r.leaving); if (!lp || (Dist(m.o.p, lp->p) > 30 && r.s > 15) || r.s > 60) ReleaseLeaving(r); }
        const Place* gp = FindPlace(r.goal);
        if (!gp) { StopRun(r, "its place was deleted"); return; }
        // whose turn at the place: one truck at a time at a load or dump place
        if (r.st != Run::ToPark && !r.holdsGoal) {
            auto it = goalLock.find(r.goal);
            bool free = it == goalLock.end();
            if (!free) {   // a turn left by a truck that is not going there any more frees itself
                auto o = runs.find(it->second);
                bool stale = o == runs.end() || o->second.st == Run::Idle || (o->second.goal != r.goal && o->second.leaving != r.goal);
                if (stale) { goalLock.erase(it); free = true; }
            }
            if (free) { goalLock[r.goal] = r.name; r.holdsGoal = true; }
            else {
                double hold = L - set.waitDist;
                // wait on the road, in its lane, short of where it leaves the road for the place
                if (r.path.sOffRoad > 0 && L - r.path.sOffRoad < 80) hold = std::min(hold, r.path.sOffRoad - 10);
                for (auto& sp : r.path.spans) if (sp.s1 > hold - 10 && sp.s0 < L) hold = std::min(hold, sp.s0 - set.holdDist);
                if (hold < sStop) { sStop = std::max(hold, r.s); r.waitingFor = "waiting its turn at " + gp->name + " (" + it->second + " is there)"; }
            }
        }
        // one-lane sections ahead
        ReleaseLocks(r, false);
        for (size_t i = 0; i < r.path.spans.size(); i++) {
            const Span& sp = r.path.spans[i];
            if (sp.s1 < r.s || r.held.count(sp.sec)) continue;
            if (sp.s0 - r.s > set.holdDist + 30) break;
            if (!TryChain(r, i)) {
                double hold = std::max(r.s, sp.s0 - set.holdDist);
                if (hold < sStop) {
                    sStop = hold; r.yielding = true;
                    std::string who; for (auto& u : locks[sp.sec].users) who += (who.empty() ? "" : ", ") + u;
                    r.waitingFor = "giving way on a one-lane road (" + who + " coming)";
                }
            }
            break;
        }
        // speed: slower on one-lane stretches, and what is ahead
        double vmax = vmaxRoad;
        for (auto& sp : r.path.spans) if (r.s > sp.s0 - 5 && r.s < sp.s1) vmax = vmaxLane;
        std::string what; double vObs = ObstacleLimit(r, m, what);
        // held up by a truck that waits for the turn this one has (at the place it leaves, or the place both go to):
        // that truck is in front, so it goes first
        if (!r.blockedBy.empty() && now - r.blockedSince > 5) {
            auto o = runs.find(r.blockedBy);
            if (o != runs.end() && !o->second.holdsGoal && (o->second.st == Run::ToLoad || o->second.st == Run::ToDump)) {
                TruckRun& ot = o->second;
                if (r.leaving && ot.goal == r.leaving) { Log(1, "%s: lets %s go first", r.name.c_str(), ot.name.c_str()); ReleaseLeaving(r); r.blockedSince = now; }
                else if (r.holdsGoal && ot.goal == r.goal) {
                    Log(1, "%s: lets %s go first to %s", r.name.c_str(), ot.name.c_str(), gp->name.c_str());
                    r.holdsGoal = false; goalLock[r.goal] = ot.name; ot.holdsGoal = true; r.blockedSince = now;
                }
            }
        }
        if (vObs < vmax) { vmax = vObs; if (vObs < 0.5 && r.waitingFor.empty()) r.waitingFor = "waiting: " + what + " in the way"; }
        // held up by its own job's loader: the loader may be waiting for this very truck, so say so plainly
        {
            Job* oj = FindJob(r.job);
            bool own = oj && !oj->loader.empty() && vObs < 0.5 && what == oj->loader;
            if (!own) { r.ownLoaderSince = -1; r.ownLoaderSaid = false; }
            else {
                if (r.ownLoaderSince < 0) r.ownLoaderSince = now;
                if (now - r.ownLoaderSince > 20) {
                    const Place* lp = FindPlace(oj->load);
                    r.waitingFor = "waiting for " + oj->loader + " to clear the way to " + (lp ? lp->name : std::string("the load spot")) + ": if it lasts, move the load spot further from the dig";
                    if (!r.ownLoaderSaid) { r.ownLoaderSaid = true; Log(1, "%s: %s stands in its way to %s; move the load spot if this lasts", r.name.c_str(), oj->loader.c_str(), lp ? lp->name.c_str() : "the load spot"); }
                }
            }
        }
        double lat = 0;
        double left = Follow(r, m, sStop, c, vmax, &lat);
        if (std::fabs(lat) > (r.s < 20 ? 16 : 9)) { Log(1, "%s: %.0f m off its route: a new route", r.name.c_str(), std::fabs(lat)); StartLeg(r, m, r.st, r.goal, "off its route, again to"); return; }
        // stuck: asked to drive but going nowhere
        if (Dist(m.o.p, r.lastMoveP) > 1.0) { r.lastMoveP = m.o.p; r.lastMoveT = now; }
        bool trying = c.drive > 0.25;
        if (!trying) r.lastMoveT = std::max(r.lastMoveT, now - 1);
        if (trying && now - r.lastMoveT > 20) { r.st = Run::Blocked; r.t0 = now; r.why = "stuck: it does not move"; Log(2, "%s: stuck, it does not move (retries in 30 s)", r.name.c_str()); c.drive = 0; c.brake = 1; return; }
        r.why = !r.waitingFor.empty() ? r.waitingFor : std::string(RunName(r.st)) + " " + gp->name;
        bool there = r.s >= L - 0.8 && left < 0.8 && std::fabs(m.o.v) < 0.25 && (r.holdsGoal || r.st == Run::ToPark);
        if (there) {
            c.drive = 0; c.brake = 1; c.park = 1; r.t0 = now;
            if (r.st == Run::ToLoad) { r.st = Run::Loading; r.bucketsIn = 0; r.loaded = false; r.sendNow = false; r.kgAtLoad = m.o.kg; Log(0, "%s: at %s, ready for loading", r.name.c_str(), gp->name.c_str()); }
            else if (r.st == Run::ToDump) { r.st = Run::Tipping; Log(0, "%s: at %s, tipping", r.name.c_str(), gp->name.c_str()); }
            else { r.st = Run::Parked; r.why = "parked at " + gp->name; ReleaseLocks(r, false); }
        }
        return; }
    case Run::Loading: {
        c.brake = 1; c.park = 1;
        int want = j ? j->buckets : 0;
        bool byKg = j && j->truckKg > 0 && m.o.kgKnown && m.o.kg >= j->truckKg;
        r.why = j && !j->loader.empty() ? "loading: " + std::to_string(r.bucketsIn) + " of " + std::to_string(want) + " buckets" : "waiting for Send (loaded by hand)";
        if (r.loaded || r.sendNow || byKg) {
            r.loaded = true; r.sendNow = false;
            if (j) StartLeg(r, m, Run::ToDump, j->dump, "loaded, to");
        }
        return; }
    case Run::Tipping: case Run::Lowering: {
        c.brake = 1; c.park = 1; double T = now - r.t0;
        if (r.st == Run::Tipping) {
            bool up = m.o.bedKnown ? m.o.bedDeg >= set.tipDeg : T > set.tipSeconds;
            if (up && r.upAt < 0) r.upAt = now;                       // tipped: hold it up a moment to run out
            c.tip = r.upAt < 0 ? 1 : 0;
            if ((r.upAt >= 0 && now - r.upAt > 2.5) || T > set.tipSeconds * 2.5) { r.st = Run::Lowering; r.t0 = now; r.upAt = -1; c.tip = -1; }
            r.why = "tipping";
        } else {
            c.tip = -1; r.why = "lowering the body";
            bool down = m.o.bedKnown ? m.o.bedDeg < 1.5 && T > 1 : T > set.tipSeconds;
            if (down || T > set.tipSeconds * 2.5) {
                c.tip = 0; r.loads++; r.loaded = false;
                if (r.cycleStart >= 0) r.lastCycle = now - r.cycleStart;
                r.cycleStart = now;
                Log(0, "%s: load %d dumped%s", r.name.c_str(), r.loads, r.lastCycle > 0 ? "" : "");
                if (j) StartLeg(r, m, Run::ToLoad, j->load, "empty, to");
            }
        }
        return; }
    case Run::Parked:   // brake and park for a moment, then the controls are the player's again
        if (now - r.t0 < 1.0) { c.brake = 1; c.park = 1; } else r.controlling = false;
        return;
    case Run::Blocked:
        c.brake = 1;
        if (now - r.t0 > 30) { int goal = r.goal; Run back = r.loaded ? Run::ToDump : Run::ToLoad; StartLeg(r, m, back, goal, "trying again:"); }
        return;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// the loader link
int Board::LoaderOrder(const char* loader, FleetLoaderOrder* out) {
    if (!loader || !out) return 0;
    std::lock_guard<std::mutex> l(mu);
    Job* j = JobOfLoader(loader);
    const Place* dig = j ? FindPlace(j->dig) : nullptr;
    if (!j || !dig) return 0;
    LoaderRun& lr = loaders[loader]; lr.name = loader; lr.job = j->id;
    memset(out, 0, sizeof *out);
    out->version = FLEET_LINK_VERSION; out->order_version = lr.orderVersion;
    out->active = j->active && !j->paused && host && !(seated == loader && !set.driveWhileSeated);
    snprintf(out->job, sizeof out->job, "%s", j->name.c_str());
    out->dig_x = dig->p.x; out->dig_z = dig->p.z; out->dig_heading = dig->h; out->has_grade = dig->hasGrade; out->grade_y = dig->grade;
    if (const Place* lp = FindPlace(j->load)) { out->load_x = lp->p.x; out->load_z = lp->p.z; out->load_heading = lp->h; }
    out->buckets_per_truck = j->buckets;
    for (auto& t : j->trucks) {
        if (out->truck_count >= FLEET_MAX_TRUCKS) break;
        FleetLoaderTruck& ft = out->trucks[out->truck_count++];
        snprintf(ft.name, sizeof ft.name, "%s", t.c_str());
        auto it = runs.find(t);
        ft.ready = it != runs.end() && it->second.st == Run::Loading && !it->second.loaded;
        ft.buckets_wanted = it != runs.end() ? std::max(0, j->buckets - it->second.bucketsIn) : j->buckets;
    }
    return 1;
}
void Board::LoaderReport(const char* loader, const FleetLoaderReport* rep) {
    if (!loader || !rep) return;
    std::lock_guard<std::mutex> l(mu);
    LoaderRun& lr = loaders[loader]; lr.name = loader;
    std::string prevProblem = lr.rep.problem;
    lr.rep = *rep; lr.rep.state[sizeof lr.rep.state - 1] = 0; lr.rep.done_truck[sizeof lr.rep.done_truck - 1] = 0;
    lr.rep.loading[sizeof lr.rep.loading - 1] = 0; lr.rep.problem[sizeof lr.rep.problem - 1] = 0; lr.repT = now;
    if (lr.rep.loading[0]) { auto it = runs.find(lr.rep.loading); if (it != runs.end() && it->second.st == Run::Loading) it->second.bucketsIn = lr.rep.buckets_in; }
    if (lr.rep.done_truck[0]) {
        auto it = runs.find(lr.rep.done_truck);
        if (it != runs.end() && it->second.st == Run::Loading) { it->second.loaded = true; Log(0, "%s: %s is full, sent on", loader, lr.rep.done_truck); }
    }
    if (lr.rep.problem[0] && prevProblem != lr.rep.problem) Log(2, "%s: %s", loader, lr.rep.problem);
}
std::string Board::LoaderStatus(const Job& j) const {
    if (j.loader.empty()) return "no loader: load the trucks yourself and press Send";
    auto it = loaders.find(j.loader);
    if (it == loaders.end() || it->second.repT < 0) return "Steady Loader has not answered yet";
    if (now - it->second.repT > 3) return "Steady Loader is not answering (is it installed and on?)";
    std::string s = it->second.rep.state;
    if (it->second.rep.problem[0]) s += std::string(": ") + it->second.rep.problem;
    return s;
}

// ---------------------------------------------------------------------------------------------------------------
// the plan and the browser
static double DegOut(double rad) { return Wrap(rad) / DEG; }
Json Board::PlaceJ(const Place& p) const {
    Json o = Json::Obj();
    o.Set("id", p.id); o.Set("kind", PlaceKindName(p.kind)); o.Set("name", p.name);
    o.Set("x", p.p.x); o.Set("z", p.p.z); o.Set("h", DegOut(p.h));
    o.Set("grade", p.hasGrade ? Json(p.grade) : Json());
    return o;
}
Json Board::RoadJ(const Road& r) const {
    Json o = Json::Obj(); o.Set("id", r.id); o.Set("name", r.name); o.Set("oneLane", r.oneLane);
    Json pts = Json::Arr(); for (auto& p : r.pts) { Json q = Json::Arr(); q.Push(p.x); q.Push(p.z); pts.Push(q); }
    o.Set("pts", pts); return o;
}
Json Board::JobJ(const Job& j) const {
    Json o = Json::Obj(); o.Set("id", j.id); o.Set("name", j.name); o.Set("loader", j.loader);
    o.Set("dig", j.dig); o.Set("load", j.load); o.Set("dump", j.dump); o.Set("buckets", j.buckets); o.Set("truckKg", j.truckKg);
    Json t = Json::Arr(); for (auto& n : j.trucks) t.Push(n); o.Set("trucks", t);
    o.Set("active", j.active); o.Set("paused", j.paused);
    return o;
}
Json Board::SettingsJ() const {
    Json o = Json::Obj();
    o.Set("maxSpeed", set.maxSpeed); o.Set("laneSpeed", set.laneSpeed); o.Set("keepDist", set.keepDist);
    o.Set("holdDist", set.holdDist); o.Set("waitDist", set.waitDist); o.Set("tipSeconds", set.tipSeconds);
    o.Set("tipDeg", set.tipDeg); o.Set("laneOffset", set.laneOffset); o.Set("driveWhileSeated", set.driveWhileSeated);
    return o;
}
void Board::ReadSettings(const Json& j) {
    auto num = [&](const char* k, double& v, double lo, double hi) { if (j.Has(k) && j[k].t == Json::NUM) v = Cl(j[k].n, lo, hi); };
    num("maxSpeed", set.maxSpeed, 3, 50); num("laneSpeed", set.laneSpeed, 3, 50); num("keepDist", set.keepDist, 3, 40);
    num("holdDist", set.holdDist, 6, 60); num("waitDist", set.waitDist, 12, 120); num("tipSeconds", set.tipSeconds, 2, 60);
    num("tipDeg", set.tipDeg, 10, 70); num("laneOffset", set.laneOffset, 0, 5);
    if (j.Has("driveWhileSeated")) set.driveWhileSeated = j["driveWhileSeated"].Bool();
}
std::string Board::PlanJson() {
    TouchBrowser();
    std::vector<Place> pl; std::vector<Road> rd; std::vector<Job> jb; Settings st; int nid = 1;
    {
        std::lock_guard<std::mutex> l(mu);
        pl = places; rd = roads; jb = jobs; st = set; nid = nextId;
    }
    Json o = Json::Obj(); o.Add("fleetBoardPlan", 1); o.Add("nextId", nid);
    Json a = Json::Arr(); for (auto& p : pl) a.Push(PlaceJ(p)); o.Add("places", std::move(a));
    Json b = Json::Arr(); for (auto& r : rd) b.Push(RoadJ(r)); o.Add("roads", std::move(b));
    Json c = Json::Arr(); for (auto& j : jb) { Json x = JobJ(j); x.Set("active", false); x.Set("paused", false); c.Push(std::move(x)); } o.Add("jobs", std::move(c));
    Json s = Json::Obj();
    s.Add("maxSpeed", st.maxSpeed); s.Add("laneSpeed", st.laneSpeed); s.Add("keepDist", st.keepDist);
    s.Add("holdDist", st.holdDist); s.Add("waitDist", st.waitDist); s.Add("tipSeconds", st.tipSeconds);
    s.Add("tipDeg", st.tipDeg); s.Add("laneOffset", st.laneOffset); s.Add("driveWhileSeated", st.driveWhileSeated);
    o.Add("settings", std::move(s));
    return o.Dump();
}
bool Board::LoadPlan(const std::string& text, std::string* err) {
    Json j; if (!Json::Parse(text, j, err)) return false;
    if (!j.Has("fleetBoardPlan")) { if (err) *err = "not a Fleet Board plan"; return false; }
    Json cmd = Json::Obj(); cmd.Set("op", "plan.load"); cmd.Set("plan", j);
    Json r = Command(cmd);
    if (!r["ok"].Bool() && err) *err = r["error"].Str();
    return r["ok"].Bool();
}

std::string Board::State(bool full, int sinceLogSeq) {
    TouchBrowser();
    // Copy lightweight state snapshot under Board::mu, then serialize lock-free so web polls never stall the game thread.
    struct MachSnap {
        std::string name; Kind kind; V2 p; double y; bool hAvail, hKnown; double h, g, v;
        bool kgKnown; double kg; bool bedKnown; double bedDeg; bool drivable, rec; int recLen;
        bool hasRun = false; int runJob = 0; Run runSt = Run::Idle; std::string runWhy;
        int runLoads = 0, runBuckets = 0; bool runYield = false, runDriving = false; double runCycle = 0;
        std::vector<V2> runPath;
        bool hasLoader = false; int loaderJob = 0; std::string loaderStatus; bool hasLoaderRep = false;
        std::string loaderLoading; double loaderBucketKg = 0;
        bool hasCtl = false; int nctl = 0; float ctl[16] = {};
    };
    struct JobSnap { Job j; std::string loaderStatus; int loads = 0; };
    struct SecSnap { int sec, entry; std::vector<std::string> users, waiting; };

    double snapT = 0; bool snapHost = true; std::string snapSeated; int snapLogSeq = 0;
    std::vector<MachSnap> snapM;
    std::vector<JobSnap> snapJobs;
    std::vector<SecSnap> snapSecs;
    std::vector<Place> snapPlaces;
    std::vector<Road> snapRoads;
    std::vector<std::vector<int>> snapRoadSecs;
    Settings snapSet;
    std::vector<LogLine> snapLog;

    {
        std::lock_guard<std::mutex> l(mu);
        if (full && graphDirty) BuildGraph();
        snapT = now; snapHost = host; snapSeated = seated; snapLogSeq = logSeq;
        snapM.reserve(mach.size());
        for (const auto& kv : mach) {
            const MachineView& m = kv.second;
            MachSnap ms;
            ms.name = kv.first; ms.kind = m.o.kind; ms.p = m.o.p; ms.y = m.o.y;
            ms.hAvail = m.o.headingKnown || m.hMotionKnown; ms.hKnown = m.o.headingKnown; ms.h = m.o.h;
            ms.g = m.o.g; ms.v = m.o.v;
            ms.kgKnown = m.o.kgKnown; ms.kg = m.o.kg;
            ms.bedKnown = m.o.bedKnown; ms.bedDeg = m.o.bedDeg;
            ms.drivable = m.o.drivable; ms.rec = m.recording; ms.recLen = (int)m.rec.size();
            auto it = runs.find(kv.first);
            if (it != runs.end()) {
                const TruckRun& r = it->second;
                ms.hasRun = true; ms.runJob = r.job; ms.runSt = r.st; ms.runWhy = r.why;
                ms.runLoads = r.loads; ms.runBuckets = r.bucketsIn; ms.runYield = r.yielding;
                ms.runDriving = r.controlling; ms.runCycle = r.lastCycle;
                if (!r.path.pts.empty() && r.st != Run::Loading && r.st != Run::Tipping && r.st != Run::Lowering && r.st != Run::Parked) {
                    double last = -1e9;
                    for (const auto& p : r.path.pts) {
                        bool isLast = (&p == &r.path.pts.back());
                        if (p.s >= r.s - 2 || isLast) {
                            if (p.s - last < 1.5 && !isLast) continue;
                            last = p.s; ms.runPath.push_back(p.p);
                        }
                    }
                }
            }
            if (const Job* jb = JobOfLoader(kv.first)) {
                ms.hasLoader = true; ms.loaderJob = jb->id; ms.loaderStatus = LoaderStatus(*jb);
                auto lit = loaders.find(kv.first);
                if (lit != loaders.end() && lit->second.repT >= 0) {
                    ms.hasLoaderRep = true; ms.loaderLoading = lit->second.rep.loading; ms.loaderBucketKg = lit->second.rep.bucket_kg;
                }
            }
            if (kv.first == labWatch) {
                ms.hasCtl = true; ms.nctl = m.o.nctl;
                memcpy(ms.ctl, m.o.ctl, sizeof ms.ctl);
            }
            snapM.push_back(std::move(ms));
        }
        snapJobs.reserve(jobs.size());
        for (const auto& jb : jobs) {
            JobSnap js; js.j = jb; js.loaderStatus = LoaderStatus(jb);
            for (const auto& t : jb.trucks) { auto it = runs.find(t); if (it != runs.end()) js.loads += it->second.loads; }
            snapJobs.push_back(std::move(js));
        }
        for (const auto& kv : locks) {
            if (kv.second.users.empty() && kv.second.waiting.empty()) continue;
            SecSnap ss; ss.sec = kv.first; ss.entry = kv.second.entry;
            ss.users.assign(kv.second.users.begin(), kv.second.users.end());
            for (const auto& w : kv.second.waiting) ss.waiting.push_back(w.first);
            snapSecs.push_back(std::move(ss));
        }
        if (full) {
            snapPlaces = places; snapRoads = roads; snapRoadSecs = roadSecs; snapSet = set;
        }
        if (sinceLogSeq < 0) {
            snapLog.assign(log.begin(), log.end());
        } else if (sinceLogSeq < logSeq) {
            for (const auto& ln : log) if (ln.seq > sinceLogSeq) snapLog.push_back(ln);
        }
    }

    // Lock-free JSON serialization
    std::string out;
    out.reserve(full ? 8192 : 2048);
    auto addStr = [&](const std::string& s) { Json::AppendEscaped(s, out); };
    auto addNum = [&](double v) { Json::AppendNum(v, out); };

    out += "{\"t\":"; addNum(snapT);
    out += ",\"host\":"; out += (snapHost ? "true" : "false");
    out += ",\"seated\":"; addStr(snapSeated);
    out += ",\"logSeq\":"; addNum(snapLogSeq);
    if (sinceLogSeq >= 0) out += ",\"logDelta\":true";

    out += ",\"machines\":[";
    for (size_t i = 0; i < snapM.size(); i++) {
        if (i) out += ',';
        const MachSnap& m = snapM[i];
        out += "{\"name\":"; addStr(m.name);
        out += ",\"kind\":"; addStr(KindName(m.kind));
        out += ",\"x\":"; addNum(m.p.x); out += ",\"z\":"; addNum(m.p.z); out += ",\"y\":"; addNum(m.y);
        out += ",\"h\":"; if (m.hAvail) addNum(DegOut(m.h)); else out += "null";
        out += ",\"hKnown\":"; out += (m.hKnown ? "true" : "false");
        out += ",\"g\":"; addNum(m.g / DEG); out += ",\"v\":"; addNum(m.v);
        out += ",\"kg\":"; if (m.kgKnown) addNum(m.kg); else out += "null";
        out += ",\"bed\":"; if (m.bedKnown) addNum(m.bedDeg); else out += "null";
        out += ",\"drivable\":"; out += (m.drivable ? "true" : "false");
        out += ",\"rec\":"; out += (m.rec ? "true" : "false");
        if (m.rec) { out += ",\"recLen\":"; addNum(m.recLen); }
        if (m.hasRun) {
            out += ",\"run\":{\"job\":"; addNum(m.runJob);
            out += ",\"st\":"; addStr(RunName(m.runSt));
            out += ",\"why\":"; addStr(m.runWhy);
            out += ",\"loads\":"; addNum(m.runLoads);
            out += ",\"buckets\":"; addNum(m.runBuckets);
            out += ",\"yield\":"; out += (m.runYield ? "true" : "false");
            out += ",\"driving\":"; out += (m.runDriving ? "true" : "false");
            out += ",\"cycle\":"; addNum(m.runCycle);
            if (!m.runPath.empty()) {
                out += ",\"path\":[";
                for (size_t k = 0; k < m.runPath.size(); k++) {
                    if (k) out += ',';
                    out += '['; addNum(m.runPath[k].x); out += ','; addNum(m.runPath[k].z); out += ']';
                }
                out += ']';
            }
            out += '}';
        }
        if (m.hasLoader) {
            out += ",\"loaderRun\":{\"job\":"; addNum(m.loaderJob);
            out += ",\"status\":"; addStr(m.loaderStatus);
            if (m.hasLoaderRep) {
                out += ",\"loading\":"; addStr(m.loaderLoading);
                out += ",\"bucketKg\":"; addNum(m.loaderBucketKg);
            }
            out += '}';
        }
        if (m.hasCtl) {
            out += ",\"ctl\":[";
            for (int k = 0; k < m.nctl; k++) { if (k) out += ','; addNum((double)m.ctl[k]); }
            out += ']';
        }
        out += '}';
    }
    out += ']';

    out += ",\"jobs\":[";
    for (size_t i = 0; i < snapJobs.size(); i++) {
        if (i) out += ',';
        const Job& jb = snapJobs[i].j;
        out += "{\"id\":"; addNum(jb.id); out += ",\"name\":"; addStr(jb.name); out += ",\"loader\":"; addStr(jb.loader);
        out += ",\"dig\":"; addNum(jb.dig); out += ",\"load\":"; addNum(jb.load); out += ",\"dump\":"; addNum(jb.dump);
        out += ",\"buckets\":"; addNum(jb.buckets); out += ",\"truckKg\":"; addNum(jb.truckKg);
        out += ",\"trucks\":[";
        for (size_t k = 0; k < jb.trucks.size(); k++) { if (k) out += ','; addStr(jb.trucks[k]); }
        out += "],\"active\":"; out += (jb.active ? "true" : "false");
        out += ",\"paused\":"; out += (jb.paused ? "true" : "false");
        out += ",\"loaderStatus\":"; addStr(snapJobs[i].loaderStatus);
        out += ",\"loads\":"; addNum(snapJobs[i].loads);
        out += '}';
    }
    out += ']';

    out += ",\"sections\":[";
    for (size_t i = 0; i < snapSecs.size(); i++) {
        if (i) out += ',';
        out += "{\"sec\":"; addNum(snapSecs[i].sec); out += ",\"entry\":"; addNum(snapSecs[i].entry);
        out += ",\"users\":[";
        for (size_t k = 0; k < snapSecs[i].users.size(); k++) { if (k) out += ','; addStr(snapSecs[i].users[k]); }
        out += "],\"waiting\":[";
        for (size_t k = 0; k < snapSecs[i].waiting.size(); k++) { if (k) out += ','; addStr(snapSecs[i].waiting[k]); }
        out += "]}";
    }
    out += ']';

    if (full) {
        out += ",\"places\":[";
        for (size_t i = 0; i < snapPlaces.size(); i++) {
            if (i) out += ',';
            const Place& p = snapPlaces[i];
            out += "{\"id\":"; addNum(p.id); out += ",\"kind\":"; addStr(PlaceKindName(p.kind));
            out += ",\"name\":"; addStr(p.name); out += ",\"x\":"; addNum(p.p.x); out += ",\"z\":"; addNum(p.p.z);
            out += ",\"h\":"; addNum(DegOut(p.h)); out += ",\"grade\":";
            if (p.hasGrade) addNum(p.grade); else out += "null";
            out += '}';
        }
        out += "],\"roads\":[";
        for (size_t i = 0; i < snapRoads.size(); i++) {
            if (i) out += ',';
            const Road& r = snapRoads[i];
            out += "{\"id\":"; addNum(r.id); out += ",\"name\":"; addStr(r.name);
            out += ",\"oneLane\":"; out += (r.oneLane ? "true" : "false");
            out += ",\"pts\":[";
            for (size_t k = 0; k < r.pts.size(); k++) { if (k) out += ','; out += '['; addNum(r.pts[k].x); out += ','; addNum(r.pts[k].z); out += ']'; }
            out += "],\"secs\":[";
            if (i < snapRoadSecs.size()) {
                for (size_t k = 0; k < snapRoadSecs[i].size(); k++) { if (k) out += ','; addNum(snapRoadSecs[i][k]); }
            }
            out += "]}";
        }
        out += "],\"settings\":{\"maxSpeed\":"; addNum(snapSet.maxSpeed);
        out += ",\"laneSpeed\":"; addNum(snapSet.laneSpeed); out += ",\"keepDist\":"; addNum(snapSet.keepDist);
        out += ",\"holdDist\":"; addNum(snapSet.holdDist); out += ",\"waitDist\":"; addNum(snapSet.waitDist);
        out += ",\"tipSeconds\":"; addNum(snapSet.tipSeconds); out += ",\"tipDeg\":"; addNum(snapSet.tipDeg);
        out += ",\"laneOffset\":"; addNum(snapSet.laneOffset);
        out += ",\"driveWhileSeated\":"; out += (snapSet.driveWhileSeated ? "true" : "false");
        out += '}';
    }

    out += ",\"log\":[";
    for (size_t i = 0; i < snapLog.size(); i++) {
        if (i) out += ',';
        out += "{\"t\":"; addNum(snapLog[i].t); out += ",\"level\":"; addNum(snapLog[i].level);
        out += ",\"text\":"; addStr(snapLog[i].text); out += '}';
    }
    out += "]}";
    return out;
}
std::string Board::Trails() {
    TouchBrowser();
    std::vector<std::pair<std::string, std::vector<V2>>> snap;
    size_t totalPts = 0;
    {
        std::lock_guard<std::mutex> l(mu);
        snap.reserve(mach.size());
        for (const auto& kv : mach) {
            if (kv.second.o.kind == Kind::Person) continue;
            totalPts += kv.second.trail.size();
            snap.emplace_back(kv.first, kv.second.trail);
        }
    }
    std::string out;
    out.reserve(64 + snap.size() * 24 + totalPts * 18);
    out += '{';
    for (size_t i = 0; i < snap.size(); i++) {
        if (i) out += ',';
        Json::AppendEscaped(snap[i].first, out);
        out += ":[";
        const auto& pts = snap[i].second;
        for (size_t k = 0; k < pts.size(); k++) {
            if (k) out += ',';
            out += '['; Json::AppendNum(pts[k].x, out); out += ','; Json::AppendNum(pts[k].z, out); out += ']';
        }
        out += ']';
    }
    out += '}';
    return out;
}

Json Board::Command(const Json& cmd) {
    TouchBrowser();
    std::lock_guard<std::mutex> l(mu);
    Json r = CommandLocked(cmd);
    if (r["ok"].Bool() && cmd["op"].Str() != "lab.watch") dirty = true;
    UpdateWorkFlags();
    return r;
}

void Board::JobChanged(Job& j) {
    // trucks: a run for each; a truck can be in one job only
    for (auto& t : j.trucks) {
        for (auto& o : jobs) if (&o != &j) o.trucks.erase(std::remove(o.trucks.begin(), o.trucks.end(), t), o.trucks.end());
        TruckRun& r = runs[t]; if (r.name.empty()) r.name = t;
        if (r.job != j.id) { StopRun(r, "new job"); r.job = j.id; r.loads = 0; r.loaded = false; }
    }
    for (auto it = runs.begin(); it != runs.end();) {
        TruckRun& r = it->second;
        if (!JobOfTruck(r.name) && r.st != Run::ToPark && r.st != Run::Parked) {
            StopRun(r, "taken off the job");
            if (r.releaseOnce) { r.job = 0; ++it; } else it = runs.erase(it);
        } else ++it;
    }
    if (!j.loader.empty()) loaders[j.loader].orderVersion++;
}

static Json Err(const std::string& e) { Json o = Json::Obj(); o.Set("ok", false); o.Set("error", e); return o; }
static Json Ok() { Json o = Json::Obj(); o.Set("ok", true); return o; }

Json Board::CommandLocked(const Json& c) {
    std::string op = c["op"].Str();
    auto readV = [](const Json& j, V2& v) { if (!j.Has("x") || !j.Has("z")) return false; v = {j["x"].Num(), j["z"].Num()}; return std::isfinite(v.x) && std::isfinite(v.z); };
    auto nameFree = [&](PlaceKind k) {
        const char* base = k == PlaceKind::Dig ? "Dig" : k == PlaceKind::Load ? "Load" : k == PlaceKind::Dump ? "Dump" : "Park";
        for (int n = 1;; n++) { std::string s = std::string(base) + " " + std::to_string(n); bool used = false; for (auto& p : places) if (p.name == s) used = true; if (!used) return s; }
    };
    if (op == "place.set") {
        PlaceKind k; V2 p;
        Place* pl = c.Has("id") ? FindPlace((int)c["id"].Num()) : nullptr;
        if (!pl) {
            if (!PlaceKindFrom(c["kind"].Str(), k)) return Err("kind must be dig, load, dump or park");
            if (!readV(c, p)) return Err("x and z are needed");
            places.push_back(Place{nextId++, k, c["name"].Str(nameFree(k)), p, c["h"].Num() * DEG});
            pl = &places.back();
        } else {
            if (c.Has("x") && readV(c, p)) pl->p = p;
            if (c.Has("h")) pl->h = Wrap(c["h"].Num() * DEG);
            if (c.Has("name") && !c["name"].Str().empty()) pl->name = c["name"].Str().substr(0, 40);
        }
        if (c.Has("grade")) { pl->hasGrade = c["grade"].t == Json::NUM; pl->grade = c["grade"].Num(); }
        for (auto& j : jobs) if (j.dig == pl->id || j.load == pl->id || j.dump == pl->id) JobChanged(j);
        Json o = Ok(); o.Set("id", pl->id); return o;
    }
    if (op == "place.del") {
        int id = (int)c["id"].Num();
        auto it = std::find_if(places.begin(), places.end(), [&](const Place& p) { return p.id == id; });
        if (it == places.end()) return Err("no such place");
        for (auto& j : jobs) {
            if (j.dig == id) j.dig = 0;
            if (j.load == id || j.dump == id) { if (j.load == id) j.load = 0; if (j.dump == id) j.dump = 0; if (j.active) { j.active = false; Log(1, "%s stopped: one of its places was deleted", j.name.c_str()); } }
        }
        for (auto& kv : runs) if (kv.second.goal == id) StopRun(kv.second, "its place was deleted");
        places.erase(it); return Ok();
    }
    if (op == "road.set") {
        Road* rd = nullptr; for (auto& r : roads) if (c.Has("id") && r.id == (int)c["id"].Num()) rd = &r;
        if (!rd) { roads.push_back(Road{nextId++, "", {}, true}); rd = &roads.back(); rd->name = "Road " + std::to_string(roads.size()); }
        if (c.Has("pts")) {
            std::vector<V2> pts;
            for (size_t i = 0; i < c["pts"].Size(); i++) { const Json& q = c["pts"][i]; V2 p{q[(size_t)0].Num(), q[(size_t)1].Num()}; if (std::isfinite(p.x) && std::isfinite(p.z) && (pts.empty() || Dist(pts.back(), p) > 0.5)) pts.push_back(p); }
            if (pts.size() < 2) { if (rd->pts.empty()) roads.pop_back(); return Err("a road needs two points or more"); }
            rd->pts = pts;
        }
        if (c.Has("oneLane")) rd->oneLane = c["oneLane"].Bool();
        if (c.Has("name") && !c["name"].Str().empty()) rd->name = c["name"].Str().substr(0, 40);
        graphDirty = true;
        for (auto& kv : runs) if (kv.second.st == Run::ToLoad || kv.second.st == Run::ToDump || kv.second.st == Run::ToPark) { ReleaseLocks(kv.second, true); kv.second.st = Run::Blocked; kv.second.t0 = now - 29.5; kv.second.why = "roads changed: a new route"; }
        Json o = Ok(); o.Set("id", rd->id); return o;
    }
    if (op == "road.del") {
        int id = (int)c["id"].Num(); size_t n = roads.size();
        roads.erase(std::remove_if(roads.begin(), roads.end(), [&](const Road& r) { return r.id == id; }), roads.end());
        if (n == roads.size()) return Err("no such road");
        graphDirty = true;
        for (auto& kv : runs) if (kv.second.st == Run::ToLoad || kv.second.st == Run::ToDump || kv.second.st == Run::ToPark) { ReleaseLocks(kv.second, true); kv.second.st = Run::Blocked; kv.second.t0 = now - 29.5; kv.second.why = "roads changed: a new route"; }
        return Ok();
    }
    if (op == "job.set") {
        Job* j = c.Has("id") ? FindJob((int)c["id"].Num()) : nullptr;
        if (!j) { jobs.push_back(Job{nextId++}); j = &jobs.back(); j->name = "Job " + std::to_string(j->id); }
        if (c.Has("name") && !c["name"].Str().empty()) j->name = c["name"].Str().substr(0, 40);
        if (c.Has("loader")) {
            std::string l = c["loader"].Str();
            for (auto& o : jobs) if (&o != j && o.loader == l && !l.empty()) { o.loader.clear(); o.active = false; Log(1, "%s moved from %s to %s", l.c_str(), o.name.c_str(), j->name.c_str()); }
            j->loader = l;
        }
        auto setPlace = [&](const char* k, int& slot, PlaceKind want) {
            if (!c.Has(k)) return true;
            int id = (int)c[k].Num();
            if (id == 0) { slot = 0; return true; }
            Place* p = FindPlace(id); if (!p || p->kind != want) return false; slot = id; return true;
        };
        if (!setPlace("dig", j->dig, PlaceKind::Dig)) return Err("dig must be a dig place");
        if (!setPlace("load", j->load, PlaceKind::Load)) return Err("load must be a load place");
        if (!setPlace("dump", j->dump, PlaceKind::Dump)) return Err("dump must be a dump place");
        if (c.Has("buckets")) j->buckets = (int)Cl(c["buckets"].Num(), 1, 20);
        if (c.Has("truckKg")) j->truckKg = Cl(c["truckKg"].Num(), 0, 200000);
        if (c.Has("trucks")) { j->trucks.clear(); for (size_t i = 0; i < c["trucks"].Size() && j->trucks.size() < FLEET_MAX_TRUCKS; i++) { std::string t = c["trucks"][i].Str(); if (!t.empty() && std::find(j->trucks.begin(), j->trucks.end(), t) == j->trucks.end()) j->trucks.push_back(t); } }
        if (c.Has("addTruck")) { std::string t = c["addTruck"].Str(); if (!t.empty() && std::find(j->trucks.begin(), j->trucks.end(), t) == j->trucks.end()) { if (j->trucks.size() >= FLEET_MAX_TRUCKS) return Err("8 trucks per job at most"); j->trucks.push_back(t); } }
        if (c.Has("removeTruck")) { std::string t = c["removeTruck"].Str(); j->trucks.erase(std::remove(j->trucks.begin(), j->trucks.end(), t), j->trucks.end()); }
        JobChanged(*j);
        Json o = Ok(); o.Set("id", j->id); return o;
    }
    if (op == "job.del") {
        int id = (int)c["id"].Num(); Job* j = FindJob(id); if (!j) return Err("no such job");
        j->trucks.clear(); j->active = false; JobChanged(*j);
        jobs.erase(std::remove_if(jobs.begin(), jobs.end(), [&](const Job& x) { return x.id == id; }), jobs.end());
        return Ok();
    }
    if (op == "job.start" || op == "job.stop" || op == "job.pause" || op == "job.resume") {
        Job* j = FindJob((int)c["id"].Num()); if (!j) return Err("no such job");
        if (op == "job.start") {
            if (!j->load || !j->dump) return Err("set a load place and a dump place first");
            if (j->trucks.empty() && j->loader.empty()) return Err("add a truck or a loader first");
            if (!j->loader.empty() && !j->dig) return Err("set the loader's dig place first");
            j->active = true; j->paused = false; Log(1, "%s started", j->name.c_str());
        } else if (op == "job.stop") { j->active = false; j->paused = false; Log(1, "%s stopped", j->name.c_str()); }
        else if (op == "job.pause") { if (j->active) { j->paused = true; Log(1, "%s paused", j->name.c_str()); } }
        else { j->paused = false; Log(1, "%s goes on", j->name.c_str()); }
        if (!j->loader.empty()) loaders[j->loader].orderVersion++;
        return Ok();
    }
    if (op == "dig.here") {   // the one-click way: this loader digs here; makes the job and a load place when missing
        std::string l = c["loader"].Str(); V2 p;
        if (l.empty() || !readV(c, p)) return Err("loader, x and z are needed");
        double h = c["h"].Num() * DEG;
        Job* j = JobOfLoader(l);
        if (!j) { jobs.push_back(Job{nextId++}); j = &jobs.back(); j->loader = l; j->name = "Job " + std::to_string(j->id); Log(0, "%s: new job %s", l.c_str(), j->name.c_str()); }
        Place* dig = FindPlace(j->dig);
        if (!dig) { places.push_back(Place{nextId++, PlaceKind::Dig, nameFree(PlaceKind::Dig), p, h}); dig = &places.back(); j->dig = dig->id; }
        else { dig->p = p; dig->h = h; }
        if (c.Has("grade")) { dig->hasGrade = c["grade"].t == Json::NUM; dig->grade = c["grade"].Num(); }
        int digId = dig->id;
        if (!FindPlace(j->load)) {
            // the truck stands across the dig line 15 m back, its body over the line: the loader backs out, turns, tips
            Place lp{nextId++, PlaceKind::Load, nameFree(PlaceKind::Load), p - Dir(h) * 17 + Left(h) * 4.8, Wrap(h + PI / 2)};
            places.push_back(lp); j->load = lp.id;
        }
        JobChanged(*j);
        Log(0, "%s digs at %s", l.c_str(), FindPlace(digId)->name.c_str());
        Json o = Ok(); o.Set("job", j->id); o.Set("dig", digId); o.Set("load", j->load); return o;
    }
    if (op == "truck.send") {
        auto it = runs.find(c["name"].Str()); if (it == runs.end()) return Err("that truck is on no job");
        TruckRun& r = it->second;
        if (r.st == Run::Loading) { r.sendNow = true; Log(0, "%s: sent on", r.name.c_str()); }
        else if (r.st == Run::Blocked) { r.t0 = now - 31; }
        else return Err(std::string("it is ") + RunName(r.st) + ", not waiting");
        return Ok();
    }
    if (op == "truck.park") {
        std::string n = c["name"].Str(); Place* p = FindPlace((int)c["place"].Num());
        if (!p || p->kind != PlaceKind::Park) return Err("pick a park place");
        const MachineView* m = Mach(n); if (!m) return Err("no such machine on the site");
        if (m->o.kind != Kind::Hauler && m->o.kind != Kind::Truck && m->o.kind != Kind::Loader) return Err("only trucks and loaders can be sent to park");
        for (auto& j : jobs) j.trucks.erase(std::remove(j.trucks.begin(), j.trucks.end(), n), j.trucks.end());
        TruckRun& r = runs[n]; r.name = n; StopRun(r, ""); r.job = 0; r.releaseOnce = false;
        StartLeg(r, *m, Run::ToPark, p->id, "to park at");
        return Ok();
    }
    if (op == "machine.stop") {
        std::string n = c["name"].Str();
        auto it = runs.find(n);
        if (it != runs.end()) { for (auto& j : jobs) j.trucks.erase(std::remove(j.trucks.begin(), j.trucks.end(), n), j.trucks.end()); StopRun(it->second, "stopped from the board"); it->second.job = 0; }
        if (Job* j = JobOfLoader(n)) { j->active = false; loaders[n].orderVersion++; }
        auto t = tests.find(n); if (t != tests.end()) t->second.until = 0;
        Log(1, "%s: stopped", n.c_str());
        return Ok();
    }
    if (op == "stopall") {
        for (auto& j : jobs) { j.active = false; j.paused = false; if (!j.loader.empty()) loaders[j.loader].orderVersion++; }
        for (auto& kv : runs) if (kv.second.st != Run::Idle) StopRun(kv.second, "everything stopped");
        for (auto& kv : tests) kv.second.until = 0;
        Log(2, "STOP: every job stopped, every machine braked");
        return Ok();
    }
    if (op == "record.start" || op == "record.stop") {
        auto it = mach.find(c["name"].Str()); if (it == mach.end()) return Err("no such machine");
        MachineView& m = it->second;
        if (op == "record.start") { m.recording = true; m.rec.clear(); m.rec.push_back(m.o.p); m.recOneLane = c["oneLane"].Bool(true); Log(0, "%s: recording a road, drive it", it->first.c_str()); return Ok(); }
        m.recording = false;
        if (Dist(m.rec.empty() ? m.o.p : m.rec.back(), m.o.p) > 1) m.rec.push_back(m.o.p);
        // thin it: drop points that sit within 0.6 m of the line between their neighbours
        std::vector<V2> pts = m.rec;
        for (bool changed = true; changed && pts.size() > 2;) {
            changed = false;
            for (size_t i = 1; i + 1 < pts.size(); i++) {
                V2 a = pts[i - 1], b = pts[i + 1]; V2 q = a + (b - a) * SegT(a, b, pts[i]);
                if (Dist(q, pts[i]) < 0.6 && Dist(a, b) < 60) { pts.erase(pts.begin() + i); changed = true; break; }
            }
        }
        m.rec.clear();
        if (pts.size() < 2 || Dist(pts.front(), pts.back()) < 5) return Err("too short for a road: drive at least a few metres");
        roads.push_back(Road{nextId++, "Road " + std::to_string(roads.size() + 1), pts, m.recOneLane});
        graphDirty = true;
        Log(0, "%s: road recorded (%d points)", it->first.c_str(), (int)pts.size());
        Json o = Ok(); o.Set("id", roads.back().id); return o;
    }
    if (op == "settings.set") { ReadSettings(c["settings"]); graphDirty = true; return Ok(); }
    if (op == "lab.watch") { labWatch = c["name"].Str(); return Ok(); }
    if (op == "machine.test") { std::string e = StartTest(c["name"].Str(), c["what"].Str()); return e.empty() ? Ok() : Err(e); }
    if (op == "plan.clear" || op == "plan.load") {
        for (auto& kv : runs) StopRun(kv.second, "plan replaced");
        std::vector<Place> np; std::vector<Road> nr; std::vector<Job> nj; int nid = 1;
        if (op == "plan.load") {
            const Json& p = c["plan"];
            for (size_t i = 0; i < p["places"].Size(); i++) {
                const Json& q = p["places"][i]; Place x; if (!PlaceKindFrom(q["kind"].Str(), x.kind)) continue;
                x.id = (int)q["id"].Num(); x.name = q["name"].Str(); x.p = {q["x"].Num(), q["z"].Num()}; x.h = q["h"].Num() * DEG;
                x.hasGrade = q["grade"].t == Json::NUM; x.grade = q["grade"].Num(); np.push_back(x); nid = std::max(nid, x.id + 1);
            }
            for (size_t i = 0; i < p["roads"].Size(); i++) {
                const Json& q = p["roads"][i]; Road x; x.id = (int)q["id"].Num(); x.name = q["name"].Str(); x.oneLane = q["oneLane"].Bool(true);
                for (size_t k = 0; k < q["pts"].Size(); k++) x.pts.push_back({q["pts"][k][(size_t)0].Num(), q["pts"][k][(size_t)1].Num()});
                if (x.pts.size() >= 2) { nr.push_back(x); nid = std::max(nid, x.id + 1); }
            }
            for (size_t i = 0; i < p["jobs"].Size(); i++) {
                const Json& q = p["jobs"][i]; Job x; x.id = (int)q["id"].Num(); x.name = q["name"].Str(); x.loader = q["loader"].Str();
                x.dig = (int)q["dig"].Num(); x.load = (int)q["load"].Num(); x.dump = (int)q["dump"].Num();
                x.buckets = (int)Cl(q["buckets"].Num(2), 1, 20); x.truckKg = q["truckKg"].Num();
                for (size_t k = 0; k < q["trucks"].Size(); k++) x.trucks.push_back(q["trucks"][k].Str());
                nj.push_back(x); nid = std::max(nid, x.id + 1);
            }
            nid = std::max(nid, (int)p["nextId"].Num(1));
            ReadSettings(p["settings"]);
        }
        places = np; roads = nr; jobs = nj; nextId = nid; graphDirty = true; goalLock.clear();
        runs.clear();
        for (auto& j : jobs) JobChanged(j);
        Log(1, op == "plan.load" ? "plan loaded: %d places, %d roads, %d jobs" : "plan cleared", (int)places.size(), (int)roads.size(), (int)jobs.size());
        return Ok();
    }
    return Err("unknown op '" + op + "'");
}

}  // namespace fb
