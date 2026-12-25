// Fleet Board: machines, trucks on jobs, the loader link, the browser's commands and state.
#include "nav.h"
#include "manual.h"
#include "roadcond.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <chrono>
#include <ctime>

namespace fb {

// ---------------------------------------------------------------------------------------------------------------
// names
const char* KindName(Kind k) {
    switch (k) {
    case Kind::Loader: return "loader"; case Kind::Hauler: return "hauler"; case Kind::Truck: return "truck";
    case Kind::Dozer: return "dozer"; case Kind::Excavator: return "excavator"; case Kind::Person: return "person"; case Kind::Roller: return "roller";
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
    if (Has(n, "compactor")) return Kind::Roller;   // the game's own roller (game.cpp SPECS); no other name for one is known
    if (Has(n, "excavator") || Has(n, "r9350") || Has(n, "digger") || Has(n, "rock_claw")) return Kind::Excavator;
    if (Has(n, "truck") || Has(n, "hooklift") || Has(n, "tipper") || Has(n, "maz")) return Kind::Truck;
    return Kind::Other;
}
bool IsRoller(const Obs& o) { return o.kind == Kind::Roller; }
bool IsPart(const std::string& n) {
    return Has(n, "_bucket") || Has(n, "pipe") || Has(n, "station") || Has(n, "_blade") || Has(n, "_ripper");
}
const char* PlaceKindName(PlaceKind k) {
    switch (k) { case PlaceKind::Dig: return "dig"; case PlaceKind::Load: return "load"; case PlaceKind::Dump: return "dump"; case PlaceKind::FillSite: return "fill"; default: return "park"; }
}
static bool PlaceKindFrom(const std::string& s, PlaceKind& k) {
    if (s == "dig") k = PlaceKind::Dig; else if (s == "load") k = PlaceKind::Load; else if (s == "dump") k = PlaceKind::Dump;
    else if (s == "park") k = PlaceKind::Park; else if (s == "fill") k = PlaceKind::FillSite; else return false;
    return true;
}
const char* RunName(Run r) {
    switch (r) {
    case Run::Idle: return "idle"; case Run::ToLoad: return "to load"; case Run::Loading: return "loading";
    case Run::ToDump: return "to dump"; case Run::Tipping: return "tipping"; case Run::Lowering: return "lowering";
    case Run::ToPark: return "to park"; case Run::Parked: return "parked"; case Run::Rolling: return "rolling"; default: return "blocked";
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
    case Kind::Roller: return {1.51, 1.48, 36 * DEG, 6.0};  // the game's compactor (game.cpp SPECS)
    default: return {2.0, 2.0, 35 * DEG, 6.0};
    }
}
Geometry GeometryOf(const Obs& o) {
    Geometry g = GeometryOf(o.kind); if (!o.geomKnown) return g;
    if (o.lf > 0.3) { g.lf = o.lf; g.lr = std::max(0.0, o.lr); }
    if (o.maxSteer > 0.05) g.gmax = o.maxSteer;
    if (o.len > 1) g.len = o.len;
    return g;
}
// the articulation that drives a curve of curvature k (1/m) in steady state: k = sin g / (lf cos g + lr)
static double GammaFor(double k, const Geometry& G) {
    double lo = -G.gmax, hi = G.gmax;
    auto f = [&](double g) { return std::sin(g) / (G.lf * std::cos(g) + G.lr); };
    if (k >= f(hi)) return hi;
    if (k <= f(lo)) return lo;
    for (int i = 0; i < 40; i++) { double m = 0.5 * (lo + hi); (f(m) < k ? lo : hi) = m; }
    return 0.5 * (lo + hi);
}

// the CPU time this thread has had (ms): what the state costs, whatever else the computer is doing (Windows: the clock)
static double ThreadCpuMs() {
#ifdef _WIN32
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
#else
    timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return t.tv_sec * 1e3 + t.tv_nsec * 1e-6;
#endif
}

static double WallMs() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// ---------------------------------------------------------------------------------------------------------------
Board::Board() { Log(0, "Fleet Board ready"); }
Board::~Board() {}

void Board::Log(int level, const char* fmt, ...) {
    char b[400]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
    log.push_back({now, level, b, actor.name}); logSeq++;
    while (log.size() > 300) log.pop_front();
    if (logFn) { if (actor.name.empty() || !strncmp(b, actor.name.c_str(), actor.name.size())) logFn(b); else logFn((std::string(b) + " (" + actor.name + ")").c_str()); }
}
void Board::Trace(const char* fmt, ...) {
    if (!traceFn) return; char b[700]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a); traceFn(b);
}
// every five seconds, for the log file: where each machine the board drives is and what it is doing
void Board::TraceMachines() {
    if (!traceFn || now - traceAt < 5) return; traceAt = now; int n = 0;
    for (auto& kv : runs) {
        const TruckRun& r = kv.second; if (!r.controlling || r.st == Run::Idle || r.st == Run::Parked) continue; const MachineView* m = Mach(kv.first); if (!m) continue;
        char q[60] = ""; if (r.queueFor && r.queueSlot >= 0) snprintf(q, sizeof q, " | spot %d", r.queueSlot + 1);
        Trace("  . t %.0f %s at %.1f, %.1f h %.0f v %.1f | %s | %s | s %.0f of %.0f%s%s%s%s", now, kv.first.c_str(), m->o.p.x, m->o.p.z, m->o.h / DEG, m->o.v, RunName(r.st), r.why.c_str(), r.s, r.path.Length(), q,
            r.holdsGoal ? " | has the turn" : "", r.ask || r.planning ? " | way being worked out" : "", r.backing ? " | backing" : !r.path.turn.empty() ? " | turning round" : "");
        n++;
    }
    if (n) for (auto& lk : goalLock) if (const Place* p = FindPlace(lk.first)) Trace("  . t %.0f turn at %s: %s", now, p->name.c_str(), lk.second.c_str());
}
void Board::Note(int level, const std::string& text, const std::string& who) {
    std::lock_guard<std::mutex> l(mu); Actor was = actor; actor.name = who; Log(level, "%s", text.c_str()); actor = was;
}
Place* Board::FindPlace(int id) { for (auto& p : places) if (p.id == id) return &p; return nullptr; }
const Place* Board::FindPlace(int id) const { for (auto& p : places) if (p.id == id) return &p; return nullptr; }
int Board::NearestPark(V2 p) const {
    int best = 0; double bd = 1e30;
    for (const auto& pl : places) if (pl.kind == PlaceKind::Park) { double d = Dist(pl.p, p); if (d < bd) { bd = d; best = pl.id; } }
    return best;
}
Job* Board::FindJob(int id) { for (auto& j : jobs) if (j.id == id) return &j; return nullptr; }
// Several load points for one dump (Job::group): where an empty truck goes to load. The one with the fewest trucks on their way to
// it, waiting at it or being loaded (this truck not counted; those sent a moment ago are, so a row leaving the dump does not all
// pick the same one); between equals the nearer. Only points that run: started, not paused, not finishing for the shift, with a
// load place. The truck is moved onto that point's job, and keeps its figures. Asked only when a truck sets off empty: on its
// way it keeps the point it was given.
Job* Board::LoadPoint(TruckRun& r, Job* j, V2 from) {
    if (!j || !j->group) return j;
    Job* best = nullptr; double bs = 1e18; int bn = 0;
    for (auto& x : jobs) {
        const Place* lp = x.group == j->group ? FindPlace(x.load) : nullptr;
        if (!lp || !x.active || x.paused || x.draining || (&x != j && x.trucks.size() >= FLEET_MAX_TRUCKS)) continue;
        int n = 0;
        for (auto& t : x.trucks) if (t != r.name) if (auto it = runs.find(t); it != runs.end() && it->second.job == x.id && !it->second.loaded) {
            const TruckRun& o = it->second; if (o.st == Run::ToLoad || o.st == Run::Loading || (o.st == Run::Blocked && o.resume == Run::ToLoad)) n++; }
        double sc = n * 10000.0 + Dist(from, lp->p);
        if (sc < bs) { bs = sc; best = &x; bn = n; }
    }
    if (!best || best == j) return j;
    Trace("  = t %.0f %s: to load at %s (%d truck%s there or on the way), not %s", now, r.name.c_str(), best->name.c_str(), bn, bn == 1 ? "" : "s", j->name.c_str());
    j->trucks.erase(std::remove(j->trucks.begin(), j->trucks.end(), r.name), j->trucks.end()); best->trucks.push_back(r.name); r.job = best->id;
    if (!j->loader.empty()) loaders[j->loader].orderVersion++; if (!best->loader.empty()) loaders[best->loader].orderVersion++;
    dirty = true; planSeq++; return best;   // (the page reads the jobs again: its lists of trucks)
}
// a group of one is none
void Board::GroupsTidy() { for (auto& x : jobs) if (x.group) { int n = 0; for (auto& y : jobs) n += y.group == x.group; if (n < 2) x.group = 0; } }
Job* Board::JobOfTruck(const std::string& t) { for (auto& j : jobs) for (auto& n : j.trucks) if (n == t) return &j; return nullptr; }
Job* Board::JobOfLoader(const std::string& l) { for (auto& j : jobs) if (!l.empty() && j.loader == l) return &j; return nullptr; }
const MachineView* Board::Mach(const std::string& n) const { auto it = mach.find(n); return it == mach.end() ? nullptr : &it->second; }

// ---------------------------------------------------------------------------------------------------------------
// the tick
std::vector<Controls> Board::Tick(const Snapshot& snap) {
    const double w0 = WallMs(); std::lock_guard<std::mutex> l(mu); const double w1 = WallMs();   // (perf: how long a state being made kept the tick waiting)
    if (perf.wall0 == 0) perf.wall0 = w0;
    if (snap.reset || snap.t < now - 0.5) {
        // site reloaded or switched: stop active jobs/runs/tests and clear stale timestamps & locks
        for (auto& j : jobs) { j.active = false; j.paused = false; j.draining = false; DiggerWithdraw(j, "the site was reloaded"); if (!j.loader.empty()) loaders[j.loader].orderVersion++; }
        for (auto& kv : diggerCals) if (kv.second.s.state == FLEET_DIGGER_ASKED || kv.second.s.state == FLEET_DIGGER_RUNNING) { kv.second.s.state = FLEET_DIGGER_NONE; snprintf(kv.second.s.note, sizeof kv.second.s.note, "not set up (the site was reloaded)"); }
        for (auto& kv : runs) StopRun(kv.second, "site reloaded");
        for (auto& x : rolls) if (x.active) EndRoll(x, "site reloaded");
        for (auto& g : regrades) if (g.active) StopRegrade(g, "site reloaded");
        for (auto& j : gradeJobs) j.active = false;
        for (auto& kv : grades) if (kv.second.st != Grade::Idle) StopGrade(kv.second, "site reloaded");
        for (auto& kv : tests) kv.second.until = 0;
        for (auto& kv : loaders) { kv.second.repT = -1; kv.second.orderVersion++; }
        locks.clear(); goalLock.clear(); mach.clear();
        // Old worker tasks may finish after a reload. Detach their output queue
        // without waiting on the game thread and rebuild using this site's survey.
        navOut.reset(); navGrid.reset(); net.reset(); ground.reset(); staked.clear();
        netBusy = gridDirty = false; graphDirty = true; navMs = 0;
        checks.clear(); wear.clear(); wearPrev.clear(); wearT = -1;
        lastSetOff = snap.t - 100;
        if (now > 0) Log(1, "site reloaded: active jobs stopped and timers reset");
        now = snap.t;
    }
    double dt = Cl(snap.t - now, 0, 0.5);
    now = snap.t; seated = snap.seated; TraceMachines();
    bladeParts.clear();   // a dozer's blade, where the game lists it as a part of its own: its height
    for (const Obs& o : snap.m) if (o.name.size() > 6 && o.name.compare(o.name.size() - 6, 6, "_blade") == 0) bladeParts[o.name.substr(0, o.name.size() - 6)] = o.y;
    if (host != snap.host) { host = snap.host; Log(1, host ? "this game drives the site again" : "a guest's game: the board watches, the host's game drives"); }
    const bool firstLook = mach.empty();   // (the board's first look at the site, or the first after it was reloaded: nobody is new)
    for (const Obs& o : snap.m) {
        if (IsPart(o.name)) continue;
        MachineView& mv = mach[o.name];
        // a truck that left the site (sold: gone for a while) or turns up somewhere else at once (bought again under the same name) is
        // a new truck: what the board thought was in its body is forgotten
        if (!o.remote && !firstLook && (mv.seen < 0 || now - mv.seen > 5 || Dist(o.p, mv.o.p) > 60)) if (auto rt = runs.find(o.name); rt != runs.end() && rt->second.st != Run::ToDump && rt->second.st != Run::Tipping && rt->second.st != Run::Lowering) {
            TruckRun& r = rt->second; if (r.loaded || r.bucketsIn || r.stuckKg > 0) Log(0, "%s is a new truck here (it was gone, or moved %.0f m at once): taken for empty", o.name.c_str(), mv.seen < 0 ? 0.0 : Dist(o.p, mv.o.p));
            r.loaded = false; r.bucketsIn = 0; r.estKg = r.stuckKg = 0; r.kgLive = false; r.kgFirst = -1; r.tipFlag.clear();
        }
        if (mv.seen < 0 || now - mv.seen > 5) carry.erase(o.name);
        if (mv.seen < 0) mv.prevP = o.p, mv.prevT = now, mv.prevH = o.h;
        if (o.remote && o.kind != Kind::Person) RemoteNews(mv, o); else mv.rem = MachineView::Remote();
        mv.o = o; mv.seen = now;
        if (mv.stillSince < 0 || Dist(o.p, mv.stillP) > 1.0) { mv.stillP = o.p; mv.stillSince = now; }
        if (mv.workSince < 0 || Dist(o.p, mv.workP) > 7) { mv.workP = o.p; mv.workSince = now; mv.workR = 0; } else mv.workR = std::max(mv.workR, Dist(o.p, mv.workP));
        if (o.kind == Kind::Person && (mv.restSince < 0 || Dist(o.p, mv.restP) > 0.05)) { mv.restP = o.p; mv.restSince = now; }
        if (!o.bladeKnown) if (auto bp = bladeParts.find(o.name); bp != bladeParts.end()) { mv.o.bladeKnown = true; mv.o.bladeY = bp->second; }
        if (now - mv.prevT >= 0.25) {   // speed and way of travel from where it went, for machines the game gives no speed for
            V2 d = o.p - mv.prevP; double dd = Len(d), tt = now - mv.prevT;
            double hh = o.headingKnown ? o.h : (mv.hMotionKnown ? mv.hMotion : HeadingOf(d));
            mv.vEst = dd / tt * (Dot(d, Dir(hh)) >= 0 ? 1 : -1);
            if (dd > 0.4) { mv.hMotion = HeadingOf(d); mv.hMotionKnown = true; }
            mv.vel = d * (1 / tt); mv.hRate = o.headingKnown && mv.prevT >= 0 ? Wrap(o.h - mv.prevH) / tt : 0; mv.prevH = o.h;
            mv.prevP = o.p; mv.prevT = now;
        }
        if (!o.vKnown) mv.o.v = mv.vEst;
        if (mv.rem.moving) { V2 u = mv.rem.vel; mv.o.v = Len(u) * (Dot(u, Dir(mv.o.h)) >= 0 || !o.headingKnown ? 1 : -1); }   // its news stopped, not it
        if (std::fabs(mv.o.v) > 0.3 || std::fabs(mv.hRate) > 10 * DEG) mv.movedT = now;
        if (!o.headingKnown && mv.hMotionKnown) mv.o.h = mv.hMotion;   // shown on the map; never driven by this
        if (mv.trail.empty() || Dist(mv.trail.back(), o.p) > 3) { mv.trail.push_back(o.p); if (mv.trail.size() > 700) mv.trail.erase(mv.trail.begin(), mv.trail.begin() + 100); }
        if (mv.recording && mv.rec.size() < 5000 && (mv.rec.empty() || Dist(mv.rec.back(), o.p) > 4)) mv.rec.push_back(o.p);
    }
    // another player's machine: no news while it moved ages out; one that is no longer on the site is gone at once, not
    // after the 10 s a machine is kept for the map, and nobody waits for it any more
    for (auto& kv : mach) {
        MachineView::Remote& R = kv.second.rem; if (R.t < 0) continue;
        if (now - kv.second.seen > 1) {
            if (!R.gone) { R.gone = true; Log(1, "%s (another player's) is no longer on the site", kv.first.c_str()); for (auto& rk : runs) if (rk.second.blockedBy == kv.first) rk.second.blockedBy.clear(); }
        } else if (!R.aged && now - R.t > REMOTE_AGE) {
            R.aged = true; R.said = R.moving; if (R.moving) Log(1, "%s (another player's): no news of it for %.0f s, taken as standing where it was last seen", kv.first.c_str(), now - R.t);
            R.moving = false; R.vel = V2();
        }
    }
    for (auto it = mach.begin(); it != mach.end();) { if (now - it->second.seen > 10 || it->second.seen > now + 1) it = mach.erase(it); else ++it; }
    for (auto it = ignored.begin(); it != ignored.end();) {   // the time is up, it moved, or it is gone: counted again
        const MachineView* p = Mach(it->first); bool moved = p && now - p->seen <= 1 && Dist(p->o.p, it->second.at) > 0.3;
        if (moved) Log(1, "%s moved: the trucks keep away from it again", it->first.c_str());
        else if (now >= it->second.until && p) Log(0, "%s: the trucks keep away from it again (2 minutes are up)", it->first.c_str());
        if (moved || now >= it->second.until || it->second.until > now + IGNORE_FOR + 1 || !p) it = ignored.erase(it); else ++it;
    }
    PumpNav(); PumpCond();
    SiteTick();   // an ore site: on to its next dig point when this one is dug
    DigFailTick();   // the loader found nothing to dig: an ore site's next point, or the card asks the user (board_site.cpp)
    LoadLevelTick();   // the ground under a load place's stand changed for the worse: it moves to level ground before a truck comes (board_level.cpp)
    OreTick();    // ore first: what a job's dig place digs, and where ore lies close by, for the card (board_site.cpp)
    DiggerTick();   // an excavator just set up: its job's places fitted to its reach, and the job that waited for it starts (board_digger.cpp)

    BringLoaders();   // a job's loader that is far from its dig
    { const double c0 = WallMs(); Coordinate(); perf.coord.Add(WallMs() - c0); }   // the trucks' plans against each other: who goes first where they meet (board_route.cpp)

    std::vector<Controls> out;
    for (auto& kv : runs) {
        TruckRun& r = kv.second;
        const MachineView* m = Mach(r.name);
        Controls c; c.name = r.name;
        if (!m || now - m->seen > 1) {
            if (r.st != Run::Idle) r.why = "not on the site";
            ReleaseLocks(r, true); ReleaseGoal(r); ReleaseLeaving(r);
            r.controlling = false; continue;
        }
        { const double s0 = WallMs(); if (r.roll) StepRoll(r, *m, c); else StepTruck(r, *m, c); perf.truck.Add(WallMs() - s0); }
        // accumulate fleet analytics counters while the truck's job is active and unpaused
        if (dt > 0 && r.job > 0) {
            if (const Job* jb = FindJob(r.job); jb && jb->active && !jb->paused) {
                if (r.st == Run::Blocked) r.tBlocked += dt;
                else if (r.st == Run::Loading) r.tWaitLoad += dt;
                else if (r.st == Run::Tipping || r.st == Run::Lowering) r.tWaitDump += dt;
                else if (r.yielding) r.tWaitLane += dt;
                else if (!r.waitingFor.empty()) {
                    if (r.st == Run::ToLoad && !r.holdsGoal) r.tWaitLoad += dt;
                    else if (r.st == Run::ToDump && !r.holdsGoal) r.tWaitDump += dt;
                    else r.tBlocked += dt;
                } else if (r.st == Run::ToLoad || r.st == Run::ToDump) r.tDriving += dt;
                if (jb->id == r.job) KpiTruck(r, *m, dt);
            }
        }
        if (Regrade* g = RegradeOf(r.name)) StepRegrade(*g, r, *m, c, dt);
        // the body comes down before it goes anywhere: after a tip that was broken off, or when somebody left it up
        if (r.controlling && m->o.kind == Kind::Hauler && m->o.bedKnown && m->o.bedDeg > 1.5 && r.st != Run::Tipping && r.st != Run::Lowering && r.why != "paused") {
            c.tip = -1; if (m->o.bedDeg > 6) { c.drive = 0; c.brake = 1; r.lastMoveT = now; r.why = "lowering the body first"; }
        }
        if (!host) { r.controlling = false; r.releaseOnce = false; continue; }
        if (r.controlling) out.push_back(c);
        else if (r.releaseOnce) { Controls z; z.name = r.name; z.brake = 1; z.park = 1; out.push_back(z); r.releaseOnce = false; }
    }
    if (!keepOuts.empty() && now >= keepWorksAt) { keepWorksAt = now + 1; KeepOutWorks(); }   // road works run into a keep-out zone: stopped (board_keepout.cpp)
    WorksTick(out);                   // dozers on grading jobs, and road wear (board_works.cpp)
    for (Controls& c : out) ParkHold(c);   // the parking brake: set once it has stood a moment, released once when it drives
    for (auto it = tests.begin(); it != tests.end();) {   // hand tests from the controls lab
        Test& t = it->second; const MachineView* m = Mach(it->first);
        auto rn = runs.find(it->first);
        auto gr = grades.find(it->first);
        bool canTest = m && host && m->o.drivable && it->first != seated && m->seen == now;
        bool stop = !canTest || (rn != runs.end() && rn->second.controlling) || (gr != grades.end() && gr->second.controlling);
        if (!stop && now < t.until) { out.push_back(t.c); ++it; continue; }
        Controls z; z.name = it->first; z.brake = 1; z.park = 1; if (!stop) out.push_back(z);
        if (m && !t.done) {
            V2 d = m->o.p - t.p0; double along = t.hKnown ? Dot(d, Dir(t.h0)) : 0;
            std::string r;
            char buf[200];
            if (t.what == "creep" || t.what == "back")
                snprintf(buf, sizeof buf, "moved %.2f m (%.2f m %s)", Len(d), std::fabs(along), along >= 0 ? "forward" : "backward"), r = buf;
            else if (t.what == "left" || t.what == "right")
                snprintf(buf, sizeof buf, "hinge went from %.1f to %.1f degrees (left is +)", t.g0 / DEG, m->o.g / DEG), r = buf;
            else if (t.what == "bladeup" || t.what == "bladedown") {
                if (t.bladeKnown && m->o.bladeKnown) snprintf(buf, sizeof buf, "blade went from %.2f to %.2f m (%s)", t.blade0, m->o.bladeY, (m->o.bladeY - t.blade0) * (t.what == "bladeup" ? 1 : -1) > 0.02 ? "the right way" : std::fabs(m->o.bladeY - t.blade0) < 0.02 ? "it did not move: the wrong input?" : "the WRONG way: set dozer blade reversed");
                else snprintf(buf, sizeof buf, "the blade's height is not read here: did it go %s? If it went the other way, set dozer blade reversed", t.what == "bladeup" ? "up" : "down");
                r = buf;
            }
            else
                snprintf(buf, sizeof buf, m->o.bedKnown ? "body went from %.1f to %.1f degrees" : "the body angle is not known here", t.bed0, m->o.bedDeg), r = buf;
            std::string moved;   // which raw inputs changed while it ran: the one the board wrote, or the one the game moved for it
            for (int i = 0; i < std::min(t.nctl0, m->o.nctl); i++) if (std::fabs(m->o.ctl[i] - t.ctl0[i]) > 0.05) { snprintf(buf, sizeof buf, "%s+%02X %.2f>%.2f", moved.empty() ? "" : ", ", i * 4, t.ctl0[i], m->o.ctl[i]); moved += buf; }
            if (!moved.empty()) r += "; inputs that moved: " + moved;
            Log(stop && now < t.until ? 1 : 0, "test %s on %s%s: %s", t.what.c_str(), it->first.c_str(), stop && now < t.until ? " (cut short)" : "", r.c_str());
            t.done = true;
        }
        it = tests.erase(it);
    }
    // Advance job active time & complete draining jobs once every truck has finished dumping and parked/stopped
    for (auto& jb : jobs) {
        if (!jb.active || jb.paused) continue;
        jb.activeS += dt; KpiTick(jb, dt);
        if (!jb.draining) continue;
        bool anyBusy = false;
        for (const auto& tn : jb.trucks) {
            const MachineView* m = Mach(tn);
            if (!m || now - m->seen > 5) continue;   // truck left the site: don't hold drain open forever
            auto it = runs.find(tn);
            if (it == runs.end()) continue;
            const TruckRun& r = it->second;
            if (r.loaded || (r.st != Run::Idle && r.st != Run::Parked)) { anyBusy = true; break; }
        }
        if (!anyBusy) {
            jb.active = false; jb.draining = false;
            if (!jb.loader.empty()) loaders[jb.loader].orderVersion++;
            Log(1, "%s: all trucks finished and parked", jb.name.c_str());
        }
    }
    for (auto it = runs.begin(); it != runs.end();)   // runs of trucks taken off every job, once their brakes are on
        if (it->second.job == 0 && !it->second.releaseOnce && (it->second.st == Run::Idle || it->second.st == Run::Parked) && !it->second.controlling) {
            ReleaseLocks(it->second, true); ReleaseGoal(it->second); ReleaseLeaving(it->second);
            it = runs.erase(it);
        } else ++it;
    perf.lockWait.Add(w1 - w0); perf.tick.Add(WallMs() - w1); if (++perf.ticks >= 3600) PerfRoll();
    return out;
}
// (perf) a minute of ticks is over: its numbers to the mod's log and kept for the state. Wall-clock times: nothing is decided by them
void Board::PerfGlue(double ms) { std::lock_guard<std::mutex> l(perfMu); perfGlue.Add(ms); }
void Board::PerfRoll() {
    PerfStat g, st, sl; int full = 0;
    { std::lock_guard<std::mutex> l(perfMu); g = perfGlue; st = perfState; sl = perfStateLock; full = perfStateFull; perfGlue = perfState = perfStateLock = PerfStat(); perfStateFull = 0; }
    const double wall = WallMs(), secs = std::max(0.001, (wall - perf.wall0) / 1000);
    auto pair = [](const PerfStat& x) { Json a = Json::Arr(); a.Push(std::round(x.Avg() * 1000) / 1000); a.Push(std::round(x.max * 1000) / 1000); return a; };
    Json o = Json::Obj(); o.Set("ticks", perf.ticks); o.Set("secs", std::round(secs * 10) / 10);
    o.Set("tickMs", pair(perf.tick)); o.Set("lockWaitMs", pair(perf.lockWait)); o.Set("coordinateMs", pair(perf.coord)); o.Set("truckMs", pair(perf.truck)); o.Set("trucks", perf.ticks ? (double)perf.truck.n / perf.ticks : 0.0);
    if (g.n) o.Set("glueMs", pair(g));
    o.Set("states", st.n); o.Set("statesFull", full); o.Set("statesPerS", std::round(st.n / secs * 10) / 10); o.Set("stateMs", pair(st)); o.Set("stateLockedMs", pair(sl));
    perfLast = std::move(o);
    if (logFn) {
        char b[400], gl[80] = "";
        if (g.n) snprintf(gl, sizeof gl, "whole tick with the game's glue %.2f/%.2f, ", g.Avg(), g.max);
        snprintf(b, sizeof b, "cost: %d ticks in %.0f s, ms avg/max: %sboard step %.2f/%.2f (waiting for the lock %.2f/%.2f, coordinate %.2f/%.2f, a truck %.2f/%.2f x%.1f); state %.1f/s (%d full) %.2f/%.2f, of it locked %.2f/%.2f",
                 perf.ticks, secs, gl, perf.tick.Avg(), perf.tick.max, perf.lockWait.Avg(), perf.lockWait.max, perf.coord.Avg(), perf.coord.max, perf.truck.Avg(), perf.truck.max, perf.ticks ? (double)perf.truck.n / perf.ticks : 0.0,
                 st.n / secs, full, st.Avg(), st.max, sl.Avg(), sl.max);
        logFn(b);
    }
    perf = PerfWin(); perf.wall0 = wall;
}

// the controls lab's hand test: two seconds of one input, then the brakes; the log says what changed
std::string Board::StartTest(const std::string& name, const std::string& what) {
    const MachineView* m = Mach(name);
    if (!m) return "no such machine";
    if (!host) return "only the host's game drives machines";
    if (!m->o.drivable) return m->o.whyNot.empty() ? "the board cannot drive this machine" : m->o.whyNot;
    if (name == seated) return "you are in it: get out first";
    auto rn = runs.find(name);
    if (rn != runs.end() && rn->second.st == Run::Parked) { runs.erase(rn); rn = runs.end(); }
    if (rn != runs.end() && (rn->second.controlling || rn->second.st != Run::Idle)) return "it is running a job: stop it first";
    double drive = 0, steer = 0, tip = 0;
    if ((what == "bladeup" || what == "bladedown") && !m->o.bladeCtl) return "its blade input is set to none: raise and lower the blade yourself in the game, see which line below moves, then set dozer blade input in mod_configs\\fleet_board.ini and restart the game";
    if (what == "creep") drive = 0.35; else if (what == "back") drive = -0.35;
    else if (what == "left") steer = -0.6; else if (what == "right") steer = 0.6;
    else if (what == "tip") tip = 1; else if (what == "lower") tip = -1;
    double blade = what == "bladeup" ? 1 : what == "bladedown" ? -1 : 0;
    if (!drive && !steer && !tip && !blade) return "what: creep, back, left, right, tip, lower, bladeup or bladedown";
    auto gr = grades.find(name); if (gr != grades.end() && gr->second.controlling) return "it is grading a road: stop that first";
    if (drive != 0 || steer != 0)
        for (auto& kv : mach) {
            if (kv.first == name || IsPart(kv.first) || now - kv.second.seen > 1) continue;
            if (Dist(kv.second.o.p, m->o.p) < 10) return kv.first + " is within 10 m: move it first";
        }
    Test t; t.what = what; t.t0 = now; t.until = now + 4;   // (an engine takes up to 1.4 s to start)
   
    t.c.name = name; t.c.drive = drive; t.c.steer = steer; t.c.tip = tip; t.c.blade = blade;
    t.p0 = m->o.p; t.h0 = m->o.h; t.hKnown = m->o.headingKnown || m->hMotionKnown; t.g0 = m->o.g; t.bed0 = m->o.bedDeg; t.bedKnown = m->o.bedKnown;
    t.blade0 = m->o.bladeY; t.bladeKnown = m->o.bladeKnown; t.nctl0 = std::min(m->o.nctl, 57); for (int i = 0; i < t.nctl0; i++) t.ctl0[i] = m->o.ctl[i];
    tests[name] = t;
    Log(0, "test %s on %s: %s for %.0f s", what.c_str(), name.c_str(), drive != 0 ? "throttle" : steer != 0 ? "steering" : blade != 0 ? "blade" : "body", t.until - now);
    return "";
}

void Board::StopRun(TruckRun& r, const char* why) {
    ReleaseLocks(r, true); ReleaseGoal(r); ReleaseLeaving(r);
    if (r.controlling) r.releaseOnce = true;
    r.controlling = false; r.st = Run::Idle; r.why = why; r.path = Path(); r.s = 0; r.queueFor = 0; r.queueSlot = -1; r.standFor = 0; r.turnStandT = -1; r.turnFirstT = -1; r.turnWaitT = -1; r.spotNear = 1e18; r.yielding = false; r.waitingFor.clear(); r.resvHold = 1e18; r.resvFor.clear(); r.sPlan = -1; r.ask = r.planning = r.backing = r.backingIn = r.makingWay = false; r.clearOf.clear(); r.lastFail.clear(); r.turnSince = -1; r.upAt = -1;
    r.freeing = r.strict = r.stuckBlocked = false; r.unstuck = r.blockedN = 0; r.pushT = -1; r.bring = 0; r.stuckSpots.clear();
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
    int fullSite = 0;   // to a fill site: to its next spot (or the same one again, while it still wants the load)
    if (st == Run::ToDump) if (const Place* fs = FindPlace(IsSpot(goal) ? SiteOf(goal) : goal); fs && fs->kind == PlaceKind::FillSite) {
        const FillSpot* x = IsSpot(goal) ? SpotOf(goal) : nullptr;
        if (!x || !SpotOpen(*fs, *x)) goal = PickSpot(r, *fs);
        if (!goal) fullSite = fs->id;
    }
    Place spot; const Place* p = goal == -1 ? nullptr : PlaceOrSpot(goal, spot);
    ReleaseLocks(r, true);
    if (goal != r.goal || st == Run::ToPark) {
        // leaving a load or dump place: its turn there is kept until it is clear of the place (it may have to turn
        // round there first), so the next truck does not drive into the space it turns in
        if (r.holdsGoal && (r.st == Run::Loading || r.st == Run::Lowering || r.st == Run::Tipping)) { ReleaseLeaving(r); r.leaving = r.clearing = r.goal; r.clearT = -1; r.holdsGoal = false; }
        else ReleaseGoal(r);
    }
    if (fullSite) {   // nowhere left to tip: it waits, and looks again now and then (a new area, a higher target, Start over)
        const Place* fs = FindPlace(fullSite); std::string full = FillFull(*fs), w = full.empty() ? fs->name + ": the other trucks have its last spots, waiting" : full + ": waiting for more room to tip";
        if (r.why != w) Log(2, "%s: %s", r.name.c_str(), w.c_str());
        r.goal = fullSite; r.resume = Run::ToDump; r.st = Run::Blocked; r.t0 = now; r.why = w; r.path = Path(); r.ask = r.planning = false; return;
    }
    if (!p && goal != -1) { r.st = Run::Idle; r.why = "no place to drive to"; return; }
    if (st != Run::ToLoad) { r.relevels = 0; r.levelTried.clear(); }   // (a new visit to the load place: re-levelling afresh)
    if (goal != r.viaGoal || st != r.viaSt) { r.viaDone = 0; r.viaGoal = goal; r.viaSt = st; r.routeOff = false; }   // (waypoints: counted per leg)
    if (goal != r.goal || st != r.st) { r.trips++; r.ticket = now - (st == Run::ToDump ? 60 : 0); }   // a new trip, a new line (the same leg again keeps its line, and its place in the queue)
    r.sPlan = -1; r.queueFor = 0; r.queueSlot = -1; r.standFor = 0; r.turnStandT = -1; r.turnFirstT = -1; r.turnWaitT = -1; r.spotNear = 1e18;
    if (goal != r.goal || st != r.st) r.clearOf.clear();   // (a new way to the same place keeps clear of the same one)
    r.goal = goal; Place gp; GoalOf(r, gp); r.s = 0; r.st = st; r.t0 = now; r.stuckT = 0; r.backing = r.backingIn = r.makingWay = false; r.planning = false; r.legWhy = why; r.backTries = 0; r.freeing = false; r.pushT = -1; r.tryT = 0;
    if (ground || navGrid) {   // worked out away from the game's tick; it stands braked until the answer is there
        r.path = Path(); r.ask = true; r.lastMoveT = now; r.lastMoveP = m.o.p; r.iv = 0; r.why = "finding the way to " + gp.name; return;
    }
    r.path = Route(m.o.p, m.o.h, gp);
    if (!keepOuts.empty()) { std::vector<V2> line; for (auto& q : r.path.pts) line.push_back(q.p); if (const KeepOut* z = KeepOutOnLine(line, KEEP_CLEAR)) {   // (no surveyed ground: no way round it to be had)
        r.path = Path(); r.resume = st; r.st = Run::Blocked; r.t0 = now; r.why = "cannot get to " + gp.name + ": its way crosses keep-out zone " + z->name + " (the ground is not surveyed yet, so no way round it is known)";
        if (r.lastFail != r.why) Log(2, "%s: %s", r.name.c_str(), r.why.c_str()); r.lastFail = r.why; return; } }
    r.lastMoveT = now; r.lastMoveP = m.o.p; r.iv = 0; r.why = why;
    Log(0, "%s: %s %s (%.0f m%s)", r.name.c_str(), why, gp.name.c_str(), r.path.Length(), r.path.direct ? ", straight across" : " by road");
}

// the same backwards: the push builds up while it is held back (a bank, soft ground), as it does forwards
void Board::BackTo(TruckRun& r, double v, double want, double most, Controls& c) {
    double e = want + v; r.iv = Cl(r.iv + e * 0.3 / 60, -0.2, 0.4);
    double u = 0.12 * want + 0.45 * e + r.iv;
    if (u > 0) c.drive = -Cl(u, 0, most); else { c.brake = Cl(-u, 0, 1); r.iv *= 0.97; }
}

void Board::SpeedTo(TruckRun& r, double v, double want, Controls& c) {
    if (want <= 0.05) { c.drive = 0; c.brake = std::fabs(v) > 0.05 ? 1 : 0.7; r.iv = 0; return; }
    if (v < -0.3) { c.drive = 0; c.brake = 0.8; r.iv = 0; return; }   // rolling back: stop first
    double e = want - v; r.iv = Cl(r.iv + e * 0.3 / 60, -0.4, 0.4);
    double u = 0.12 * want + 0.45 * e + r.iv;
    if (u < 0) { c.drive = 0; c.brake = Cl(-u * 1.2, 0, 1); r.iv *= 0.97; }
    else { c.drive = Cl(u, 0, 1); c.brake = 0; }
}

// a machine's body as a few points: its middle, and for a machine with a known shape its nose, hinge and tail too
static std::vector<V2> BodyAt(const Obs& o, V2 p, double h, double g) {
    std::vector<V2> body{p};
    if (o.kind == Kind::Person || o.kind == Kind::Other || o.kind == Kind::Excavator) return body;   // (an excavator: it turns on the spot, so its middle)
    Geometry G = GeometryOf(o); double hr = h - g; V2 hinge = p - Dir(h) * G.lf;
    body.push_back(p + Dir(h) * 1.6);   // its nose
    body.push_back(hinge); body.push_back(hinge - Dir(hr) * (G.lr * 0.5 + 1)); body.push_back(hinge - Dir(hr) * (G.lr + 2.2));
    return body;
}

// where a machine will be in t seconds, as far as can be told: a truck the board drives, along its own route at the speed
// it goes (no further than where that route ends); anything else straight on the way it goes now, turning as it turns now.
// false: it stands, and nothing is known about where it would go
bool Board::Predict(const std::string& n, const MachineView& o, double t, V2& p, double& h, double& g) const {
    auto it = runs.find(n);
    if (it != runs.end() && it->second.controlling) {
        const TruckRun& tr = it->second;
        if (!(tr.st == Run::ToLoad || tr.st == Run::ToDump || tr.st == Run::ToPark) || tr.backing || tr.backingIn || tr.ask || tr.planning || tr.path.pts.size() < 2 || o.o.v < 0.3) return false;
        double s = std::min(tr.s + o.o.v * t, tr.path.Length()); V2 a = tr.path.At(s), b = tr.path.At(s + 1);
        p = a; h = Len(b - a) > 0.1 ? HeadingOf(b - a) : o.o.h; g = 0; return true;
    }
    if (o.o.kind == Kind::Person) { if (Len(o.vel) < 0.3) return false; p = o.o.p + o.vel * t; h = HeadingOf(o.vel); g = 0; return true; }
    // a loader that says where it goes (FleetBoardPutPlan, fresh): along its plan, at its times, and where the plan ends it stands.
    // A fresh plan with no points: it stands where it is
    if (double hz; PlanFor(n, hz)) {
        const LoaderRun& lr = loaders.at(n); const double age = now - lr.planAt, at = t + age;
        if (lr.planP.size() < 2) return false;
        size_t i = 1; while (i + 1 < lr.planP.size() && lr.planT[i] < at) i++;
        const V2 a = lr.planP[i - 1], b = lr.planP[i]; const double t0 = lr.planT[i - 1], t1 = lr.planT[i];
        const double k = t1 > t0 + 1e-6 ? Cl((at - t0) / (t1 - t0), 0, 1) : 1;
        p = a + (b - a) * k; V2 d = b - a; h = o.o.h; g = o.o.g;
        if (Len(d) > 0.1) { h = HeadingOf(d); if (Dot(Dir(o.o.h), d) < 0) h += PI; g = 0; }   // (backing away from the pile: it faces the other way)
        if (Dist(p, o.o.p) < 0.3 && at > lr.planT.back()) return false;   // it has got there and stands
        return true;
    }
    double turn = Cl(o.hRate * t, -PI / 2, PI / 2);
    if (std::fabs(o.o.v) < 0.3 && std::fabs(turn) < 5 * DEG) return false;
    p = o.o.p + Dir(o.o.h + turn / 2) * (o.o.v * t); h = o.o.h + turn; g = o.o.g; return true;
}

// The parking brake, set once and released once. The steps set it by the speed (|v| < 0.1) or by how hard they brake, and a truck
// creeping in a queue, or standing with the game's speed flickering about 0.1, set and released it up to 94 times a minute (and a
// mod's truck with no service brake has it for its brake). Here: once it is on it stays on until the machine is asked to drive;
// it goes on when a step asks for it and the machine stands, or when it has stood braked, not asked to drive, for PARK_AFTER s
void Board::ParkHold(Controls& c) {
    static constexpr double PARK_AFTER = 15.0;
    const MachineView* m = Mach(c.name); ParkState& P = parkHold[c.name];
    // (a step's ask is taken where the machine stays put a while: loading, tipping, parked, stopped. On its way (finding the way
    // for a second, waiting its turn) only the time it has stood counts)
    auto rn = runs.find(c.name); const bool onWay = rn != runs.end() && rn->second.controlling && (rn->second.st == Run::ToLoad || rn->second.st == Run::ToDump || rn->second.st == Run::ToPark || rn->second.st == Run::Rolling);
    if (onWay && c.park >= 0.5) c.park = 0;
    if (P.seen >= 0 && now - P.seen > 1) P = ParkState();   // (not driven a while: afresh)
    P.seen = now;
    const bool go = std::fabs(c.drive) > 0.02, stands = m && std::fabs(m->o.v) < 0.15;
    if (go) { if (P.on) P.offs++; P.on = false; P.stillSince = -1; c.park = 0; return; }
    if (stands && c.brake >= 0.5) { if (P.stillSince < 0) P.stillSince = now; } else P.stillSince = -1;
    // (off its way a step's ask is taken whatever the speed: STOP ALL, or the one write that lets a machine go, may come while it rolls)
    if (!P.on && (c.park >= 0.5 || (P.stillSince >= 0 && now - P.stillSince >= PARK_AFTER))) { P.on = true; P.ons++; }
    if (P.on) { c.park = 1; c.brake = std::max(c.brake, 0.5); } else c.park = 0;
}
// a loader's plan, when it is fresh (published within the last second: Steady Loader sends one six times a second) and still
// reaches ahead of now; `horizon`: how many seconds ahead of now it reaches (0 for one with no points: it stands)
bool Board::PlanFor(const std::string& n, double& horizon) const {
    auto it = loaders.find(n); if (it == loaders.end()) return false;
    const LoaderRun& lr = it->second; const double age = now - lr.planAt;
    if (lr.planAt < 0 || age > 1.0 || age < -0.5) return false;
    horizon = lr.planT.empty() ? 0 : std::max(0.0, lr.planT.back() - age); return true;
}
bool Board::Ignored(const std::string& name, const MachineView& o) const {
    auto it = ignored.find(name);
    return it != ignored.end() && o.o.kind == Kind::Person && now < it->second.until && Dist(o.o.p, it->second.at) <= 0.3;
}
std::string Board::PersonWhat(const std::string& name, const MachineView& o, const char* where) const {
    std::string s = "a person (" + name; double still = StillFor(o);
    if (still >= STALE_AFTER) { char b[64]; snprintf(b, sizeof b, ", not moved for %.0f min", std::floor(still / 60)); s += b; }
    return s + ")" + (where && *where ? " " : "") + (where ? where : "");
}

// what is in the way ahead on the route: the speed that still stops `keepDist` short of it. Every machine counts
// with its whole body (nose, hinge, tail), so one swinging round in front of a truck is seen, not just its nose.
// What moves counts also where it will be in the next seconds: the truck slows in good time to get there after it
// (or, a machine it can be well past before it comes, goes on). People get more room, and so do machines the board
// does not drive: nobody knows what their drivers do next.
double Board::ObstacleLimit(TruckRun& r, const MachineView& m, std::string& what) {
    double lim = 1e9; const double LOOK = 45; std::string by;
    Geometry mine = GeometryOf(m.o);
    // two trucks that each wait for the other: the one first in name order goes on, slowly, with a hard 3 m stop
    bool mutual = false;
    if (!r.blockedBy.empty() && now - r.blockedSince > 2.5) {
        auto it = runs.find(r.blockedBy);
        if (it != runs.end() && it->second.blockedBy == r.name && now - it->second.blockedSince > 2.5 && r.name < r.blockedBy) mutual = true;
    }
    const double L = r.path.Length(); const V2 end = r.path.At(L), back = end - r.path.At(std::max(0.0, L - 2)), endDir = Len(back) > 0.1 ? back * (1 / Len(back)) : Dir(m.o.h);
    V2 hingeM = m.o.p - Dir(m.o.h) * mine.lf; double hrM = m.o.h - m.o.g;
    const V2 own[4] = {m.o.p + Dir(m.o.h) * 1.5, m.o.p, hingeM, hingeM - Dir(hrM) * (mine.lr + 2.2)};
    bool personHeld = false;
    // (speed only) the route it looks along, boxed: while its end is further off than that, a body point well clear of the box is
    // on none of it, and is not beyond the end either, so its Project and At are not needed. Every point At gives in [r.s, r.s + LOOK]
    // lies on the stretches from the first point at or past r.s back one, to the first at or past r.s + LOOK; the box is only used
    // where those go forward (a route that doubles back on its own s, if there ever were one, is looked at point by point as before)
    Box ahead; bool boxed = r.s + LOOK < L - 0.1 && r.path.pts.size() >= 2;
    if (boxed) {
        const auto& P = r.path.pts; size_t i0 = 1; while (i0 < P.size() && P[i0].s < r.s) i0++;
        size_t i1 = i0; while (i1 < P.size() && P[i1].s < r.s + LOOK) i1++;
        if (i0 >= P.size() || i1 >= P.size() || P[i0 - 1].s > r.s) boxed = false;
        if (boxed) ahead.Add(P.front().p);   // (At(0) is the front)
        for (size_t i = i0 - 1; boxed && i <= i1; i++) { if (i > i0 - 1 && P[i].s < P[i - 1].s) boxed = false; ahead.Add(P[i].p); }
    }
    for (auto& kv : mach) {
        const MachineView& o = kv.second;
        if (kv.first == r.name || now - o.seen > 1 || Ignored(kv.first, o)) continue;
        bool person = o.o.kind == Kind::Person;
        auto run = runs.find(kv.first); const bool board = run != runs.end() && run->second.controlling;
        const Job* lj = person || board ? nullptr : JobOfLoader(kv.first); const bool jobLoader = lj && lj->active;
        const double vo = person ? Len(o.vel) : std::fabs(o.o.v); const bool moving = vo > 0.3;
        // a machine nobody here drives (a player, say) that is under way or has just moved, or that the player sits in: more room
        const bool unruly = !person && !board && !jobLoader && o.o.kind != Kind::Other && (moving || kv.first == seated || now - o.movedT < 10);
        std::vector<V2> body = BodyAt(o.o, o.o.p, o.o.h, o.o.g);
        const double extra = o.rem.t >= 0 ? RemoteSwept(o, body) : 0;   // another player's machine: where it may be by now, and more room
        if (person) {   // someone right beside or under any part of the truck: do not move at all
            bool close = false, near = false;   // (and someone walking about close by, not away from it: it waits until they are clear)
            for (const V2& q : own) { double d = Dist(q, o.o.p); if (d < 4) close = true; if (d < 6.5) near = true; }
            if (near && !close && moving) {
                V2 nearest = own[0]; for (const V2& q : own) if (Dist(q, o.o.p) < Dist(nearest, o.o.p)) nearest = q;
                if (Dot(o.vel, o.o.p - nearest) <= 0.3 * vo * Dist(nearest, o.o.p)) close = true;
            }
            if (close) { lim = 0; what = PersonWhat(kv.first, o, "right by it"); by = ""; personHeld = true; continue; }
        }
        // Beyond the route's end the truck does not go: a machine standing there matters only when it is so close that the
        // truck could not stand at the end (3.5 m from its body to our nose; 4 m more when only its middle is known)
        const bool standing = !person && std::fabs(o.o.v) < 0.3;
        const double keep = mutual && kv.first == r.blockedBy ? 3 + extra : person ? set.keepDist + 4 : set.keepDist + std::max(extra, unruly ? moving ? 4.0 : 2.0 : 0.0);
        // (people: wide enough that it never drives up beside someone and then has to stand there, 4 m from them)
        const double keepEnd = standing ? std::min(keep, body.size() > 1 ? 3.5 : 7.5) : keep, wide = person ? 4.3 : 3.0 + std::max(extra, unruly ? 0.8 : 0.0);
        auto hold = [&](double near, double gapKept) {
            double gap = near - 1.5, v = gap < gapKept ? 0 : std::sqrt(2 * 0.9 * (gap - gapKept));   // our nose is about 1.5 m ahead of our position
            if (person && gap < gapKept + 8 && std::fabs(m.o.v) < 0.3) v = 0;   // stopped for someone: it does not creep up to them
            if (v < lim) {
                lim = v; by = person ? "" : kv.first; if (person && v < 0.5) personHeld = true;
                if (person) { char d[32]; snprintf(d, sizeof d, "%.0f m ahead", std::max(0.0, Dist(o.o.p, m.o.p + Dir(m.o.h) * 1.5))); what = PersonWhat(kv.first, o, d); } else what = kv.first;
            }
        };
        double closing = 0; if (person && o.hMotionKnown) closing = Cl(-Dot(Dir(o.hMotion), endDir) * std::fabs(o.vEst), 0, 3);   // how fast someone comes towards the end
        bool inWay = false;
        for (V2 bp : body) {
            const bool clear = boxed && ahead.Far(bp, wide + 0.01);   // (then: s within the look, not beyond, and more than `wide` off the route)
            double s = clear ? r.s : r.path.Project(bp, r.s, r.s + LOOK), D = clear ? 0 : Dot(bp - end, endDir); bool beyond = s > L - 0.1 && D > 0;
            if (!clear && s > r.s + 0.2 && s < r.s + LOOK - 0.1) {
                if (!beyond) { if (Dist(bp, r.path.At(s)) <= wide) { hold(s - r.s, keep); inWay = true; } }
                else if (std::fabs(Dot(bp - end, Left(HeadingOf(endDir)))) <= wide) {
                    if (person && D < 8 + 4 * closing) hold(L - r.s, keep);   // near the end, or on the way to it: as if they stood on it
                    else hold(L - r.s + D, keepEnd);
                }
            }
            // and straight ahead of the nose as it points now (it may not be on its route yet, or cutting a bend)
            V2 d = bp - m.o.p; double fx = Dot(d, Dir(m.o.h)), fy = Dot(d, Left(m.o.h));
            if (fx > 0.2 && fx < 6 + 1.5 * std::fabs(m.o.v) + (person ? 4 : 0) && std::fabs(fy) < (person ? 3.0 : 2.8)) hold(fx, beyond ? keepEnd : keep);
        }
        // where it will be. A truck the board drives only when it comes the other way: crossings are settled below, and one
        // that goes the same way is followed where it is. Not the one it settles a mutual wait with (that goes by the 3 m stop)
        if (mutual && kv.first == r.blockedBy) continue;
        if (board) {
            double s0 = r.path.Project(o.o.p, r.s, r.s + LOOK + 30); V2 a = r.path.At(s0), b = r.path.At(s0 + 1);
            if (Len(b - a) < 0.1 || Dot(Dir(o.o.h), (b - a) * (1 / Len(b - a))) > -0.85) continue;
        }
        // (people only 4 s ahead: they stop and turn where they like, and further on a truck would wait for every walk beside its road)
        // (a job's loader that says where it goes: as far ahead as its plan reaches, up to 5 s, and no wider for not knowing; else
        // 1.5 s, straight on: it digs to and fro and would hold every truck that comes by)
        double planned = -1; const bool loaderPlan = jobLoader && PlanFor(kv.first, planned);
        const double T = jobLoader ? (loaderPlan ? Cl(planned, 1.5, 5.0) : 1.5) : person ? 4 : board ? 5 : 7, grow = person ? 0.3 : board || loaderPlan ? 0 : 0.4;   // (how much wider each second, for what is not known)
        if (Dist(o.o.p, m.o.p) > LOOK + 20 + T * (vo + 2 * std::fabs(o.hRate))) continue;   // (it cannot get near the route ahead in that time)
        double t1 = -1, t2 = -1, dmin = 1e9, dmax = -1e9; bool stays = false;
        for (double t = 0.5; t <= T + 1e-9; t += 0.5) {
            V2 p; double h, g; if (!Predict(kv.first, o, t, p, h, g)) break;
            bool on = false;
            for (V2 bp : BodyAt(o.o, p, h, g)) {
                double s = r.path.Project(bp, r.s, r.s + LOOK);
                if (s <= r.s + 0.2 || s >= r.s + LOOK - 0.1 || s > L - 0.1 || Dist(bp, r.path.At(s)) > wide + grow * t) continue;
                on = true; dmin = std::min(dmin, s - r.s); dmax = std::max(dmax, s - r.s);
            }
            if (on) { if (t1 < 0) t1 = t; t2 = t; if (t > T - 0.25) stays = true; }
        }
        if (t1 < 0) continue;
        // a machine that crosses further on, that it is well past before the machine gets there: it goes on
        const double vUs = std::max(std::fabs(m.o.v), 0.5), past = (dmax + mine.len + 4) / vUs;
        if (!person && !board && !inWay && t1 - past > (unruly ? 2.5 : 1.5)) continue;
        // else it gets there after it: it stops short of where it will be, or (one that crosses and is gone in time) slows
        // so that it is there no sooner than the other has gone
        const double gap = dmin - 1.5 - keep, stop = std::sqrt(2 * 0.9 * std::max(0.0, person ? gap : dmin - 1.5 - std::min(keep, 4.0)));
        double v = gap <= 0 ? 0 : stays ? std::sqrt(2 * 0.9 * gap) : std::min(stop, gap / t2);
        v = std::max(v, std::min(stop, std::fabs(m.o.v) - 1.5));   // (a guess at what comes: no harder than a steady slowing, while it could still stop short of it)
        if (person && std::fabs(m.o.v) < 0.3 && gap < 8) v = 0;
        if (v < lim) { lim = v; what = person ? PersonWhat(kv.first, o, "walking this way") : kv.first + (board ? " (coming the other way)" : moving ? " (moving)" : " (turning)"); by = person ? "" : kv.first; if (person && v < 0.5) personHeld = true; }
    }
    // stopped for someone: it stays stopped a moment after they are clear, so it does not start and stop again as they walk
    if (personHeld) r.personT = now;
    else if (now - r.personT < 1.5 && std::fabs(m.o.v) < 0.3) { lim = 0; what = "a person"; by = ""; }
    // (where trucks' ways cross, who goes first is settled from their plans: Coordinate, board_route.cpp)
    if (lim < 0.3 && !by.empty()) { if (r.blockedBy != by) { r.blockedBy = by; r.blockedSince = now; } }
    else r.blockedBy.clear();
    return lim;
}

// ---- machines another player's game runs (multiplayer). Their place reaches this game late and in steps; it can stand
// still while the machine goes on (a freeze), then leap to where it got to (a jump), or stay put after its player left.
// The last news is when its place last changed: its speed then is kept while the news stops, for REMOTE_AGE s.
void Board::RemoteNews(MachineView& mv, const Obs& o) {
    MachineView::Remote& R = mv.rem;
    if (R.t < 0 || R.gone || mv.seen < 0) { R = MachineView::Remote(); R.p = o.p; R.h = o.h; R.t = now; return; }   // first news
    double d = Dist(o.p, R.p), dt = std::max(now - R.t, 1.0 / 60);
    if (d < 0.03 && !(o.headingKnown && std::fabs(Wrap(o.h - R.h)) > 0.01)) return;   // no news
    if (d > 4 && (d > REMOTE_JUMP * dt || dt > REMOTE_FROZEN)) {   // faster than any machine goes, or all at once after a freeze: it jumped. How fast that was tells nothing
        Log(1, "%s (another player's) jumped %.0f m after %.1f s without news", o.name.c_str(), d, now - R.t);
        R.jumpT = now; R.vel = V2(); R.moving = false; mv.prevP = o.p; mv.prevT = now; mv.vEst = 0;
    } else {
        V2 v = (o.p - R.p) * (1 / dt); if (dt > REMOTE_FROZEN) v = V2();   // a little way after a long pause: not how fast it goes
        R.vel = R.moving ? R.vel * 0.5 + v * 0.5 : v; R.moving = Len(R.vel) > 0.3;
        if (R.said) Log(1, "%s (another player's): news of it again", o.name.c_str());
    }
    R.aged = R.said = false; R.p = o.p; R.h = o.h; R.t = now;
}
double Board::RemoteSwept(const MachineView& o, std::vector<V2>& body) const {
    const MachineView::Remote& R = o.rem; double extra = 0;
    if (now - R.jumpT < 3) extra += 2;   // it has just jumped: where it is now is not sure either
    if (!R.moving) return extra;
    extra += 1;   // its place is a little late at best
    double sp = Len(R.vel), ahead = std::min(25.0, sp * (std::min(now - R.t, REMOTE_AGE) + REMOTE_LEAD)); V2 u = R.vel * (1 / sp);
    const size_t n = body.size();
    for (double a = 2; a < ahead + 2; a += 2) for (size_t i = 0; i < n; i++) body.push_back(body[i] + u * std::min(a, ahead));
    return extra;
}
std::string Board::RemoteNote(const TruckRun& r) const {
    const MachineView* b = r.blockedBy.empty() ? nullptr : Mach(r.blockedBy); if (!b || b->rem.t < 0) return "";
    char t[200]; const double quiet = now - b->rem.t, wait = now - r.blockedSince;
    if (b->rem.aged) snprintf(t, sizeof t, " (another player's; no news of it for %.0f s, so taken as standing there), waiting %.0f s", quiet, wait);
    else if (b->rem.moving && quiet > REMOTE_FROZEN) snprintf(t, sizeof t, " (another player's; no news of it for %.0f s: kept clear of where it may have gone, for up to %.0f s), waiting %.0f s", quiet, REMOTE_AGE, wait);
    else snprintf(t, sizeof t, " (another player's), waiting %.0f s", wait);
    return t;
}

// what is behind a machine that backs up straight: how fast it may go
double Board::BehindLimit(const MachineView& m, std::string& what) const {
    Geometry G = GeometryOf(m.o); double lim = 1e9;
    // (straight back along the front frame, and, folded, along the rear one too: a hauler backing out with its hinge at 30 degrees
    // put its tail into a truck that stood waiting, which the straight line missed by metres. Not that one against a loader: the
    // loader works right up beside the frame it fills, and the rear frame's line held a truck turning beside one for good)
    const bool folded = m.o.steer == Obs::Steer::Hinge && std::fabs(m.o.g) > 8 * DEG;
    const double hr = m.o.h - m.o.g; const V2 hinge = m.o.p - Dir(m.o.h) * G.lf;
    for (int f = 0; f < (folded ? 2 : 1); f++) {
    const double ah = f ? hr : m.o.h; const V2 tail = f ? hinge - Dir(hr) * (G.lr + 2.2) : m.o.p - Dir(m.o.h) * (G.lf + G.lr + 2.2);
    for (auto& kv : mach) {
        const MachineView& o = kv.second; if (kv.first == m.o.name || now - o.seen > 1 || kv.first == tipInto || Ignored(kv.first, o)) continue;
        if (f && o.o.kind == Kind::Loader) continue;
        bool person = o.o.kind == Kind::Person; std::vector<V2> body{o.o.p};
        if (!person && o.o.headingKnown) { Geometry og = GeometryOf(o.o); for (double k : {0.33, 0.66, 1.0}) body.push_back(o.o.p - Dir(o.o.h) * (k * (og.lf + og.lr + 2.2))); }
        for (V2 b : body) {
            V2 d = b - tail; double back = -Dot(d, Dir(ah)), side = std::fabs(Dot(d, Left(ah)));
            bool beside = person && back > -(G.lf + G.lr + 5) && back < 0 && side < 4.5;   // someone along its side
            if (!beside && !(back > -1 && back < (person ? 16 : 10) && side < (person ? 4.5 : 3.4))) continue;
            double v = beside ? 0 : std::sqrt(2 * 0.5 * std::max(0.0, back - (person ? 8 : 4))); if (v < lim) { lim = v; what = person ? PersonWhat(kv.first, o, "") : kv.first; }
        }
    }
    }
    return lim;
}

void Board::Held(TruckRun& r, const std::string& by) {
    if (by != r.heldBy || now - r.heldAt > 1.0) { r.heldBy = by; r.heldSince = now; }
    r.heldAt = now;
}

// without the ground (no planner): back a little, then past the machine on the side that has less of it, and on along the old route
bool Board::SideStep(TruckRun& r, const MachineView& m, const MachineView& b) {
    Geometry bg = GeometryOf(b.o); V2 to = r.path.At(r.s + 20) - m.o.p; if (Len(to) < 5) return false;
    V2 d = to * (1 / Len(to)), left{d.z, -d.x}, hinge = b.o.p - Dir(b.o.h) * bg.lf; double lo = 1e9, hi = -1e9, far = -1e9;
    for (V2 q : {b.o.p + Dir(b.o.h) * 1.6, b.o.p, hinge, hinge - Dir(b.o.h - b.o.g) * (bg.lr + 2.2)}) { V2 e = q - m.o.p; lo = std::min(lo, Dot(e, left)); hi = std::max(hi, Dot(e, left)); far = std::max(far, Dot(e, d)); }
    double side = std::fabs(hi + 5) < std::fabs(lo - 5) ? hi + 5 : lo - 5, join = r.s + std::max(far, 0.0) + 16; if (join > r.path.Length() - 14) return false;
    for (auto& sp : r.path.spans) if (sp.s1 > r.s - 2 && sp.s0 < join + 3) return false;   // never round it on or into a one-lane road
    std::string what; double back = BehindLimit(m, what) > 2 ? 8 : 0; V2 p0 = m.o.p - Dir(m.o.h) * back, near = m.o.p + d * 2 + left * side, past = m.o.p + d * (std::max(far, 2.0) + 3) + left * side;
    std::vector<PathPt> pts; for (V2 q : {p0, near, past, r.path.At(join)}) { PathPt t; t.p = q; pts.push_back(t); }
    for (auto& q : r.path.pts) if (q.s > join + 2) pts.push_back(q);   // (the rest as it was, its one-lane roads and all)
    Path P; P.direct = r.path.direct; P.back = back; for (PathPt t : pts) { double s = P.pts.empty() ? 0 : P.pts.back().s + Dist(P.pts.back().p, t.p); if (r.path.sOffRoad >= 0 && std::fabs(t.s - r.path.sOffRoad) < 1e-6 && t.s > join + 2) P.sOffRoad = s; t.s = s; P.pts.push_back(t); }
    if (!r.path.spans.empty()) LaneSpans(P);
    r.path = P; r.s = 0; r.backing = back > 0; r.lastMoveT = now; r.lastMoveP = m.o.p; Log(0, "%s: goes round %s", r.name.c_str(), b.o.name.c_str()); return true;
}

// backwards along path.backIn, the rear axle leading: the same pursuit as forward with the machine's ends swapped
double Board::BackAlong(TruckRun& r, const MachineView& m, const std::vector<V2>& line, Controls& c, double& lat, double& hr, double& want, std::string& what) {
    Geometry G = GeometryOf(m.o); bool hinge = m.o.steer == Obs::Steer::Hinge; hr = hinge ? m.o.h - m.o.g : m.o.h;
    V2 rear = hinge ? m.o.p - Dir(m.o.h) * G.lf - Dir(hr) * G.lr : m.o.p - Dir(m.o.h) * G.lf;
    Path P; for (V2 p : line) { PathPt t; t.p = p; t.s = P.pts.empty() ? 0 : P.pts.back().s + Dist(P.pts.back().p, p); if (P.pts.empty() || t.s > P.pts.back().s + 1e-3) P.pts.push_back(t); }
    lat = 0; double L = P.Length(); r.backS = P.Project(rear, std::max(0.0, r.backS - 2), r.backS + 8, &lat); double left = L - r.backS; want = 0; if (left < 0.25 || P.pts.size() < 2) return 0;
    const double Ld = 4.5; V2 T = r.backS + Ld <= L ? P.At(r.backS + Ld) : P.pts.back().p - Dir(HeadingOf(P.pts[P.pts.size() - 2].p - P.pts.back().p)) * (r.backS + Ld - L);
    double hb = hr + PI; V2 d = T - rear; double ly = Dot(d, Left(hb)), lx = Dot(d, Dir(hb)), k = 2 * ly / std::max(1.0, ly * ly + lx * lx); if (lx < 0) k = ly >= 0 ? 0.5 : -0.5;
    double g = hinge ? GammaFor(k, Geometry{G.lr, G.lf, G.gmax, G.len}) : Cl(std::atan(G.lf * k), -G.gmax, G.gmax); c.steer = Cl(g / G.gmax, -1, 1);
    double lim = BehindLimit(m, what); want = std::min({1.6, std::sqrt(2 * 0.4 * left), lim});
    if (hinge && std::fabs(-m.o.g - g) > 15 * DEG) want = std::min(want, 0.5);
    return left;
}
bool Board::BackIn(TruckRun& r, const MachineView& m, const std::string& to, Controls& c) {
    double v = m.o.v, lat = 0, hr = 0, want = 0; std::string what; double left = BackAlong(r, m, r.path.backIn, c, lat, hr, want, what);
    // into a feeder or crusher (tipInto): it stops where its tail met the hopper before (lipShort), and comes up to it slowly
    const bool plant = !tipInto.empty(); double lip = 0; if (plant) if (auto it = lipShort.find(r.goal); it != lipShort.end()) lip = it->second;
    if (plant && left >= 0.25) want = std::min(want, 0.25 + 0.3 * std::max(0.0, left - lip - 0.5));
    if (r.st == Run::ToDump && left < 3) want = std::min(want, 0.35 + 0.25 * left);   // at a crawl the last 3 m: it stops where it should, and straight
    // there (on the mark, at the hopper, or against the foot of the place): is its tail on the mark's line and its back half straight?
    // If not, forwards along the line and back in again (LineUp), three times at most; a full new route only if that cannot be done
    auto arrive = [&]() {
        c.drive = 0; c.brake = 1; Place gp; if (r.goal == -1 || !GoalOf(r, gp)) { r.inTries = 0; return true; }
        double side = 0, turn = 0, ts = 0, tt = 0; PoseAt(m, gp, side, turn); LineTol(plant, ts, tt);
        if (std::fabs(side) > ts || std::fabs(turn) > tt) {
            bool blocked = false; const double err = std::fabs(side) / ts + std::fabs(turn) / tt;
            if (r.lineTries > 0 && err > 0.8 * r.lineErr) { Log(1, "%s: lining up at %s gets it no closer (%.2f m, %.1f deg off): tips there", r.name.c_str(), to.c_str(), std::fabs(side), std::fabs(turn) / DEG); r.lineTries += 10; }   // (the same each time: no use going on)
            else if (r.lineTries < 3) { r.lineErr = err; if (LineUp(r, m, to, plant, side, turn, blocked)) return false; }
            if (!blocked && r.lineTries == 0 && (std::fabs(side) > 0.9 || std::fabs(turn) > 10 * DEG) && r.inTries < 2) {   // (no room along its line to pull forward: a new way in)
                r.inTries++; int n = r.inTries, k = r.lineTries; Log(0, "%s: not straight at %s (%.1f m, %.0f deg off): once more", r.name.c_str(), to.c_str(), std::fabs(side), std::fabs(turn) / DEG); StartLeg(r, m, r.st, r.goal, "once more, to"); r.inTries = n; r.lineTries = k; return false; }
        }
        r.inTries = 0; r.posed = true; r.poseSide = side; r.poseTurn = turn; return true;
    };
    if (left < std::max(0.25, lip)) {
        c.brake = 1; if (std::fabs(v) >= 0.1) return false;
        return arrive();
    }
    r.why = want < 0.3 && !what.empty() ? "waiting: " + what + " behind it" : "backing in to " + to;
    if (Dist(m.o.p, r.lastMoveP) > 1.0) { r.lastMoveP = m.o.p; r.lastMoveT = now; }
    if (want < 0.15) {
        c.brake = 1; r.lastMoveT = now; r.inPushT = -1; if (!what.empty()) Held(r, what);
        if (!what.empty()) { if (r.behindT == 0) r.behindT = now; else if (r.behindT > 0 && now - r.behindT > 15) { Log(1, "%s: waits to back in to %s: %s is behind it", r.name.c_str(), to.c_str(), what.c_str()); r.behindT = -1; } }   // (said once)
        return false; }
    if (r.behindT != 0) r.behindT = 0;
    // into a plant, within 1.5 m of the mark, and it pushes back hard and does not move: its tail is against the hopper's apron. That is
    // the place, then and from now on (further out it is something else in the way: a heap, a bank; nothing is learned from that)
    if (plant && left < 1.5 && r.inPushT >= 0 && now - r.inPushT > 2.5 && std::fabs(lat) < 0.9) if (Place gp; GoalOf(r, gp) && std::fabs(Wrap(hr - gp.h)) < 12 * DEG) {
        lipShort[r.goal] = left + 0.3; r.inPushT = -1; r.tipTouched = true;
        Log(0, "%s: at %s, touched the hopper %.1f m short of the mark: stops there from now on", r.name.c_str(), to.c_str(), left); return arrive(); }
    // it pushes against the foot of the place (a kerb, a ramp's lip, its own heap) a step short of it, in line: it is there
    if (left < 1.5 && now - r.lastMoveT > 5 && std::fabs(v) < 0.1 && std::fabs(lat) < 0.9) if (Place gp; GoalOf(r, gp) && std::fabs(Wrap(hr - gp.h)) < 12 * DEG) {
        Log(0, "%s: at %s, %.1f m short of the mark: near enough", r.name.c_str(), to.c_str(), left); return arrive(); }
    BackTo(r, v, want, 0.85, c);
    if (plant && left < 1.5 && std::fabs(v) < 0.05 && c.drive < -0.3) { if (r.inPushT < 0) r.inPushT = now; } else r.inPushT = -1;
    if (std::fabs(lat) > 4 || now - r.lastMoveT > 20) {
        r.inFails++; if (r.inPulls < 2 && PullForward(r, m, to)) { c.drive = 0; c.brake = 1; return false; }
        if (r.inFails >= 3 && left < 4 && std::fabs(lat) < 1.5) { Log(1, "%s: could not get onto the mark at %s (%d tries): tips %.1f m short of it", r.name.c_str(), to.c_str(), r.inFails, left); c.drive = 0; c.brake = 1; r.inTries = 0; return true; }
        r.resume = r.st; r.st = Run::Blocked; r.t0 = now; r.why = "could not back in"; Log(2, "%s: could not back in to %s (tries again in 30 s)", r.name.c_str(), to.c_str()); c.drive = 0; c.brake = 1; }
    return false;
}
// How it stands to the mark of a tip: its tail (behind its last axle) to the left of the mark's line (m), and its back half (the rear frame of
// an articulated one: what the load goes out of) turned from the mark's heading
void Board::PoseAt(const MachineView& m, const Place& gp, double& side, double& turn) const {
    Geometry G = GeometryOf(m.o); bool hinge = m.o.steer == Obs::Steer::Hinge; double hr = hinge ? m.o.h - m.o.g : m.o.h;
    V2 rear = hinge ? m.o.p - Dir(m.o.h) * G.lf - Dir(hr) * G.lr : m.o.p - Dir(m.o.h) * G.lf, tail = rear - Dir(hr) * 2.2;
    side = Dot(tail - gp.p, Left(gp.h)); turn = Wrap(hr - gp.h);
}
// near enough: into a feeder or crusher the settings' (0.2 m, 3 deg); on a dump spot two and a half times that
void Board::LineTol(bool plant, double& side, double& turn) const { double k = plant ? 1 : 2.5; side = set.lineSide * k; turn = set.lineDeg * DEG * k; }
bool Board::LineUp(TruckRun& r, const MachineView& m, const std::string& to, bool plant, double side, double turn, bool& blocked) {
    blocked = false; if (r.lineTries >= 3) return false;
    if (!PullForward(r, m, to, true, &blocked)) {
        Log(1, "%s: %.2f m to the side of the mark at %s, %.1f deg crooked, and %s: tips there", r.name.c_str(), std::fabs(side), to.c_str(), std::fabs(turn) / DEG,
            blocked ? "no room ahead to pull forward and line up" : "no way to pull forward along its line (the ground, or it stands too far off it)");
        return false;
    }
    r.lineTries++;
    Log(0, "%s: %.2f m to the side of the mark at %s, %.1f deg crooked: pulls forward along its line and backs in again to line up (%d of 3)", r.name.c_str(), std::fabs(side), to.c_str(), std::fabs(turn) / DEG, r.lineTries);
    (void)plant; return true;
}

// ---- tipping, closed loop. Before the body goes up: is the truck where the load should land (its tail over the hopper or the edge,
// or on the spot), stopped and braked? If not, it creeps there, twice at most. With the body up: it stays up while the load still comes
// out (by its weight, where that is known; else by time), shaken for what sticks: TIP_SHAKES times a raise when weighed, twice when
// not. After: a load that is weighed and has not come out is raised again and again till the body is empty (live 18 Dec: trucks left
// the dump with most of the load still in), as long as each raise still gets some out; it gives up only after TIP_STALE raises in a
// row that get nothing out, TIP_RAISES raises or TIP_ALL s, and then goes on all the same and says so on its card. One not weighed
// gets a second raise when its body says it may not have emptied. It never goes round tipping again for what is stuck in its body (LoadedNow leaves that out), the loop #28 took away.
static constexpr int TIP_SHAKES = 4, TIP_SHAKES_ALL = 6, TIP_RAISES = 8, TIP_STALE = 2, TIP_DOWN = 2; static constexpr double TIP_ALL = 150;
bool Board::TipTarget(const TruckRun& r, const MachineView& m, Place& gp, bool& plant) const {
    plant = false; if (!GoalOf(r, gp)) return false;
    if (gp.kind == PlaceKind::Dump) { std::string into; Place e = gp; TipEdge(m, e, &into); plant = !into.empty(); if (gp.entry.size() < 2 || OwnWayIn(gp, m.o)) gp = e; }   // (a drawn way in ends where the user put the mark; one too tight for it: its own way, as AskRoute planned it)
    if (plant) if (auto it = lipShort.find(r.goal); it != lipShort.end()) gp.p = gp.p + Dir(gp.h) * it->second;   // where its tail met the hopper
    return true;
}
// a truck tipping at its place holds the turn there till it has gone: one that lost it (the machine out of sight for a moment,
// its pose not known, you in its seat) takes it back, so the next truck does not back in under its raised body (live 18 Dec)
void Board::KeepTurn(TruckRun& r) {
    if (r.holdsGoal || r.goal <= 0) return;
    auto it = goalLock.find(r.goal);
    if (it != goalLock.end() && it->second != r.name) {
        auto o = runs.find(it->second);
        if (o != runs.end() && o->second.backingIn && o->second.goal == r.goal) return;   // (already backing in: it is stopped by what is behind it)
        if (o != runs.end()) { o->second.holdsGoal = false; Log(1, "%s: still at %s: takes its turn back from %s", r.name.c_str(), [&] { Place pt; const Place* p = PlaceOrSpot(r.goal, pt); return p ? p->name : std::string("the place"); }().c_str(), it->second.c_str()); }
    }
    goalLock[r.goal] = r.name; r.holdsGoal = true;
}
void Board::TipStep(TruckRun& r, const MachineView& m, const Job* j, Controls& c) {
    c.brake = 1; c.park = 1; c.drive = 0; double T = now - r.t0;
    KeepTurn(r);
    const double cap = set.tipSeconds * 2.5 + 40;   // one raise: no longer than this
    if (r.st == Run::Tipping && r.tipT0 < 0) {      // a new tip
        r.tipT0 = now; r.tipPh = 0; r.tipCreeps = r.tipRaises = r.tipMisses = 0; r.tipStale = 0; r.tipKgRaise = -1; r.kgDown = -1; r.downRaises = 0; r.jerkKg0 = -1; r.shakesAll = 0; r.rollDown = false; r.downAt = -1; r.creepAt = -1; r.upAt = -1; r.jerkAt = -1; r.jerks = 0; r.t0 = now;
        r.tipKgKnown = m.o.kgKnown && r.kgLive && std::isfinite(m.o.kg);
        r.tipCarried = r.tipKgKnown ? m.o.kg : r.estKg; r.kgTop = r.kgLow = m.o.kg; r.kgFellAt = now; T = 0;
    }
    const bool kg = r.tipKgKnown && m.o.kgKnown && std::isfinite(m.o.kg);
    const double emptyAt = std::max(set.tipLeftKg, 0.01 * r.tipCarried);
    auto tonnes = [](double k) { char b[24]; snprintf(b, sizeof b, "%.1f t", std::max(0.0, k) / 1000); return std::string(b); };
    if (r.st == Run::Tipping && r.tipPh == 0) {   // where it stands
        Place gp; bool plant = false;
        if (!TipTarget(r, m, gp, plant) || r.goal == -1) gp.kind = PlaceKind::FillSite;   // (nothing to line up with: as a fill spot)
        r.intoPlant = plant;
        // (a fill site's spots are only where loads are spread: no creeping about among the others tipping there)
        const double tol = gp.kind != PlaceKind::Dump ? 1e9 : plant ? 0.5 : r.onEdge ? 0.6 : 1.5, e = Dot(m.o.p - gp.p, Dir(m.o.h));   // e > 0: ahead of the mark, it goes back
        // a creep only into clear ground: nobody behind it (the plant it tips into aside) or in front of its nose
        auto clear = [&](int dir) {
            if (dir < 0) { std::string what, into; if (plant) { Place e2; if (GoalOf(r, e2)) TipEdge(m, e2, &into); } tipInto = into; double lim = BehindLimit(m, what); tipInto.clear(); return lim > 0.3; }
            V2 nose = m.o.p + Dir(m.o.h) * 1.6;
            for (auto& kv : mach) { if (kv.first == r.name || now - kv.second.seen > 1 || Ignored(kv.first, kv.second)) continue; V2 d = kv.second.o.p - nose; double a = Dot(d, Dir(m.o.h)); if (a > -1 && a < 8 && std::fabs(Dot(d, Left(m.o.h))) < 3.5) return false; }
            return true;
        };
        char b[120];
        if (r.creepAt >= 0) {
            bool reached = r.creepDir < 0 ? e < 0.3 * tol : e > -0.3 * tol, stalled = r.creepPushT >= 0 && now - r.creepPushT > 2.5;
            if (reached || stalled || now - r.creepAt > 12) {
                double was = lipShort.count(r.goal) ? lipShort[r.goal] : 0;
                if (stalled && plant && r.creepDir < 0 && e > 0 && was + e < 1.5) {   // its tail met the hopper's apron: as far back as it goes, then and from now on
                    lipShort[r.goal] = was + e + 0.3; r.tipTouched = true;
                    Log(0, "%s: touched the hopper at %s %.1f m short of the mark: stops there from now on", r.name.c_str(), gp.name.c_str(), was + e);
                }
                r.creepAt = -1; r.iv = 0; return;   // (braked: looked at again once it stands)
            }
            if (!clear(r.creepDir)) { Log(1, "%s: no room to creep onto the mark at %s: tips where it stands", r.name.c_str(), gp.name.c_str()); r.creepAt = -1; r.tipCreeps = 2; r.iv = 0; return; }
            c.brake = c.park = 0; c.steer = 0; double want = std::min(0.5, 0.2 + 0.5 * std::fabs(e));
            if (r.creepDir < 0) BackTo(r, m.o.v, want, 0.6, c); else SpeedTo(r, m.o.v, want, c);
            if (std::fabs(m.o.v) < 0.05 && std::fabs(c.drive) > 0.3) { if (r.creepPushT < 0) r.creepPushT = now; } else r.creepPushT = -1;   // pushes hard, does not move
            snprintf(b, sizeof b, "tipping: creeping %s onto the mark (%.1f m)", r.creepDir < 0 ? "back" : "forward", std::fabs(e)); r.why = b; return;
        }
        r.why = "tipping: stopping on the mark";
        if (tol < 1e8 && std::fabs(m.o.v) > 0.08 && T < 40) return;   // stopped first (where it matters where it stands)
        if (std::fabs(e) > tol && r.tipCreeps < 2) {
            r.tipCreeps++; r.creepAt = now; r.creepDir = e > 0 ? -1 : 1; r.creepPushT = -1; r.iv = 0;
            Log(0, "%s: %.1f m %s the mark at %s: creeps %s (%d of 2)", r.name.c_str(), std::fabs(e), e > 0 ? "short of" : "past", gp.name.c_str(), e > 0 ? "back" : "forward", r.tipCreeps);
            return;
        }
        if (std::fabs(e) > tol) { r.tipMisses++; Log(1, "%s: still %.1f m off the mark at %s: tips there", r.name.c_str(), std::fabs(e), gp.name.c_str()); }
        if (tol < 1e8) {   // to one side, or crooked (backed in: its back half faces the way the place does). Backed in, BackIn has lined it up
            // (LineUp) as well as it could: what is left is said and counted; driven in forwards it is not put right, and counted only when well off
            double side = 0, turn = 0, ts = 0, tt = 0; PoseAt(m, gp, side, turn); LineTol(plant, ts, tt); const bool back = !r.path.backIn.empty();
            r.posed = true; r.poseSide = side; r.poseTurn = back ? turn : 0;
            if (!back) { ts = plant ? 0.8 : 1.5; tt = 1e9; }
            if (std::fabs(e) <= tol && (std::fabs(side) > ts + 0.02 || std::fabs(r.poseTurn) > tt + 0.5 * DEG)) { r.tipMisses++; Log(1, "%s: %.2f m to the side of the mark at %s, %.1f deg crooked: tips there", r.name.c_str(), std::fabs(side), gp.name.c_str(), std::fabs(r.poseTurn) / DEG); }
        }
        r.tipPh = 1; r.t0 = now; r.tipP0 = m.o.p; r.upAt = -1; r.jerkAt = -1; r.jerks = 0; r.kgTop = r.kgLow = m.o.kg; r.kgFellAt = now; T = 0; r.tipKgRaise = m.o.kg;
        // (and up at once)
    }
    if (r.st == Run::Tipping && r.tipPh == 1) {
        // up, and it stays up until the load is out: by its weight where that is known, else by time. What sticks, or is held by its own
        // heap against the tailgate, is shaken loose once a raise: into a hopper or over an edge the body is dropped a little and raised
        // again (a pull ahead would take the tail off the hopper); on the flat a short pull ahead, no more than 1.2 m from where it tipped
        bool up = m.o.bedKnown ? m.o.bedDeg >= (m.o.bedMax > 20 ? std::min(set.tipDeg, m.o.bedMax - 3) : set.tipDeg) : T > set.tipSeconds;
        if (up && r.upAt < 0) { r.upAt = now; r.tipRaises++; r.kgFellAt = std::max(r.kgFellAt, now); r.riseS = T; }
        if (kg && m.o.kg < r.kgLow - 60) { r.kgLow = m.o.kg; r.kgFellAt = now; }
        c.tip = 1; const bool empty = kg && m.o.kg < emptyAt, drop = r.intoPlant || r.onEdge; bool done = false;
        if (r.jerkAt >= 0) {   // a shake, hard (live 18 Dec: "more aggressive shaking"; what stuck came out only to jolts, as the autopilot
            // mod's "tip roll" does it): the body snapped down and up twice, then it rolls forward fast off its heap and stops hard, backs
            // half a metre and stops hard, a little further forward each shake. The truck never backs past where it tipped from.
            // Into a feeder or over an edge the rolls stay short, under half a metre (the tail stays over the hopper)
            const double t = now - r.jerkT, ahead = Dot(m.o.p - r.tipP0, Dir(m.o.h));
            const double rollMax = drop ? std::min(0.45, set.tipRoll) : set.tipRoll, reach = std::max(0.5, rollMax * std::min(1.0, r.jerks / (double)TIP_SHAKES));
            auto nose = [&] { V2 n = m.o.p + Dir(m.o.h) * 1.6; for (auto& kv : mach) { if (kv.first == r.name || now - kv.second.seen > 1 || Ignored(kv.first, kv.second)) continue; V2 d = kv.second.o.p - n; double a = Dot(d, Dir(m.o.h)); if (a > -1 && a < reach + 6 && std::fabs(Dot(d, Left(m.o.h))) < 3.5) return false; } return true; };
            if (r.jerkPh == 0) { c.tip = std::fmod(t, 0.4) < 0.2 ? -1 : 1; if (t > 0.8) { r.jerkPh = 1; r.jerkT = now; if (!nose()) r.jerkPh = 4; } }
            else if (r.jerkPh == 1) {   // forward, fast
                const bool stall = t > 1.2 && std::fabs(m.o.v) < 0.05;
                if (ahead < reach - 0.15 && t < 4 && !stall) { c.brake = 0; c.park = 0; SpeedTo(r, m.o.v, drop ? 0.8 : 2.0, c); c.drive = std::max(c.drive, 0.8); }
                else { r.jerkPh = 2; r.jerkT = now; r.iv = 0; }
            }
            else if (r.jerkPh == 2) { c.drive = 0; c.brake = 1; c.park = 1; if (std::fabs(m.o.v) < 0.05 || t > 1.5) { r.jerkPh = 3; r.jerkT = now; } }   // stop hard
            else if (r.jerkPh == 3) {   // back half a metre, quick, never past where it tipped from
                const double to = std::max(0.15, ahead - 0.5); const bool stall = t > 1 && std::fabs(m.o.v) < 0.05;
                if (ahead > to + 0.05 && ahead > 0.2 && t < 2.5 && !stall) { c.brake = 0; c.park = 0; BackTo(r, m.o.v, 1.0, 0.6, c); c.drive = std::min(c.drive, -0.7); }
                else { r.jerkPh = 4; r.jerkT = now; r.iv = 0; }
            }
            else { c.drive = 0; c.brake = 1; c.park = 1;   // stop hard, and a moment for what came loose
                if (t > 1.0 && std::fabs(m.o.v) < 0.1) { r.jerkAt = -1; r.kgFellAt = now; if (kg && r.jerks >= 2 && r.jerkKg0 - m.o.kg < 30) r.jerks = TIP_SHAKES; } }   // (two shakes that shook nothing loose: no more this raise)
        } else if (r.upAt >= 0) {
            if (empty) done = now - r.kgFellAt > 1.5;
            else if (now - r.upAt > 3 && now - r.kgFellAt > (kg ? 2.5 : r.jerks ? 4 : 8)) {   // (not weighed: longer up, a heavy load of ore slides slowly; 4 s more after the shake)
                if (r.jerks < (kg ? TIP_SHAKES : 2) && r.shakesAll < TIP_SHAKES_ALL) { r.jerks++; r.shakesAll++; r.jerkAt = r.jerkT = now; r.jerkPh = 0; r.iv = 0; r.jerkKg0 = m.o.kg; } else done = true;
            }
        }
        if (done || T > cap) {
            // not weighed, it cannot see what stuck: a second raise only on what the body itself says. The angle not known (by time
            // only), the body slow to get up (a heavy load pulling on the rams: more than the settings' tip time), or short of the
            // full raise it goes to while it is held up: then once more. Up at once, and held right up: the load slid off it
            const bool full = !m.o.bedKnown || m.o.bedMax <= 20 || m.o.bedDeg >= m.o.bedMax - 5;
            const char* why = !m.o.bedKnown ? "its body angle is not known" : r.riseS > set.tipSeconds ? "its body was slow to go up" : !full ? "its body did not go right up" : nullptr;
            // weighed: raised again and again till it is empty, as long as each raise still gets some out (TIP_STALE raises in a row
            // that get nothing out: it is stuck for good, or the weight is wrong) and TIP_RAISES at most. Not weighed: always a second raise
            if (kg) { r.tipStale = r.tipKgRaise - m.o.kg < 150 ? r.tipStale + 1 : 0; if (r.upAt < 0) r.tipRaises++; }   // (one that never got right up counts as a raise)
            const bool again = kg ? !empty && r.tipRaises < TIP_RAISES && r.tipStale < TIP_STALE : why && r.tipRaises < 2;
            if (again && r.tipRaises > 0 && now - r.tipT0 < std::max(3 * cap, TIP_ALL)) {   // still in it: down a little, and up again
                if (kg) Log(1, "%s: %s still in the body: down a little and up again (raise %d)", r.name.c_str(), tonnes(m.o.kg).c_str(), r.tipRaises + 1); else Log(0, "%s: not weighed%s%s: down a little and up again, for what sticks", r.name.c_str(), why ? ", and " : "", why ? why : "");
                r.tipPh = 2; r.t0 = now; c.tip = -1; return;
            }
            r.st = Run::Lowering; r.t0 = now; r.upAt = -1; c.tip = -1; r.rollDown = r.shakesAll > 0; r.lowerP0x = m.o.p.x; r.lowerP0z = m.o.p.z;
        }
        r.why = r.jerkAt >= 0 ? "tipping: shaking the rest out" : r.tipRaises > 1 ? "tipping again" : "tipping"; if (kg) r.why += ", " + tonnes(m.o.kg) + " left";
        return;
    }
    if (r.st == Run::Tipping && r.tipPh == 2) {   // a retry: the body part way down, then up again
        c.tip = -1; r.why = "tipping: down a little to tip again";
        if (m.o.bedKnown ? m.o.bedDeg < 22 || T > set.tipSeconds : T > 0.4 * set.tipSeconds) { r.tipPh = 1; r.t0 = now; r.upAt = -1; r.jerkAt = -1; r.jerks = 0; r.kgLow = m.o.kg; r.kgFellAt = now; r.tipKgRaise = m.o.kg; }   // (tipP0 kept: where it first tipped from)
        return;
    }
    // down, and never off with it up
    c.tip = -1; r.why = "lowering the body";
    // after shaking it lowers the body rolling forward (as the autopilot mod does): what hangs at the tailgate goes off the back
    // instead of sliding back in as the body comes down. A metre or two, slowly, with nothing in front of it
    if (r.rollDown && m.o.bedKnown && m.o.bedDeg > 12 && T < 6) {
        const bool drop = r.intoPlant || r.onEdge; const double went = drop ? Dot(m.o.p - r.tipP0, Dir(m.o.h)) : Dot(m.o.p - V2{r.lowerP0x, r.lowerP0z}, Dir(m.o.h)), lim = drop ? 0.5 : 2.5;   // (into a hopper: the tail kept over it, half a metre from where it tipped at most)
        bool clear = true; { V2 n = m.o.p + Dir(m.o.h) * 1.6; for (auto& kv : mach) { if (kv.first == r.name || now - kv.second.seen > 1 || Ignored(kv.first, kv.second)) continue; V2 d = kv.second.o.p - n; double a = Dot(d, Dir(m.o.h)); if (a > -1 && a < 8 && std::fabs(Dot(d, Left(m.o.h))) < 3.5) clear = false; } }
        if (clear && went < lim) { c.brake = 0; c.park = 0; SpeedTo(r, m.o.v, 0.8, c); r.why = "lowering the body, rolling forward"; return; }
    }
    // with the angle known it goes on once the body is under 6 deg: the rest comes down as it starts off (the body-down rule in Tick
    // keeps lowering it, and holds it still while it is above 6 deg). Not known: by time, all the way down
    bool down = m.o.bedKnown ? m.o.bedDeg < 6 : T > set.tipSeconds;
    if (!down && m.o.bedKnown && T > set.tipSeconds * 2.5) { r.why = "the body does not come down"; if (m.o.bedDeg > 6) return; }
    // weighed again with the body down: what hung at the tailgate while it was up was not weighed then, and slides back in as it comes
    // down (live 18 Dec: trucks went off after one raise with a tonne still in). Still in it: up again, by the same rules as a raise
    // (each one has to get 150 kg more out than the last, TIP_RAISES at most, TIP_ALL in all)
    if (down && kg && m.o.kg >= emptyAt && r.tipRaises < TIP_RAISES && now - r.tipT0 < std::max(3 * cap, TIP_ALL)) {
        if (r.downAt < 0) r.downAt = now;
        if (now - r.downAt < 1.0) { c.tip = 0; r.why = "weighing what is left"; return; }   // (settled first)
        // (heavier now than it was at the end of the raise: it came back. The same: it is stuck, and was raised for that already.
        // And each raise for it has to get a quarter tonne out over the last weighing with the body down, TIP_DOWN times at most:
        // live 18 Dec a truck went up five times for 0.8, 0.7, 0.6, 0.5 t that only rode the tailgate up and down)
        const bool gains = r.kgDown < 0 || r.kgDown - m.o.kg >= 250;
        if (!gains || r.downRaises >= TIP_DOWN) Log(0, "%s: %s still in the body, and another raise gets no more out: it goes on", r.name.c_str(), tonnes(m.o.kg).c_str());
        else if (m.o.kg - r.kgLow >= 150) {
            r.downRaises++;
            r.kgDown = m.o.kg; r.downAt = -1;
            Log(1, "%s: %s came back into the body as it came down: up again (raise %d)", r.name.c_str(), tonnes(m.o.kg).c_str(), r.tipRaises + 1);
            r.st = Run::Tipping; r.tipPh = 1; r.t0 = now; r.upAt = -1; r.jerkAt = -1; r.jerks = 0; r.kgTop = r.kgLow = m.o.kg; r.kgFellAt = now; r.tipKgRaise = m.o.kg; r.tipStale = 0; c.tip = 1; return;
        }
    }
    if (down || T > set.tipSeconds * 2.5) {
        c.tip = 0; TipDone(r, m, j);
        if (j && j->draining && j->group) j = LoadPoint(r, FindJob(j->id), m.o.p);   // (one load point finishes: its trucks go on at the others)
        if (j && j->draining) {
            int pk = NearestPark(m.o.p);
            if (pk) StartLeg(r, m, Run::ToPark, pk, "finished load, to park at");
            else StopRun(r, "finished for the shift");
        } else if (j) { const Job* to = LoadPoint(r, FindJob(j->id), m.o.p); StartLeg(r, m, Run::ToLoad, to->load, "empty, to"); }
    }
}
// a tip is over: what it carried, what stayed in, how often it was raised, and whether it stood where it should have
void Board::TipDone(TruckRun& r, const MachineView& m, const Job* j) {
    (void)j;
    r.loads++; r.loaded = false;
    if (r.cycleStart >= 0) r.lastCycle = now - r.cycleStart;
    r.cycleStart = now;
    TruckRun::TipStat s; s.t = now; s.weighed = r.tipKgKnown; s.carried = r.tipCarried > 0 ? r.tipCarried : -1;
    s.left = r.tipKgKnown && m.o.kgKnown && std::isfinite(m.o.kg) ? std::max(0.0, m.o.kg) : -1;
    s.retries = std::max(0, r.tipRaises - 1); s.creeps = r.tipCreeps; s.misses = r.tipMisses;
    s.posed = r.posed; s.side = r.poseSide; s.turn = r.poseTurn;
    if (s.posed) { r.tipsPosed++; r.tipSideSum += std::fabs(s.side); r.tipTurnSum += std::fabs(s.turn); r.tipSideMax = std::max(r.tipSideMax, std::fabs(s.side)); r.tipTurnMax = std::max(r.tipTurnMax, std::fabs(s.turn)); }
    s.lineups = std::min(3, r.lineTries % 10); r.lineUpsAll += s.lineups; r.lineTries = 0; r.lineErr = 0; r.posed = false;
    if (r.intoPlant) if (auto it = lipShort.find(r.goal); it != lipShort.end()) {   // where it stopped for the hopper; a little closer each time it did not touch it, so a heap that has gone is not kept for ever
        s.lip = it->second; if (!r.tipTouched && (it->second -= 0.05) <= 0.05) lipShort.erase(it);
    }
    r.tipTouched = false;
    const double emptyAt = std::max(set.tipLeftKg, 0.01 * r.tipCarried); char b[160];
    if (s.left >= emptyAt) {
        s.flagged = true; r.stuckKg = s.left;
        snprintf(b, sizeof b, "tipped, but %.1f t stayed in the body", s.left / 1000); r.tipFlag = b;
        Log(2, "%s: load %d: %.1f t of %.1f t stayed in the body after %d raises: it goes on (that much is not taken for a load)", r.name.c_str(), r.loads, s.left / 1000, std::max(0.0, s.carried) / 1000, std::max(1, r.tipRaises));
    } else if (m.o.bedKnown && r.tipRaises == 0) {
        s.flagged = true; r.tipFlag = "the body did not go all the way up: some of the load may still be in it";
        Log(2, "%s: load %d: the body never got to %.0f deg", r.name.c_str(), r.loads, set.tipDeg);
    } else {
        r.tipFlag.clear(); r.stuckKg = 0;
        if (s.left >= 0) Log(0, "%s: load %d dumped (%.1f t out%s)", r.name.c_str(), r.loads, (s.carried - s.left) / 1000, s.retries ? ", tipped again" : "");
        else Log(0, "%s: load %d dumped", r.name.c_str(), r.loads);
    }
    if (Job* kj = FindJob(r.job); kj && kj->active) {   // the job's dumps, for its rates (KPIs): kg out, weighed or from the loader's buckets
        Job::KpiDump d; d.at = kj->activeS; d.weighed = s.weighed && s.carried >= 0 && s.left >= 0;
        d.kg = d.weighed ? std::max(0.0, s.carried - s.left) : std::max(0.0, r.estKg > 0 ? r.estKg : r.tipCarried);
        kj->kpiDumps.push_back(d); kj->kpiN++; r.kpiN++; if (d.kg > 0) { kj->kpiKg += d.kg; kj->kpiKgN++; if (!d.weighed) kj->kpiEst = true; }
        kj->kpiAt = -1e9;   // (worked out again on the next tick)
    }
    r.lastTip = s; r.tips++; r.tipsFlagged += s.flagged; r.tipRetries += s.retries; r.tipMissesAll += s.misses; if (s.left > 0) r.tipLeftKg += s.left;
    r.bucketsIn = 0; r.estKg = 0; r.tipT0 = -1; r.tipPh = 0; r.inPulls = r.inFails = 0;
    if (IsSpot(r.goal)) SpotTipped(r.goal);
}
// ---- operator KPIs (the job card's Performance): where each truck's time goes, what the loader does, dumps an hour, and what holds the job back
// one tick of a truck on a running job: into exactly one part of its cycle (KpiPh); a wait also into what it waited for (KpiWhy)
void Board::KpiTruck(TruckRun& r, const MachineView& m, double dt) {
    const bool still = std::fabs(m.o.v) < 0.3;
    auto why = [&]() -> int {
        const std::string& w = r.waitingFor;
        if (r.st == Run::Blocked || r.stuckBlocked) return KW_BLOCKED;
        if (r.yielding || w.find("one-lane") != std::string::npos) return KW_LANE;
        if (w.rfind("waiting its turn at", 0) == 0) return r.st == Run::ToDump ? KW_DUMPTURN : KW_LOADTURN;
        if (w.rfind("giving way", 0) == 0 || w.find("clear of") != std::string::npos || w.find("making way") != std::string::npos) return KW_GIVEWAY;
        if (r.ask || r.planning) return KW_ROUTE;
        if (w.rfind("waiting", 0) == 0 || !r.heldBy.empty()) return KW_BEHIND;
        return KW_OTHER;
    };
    int ph = KP_WAIT, k = -1;
    if (r.st == Run::Loading) ph = KP_LOAD;
    else if (r.st == Run::Tipping || r.st == Run::Lowering) ph = KP_DUMP;
    else if (r.st == Run::ToLoad || r.st == Run::ToDump || r.st == Run::ToPark) {
        if (!still && !r.ask && !r.planning) ph = r.st == Run::ToDump ? KP_HAUL : KP_RETURN;
        else {
            k = why();
            if (k == KW_DUMPTURN) ph = KP_DUMP;
            else if (r.st == Run::ToLoad) { const Job* j = FindJob(r.job); const Place* lp = j ? FindPlace(j->load) : nullptr; if (k == KW_LOADTURN || (lp && Dist(m.o.p, lp->p) < 40)) ph = KP_WAITLOAD; }
        }
    } else k = r.st == Run::Blocked ? KW_BLOCKED : KW_OTHER;
    r.kpiPh[ph] += dt; if (k >= 0) r.kpiWhy[k] += dt;
}
void Board::KpiReset(Job& j) {
    j.kpiDumps.clear(); j.kpiN = 0; j.kpiKg = 0; j.kpiKgN = 0; j.kpiEst = false; std::fill(j.kpiLo, j.kpiLo + 5, 0.0); j.kpiAt = -1e9; j.kpiHint.clear();
    for (int i = 0; i < 3; i++) j.kpiR[i] = j.kpiT[i] = -1;
}
static const char* const KPI_WHY[8] = {"its turn at the load place", "its turn at the dump", "one-lane road", "giving way to another truck", "a machine in the way", "working out its way", "stuck or blocked", "other"};
static std::string KpiMin(double s) { char b[32]; if (s < 90) snprintf(b, sizeof b, "%.0f s", s); else snprintf(b, sizeof b, "%.0f min", s / 60); return b; }
// a running job's tick: the loader's time, and once a second the rates and the hint the card shows
void Board::KpiTick(Job& j, double dt) {
    if (!j.loader.empty() && dt > 0) {
        int k = KL_OTHER; auto it = loaders.find(j.loader);
        if (it == loaders.end() || it->second.repT < 0 || now - it->second.repT > 3) k = KL_BLOCKED;   // nothing answers for it: it does not work
        else if (auto b = runs.find(j.loader); b != runs.end() && b->second.bring) k = KL_OTHER;     // driven to its dig
        else {
            const FleetLoaderReport& rp = it->second.rep; const std::string st = rp.state;
            auto has = [&](const char* w) { return st.find(w) != std::string::npos; };
            if (rp.problem[0] || st.rfind("waits", 0) == 0 || st.rfind("stopped", 0) == 0 || has("cannot") || has("you are in it") || has("something else")) k = KL_BLOCKED;
            else if (has("waiting for a truck")) k = KL_WAIT;
            else if (has("truck") || st == "dumping" || st == "loading") k = KL_TRUCK;
            else for (const char* d : {"pile", "bucket", "pushing in", "filling", "curling", "backing out", "digging", "dig", "lifting", "swinging back"}) if (has(d)) { k = KL_DIG; break; }
        }
        j.kpiLo[k] += dt;
    }
    if (now - j.kpiAt < 1) return;
    j.kpiAt = now;
    const double A = j.activeS;
    while (!j.kpiDumps.empty() && j.kpiDumps.front().at < A - 3600) j.kpiDumps.pop_front();
    const double W[3] = {900, 3600, 1e18};
    for (int i = 0; i < 3; i++) {
        const double span = std::min(W[i], A); if (A < 120) { j.kpiR[i] = j.kpiT[i] = -1; continue; }
        int n = 0; double kg = 0; int kn = 0;
        if (i == 2) { n = j.kpiN; kg = j.kpiKg; kn = j.kpiKgN; }
        else for (auto& d : j.kpiDumps) if (d.at >= A - W[i]) { n++; if (d.kg > 0) { kg += d.kg; kn++; } }
        j.kpiR[i] = n * 3600.0 / span; j.kpiT[i] = kn ? kg / 1000 * 3600.0 / span : -1;
    }
    // the hint: what holds the job back most, in the operator's words
    double ph[6] = {}, wy[8] = {}, tot = 0;
    for (auto& t : j.trucks) if (auto r = runs.find(t); r != runs.end() && r->second.job == j.id) {
        for (int i = 0; i < 6; i++) { ph[i] += r->second.kpiPh[i]; tot += r->second.kpiPh[i]; }
        for (int i = 0; i < 8; i++) wy[i] += r->second.kpiWhy[i];
    }
    double lt = 0; for (double x : j.kpiLo) lt += x;
    std::string h; char b[240];
    if (tot >= 120) {
        int top = -1; for (int i = 0; i < 8; i++) if (i != KW_LOADTURN && (top < 0 || wy[i] > wy[top])) top = i;
        const double loWait = lt > 60 ? j.kpiLo[KL_WAIT] / lt : 0, nearLoad = ph[KP_WAITLOAD] / tot, atDump = wy[KW_DUMPTURN] / tot, topShare = top >= 0 ? wy[top] / tot : 0;
        const double moving = (ph[KP_HAUL] + ph[KP_RETURN]) / tot;
        if (loWait >= 0.25) {
            snprintf(b, sizeof b, "Loader waits for trucks %.0f%% → trucks are the bottleneck", loWait * 100); h = b;
            if (top >= 0 && topShare >= 0.08 && top != KW_OTHER) h += ": " + std::string(KPI_WHY[top]) + " waits " + KpiMin(wy[top]);
            else { snprintf(b, sizeof b, ": trucks drive %.0f%% of the time, add a truck or shorten the haul", moving * 100); h += b; }
        } else if (nearLoad >= 0.2) {
            snprintf(b, sizeof b, "Trucks wait near the load place %.0f%% → the loader is the bottleneck", nearLoad * 100); h = b;
            if (lt > 60 && j.kpiLo[KL_BLOCKED] / lt >= 0.1) { snprintf(b, sizeof b, " (it is held up or stopped %.0f%% of the time)", j.kpiLo[KL_BLOCKED] / lt * 100); h += b; }
        } else if (atDump >= 0.12) {
            snprintf(b, sizeof b, "Trucks wait %.0f%% for their turn at the dump → the dump is the bottleneck (%s in all): a second dump spot helps", atDump * 100, KpiMin(wy[KW_DUMPTURN]).c_str()); h = b;
        } else if (top >= 0 && topShare >= 0.1 && top != KW_OTHER) {
            snprintf(b, sizeof b, "Trucks lose %.0f%% of their time to %s (%s in all)", topShare * 100, KPI_WHY[top], KpiMin(wy[top]).c_str()); h = b;
        } else if (j.kpiR[1] >= 0 && j.kpiR[1] < 12) {
            snprintf(b, sizeof b, "No wait stands out: trucks drive %.0f%% of their cycle, a shorter haul or another truck raises the rate", moving * 100); h = b;
        }
    }
    j.kpiHint = h;
}
Json Board::KpiJ(const Job& j) const {
    Json o = Json::Obj();
    auto r1 = [](double x) { return x < 0 ? Json() : Json(std::round(x * 10) / 10); };
    Json r = Json::Arr(), t = Json::Arr(); for (int i = 0; i < 3; i++) { r.Push(r1(j.kpiR[i])); t.Push(r1(j.kpiT[i])); }
    o.Set("r", std::move(r)); o.Set("tph", std::move(t)); o.Set("n", j.kpiN);
    if (j.kpiKgN) { o.Set("kg", std::round(j.kpiKg / j.kpiKgN)); if (j.kpiEst) o.Set("est", true); }
    if (!j.loader.empty()) { Json l = Json::Arr(); for (double x : j.kpiLo) l.Push(std::round(x)); o.Set("lo", std::move(l)); }
    Json ts = Json::Arr(); double wy[8] = {};
    for (auto& tn : j.trucks) {
        auto it = runs.find(tn); if (it == runs.end() || it->second.job != j.id) continue;
        const TruckRun& u = it->second; Json x = Json::Obj(), p = Json::Arr(), w = Json::Arr();
        for (double v : u.kpiPh) p.Push(std::round(v));
        int a = -1, c = -1; for (int i = 0; i < 8; i++) { wy[i] += u.kpiWhy[i]; if (u.kpiWhy[i] >= 5) { if (a < 0 || u.kpiWhy[i] > u.kpiWhy[a]) { c = a; a = i; } else if (c < 0 || u.kpiWhy[i] > u.kpiWhy[c]) c = i; } }
        for (int i : {a, c}) if (i >= 0) { Json q = Json::Arr(); q.Push(KPI_WHY[i]); q.Push(std::round(u.kpiWhy[i])); w.Push(std::move(q)); }
        x.Set("n", tn); x.Set("ph", std::move(p)); x.Set("d", u.kpiN); if (w.Size()) x.Set("w", std::move(w)); ts.Push(std::move(x));
    }
    o.Set("trucks", std::move(ts));
    { std::vector<int> ix; for (int i = 0; i < 8; i++) if (wy[i] >= 5) ix.push_back(i); std::sort(ix.begin(), ix.end(), [&](int a, int b) { return wy[a] > wy[b]; });
      Json w = Json::Arr(); for (size_t i = 0; i < ix.size() && i < 3; i++) { Json q = Json::Arr(); q.Push(KPI_WHY[ix[i]]); q.Push(std::round(wy[ix[i]])); w.Push(std::move(q)); } o.Set("waits", std::move(w)); }
    if (!j.kpiHint.empty()) o.Set("hint", j.kpiHint);
    return o;
}
// backing in failed close to its mark (a heap, a wheel off the line), or it got there off the line or crooked (lineup): forwards along the
// mark's own line, clear of what stopped it, and straight back in along it. Not a new route: that may take it the long way round the plant
// (it did: 173 m) and back. Forwards it steers onto the line over the first part (that takes the offset out) and runs straight along it for
// the rest, so that it stands in line at the staging point; back in, the straight is its body's length and some, for it to settle on
bool Board::PullForward(TruckRun& r, const MachineView& m, const std::string& to, bool lineup, bool* blocked) {
    Place gp; if (r.goal == -1 || !GoalOf(r, gp)) return false; if (!lineup && r.path.backIn.size() < 2) return false;
    Geometry G = GeometryOf(m.o); const bool hinge = m.o.steer == Obs::Steer::Hinge; const double k = hinge ? G.lf + G.lr : G.lf;   // front axle to the rear one the line is for
    const V2 d = Dir(gp.h), rear = r.path.backIn.size() >= 2 ? r.path.backIn.back() : gp.p - d * k;
    double at = Dot(m.o.p - rear, d) - k, side = std::fabs(Dot(m.o.p - rear, Left(gp.h)));
    if (Dist(m.o.p, rear) > 40 || at < -2 || side > 8 || std::fabs(Wrap(m.o.h - gp.h)) > 60 * DEG) return false;
    const double run = std::max(12.0, G.len + (hinge ? 5.0 : 3.0)) + std::min(6.0, 3 * side), s = std::max(at, 0.0) + run;
    const V2 A = rear + d * (k + s), J = rear + d * (k + std::max(at, 0.0) + 0.45 * run);
    std::vector<V2> fw{m.o.p, m.o.p + (J - m.o.p) * 0.5, J, (J + A) * 0.5, A};
    if (ground) for (size_t i = 0; i + 1 < fw.size(); i++) for (double a = 0; a < 1; a += 0.2) { V2 q = fw[i] + (fw[i + 1] - fw[i]) * a; if (!ground->In(q, 5) || ground->Mul(q, d, false, Load::Full) < 0) return false; }   // only over ground it can drive
    if (lineup) for (auto& kv : mach) {   // and nobody in the way of its nose there (backing in failed: Follow stops for them as it goes)
        const MachineView& o = kv.second; if (kv.first == m.o.name || now - o.seen > 1 || Ignored(kv.first, o)) continue;
        V2 e = o.o.p - m.o.p; double a = Dot(e, d), w = std::fabs(Dot(o.o.p - rear, Left(gp.h)));
        if (a > -1 && a < s + 4 && w < 3.8) { if (blocked) *blocked = true; return false; }
    }
    Path P; P.direct = true; P.planned = true;   // (checked over the ground above: new ground does not throw it away for a new route, which with a drawn way in went back out the whole drawn line, live 18 Dec)
    for (V2 q : fw) { PathPt t; t.p = q; t.s = P.pts.empty() ? 0 : P.pts.back().s + Dist(P.pts.back().p, q); P.pts.push_back(t); }
    for (double b = s; b > 0.01; b -= 1.5) { P.backIn.push_back(rear + d * b); } P.backIn.push_back(rear);
    if (r.st == Run::Tipping) { r.st = Run::ToDump; r.tipT0 = -1; }
    r.path = P; r.s = 0; r.backingIn = false; r.backS = 0; r.iv = 0; r.inPushT = -1; r.lastMoveT = now; r.lastMoveP = m.o.p; if (!lineup) r.inPulls++;
    if (!lineup) Log(1, "%s: could not back in to %s: pulls forward %.0f m along its line and backs in again (%d of 2)", r.name.c_str(), to.c_str(), Dist(m.o.p, A), r.inPulls);
    return true;
}

// Stuck at run time on something the map does not show (a stump, a bank, a rut, mud, a climb the wheels spin on). The ladder: it stops
// pushing; backs up its own track a few metres (ground it has just come over, so it carries it), never into anyone (BehindLimit); the
// spot goes on the board's list of bad ground, which every route keeps clear of, and it looks for another way from there. Stuck again
// on the same leg: a wider berth and the careful way (as if loaded: gentle climbs, firm ground), and further back. The fourth time it
// stands, braked, says where, and tries again later, waiting longer each time (30 s, 1, 2, 4, then 8 minutes)
void Board::Unstick(TruckRun& r, const MachineView& m, Controls& c, const char* how) {
    c.drive = 0; c.brake = 1; r.iv = 0; r.pushT = -1; r.tryT = 0; ReleaseLocks(r, true); r.path = Path(); r.s = 0; r.backing = r.backingIn = r.freeing = r.makingWay = false;
    if (how) { r.unstuck++; r.stuckAt = m.o.p + Dir(m.o.h) * 2; LearnBad(r, r.stuckAt, how); }   // its front wheels and nose: where it hangs or digs in
    // stuck coming up to its waiting spot: it leaves the spot for two minutes and waits on the way in, instead of a way round to the
    // same spot from the other side (this truck only: the others use it as before)
    if (how && r.queueFor && r.queueFor == r.goal && r.queueSlot >= 0 && Dist(m.o.p, r.queueP) < 15) { r.waitAgainAt = now + 120; r.queueFor = 0; r.queueSlot = -1; }
    Place gp; std::string to = GoalOf(r, gp) ? gp.name : "there";
    if (r.unstuck > 3) {
        r.blockedN++; r.retryIn = std::min(480.0, 30.0 * (1 << std::min(r.blockedN - 1, 4)));
        r.resume = r.st; r.st = Run::Blocked; r.t0 = now; r.stuckBlocked = true; r.ask = false;
        char b[200]; snprintf(b, sizeof b, "stuck at %.0f, %.0f: no way on after three tries, it needs a hand (tries again in %.0f s)", r.stuckAt.x, r.stuckAt.z, r.retryIn); r.why = b;
        Log(2, "%s: %s", r.name.c_str(), b); return;
    }
    r.strict = r.unstuck >= 2;
    // its own track: the trail of its front, taken up behind its rear axle, which leads when it backs
    bool hinge = m.o.steer == Obs::Steer::Hinge; Geometry G = GeometryOf(m.o); double hr = hinge ? m.o.h - m.o.g : m.o.h, len = hinge ? G.lf + G.lr : G.lf, most = r.strict ? 12 : 8;
    std::vector<V2> line{hinge ? m.o.p - Dir(m.o.h) * G.lf - Dir(hr) * G.lr : m.o.p - Dir(m.o.h) * G.lf}; double arc = 0, got = 0; V2 last = m.o.p, way = Dir(hr) * -1.0;
    size_t from = m.trail.size(); while (from > 0 && Dot(m.trail[from - 1] - m.o.p, Dir(m.o.h)) > -0.5) from--;   // (where it rolled back from is ahead of it)
    for (size_t i = from; i-- > 0 && got < most;) {
        V2 q = m.trail[i], d = q - last; double l = Len(d); if (l < 0.5 || Dot(d * (1 / l), way) < 0.5) continue; if (l > 6) break;   // (where it rocked to and fro: passed over) a gap: no further
        arc += l; last = q; way = d * (1 / l); if (arc < len + 1) continue;
        got = Dist(q, line.front()); line.push_back(q);
    }
    if (m.o.steer == Obs::Steer::Tracks || got < 3) { r.ask = true; r.mustBack = m.o.steer != Obs::Steer::Tracks; }
    else { r.freeing = true; r.freeLine = line; r.backS = 0; r.freeT = now; r.behindT = 0; r.lastMoveT = now; r.lastMoveP = m.o.p; }
    r.legWhy = r.strict ? "the careful way now (gentle climbs, firm ground, well clear of where it stuck), to" : "another way, clear of where it stuck, to";
    r.why = r.freeing ? "stuck: backing up its own track" : "stuck: looking for another way";
    Log(1, "%s: stuck at %.0f, %.0f (%s): stops, %s and goes another way to %s (%d of 3)", r.name.c_str(), r.stuckAt.x, r.stuckAt.z, how ? how : "", r.freeing ? "backs up its own track" : "backs away", to.c_str(), r.unstuck);
}
// backing up its own track, until it is far enough back, or cannot go on (someone behind it: it waits a little; it does not move)
bool Board::Freeing(TruckRun& r, const MachineView& m, Controls& c) {
    double lat = 0, hr = 0, want = 0, v = m.o.v; std::string what; double left = BackAlong(r, m, r.freeLine, c, lat, hr, want, what), gone = r.backS;
    bool done = left < 0.3 || std::fabs(lat) > 3, held = false, stalled = false;
    if (!done && want < 0.15) {
        c.drive = 0; c.brake = 1; r.pushT = -1; r.why = "stuck: waiting, " + what + " behind it";
        if (r.behindT <= 0) r.behindT = now;
        done = held = now - r.behindT > 8;
    } else if (!done) {
        r.behindT = 0; r.why = "stuck: backing up its own track"; BackTo(r, v, want, 0.85, c);
        if (c.drive < -0.6 && std::fabs(v) < 0.15) { if (r.pushT < 0) r.pushT = now; } else r.pushT = -1;
        if (r.pushT >= 0 && now - r.pushT > 3) {   // it does not go back either
            done = stalled = true; Geometry G = GeometryOf(m.o);
            if (gone < 1) LearnBad(r, m.o.p - Dir(m.o.h) * G.lf - Dir(m.o.h - m.o.g) * (G.lr + 2), "behind it");
        }
        if (now - r.freeT > 40) done = true;
    }
    if (!done) return false;
    c.drive = 0; c.brake = 1; r.pushT = -1; if (std::fabs(v) > 0.1) return false;   // stops first
    r.freeing = false; r.behindT = 0; r.lastMoveT = now; r.lastMoveP = m.o.p;
    if (!ground) { int n = r.unstuck; StartLeg(r, m, r.st, r.goal, "once more, to"); r.unstuck = n; return true; }   // (no map to find another way on)
    r.ask = true; r.mustBack = gone < 2 && !held && !stalled; if (held || stalled) r.noBackUntil = now + 60;
    return true;
}
// a spot it got stuck on: its own next ways on this trip keep clear of it (a wider berth the second time there)
void Board::LearnBad(TruckRun& r, V2 at, const char* what) {
    (void)what; for (auto& b : r.stuckSpots) if (Dist(b.first, at) < b.second + 1) { b.second = 7.5; return; }
    r.stuckSpots.push_back({at, 5.0}); if (r.stuckSpots.size() > 8) r.stuckSpots.erase(r.stuckSpots.begin());
}
// the survey shows the ground there changed (dug, filled, or the map has it now): the spot is let go
void Board::ForgetChanged(const CostGrid& was, const CostGrid& g) { (void)was; (void)g; }
// A hinge that comes round swings the front about, standing most of all: in a tight place it is brought round as the machine rolls,
// as the planner has it (some 35 deg a metre), so the nose does not sweep into a wall beside it
void Board::HingeRate(TruckRun& r, const MachineView& m, Controls& c) {
    Geometry G = GeometryOf(m.o);
    double dt = now - r.turnT, aim = -c.steer * G.gmax, v = std::fabs(m.o.v); r.turnT = now; if (dt > 0.3 || dt < 0) { r.turnG = m.o.g; dt = 0; }
    r.turnG += Cl(aim - r.turnG, -(0.05 + 0.6 * v) * dt, (0.05 + 0.6 * v) * dt); c.steer = Cl(-r.turnG / G.gmax, -1, 1);
}
// A turn in several goes (path.turn): each leg to its end, a stop, then the next the other way. Forwards it follows the front axle's
// line; backwards (which a hinge makes hard to follow by the line) it steers as planned, held to the planned heading and line. When it
// ends a leg well off the plan (the tyres slip, the hinge comes round late), or its body comes close to a wall or a drop all the same,
// it stops and the rest is planned again from where it stands.
bool Board::Manoeuvre(TruckRun& r, const MachineView& m, const std::string& to, Controls& c) {
    const Path::Leg& L = r.path.turn.front(); Geometry G = GeometryOf(m.o); bool hinge = m.o.steer == Obs::Steer::Hinge;
    if (r.turnSince < 0) { r.turnSince = now; r.turnGoes = 0; }
    auto again = [&](const char* why) {   // plan the rest again from here; a turn that has been planned again too often, or goes on too long, is given up
        if (++r.turnGoes > 6 || now - r.turnSince > 240) {
            char b[120]; snprintf(b, sizeof b, "can't turn round here: %d goes in %.0f s", r.turnGoes, now - r.turnSince); r.resume = r.st; r.st = Run::Blocked; r.t0 = now; r.why = b;
            Log(2, "%s: %s (retries in 30 s)", r.name.c_str(), b); r.turnSince = -1; r.path = Path(); ReleaseLocks(r, true); c.drive = 0; c.brake = 1; return false; }
        r.ask = true; r.path = Path(); r.legWhy = why; ReleaseLocks(r, true); return false; };
    double v = m.o.v, lat = 0, left = 0, want = 0; std::string what;
    if (Dist(m.o.p, r.lastMoveP) > 0.5) { r.lastMoveP = m.o.p; r.lastMoveT = now; }
    if (L.rev) {   // backwards: steered as planned, the heading kept to the plan (short legs; a leg that ends well off is planned again)
        Path P; for (V2 p : L.p) { PathPt t; t.p = p; t.s = P.pts.empty() ? 0 : P.pts.back().s + Dist(P.pts.back().p, p); P.pts.push_back(t); }
        double Lg = P.Length(); r.backS = P.Project(m.o.p, std::max(0.0, r.backS - 2), r.backS + 6, &lat); left = Lg - r.backS;
        if (left >= 0.3) {
            auto at = [&](double s) { size_t i = 0; while (i + 1 < P.pts.size() && P.pts[i + 1].s <= s) i++; return i; };
            size_t i = at(r.backS), j = at(r.backS + 0.8);   // (a little ahead: the hinge or the wheels take a moment to come round)
            double eh = hinge ? Wrap((L.h[i] - GammaFor(L.k[i], G)) - (m.o.h - m.o.g)) : Wrap(L.h[i] - m.o.h);   // (a hinge that comes round swings the front: the back half keeps the heading)
            double k = L.k[j] - 0.5 * eh + 0.25 * lat, g = hinge ? GammaFor(k, G) : Cl(std::asin(Cl(G.lf * k, -0.95, 0.95)), -G.gmax, G.gmax); c.steer = Cl(-g / G.gmax, -1, 1);
            double lim = BehindLimit(m, what); want = std::min({1.0, std::sqrt(2 * 0.4 * std::max(0.0, left - 0.2)), lim});
            if (std::fabs(m.o.g - g) > 15 * DEG && hinge) want = std::min(want, 0.4);
            r.why = lim < 0.3 && !what.empty() ? "waiting: " + what + " behind it" : "turning round, to " + to; if (want < 0.15) { c.drive = 0; c.brake = 1; r.lastMoveT = now; if (lim < 0.3) Held(r, what); } else BackTo(r, v, want, 0.8, c);
            // held by something behind it (a loader full and waiting for it, say): it did not give up, and nobody heard of it. Now a
            // way from where it stands, forwards
            if (lim < 0.3 && !what.empty()) { if (r.behindT <= 0) r.behindT = now; if (now - r.behindT > 8) { r.behindT = 0; r.noBackUntil = now + 60; Log(1, "%s: cannot back round, %s is behind it: a way on from where it stands", r.name.c_str(), what.c_str()); return again(("cannot back round, " + what + " is there, so from here to").c_str()); } }
            else r.behindT = 0;
        }
    } else {
        Path P; for (V2 p : L.p) { PathPt t; t.p = p; t.s = P.pts.empty() ? 0 : P.pts.back().s + Dist(P.pts.back().p, p); if (P.pts.empty() || t.s > P.pts.back().s + 1e-3) P.pts.push_back(t); }
        double Lg = P.Length(); r.backS = P.Project(m.o.p, std::max(0.0, r.backS - 2), r.backS + 6, &lat); left = Lg - r.backS;
        if (left >= 0.3 && P.pts.size() >= 2) {
            const double Ld = 2.5; V2 T = r.backS + Ld <= Lg ? P.At(r.backS + Ld) : P.pts.back().p + Dir(HeadingOf(P.pts.back().p - P.pts[P.pts.size() - 2].p)) * (r.backS + Ld - Lg);
            V2 d = T - m.o.p; double ly = Dot(d, Left(m.o.h)), lx = Dot(d, Dir(m.o.h)), k = 2 * ly / std::max(1.0, ly * ly + lx * lx), g = 0; if (lx < 0) k = ly >= 0 ? 0.5 : -0.5;
            if (hinge) { g = GammaFor(k, G); c.steer = Cl(-g / G.gmax, -1, 1); }
            else if (m.o.steer == Obs::Steer::Wheels) { V2 e = T - (m.o.p - Dir(m.o.h) * G.lf); double ey = Dot(e, Left(m.o.h)), ex = Dot(e, Dir(m.o.h)); k = 2 * ey / std::max(1.0, ey * ey + ex * ex); g = Cl(std::atan(G.lf * k), -G.gmax, G.gmax); c.steer = Cl(-g / G.gmax, -1, 1); }
            else c.steer = Cl(-std::atan2(ly, lx) / (30 * DEG), -1, 1);
            want = std::min(1.0, std::sqrt(2 * 0.5 * std::max(0.0, left - 0.25)));
            if (hinge && std::fabs(m.o.g - g) > 15 * DEG) want = std::min(want, std::fabs(m.o.g - g) > 35 * DEG ? 0.2 : 0.5);   // let the hinge come round first
            for (auto& kv : mach) {   // nothing in the way just ahead
                const MachineView& o = kv.second; if (kv.first == m.o.name || now - o.seen > 1) continue;
                std::vector<V2> pts{o.o.p}; if (o.o.headingKnown && o.o.kind != Kind::Person) { Geometry og = GeometryOf(o.o); for (double s : {0.5, 1.0}) pts.push_back(o.o.p - Dir(o.o.h) * (s * (og.lf + og.lr + 2.2))); }
                for (V2 b : pts) { V2 e = b - m.o.p; double fw = Dot(e, Dir(m.o.h)), sd = std::fabs(Dot(e, Left(m.o.h))); if (fw > 0 && fw < 12 && sd < 3.4) { double lim = std::sqrt(2 * 0.5 * std::max(0.0, fw - 5)); if (lim < want) { want = lim; what = kv.first; } } }
            }
            r.why = want < 0.15 && !what.empty() ? "waiting: " + what + " ahead" : "turning round, to " + to;
            if (want < 0.15) { c.drive = 0; c.brake = 1; r.lastMoveT = now; } else SpeedTo(r, v, want, c);
        }
    }
    if (hinge) HingeRate(r, m, c);
    // its whole body against every other machine's (the checks above look only behind and ahead of it): a turn swings the body
    // sideways, and one turning round at a dump swung into a truck that stood beside it. Closer than about 0.3 m between bodies (3.3 m
    // between their middle lines) and closing: it stops, and after 8 s works the rest out again from where it stands
    if (left >= 0.3 && (c.drive != 0)) {
        const std::vector<V2> mine = BodyAt(m.o, m.o.p, m.o.h, m.o.g); double dmin = 1e9; std::string who;
        for (auto& kv : mach) {
            const MachineView& o = kv.second; if (kv.first == m.o.name || now - o.seen > 1 || o.o.kind == Kind::Person || Dist(o.o.p, m.o.p) > 30) continue;
            for (V2 b : BodyAt(o.o, o.o.p, o.o.h, o.o.g)) for (V2 q : mine) if (double d = Dist(b, q); d < dmin) { dmin = d; who = kv.first; }
        }
        const bool closing = r.swingT >= 0 && now - r.swingT < 0.5 && dmin < r.swingD - 0.005;
        r.swingD = dmin; r.swingT = now;
        if (dmin >= 3.5) r.swingHold = false; else if (dmin < 3.3 && closing) r.swingHold = true;   // (held till they are apart again)
        if (r.swingHold) {
            c.drive = 0; c.brake = 1; r.why = "waiting: " + who + " beside it"; r.lastMoveT = now;
            if (r.behindT <= 0) r.behindT = now;
            if (now - r.behindT > 8 && std::fabs(v) < 0.1) { r.behindT = 0; r.swingHold = false; r.noBackUntil = now + 60; Log(1, "%s: turning round would swing it into %s: a way on from where it stands", r.name.c_str(), who.c_str()); return again(("clear of " + who + ", again to").c_str()); }
            return true;
        }
    }
    if (ground && left >= 0.3 && r.backS > 0.5) {   // the body close to a wall or a drop, whatever the plan said: stop here and plan the rest again
        V2 hg = m.o.p - Dir(m.o.h) * G.lf, rd = Dir(hinge ? m.o.h - m.o.g : m.o.h) * -1.0; V2 rear = hinge ? hg + rd * G.lr : hg;
        for (V2 b : {m.o.p + Dir(m.o.h) * 1.2, m.o.p, hg, rear, rear + rd * 2.4}) if (ground->In(b, 1) && ground->ledgeD[ground->At(b)] < 0.7) {
            c.drive = 0; c.brake = 1; if (std::fabs(v) >= 0.1) return true;
            Log(1, "%s: close to a wall or a drop while turning round: stops and works the rest out again", r.name.c_str());
            return again("turning round, again to"); }
    }
    // (3.5 m, and 4.5 backing straight out: a full one setting off from a load place that leans slid 2.5 to 3 m off and was planned
    // again, turn round, back out, turn round, up to 8 times and a minute at Load 1 on NE-ORE. Walls, drops and machines are looked
    // out for on their own, above)
    if (std::fabs(lat) > 3.5) { c.drive = 0; c.brake = 1; if (std::fabs(v) >= 0.1) return true; Log(0, "%s: off its line turning round", r.name.c_str()); return again("off its line turning round, again to"); }
    if (left < 0.3) {
        c.drive = 0; c.brake = 1; if (std::fabs(v) >= 0.1) return true;
        bool rev = L.rev; r.path.turn.erase(r.path.turn.begin()); r.backS = 0; r.iv = 0; r.s = 0; r.lastMoveT = now; r.lastMoveP = m.o.p;
        // how far off: where it stands now against where the plan has it, before the hinge or the wheels come round for the next leg
        V2 at = r.path.turn.empty() ? (r.path.pts.empty() ? m.o.p : r.path.pts[0].p) : r.path.turn.front().p[0];
        double off = Dist(at, m.o.p), turn = r.path.turn.empty() ? 0 : std::fabs(Wrap(r.path.turn.front().h[0] - m.o.h));
        if (off > 1.5 || turn > 20 * DEG) {
            Log(0, "%s: %.1f m and %.0f deg off its turn after a leg %s: works the rest out again", r.name.c_str(), off, turn / DEG, rev ? "backwards" : "forwards");
            return again("turning round, again to");
        }
        if (r.path.turn.empty()) r.turnSince = -1;   // turned round: on its way
        return true;
    }
    if (now - r.lastMoveT > 20) { r.turnSince = -1; r.resume = r.st; r.st = Run::Blocked; r.t0 = now; r.why = "stuck: it does not move"; Log(2, "%s: stuck turning round, it does not move (retries in 30 s)", r.name.c_str()); c.drive = 0; c.brake = 1; return false; }
    return true;
}

// drive along the path, stopping at sStop (path metres). Returns the metres left to sStop.
double Board::Follow(TruckRun& r, const MachineView& m, double sStop, Controls& c, double vmax) {
    Geometry G = GeometryOf(m.o);
    const Path& P = r.path; double L = P.Length(), v = m.o.v;
    double lat = 0; r.s = P.Project(m.o.p, std::max(0.0, r.s - 3), r.s + (P.planned ? 8 : 25), &lat);
    double Ld = P.planned ? Cl(2.2 + 0.9 * std::fabs(v), 3.2, 11.0) : Cl(4.5 + 1.1 * std::fabs(v), 5.0, 13.0);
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
    bool hinge = m.o.steer == Obs::Steer::Hinge; double g = 0, turn = 0;
    if (hinge) { g = GammaFor(k, G); c.steer = Cl(-g / G.gmax, -1, 1); }
    else if (m.o.steer == Obs::Steer::Wheels) {   // its place is its front axle: the curve is the rear axle's, lf behind
        V2 e = T - (m.o.p - Dir(m.o.h) * G.lf); double ey = Dot(e, Left(m.o.h)), ex = Dot(e, Dir(m.o.h)); k = 2 * ey / std::max(1.0, ey * ey + ex * ex); if (lx < 0) k = ly >= 0 ? 0.5 : -0.5;
        g = Cl(std::atan(G.lf * k), -G.gmax, G.gmax); c.steer = Cl(-g / G.gmax, -1, 1);
    } else { turn = std::atan2(ly, lx); c.steer = Cl(-turn / (30 * DEG), -1, 1); }   // tracks: steer is how fast it turns
    double left = sStop - r.s;
    double vCurve = std::sqrt(1.7 / std::max(std::fabs(k), 1e-3));
    double vStop = std::sqrt(2 * 0.9 * std::max(0.0, left - 0.4));
    if (P.planned) {
        auto it = std::upper_bound(P.pts.begin(), P.pts.end(), r.s - 6, [](double at, const PathPt& pt) { return at < pt.s; });
        for (; it != P.pts.end() && it->s < r.s + 40; ++it)
            vmax = std::min(vmax, std::sqrt(it->v * it->v + 2 * 0.8 * std::max(0.0, it->s - r.s - 6)));
    }
    for (auto& q : P.ride) if (q.first > r.s - 6 && q.first < r.s + 40) vmax = std::min(vmax, std::sqrt(q.second * q.second + 2 * 0.8 * std::max(0.0, q.first - r.s - 6)));   // rough ground: slow before it, until the back wheels are over it
    double want = std::min({vmax, vCurve, vStop});
    if (hinge && std::fabs(m.o.g - g) > 20 * DEG && std::fabs(v) < 1.0) want = std::min(want, 0.6);   // let the hinge come round
    if (left < 0.4) want = 0;
    if (hinge && P.planned && r.s < 8 && r.legWhy.rfind("turning round", 0) == 0) HingeRate(r, m, c);   // (setting off from a turn in several goes: still close to the walls)
    if (want <= 0.05) c.steer = hinge || m.o.steer == Obs::Steer::Wheels ? c.steer : 0;
    else if (std::fabs(turn) > 40 * DEG) { r.iv = 0; c.drive = 0; c.brake = std::fabs(v) > 0.6 ? 0.6 : 0; return left; }   // turns on the spot first
    SpeedTo(r, v, want, c);
    (void)lat;
    return left;
}

void Board::StepTruck(TruckRun& r, const MachineView& m, Controls& c) {
    Job* j = FindJob(r.job);
    // the body's weight is believed once it has been seen to be a load, or to change: a read that stays at 0 (a build where it is not
    // where the board looks, a loader that does not add to it) would have every truck taken for empty
    if (m.o.kgKnown && std::isfinite(m.o.kg) && !r.kgLive) { if (r.kgFirst < 0) r.kgFirst = m.o.kg; if (m.o.kg > 1000 || std::fabs(m.o.kg - r.kgFirst) > 400) r.kgLive = true; }
    bool sent = r.st == Run::ToPark || r.st == Run::Parked || (r.st == Run::Blocked && r.resume == Run::ToPark);   // sent somewhere, not on a job's round
    // one of several load points, and this one stands still (stopped, or paused): an empty truck that has not got to it goes to one that runs
    // (a loaded one goes on to the dump, which is the same, as that point's truck: paused, it stood on the road the others use)
    if (j && j->group && !sent && (!j->active || j->paused)) {
        const bool toLoad = r.st == Run::ToLoad || (r.st == Run::Blocked && r.resume == Run::ToLoad), full = r.loaded || r.st == Run::ToDump || r.st == Run::Tipping || r.st == Run::Lowering || (r.st == Run::Blocked && r.resume == Run::ToDump);
        const bool inBay = r.st == Run::Loading || (toLoad && r.holdsGoal) || (!full && r.bucketsIn > 0);
        if (!inBay) if (Job* n = LoadPoint(r, j, m.o.p); n != j) {
            Log(1, "%s: %s stands still: it goes %s", r.name.c_str(), j->name.c_str(), full ? ("on as " + n->name + "'s").c_str() : ("to load at " + n->name).c_str()); j = n;
            if (toLoad && !full) { ReleaseLocks(r, true); ReleaseGoal(r); StartLeg(r, m, Run::ToLoad, j->load, "empty, to"); }
        }
    }
    if ((!j || !j->active) && !sent) {
        if (r.st != Run::Idle) StopRun(r, j ? "job stopped" : "no job");
        r.controlling = false; return;
    }
    if (!m.o.drivable || !m.o.headingKnown) { ReleaseLocks(r, true); ReleaseGoal(r); ReleaseLeaving(r); r.controlling = false; r.why = m.o.whyNot.empty() ? "the board cannot drive this machine (no pose for its kind)" : m.o.whyNot; return; }
    if (m.o.name == seated && !set.driveWhileSeated && r.st == Run::Parked) { ReleaseLocks(r, true); ReleaseGoal(r); ReleaseLeaving(r); r.st = Run::Idle; r.controlling = false; r.why.clear(); return; }   // yours again
    if (m.o.name == seated && !set.driveWhileSeated) {
        // at the place, loading or tipping: it keeps its turn there while you sit in it (live 18 Dec: a truck backed in under one
        // still tipping); driven off the place, the turn goes
        Place sp; const bool atPlace = (r.st == Run::Loading || r.st == Run::Tipping || r.st == Run::Lowering) && GoalOf(r, sp) && Dist(m.o.p, sp.p) < 15;
        ReleaseLocks(r, true); if (!atPlace) { ReleaseGoal(r); ReleaseLeaving(r); }
        r.controlling = false; r.why = "you are driving it: the board waits"; return;
    }
    r.controlling = true;
    if (j && j->paused && !sent) { c.brake = 1; c.park = std::fabs(m.o.v) < 0.1 ? 1 : 0; r.why = "paused"; return; }

    double vmaxRoad = set.maxSpeed / 3.6, vmaxLane = set.laneSpeed / 3.6;
    switch (r.st) {
    case Run::Idle:
        if (!j) { r.controlling = false; return; }
        if (j->draining && !r.loaded && j->group) j = LoadPoint(r, j, m.o.p);
        if (j->draining && !r.loaded) { r.controlling = false; r.why = "finished for the shift"; return; }
        // trucks set off one at a time, a few seconds apart, so a row of them does not all pull out at once
        if (now - lastSetOff < 4) { c.brake = 1; r.why = "waiting to set off"; return; }
        lastSetOff = now;
        if (LoadedNow(r, m, j)) StartLeg(r, m, Run::ToDump, j->dump, "loaded, to");
        else { j = LoadPoint(r, j, m.o.p); StartLeg(r, m, Run::ToLoad, j->load, "empty, to"); }
        if (r.cycleStart < 0) r.cycleStart = now;
        c.brake = 1; return;
    case Run::ToLoad: case Run::ToDump: case Run::ToPark: {
        Place goalPlace; if (!GoalOf(r, goalPlace)) { StopRun(r, "its place was deleted"); return; }
        const Place* gp = &goalPlace;
        if (r.ask || r.planning) {   // no route yet: stand still
            r.sPlan = -1; c.brake = 1; c.park = std::fabs(m.o.v) < 0.1 ? 1 : 0; r.why = "finding the way to " + gp->name; r.lastMoveT = now; r.lastMoveP = m.o.p;
            if (r.ask && std::fabs(m.o.v) < 0.15 && !netBusy && !graphDirty && !gridDirty && ground) AskRoute(r, m);
            return;
        }
        if (r.freeing) { Freeing(r, m, c); return; }
        if (r.makingWay) { MakingWay(r, m, c); return; }
        if (!r.path.turn.empty()) { Manoeuvre(r, m, gp->name, c); return; }   // a turn in several goes first
        if (r.backing) {   // out backwards first, straight, until there is room to turn
            if (r.s == 0) { r.s = 1e-6; r.backP = m.o.p; r.backH = m.o.h; }
            double gone = -Dot(m.o.p - r.backP, Dir(r.backH)), left = r.path.back - gone, v = m.o.v; std::string what; double lim = BehindLimit(m, what);
            if (m.o.steer == Obs::Steer::Tracks && ground) {
                // Stop and survey the way out again if the tracks drift, a road
                // appears or the ground changes during a long straight reverse.
                V2 reverse = Dir(m.o.h) * -1;
                bool clear = std::fabs(Dot(m.o.p - r.backP, Left(r.backH))) < 0.6 &&
                             std::fabs(Wrap(m.o.h - r.backH)) < 5 * DEG;
                Geometry body = GeometryOf(m.o);
                double end = body.lf + body.lr + 2.6 + Cl(left, 0, 4);
                for (double s = 0; clear && s <= end; s += 0.5) {
                    V2 p = m.o.p + reverse * s;
                    clear = ground->Mul(p, reverse, false) >= 0 && (!net || net->onRoad.empty() || !net->onRoad[ground->At(p)]);
                }
                if (!clear) {
                    c.brake = 1; r.iv = 0; r.ask = true; r.backing = false;
                    r.legWhy = "backing line changed, again to"; ReleaseLocks(r, true); return;
                }
            }
            double lat = 0, hr = 0, along = 9; if (!r.path.backOut.empty()) { std::string w2; left = BackAlong(r, m, r.path.backOut, c, lat, hr, along, w2); gone = r.backS; }
            if (Dist(m.o.p, r.lastMoveP) > 1.0) { r.lastMoveP = m.o.p; r.lastMoveT = now; }
            if (left < 0.3) { c.brake = 1; if (std::fabs(v) < 0.1) { r.backing = false; r.iv = 0; r.s = 0; r.lastMoveT = now; r.lastMoveP = m.o.p; } return; }
            double want = std::min({r.path.backOut.empty() ? 1.2 : along, std::sqrt(2 * 0.4 * left), lim}); r.why = lim < 0.3 ? "waiting: " + what + " behind it" : "backing out, to " + gp->name;
            if (want < 0.15) {
                c.brake = 1; r.lastMoveT = now; if (r.behindT <= 0) r.behindT = now; if (lim < 0.3) Held(r, what);
                // (straight back as well, not only a planned back-out: one stood behind a parked truck, or a loader full and waiting
                // for it, for ever and said nothing)
                if (now - r.behindT > 8) { r.behindT = 0; r.noBackUntil = now + 60; r.ask = true; r.path = Path(); r.s = 0; r.backing = false; r.iv = 0; r.legWhy = "cannot back out, " + what + " is there, so from here to"; ReleaseLocks(r, true); }
                return;
            }
            r.behindT = 0; BackTo(r, v, want, 0.8, c);
            // it pushes back hard and does not move: something behind it the map does not show. Remembered, and a way on forwards
            if (c.drive < -0.6 && std::fabs(v) < 0.15) { if (r.pushT < 0) r.pushT = now; } else r.pushT = -1;
            if (r.pushT >= 0 && now - r.pushT > 4 && gone < 1) {
                Geometry G = GeometryOf(m.o); LearnBad(r, m.o.p - Dir(m.o.h) * G.lf - Dir(m.o.h - m.o.g) * (G.lr + 2), "behind it"); r.unstuck++; r.pushT = -1; c.drive = 0; c.brake = 1; r.iv = 0;
                if (r.unstuck > 3) { Unstick(r, m, c, "backing out"); return; }
                Log(1, "%s: stuck backing out at %.0f, %.0f: does not move, so a way on forwards", r.name.c_str(), m.o.p.x, m.o.p.z);
                r.noBackUntil = now + 60; r.ask = true; r.path = Path(); r.s = 0; r.backing = false; r.legWhy = "forwards instead, to"; ReleaseLocks(r, true); return;
            }
            if (std::fabs(lat) > 4.5) { StartLeg(r, m, r.st, r.goal, "off its line backing out, again to"); c.drive = 0; c.brake = 1; return; }
            if (now - r.lastMoveT > 5 && gone > 1 && r.backTries < 2) {   // held by something behind it: it has made some room, so look for a way from here
                r.backTries++; r.ask = true; r.path = Path(); r.s = 0; r.backing = false; r.iv = 0; r.legWhy = "cannot back any further, so from here to"; ReleaseLocks(r, true); c.drive = 0; c.brake = 1;
                Log(1, "%s: backed %.0f m and something holds it there: looks for a way from where it stands", r.name.c_str(), gone); return;
            }
            if (now - r.lastMoveT > 20) { r.resume = r.st; r.st = Run::Blocked; r.t0 = now; r.why = "stuck: it does not move"; Log(2, "%s: stuck backing out, it does not move (retries in 30 s)", r.name.c_str()); c.drive = 0; c.brake = 1; }
            return;
        }
        double L = r.path.Length(), sStop = L;
        const bool wasYielding = r.yielding, wasWaiting = !r.waitingFor.empty(); r.yielding = false; r.waitingFor.clear();
        // its turn at the place it leaves is kept until it is clear of it; but not while it stands and waits for a one-lane road
        // a little way off: the next truck may be on that very road, and could not get off it for the place
        if (r.leaving) { Place lpt; const Place* lp = PlaceOrSpot(r.leaving, lpt); if (!lp || (Dist(m.o.p, lp->p) > 30 && r.s > 15) || r.s > 60 || ((wasYielding || wasWaiting) && std::fabs(m.o.v) < 0.3 && Dist(m.o.p, lp->p) > GeometryOf(m.o).len + 6)) ReleaseLeaving(r); }
        if (r.clearing) { Place cpt; const Place* cp = PlaceOrSpot(r.clearing, cpt); if (!cp || Dist(m.o.p, cp->p) > 150) r.clearing = 0; }
        // It waits for a one-lane road that one coming to the place it leaves still holds, its tail just off the road's end: that one
        // waits for the place, this one for the road. The place goes to the one that waits for it, and the road comes free once it is in
        // (not while it still stands on the place or by it: the place is no use to the other till this one is off it, and that one,
        // given the place, drove up nose to nose with it and neither moved for 6 minutes. NE-ORE, 16 Dec, Load 1 at the pit mouth)
        Place lpt2; const Place* lp2 = r.leaving ? PlaceOrSpot(r.leaving, lpt2) : nullptr;
        if (r.leaving && lp2 && Dist(m.o.p, lp2->p) > GeometryOf(m.o).len + 8) for (auto& kv : runs) {
            const TruckRun& t = kv.second; if (kv.first == r.name || t.goal != r.leaving || t.holdsGoal || !t.controlling) continue;
            bool mine = false; for (auto& sp : r.path.spans) if (sp.s1 > r.s && t.held.count(sp.sec)) mine = true;
            if (mine) { Log(0, "%s: lets %s into %s, which holds the road it waits for", r.name.c_str(), kv.first.c_str(), [&] { Place pt; const Place* p = PlaceOrSpot(r.leaving, pt); return p ? p->name : std::string("the place"); }().c_str()); ReleaseLeaving(r); break; }
        }
        // whose turn at the place: one truck at a time at a load or dump place
        if (r.st != Run::ToPark && !r.holdsGoal) {
            auto it = goalLock.find(r.goal);
            bool free = it == goalLock.end();
            if (!free) {   // a turn left by a truck that is not going there any more frees itself
                auto o = runs.find(it->second);
                bool stale = o == runs.end() || o->second.st == Run::Idle || (o->second.goal != r.goal && o->second.leaving != r.goal);
                if (stale) { goalLock.erase(it); free = true; }
            }
            // the turn goes to the nearest that is on its way, not to the first that asks: one further back would be held up
            // by those in front of it. It can still change while the one that has it is a long way off
            // (one going to the stand by the place: its way ends there, the place is a further step on)
            // (one that stands at a waiting spot the user set is next, the first spot first, whoever else is on the way: board_wait.cpp)
            // (of those at spots, the one that has stood there longest: by the spot's number, the first spot first, trucks that came to
            // spot 1 one after another were loaded in turn while those at spots 2 and 3 stood for good: 13 minutes in the simulator)
            // (and one that has stood and waited TURN_AGE s, at a spot or by the place, counts by how long it has stood: TurnToGo)
            if (!(r.queueFor && r.queueFor == r.goal && r.queueSlot >= 0)) { r.spotAt = -1; r.movesUp = false; } else if (r.spotAt < 0 && AtWaitSpot(r)) r.spotAt = now;
            auto toGo = [&](const TruckRun& t) { return TurnToGo(t, *gp); }; double mineLeft = toGo(r);
            if (!(r.ask || r.planning || r.path.pts.empty()) && mineLeft < 1e8) { r.goalLeft = std::max(0.0, mineLeft); r.goalLeftAt = now; r.goalLeftFor = r.goal; }
            if (!free) {
                TruckRun& h = runs[it->second]; double his = toGo(h);
                // (one that stands at a waiting spot counts as next, not as nearer than one that is nearer: it took the turn from a
                // truck 65 m from the dump on the one-lane road in, from its spot 210 m off before that road, and then had no room
                // past the road for as long as that one stood there. Neither moved again)
                // (and so with one that is next for having stood and waited: the turn is not taken from one that drives in ahead of it.
                // That one stopped where it was, by the mark, without the turn, in the way of the one that had it)
                const double myWay = AtWaitSpot(r) ? Dist(m.o.p, gp->p) : L - r.s;
                const bool nearer = h.path.pts.empty() || h.ask || h.planning || h.path.Length() - h.s > myWay + 12;
                if (nearer && h.holdsGoal && h.goal == r.goal && h.leaving != r.goal && (h.st == Run::ToLoad || h.st == Run::ToDump) && his > set.waitDist + 20 && his > mineLeft + 12) { h.holdsGoal = false; goalLock.erase(it); free = true; }
            }
            // each has just left the place the other wants, and neither is clear of it: both would wait for ever. Both turns are
            // given up, and the two pass one another like any that meet
            if (!free) {
                TruckRun& h = runs[it->second]; const MachineView* hm = Mach(h.name);
                if (r.leaving && h.leaving == r.goal && h.goal == r.leaving && !h.holdsGoal && hm && std::fabs(hm->o.v) < 0.1 && std::fabs(m.o.v) < 0.1) {
                    if (r.swapT <= 0) r.swapT = now;
                    if (now - r.swapT > 4) { Log(0, "%s and %s wait for each other: both give up their turn and pass", r.name.c_str(), h.name.c_str()); r.swapT = h.swapT = 0; ReleaseLeaving(h); ReleaseLeaving(r); it = goalLock.find(r.goal); free = it == goalLock.end(); }
                } else r.swapT = 0;
            }
            if (free) for (auto& kv : runs) { const TruckRun& t = kv.second; if (kv.first != r.name && t.goal == r.goal && t.st == r.st && t.controlling && !t.holdsGoal && toGo(t) < mineLeft - 12 && t.blockedBy != r.name && !(t.heldBy == r.name && now - t.heldAt < 2)) free = false; }   // (not one that stands behind this one, held up by it)
            std::string fillBy; if (free && FillWait(r, &fillBy)) free = false;   // a fill site: another tips too close to its spot
            std::string clearBy; if (free && !PlaceCleared(r, *gp, &clearBy)) free = false;   // it stays at its waiting spot till the one before it is out of the way (board_wait.cpp)
            const bool aged = r.turnStandT >= 0 && now - r.turnStandT > TURN_AGE;
            {
                // At a place with waiting spots, one that stands and waits its turn on the way in (the spots were taken when it came) was
                // never next: each truck that came later went to a spot and from there to the place, and it stood by the dump for 9
                // minutes. Once it has stood a little it counts by how long it has stood, as those at the spots do: the longest first
                // (only one that has passed the spots, more than 20 m: one still by them gets a spot in its turn, the longest waiting
                // first, and was given the turn standing in line behind the others at the mouth of the road)
                double dSpot = 1e18; for (auto& ws : gp->waits) dSpot = std::min(dSpot, Dist(m.o.p, ws.p));
                // (and one that stands at its spot: of all that stand and wait, at a spot or by the place, the one that has stood longest)
                if (free || (r.queueFor && !AtWaitSpot(r)) || !WaitSlots(r.goal) || std::fabs(m.o.v) > 0.5 || (!AtWaitSpot(r) && dSpot <= r.spotNear + 20 && L - r.s > set.waitDist + 20)) r.turnStandT = -1;
                else if (r.turnStandT < 0 && std::fabs(m.o.v) < 0.3) r.turnStandT = now;
            }
            if (free) { if (aged) r.standFor = r.goal; goalLock[r.goal] = r.name; r.holdsGoal = true; }   // (its turn for having waited: kept till it is there, as from a waiting spot, or the next one at a spot took it back at once)
            else if (r.queueFor == r.goal) { auto w = goalLock.find(r.goal); r.waitingFor = "waiting its turn at " + gp->name + (r.queueSlot >= 0 ? (StandsShort(r) ? ", just short of its waiting spot" : ", at its waiting spot") : ", off the way by it") + (w == goalLock.end() ? (clearBy.empty() ? std::string() : " (until " + clearBy + " is clear)") : " (" + w->second + " is there)"); }   // on to its stand (QueueStand)
            else {
                double hold = GoalHold(r);
                // and behind the others that wait for it, not up alongside them: on open ground each comes its own way
                if (r.path.planned) for (auto& kv : runs) {
                    const TruckRun& t = kv.second; const MachineView* tm = kv.first == r.name || t.goal != r.goal || t.st != r.st || t.holdsGoal || !t.controlling ? nullptr : Mach(kv.first); if (!tm || toGo(t) >= mineLeft) continue;
                    // (not behind one that drives on along a one-lane road ahead of it: it goes in behind that one, as any follows another.
                    // Counted where that one was, the wait came onto the road and so back before it: the follower stood off the road for as
                    // long as the other was on it, on a 526 m stretch for minutes. On open ground it still comes in behind, not alongside)
                    // (only when that one's own plan has it stop off the lane: one that will stand on it, for a roller say, is waited for
                    // before the road as ever)
                    bool clears = t.sPlan >= 0; for (auto& sp : t.path.spans) if (t.sPlan > sp.s0 - 2 && t.sPlan < sp.s1 + 2) clears = false;
                    const bool drives = std::fabs(tm->o.v) > 0.5 && clears;
                    for (const PathPt& q : r.path.pts) if (q.s > r.s - 1 && q.s < hold && Dist(q.p, tm->o.p) < 17) {
                        bool lane = false; for (auto& sp : r.path.spans) if (q.s > sp.s0 - 2 && q.s < sp.s1 + 2) lane = true;
                        if (!(drives && lane)) hold = q.s; break; }
                }
                for (size_t i = r.path.spans.size(); i-- > 0;) { const Span& sp = r.path.spans[i]; if (sp.s1 > hold - 14.5 && sp.s0 < L && r.s < sp.s0) hold = std::min(hold, HoldBefore(r, i)); }   // never on a one-lane road (and clear of those who come off it); one already on it drives on
                // and clear of the way out of the place: those leaving it back out, then most often drive off along the way the waiting
                // ones come in by (Load 1, NE-ORE, 16 Dec: the next one waited its turn in the pit's only way out, and nothing moved)
                if (const Claim* X = ExitWay(r.goal); X && hold > r.s) { const double h = ClearOfClaim(r, *X, hold, std::max(r.s, hold - 150)); hold = h >= 0 ? h : std::max(r.s, hold - 150); }
                else if (!X && hold > r.s && L - r.s > 100 && r.path.planned && r.path.manualS < 0) {   // (one that set off from close by, already in that way: as before)
                    // (how they leave it not known yet, the first time, or the place has been moved: the one leaving may well drive out the
                    // way this one comes in, so it waits clear of the last of that way off the road, as it would of a known way out. The first
                    // truck to come waited its turn in the 7 m cut to the place, the one loaded there met it nose to nose, and neither moved)
                    Claim E; auto add = [&](V2 p, V2 d) { E.p.push_back(p); E.d.push_back(d); E.x0 = std::min(E.x0, p.x); E.x1 = std::max(E.x1, p.x); E.z0 = std::min(E.z0, p.z); E.z1 = std::max(E.z1, p.z); };
                    size_t k = r.path.pts.size() - 1;
                    for (double x = L; x >= std::max(r.s, L - 100); x -= 2) { while (k > 0 && r.path.pts[k].s > x) k--; if (r.path.pts[k].road) break; bool lane = false; for (auto& sp : r.path.spans) if (x > sp.s0 - 1 && x < sp.s1 + 1) lane = true; if (lane) break; V2 a = r.path.At(x), b = r.path.At(x - 1); add(a, (b - a) * (1 / std::max(1e-6, Dist(a, b)))); }
                    if (E.p.size() >= 2) { const double h = ClearOfClaim(r, E, hold, std::max(r.s, hold - 150)); hold = h >= 0 ? h : std::max(r.s, hold - 150); }
                }
                // and again never on a one-lane road it has yet to go onto: pulled back clear of the way out, the wait could come to lie
                // on the last metres of the road, facing the one leaving
                for (size_t i = r.path.spans.size(); i-- > 0;) { const Span& sp = r.path.spans[i]; if (sp.s1 > hold - 14.5 && sp.s0 < L && r.s < sp.s0) hold = std::min(hold, std::max(r.s, HoldBefore(r, i))); }
                // a stand by the place past the last one-lane road, and nobody at it: on to that road, and up it when there is room
                // (TryChain, RoomAfter); with the road its own, it goes to the stand. Waiting by the place, not at the road's far start
                if (!r.path.spans.empty() && r.s < r.path.spans.back().s0 && hold < r.path.spans.back().s1 && QueueFree(r)) hold = r.path.spans.back().s0 + 1;
                if (hold < sStop) { sStop = std::max(hold, r.s); { auto w = goalLock.find(r.goal); r.waitingFor = "waiting its turn at " + gp->name + (w == goalLock.end() ? (fillBy.empty() ? " (one nearer goes first)" : " (" + fillBy + " tips close by)") : " (" + w->second + " is there)"); } }
            }
        }
        // one-lane sections ahead
        ReleaseLocks(r, false);
        // One that stands at its waiting spot is not coming along any road: it keeps none, also when the spot lies on one or just past its end.
        // It asks again when it goes on. (Kept, the truck loaded at the place gave way on the way out to one parked there waiting for that very
        // place: both stood for good. Seen in the simulator on a copy of a real site, not yet in the game)
        const bool atSpot = AtWaitSpot(r) && !r.holdsGoal && std::fabs(m.o.v) < 0.3;
        if (atSpot) { for (int sec : r.held) { SecLock& k = locks[sec]; k.users.erase(r.name); if (k.users.empty()) k.entry = -1; } r.held.clear(); for (auto& kv : locks) kv.second.waiting.erase(r.name); }
        if (j && j->draining && !r.loaded && r.st == Run::ToLoad && !NearestPark(m.o.p)) {
            bool inOneLane = false;
            for (auto& sp : r.path.spans) if (r.s > sp.s0 - 2 && r.s < sp.s1 + 11) inOneLane = true;
            if (!inOneLane) {
                StopRun(r, "finished for the shift");
                c.brake = 1; c.park = 1;
                return;
            }
        }
        {   // it stops short of the next one anyway: it does not keep that road from others meanwhile
            bool inside = false; for (auto& sp : r.path.spans) if (r.held.count(sp.sec) && r.s > sp.s0 - 2 && r.s < sp.s1 + 11) inside = true;
            if (!inside) for (auto& sp : r.path.spans) if (sp.s0 > r.s + 2 && sStop < sp.s0 && r.held.count(sp.sec) && !PassingWaiters(r, m, sp.sec)) { SecLock& k = locks[sp.sec]; k.users.erase(r.name); if (k.users.empty()) k.entry = -1; r.held.erase(sp.sec); }
        }
        for (size_t i = 0; i < r.path.spans.size() && !atSpot; i++) {
            const Span& sp = r.path.spans[i];
            if (sp.s1 < r.s || r.held.count(sp.sec)) continue;
            if (sp.s0 - r.s > set.holdDist + 60 || sStop < sp.s0) break;
            // (near: close to it, or at the spot HoldBefore keeps it to, which can be further back than that: one that stood there
            // never came near and never asked for the road, and stood behind a truck backing in to the place it had left for ever)
            bool near = sp.s0 - r.s < set.holdDist + 30 || HoldBefore(r, i) - r.s < 3;
            const bool got = near && TryChain(r, i);
            // the last one-lane road to the place is its own now, and the place is taken: to the stand by it, off the way (QueueStand)
            if (got && gp && r.st == Run::ToLoad && !r.holdsGoal && !r.queueFor && r.held.count(r.path.spans.back().sec) && QueueFree(r)) {
                r.queueFor = r.goal; r.ask = true; r.legWhy = "up the one-lane road, to wait its turn off the way by"; c.drive = 0; c.brake = 1;
                { V2 qp; double qh; QueueStand(r, &qp, &qh); Log(0, "%s: %s is taken: waits its turn at the stand by it, off the way (%.0f, %.0f h %.0f)", r.name.c_str(), gp->name.c_str(), qp.x, qp.z, qh / DEG); } return;
            }
            if (!got) {
                double hold = std::max(r.s, HoldBefore(r, i));
                if (hold < sStop) {
                    sStop = hold; r.yielding = near;
                    std::string who; for (auto& u : locks[sp.sec].users) who += (who.empty() ? "" : ", ") + u;
                    if (near) r.waitingFor = r.noRoom ? "waiting before a one-lane road: no room at the other end yet" : who.empty() ? "giving way on a one-lane road (one waits longer)" : "giving way on a one-lane road (" + who + " coming)";
                }
            }
            break;
        }
        // in line for a one-lane road: each one a truck's length and the gap behind the one in front that goes in by the same end,
        // until that one is on it. Coming from different sides, they would get to its end side by side and hold each other up
        // (only at an end: a bit of route that joins it in the middle and leaves it again, going round a truck say, is no end to queue at)
        for (const Span& sp : r.path.spans) {
            if (sp.s0 < r.s + 1 || sp.entry < 0) continue;
            const double mine = sp.s0 - r.s; if (mine > set.holdDist + 90) break;
            for (auto& kv : runs) {
                const TruckRun& t = kv.second; if (kv.first == r.name || !t.controlling || t.ask || t.planning || !(t.st == Run::ToLoad || t.st == Run::ToDump || t.st == Run::ToPark)) continue;
                const MachineView* tm = Mach(kv.first); if (!tm) continue;
                // (only behind one that goes on, or waits for this road itself: not behind one that stands for another reason)
                if (std::fabs(tm->o.v) < 0.3 && !t.yielding && !t.held.count(sp.sec) && t.waitingFor.rfind("in line", 0) != 0) continue;
                if (t.blockedBy == r.name) continue;   // (never behind one that stands because this one is in its way: each would wait for the other)
                if (r.holdsGoal && t.noRoom && t.goal == r.goal && !t.holdsGoal) continue;   // (nor, with the turn at the place, behind one that has no room past the road for as long as this one has not gone: it waits for this one)
                for (const Span& q : t.path.spans) if (q.sec == sp.sec && q.entry == sp.entry && t.s < q.s0 + 1) {
                    const double theirs = q.s0 - t.s; if (theirs >= mine - 0.5 && !(std::fabs(theirs - mine) < 0.5 && kv.first < r.name)) break;
                    const double at = std::max(r.s, sp.s0 - theirs - GeometryOf(Kind::Hauler).len - set.keepDist);
                    if (at < sStop) { sStop = at; if (at - r.s < 1) r.waitingFor = "in line for a one-lane road behind " + kv.first; }
                    break;
                }
            }
            break;
        }
        if (WaitStep(r, m, sStop)) { c.drive = 0; c.brake = 1; return; }   // a waiting spot the user set for the place: there to wait its turn (board_wait.cpp)
        // a stretch of road being rolled ahead: short of it until the roller has pulled aside (it does, between passes)
        if (!rolls.empty()) { std::string rw; double at = RollHold(r, rw); if (at < sStop) { sStop = std::max(at, r.s); if (at - r.s < 30) r.waitingFor = rw; } }
        // the others' plans: where its way meets one that goes first, it stops short, clear of that one's way (Coordinate)
        if (KeepClear(r, m, L, sStop)) { c.drive = 0; c.brake = 1; return; }   // never waits in the way of one going elsewhere
        r.sPlan = sStop;
        if (r.resvHold < sStop) { sStop = std::max(r.s, r.resvHold); if (sStop - r.s < 25) r.waitingFor = "giving way to " + r.resvFor + " (their ways cross)"; }
        // speed: slower on one-lane stretches, and what is ahead
        double vmax = vmaxRoad;
        for (auto& sp : r.path.spans) if (r.s > sp.s0 - 5 && r.s < sp.s1) vmax = vmaxLane;
        if (r.vCap > 0) vmax = std::min(vmax, r.vCap);
        std::string what; double vObs = ObstacleLimit(r, m, what);
        LookAhead(r, m);   // something that stands on the route further on: a way round it while it drives
        if (r.peekWay && r.s > r.peekS - 1) {   // the new way (the ground changed ahead) has not come in time: it stops and asks from here
            r.peeking = r.peekWay = false; r.wayBadS = -1; r.ask = true; r.path = Path(); r.s = 0; r.legWhy = "the way changed, again to"; ReleaseLocks(r, true); c.drive = 0; c.brake = 1; return; }
        // held up by a truck that waits for the turn this one has (at the place it leaves, or the place both go to):
        // that truck is in front, so it goes first
        if (!r.blockedBy.empty() && now - r.blockedSince > 5) {
            auto o = runs.find(r.blockedBy);
            if (o != runs.end() && !o->second.holdsGoal && o->second.blockedBy != r.name && (o->second.st == Run::ToLoad || o->second.st == Run::ToDump)) {   // (not when each holds up the other: they would hand it back and forth)
                TruckRun& ot = o->second;
                if (r.leaving && ot.goal == r.leaving) { Log(1, "%s: lets %s go first", r.name.c_str(), ot.name.c_str()); ReleaseLeaving(r); r.blockedSince = now; }
                // (only one that is in front by its own way too: this one at the dump, about to back in, gave its turn to one that
                // stood behind it in the way of its backing in, and then stood on that one's way in for good)
                else if (r.holdsGoal && ot.goal == r.goal && (ot.path.pts.empty() || ot.ask || ot.planning || ot.path.Length() - ot.s < L - r.s)) {
                    Log(1, "%s: lets %s go first to %s", r.name.c_str(), ot.name.c_str(), gp->name.c_str());
                    r.holdsGoal = false; goalLock[r.goal] = ot.name; ot.holdsGoal = true; r.blockedSince = now;
                    if (WaitSlots(r.goal)) ot.standFor = ot.goal;   // (a place with waiting spots: and it keeps it, or this one, nearer by its way, took it back at once, every 5 s)
                }
                else if (r.holdsGoal && IsSpot(r.goal) && IsSpot(ot.goal) && SiteOf(ot.goal) == SiteOf(r.goal)) {   // another spot of the same fill site, close to this one's
                    Log(1, "%s: lets %s go first at %s", r.name.c_str(), ot.name.c_str(), FindPlace(SiteOf(r.goal))->name.c_str()); ReleaseGoal(r); r.blockedSince = now;
                }
            }
        }
        // Its turn, and it stands before a one-lane road with no room at the far end: the room there is taken by one that is past
        // the road already, nearer the place by its way, waiting for this one's turn. Neither moved again: live 22 Dec, Dump 1 stood
        // empty for 9 minutes, hauler_2 with the turn 186 m off before Road 21, hauler_5 97 m off just past it. The turn goes to that
        // one, and stays its own till it is there (standFor: this one, called from its waiting spot, would never lose it otherwise,
        // and one at a waiting spot would take it from the other at once)
        if (r.holdsGoal && r.noRoom && r.yielding && r.st != Run::ToPark && std::fabs(m.o.v) < 0.3) {
            if (r.noRoomT < 0) r.noRoomT = now;
            if (now - r.noRoomT > 4) {
                int sec = -1; for (auto& sp : r.path.spans) if (sp.s1 > r.s && !r.held.count(sp.sec)) { sec = sp.sec; break; }
                TruckRun* best = nullptr; double bestLeft = L - r.s - 12;
                if (sec >= 0) for (auto& kv : runs) {
                    TruckRun& t = kv.second; const MachineView* tm = kv.first == r.name ? nullptr : Mach(kv.first);
                    if (!tm || !t.controlling || t.goal != r.goal || t.st != r.st || t.holdsGoal || t.queueFor || t.ask || t.planning || t.freeing || t.path.pts.empty() || std::fabs(tm->o.v) > 0.3) continue;   // (not one at a waiting spot, or on its way to one: its way ends there, not at the place)
                    bool before = false; for (auto& q : t.path.spans) if (q.sec == sec && t.s < q.s0 + 1 && !t.held.count(sec)) before = true;   // (that road is still ahead of it: it would wait for the room too. On it, or past it: it goes on)
                    const double left2 = t.path.Length() - t.s + (t.queueFor && t.queueFor == t.goal ? Dist(t.path.pts.back().p, gp->p) : 0.0);
                    if (!before && left2 < bestLeft) { best = &t; bestLeft = left2; }
                }
                if (best) {
                    Log(1, "%s: lets %s go first to %s: it is past the one-lane road this one waits before, and nearer", r.name.c_str(), best->name.c_str(), gp->name.c_str());
                    r.holdsGoal = false; r.standFor = 0; goalLock[r.goal] = best->name; best->holdsGoal = true; best->standFor = best->goal; r.noRoomT = -1;
                }
            }
        } else r.noRoomT = -1;
        // a machine stands in the way and will not clear it by itself: go round it. Not round a truck that queues ahead
        // One that waits to go onto a one-lane road this truck holds (it has just come off it, or is about to) stands where it
        // waits, nose to nose with this one: this one goes round it at once, and the road stays its own until it has
        // (the same for one that stands before that road for another reason: it waits its turn at the place the road leads to, say)
        auto standsBefore = [&](const TruckRun& w, const MachineView& wm, const TruckRun& h, const MachineView& hm) {   // w stands before a one-lane road h holds, facing h
            if (std::fabs(wm.o.v) > 0.3 || w.waitingFor.empty() || std::fabs(Wrap(hm.o.h - wm.o.h)) < 90 * DEG) return false;
            for (auto& sp : w.path.spans) if (sp.s1 > w.s) return w.s < sp.s0 && sp.s0 - w.s < set.holdDist + 40 && h.held.count(sp.sec) > 0;
            return false;
        };
        bool waitsForMine = false;
        if (!r.blockedBy.empty()) if (auto o = runs.find(r.blockedBy); o != runs.end()) {
            const MachineView* bm = Mach(r.blockedBy);
            if (o->second.yielding) for (int sec : r.held) { auto k = locks.find(sec); if (k != locks.end() && k->second.waiting.count(r.blockedBy) && bm && std::fabs(Wrap(bm->o.h - m.o.h)) > 90 * DEG) waitsForMine = true; }
            if (bm && o->second.controlling && standsBefore(o->second, *bm, r, m)) waitsForMine = true;
        }
        // One that nobody drives and that stood there before this one came up to it will not move off by itself either: round it at once
        bool idle = false;
        if (!r.blockedBy.empty()) if (const MachineView* bm = Mach(r.blockedBy)) { auto o = runs.find(r.blockedBy); idle = (o == runs.end() || !o->second.controlling) && bm->stillSince >= 0 && bm->stillSince < r.blockedSince - 2; }
        if ((!ground || r.path.planned) && !r.blockedBy.empty() && now - r.blockedSince > (waitsForMine || idle ? 3 : 8) && now > r.dodgeAt && std::fabs(m.o.v) < 0.1 && (!(j && j->loader == r.blockedBy) || (now - r.blockedSince > 15 && r.s < L - 10))) {
            const MachineView* bm = Mach(r.blockedBy); auto o = runs.find(r.blockedBy);
            bool driven = o != runs.end() && o->second.controlling && o->second.st != Run::Parked && o->second.st != Run::Blocked, both = driven && o->second.blockedBy == r.name;
            bool sameWay = bm && std::fabs(Wrap(bm->o.h - m.o.h)) < 60 * DEG;
            // in line behind one that waits for a one-lane road: going round only puts it in the way. And one that waits for a one-lane
            // road stays where it waits: one that comes off it goes round it (both going round each other, they meet again and again)
            bool inLine = driven && now - r.blockedSince < 60 && ((sameWay && o->second.yielding) || r.yielding || (bm && standsBefore(r, m, o->second, *bm)));
            if (waitsForMine) both = false;
            bool queue = (inLine || (driven && !both && (o->second.goal == r.goal || std::fabs(Wrap(bm ? bm->o.h - m.o.h : 0)) < 60 * DEG)));
            // one the board drives that has a plan on from where it stands (Coordinate's claim) moves off by itself: it is waited for,
            // not gone round (two that went round each other in turn sent each other on ever longer ways). And of two that meet, only
            // the one that gives way goes round, never the one that goes first
            const bool willMove = driven && claims.count(r.blockedBy) && o->second.blockedBy != r.name && now - r.blockedSince < 45, mine = driven && GoesFirst(r.name, r.blockedBy);
            if (bm && std::fabs(bm->o.v) < 0.1 && !queue && !willMove && !mine && (!both || r.name > r.blockedBy || now - r.blockedSince > 30)) {
                r.dodgeAt = now + 30;
                if (!ground) { if (SideStep(r, m, *bm)) return; }
                else { r.ask = true; r.legWhy = "round " + r.blockedBy + ", to"; c.brake = 1; return; }
            }
        }
        if (vObs < vmax) {
            bool person = what.rfind("a person", 0) == 0, noRoom = what == r.noRound || (person && r.noRound == "a person");
            vmax = vObs; if (vObs < 0.5 && r.waitingFor.empty()) r.waitingFor = "waiting: " + what + (person ? "" : " in the way") + (person ? std::string() : RemoteNote(r)) + (noRoom ? " (no room to go round it)" : "");
        }
        if (vObs < 0.5 && !what.empty() && std::fabs(m.o.v) < 0.3) Held(r, what);   // (the loader it stands for learns it: LoadWay)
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
        // held up by a machine for long without real headway, though neither waits for a turn, a one-lane road or its loader: two that
        // each wait for the other and only twitch (a creep, a stop), say. Whatever the reason, the later in name order goes round first
        if (!r.blockedBy.empty()) { r.blocker = r.blockedBy; r.blockerT = now; }
        bool legit = !r.waitingFor.empty() && r.waitingFor.rfind("waiting: ", 0) != 0;
        if (r.headT < 0 || legit || Dist(m.o.p, r.headP) > 5) { r.headP = m.o.p; r.headT = now; }
        if (!r.blocker.empty() && now - r.blockerT < 10 && now - r.headT > (r.name > r.blocker ? 45 : 60) && now > r.dodgeAt && !GoesFirst(r.name, r.blocker)) {
            const MachineView* bm = Mach(r.blocker); r.headT = now; r.dodgeAt = now + 30;
            Log(1, "%s: no headway behind %s for %.0f s: goes round it", r.name.c_str(), r.blocker.c_str(), r.name > r.blocker ? 45.0 : 60.0);
            if (!ground) { if (bm && SideStep(r, m, *bm)) return; }
            else if (bm) { r.blockedBy = r.blocker; r.ask = true; r.legWhy = "round " + r.blocker + ", to"; ReleaseLocks(r, true); c.drive = 0; c.brake = 1; return; }
        }
        bool in = false;
        if (r.backingIn) { tipInto.clear(); if (Place e; r.st == Run::ToDump && GoalOf(r, e)) TipEdge(m, e, &tipInto); in = BackIn(r, m, gp->name, c); tipInto.clear(); if (!in) return; }
        double left = in ? 0 : Follow(r, m, sStop, c, vmax); ViaPassed(r);
        double lat = 0; if (!in) r.path.Project(m.o.p, std::max(0.0, r.s - 3), r.s + 3, &lat);
        if (std::fabs(lat) > (r.path.planned ? 6 : r.s < 20 ? 16 : 9)) { Log(1, "%s: %.0f m off its route: a new route", r.name.c_str(), std::fabs(lat)); StartLeg(r, m, r.st, r.goal, "off its route, again to"); return; }
        // stuck: asked to drive but getting nowhere. Pushing hard and not moving at all for a few seconds (a stump, a bank, mud); or no
        // headway along its way for longer (wheels that spin and slide back, rocking to and fro). Rolling back is no headway
        // (the time counts only while it tries: waiting for others is not being stuck, and stopping after rolling back does not start it afresh)
        // Not while it is only asked to creep up behind something ahead (a truck that waits, one that gives way): that one holds it, not
        // the ground (NE-ORE 16 Dec: two "gets no headway" behind a truck that stood, each a back-up, a new way and a bad spot on the road)
        // Nor over the last metre or two up to where it is to stand and wait (its waiting spot, a hold before a road or a place, short
        // of one it gives way to): what it is asked for there is a creep, and a truck that does not answer a creep (a bank under
        // its wheels, its engine just started) stands as good as there. Live 22 Dec: 20 of 32 "stuck" were at the waiting spots of
        // Load 1 and Dump 1, each one a back-up, a spot to keep clear of right on the waiting spot, and a way round of 370 m
        const bool closing = left < 2.0 && (sStop < L - 0.5 || (r.queueFor && r.queueFor == r.goal));
        const bool creeping = vmax < 1.0 || closing;
        bool trying = c.drive > 0.25 && !creeping;
        if (trying) r.tryT += Cl(now - r.tryAt, 0, 0.5);
        r.tryAt = now;
        if (Dot(m.o.p - r.lastMoveP, Dir(m.o.h)) > 1.0 || Dist(m.o.p, r.lastMoveP) > 15) { r.lastMoveP = m.o.p; r.lastMoveT = now; r.tryT = 0; }
        if (!trying) r.lastMoveT = std::max(r.lastMoveT, now - 1);
        if (c.drive > 0.6 && !creeping && std::fabs(m.o.v) < 0.15) { if (r.pushT < 0) r.pushT = now; } else r.pushT = -1;
        if (r.unstuck && (Dist(m.o.p, r.stuckAt) > 40 && r.s > 40)) { r.unstuck = 0; r.strict = false; }   // well past it: the next one is a new story
        // Setting off from a stand (its engine stopped while it waited and turns over again; a full body on a climb takes a moment to
        // roll), and climbing with a full body, it is given longer before that counts as stuck: most of the haulers' "stuck" on NE-ORE
        // came a few seconds after a wait of half a minute or more, on the climb out of the pit, and each cost a back-up, a new way and
        // a bad spot on the haul road itself for half an hour. Pushing against a stump from a run is still found in 4 s
        if (!trying && std::fabs(m.o.v) < 0.15) r.standT = now;
        double up = 0; if (ground && ground->In(m.o.p, 1)) { int gi = ground->At(m.o.p); V2 f = Dir(m.o.h); up = ground->gx[gi] * f.x + ground->gz[gi] * f.z; }
        const bool setOff = r.standT >= 0 && now - r.standT < 12, climbFull = r.st == Run::ToDump && up > 0.15;
        const double pushLim = 4 + (setOff ? 4 : 0) + (climbFull ? 3 : 0), tryLim = 10 + (setOff ? 4 : 0) + (climbFull ? 6 : 0);
        // the last metres to where it only waits (a waiting spot, the stand by the place) and it does not get there: it waits where it
        // stands. Live 22 Dec, 20 of 33 "stuck" were trucks a metre or two short of a waiting spot: each backed up its track, went
        // another way and came back to the same spot
        if (StandsShort(r)) { r.pushT = -1; r.tryT = 0; }
        else if (trying && r.queueFor && r.queueFor == r.goal && L - r.s < 6 && ((r.pushT >= 0 && now - r.pushT > 2.5) || r.tryT > 6)) {
            r.queueShortL = L; r.pushT = -1; r.tryT = 0; c.drive = 0; c.brake = 1; c.park = 1;
            LearnBad(r, m.o.p + Dir(m.o.h) * 2, "short of where it waits");   // (and its way on from here keeps clear of what stopped it)
            Log(0, "%s: cannot make the last %.1f m to where it waits for %s: waits where it stands", r.name.c_str(), L - r.s, gp->name.c_str()); return;
        }
        if (trying && r.pushT >= 0 && now - r.pushT > pushLim) { Unstick(r, m, c, "pushes and does not move"); return; }
        if (trying && r.tryT > tryLim) { Unstick(r, m, c, "gets no headway"); return; }
        // (what it waits for, once it is near where it waits or stands: a turn at the place it will wait for hundreds of metres on is
        // not why it drives. The page said "waiting its turn" of a truck doing 4 m/s, 670 m from the place)
        const bool shows = !r.waitingFor.empty() && (std::fabs(m.o.v) < 0.5 || r.sPlan - r.s < 40);
        r.why = shows ? r.waitingFor : (r.st == Run::ToPark ? std::string("driving to") : std::string(RunName(r.st))) + " " + gp->name;
        // (as good as there: within 2 m of it and not moving for 2 s, the creep up to it getting it no closer; or it has tried the
        // last metres and waits where it stands)
        if (r.queueFor && r.queueFor == r.goal && sStop >= L - 0.5 && left < 2.0 && std::fabs(m.o.v) < 0.1) { if (r.nearT < 0) r.nearT = now; } else r.nearT = -1;
        if (r.queueFor && r.queueFor == r.goal && ((((r.s >= L - 0.8 && left < 0.8) || StandsShort(r)) && std::fabs(m.o.v) < 0.25) || (r.nearT >= 0 && now - r.nearT > 2))) {   // at the stand by the place
            c.drive = 0; c.brake = 1;
            if (r.holdsGoal) { Log(0, "%s: its turn at %s: from the stand", r.name.c_str(), gp->name.c_str()); r.standFor = r.queueSlot >= 0 ? r.goal : 0; r.queueFor = 0; r.queueSlot = -1; r.ask = true; r.path = Path(); r.s = 0; r.legWhy = "its turn, from the stand to"; ReleaseLocks(r, true); }
            return;
        }
        bool there = r.s >= L - 0.8 && left < 0.8 && std::fabs(m.o.v) < 0.25 && (r.holdsGoal || r.st == Run::ToPark);
        if (there && !in && r.path.backIn.size()) { r.backingIn = true; r.iv = 0; r.backS = 0; r.lastMoveT = now; r.lastMoveP = m.o.p; c.drive = 0; c.brake = 1; return; }
        if (there || in) {
            c.drive = 0; c.brake = 1; c.park = 1; r.t0 = now; r.unstuck = r.blockedN = 0; r.strict = false; r.stuckSpots.clear();
            if (r.st == Run::ToLoad) { r.st = Run::Loading; r.bucketsIn = 0; r.estKg = 0; r.loaded = false; r.sendNow = false; r.kgAtLoad = m.o.kg; Log(0, "%s: at %s, ready for loading", r.name.c_str(), gp->name.c_str()); }
            else if (r.st == Run::ToDump) { r.st = Run::Tipping; r.tipT0 = -1; r.upAt = -1; Log(0, "%s: at %s, tipping", r.name.c_str(), gp->name.c_str()); }   // (TipStep checks where it stands first)
            else { r.st = Run::Parked; r.why = "arrived at " + gp->name; ReleaseLocks(r, true); Log(0, "%s: arrived at %s", r.name.c_str(), gp->name.c_str()); }
        }
        return; }
    case Run::Loading: {
        c.brake = 1; c.park = 1;
        int want = j ? BucketsFor(*j, r.name) : 0;
        bool byKg = j && j->truckKg > 0 && m.o.kgKnown && m.o.kg >= j->truckKg;
        r.why = j && !j->loader.empty() ? "loading: " + std::to_string(r.bucketsIn) + " of " + std::to_string(want) + " buckets" : "waiting for Send (loaded by hand)";
        if (j && !j->loader.empty()) { auto li = loaders.find(j->loader); if (li == loaders.end() || li->second.repT < 0 || now - li->second.repT > 3) r.why = "waiting for Send: Steady Loader is not running, load it by hand"; }
        if (j && !r.loaded && !r.sendNow && !byKg && LevelStep(r, m, *j)) return;   // refused for its lean: on to flatter ground (board_level.cpp)
        if ((r.loaded || r.sendNow || byKg) && j && !j->loader.empty() && Pouring(j->loader, r.name) && (r.pourSince < 0 || now - r.pourSince < 15)) {
            if (r.pourSince < 0) { r.pourSince = now; } r.why = "loading: the last bucket is going in"; return; }
        r.pourSince = -1;
        if (j && !j->loader.empty() && r.bucketsIn > 0 && r.bucketsIn >= want && !Pouring(j->loader, r.name)) r.loaded = true;   // (the number lowered to what it has had: loaded)
        if (r.loaded || r.sendNow || byKg) {
            r.loaded = true; r.sendNow = false;
            if (j) StartLeg(r, m, Run::ToDump, j->dump, "loaded, to");
        }
        return; }
    case Run::Tipping: case Run::Lowering: TipStep(r, m, j, c); return;
    case Run::Parked: {   // its brakes stay on until you get in, or it is given something else to do
        const Job* lj = JobOfLoader(r.name); if (lj && lj->active) { r.st = Run::Idle; r.controlling = false; return; }   // (Steady Loader drives it now)
        c.brake = 1; c.park = 1; return; }
    case Run::Rolling: c.brake = 1; return;   // (a roller: StepRoll drives it)
    case Run::Blocked:
        c.brake = 1;
        if (now - r.t0 > (r.stuckBlocked ? r.retryIn : 30)) { int goal = r.goal; r.stuckBlocked = false; if (r.unstuck > 2) r.unstuck = 2;   // (stuck: one more go, the careful way)
            Run back = r.resume == Run::ToPark ? Run::ToPark : LoadedNow(r, m, j) ? Run::ToDump : Run::ToLoad;
            if (j && back != r.resume && back != Run::ToPark) goal = back == Run::ToDump ? j->dump : j->load;   // what it carries changed while it stood
            StartLeg(r, m, back, goal, "trying again:"); }
        return;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// the loader link
// a bigger body takes more buckets: the job's number is for the game's own hauler
// the job's number, as the user set it, for every truck (it used to be scaled by the size of each truck's body: set to 2, a big mod
// truck still got 3, live 18 Dec)
int Board::BucketsFor(const Job& j, const std::string& truck) const { (void)truck; return std::max(1, j.buckets); }
// A job says how many buckets fill a truck. A mod's loader can hold twice what the game's own does, and two of those would bury the truck:
// when a job's loader is changed for one with another size of bucket, the number is made to give as much as before, never much more (3 of the game's own, 16 t, once became 2 of the Volvo's, 20 t: 0.6 t beside the truck, live 24 Dec); it can be set by hand after
// (the Volvo L350H in the simulator: with the truck 15 to 17 m from the pile's foot 157 jobs of 160 done, 13 to 15 m 87 and trucks touched)
double Board::LoadBack(const std::string& loader) const { const MachineView* m = Mach(loader); return m && m->o.kind == Kind::Loader && m->o.geomKnown && m->o.len > 10 ? 2 : 0; }
void Board::FitBuckets(Job& j, const std::string& before) {
    auto size = [&](const std::string& n) { const MachineView* m = Mach(n); return m && m->o.kind == Kind::Loader && m->o.scoop > 0 ? m->o.scoop : 1.0; };
    const double a = size(before), b = size(j.loader); if (std::fabs(a - b) < 0.15 * a) return;
    const int was = j.buckets, n = (int)Cl(std::floor(was * a / b + 0.25), 1, 20); if (n == was) return;
    j.buckets = n; Log(1, "%s: %s's bucket holds %.1f times as much as the game's own loader's: %d a truck now, not %d", j.name.c_str(), j.loader.c_str(), b, n, was);
}
// Steady Loader finds its way about a pile, not across a site: from hundreds of metres off it looks, gives up, shuffles 5 m
// and looks again. So a job's loader that is far from its dig is driven there by the board, over the roads, like any machine
// sent to a point; once it is there (or near and held up) its orders go to Steady Loader.
bool Board::LoaderFar(const Job& j) const {
    if (!j.active || j.paused || j.draining || !host || j.loader.empty() || (seated == j.loader && !set.driveWhileSeated)) return false;
    auto l = loaders.find(j.loader); if (l == loaders.end() || l->second.repT < 0 || now - l->second.repT > 3) return false;   // no Steady Loader: its driver sees to it
    const MachineView* m = Mach(j.loader); const Place* dig = FindPlace(j.dig); if (!m || !dig || now - m->seen > 1 || !m->o.drivable || !m->o.headingKnown) return false;
    const Place* lp = FindPlace(j.load); return Dist(m->o.p, dig->p) > std::max(45.0, lp ? Dist(lp->p, dig->p) + 25 : 0.0);   // (further than its own work takes it)
}
// where it is handed over: in the open behind the dig line, clear of the truck at the load place
Dest Board::BringTo(const Job& j, const Place& dig, int tryN) const {
    const Place* lp = FindPlace(j.load); std::vector<V2> good;
    for (double b : {12.0, 8.0, 16.0, 21.0, 26.0, 32.0}) {
        V2 p = dig.p - Dir(dig.h) * b; if (lp && Dist(p, lp->p) < 9) continue;
        if (ground && (!ground->In(p, 5) || ground->Mul(p, Dir(dig.h), false, Load::Empty) < 0)) continue;
        good.push_back(p);
    }
    Dest d; d.p = good.empty() ? dig.p - Dir(dig.h) * 12 : good[(size_t)tryN % good.size()]; d.name = dig.name; return d;
}
void Board::BringLoaders() {
    for (auto& kv : runs) {
        TruckRun& r = kv.second; if (!r.bring) continue;
        const Job* j = FindJob(r.bring); const Place* dig = j ? FindPlace(j->dig) : nullptr; const MachineView* m = Mach(r.name);
        if (!j || !dig || j->loader != r.name || !j->active || j->paused || j->draining || !host) { StopRun(r, "job stopped"); continue; }
        if (!m || now - m->seen > 1) continue;
        if (Dist(r.bringDig, dig->p) > 1) { StopRun(r, "its dig was moved"); continue; }   // (looked at afresh below)
        const bool far = LoaderFar(*j), held = r.st == Run::Blocked;
        if (r.st == Run::Parked || (held && !far)) {
            StopRun(r, "Steady Loader takes over"); loaders[r.name].orderVersion++; Log(0, "%s: at %s, Steady Loader takes over", r.name.c_str(), dig->name.c_str()); continue;
        }
        if (held && r.bringTry < 5 && now - r.t0 > 3) {   // no way to that spot: another one
            r.dest = BringTo(*j, *dig, ++r.bringTry); r.resume = Run::Idle; StartLeg(r, *m, Run::ToPark, -1, "to its dig,");
        }
    }
    for (auto& j : jobs) {
        if (!LoaderFar(j)) continue;
        auto it = runs.find(j.loader); if (it != runs.end() && (it->second.bring || it->second.controlling || (it->second.st != Run::Idle && it->second.st != Run::Parked))) continue;
        const Place* dig = FindPlace(j.dig); TruckRun& r = runs[j.loader]; r.name = j.loader; StopRun(r, ""); r.job = 0; r.releaseOnce = false; r.loaded = false;
        r.bring = j.id; r.bringTry = 0; r.bringDig = dig->p; r.dest = BringTo(j, *dig, 0); loaders[j.loader].orderVersion++;
        Log(0, "%s: %.0f m from %s, the board drives it there first", j.loader.c_str(), Dist(Mach(j.loader)->o.p, dig->p), dig->name.c_str());
        StartLeg(r, *Mach(j.loader), Run::ToPark, -1, "to its dig,");
    }
}
bool Board::LoadedNow(TruckRun& r, const MachineView& m, const Job* j) {
    if (!m.o.kgKnown || !std::isfinite(m.o.kg) || !r.kgLive) return r.loaded;   // (a read that has never moved off 0 is not believed)
    // worth a trip to the dump: most of what the job sends a truck on with, else 2 t. Less goes to be loaded (topped up).
    // What stayed in the body after a tip that gave up does not count: it would only be sent to tip it again, and again (#28)
    if (r.stuckKg > 0 && m.o.kg < 0.5 * r.stuckKg) r.stuckKg = 0;   // it came out after all
    const double worth = j && j->truckKg > 0 ? 0.6 * j->truckKg : 2000, kg = m.o.kg - r.stuckKg;
    bool full = kg >= worth;
    if (full != r.loaded) Log(0, "%s: %.1f t in its body%s: %s", r.name.c_str(), m.o.kg / 1000, r.stuckKg > 0 ? " (some of it stuck)" : "", full ? "it goes to tip" : "it goes to be loaded");
    r.loaded = full; return full;
}
int Board::DigGrade(const char* loader, double* slope) {
    std::lock_guard<std::mutex> l(mu);
    Job* j = JobOfLoader(loader); const Place* dig = j ? FindPlace(j->dig) : nullptr;
    if (!dig || (!dig->onGrade && dig->gradeGroup < 0)) return 0;
    double y; return GradeOf(*dig, y, *slope) || dig->onGrade ? 1 : 0;
}
bool Board::GradeOf(const Place& d, double& y, double& slope, int* used) const {
    slope = d.gradeSlope / 100; y = d.grade; if (used) *used = 0;
    if (d.gradeGroup < 0) return d.hasGrade || d.onGrade;
    // the 8 nearest of its group within 80 m, nearer ones counting more: the plane through them (one or two: level at their mean)
    std::vector<std::pair<double, const GradeStick*>> near;
    for (auto& s : gradeSticks) if (s.group == d.gradeGroup) if (double r = Dist(s.p, d.p); r < 80) near.push_back({r, &s});
    std::sort(near.begin(), near.end(), [](auto& a, auto& b) { return a.first < b.first; }); if (near.size() > 8) near.resize(8);
    if (near.empty()) return false;
    if (used) *used = (int)near.size();
    double W = 0, Y = 0; for (auto& q : near) { double w = 1 / (q.first * q.first + 25); W += w; Y += w * q.second->y; } y = Y / W; slope = 0;
    if (near.size() >= 3) {   // weighted least squares: y = a + b x + c z, about the dig place
        double M[3][4] = {};
        for (auto& q : near) { double w = 1 / (q.first * q.first + 25), v[3] = {1, q.second->p.x - d.p.x, q.second->p.z - d.p.z}; for (int r = 0; r < 3; r++) { for (int c = 0; c < 3; c++) M[r][c] += w * v[r] * v[c]; M[r][3] += w * v[r] * q.second->y; } }
        bool ok = true;
        for (int c = 0; c < 3 && ok; c++) {
            int p = c; for (int r = c + 1; r < 3; r++) if (std::fabs(M[r][c]) > std::fabs(M[p][c])) p = r;
            if (std::fabs(M[p][c]) < 1e-9) { ok = false; break; } for (int k = 0; k < 4; k++) std::swap(M[c][k], M[p][k]);
            for (int r = 0; r < 3; r++) if (r != c) { double f = M[r][c] / M[c][c]; for (int k = 0; k < 4; k++) M[r][k] -= f * M[c][k]; }
        }
        if (ok) { double a = M[0][3] / M[0][0], b = M[1][3] / M[1][1], c = M[2][3] / M[2][2]; V2 f = Dir(d.h);
            if (std::isfinite(a) && std::isfinite(b) && std::isfinite(c) && std::hypot(b, c) < 0.3) { y = a; slope = Cl(b * f.x + c * f.z, -0.12, 0.12); } }
    }
    return true;
}
int Board::LoaderOrder(const char* loader, FleetLoaderOrder* out) {
    if (!loader || !out) return 0;
    std::lock_guard<std::mutex> l(mu);
    Job* j = JobOfLoader(loader);
    const Place* dig = j ? FindPlace(j->dig) : nullptr;
    if (!j || !dig) return 0;
    LoaderRun& lr = loaders[loader]; lr.name = loader; lr.job = j->id;
    memset(out, 0, sizeof *out);
    out->version = FLEET_LINK_VERSION; out->order_version = lr.orderVersion;
    bool loaderNeeded = true;
    if (j->draining) {
        loaderNeeded = false;
        for (const auto& t : j->trucks) {
            auto it = runs.find(t);
            if (it != runs.end() && it->second.st == Run::Loading && !it->second.loaded) { loaderNeeded = true; break; }
        }
    }
    auto br = runs.find(loader); const bool brought = (br != runs.end() && br->second.bring) || LoaderFar(*j);   // the board drives it there first
    out->active = j->active && !j->paused && loaderNeeded && host && !brought && !(seated == loader && !set.driveWhileSeated);
    snprintf(out->job, sizeof out->job, "%s", j->name.c_str());
    out->dig_x = dig->p.x; out->dig_z = dig->p.z; out->dig_heading = dig->h; { double gy, gs; bool g = GradeOf(*dig, gy, gs); out->has_grade = g && (dig->hasGrade || dig->gradeGroup >= 0); out->grade_y = gy;
        if (out->has_grade && !std::isnan(j->oreFloor) && j->oreFloor > gy) out->grade_y = j->oreFloor; }   // ore first: not below the ore's bottom (OreTick)
    if (const Place* lp = FindPlace(j->load)) { out->load_x = lp->p.x; out->load_z = lp->p.z; out->load_heading = lp->h; }
    out->buckets_per_truck = j->trucks.empty() ? j->buckets : 0;   // of the truck that stands there (set below)
    for (auto& t : j->trucks) {
        if (out->truck_count >= FLEET_MAX_TRUCKS) break;
        FleetLoaderTruck& ft = out->trucks[out->truck_count++];
        snprintf(ft.name, sizeof ft.name, "%s", t.c_str());
        auto it = runs.find(t);
        // ready: it stands to be loaded; and it stays so while a bucket is still going into it (the loader drops a bucket it is
        // emptying the moment the truck is not ready: "the truck moved while dumping")
        const bool pouring = it != runs.end() && it->second.st == Run::Loading && Pouring(loader, t);
        ft.ready = it != runs.end() && it->second.st == Run::Loading && (!it->second.loaded || pouring); if (const MachineView* tm = Mach(ft.name); ft.ready && tm && tm->o.bedKnown && tm->o.bedDeg > (it->second.bucketsIn > 0 ? 10 : 6)) ft.ready = false;   // its body is still up (one being loaded: as loosely as Steady Loader judges it, ready.h)
        int all = BucketsFor(*j, t); ft.buckets_wanted = it != runs.end() ? std::max(0, all - it->second.bucketsIn) : all; if (ft.ready || !out->buckets_per_truck) out->buckets_per_truck = all;
    }
    return 1;
}
void Board::LoaderReport(const char* loader, const FleetLoaderReport* rep) {
    if (!loader || !rep || rep->version != FLEET_LINK_VERSION) return;
    std::lock_guard<std::mutex> l(mu);
    LoaderRun& lr = loaders[loader]; lr.name = loader;
    std::string prevProblem = lr.rep.problem;
    const bool waits = !strncmp(rep->state, "full, waiting for a truck", sizeof rep->state); if (!waits) lr.waitSince = -1; else if (lr.waitSince < 0) lr.waitSince = now;
    lr.rep = *rep; lr.rep.state[sizeof lr.rep.state - 1] = 0; lr.rep.done_truck[sizeof lr.rep.done_truck - 1] = 0;
    lr.rep.loading[sizeof lr.rep.loading - 1] = 0; lr.rep.problem[sizeof lr.rep.problem - 1] = 0; lr.repT = now;
    if (lr.rep.loading[0]) {   // its buckets, and what each held on its way over (the body's weight is often not known)
        if (std::isfinite(lr.rep.bucket_kg) && lr.rep.bucket_kg > lr.bucketPeak && lr.rep.bucket_kg < 1e5) lr.bucketPeak = lr.rep.bucket_kg;
        auto it = runs.find(lr.rep.loading);
        if (it != runs.end() && it->second.st == Run::Loading) {
            if (lr.rep.buckets_in > it->second.bucketsIn) { it->second.estKg += (lr.rep.buckets_in - it->second.bucketsIn) * (lr.bucketPeak > 100 ? lr.bucketPeak : 5000.0); lr.bucketPeak = 0; }
            it->second.bucketsIn = lr.rep.buckets_in;
        }
    }
    if (lr.rep.done_truck[0]) {
        auto it = runs.find(lr.rep.done_truck);
        if (it != runs.end() && it->second.st == Run::Loading) {
            TruckRun& t = it->second; t.loaded = true; Log(0, "%s: %s is full, sent on", loader, lr.rep.done_truck);
            if (const Job* j = FindJob(t.job)) if (int all = BucketsFor(*j, t.name); all > t.bucketsIn) {   // its last buckets, not reported one by one
                t.estKg += (all - t.bucketsIn) * (lr.bucketPeak > 100 ? lr.bucketPeak : 5000.0); t.bucketsIn = all; }
            lr.bucketPeak = 0;
        }
    }
    {   // nothing to dig there (Steady Loader's words, core.h Fail/Poor and game.cpp SetDig): the board asks the user to move it, or an ore site goes on (DigFailTick)
        std::string p = lr.rep.problem;
        lr.failNow = p.find("no material") != std::string::npos || p.find("move the dig place") != std::string::npos || p.find("no pile") != std::string::npos;
        if (lr.rep.problem[0] && prevProblem != lr.rep.problem) { Log(2, "%s: %s", loader, lr.rep.problem); if (lr.failNow) lr.failAt = now; }
    }
}
bool Board::Pouring(const std::string& loader, const std::string& truck) const {
    auto it = loaders.find(loader); if (it == loaders.end() || it->second.repT < 0 || now - it->second.repT > 3) return false;
    return truck == it->second.rep.loading && !strcmp(it->second.rep.state, "dumping");
}
std::string Board::LoaderStatus(const Job& j) const {
    if (j.loader.empty()) return "no loader: load the trucks yourself and press Send";
    auto it = loaders.find(j.loader);
    if (std::string w = DiggerNotReady(j.loader); !w.empty()) return w;
    if (it == loaders.end() || it->second.repT < 0) {
        if (!Mach(j.loader)) return j.loader + " is not on this site";   // (Steady Loader answers only for a loader it finds: after a reload, say, on another site)
        return "the Steady Loader mod is not installed or not on: nothing digs by itself. Load the trucks yourself and press Send";
    }
    if (now - it->second.repT > 3) return "the Steady Loader mod has stopped answering: load the trucks yourself and press Send";
    if (auto b = runs.find(j.loader); b != runs.end() && b->second.bring) return "on its way to its dig: " + b->second.why;
    std::string s = it->second.rep.state;
    if (it->second.rep.problem[0]) s += std::string(": ") + it->second.rep.problem;
    else if (s == "full, waiting for a truck") s += WaitsFor(j);
    if (const Place* lp = FindPlace(j.load)) if (auto L = levelAt.find(lp->id); L != levelAt.end() && L->second.gaveUp && Dist(L->second.at, lp->p) < 0.05)
        s += ". " + lp->name + " stands on a slope: the trucks cannot stand level enough there to be loaded, move the load place to flatter ground";
    if (const Place* lp = FindPlace(j.load); lp && !j.loadMoved.empty() && now - j.loadMovedAt < 90 && now >= j.loadMovedAt) s += ". " + lp->name + " " + j.loadMoved;   // (board_level.cpp MoveLoadLevel)
    return s;
}
// Full and waiting for a truck: what the board knows of the trucks, so the card does not only say "waiting" while one stands at
// the load place. (Steady Loader says it itself when it does not take a truck the board calls ready: its report's problem.)
std::string Board::WaitsFor(const Job& j) const {
    const Place* lp = FindPlace(j.load); const std::string at = lp ? lp->name : "the load place";
    if (j.trucks.empty()) return ": the job has no trucks";
    const TruckRun* next = nullptr; double nextLeft = 1e18;
    for (const auto& t : j.trucks) {
        auto r = runs.find(t); if (r == runs.end()) continue; const TruckRun& tr = r->second; const MachineView* tm = Mach(t);
        if (tr.st == Run::Loading) {
            if (tr.loaded) return ": " + t + " is full and is sent on";
            if (tm && tm->o.bedKnown && tm->o.bedDeg > (tr.bucketsIn > 0 ? 10 : 6)) { char b[160]; snprintf(b, sizeof b, ": %s stands at %s with its body up %.0f deg: not loaded until it is down", t.c_str(), at.c_str(), tm->o.bedDeg); return b; }
            auto l = loaders.find(j.loader); const double since = std::max(tr.t0, l != loaders.end() && l->second.waitSince >= 0 ? l->second.waitSince : now);
            if (now - since > 10) { char b[200]; snprintf(b, sizeof b, ": %s has stood ready at %s for %.0f s, but Steady Loader does not take it", t.c_str(), at.c_str(), now - since); return b; }
            return "";
        }
        const bool blocked = tr.st == Run::Blocked && tr.resume == Run::ToLoad;   // (held up on its way: its why says by what)
        if ((tr.st == Run::ToLoad && tr.controlling) || blocked) { double left = blocked || tr.ask || tr.planning || tr.path.pts.empty() ? 1e9 : tr.path.Length() - tr.s + (tr.queueFor && tr.queueFor == tr.goal ? 30.0 : 0.0); if (!next || left < nextLeft) { next = &tr; nextLeft = left; } }
    }
    if (!next) return ": none of its trucks is on its way to " + at;
    const std::string& why = next->st == Run::Blocked ? next->why : next->waitingFor;
    std::string w = why.empty() ? std::string() : " (" + why + ")";
    if (nextLeft > 1e8) return ": next is " + next->name + w;
    char b[96]; snprintf(b, sizeof b, ": next is %s, %.0f m off", next->name.c_str(), nextLeft); return b + w;
}

// ---------------------------------------------------------------------------------------------------------------
// the plan and the browser
static double DegOut(double rad) { return Wrap(rad) / DEG; }
Json Board::PlaceJ(const Place& p) const {
    Json o = Json::Obj();
    o.Set("id", p.id); o.Set("kind", PlaceKindName(p.kind)); o.Set("name", p.name);
    o.Set("x", p.p.x); o.Set("z", p.p.z); o.Set("h", DegOut(p.h));
    o.Set("grade", p.hasGrade ? Json(p.grade) : Json());
    if (p.kind == PlaceKind::Dig) {
        o.Set("onGrade", p.onGrade); o.Set("gradeSlope", p.gradeSlope); o.Set("gradeGroup", p.gradeGroup);
        if (p.gradeGroup >= 0) { double y, s; int n = 0; Json g = Json::Obj(); if (GradeOf(p, y, s, &n)) { g.Set("y", std::round(y * 100) / 100); g.Set("slope", std::round(s * 1000) / 10); } g.Set("sticks", n); o.Set("stickGrade", g); }
    }
    if (p.kind == PlaceKind::FillSite) FillPlaceJ(p, o);
    ManualPlaceJ(p, o); WaitJ(p, o);
    return o;
}
// is the ground good where each place is? One place at a time, so the game's tick never waits long for it
const Job* DigOfLoad(const std::vector<Job>& js, int load) { for (auto& j : js) if (j.load == load && j.dig) return &j; return nullptr; }
bool Board::Better(const Place& p, V2& at, double& h) const {
    if (!ground || p.kind == PlaceKind::FillSite) return false;
    const Job* j = p.kind == PlaceKind::Load ? DigOfLoad(jobs, p.id) : nullptr; const Place* dig = j && !j->loader.empty() ? FindPlace(j->dig) : nullptr;
    if (dig) {   // it goes with its dig: anywhere else the loader could not serve it
        Spot as = CheckSpot(*ground, p.kind, p.p, p.h), b = PlanLoad(*ground, net.get(), dig->p, dig->h, LoadBack(j->loader)); at = b.p; h = b.h;
        return as.level && b.level <= as.level && b.score < as.score - 1.5;
    }
    if (p.kind == PlaceKind::Dump) for (auto& kv : mach) {   // tipping into a feeder or a crusher: it belongs right there, facing as it does
        const Obs& o = kv.second.o; if (o.kind != Kind::Person && o.kind != Kind::Hauler && o.kind != Kind::Loader && std::fabs(o.v) < 0.3 && Dist(o.p, p.p) < 22) return false;
    }
    Spot s = FindSpot(*ground, p.kind, p.p, p.h, p.kind == PlaceKind::Load ? 10 : 24); at = s.p; h = s.h; return s.better;
}
void Board::CheckPlaces() {
    for (auto it = checks.begin(); it != checks.end();) it = FindPlace(it->first) ? std::next(it) : checks.erase(it);
    if (!ground) { checks.clear(); return; }
    for (auto& p : places) {
        if (p.kind == PlaceKind::FillSite) continue;   // (its spots are looked at as trucks are sent to them)
        const Job* j = p.kind == PlaceKind::Load ? DigOfLoad(jobs, p.id) : nullptr; const Place* dig = j ? FindPlace(j->dig) : nullptr; V2 dp = dig ? dig->p : V2{}; double dh = dig ? dig->h : 0;
        Checked& c = checks[p.id]; const int lv = p.kind == PlaceKind::Load ? levelVer : 0; if (c.on == ground.get() && Dist(c.p, p.p) < 0.01 && c.h == p.h && Dist(c.dig, dp) < 0.01 && c.digH == dh && c.lv == lv) continue;
        c.on = ground.get(); c.p = p.p; c.h = p.h; c.dig = dp; c.digH = dh; c.lv = lv; Spot s = CheckSpot(*ground, p.kind, p.p, p.h); StandNotes(p, s.level, s.notes);   // (a load place: where the trucks really stand, board_level.cpp)
        c.j = Json::Obj(); c.j.Set("level", s.level); Json n = Json::Arr(); for (auto& t : s.notes) n.Push(t); c.j.Set("notes", n);
        V2 at; double h; if (s.level && Better(p, at, h)) { Json b = Json::Obj(); b.Set("x", at.x); b.Set("z", at.z); b.Set("h", DegOut(h)); c.j.Set("better", b); }
        return;
    }
}
std::string Board::FreeRoadName() const {
    for (int n = 1;; n++) { std::string s = "Road " + std::to_string(n); bool used = false; for (auto& r : roads) if (r.name == s) used = true; for (auto& r : staked) if (r.name == s) used = true; if (!used) return s; }
}
Json Board::RoadJ(const Road& r) const {
    Json o = Json::Obj(); o.Set("id", r.id); o.Set("name", r.name); o.Set("oneLane", r.oneLane); if (r.exact) o.Set("exact", true); if (!r.from.empty()) o.Set("from", r.from);
    Json pts = Json::Arr(); for (auto& p : r.pts) { Json q = Json::Arr(); q.Push(p.x); q.Push(p.z); pts.Push(q); }
    o.Set("pts", pts); return o;
}
Json Board::JobJ(const Job& j) const {
    Json o = Json::Obj(); o.Set("id", j.id); o.Set("name", j.name); o.Set("loader", j.loader);
    o.Set("dig", j.dig); o.Set("load", j.load); o.Set("dump", j.dump); o.Set("buckets", j.buckets); o.Set("truckKg", j.truckKg);
    Json t = Json::Arr(); for (auto& n : j.trucks) t.Push(n); o.Set("trucks", t);
    o.Set("active", j.active); o.Set("paused", j.paused); o.Set("draining", j.draining);
    if (j.site) o.Set("site", j.site);
    if (j.group) o.Set("group", j.group);
    ManualJobJ(j, o);
    return o;
}
Json Board::SettingsJ() const {
    Json o = Json::Obj();
    o.Set("maxSpeed", set.maxSpeed); o.Set("laneSpeed", set.laneSpeed); o.Set("keepDist", set.keepDist);
    o.Set("holdDist", set.holdDist); o.Set("waitDist", set.waitDist); o.Set("tipSeconds", set.tipSeconds);
    o.Set("tipDeg", set.tipDeg); o.Set("tipLeftKg", set.tipLeftKg); o.Set("tipRoll", set.tipRoll); o.Set("laneOffset", set.laneOffset); o.Set("wander", set.wander); o.Set("meetWeight", set.meetWeight); o.Set("lineSide", set.lineSide); o.Set("lineDeg", set.lineDeg); o.Set("driveWhileSeated", set.driveWhileSeated); o.Set("oreFirst", set.oreFirst);
    o.Set("honkSend", set.honkSend);
    o.Set("gradeSpeed", set.gradeSpeed); o.Set("bladeSeconds", set.bladeSeconds); o.Set("bladeWidth", set.bladeWidth); o.Set("gradeEveryTrips", set.gradeEveryTrips); o.Set("feedBelow", set.feedBelow);
    o.Set("vibInput", set.vibInput); o.Set("vibValue", set.vibValue); o.Set("rollYield", set.rollYield);
    Json rl = Json::Arr(); for (auto& n : set.rollers) rl.Push(n); o.Set("rollers", rl);
    o.Set("bladeRate", set.bladeRate); o.Set("bladeOk", set.bladeOk);
    return o;
}
void Board::ReadSettings(const Json& j) {
    auto num = [&](const char* k, double& v, double lo, double hi) { if (j.Has(k) && j[k].t == Json::NUM) v = Cl(j[k].n, lo, hi); };
    num("maxSpeed", set.maxSpeed, 3, 50); num("laneSpeed", set.laneSpeed, 3, 50); num("keepDist", set.keepDist, 3, 40);
    num("holdDist", set.holdDist, 6, 60); num("waitDist", set.waitDist, 12, 120); num("tipSeconds", set.tipSeconds, 2, 60);
    num("tipDeg", set.tipDeg, 10, 70); num("tipLeftKg", set.tipLeftKg, 10, 1000); num("tipRoll", set.tipRoll, 0.5, 6); num("laneOffset", set.laneOffset, 0, 5); num("wander", set.wander, 0, 1.5); num("meetWeight", set.meetWeight, 0, 3); num("lineSide", set.lineSide, 0.05, 1.5); num("lineDeg", set.lineDeg, 0.5, 15);
    num("gradeSpeed", set.gradeSpeed, 1, 12); num("bladeSeconds", set.bladeSeconds, 0.5, 10); num("bladeWidth", set.bladeWidth, 1.5, 8); num("gradeEveryTrips", set.gradeEveryTrips, 5, 500); num("feedBelow", set.feedBelow, 0.3, 8);
    num("bladeRate", set.bladeRate, 0.05, 2); if (j.Has("bladeOk") && j["bladeOk"].t == Json::NUM) set.bladeOk = (int)Cl(j["bladeOk"].n, -1, 0xE0);
    if (j.Has("driveWhileSeated")) set.driveWhileSeated = j["driveWhileSeated"].Bool();
    if (j.Has("oreFirst")) set.oreFirst = j["oreFirst"].Bool();
    if (j.Has("honkSend")) set.honkSend = j["honkSend"].Bool();
    if (j.Has("vibInput") && j["vibInput"].t == Json::NUM) { int k = (int)std::lround(j["vibInput"].n); set.vibInput = k < 0 || k > 56 || k == 0 || k == 1 || k == 4 || k == 5 || k == 12 || k == 13 ? -1 : k; }   // never drive, steer, brake, park or the tracks
    num("vibValue", set.vibValue, -1, 1); num("rollYield", set.rollYield, 10, 600);
    if (j.Has("rollers") && j["rollers"].t == Json::ARR) { set.rollers.clear(); for (size_t i = 0; i < j["rollers"].Size() && i < 32; i++) if (!j["rollers"][i].Str().empty()) set.rollers.push_back(j["rollers"][i].Str().substr(0, 60)); }
}
std::string Board::PlanJson() {
    std::lock_guard<std::mutex> l(mu);
    Json o = Json::Obj(); o.Set("fleetBoardPlan", 1); o.Set("nextId", nextId);
    Json a = Json::Arr(); for (auto& p : places) a.Push(PlaceJ(p)); o.Set("places", a);
    Json b = Json::Arr(); for (auto& r : roads) b.Push(RoadJ(r)); o.Set("roads", b);
    Json c = Json::Arr(); for (auto& jb : jobs) { Json x = JobJ(jb); x.Set("active", false); x.Set("paused", false); x.Set("draining", false); c.Push(x); } o.Set("jobs", c);
    Json g = Json::Arr();   // what was set for roads staked out in the game
    for (auto& kv : prefs) if (kv.second.lanes || !kv.second.name.empty() || kv.second.removed) { Json x = Json::Obj(); x.Set("key", kv.first); x.Set("id", kv.second.id); x.Set("name", kv.second.name); x.Set("lanes", kv.second.lanes); if (kv.second.removed) x.Set("removed", true); g.Push(x); }
    o.Set("stakedRoads", g);
    o.Set("gradeJobs", GradeJobsJ());
    Json rj = Json::Arr(); for (auto& r : rolls) rj.Push(RollJ(r, false)); o.Set("rolls", rj);
    Json rg = Json::Arr(); for (auto& x : regrades) rg.Push(RegradeJ(x, false)); o.Set("regrades", rg);
    o.Set("settings", SettingsJ());
    SitesToPlan(o); ManualToPlan(o); DiggersToPlan(o); KeepOutsToPlan(o);
    return o.Dump();
}
bool Board::LoadPlan(const std::string& text, std::string* err, const Actor& who) {
    Json j; if (!Json::Parse(text, j, err)) return false;
    if (!j.Has("fleetBoardPlan")) { if (err) *err = "not a Fleet Board plan"; return false; }
    Json cmd = Json::Obj(); cmd.Set("op", "plan.load"); cmd.Set("plan", j);
    Json r = Command(cmd, who);
    if (!r["ok"].Bool() && err) *err = r["error"].Str();
    return r["ok"].Bool();
}

std::string Board::State(bool full) {
    Json o = Json::Obj();
    // the routes and the log, the bulk of it, are copied under the lock and made into JSON after it
    std::vector<std::pair<size_t, std::vector<V2>>> paths; std::vector<LogLine> lines;
    // the road links and the roads' condition, most of a full state's text: only what they are made from is taken under the
    // lock (neither changes once made); their text is made after it, and kept until they are made afresh
    std::shared_ptr<const Net> linksOf; std::shared_ptr<const RoadConds> condOf; bool hooked = false; Json works;
    const double wall0 = WallMs(); double lockedWall = 0;
    {   // the state is put together under the lock; written out as text once the game's tick may run again
    std::lock_guard<std::mutex> l(mu); const double cpu0 = ThreadCpuMs(), lw0 = WallMs();
    Revise();
    o.Set("t", now); o.Set("host", host); o.Set("seated", seated); o.Set("logSeq", logSeq); o.Set("planSeq", planSeq);
    if (honkN) { Json hk = Json::Obj(); hk.Set("n", honkN); hk.Set("t", honkT); hk.Set("text", honkText); o.Set("honk", hk); }   // planSeq: the plan changed, ask for it in full
    Json ms = Json::Arr();
    for (auto& kv : mach) {
        const MachineView& m = kv.second; Json x = Json::Obj();
        x.Set("name", kv.first); x.Set("kind", KindName(m.o.kind));
        x.Set("x", m.o.p.x); x.Set("z", m.o.p.z); x.Set("y", m.o.y);
        x.Set("h", m.o.headingKnown || m.hMotionKnown ? Json(DegOut(m.o.h)) : Json()); x.Set("hKnown", m.o.headingKnown);
        x.Set("g", m.o.g / DEG); x.Set("v", m.o.v);
        x.Set("kg", m.o.kgKnown ? Json(m.o.kg) : Json()); x.Set("bed", m.o.bedKnown ? Json(m.o.bedDeg) : Json());
        if (m.o.kind == Kind::Roller || std::find(set.rollers.begin(), set.rollers.end(), kv.first) != set.rollers.end()) x.Set("roller", true);
        if (IsDigger(kv.first)) x.Set("digger", DiggerJ(kv.first));   // an excavator: its setup (board_digger.cpp)
        x.Set("drivable", m.o.drivable); x.Set("whyNot", m.o.drivable ? std::string() : !m.o.whyNot.empty() ? m.o.whyNot : std::string("the board cannot drive this kind of machine")); x.Set("rec", m.recording);
        if (m.recording) x.Set("recLen", (int)m.rec.size());
        if (m.o.kind == Kind::Person) {   // how long they have not moved at all; stale: maybe a figure left behind
            double still = StillFor(m); x.Set("still", std::floor(still)); x.Set("stale", still >= STALE_AFTER);
            auto ig = ignored.find(kv.first); if (ig != ignored.end() && Ignored(kv.first, m)) x.Set("ignored", std::ceil(ig->second.until - now));
        }
        if (m.rem.t >= 0) { Json q = Json::Obj(); q.Set("quiet", now - m.rem.t); q.Set("moving", m.rem.moving); q.Set("aged", m.rem.aged); q.Set("jumped", now - m.rem.jumpT < 3); x.Set("remote", q); }   // another player's: how long without news
        auto it = runs.find(kv.first);
        if (it != runs.end()) {
            const TruckRun& r = it->second; Json rr = Json::Obj();
            rr.Set("job", r.job); rr.Set("st", RunName(r.st)); rr.Set("why", r.why); rr.Set("loads", r.loads);
            rr.Set("buckets", r.bucketsIn); rr.Set("yield", r.yielding); rr.Set("driving", r.controlling); rr.Set("cycle", r.lastCycle);
            if (r.lastTip.t >= 0) {   // its last tip: what it carried and what stayed in (kg; null: not weighed), raises after the first, creeps onto the mark, off the mark
                const TruckRun::TipStat& ts = r.lastTip; Json q = Json::Obj();
                q.Set("carried", ts.carried >= 0 ? Json(std::round(ts.carried)) : Json()); q.Set("left", ts.left >= 0 ? Json(std::round(ts.left)) : Json()); q.Set("weighed", ts.weighed);
                q.Set("retries", ts.retries); q.Set("creeps", ts.creeps); q.Set("misses", ts.misses); q.Set("flagged", ts.flagged); q.Set("ago", std::floor(now - ts.t));
                if (ts.posed) { q.Set("side", std::round(ts.side * 100) / 100); q.Set("turn", std::round(ts.turn / DEG * 10) / 10); } q.Set("lineups", ts.lineups); rr.Set("tip", std::move(q));
            }
            if (!r.tipFlag.empty()) rr.Set("tipFlag", r.tipFlag);
            if (!r.blockedBy.empty()) { rr.Set("waitFor", r.blockedBy); rr.Set("waitSince", r.blockedSince); }
            if (!r.resvFor.empty() && r.resvHold < 1e17) { V2 h = r.path.At(r.resvHold); Json q = Json::Arr(); q.Push(h.x); q.Push(h.z); rr.Set("givesWay", r.resvFor); rr.Set("holdAt", q); }   // where it stops to let that one by (Coordinate)
            if (!r.resvFor.empty() && r.resvHold < 1e17) if (auto f = firstOf.find(r.name < r.resvFor ? std::make_pair(r.name, r.resvFor) : std::make_pair(r.resvFor, r.name)); f != firstOf.end()) rr.Set("givesWhy", f->second.why);   // (a loader's plan: none)
            if (auto c = claims.find(r.name); c != claims.end() && !c->second.p.empty()) {   // the ground it claims (Coordinate): [x, z, s from now it gets there], every 4 m or so
                Json q = Json::Arr(); V2 last{1e18, 1e18}; const Claim& C = c->second;
                for (size_t i = 0; i < C.p.size() && q.Size() < 60; i++) if (Dist(C.p[i], last) >= 3.9 || i + 1 == C.p.size()) { last = C.p[i]; Json pt = Json::Arr(); pt.Push(std::round(C.p[i].x * 10) / 10); pt.Push(std::round(C.p[i].z * 10) / 10); pt.Push(std::round(C.tIn[i] * 10) / 10); q.Push(std::move(pt)); }
                rr.Set("claim", std::move(q)); if (C.committed) rr.Set("claimCommitted", true);
            }
            if (!r.path.pts.empty() && r.st != Run::Loading && r.st != Run::Tipping && r.st != Run::Lowering && r.st != Run::Parked) {
                std::vector<V2> pp; double last = -1e9;
                for (auto& p : r.path.pts) if (p.s >= r.s - 2 || &p == &r.path.pts.back()) { if (p.s - last < 1.5 && &p != &r.path.pts.back()) continue; last = p.s; pp.push_back(p.p); }
                rr.Set("path", Json()); paths.emplace_back(ms.Size(), std::move(pp));   // (filled in below)
                // how far along this route it is (m) and how long the route is: the haul line on the page puts it there; one-lane stretches as [s0, s1]
                rr.Set("s", std::round(std::max(0.0, r.s))); rr.Set("len", std::round(r.path.Length()));
                if (!r.path.spans.empty()) { Json q = Json::Arr(); for (auto& sp : r.path.spans) if (q.Size() < 8) { Json a = Json::Arr(); a.Push(std::round(sp.s0)); a.Push(std::round(sp.s1)); q.Push(std::move(a)); } rr.Set("lanes", std::move(q)); }
            }
            if (r.st == Run::Blocked) rr.Set("resume", RunName(r.resume));   // stopped: what it was doing (which way it was going)
            if (r.loaded) rr.Set("loaded", true);
            if (r.unstuck > 0 || r.stuckBlocked) { Json q = Json::Arr(); q.Push(r.stuckAt.x); q.Push(r.stuckAt.z); rr.Set("stuckAt", q); }   // where it got stuck
            if (r.st != Run::Idle && r.goal) { rr.Set("dest", DestJ(r)); rr.Set("goto", r.st == Run::ToPark || r.st == Run::Parked || (r.st == Run::Blocked && r.resume == Run::ToPark)); rr.Set("planning", r.ask || r.planning); }
            x.Set("run", std::move(rr));
        }
        if (JobOfLoader(kv.first)) {
            auto lit = loaders.find(kv.first);
            Json lr = Json::Obj(); const Job* jb = JobOfLoader(kv.first);
            lr.Set("job", jb->id); lr.Set("status", LoaderStatus(*jb));
            if (lit != loaders.end() && lit->second.repT >= 0) { lr.Set("loading", lit->second.rep.loading); lr.Set("bucketKg", lit->second.rep.bucket_kg); }
            x.Set("loaderRun", std::move(lr));
        }
        if (kv.first == labWatch) { Json c = Json::Arr(); for (int i = 0; i < m.o.nctl; i++) c.Push((double)m.o.ctl[i]); x.Set("ctl", c); }
        ms.Push(std::move(x));
    }
    o.Set("machines", std::move(ms));
    Json js = Json::Arr();
    for (auto& jb : jobs) {
        Json x = JobJ(jb); ManualJobState(jb, x); x.Set("loaderStatus", LoaderStatus(jb)); if (!jb.oreNote.empty()) x.Set("oreNote", jb.oreNote); if (!jb.digMoved.empty()) { auto li = loaders.find(jb.loader); if (now - jb.digMovedAt < 300 || (li != loaders.end() && li->second.rep.problem[0])) x.Set("digMoved", jb.digMoved); } if (jb.startAfterSetup) x.Set("settingUp", true); if (const Ver* v = VerOf("job:" + std::to_string(jb.id))) { x.Set("ver", v->v); if (!v->by.empty() && !v->by.back().second.name.empty()) x.Set("by", v->by.back().second.name); }
        int loads = 0, tips = 0, flagged = 0, retries = 0, misses = 0, posed = 0, lineups = 0; double leftKg = 0, sideSum = 0, turnSum = 0, sideMax = 0, turnMax = 0;
        double td = 0, tl = 0, tu = 0, tw = 0, tb = 0;
        for (auto& t : jb.trucks) {
            auto it = runs.find(t);
            if (it != runs.end()) {
                loads += it->second.loads; tips += it->second.tips; flagged += it->second.tipsFlagged; retries += it->second.tipRetries; misses += it->second.tipMissesAll; leftKg += it->second.tipLeftKg;
                const TruckRun& u = it->second; posed += u.tipsPosed; lineups += u.lineUpsAll; sideSum += u.tipSideSum; turnSum += u.tipTurnSum; sideMax = std::max(sideMax, u.tipSideMax); turnMax = std::max(turnMax, u.tipTurnMax);
                td += it->second.tDriving; tl += it->second.tWaitLoad;
                tu += it->second.tWaitDump; tw += it->second.tWaitLane; tb += it->second.tBlocked;
            }
        }
        x.Set("loads", loads);
        { Json q = Json::Obj(); q.Set("n", tips); q.Set("flagged", flagged); q.Set("retries", retries); q.Set("misses", misses); q.Set("leftKg", std::round(leftKg));
          q.Set("lineups", lineups); if (posed) { q.Set("sideAvg", std::round(sideSum / posed * 100) / 100); q.Set("sideMax", std::round(sideMax * 100) / 100); q.Set("turnAvg", std::round(turnSum / posed / DEG * 10) / 10); q.Set("turnMax", std::round(turnMax / DEG * 10) / 10); }   // how far off the mark (m; deg), over the tips that were measured
          x.Set("tips", std::move(q)); }   // how the tips went
        double tot = td + tl + tu + tw + tb;
        Json st = Json::Obj();
        st.Set("totalS", std::round(tot));
        st.Set("activeS", std::round(jb.activeS));
        st.Set("loadsPerHr", jb.activeS >= 60 ? loads * 3600.0 / jb.activeS : 0.0);
        int dp = tot > 1 ? (int)std::lround(100 * td / tot) : 0;
        int lp = tot > 1 ? (int)std::lround(100 * tl / tot) : 0;
        int up = tot > 1 ? (int)std::lround(100 * tu / tot) : 0;
        int wp = tot > 1 ? (int)std::lround(100 * tw / tot) : 0;
        int bp = tot > 1 ? (int)std::lround(100 * tb / tot) : 0;
        st.Set("drivePct", dp); st.Set("loadPct", lp); st.Set("dumpPct", up); st.Set("lanePct", wp); st.Set("blockedPct", bp);
        std::string advice;
        if (tot >= 60) {
            if (wp >= 25) advice = "High one-lane wait (" + std::to_string(wp) + "%) — consider widening narrow sections or adding a passing loop";
            else if (bp >= 20) advice = "Frequent stops/blocks (" + std::to_string(bp) + "%) — check tight bends or parked machines";
            else if (lp >= 45) advice = "Trucks spend " + std::to_string(lp) + "% loading/waiting at load — the loader is the bottleneck";
            else if (up >= 35) advice = "Trucks spend " + std::to_string(up) + "% tipping/waiting at dump — consider a second dump spot";
            else if (dp >= 65) advice = "Haul flow looks healthy (" + std::to_string(dp) + "% moving)";
        }
        st.Set("advice", advice);
        x.Set("kpi", KpiJ(jb));
        x.Set("stats", st);
        js.Push(std::move(x));
    }
    o.Set("jobs", std::move(js));
    { Json rg = Json::Arr(); for (auto& x : regrades) rg.Push(RegradeJ(x, true)); o.Set("regrades", rg); }
    Json sec = Json::Arr();
    for (auto& kv : locks) if (!kv.second.users.empty() || !kv.second.waiting.empty()) {
        Json x = Json::Obj(); x.Set("sec", kv.first); x.Set("entry", kv.second.entry);
        Json u = Json::Arr(); for (auto& n : kv.second.users) u.Push(n); x.Set("users", std::move(u));
        Json w = Json::Arr(); for (auto& n : kv.second.waiting) w.Push(n.first); x.Set("waiting", std::move(w));
        sec.Push(std::move(x));
    }
    o.Set("sections", std::move(sec));
    { Json rl = Json::Arr(); for (auto& r : rolls) rl.Push(RollJ(r, true)); o.Set("rolls", rl); }
    if (full) {
        CheckPlaces();
        auto ver = [&](Json& x, const std::string& key) { if (const Ver* v = VerOf(key)) { x.Set("ver", v->v); if (!v->by.empty() && !v->by.back().second.name.empty()) x.Set("by", v->by.back().second.name); } };
        Json a = Json::Arr(); for (auto& p : places) { Json x = PlaceJ(p); ver(x, "place:" + std::to_string(p.id)); auto it = checks.find(p.id); if (it != checks.end() && it->second.j.t == Json::OBJ) x.Set("ground", it->second.j); if (p.kind == PlaceKind::FillSite) x.Set("fill", FillState(p)); ManualPlaceState(p, x); WaitState(p, x); TurnState(p, x); a.Push(std::move(x)); } o.Set("places", std::move(a));
        // every road, however it was made: staked out in the game (ids below 0) or on the board; the net has them in this order
        Json b = Json::Arr(); size_t k = 0;
        auto add = [&](Json x) {
            Json secs = Json::Arr(); bool known = net && k < net->info.size() && net->info[k].secs.size() + 1 == x["pts"].Size() && !graphDirty;
            if (known) { for (int s : net->info[k].secs) secs.Push(s); x.Set("bad", net->info[k].bad); if (x["src"].Str() == "game") x.Set("oneLane", net->info[k].oneLane); }
            if (known) for (auto& h : net->hints) if (h.road == (int)k) {   // where a passing place would help most (the longest such stretch of this road)
                if (x.Has("bayHint") && x["bayHint"]["len"].Num() >= h.len) continue;
                Json q = Json::Obj(); q.Set("x", std::round(h.p.x * 10) / 10); q.Set("z", std::round(h.p.z * 10) / 10); q.Set("roadX", std::round(h.at.x * 10) / 10); q.Set("roadZ", std::round(h.at.z * 10) / 10);
                q.Set("len", std::round(h.len)); q.Set("a", std::round(h.a)); q.Set("b", std::round(h.b)); q.Set("work", std::round(h.work * 100) / 100); x.Set("bayHint", q);
            }
            else for (size_t i = 0; i + 1 < x["pts"].Size(); i++) secs.Push(-1);
            x.Set("secs", std::move(secs)); ver(x, "road:" + std::to_string((int)x["id"].Num())); b.Push(std::move(x)); k++;
        };
        for (auto& r : staked) {
            auto p = prefs.find(r.key); Road q; q.id = r.id; q.name = p != prefs.end() && !p->second.name.empty() ? p->second.name : r.name; q.pts = r.pts; int lanes = p == prefs.end() ? 0 : p->second.lanes; q.oneLane = lanes != 2;
            Json x = RoadJ(q); x.Set("src", "game"); x.Set("key", r.key); x.Set("lanes", lanes == 0 ? "auto" : lanes == 1 ? "one" : "two"); if (Removed(r.key)) x.Set("removed", true); add(x);
        }
        for (auto& r : roads) { Json x = RoadJ(r); x.Set("src", "board"); x.Set("lanes", r.oneLane ? "one" : "two"); add(x); }
        linksOf = net; o.Set("links", Json()); o.Set("groundKnown", ground != nullptr);   // (links, roadCond: filled in below)
        o.Set("roads", std::move(b));
        if (conds) { condOf = conds; hooked = (bool)fixHook; o.Set("roadCond", Json()); }
        o.Set("settings", SettingsJ());
        Json st = Json::Arr(); for (auto& s : sites) st.Push(SiteJ(s, true)); o.Set("sites", st);
        o.Set("waypoints", WaysJ());
        o.Set("keepOuts", KeepOutsJ(true));
        o.Set("keepMargin", KEEP_MARGIN);   // m round a zone the board keeps trucks out of as well (nav.h)
    }
    lines.assign(log.begin(), log.end());
    works = WorksJ(); if (perfLast.t == Json::OBJ) o.Set("perf", perfLast);
    stateLockedMs = ThreadCpuMs() - cpu0; lockedWall = WallMs() - lw0;
    }
    auto child = [](Json& j, const char* k) -> Json& { for (auto& kv : j.o) if (kv.first == k) return kv.second; return j; };
    Json& machines = child(o, "machines");
    for (auto& p : paths) {
        Json pp = Json::Arr(); for (V2 q : p.second) { Json a = Json::Arr(); a.Push(q.x); a.Push(q.z); pp.Push(std::move(a)); }
        child(child(machines.a[p.first], "run"), "path") = std::move(pp);
    }
    Json lg = Json::Arr();
    for (auto& ln : lines) { Json x = Json::Obj(); x.Set("t", ln.t); x.Set("level", ln.level); x.Set("text", ln.text); if (!ln.who.empty()) x.Set("who", ln.who); lg.Push(std::move(x)); }
    o.Set("log", std::move(lg));
    o.Set("works", std::move(works));
    if (full) {
        std::lock_guard<std::mutex> pl(partsMu);
        if (linksOf != linksTextOf || linksText.empty()) {
            Json lk = Json::Arr();
            if (linksOf) for (auto& l : linksOf->links) { Json pts = Json::Arr(); for (V2 p : l) { Json q = Json::Arr(); q.Push(p.x); q.Push(p.z); pts.Push(std::move(q)); } Json x = Json::Obj(); x.Set("pts", std::move(pts)); lk.Push(std::move(x)); }
            linksText = lk.Dump(); linksTextOf = linksOf;
        }
        child(o, "links") = Json::Raw(linksText);
        if (condOf) {
            if (condOf != condTextOf || hooked != condTextHooked) { condText = CondJOf(*condOf, hooked).Dump(); condTextOf = condOf; condTextHooked = hooked; }
            child(o, "roadCond") = Json::Raw(condText);
        }
    }
    std::string text = o.Dump();
    { std::lock_guard<std::mutex> pl(perfMu); perfState.Add(WallMs() - wall0); perfStateLock.Add(lockedWall); if (full) perfStateFull++; }
    return text;
}
std::string Board::Trails() {
    std::vector<std::pair<std::string, std::vector<V2>>> got;   // copied under the lock; made into JSON once the game's tick may run again
    { std::lock_guard<std::mutex> l(mu); for (auto& kv : mach) if (kv.second.o.kind != Kind::Person) got.emplace_back(kv.first, kv.second.trail); }
    Json o = Json::Obj();
    for (auto& g : got) {
        Json a = Json::Arr(); for (auto& p : g.second) { Json q = Json::Arr(); q.Push(p.x); q.Push(p.z); a.Push(q); }
        o.Set(g.first, a);
    }
    return o.Dump();
}
std::string Board::StatsCsv() {
    std::lock_guard<std::mutex> l(mu);
    std::string out = "job,truck,loads,last_cycle_s,driving_s,wait_load_s,wait_dump_s,wait_lane_s,blocked_s,drive_pct\n";
    auto csvEsc = [](const std::string& s) {
        std::string r = "\"";
        for (char ch : s) { if (ch == '"') r += "\"\""; else r += ch; }
        r += '"'; return r;
    };
    for (const auto& jb : jobs) {
        for (const auto& t : jb.trucks) {
            auto it = runs.find(t);
            if (it == runs.end()) continue;
            const TruckRun& r = it->second;
            double tot = r.tDriving + r.tWaitLoad + r.tWaitDump + r.tWaitLane + r.tBlocked;
            int dp = tot > 1 ? (int)std::lround(100 * r.tDriving / tot) : 0;
            char b[200];
            snprintf(b, sizeof b, ",%d,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%d\n",
                     r.loads, r.lastCycle, r.tDriving, r.tWaitLoad, r.tWaitDump, r.tWaitLane, r.tBlocked, dp);
            out += csvEsc(jb.name) + "," + csvEsc(t) + b;
        }
    }
    return out;
}

Json Board::Command(const Json& cmd, const Actor& who) {
    std::lock_guard<std::mutex> l(mu);
    Revise();   // (changes made since the last look are not this person's)
    actor = who; Json st = Stale(cmd); if (st.t == Json::OBJ) { actor = Actor(); return st; }
    std::string op = cmd["op"].Str(), kind = op.substr(0, op.find('.')); const Ver* was = VerOf(kind + ":" + std::to_string((int)cmd["id"].Num())); std::string oldName = was ? was->name : "";
    int seq0 = logSeq; actor = who;
    if (traceFn && op != "path.check") { std::string d = cmd.Dump(); if (d.size() > 400) d = d.substr(0, 400) + "..."; Trace("  > t %.0f command%s%s: %s", now, who.name.empty() ? "" : " by ", who.name.c_str(), d.c_str()); }
    Json r = CommandLocked(cmd);
    if (r["ok"].Bool() && cmd["op"].Str() != "lab.watch") dirty = true;
    Revise();
    if (r["ok"].Bool() && !who.name.empty() && logSeq == seq0) Tell(cmd, r, oldName);
    actor = Actor();
    // the new version of what was edited, so that the page's next edit of it is not taken for an old one
    int id = (int)(r.Has("id") ? r["id"].Num() : cmd["id"].Num());
    if (r["ok"].Bool() && (kind == "place" || kind == "road" || kind == "job" || kind == "keepout") && id) if (const Ver* v = VerOf(kind + ":" + std::to_string(id))) r.Set("ver", v->v);
    return r;
}

// ---- several people at once
// What an edit is about, written down: a change in it is a new version. A job's running or not is left out: that changes as
// it runs, and starting or stopping is never an edit made on an old view.
void Board::Revise() {
    std::set<std::string> seen; bool changed = false;
    auto see = [&](const std::string& key, const std::string& sig, const std::string& name) {
        seen.insert(key); Ver& v = vers[key]; v.name = name;
        if (v.v && v.sig == sig && !v.gone) return;
        v.v++; v.sig = sig; v.gone = false; v.by.push_back({v.v, actor}); if (v.by.size() > 16) v.by.pop_front(); changed = true;
    };
    for (auto& p : places) see("place:" + std::to_string(p.id), PlaceJ(p).Dump(), p.name);
    for (auto& r : roads) see("road:" + std::to_string(r.id), RoadJ(r).Dump(), r.name);
    for (auto& r : staked) { auto p = prefs.find(r.key); std::string n = p != prefs.end() && !p->second.name.empty() ? p->second.name : r.name; see("road:" + std::to_string(r.id), n + "|" + std::to_string(p == prefs.end() ? 0 : p->second.lanes) + (Removed(r.key) ? "|removed" : ""), n); }
    for (auto& j : jobs) { Json x = JobJ(j); x.Set("active", false); x.Set("paused", false); see("job:" + std::to_string(j.id), x.Dump(), j.name); }
    for (auto& k : keepOuts) { std::string sig = k.name + (k.on ? "|on" : "|off"); char b[48]; for (V2 q : k.pts) { snprintf(b, sizeof b, "|%.2f,%.2f", q.x, q.z); sig += b; } see("keepout:" + std::to_string(k.id), sig, k.name); }
    for (auto& kv : vers) if (!kv.second.gone && !seen.count(kv.first)) { Ver& v = kv.second; v.gone = true; v.v++; v.by.push_back({v.v, actor}); if (v.by.size() > 16) v.by.pop_front(); changed = true; }
    if (changed) planSeq++;
}
// an edit made on an old view: refused when someone else changed the thing since (the page sends the version it saw)
Json Board::Stale(const Json& c) {
    std::string op = c["op"].Str(), kind = op.substr(0, op.find('.'));
    if (!c.Has("ver") || !c.Has("id") || (kind != "place" && kind != "road" && kind != "job" && kind != "keepout") || op == "job.start" || op == "job.stop" || op == "job.pause" || op == "job.resume") return Json();
    const Ver* v = VerOf(kind + ":" + std::to_string((int)c["id"].Num())); int saw = (int)c["ver"].Num();
    if (!v || saw >= v->v) return Json();
    const Actor* other = nullptr; bool someone = false;
    for (auto& b : v->by) if (b.first > saw && (b.second.id.empty() || b.second.id != actor.id)) { someone = true; if (!b.second.name.empty()) other = &b.second; }
    if (!someone) return Json();   // only this person's own changes since: theirs, not lost
    std::string what = v->name.empty() ? "it" : v->name, by = other ? other->name : "someone else";
    Json o = Json::Obj(); o.Set("ok", false); o.Set("stale", true); o.Set("ver", v->v); if (other) o.Set("by", other->name);
    o.Set("error", v->gone ? by + " deleted " + what + " a moment ago: your change was not made"
                           : by + " changed " + what + " while you were at it: your change was not made. The board shows theirs now; do yours again if it is still wanted");
    return o;
}
// a line in the log for an edit that says nothing itself: "Ana moved Dump 2"
void Board::Tell(const Json& c, const Json& r, const std::string& oldName) {
    std::string op = c["op"].Str(), who = actor.name, kind = op.substr(0, op.find('.')); int id = (int)(r.Has("id") ? r["id"].Num() : c["id"].Num());
    const Ver* v = VerOf(kind + ":" + std::to_string(id)); std::string name = v ? v->name : "";
    auto say = [&](const std::string& s) { Log(0, "%s %s", who.c_str(), s.c_str()); };
    bool made = v && v->v == 1;
    if (op == "place.set" || op == "road.set" || op == "job.set") {
        if (made) say("added " + name);
        else if (c.Has("pts")) say("reshaped " + name);
        else if (c.Has("x")) say("moved " + name);
        else if (c.Has("h")) say("turned " + name);
        else if (c.Has("name")) say("renamed " + (oldName.empty() ? std::string("it") : oldName) + " to " + name);
        else if (c.Has("removed")) say((c["removed"].Bool() ? "deleted " : "put back ") + name);
        else if (c.Has("oneLane")) say("made " + name + (c["oneLane"].t == Json::NUL ? " one or two lanes by its ground" : c["oneLane"].Bool() ? " one lane" : " two lanes"));
        else if (c.Has("addTruck")) say("put " + c["addTruck"].Str() + " on " + name);
        else if (c.Has("removeTruck")) say("took " + c["removeTruck"].Str() + " off " + name);
        else say("changed " + name);
    }
    else if (op == "place.del" || op == "road.del" || op == "job.del") say("deleted " + name);
    else if (op == "road.split") say("split " + name + " in two");
    else if (op == "road.join") say("joined a road onto " + name);
    else if (op == "place.better") say("moved " + name + " to better ground");
    else if (op == "place.lineup") say("lined " + name + " up with " + r["plant"].Str());
    else if (op == "truck.send") say("sent " + c["name"].Str() + " on");
    else if (op == "machine.goto" || op == "truck.park") { const Place* p = FindPlace((int)c["place"].Num()); say("sent " + c["name"].Str() + " to " + (p ? p->name : c["label"].Str().empty() ? std::string("a point on the map") : c["label"].Str())); }
    else if (op == "settings.set") say("changed the driving settings");
    else if (op == "machine.test") say("tested " + c["name"].Str() + ": " + c["what"].Str());
}

// a honk from the seat of the machine that loads (game.cpp): the job truck standing at its load place nearest the player goes to tip
std::string Board::HonkSend(const std::string& who, V2 pos) {
    std::lock_guard<std::mutex> l(mu);
    if (!set.honkSend || !host || who.empty()) return "";
    const MachineView* me = Mach(who); if (me && me->o.kind == Kind::Hauler) return "";   // a hauler's own horn is only a horn
    if (now - honkT < 3) return "";   // one truck a honk: the same honk held, or honked again at once, is not another
    honkT = now;
    TruckRun* best = nullptr; double bestD = 40;
    for (auto& kv : runs) {
        TruckRun& r = kv.second; if (r.st != Run::Loading || r.sendNow || !r.job) continue;
        const MachineView* m = Mach(kv.first); const Job* j = FindJob(r.job); const Place* lp = j ? FindPlace(j->load) : nullptr; if (!m || !lp) continue;
        if (Dist(m->o.p, lp->p) > 30) continue;   // standing at its load place, not on its way
        double d = Dist(m->o.p, pos); if (d < bestD) bestD = d, best = &r;
    }
    if (!best) {
        if (!honkNone) { honkNone = true; honkText = "no truck waiting near you"; honkN++; Log(0, "honk: no truck waiting near you"); }   // said once, until a truck is sent again
        return "";
    }
    best->sendNow = true; honkNone = false; honkText = best->name + " loaded, goes to tip"; honkN++;
    Log(0, "honk: %s loaded, goes to tip", best->name.c_str());
    return best->name;
}

void Board::JobChanged(Job& j) {
    // trucks: a run for each; a truck can be in one job only
    for (auto& t : j.trucks) {
        for (auto& o : jobs) if (&o != &j) o.trucks.erase(std::remove(o.trucks.begin(), o.trucks.end(), t), o.trucks.end());
        TruckRun& r = runs[t]; if (r.name.empty()) r.name = t;
        if (r.job != j.id && r.roll) if (RollJob* x = FindRoll(r.roll)) EndRoll(*x, "its roller was put on a haul job");
        if (r.job != j.id) {   // what is in its body stays there: a truck taken off with a load (or some buckets) and put back on goes to tip it
            auto cy = carry.find(t); bool had = r.loaded || r.bucketsIn > 0 || (cy != carry.end() && cy->second.loaded);
            if (cy != carry.end()) { r.bucketsIn = std::max(r.bucketsIn, cy->second.buckets); r.estKg = std::max(r.estKg, cy->second.est); carry.erase(cy); }
            StopRun(r, "new job"); r.job = j.id; r.loads = 0; r.loaded = had; r.tDriving = r.tWaitLoad = r.tWaitDump = r.tWaitLane = r.tBlocked = 0; r.kpiN = 0; std::fill(r.kpiPh, r.kpiPh + 6, 0.0); std::fill(r.kpiWhy, r.kpiWhy + 8, 0.0);
            r.tips = r.tipsFlagged = r.tipRetries = r.tipMissesAll = 0; r.tipLeftKg = 0; r.tipsPosed = r.lineUpsAll = 0; r.tipSideSum = r.tipTurnSum = r.tipSideMax = r.tipTurnMax = 0;
        }
    }
    for (auto it = runs.begin(); it != runs.end();) {
        TruckRun& r = it->second;
        if (!JobOfTruck(r.name) && !r.roll && r.st != Run::ToPark && r.st != Run::Parked) {
            if (r.loaded || r.bucketsIn > 0) carry[r.name] = Carry{true, r.bucketsIn, r.estKg};
            StopRun(r, "taken off the job");
            if (r.releaseOnce) { r.job = 0; ++it; } else it = runs.erase(it);
        } else ++it;
    }
    if (!j.loader.empty()) loaders[j.loader].orderVersion++;
}

static Json Err(const std::string& e) { Json o = Json::Obj(); o.Set("ok", false); o.Set("error", e); return o; }
static Json Ok() { Json o = Json::Obj(); o.Set("ok", true); return o; }

// ---- editing the board's roads: names, cutting one in two, joining two
static std::string CapUtf8(std::string t, size_t n) {   // at most n bytes, not cutting a character in two
    if (t.size() <= n) return t;
    size_t k = n; while (k > 0 && ((unsigned char)t[k] & 0xC0) == 0x80) k--;
    t.resize(k); while (!t.empty() && t.back() == ' ') t.pop_back(); return t;
}
bool Board::Adopted(const std::string& key) const { if (key.empty()) return false; for (auto& r : roads) if (r.from == key) return true; return false; }
bool Board::Removed(const std::string& key) const { auto p = prefs.find(key); return p != prefs.end() && p->second.removed; }
bool Board::RoadName(const std::string& want, int self, std::string& out, std::string& err, const std::string& adopting) const {
    const char* ws = " \t\r\n"; size_t a = want.find_first_not_of(ws), b = want.find_last_not_of(ws);
    if (a == std::string::npos) { err = "a road needs a name"; return false; }
    std::string s = CapUtf8(want.substr(a, b - a + 1), 40);
    auto taken = [&](const std::string& n) {
        for (auto& r : roads) if (r.id != self && r.name == n) return true;
        for (auto& r : staked) { if (r.id == self || (!adopting.empty() && r.key == adopting) || LeftOut(r.key)) continue; auto p = prefs.find(r.key); if ((p != prefs.end() && !p->second.name.empty() ? p->second.name : r.name) == n) return true; }
        return false;
    };
    out = s;
    for (int k = 2; taken(out); k++) { std::string suf = " (" + std::to_string(k) + ")"; out = CapUtf8(s, 40 - suf.size()) + suf; }
    return true;
}
void Board::RoadWorksStop(int id, const char* why) {
    for (auto& rj : rolls) if (rj.road == id && rj.active) EndRoll(rj, why);
    for (auto& g : regrades) if (g.road == id && g.active) StopRegrade(g, why);
    for (auto& j : gradeJobs) if (j.road == id && j.active && !j.feed) {
        j.active = false; Log(1, "%s: %s", j.name.c_str(), why);
        for (auto& kv : grades) if (kv.second.job == j.id) StopGrade(kv.second, why);
    }
}
void Board::ForgetConds(int a, int b) {
    if (conds) { auto c = std::make_shared<RoadConds>(*conds); c->roads.erase(std::remove_if(c->roads.begin(), c->roads.end(), [&](const RoadCondition& r) { return r.id == a || r.id == b; }), c->roads.end()); conds = c; }
    condSkip = condVer; condAt = -1e9; condDirty = true;
}
static double PolyLenOf(const std::vector<V2>& p) { double s = 0; for (size_t i = 1; i < p.size(); i++) s += Dist(p[i - 1], p[i]); return s; }
Json Board::RoadEdit(const std::string& op, const Json& c) {
    auto find = [&](int id) -> Road* { for (auto& r : roads) if (r.id == id) return &r; return nullptr; };
    auto game = [&](int id) { for (auto& r : staked) if (r.id == id) return true; return false; };
    const int id = (int)c["id"].Num();
    if (game(id)) return Err("this road was built in the game: copy it onto the board first, then edit the copy");
    Road* rd = find(id); if (!rd) return Err("no such road");
    char b[200];
    if (op == "road.split") {
        V2 p{c["x"].Num(), c["z"].Num()}; if (!c.Has("x") || !c.Has("z") || !std::isfinite(p.x) || !std::isfinite(p.z)) return Err("where to split it: x and z");
        const std::vector<V2>& P = rd->pts; if (P.size() < 2) return Err("the road has no line to split");
        std::vector<double> cum{0}; for (size_t i = 1; i < P.size(); i++) cum.push_back(cum.back() + Dist(P[i - 1], P[i]));
        const double L = cum.back(); double best = 1e18, S = 0; size_t seg = 0; V2 q;
        for (size_t i = 0; i + 1 < P.size(); i++) { double t = SegT(P[i], P[i + 1], p); V2 x = P[i] + (P[i + 1] - P[i]) * t; double d = Dist(p, x); if (d < best) { best = d; seg = i; q = x; S = cum[i] + Dist(P[i], x); } }
        if (best > 6) { snprintf(b, sizeof b, "that is %.1f m from the road's line: split it on the line (6 m off at most)", best); return Err(b); }
        if (S < 3 || L - S < 3) { snprintf(b, sizeof b, "too near the road's end (%.1f m): each part must be 3 m long or more", std::min(S, L - S)); return Err(b); }
        std::vector<V2> a(P.begin(), P.begin() + seg + 1), rest;   // the cut: a point of the road within 0.5 m, else a new one; both parts have it
        if (Dist(q, P[seg]) < 0.5) { rest.assign(P.begin() + seg, P.end()); S = cum[seg]; }
        else if (Dist(q, P[seg + 1]) < 0.5) { a.push_back(P[seg + 1]); rest.assign(P.begin() + seg + 1, P.end()); S = cum[seg + 1]; }
        else { a.push_back(q); rest.push_back(q); rest.insert(rest.end(), P.begin() + seg + 1, P.end()); }
        std::string nm; if (c.Has("name")) { std::string e; if (!RoadName(c["name"].Str(), 0, nm, e)) return Err(e); } else nm = FreeRoadName();
        RoadWorksStop(id, "its road was split in two: start it again");
        Road r2 = *rd; r2.id = nextId++; r2.name = nm; r2.pts = std::move(rest); rd->pts = std::move(a);   // (the second part is on the same game road, if any: `from` too)
        const int id2 = r2.id; const size_t at = rd - roads.data() + 1; roads.insert(roads.begin() + at, std::move(r2));
        // what refers to the road by its id: the part its stretch is on; one across the cut keeps its longer part
        auto stretch = [&](int& road, double& s0, double& s1, const std::string& what) {
            if (road != id) return;
            const double e = s1 < 0 ? L : s1;
            if (e <= S + 0.5) { if (s1 > S) s1 = -1; return; }
            if (s0 >= S - 0.5) { road = id2; s0 = std::max(0.0, s0 - S); s1 = s1 < 0 ? -1 : s1 - S; return; }
            if (S - s0 >= e - S) s1 = -1; else { road = id2; s0 = 0; s1 = s1 < 0 ? -1 : s1 - S; }
            Log(1, "%s: its stretch was across where the road was split: now on %s only", what.c_str(), find(road)->name.c_str());
        };
        for (auto& rj : rolls) stretch(rj.road, rj.from, rj.to, rj.name);
        for (auto& g : regrades) stretch(g.road, g.s0, g.s1, g.name);
        if (auto it = wear.find(id); it != wear.end()) {   // the traffic over it, shared out by length; what lies on it is read again
            RoadWear w = it->second; w.roughOf = nullptr; w.treesOf = nullptr; w.shape = 0; w.wetAt.clear(); w.wet = 0; w.trees = 0;
            RoadWear w2 = w; w.metres *= S / L; w2.metres *= (L - S) / L; it->second = w; wear[id2] = w2;
        }
        ForgetConds(id, id2); RoadsChanged();
        Json o = Ok(); o.Set("id", id); o.Set("id2", id2); return o;
    }
    // road.join
    const int id2 = (int)c["id2"].Num();
    if (id2 == id) return Err("a road cannot be joined to itself");
    if (game(id2)) return Err("the other road was built in the game: copy it onto the board first, then join the copy");
    Road* r2 = find(id2); if (!r2) return Err("no such road to join (id2)");
    if (rd->pts.size() < 2 || r2->pts.size() < 2) return Err("a road has no line to join");
    const std::vector<V2> A = rd->pts, B = r2->pts; const double LA = PolyLenOf(A), LB = PolyLenOf(B);
    const double dEE = Dist(A.back(), B.back()), dES = Dist(A.back(), B.front()), dSE = Dist(A.front(), B.back()), dSS = Dist(A.front(), B.front());
    const double gapAll = std::min({dES, dEE, dSE, dSS});
    if (gapAll > 4) { snprintf(b, sizeof b, "their ends are %.1f m apart at the nearest: two roads are joined where their ends meet (4 m or less)", gapAll); return Err(b); }
    const bool after = std::min(dES, dEE) <= std::min(dSE, dSS);       // id2 goes on after id's end (else before its start)
    const bool rev = after ? dEE < dES : dSS < dSE;                     // id2's points the other way round
    std::vector<V2> Bo = B; if (rev) std::reverse(Bo.begin(), Bo.end());
    double gap = after ? Dist(A.back(), Bo.front()) : Dist(Bo.back(), A.front());
    std::vector<V2> J;
    if (after) { J = A; J.insert(J.end(), Bo.begin() + (gap <= 0.5 ? 1 : 0), Bo.end()); }
    else { J = Bo; if (gap <= 0.5) J.pop_back(); J.insert(J.end(), A.begin(), A.end()); }
    if (gap <= 0.5) gap = 0;
    const double offA = after ? 0 : LB + gap, offB = after ? LA + gap : 0;
    RoadWorksStop(id, "its road was joined to another: start it again"); RoadWorksStop(id2, "its road was joined to another: start it again");
    rd->pts = std::move(J);
    if (rd->from.empty()) rd->from = r2->from;   // (copied from a game road: still so)
    else if (!r2->from.empty() && r2->from != rd->from) Log(1, "%s: joined to %s, which was copied from another road built in the game: that one is on the map again", rd->name.c_str(), r2->name.c_str());
    // what refers to either road: the same stretch of the one road now
    for (auto& rj : rolls) {
        if (rj.road == id) { rj.from += offA; rj.to = (rj.to < 0 ? LA : rj.to) + offA; }
        else if (rj.road == id2) { double s0 = rj.from, s1 = rj.to < 0 ? LB : rj.to; if (rev) { double t = LB - s1; s1 = LB - s0; s0 = t; } rj.road = id; rj.from = offB + s0; rj.to = offB + s1; }
    }
    for (auto& g : regrades) {
        if (g.road == id) { g.s0 += offA; g.s1 = (g.s1 < 0 ? LA : g.s1) + offA; }
        else if (g.road == id2) { double s0 = g.s0, s1 = g.s1 < 0 ? LB : g.s1; if (rev) { double t = LB - s1; s1 = LB - s0; s0 = t; } g.road = id; g.s0 = offB + s0; g.s1 = offB + s1; }
    }
    for (auto& j : gradeJobs) if (j.road == id2) j.road = id;
    {   // the traffic over both, added up; what lies on it is read again
        auto ia = wear.find(id), ib = wear.find(id2);
        if (ib != wear.end()) {
            RoadWear w = ia != wear.end() ? ia->second : RoadWear(); const RoadWear& o = ib->second;
            w.metres += o.metres; w.jobs = std::max(w.jobs, o.jobs); w.graded = w.graded < 0 || o.graded < 0 ? -1 : std::min(w.graded, o.graded);
            if (o.slowN) { w.slow = (w.slow * w.slowN + o.slow * o.slowN) / (w.slowN + o.slowN); w.slowN += o.slowN; }
            wear[id] = w; wear.erase(id2);
        }
        if (auto it = wear.find(id); it != wear.end()) { RoadWear& w = it->second; w.roughOf = nullptr; w.treesOf = nullptr; w.shape = 0; w.wetAt.clear(); w.wet = 0; w.trees = 0; }
    }
    roads.erase(std::remove_if(roads.begin(), roads.end(), [&](const Road& r) { return r.id == id2; }), roads.end());
    ForgetConds(id, id2); RoadsChanged();
    Json o = Ok(); o.Set("id", id); return o;
}

Json Board::CommandLocked(const Json& c) {
    std::string op = c["op"].Str();
    if (op.rfind("grade.", 0) == 0 || op.rfind("roll.", 0) == 0 || op == "machine.mark") return WorksCommand(c);   // road works (board_works.cpp, board_roll.cpp)
    if (op.rfind("site.", 0) == 0) return SiteCommand(op, c);   // ore sites: board_site.cpp
    if (op.rfind("digger.", 0) == 0) return DiggerCommand(op, c);   // excavators: board_digger.cpp
    if (op == "road.fix") return RoadFix(c);
    if (op.rfind("keepout.", 0) == 0) return KeepOutCommand(op, c);   // keep-out zones: board_keepout.cpp
    if (op.rfind("way.", 0) == 0 || op == "path.check") return ManualCommand(op, c);   // drawn ways: manual.cpp
    auto readV = [](const Json& j, V2& v) { if (!j.Has("x") || !j.Has("z")) return false; v = {j["x"].Num(), j["z"].Num()}; return std::isfinite(v.x) && std::isfinite(v.z); };
    auto nameFree = [&](PlaceKind k) {
        const char* base = k == PlaceKind::Dig ? "Dig" : k == PlaceKind::Load ? "Load" : k == PlaceKind::Dump ? "Dump" : "Park";
        for (int n = 1;; n++) { std::string s = std::string(base) + " " + std::to_string(n); bool used = false; for (auto& p : places) if (p.name == s) used = true; if (!used) return s; }
    };
    if (op.rfind("fill.", 0) == 0) return FillCommand(op, c);
    if (op == "place.set") if (const Place* q = c.Has("id") ? FindPlace((int)c["id"].Num()) : nullptr; q ? q->kind == PlaceKind::FillSite : c["kind"].Str() == "fill") return FillCommand(op, c);
    if (op == "place.set") {
        PlaceKind k; V2 p;
        Place* pl = c.Has("id") ? FindPlace((int)c["id"].Num()) : nullptr;
        if (pl) lipShort.erase(pl->id);
        const Place before = pl ? *pl : Place();   // (a refused edit leaves it as it was)
        const V2 oldP = pl ? pl->p : V2{}; const double oldH = pl ? pl->h : 0; const bool isNew = !pl;   // (moved, maybe: where the hopper is from it is learned again)
        if (!pl) {
            if (!PlaceKindFrom(c["kind"].Str(), k)) return Err("kind must be dig, load, dump, park or fill");
            if (!readV(c, p)) return Err("x and z are needed");
            places.push_back(Place{nextId++, k, c["name"].Str(nameFree(k)), p, c["h"].Num() * DEG});
            pl = &places.back();
        } else {
            if (c.Has("x") && readV(c, p)) pl->p = p;
            if (c.Has("h")) pl->h = Wrap(c["h"].Num() * DEG);
            if (c.Has("name") && !c["name"].Str().empty()) pl->name = c["name"].Str().substr(0, 40);
        }
        if (c.Has("grade")) { pl->hasGrade = c["grade"].t == Json::NUM; pl->grade = c["grade"].Num(); }
        if (c.Has("onGrade")) pl->onGrade = c["onGrade"].Bool();
        if (c.Has("gradeGroup")) pl->gradeGroup = c["gradeGroup"].t == Json::NUM ? (int)Cl(c["gradeGroup"].Num(), -1.0, 7.0) : -1;
        if (c.Has("gradeSlope") && std::isfinite(c["gradeSlope"].Num())) pl->gradeSlope = Cl(c["gradeSlope"].Num(), -12.0, 12.0);
        std::vector<std::string> warn; std::string bad = ManualPlaceRead(*pl, c, isNew ? pl->p : oldP, isNew ? pl->h : oldH, warn);   // its entry and exit paths (manual.cpp)
        if (bad.empty()) bad = WaitRead(*pl, c, warn);   // its waiting spots (board_wait.cpp)
        if (!bad.empty()) { if (isNew) places.pop_back(); else *pl = before; return Err(bad); }
        for (auto& j : jobs) if (j.dig == pl->id || j.load == pl->id || j.dump == pl->id) JobChanged(j);
        Json o = Ok(); o.Set("id", pl->id); if (!warn.empty()) { Json w = Json::Arr(); for (auto& x : warn) w.Push(x); o.Set("warnings", w); } return o;
    }
    if (op == "place.better") {   // to the better spot its ground check found
        Place* pl = FindPlace((int)c["id"].Num()); if (!pl) return Err("no such place"); if (!ground) return Err("the ground is not known yet");
        V2 at; double h; if (!Better(*pl, at, h)) return Err("no better spot close by");
        Log(0, "%s moved %.0f m to better ground", pl->name.c_str(), Dist(at, pl->p)); V2 o = pl->p; double oh = pl->h; pl->p = at; pl->h = h; PlacePathsMoved(*pl, o, oh);
        for (auto& j : jobs) if (j.dig == pl->id || j.load == pl->id || j.dump == pl->id) JobChanged(j);
        return Ok();
    }
    if (op == "place.toplant") {   // a dump at a feeder, the sell site or a crusher, found from the ground round it (PlantDump): {plant, job?, id?, preview?}
        const std::string plant = c["plant"].Str(); Job* j = c.Has("job") ? FindJob((int)c["job"].Num()) : nullptr; if (c.Has("job") && !j) return Err("no such job");
        Place* pl = c.Has("id") ? FindPlace((int)c["id"].Num()) : nullptr; if (c.Has("id") && !pl) return Err("no such place"); if (pl && pl->kind != PlaceKind::Dump) return Err("only a dump place goes to a plant");
        if (!pl && j) if (Place* own = FindPlace(j->dump); own && own->kind == PlaceKind::Dump) { int users = 0; for (auto& x : jobs) users += x.dump == own->id || x.load == own->id || x.dig == own->id; if (users == 1) pl = own; }   // (the job's own dump, used by no other job: moved there, not a new one each press)
        double ab = 0; auto take = [&](const std::string& t) { if (const MachineView* m = Mach(t)) ab = std::max(ab, m->o.axleBack); };   // the longest truck that tips there: the shorter ones stand where they should by TipEdge
        if (j) for (auto& t : j->trucks) take(t); if (ab <= 0) for (auto& kv : mach) if (kv.second.o.kind == Kind::Hauler) take(kv.first);
        double hint = 0; const double* hp = nullptr; const MachineView* pm = Mach(plant);
        if (pl) { hint = pl->h; hp = &hint; } else if (const Place* lp = j ? FindPlace(j->load) : nullptr; lp && pm) { hint = HeadingOf(lp->p - pm->o.p); hp = &hint; }
        Place at; std::string why; bool wall = false; if (!PlantDump(plant, hp, ab, at, why, wall)) return Err(why);
        Json o = Ok(); o.Set("x", at.p.x); o.Set("z", at.p.z); o.Set("h", at.h / DEG); o.Set("wall", wall); o.Set("plant", plant);
        if (c["preview"].Bool()) return o;
        if (!pl) { places.push_back(Place{nextId++, PlaceKind::Dump, nameFree(PlaceKind::Dump), at.p, at.h}); pl = &places.back(); }
        else { V2 was = pl->p; double wasH = pl->h; pl->p = at.p; pl->h = at.h; PlacePathsMoved(*pl, was, wasH); }
        lipShort.erase(pl->id);
        if (j) { j->dump = pl->id; FillForJob(*j); }
        Log(0, "%s: at %s, facing %.0f deg, %s", pl->name.c_str(), plant.c_str(), at.h / DEG, wall ? "the trucks' tails over the drop into its hopper" : "on the flat, the tails 4 m from its middle");
        for (auto& jj : jobs) if (jj.dig == pl->id || jj.load == pl->id || jj.dump == pl->id) JobChanged(jj);
        o.Set("id", pl->id); return o;
    }
    if (op == "place.lineup") {   // a dump place by a feeder or crusher: its line through the plant's anchor, the way it faces kept (the game gives the plant's place only, not which way it lies)
        Place* pl = FindPlace((int)c["id"].Num()); if (!pl) return Err("no such place"); if (pl->kind != PlaceKind::Dump) return Err("only a dump place lines up with a feeder");
        const MachineView* best = nullptr; std::string bn; double bd = 1e9;
        for (auto& kv : mach) {
            static const char* const kinds[] = {"feeder", "crusher", "screener"}; bool plant = false; for (const char* k : kinds) if (kv.first.find(k) != std::string::npos) plant = true;
            if (!plant || now - kv.second.seen > 5) continue;
            V2 e = kv.second.o.p - pl->p; double back = -Dot(e, Dir(pl->h)), side = std::fabs(Dot(e, Left(pl->h)));
            if (back > 0 && back < 30 && side < 10 && Len(e) < bd) { bd = Len(e); best = &kv.second; bn = kv.first; }
        }
        if (!best) return Err("no feeder or crusher behind " + pl->name + " (within 30 m behind it and 10 m to the side)");
        double off = Dot(best->o.p - pl->p, Left(pl->h)); pl->p = pl->p + Left(pl->h) * off; lipShort.erase(pl->id);
        Log(0, "%s lined up with %s: moved %.2f m to the side, so that its line runs through the middle of %s", pl->name.c_str(), bn.c_str(), std::fabs(off), bn.c_str());
        for (auto& j : jobs) if (j.dig == pl->id || j.load == pl->id || j.dump == pl->id) JobChanged(j);
        Json o = Ok(); o.Set("id", pl->id); o.Set("moved", std::round(off * 100) / 100); o.Set("plant", bn); return o;
    }
    if (op == "place.del") {
        int id = (int)c["id"].Num();
        auto it = std::find_if(places.begin(), places.end(), [&](const Place& p) { return p.id == id; });
        if (it == places.end()) return Err("no such place");
        for (auto& j : jobs) {
            bool changed = false;
            if (j.dig == id) {
                j.dig = 0; changed = true;
                if (j.active && !j.loader.empty()) { j.active = false; Log(1, "%s stopped: its dig place was deleted", j.name.c_str()); }
            }
            if (j.load == id || j.dump == id) {
                if (j.load == id) j.load = 0;
                if (j.dump == id) j.dump = 0;
                changed = true;
                if (j.active) { j.active = false; Log(1, "%s stopped: one of its places was deleted", j.name.c_str()); }
            }
            if (changed && !j.loader.empty()) loaders[j.loader].orderVersion++;
        }
        goalLock.erase(id);
        for (auto& kv : runs) {
            if (kv.second.leaving == id) kv.second.leaving = 0;
            if (kv.second.goal == id || SiteOf(kv.second.goal) == id) StopRun(kv.second, "its place was deleted");
        }
        places.erase(it); return Ok();
    }
    if (op == "road.set" && c["id"].Num() < 0) {   // a road staked out in the game: its sticks are moved in the game
        StakedRoad* g = nullptr; for (auto& r : staked) if (r.id == (int)c["id"].Num()) g = &r;
        if (!g) return Err("no such road");
        if (c.Has("pts")) return Err("this road is staked out in the game: move its grade sticks there");
        RoadPref& p = prefs[g->key];
        if (c.Has("removed") && c["removed"].Bool() != p.removed) {   // off the board, or back on it: its sticks stay as they are
            p.removed = c["removed"].Bool();
            if (p.removed) { RoadWorksStop(g->id, "its road was deleted"); ForgetConds(g->id, g->id); }
            RoadsChanged();
        }
        if (c.Has("name")) { std::string nm, e; if (!RoadName(c["name"].Str(), g->id, nm, e)) return Err(e); p.name = nm; }
        if (c.Has("oneLane")) { int was = p.lanes; p.lanes = c["oneLane"].t == Json::NUL ? 0 : c["oneLane"].Bool() ? 1 : 2; if (p.lanes != was) RoadsChanged(); }
        Json o = Ok(); o.Set("id", g->id); return o;
    }
    if (op == "road.split" || op == "road.join") return RoadEdit(op, c);
    if (op == "road.set") {
        Road* rd = nullptr; for (auto& r : roads) if (c.Has("id") && r.id == (int)c["id"].Num()) rd = &r;
        if (!rd && c.Has("id") && (int)c["id"].Num() > 0) return Err("no such road");
        // all of it is looked at before anything changes: a refused edit leaves the road as it was
        std::vector<V2> pts;
        if (c.Has("pts")) {
            for (size_t i = 0; i < c["pts"].Size(); i++) { const Json& q = c["pts"][i]; V2 p{q[(size_t)0].Num(), q[(size_t)1].Num()}; if (std::isfinite(p.x) && std::isfinite(p.z) && (pts.empty() || Dist(pts.back(), p) > 0.5)) pts.push_back(p); }
            if (pts.size() < 2) return Err(rd ? "a road needs two points or more: to take it away, delete the road" : "a road needs two points or more");
        } else if (!rd) return Err("a new road needs its points (pts), two or more");
        std::string nm; if (c.Has("name")) { std::string e; if (!RoadName(c["name"].Str(), rd ? rd->id : 0, nm, e, c.Has("from") ? c["from"].Str().substr(0, 200) : rd ? rd->from : "")) return Err(e); }
        if (!rd) { roads.push_back(Road{nextId++, "", {}, true}); rd = &roads.back(); rd->name = FreeRoadName(); }
        if (!pts.empty()) rd->pts = pts;
        if (c.Has("oneLane")) rd->oneLane = c["oneLane"].Bool();
        if (c.Has("exact")) rd->exact = c["exact"].Bool();
        if (c.Has("from")) { rd->from = c["from"].Str().substr(0, 200); if (auto p = prefs.find(rd->from); p != prefs.end()) p->second.removed = false; }   // (a copy stands for it again)
        if (!nm.empty()) rd->name = nm;
        RoadsChanged();
        Json o = Ok(); o.Set("id", rd->id); return o;
    }
    if (op == "road.del") {
        int id = (int)c["id"].Num(); size_t n = roads.size();
        if (id < 0) { Json q = Json::Obj(); q.Set("op", "road.set"); q.Set("id", id); q.Set("removed", true); return CommandLocked(q); }   // one the board made from grade sticks: taken off the board, the sticks stay
        roads.erase(std::remove_if(roads.begin(), roads.end(), [&](const Road& r) { return r.id == id; }), roads.end());
        if (n == roads.size()) return Err("no such road");
        RoadsChanged();
        return Ok();
    }
    if (op == "job.set") {
        Job* j = c.Has("id") ? FindJob((int)c["id"].Num()) : nullptr;
        if (!j) { jobs.push_back(Job{nextId++}); j = &jobs.back(); j->name = "Job " + std::to_string(j->id); }
        const std::string loaderWas = j->loader;
        if (c.Has("name") && !c["name"].Str().empty()) j->name = c["name"].Str().substr(0, 40);
        if (c.Has("loader")) {
            std::string prevLoader = j->loader;
            std::string l = c["loader"].Str();
            if (!l.empty() && l != prevLoader) if (std::string w = DiggerCannot(l); !w.empty()) return Err(l + " cannot be a job's loader: " + w);   // (board_digger.cpp)
            if (l != prevLoader) DiggerWithdraw(*j, "another loader was chosen");
            for (auto& o : jobs) if (&o != j && o.loader == l && !l.empty()) { o.loader.clear(); o.active = false; Log(1, "%s moved from %s to %s", l.c_str(), o.name.c_str(), j->name.c_str()); }
            j->loader = l;
            if (!prevLoader.empty() && prevLoader != l) loaders[prevLoader].orderVersion++;
        }
        auto setPlace = [&](const char* k, int& slot, PlaceKind want, PlaceKind also) {
            if (!c.Has(k)) return true;
            int id = (int)c[k].Num();
            if (id == 0) { slot = 0; return true; }
            Place* p = FindPlace(id); if (!p || (p->kind != want && p->kind != also)) return false; slot = id; return true;
        };
        if (!setPlace("dig", j->dig, PlaceKind::Dig, PlaceKind::Dig)) return Err("dig must be a dig place");
        if (!setPlace("load", j->load, PlaceKind::Load, PlaceKind::Load)) return Err("load must be a load place");
        if (!setPlace("dump", j->dump, PlaceKind::Dump, PlaceKind::FillSite)) return Err("dump must be a dump place or a fill site");
        if (c.Has("buckets")) j->buckets = (int)Cl(c["buckets"].Num(), 1, 20);
        else if (c.Has("loader") && !j->loader.empty() && j->loader != loaderWas) FitBuckets(*j, loaderWas);
        if (c.Has("truckKg")) j->truckKg = Cl(c["truckKg"].Num(), 0, 200000);
        // (several load points: a truck is on whichever it was last sent to. Taken off one it is taken off them all; put on one it
        // is on already it stays where it is, and goes on hauling)
        auto mates = [&](const std::string& t) -> Job* { if (j->group) for (auto& x : jobs) if (&x != j && x.group == j->group && std::find(x.trucks.begin(), x.trucks.end(), t) != x.trucks.end()) return &x; return nullptr; };
        if (c.Has("addTruck") && mates(c["addTruck"].Str())) { Json o = Ok(); o.Set("id", j->id); return o; }
        if (c.Has("removeTruck")) if (Job* o = mates(c["removeTruck"].Str())) { o->trucks.erase(std::remove(o->trucks.begin(), o->trucks.end(), c["removeTruck"].Str()), o->trucks.end()); JobChanged(*o); }
        if (c.Has("trucks") && j->group) {   // a point's list: those that are on its mates now stay there
            j->trucks.clear();
            for (size_t i = 0; i < c["trucks"].Size() && j->trucks.size() < FLEET_MAX_TRUCKS; i++) { const std::string t = c["trucks"][i].Str(); if (!t.empty() && !mates(t) && std::find(j->trucks.begin(), j->trucks.end(), t) == j->trucks.end()) j->trucks.push_back(t); }
        } else
        if (c.Has("trucks")) { j->trucks.clear(); for (size_t i = 0; i < c["trucks"].Size() && j->trucks.size() < FLEET_MAX_TRUCKS; i++) { std::string t = c["trucks"][i].Str(); if (!t.empty() && std::find(j->trucks.begin(), j->trucks.end(), t) == j->trucks.end()) j->trucks.push_back(t); } }
        if (c.Has("addTruck")) { std::string t = c["addTruck"].Str(); if (!t.empty() && std::find(j->trucks.begin(), j->trucks.end(), t) == j->trucks.end()) { if (j->trucks.size() >= FLEET_MAX_TRUCKS) return Err("8 trucks per job at most"); j->trucks.push_back(t); } }
        if (c.Has("site")) { std::string e = SetJobSite(*j, (int)c["site"].Num()); if (!e.empty()) return Err(e); }
        if (c.Has("removeTruck")) { std::string t = c["removeTruck"].Str(); j->trucks.erase(std::remove(j->trucks.begin(), j->trucks.end(), t), j->trucks.end()); }
        if (std::string e = ManualJobRead(*j, c); !e.empty()) return Err(e);
        if (c.Has("group")) {   // {group: another job's id}: one more load point for that job's dump, sharing its trucks; 0: on its own again
            const int g = (int)c["group"].Num(); Job* o = g ? FindJob(g) : nullptr;
            if (g && (!o || o == j)) return Err("no such job to share trucks with");
            if (!o) j->group = 0; else { if (!o->group) o->group = o->id; j->group = o->group; if (o->dump && !c.Has("dump")) j->dump = o->dump; }
            GroupsTidy();
        }
        if (j->group && (c.Has("dump") || c.Has("group"))) for (auto& x : jobs) if (x.group == j->group && &x != j && x.dump != j->dump && j->dump) { x.dump = j->dump; FillForJob(x); JobChanged(x); }   // one dump for all its load points
        if (c.Has("dump") || c.Has("load") || c.Has("group")) FillForJob(*j);
        JobChanged(*j);
        Json o = Ok(); o.Set("id", j->id); return o;
    }
    if (op == "job.del") {
        int id = (int)c["id"].Num(); Job* j = FindJob(id); if (!j) return Err("no such job");
        DiggerWithdraw(*j, "its job was deleted");
        if (j->route.Any()) RoadsChanged();   // (its drawn route leaves the net)
        if (j->group) {   // one of several load points: its trucks go on at another
            Job* to = nullptr; for (auto& x : jobs) if (&x != j && x.group == j->group && (!to || (x.active && !to->active))) to = &x;
            if (to) { for (auto& t : j->trucks) if (to->trucks.size() < FLEET_MAX_TRUCKS) { to->trucks.push_back(t); if (auto it = runs.find(t); it != runs.end()) { it->second.job = to->id; if (it->second.st == Run::ToLoad || it->second.st == Run::Loading) StopRun(it->second, ""); } } j->trucks.clear(); if (!to->loader.empty()) loaders[to->loader].orderVersion++; }
        }
        j->trucks.clear(); j->active = false; JobChanged(*j);
        jobs.erase(std::remove_if(jobs.begin(), jobs.end(), [&](const Job& x) { return x.id == id; }), jobs.end()); GroupsTidy();
        return Ok();
    }
    if (op == "job.start" || op == "job.stop" || op == "job.pause" || op == "job.resume" || op == "job.drain") {
        Job* j = FindJob((int)c["id"].Num()); if (!j) return Err("no such job");
        if (op == "job.start") {
            if (!host) return Err("only the host's game can start jobs");
            if (!j->load || !j->dump) return Err("set a load place and a dump place first");
            if (j->trucks.empty() && j->loader.empty()) return Err("add a truck or a loader first");
            if (!j->loader.empty() && !j->dig) return Err("set the loader's dig place first");
            if (std::string w = DiggerCannot(j->loader); !w.empty()) return Err(j->loader + " cannot be a job's loader: " + w);   // (board_digger.cpp)
            if (const Place* d = FindPlace(j->dig); d && !j->loader.empty()) if (std::string w = DiggerDigOff(j->loader, d->p); !w.empty()) return Err(w);
            if (const Place* f = FindPlace(j->dump); f && f->kind == PlaceKind::FillSite && !FillFull(*f).empty()) return Err(FillFull(*f) + ": mark more area, set a higher target or start it over");
            if (const DigSite* s = j->site ? FindSite(j->site) : nullptr) if (s->cur >= (int)s->cells.size()) return Err(s->name + " is dug out: press Start over on it, or take it off the job");
            if (!j->active && IsDigger(j->loader) && !DiggerNotReady(j->loader).empty()) {   // an excavator not set up: its setup first, then the job starts (DiggerTick)
                if (std::string w = DiggerAsk(j->loader); !w.empty()) return Err(w);
                j->startAfterSetup = true; Log(1, "%s starts once %s is set up (about a minute: get out of it and stand 15 m clear)", j->name.c_str(), j->loader.c_str());
                Json o = Ok(); o.Set("settingUp", true); return o;
            }
            bool fresh = !j->active;
            if (fresh) { j->activeS = 0; KpiReset(*j); }
            for (const auto& tn : j->trucks) {
                auto it = runs.find(tn);
                if (it != runs.end()) {
                    if (fresh) { it->second.tDriving = it->second.tWaitLoad = it->second.tWaitDump = it->second.tWaitLane = it->second.tBlocked = 0; it->second.kpiN = 0; std::fill(it->second.kpiPh, it->second.kpiPh + 6, 0.0); std::fill(it->second.kpiWhy, it->second.kpiWhy + 8, 0.0); }
                    if (it->second.st == Run::Parked || (j->draining && it->second.st == Run::ToPark)) StopRun(it->second, "job started");
                }
            }
            j->active = true; j->paused = false; j->draining = false; Log(1, "%s started", j->name.c_str());
        } else if (op == "job.stop") { DiggerWithdraw(*j, "the job was stopped"); j->active = false; j->paused = false; j->draining = false; Log(1, "%s stopped", j->name.c_str()); }
        else if (op == "job.pause") { if (j->active) { j->paused = true; Log(1, "%s paused", j->name.c_str()); } }
        else if (op == "job.drain") {
            if (!host) return Err("only the host's game can finish jobs");
            if (!j->active) return Err("job is not running");
            j->draining = true; j->paused = false;
            Log(1, "%s: finishing current loads and parking", j->name.c_str());
            for (const auto& tn : j->trucks) {
                auto it = runs.find(tn); const MachineView* m = Mach(tn);
                if (it == runs.end()) continue;
                TruckRun& r = it->second;
                if (r.st == Run::ToDump || r.st == Run::Tipping || r.st == Run::Lowering || r.st == Run::ToPark || r.st == Run::Parked) continue;
                if (r.st == Run::Blocked && (r.loaded || r.resume == Run::ToDump || r.resume == Run::ToPark)) continue;
                if (r.st == Run::Idle && r.loaded) continue;   // let StepTruck send it to dump
                if (r.st == Run::Loading && (r.loaded || r.bucketsIn > 0)) { r.sendNow = true; continue; }
                int pk = m ? NearestPark(m->o.p) : 0;
                if (pk && m) StartLeg(r, *m, Run::ToPark, pk, "finishing up, to park at");
                else if (r.st == Run::ToLoad && m && !r.path.pts.empty()) {
                    bool inOneLane = false;
                    for (auto& sp : r.path.spans) if (r.s > sp.s0 - 2 && r.s < sp.s1 + 11) inOneLane = true;
                    if (inOneLane) continue;   // let StepTruck exit the one-lane section before stopping
                    StopRun(r, "finished for the shift");
                } else StopRun(r, "finished for the shift");
            }
        }
        else { if (std::string w = DiggerNotReady(j->loader); !w.empty() && j->paused) return Err(w + " (Stop the job, then Start it: that sets it up first)");
               j->paused = false; Log(1, "%s goes on", j->name.c_str()); }
        if (!j->loader.empty()) loaders[j->loader].orderVersion++;
        return Ok();
    }
    if (op == "dig.here") {   // the one-click way: this loader digs here; makes the job and a load place when missing
        std::string l = c["loader"].Str(); V2 p;
        if (l.empty() || !readV(c, p)) return Err("loader, x and z are needed");
        if (std::string w = DiggerCannot(l); !w.empty()) return Err(l + " cannot be a job's loader: " + w);   // (board_digger.cpp)
        double h = c["h"].Num() * DEG;
        if (IsDigger(l)) DiggerSnapDig(l, p);   // an excavator digs only so far out from it (board_digger.cpp)
        Job* j = JobOfLoader(l);
        if (!j) { jobs.push_back(Job{nextId++}); j = &jobs.back(); j->loader = l; j->name = "Job " + std::to_string(j->id); Log(0, "%s: new job %s", l.c_str(), j->name.c_str()); FitBuckets(*j, ""); }
        if (j->site) { Log(1, "%s: digs at one place now, no longer through its ore site", j->name.c_str()); j->site = 0; }   // (board_site.cpp)
        Place* dig = FindPlace(j->dig);
        if (!dig) { places.push_back(Place{nextId++, PlaceKind::Dig, nameFree(PlaceKind::Dig), p, h}); dig = &places.back(); j->dig = dig->id; }
        else { dig->p = p; dig->h = h; }
        if (c.Has("grade")) { dig->hasGrade = c["grade"].t == Json::NUM; dig->grade = c["grade"].Num(); }
        int digId = dig->id;
        if (!FindPlace(j->load)) {
            // the truck stands across the dig line 15 m back, its body over the line: the loader backs out, turns, tips
            Place lp{nextId++, PlaceKind::Load, nameFree(PlaceKind::Load), p - Dir(h) * (17 + LoadBack(l)) + Left(h) * 4.8, Wrap(h + PI / 2)};
            if (IsDigger(l)) { V2 o = lp.p; double oh = lp.h; DiggerLoadSpot(l, p, lp); PlacePathsMoved(lp, o, oh); }   // an excavator: beside it, within its reach
            else if (ground) { Spot s = PlanLoad(*ground, net.get(), p, h, LoadBack(l)); V2 o = lp.p; double oh = lp.h; lp.p = s.p; lp.h = s.h; PlacePathsMoved(lp, o, oh); if (s.level) Log(1, "%s: %s", lp.name.c_str(), s.notes[0].c_str()); }   // on the side with the better ground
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
        if (!m->o.drivable) return Err(m->o.whyNot.empty() ? "the board cannot drive this machine" : m->o.whyNot);
        if (Job* lj = JobOfLoader(n)) if (lj->active) { lj->active = false; loaders[n].orderVersion++; Log(1, "%s stopped: its loader was sent to %s", lj->name.c_str(), p->name.c_str()); }
        for (auto& j : jobs) j.trucks.erase(std::remove(j.trucks.begin(), j.trucks.end(), n), j.trucks.end());
        WorksRelease(n, "sent to park"); auto gr = grades.find(n); if (gr != grades.end()) gr->second.releaseOnce = false;
        TruckRun& r = runs[n]; r.name = n; StopRun(r, ""); r.job = 0; r.releaseOnce = false;
        StartLeg(r, *m, Run::ToPark, p->id, "to park at");
        return Ok();
    }
    if (op == "machine.goto") {   // any machine the board can drive, to any point or place
        std::string n = c["name"].Str(); const MachineView* m = Mach(n); if (!m || now - m->seen > 1) return Err("no such machine on the site");
        if (!host) return Err("only the host's game drives machines");
        if (!m->o.drivable) return Err(m->o.whyNot.empty() ? "the board cannot drive this kind of machine" : m->o.whyNot);
        if (n == seated && !set.driveWhileSeated) return Err("you are in it: get out first");
        const Place* pl = nullptr; Dest d;
        if (c.Has("place") && c["place"].Num() > 0) { pl = FindPlace((int)c["place"].Num()); if (!pl) return Err("no such place"); }
        else {
            if (!readV(c, d.p)) return Err("x and z are needed, or a place");
            if (ground && !ground->In(d.p, 5)) return Err("that point is off the site");
            d.hasH = c["h"].t == Json::NUM; d.h = Wrap(c["h"].Num() * DEG); d.name = c["label"].Str().substr(0, 40); if (d.name.empty()) d.name = "the point you picked";
        }
        std::string to = pl ? pl->name : d.name; int goal = pl ? pl->id : -1;
        for (auto& j : jobs) {
            size_t k = j.trucks.size(); j.trucks.erase(std::remove(j.trucks.begin(), j.trucks.end(), n), j.trucks.end());
            if (j.trucks.size() != k) { Log(1, "%s: taken off %s, sent to %s", n.c_str(), j.name.c_str(), to.c_str()); if (!j.loader.empty()) loaders[j.loader].orderVersion++; }
            if (j.loader == n && j.active) { j.active = false; loaders[n].orderVersion++; Log(1, "%s stopped: its loader was sent to %s", j.name.c_str(), to.c_str()); }
        }
        auto t = tests.find(n); if (t != tests.end()) t->second.until = 0;
        if (Regrade* g = RegradeOf(n)) StopRegrade(*g, "its dozer was sent somewhere else");
        bool full = runs.count(n) && runs[n].loaded;
        WorksRelease(n, "sent elsewhere"); auto gr = grades.find(n); if (gr != grades.end()) gr->second.releaseOnce = false;
        TruckRun& r = runs[n]; r.name = n; StopRun(r, ""); r.job = 0; r.releaseOnce = false; r.loaded = full; r.dest = d;
        StartLeg(r, *m, Run::ToPark, goal, "sent to");
        return Ok();
    }
    if (op == "machine.stop") {
        std::string n = c["name"].Str();
        auto it = runs.find(n);
        if (it != runs.end()) { for (auto& j : jobs) j.trucks.erase(std::remove(j.trucks.begin(), j.trucks.end(), n), j.trucks.end()); StopRun(it->second, "stopped from the board"); it->second.job = 0; }
        if (Job* j = JobOfLoader(n)) { j->active = false; loaders[n].orderVersion++; }
        auto t = tests.find(n); if (t != tests.end()) t->second.until = 0;
        WorksRelease(n, "stopped from the board");
        if (Regrade* g = RegradeOf(n)) StopRegrade(*g, "stopped from the board");
        Log(1, "%s: stopped", n.c_str());
        return Ok();
    }
    if (op == "stuck.clear") { for (auto& kv : runs) kv.second.stuckSpots.clear(); return Ok(); }   // (the board-wide bad ground is gone; a page that still asks clears what trucks keep for their trip)
    if (op == "person.ignore") {   // the trucks pass by a person who has not moved at all for a long time, for 2 minutes ("on": false: no longer)
        std::string n = c["name"].Str(); const MachineView* m = Mach(n);
        if (!c["on"].Bool(true)) { if (ignored.erase(n)) Log(1, "%s: the trucks keep away from it again", n.c_str()); return Ok(); }
        if (!host) return Err("only the host's game drives machines");
        if (!m || now - m->seen > 1 || m->o.kind != Kind::Person) return Err("no such person on the site");
        if (StillFor(*m) < STALE_AFTER) return Err("only someone who has not moved at all for a minute or more: this one has moved, so they are there");
        ignored[n] = Ignore{now + IGNORE_FOR, m->o.p};
        Log(1, "%s: the trucks pass it by for 2 minutes (it has not moved for %.0f min); if it moves at all, they keep away again", n.c_str(), std::floor(StillFor(*m) / 60));
        return Ok();
    }
    if (op == "stopall") {
        for (auto& j : jobs) DiggerWithdraw(j, "STOP was pressed");
        for (auto& kv : diggerCals) if (kv.second.s.state == FLEET_DIGGER_ASKED || kv.second.s.state == FLEET_DIGGER_RUNNING) { kv.second.s.state = FLEET_DIGGER_NONE; snprintf(kv.second.s.note, sizeof kv.second.s.note, "not set up (STOP was pressed)"); Log(1, "%s: excavator setup stopped", kv.first.c_str()); }
        for (auto& j : jobs) { j.active = false; j.paused = false; j.draining = false; if (!j.loader.empty()) loaders[j.loader].orderVersion++; }
        for (auto& kv : runs) if (kv.second.st != Run::Idle) StopRun(kv.second, "everything stopped");
        for (auto& kv : tests) kv.second.until = 0;
        WorksStopAll();
        for (auto& g : regrades) if (g.active) StopRegrade(g, "everything stopped");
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
        roads.push_back(Road{nextId++, FreeRoadName(), pts, m.recOneLane});
        RoadsChanged();
        Log(0, "%s: road recorded (%d points)", it->first.c_str(), (int)pts.size());
        Json o = Ok(); o.Set("id", roads.back().id); return o;
    }
    if (op == "settings.set") { ReadSettings(c["settings"]); return Ok(); }
    if (op.rfind("regrade.", 0) == 0) { Json out; if (RegradeCommand(op, c, out)) return out; }
    if (op == "lab.watch") { labWatch = c["name"].Str(); return Ok(); }
    if (op == "lab.bladeok") {   // the controls lab: the dozer's blade went up and down as the board asked: regrading may use it
        const MachineView* m = Mach(c["name"].Str()); if (!m || m->o.bladeInput < 0) return Err("this machine has no blade input set");
        set.bladeOk = c["ok"].Bool(true) ? m->o.bladeInput : -1; Log(1, set.bladeOk >= 0 ? "dozer blade input +%02X checked in the controls lab: regrading may use it" : "dozer blade input no longer counted as checked", m->o.bladeInput);
        return Ok();
    }
    if (op == "machine.test") { std::string e = StartTest(c["name"].Str(), c["what"].Str()); return e.empty() ? Ok() : Err(e); }
    if (op == "plan.clear" || op == "plan.load") {
        for (auto& j : jobs) { j.active = false; j.paused = false; if (!j.loader.empty()) loaders[j.loader].orderVersion++; }
        for (auto& kv : runs) { StopRun(kv.second, "plan replaced"); kv.second.job = 0; }
        for (auto& kv : tests) kv.second.until = 0;
        for (auto& g : regrades) if (g.active) StopRegrade(g, "plan replaced");
        std::vector<Place> np; std::vector<Road> nr; std::vector<Job> nj; int nid = 1;
        if (op == "plan.load") {
            const Json& p = c["plan"];
            for (size_t i = 0; i < p["places"].Size(); i++) {
                const Json& q = p["places"][i]; Place x; if (!PlaceKindFrom(q["kind"].Str(), x.kind)) continue;
                x.id = (int)q["id"].Num(); if (x.id <= 0) continue;
                x.name = q["name"].Str().substr(0, 40);
                double px = q["x"].Num(), pz = q["z"].Num(), ph = q["h"].Num();
                if (!std::isfinite(px) || !std::isfinite(pz) || !std::isfinite(ph)) continue;
                x.p = {px, pz}; x.h = Wrap(ph * DEG);
                double gr = q["grade"].Num();
                x.hasGrade = q["grade"].t == Json::NUM && std::isfinite(gr); x.grade = x.hasGrade ? gr : 0;
                x.onGrade = q["onGrade"].Bool(); x.gradeGroup = q["gradeGroup"].t == Json::NUM ? (int)Cl(q["gradeGroup"].Num(), -1.0, 7.0) : -1; if (double sl = q["gradeSlope"].Num(); std::isfinite(sl)) x.gradeSlope = Cl(sl, -12.0, 12.0);
                if (x.kind == PlaceKind::FillSite) FillFromJ(x, q);
                ReadPlacePaths(x, q); WaitFromJ(x, q);
                np.push_back(x); nid = std::max(nid, x.id + 1);
            }
            for (size_t i = 0; i < p["roads"].Size(); i++) {
                const Json& q = p["roads"][i]; Road x; x.id = (int)q["id"].Num(); if (x.id <= 0) continue;
                x.name = q["name"].Str().substr(0, 40); x.oneLane = q["oneLane"].Bool(true); x.exact = q["exact"].Bool(); x.from = q["from"].Str().substr(0, 200);
                for (size_t k = 0; k < q["pts"].Size(); k++) {
                    double px = q["pts"][k][(size_t)0].Num(), pz = q["pts"][k][(size_t)1].Num();
                    if (std::isfinite(px) && std::isfinite(pz)) x.pts.push_back({px, pz});
                }
                if (x.pts.size() >= 2) { nr.push_back(x); nid = std::max(nid, x.id + 1); }
            }
            auto hasPlace = [&](int id, PlaceKind k) { for (auto& pl : np) if (pl.id == id && pl.kind == k) return true; return false; };
            for (size_t i = 0; i < p["jobs"].Size(); i++) {
                const Json& q = p["jobs"][i]; Job x; x.id = (int)q["id"].Num(); if (x.id <= 0) continue;
                x.name = q["name"].Str().substr(0, 40); x.loader = q["loader"].Str();
                int digId = (int)q["dig"].Num(), loadId = (int)q["load"].Num(), dumpId = (int)q["dump"].Num();
                x.dig = hasPlace(digId, PlaceKind::Dig) ? digId : 0;
                x.load = hasPlace(loadId, PlaceKind::Load) ? loadId : 0;
                x.dump = hasPlace(dumpId, PlaceKind::Dump) || hasPlace(dumpId, PlaceKind::FillSite) ? dumpId : 0;
                x.buckets = (int)Cl(q["buckets"].Num(2), 1, 20);
                double tkg = q["truckKg"].Num(); x.truckKg = std::isfinite(tkg) ? Cl(tkg, 0, 200000) : 0;
                for (size_t k = 0; k < q["trucks"].Size() && x.trucks.size() < FLEET_MAX_TRUCKS; k++) {
                    std::string t = q["trucks"][k].Str();
                    if (!t.empty() && std::find(x.trucks.begin(), x.trucks.end(), t) == x.trucks.end()) x.trucks.push_back(t);
                }
                x.site = (int)q["site"].Num(); x.group = std::max(0, (int)q["group"].Num()); ManualJobFrom(x, q);
                nj.push_back(x); nid = std::max(nid, x.id + 1);
            }
            nid = std::max(nid, (int)p["nextId"].Num(1));
            ReadSettings(p["settings"]);
        }
        places = np; roads = nr; jobs = nj; nextId = nid; graphDirty = true; goalLock.clear(); GroupsTidy();
        SitesFromPlan(op == "plan.load" ? c["plan"] : Json()); for (auto& j : jobs) if (j.site && !FindSite(j.site)) j.site = 0;
        ManualFromPlan(op == "plan.load" ? c["plan"] : Json());
        DiggersFromPlan(op == "plan.load" ? c["plan"] : Json());
        KeepOutsFromPlan(op == "plan.load" ? c["plan"] : Json());
        // keep runs with releaseOnce pending so the next Tick() still writes brake+park before erasing them
        for (auto it = runs.begin(); it != runs.end();) if (!it->second.releaseOnce) it = runs.erase(it); else ++it;
        regrades.clear();
        if (op == "plan.load") for (size_t i = 0; i < c["plan"]["regrades"].Size(); i++) { Regrade g; ReadRegrade(g, c["plan"]["regrades"][i]); g.id = (int)c["plan"]["regrades"][i]["id"].Num(); if (g.id > 0) { regrades.push_back(g); nextId = std::max(nextId, g.id + 1); } }
        for (auto& kv : prefs) { kv.second.name.clear(); kv.second.lanes = 0; kv.second.removed = false; }
        if (op == "plan.load") for (size_t i = 0; i < c["plan"]["stakedRoads"].Size(); i++) {
            const Json& q = c["plan"]["stakedRoads"][i]; std::string key = q["key"].Str(); if (key.empty()) continue;
            RoadPref& p = prefs[key]; p.name = q["name"].Str().substr(0, 40); p.lanes = (int)Cl(q["lanes"].Num(), 0, 2); p.removed = q["removed"].Bool(); if (p.id) continue;
            int id = (int)q["id"].Num(); for (auto& kv : prefs) if (kv.second.id == id) id = 0;   // its old number, if that is free
            p.id = id < 0 && id > -100000 ? id : -(lastStaked + 1); lastStaked = std::max(lastStaked, -p.id);
        }
        for (auto& j : jobs) JobChanged(j);
        WorksLoad(op == "plan.load" ? c["plan"] : Json::Obj());
        Log(1, op == "plan.load" ? "plan loaded: %d places, %d roads, %d jobs" : "plan cleared", (int)places.size(), (int)roads.size(), (int)jobs.size());
        return Ok();
    }
    return Err("unknown op '" + op + "'");
}

}  // namespace fb
