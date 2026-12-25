// Fleet Board tests: the JSON code, routing and one-lane rules, and whole haul cycles in the simulator.
#include "sim.h"
#include "../src/nav.h"
#include "../src/team.h"
#include "../src/roadcond.h"
#include "../src/manual.h"
#include "../src/rolllog.h"
#include "../src/mod_load.h"
#include <chrono>
#include <deque>
#include <cstdio>
#include <cstring>
#include <functional>
#include <algorithm>
#include <ctime>

using namespace fb;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("  FAIL %s:%d: %s  ", __FILE__, __LINE__, #c); printf(__VA_ARGS__); printf("\n"); } } while (0)

static Json Cmd(Board& b, const char* j) { Json c; Json::Parse(j, c); return b.Command(c); }

static void TestJson() {
    printf("json\n");
    Json j; std::string e;
    const char* text = R"({"a":[1,2.5,-3e2,true,null,"x\"yé😀"],"b":{}})";
    CHECK(Json::Parse(text, j, &e), "%s", e.c_str());
    CHECK(j["a"][2].Num() == -300, "num");
    CHECK(j["a"][(size_t)5].Str() == "x\"y\xc3\xa9\xf0\x9f\x98\x80", "unicode %s", j["a"][(size_t)5].Str().c_str());
    std::string back = R"({"a":[1,2.5,-300,true,null,"x\"y)" "\xc3\xa9\xf0\x9f\x98\x80" R"("],"b":{}})";
    CHECK(j.Dump() == back, "round trip %s", j.Dump().c_str());
    CHECK(!Json::Parse("{\"a\":1,}", j, &e), "trailing comma refused");
    CHECK(!Json::Parse("[1 2]", j, &e), "missing comma refused");
    CHECK(!Json::Parse(std::string(200, '['), j, &e), "deep nesting refused");
    CHECK(Json(0.1 + 0.2).Dump() == "0.3", "short numbers %s", Json(0.1 + 0.2).Dump().c_str());
    CHECK(j["missing"]["deeper"].Num(7) == 7, "missing keys read as defaults");
    CHECK(!Json::Parse("nan", j, &e), "nan refused");
    CHECK(!Json::Parse("inf", j, &e), "inf refused");
    CHECK(!Json::Parse("0x10", j, &e), "hex refused");
    CHECK(!Json::Parse("+5", j, &e), "leading plus refused");
    CHECK(!Json::Parse("\"\\uD800\\u0041\"", j, &e), "invalid surrogate pair refused");
    CHECK(Json::Parse("1.234567890123456789012345678901234567890123456789", j, &e) && std::fabs(j.Num() - 1.2345678901234567) < 1e-12, "long decimal parsed");
    CHECK(Json(1e20).Dump().find("1e") != std::string::npos, "large number formatted cleanly (%s)", Json(1e20).Dump().c_str());
    CHECK(Json(-0.00001).Dump() == "0", "tiny negative rounds to 0 not -0 (%s)", Json(-0.00001).Dump().c_str());
}

static void TestCommands() {
    printf("commands\n");
    Board b;
    CHECK(!Cmd(b, R"({"op":"place.set","kind":"nope","x":1,"z":2})")["ok"].Bool(), "bad kind");
    CHECK(!Cmd(b, R"({"op":"job.start","id":99})")["ok"].Bool(), "no job");
    Json r = Cmd(b, R"({"op":"dig.here","loader":"large_loader_2","x":10,"z":20,"h":90,"grade":-30.5})");
    CHECK(r["ok"].Bool(), "%s", r.Dump().c_str());
    int job = (int)r["job"].Num();
    FleetLoaderOrder o;
    CHECK(b.LoaderOrder("large_loader_2", &o) == 1, "order");
    CHECK(std::fabs(o.dig_x - 10) < 1e-9 && std::fabs(o.dig_heading - PI / 2) < 1e-9 && o.has_grade && o.grade_y == -30.5, "dig order");
    CHECK(!o.active, "not active before start");
    // the load place made for it: across the dig line, 15 m back, its body over the line
    V2 load{o.load_x, o.load_z}; V2 bed = load - Dir(o.load_heading) * 4.8;
    CHECK(Dist(bed, V2{10, 20} - Dir(PI / 2) * 17) < 1e-6, "load place body on the dig line (%.2f,%.2f)", bed.x, bed.z);
    char buf[200];
    snprintf(buf, sizeof buf, R"({"op":"job.start","id":%d})", job);
    CHECK(!Cmd(b, buf)["ok"].Bool(), "cannot start without a dump");
    int dump = (int)Cmd(b, R"({"op":"place.set","kind":"dump","x":-100,"z":0,"h":0})")["id"].Num();
    snprintf(buf, sizeof buf, R"({"op":"job.set","id":%d,"dump":%d,"addTruck":"hauler_2"})", job, dump);
    CHECK(Cmd(b, buf)["ok"].Bool(), "set dump");
    snprintf(buf, sizeof buf, R"({"op":"job.set","id":%d,"dump":%d})", job, job);
    CHECK(!Cmd(b, buf)["ok"].Bool(), "a job is not a dump place");
    snprintf(buf, sizeof buf, R"({"op":"job.start","id":%d})", job);
    CHECK(Cmd(b, buf)["ok"].Bool(), "start");
    CHECK(b.LoaderOrder("large_loader_2", &o) && o.active && o.truck_count == 1 && !strcmp(o.trucks[0].name, "hauler_2"), "order has the truck");
    // a truck is in one job only
    Json r2 = Cmd(b, R"({"op":"job.set","name":"Other","addTruck":"hauler_2"})");
    CHECK(r2["ok"].Bool(), "second job");
    CHECK(b.LoaderOrder("large_loader_2", &o) && o.truck_count == 0, "truck moved to the other job");
    // the plan survives a save and load
    std::string plan = b.PlanJson();
    Board b2; std::string err;
    CHECK(b2.LoadPlan(plan, &err), "%s", err.c_str());
    CHECK(b2.PlanJson() == plan, "plan round trip");
    CHECK(!b2.LoadPlan("{\"x\":1}", &err), "not a plan");
    CHECK(Cmd(b, R"({"op":"stopall"})")["ok"].Bool(), "stop all");
    CHECK(b.LoaderOrder("large_loader_2", &o) && !o.active, "stopped");
    CHECK(!Cmd(b, R"({"op":"road.set","pts":[[0,0]]})")["ok"].Bool(), "one-point road refused");
    CHECK(!Cmd(b, R"({"op":"frobnicate"})")["ok"].Bool(), "unknown op");
}

// ---- the load place's in and out (FLEET_ONLY=pits, two, valley, pitexit, loadexit): how long a truck takes from 40 m off the
// load place (once the place is its turn) to "ready for loading", and from "is full, sent on" to 40 m away from where it was
// loaded; and how its way out began (forwards, backing out first, a turn in several goes: the most goes, and how often it was
// planned again on the way out). Summed over a test and printed with its name
struct LoadClock {
    struct T { Run st = Run::Idle; std::deque<std::pair<double, V2>> hist; double holdSince = -1, outT = -1; V2 stand; int goes = 0, again = 0; bool back = false; int planId = 0; };
    std::map<std::string, T> m; std::vector<double> in, out; int fwd = 0, backOut = 0, turns = 0, goesMax = 0, goesSum = 0, agains = 0;
    void Tick(sim::World& w) {
        for (auto& kv : w.board.Runs()) {
            const TruckRun& r = kv.second; const sim::SimM* x = w.Find(kv.first); if (!x) continue; T& t = m[kv.first];
            if (r.st == Run::ToLoad) {
                if (t.hist.empty() || w.t - t.hist.back().first > 0.25) t.hist.push_back({w.t, x->p});
                if (t.hist.size() > 4000) t.hist.pop_front();
                if (r.holdsGoal && t.holdSince < 0) t.holdSince = w.t;
            }
            if (r.st == Run::Loading && t.st == Run::ToLoad) {   // arrived
                double far = -1; for (auto it = t.hist.rbegin(); it != t.hist.rend(); ++it) if (Dist(it->second, x->p) >= 40) { far = it->first; break; }
                if (far >= 0) in.push_back(w.t - std::max(far, t.holdSince >= 0 ? t.holdSince : far));
                t.stand = x->p;
            }
            if (r.st != Run::ToLoad) { t.hist.clear(); t.holdSince = -1; }
            if (t.st == Run::Loading && r.st == Run::ToDump) { t.outT = w.t; t.goes = 0; t.again = 0; t.back = false; t.planId = -1; }
            if (t.outT >= 0) {
                if (r.st != Run::ToDump) t.outT = -1;
                else if (Dist(x->p, t.stand) >= 40) {
                    out.push_back(w.t - t.outT); t.outT = -1;
                    if (t.goes > 1) turns++, goesSum += t.goes; else if (t.back) backOut++; else fwd++;
                    goesMax = std::max(goesMax, t.goes); agains += t.again;
                } else if (!r.planning && !r.ask && !r.path.pts.empty() && r.planId != t.planId) {
                    if (t.planId >= 0) t.again++;
                    t.planId = r.planId; t.goes = std::max(t.goes, r.path.turn.empty() ? 1 : (int)r.path.turn.size() + 1); t.back = t.back || r.path.back > 0;
                }
            }
            t.st = r.st;
        }
    }
    static double Med(std::vector<double> v) { if (v.empty()) return 0; std::sort(v.begin(), v.end()); return v[v.size() / 2]; }
    static double Mean(const std::vector<double>& v) { double s = 0; for (double x : v) s += x; return v.empty() ? 0 : s / v.size(); }
    static double Max(const std::vector<double>& v) { double s = 0; for (double x : v) s = std::max(s, x); return s; }
    void Print(const std::string& name) const {
        printf("    loadclock %s: in %zu, median %.1f s, mean %.1f, worst %.1f | out %zu, median %.1f s, mean %.1f, worst %.1f | out forwards %d, backing out %d, turns in goes %d (mean %.1f goes, most %d), planned again %d\n",
               name.c_str(), in.size(), Med(in), Mean(in), Max(in), out.size(), Med(out), Mean(out), Max(out), fwd, backOut, turns, turns ? (double)goesSum / turns : 0.0, goesMax, agains);
    }
    void Watch(sim::World& w) { m.clear(); w.onStep = [this](sim::World& ww) { Tick(ww); }; }
};

// whole cycles: run the quarry for `minutes`, check every tick
struct RunResult { int loads = 0; double minClear = 1e9; std::string closest; int laneConflicts = 0; int blocked = 0; };
static std::shared_ptr<NavGrid> Land(int n, std::function<double(double, double)> y, std::function<double(double, double)> water = nullptr);
static RunResult RunQuarry(int trucks, double minutes, double slip, std::function<void(sim::World&)> each = nullptr, bool ground = false, std::function<void(sim::World&)> end = nullptr) {
    sim::World w; w.slip = slip; w.Quarry(trucks);
    if (ground) { w.board.PlanOnOwnThread(false); NavData d; d.grid = Land(700, [](double, double) { return 0.0; }); w.board.SetNav(d); }
    RunResult res;
    // the one-lane cut: (-80,-40) .. (-200,-110). A truck is "in" it within 3.5 m of its line and 8 m from its ends.
    std::vector<V2> cut{{-80, -40}, {-120, -80}, {-160, -100}, {-200, -110}};
    auto inCut = [&](V2 p, double h, int& dir) {
        for (size_t i = 0; i + 1 < cut.size(); i++) {
            V2 a = cut[i], bb = cut[i + 1]; double t = SegT(a, bb, p); V2 q = a + (bb - a) * t;
            if (Dist(p, q) > 3.5) continue;
            if (Dist(p, cut.front()) < 8 || Dist(p, cut.back()) < 8) return false;
            dir = Dot(Dir(h), bb - a) > 0 ? 1 : -1; return true;
        }
        return false;
    };
    int ticks = (int)(minutes * 60 * 60);
    std::set<std::string> blockedSeen;
    for (int k = 0; k < ticks; k++) {
        w.Step(1.0 / 60);
        if (each) each(w);
        if (k % 6) continue;
        std::string who; double c = w.MinClearance(&who);
        if (c < res.minClear) { res.minClear = c; res.closest = who; }
        int fwd = 0, back = 0;
        for (auto& x : w.m) if (x.kind == Kind::Hauler) { int d; if (std::fabs(x.v) > 0.2 && inCut(x.p, x.hf, d)) (d > 0 ? fwd : back)++; }
        if (fwd && back) res.laneConflicts++;
        for (auto& kv : w.board.Runs()) if (kv.second.st == Run::Blocked && !blockedSeen.count(kv.first)) { blockedSeen.insert(kv.first); res.blocked++; printf("    blocked: %s at %.0f s: %s\n", kv.first.c_str(), w.t, kv.second.why.c_str()); }
    }
    for (auto& kv : w.board.Runs()) res.loads += kv.second.loads;
    if (end) end(w);
if (res.loads < 3) for (auto& kv : w.board.Runs()) { auto* x = w.Find(kv.first); printf("    %s: %s, %s; at %.0f,%.0f h %.0f, s %.0f of %.0f\n", kv.first.c_str(), RunName(kv.second.st), kv.second.why.c_str(), x->p.x, x->p.z, x->hf / DEG, kv.second.s, kv.second.path.Length()); if (getenv("FLEET_DBG")) { for (auto& q : kv.second.path.pts) printf("%.0f,%.0f%s ", q.p.x, q.p.z, q.road ? q.two ? "=" : "-" : ""); printf("\n"); } }
    return res;
}

static void TestHaul() {
    for (int n : {1, 4}) {
        printf("haul over known ground: %d trucks, 40 minutes\n", n); RunResult g = RunQuarry(n, 40, 0.88, nullptr, true);
        printf("    %d loads, closest %.2f m (%s), %d lane conflicts\n", g.loads, g.minClear, g.closest.c_str(), g.laneConflicts);
        CHECK(g.loads >= (n == 1 ? 7 : 15), "%d loads", g.loads); CHECK(g.minClear > 0.4, "closest %.2f m (%s)", g.minClear, g.closest.c_str()); CHECK(g.laneConflicts == 0 && g.blocked == 0, "%d conflicts, %d stuck", g.laneConflicts, g.blocked);
    }
    printf("haul: one truck, 15 minutes\n");
    RunResult r = RunQuarry(1, 15, 0.88);
    printf("    %d loads, closest %.2f m (%s)\n", r.loads, r.minClear, r.closest.c_str());
    CHECK(r.loads >= 3, "one truck should do 3+ round trips of ~600 m in 15 min, did %d", r.loads);
    CHECK(r.blocked == 0, "never stuck");

    printf("haul: three trucks on a one-lane road, 40 minutes\n");
    r = RunQuarry(3, 40, 0.88);
    printf("    %d loads, closest %.2f m (%s), %d ticks with trucks both ways in the one-lane cut\n", r.loads, r.minClear, r.closest.c_str(), r.laneConflicts);
    CHECK(r.loads >= 15, "three trucks: 15+ loads in 40 min, did %d", r.loads);
    CHECK(r.minClear > 0.5, "machines never touch: closest %.2f m (%s)", r.minClear, r.closest.c_str());
    CHECK(r.laneConflicts == 0, "never both ways in the one-lane cut");
    CHECK(r.blocked == 0, "never stuck");

    for (int n : {4, 6}) {
        printf("haul: %d trucks, one loader, 40 minutes\n", n);
        r = RunQuarry(n, 40, 0.80);
        printf("    %d loads, closest %.2f m (%s), %d lane conflicts\n", r.loads, r.minClear, r.closest.c_str(), r.laneConflicts);
        CHECK(r.loads >= 28, "the loader is the limit: 28+ loads, did %d", r.loads);
        CHECK(r.minClear > 0.3, "no contact: %.2f m (%s)", r.minClear, r.closest.c_str());
        CHECK(r.laneConflicts == 0 && r.blocked == 0, "lanes and no stuck trucks");
    }
    printf("haul: more tyre slip than expected (0.70), 20 minutes\n");
    r = RunQuarry(2, 20, 0.70);
    printf("    %d loads, closest %.2f m\n", r.loads, r.minClear);
    CHECK(r.loads >= 6, "still works with slippery tyres, did %d", r.loads);
    CHECK(r.minClear > 0.5, "no contact (%.2f, %s)", r.minClear, r.closest.c_str());
}

static void TestPersonAndSeat() {
    printf("safety: a person on the road, the player in a truck, stop all\n");
    sim::World w; w.Quarry(1);
    // put a person in the lane of the loop road the truck takes westwards, and keep them there for a minute
    bool stoppedForPerson = false; double minGap = 1e9;
    for (int k = 0; k < 60 * 90; k++) {
        if (k < 60 * 60) { auto* p = w.Find("walker_2"); p->p = {-10, -49.6}; p->walkTo = p->p; p->pause = 10; }
        w.Step(1.0 / 60);
        auto* tr = w.Find("hauler_2"); auto* p = w.Find("walker_2");
        if (k < 60 * 60) minGap = std::min(minGap, Dist(tr->p, p->p));
        if (Dist(tr->p, p->p) < 25 && std::fabs(tr->v) < 0.05) stoppedForPerson = true;
    }
    printf("    the truck came within %.1f m of the person\n", minGap);
    CHECK(minGap > 8, "kept its distance from the person: %.1f m", minGap);
    (void)stoppedForPerson;
    // someone walks up to the cab of a truck that is driving: it stops and does not move while they stand there
    {
        sim::World w2; w2.Quarry(1);
        for (int k = 0; k < 60 * 20; k++) w2.Step(1.0 / 60);   // under way
        auto* tr = w2.Find("hauler_2"); V2 start{0, 0}; double moved = 0;
        for (int k = 0; k < 60 * 15; k++) {
            auto* p = w2.Find("walker_2");
            V2 cab = tr->p + Left(tr->hf) * 2.0;   // beside the cab door
            p->p = cab; p->walkTo = cab; p->pause = 10;
            w2.Step(1.0 / 60);
            if (k == 60 * 4) start = tr->p;            // after it has had time to stop
            if (k > 60 * 4) moved = std::max(moved, Dist(tr->p, start));
        }
        printf("    with a person at its cab it moved %.2f m\n", moved);
        CHECK(moved < 0.3, "holds still while a person stands at its cab: moved %.2f m", moved);
    }
    // the player gets in: the board lets go
    w.seated = "hauler_2";
    for (int k = 0; k < 30; k++) w.Step(1.0 / 60);
    CHECK(!w.board.Runs().at("hauler_2").controlling, "lets go of the truck the player sits in");
    w.seated = "";
    for (int k = 0; k < 30; k++) w.Step(1.0 / 60);
    CHECK(w.board.Runs().at("hauler_2").controlling, "takes it again when the player gets out");
    // stop all: brakes once, then leaves it alone
    Cmd(w.board, R"({"op":"stopall"})");
    std::vector<Controls> cs = w.board.Tick(w.Snap());
    bool braked = false; for (auto& c : cs) if (c.name == "hauler_2" && c.brake == 1 && c.park == 1 && c.drive == 0) braked = true;
    CHECK(braked, "stop all brakes the truck");
    cs = w.board.Tick(w.Snap());
    CHECK(cs.empty(), "and then writes nothing more (%d)", (int)cs.size());
    FleetLoaderOrder o; w.board.LoaderOrder("large_loader_2", &o);
    CHECK(!o.active, "the loader's order is stopped too");
}

static void TestNoRoads() {
    printf("open ground: no roads at all, dig here + one truck\n");
    sim::World w;
    w.Add("large_loader_2", {0, -8}, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_2"});
    w.Add("hauler_2", {40, -40}, 180);
    Cmd(w.board, R"({"op":"dig.here","loader":"large_loader_2","x":0,"z":0,"h":0})");
    Json r = Cmd(w.board, R"({"op":"place.set","kind":"dump","x":-60,"z":-90,"h":-90})");
    char b[200]; snprintf(b, sizeof b, R"({"op":"job.set","id":1,"dump":%d,"addTruck":"hauler_2"})", (int)r["id"].Num()); Cmd(w.board, b);
    Cmd(w.board, R"({"op":"job.start","id":1})");
    for (int k = 0; k < 60 * 60 * 8; k++) w.Step(1.0 / 60);
    int loads = w.board.Runs().at("hauler_2").loads;
    printf("    %d loads in 8 minutes\n", loads);
    CHECK(loads >= 2, "straight across: 2+ loads, did %d", loads);
}

static void TestHandLoading() {
    printf("no loader: the truck waits for Send\n");
    sim::World w;
    w.Add("hauler_2", {0, 0}, 0);
    int load = (int)Cmd(w.board, R"({"op":"place.set","kind":"load","x":0,"z":40,"h":0})")["id"].Num();
    int dump = (int)Cmd(w.board, R"({"op":"place.set","kind":"dump","x":0,"z":120,"h":0})")["id"].Num();
    char b[200]; snprintf(b, sizeof b, R"({"op":"job.set","load":%d,"dump":%d,"addTruck":"hauler_2"})", load, dump);
    int job = (int)Cmd(w.board, b)["id"].Num();
    snprintf(b, sizeof b, R"({"op":"job.start","id":%d})", job); CHECK(Cmd(w.board, b)["ok"].Bool(), "start without a loader");
    for (int k = 0; k < 60 * 40; k++) w.Step(1.0 / 60);
    CHECK(w.board.Runs().at("hauler_2").st == Run::Loading, "waits at the load place (%s)", RunName(w.board.Runs().at("hauler_2").st));
    for (int k = 0; k < 60 * 20; k++) w.Step(1.0 / 60);
    CHECK(w.board.Runs().at("hauler_2").st == Run::Loading, "still waiting without Send");
    CHECK(Cmd(w.board, R"({"op":"truck.send","name":"hauler_2"})")["ok"].Bool(), "send");
    for (int k = 0; k < 60 * 5; k++) w.Step(1.0 / 60);
    CHECK(w.board.Runs().at("hauler_2").st == Run::ToDump, "goes after Send (%s)", RunName(w.board.Runs().at("hauler_2").st));
    // arrival accuracy at the load place on the way round: measured on the next arrival
    for (int k = 0; k < 60 * 180 && w.board.Runs().at("hauler_2").st != Run::Loading; k++) w.Step(1.0 / 60);   // (180 s: an empty truck the board has never seen loaded tips as not weighed, twice)
    auto* tr = w.Find("hauler_2");
    double off = Dist(tr->p, V2{0, 40}), hd = std::fabs(Wrap(tr->hf - 0)) / DEG;
    printf("    back at the load place: %.2f m off, %.1f deg off\n", off, hd);
    CHECK(w.board.Runs().at("hauler_2").st == Run::Loading, "came back to load");
    CHECK(off < 1.5 && hd < 8, "stands where the place is: %.2f m, %.1f deg", off, hd);
}

// ---------------------------------------------------------------------------------------------------------------
// finding the way over real ground
static std::shared_ptr<NavGrid> Land(int n, std::function<double(double, double)> y, std::function<double(double, double)> water) {
    auto g = std::make_shared<NavGrid>(); g->w = g->h = n; g->step = 1; g->x0 = g->z0 = -n / 2.0;
    for (int z = 0; z < n; z++) for (int x = 0; x < n; x++) { double X = g->x0 + x, Z = g->z0 + z; g->y.push_back((float)y(X, Z)); g->water.push_back(water ? (float)water(X, Z) : 0); }
    return g;
}
static double Flat(double, double) { return 0; }
static Json StateOf(Board& b) { Json s; Json::Parse(b.State(true), s); return s; }
static Json RoadOf(Board& b, int id) { Json s = StateOf(b); for (size_t i = 0; i < s["roads"].Size(); i++) if ((int)s["roads"][i]["id"].Num() == id) return s["roads"][i]; return Json(); }
// runs until the machine is parked or blocked (or the time is up); `each` every tick
static Run Drive(sim::World& w, const std::string& n, double seconds, std::function<void()> each = nullptr) {
    for (int k = 0; k < seconds * 60; k++) { w.Step(1.0 / 60); if (each) each(); Run s = w.board.Runs().at(n).st; if (s == Run::Parked || s == Run::Blocked || s == Run::Idle) return s; }
    return w.board.Runs().at(n).st;
}

// ---- passing places (nav.cpp Bays, Hints): a one-lane road in a cutting with room on ONE side half way. Found when it is long
// enough to wait in (26 m of two lanes) and not too steep across; a long section without one gets a hint where to make one; and
// a place marked by hand is two lanes whatever the ground says
static void TestBays() {
    printf("passing places\n");
    // the road along z = 0 from x = 0 to 400, 3.2 m of level ground each side, banks beyond; the pocket: z up to 10 for `len` m about x = 200, falling `fall` across
    auto land = [](double len, double fall) {
        auto g = std::make_shared<NavGrid>(); g->w = 480; g->h = 80; g->step = 1; g->x0 = -40; g->z0 = -40;
        for (int z = 0; z < g->h; z++) for (int x = 0; x < g->w; x++) {
            double X = g->x0 + x, Z = g->z0 + z; bool pocket = std::fabs(X - 200) < len / 2 && Z > 0 && Z < 10; double d = pocket ? Z - 10 : std::fabs(Z) - 3.2;
            g->y.push_back(X < 0 || X > 400 ? 0.f : (float)(d > 0 ? Cl(d * 2, 0, 12) : pocket && Z > 3.2 ? (Z - 3.2) * fall : 0)); g->water.push_back(0);
        }
        return MakeCostGrid(*g);
    };
    std::vector<V2> pts; for (double x = 0; x <= 400; x += 20) pts.push_back({x, 0});
    auto lanes = [&](const Net& n, double& two) { two = 0; for (auto& e : n.edges) if (!e.oneLane) two += e.len; return n.nSec; };
    double two = 0;
    { auto g = land(0, 0); auto n = BuildNet({RoadIn{pts, 0}}, g.get());
      CHECK(lanes(*n, two) == 1 && two < 1, "no room anywhere: one section (%d, %.0f m of two lanes)", n->nSec, two);
      CHECK(n->hints.size() == 1 && std::fabs(n->hints[0].at.x - 200) < 60 && std::fabs(n->hints[0].a + n->hints[0].b - n->hints[0].len) < 1 && n->hints[0].len > 380, "400 m of one lane: a passing place is proposed near its middle (%zu, at %.0f)", n->hints.size(), n->hints.empty() ? 0 : n->hints[0].at.x);
      auto m = BuildNet({RoadIn{pts, 0}}, g.get(), {{200, 1}});
      CHECK(lanes(*m, two) == 2 && two > 30 && two < 45 && m->hints.empty(), "marked by hand: two sections, %.0f m of two lanes between them (%d sections, %zu hints)", two, m->nSec, m->hints.size());
      auto p = BuildNet({RoadIn{pts, 1}}, g.get(), {{200, 1}});
      CHECK(lanes(*p, two) == 2 && two > 30, "marked by hand on a road set to one lane: two sections as well (%d, %.0f m)", p->nSec, two); }
    { auto g = land(34, 0); auto n = BuildNet({RoadIn{pts, 0}}, g.get());
      CHECK(lanes(*n, two) == 2 && two >= BAY && two < 45, "a level lay-by 34 m long on one side: found (%d sections, %.0f m of two lanes)", n->nSec, two);
      bool off = false; for (auto& e : n->edges) if (!e.oneLane && std::min(n->nodes[e.a].p.z, n->nodes[e.b].p.z) > 1.5) off = true;
      CHECK(off, "the road's line moves over into it, so that the one waiting stands clear of the one going by"); }
    { auto g = land(20, 0); auto n = BuildNet({RoadIn{pts, 0}}, g.get()); CHECK(lanes(*n, two) == 1, "a lay-by 20 m long is too short to wait in: one section (%d)", n->nSec); }
    { auto g = land(34, 0.06); auto n = BuildNet({RoadIn{pts, 0}}, g.get()); CHECK(lanes(*n, two) == 2, "a lay-by falling 6%% across: found (%d sections)", n->nSec); }
    { auto g = land(34, 0.30); auto n = BuildNet({RoadIn{pts, 0}}, g.get()); CHECK(lanes(*n, two) == 1, "a lay-by falling 30%% across: not one (%d sections, %.0f m of two lanes)", n->nSec, two);
      CHECK(n->hints.size() == 1, "and a passing place is proposed (%zu)", n->hints.size()); }
}

static void TestStakedRoads() {
    printf("grade-stick roads and drawn roads are one system\n");
    sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {-100, -60}, 90);
    NavData d; d.grid = Land(300, Flat); d.roads = {{"a", "Road 1", {{-100, -50}, {-60, -50}, {-20, -50}}}, {"b", "Road 2", {{-20, -20}, {20, 0}, {100, 0}}}};
    w.board.SetNav(d); w.Step(1.0 / 60);
    Json s = StateOf(w.board);
    CHECK(s["roads"].Size() == 2 && s["roads"][(size_t)0]["id"].Num() == -1 && s["roads"][1]["id"].Num() == -2 && s["roads"][1]["src"].Str() == "game", "listed: %s", s["roads"].Dump().c_str());
    CHECK(s["links"].Size() >= 1, "the 30 m gap between them is bridged");
    CHECK(Cmd(w.board, R"({"op":"road.set","id":-2,"name":"Haul road","oneLane":false})")["ok"].Bool(), "name and lanes can be set");
    CHECK(!Cmd(w.board, R"({"op":"road.set","id":-2,"pts":[[0,0],[9,9]]})")["ok"].Bool(), "its points cannot");
    w.Step(1.0 / 60); CHECK(RoadOf(w.board, -2)["name"].Str() == "Haul road" && !RoadOf(w.board, -2)["oneLane"].Bool(true), "set: %s", RoadOf(w.board, -2).Dump().c_str());
    std::string plan = w.board.PlanJson(), err; Board b2; CHECK(b2.LoadPlan(plan, &err), "%s", err.c_str()); CHECK(b2.PlanJson() == plan, "plan round trip with staked roads");
    b2.PlanOnOwnThread(false); NavData r = d; std::swap(r.roads[0], r.roads[1]); b2.SetNav(r); CHECK(RoadOf(b2, -2)["name"].Str() == "Haul road", "the name comes back with the sticks, whatever their order");
    // drawn by hand over the sticks, and a drawn road that ends near one
    size_t edges = w.board.TheNet()->edges.size();
    CHECK(Cmd(w.board, R"({"op":"road.set","pts":[[-100,-49],[-60,-51],[-21,-50]]})")["ok"].Bool(), "draw over"); w.Step(1.0 / 60);
    CHECK(w.board.TheNet()->edges.size() <= edges + 2, "a road drawn over a staked one adds no second road (%zu -> %zu)", edges, w.board.TheNet()->edges.size());
    CHECK(Cmd(w.board, R"({"op":"road.set","pts":[[60,7],[60,80]]})")["ok"].Bool(), "draw near"); w.Step(1.0 / 60);
    CHECK(Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":60,"z":75})")["ok"].Bool(), "goto");
    Run e = Drive(w, "hauler_2", 200); auto* h = w.Find("hauler_2"); const Path& p = w.board.Runs().at("hauler_2").path; double on = 0; for (size_t i = 0; i + 1 < p.pts.size(); i++) if (p.pts[i].road) on += p.pts[i + 1].s - p.pts[i].s;
    printf("    %.0f m, %.0f%% by road\n", p.Length(), 100 * on / p.Length());
    CHECK(e == Run::Parked && Dist(h->p, {60, 75}) < 1.5, "over staked road, gap, staked road, drawn road: %s %.1f m off", RunName(e), Dist(h->p, {60, 75}));
    CHECK(on > 0.7 * p.Length(), "by road: %.0f of %.0f m", on, p.Length());
}

// a road the board made by itself from grade sticks can be deleted, and put back: the sticks stay in the game
static void TestRemoveStaked() {
    printf("a road made from grade sticks can be deleted and put back\n");
    sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {-100, -60}, 90); w.Add("compactor_2", {0, -60}, 0);
    NavData d; d.grid = Land(300, Flat); d.roads = {{"a", "Road 1", {{-100, -50}, {-60, -50}, {-20, -50}}}, {"b", "Road 2", {{-20, -20}, {20, 0}, {100, 0}}}};
    w.board.SetNav(d); w.Step(1.0 / 60);
    auto edges = [&](Board& b, int road) { int n = 0; for (auto& E : b.TheNet()->edges) if (E.road == road) n++; return n; };
    CHECK(edges(w.board, 0) > 0 && edges(w.board, 1) > 0, "both are in the net at first");
    Cmd(w.board, R"({"op":"road.set","id":-2,"name":"Haul road","oneLane":false})"); const int seq = (int)StateOf(w.board)["planSeq"].Num();
    CHECK(Cmd(w.board, R"({"op":"road.del","id":-2})")["ok"].Bool(), "deleted"); w.Step(1.0 / 60);
    CHECK(RoadOf(w.board, -2)["removed"].Bool() && !RoadOf(w.board, -1)["removed"].Bool(), "listed as deleted: %s", RoadOf(w.board, -2).Dump().c_str());
    CHECK((int)StateOf(w.board)["planSeq"].Num() != seq, "every page hears of it");
    CHECK(edges(w.board, 1) == 0 && edges(w.board, 0) > 0, "no truck route uses it, the other one stays: %d, %d", edges(w.board, 1), edges(w.board, 0));
    CHECK(!Cmd(w.board, R"({"op":"road.del","id":-9})")["ok"].Bool(), "no such road");
    Json r = Cmd(w.board, R"({"op":"road.fix","road":-2,"how":"roll"})"); CHECK(!r["ok"].Bool(), "no road work on it: %s", r.Dump().c_str());
    w.board.SetNav(d); w.Step(1.0 / 60); CHECK(edges(w.board, 1) == 0, "the sticks read again do not bring it back");
    { NavData m = d; m.roads[1].pts.push_back({140, 0}); m.roads[1].grade.clear(); w.board.SetNav(m); w.Step(1.0 / 60); CHECK(edges(w.board, 1) == 0, "nor does a stick added to it"); w.board.SetNav(d); w.Step(1.0 / 60); }
    r = Cmd(w.board, R"({"op":"road.set","pts":[[0,60],[50,60]],"name":"Haul road"})"); CHECK(RoadOf(w.board, (int)r["id"].Num())["name"].Str() == "Haul road", "its name is free");
    { char c[80]; snprintf(c, sizeof c, R"({"op":"road.del","id":%d})", (int)r["id"].Num()); Cmd(w.board, c); }
    std::string plan = w.board.PlanJson(), err; Board b2; b2.PlanOnOwnThread(false); CHECK(b2.LoadPlan(plan, &err), "%s", err.c_str()); CHECK(b2.PlanJson() == plan, "the plan file keeps it deleted");
    NavData s = d; std::swap(s.roads[0], s.roads[1]); b2.SetNav(s);
    CHECK(RoadOf(b2, -2)["removed"].Bool() && !RoadOf(b2, -1)["removed"].Bool(), "after a restart too, whatever the order of the sticks");
    CHECK(Cmd(w.board, R"({"op":"road.set","id":-2,"removed":false})")["ok"].Bool(), "put back"); w.Step(1.0 / 60);
    CHECK(edges(w.board, 1) > 0 && !RoadOf(w.board, -2)["removed"].Bool() && RoadOf(w.board, -2)["name"].Str() == "Haul road" && RoadOf(w.board, -2)["lanes"].Str() == "two", "with its name and lanes: %s", RoadOf(w.board, -2).Dump().c_str());
    // deleted with its copy, and the copy put back: the copy stands for it, and without the copy the game's road is there
    Cmd(w.board, R"({"op":"road.del","id":-1})"); r = Cmd(w.board, R"({"op":"road.set","pts":[[-100,-50],[-20,-50]],"from":"a"})"); CHECK(!RoadOf(w.board, -1)["removed"].Bool(), "a copy made of it takes the mark off");
    Cmd(w.board, R"({"op":"road.del","id":-2})"); Cmd(w.board, R"({"op":"plan.clear"})"); w.Step(1.0 / 60);
    CHECK(!RoadOf(w.board, -2)["removed"].Bool() && edges(w.board, 1) > 0, "a cleared plan has every staked road again");
}
// a truck on its way along such a road when it is deleted finds another way
static void TestRemoveStakedUnderway() {
    printf("a staked road deleted under a truck\n");
    sim::World w; auto& x = w.Add("hauler_2", {-150, -6}, 90); w.board.PlanOnOwnThread(false);
    NavData d; d.grid = Land(400, Flat); d.roads = {{"a", "Road 1", {{-150, 0}, {0, 0}, {150, 0}}}}; w.board.SetNav(d); w.Step(1.0 / 60);
    CHECK(Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":165,"z":0})")["ok"].Bool(), "goto");
    for (int k = 0; k < 15 * 60; k++) w.Step(1.0 / 60);
    CHECK(Dist(x.p, {-150, -6}) > 15, "under way"); CHECK(Cmd(w.board, R"({"op":"road.del","id":-1})")["ok"].Bool(), "deleted");
    Run e = Drive(w, "hauler_2", 240); CHECK(e == Run::Parked && Dist(x.p, {165, 0}) < 2, "it gets there: %s, %.1f m off", RunName(e), Dist(x.p, {165, 0}));
}

// a job started with its loader across the site: the board drives it to its dig, then Steady Loader takes over
static void TestLoaderFar() {
    printf("a job's loader that stands far from its dig\n");
    for (int way = 0; way < 2; way++) {
        sim::World w; w.board.PlanOnOwnThread(false); auto& m = w.Add("large_loader_2", {0, -100}, 90); m.steer = Obs::Steer::Hinge; m.geom = {1.76, 1.76, 40 * DEG, 8}; m.geomKnown = m.canDrive = true;
        w.Add("hauler_2", {40, 60}, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_2"}); w.loaders[0].still = true;
        NavData d; d.grid = Land(260, Flat); w.board.SetNav(d); for (int i = 0; i < 30; i++) w.Step(1.0 / 60);
        CHECK(Cmd(w.board, R"({"op":"dig.here","loader":"large_loader_2","x":0,"z":100,"h":0})")["ok"].Bool(), "dig");
        Json st = StateOf(w.board); int id = (int)st["jobs"][(size_t)0]["id"].Num(); auto& L = *w.Find("large_loader_2"); char b[200];
        Cmd(w.board, R"({"op":"place.set","kind":"dump","x":80,"z":0,"h":90})"); st = StateOf(w.board); int dump = 0; for (size_t i = 0; i < st["places"].Size(); i++) if (st["places"][i]["kind"].Str() == "dump") dump = (int)st["places"][i]["id"].Num();
        snprintf(b, sizeof b, R"({"op":"job.set","id":%d,"dump":%d,"trucks":["hauler_2"]})", id, dump); Json rs = Cmd(w.board, b); CHECK(rs["ok"].Bool(), "job.set: %s", rs.Dump().c_str());
        snprintf(b, sizeof b, R"({"op":"job.start","id":%d})", id); Json r = Cmd(w.board, b); CHECK(r["ok"].Bool(), "start: %s", r.Dump().c_str());
        FleetLoaderOrder o; bool early = false, stopped = true; double t0 = w.t;
        auto order = [&] { w.board.LoaderOrder("large_loader_2", &o); return o.active != 0; };
        while (w.t - t0 < 200) {
            if (order()) { if (Dist(L.p, {0, 100}) > 45) early = true; break; }
            w.Step(1.0 / 60);
            if (way && stopped && w.t - t0 > 15) {   // stopped on the way: it stops, and goes on when the job does
                stopped = false; snprintf(b, sizeof b, R"({"op":"job.stop","id":%d})", id); Cmd(w.board, b); for (int i = 0; i < 300; i++) w.Step(1.0 / 60);
                CHECK(std::fabs(L.v) < 0.05 && Dist(L.p, {0, 100}) > 60 && !w.board.Runs().count("large_loader_2"), "stopping the job stops its loader on the way (%.2f m/s)", L.v);
                snprintf(b, sizeof b, R"({"op":"job.start","id":%d})", id); Cmd(w.board, b);
            }
        }
        printf("    handed over %.1f m from its dig after %.0f s\n", Dist(L.p, {0, 100}), w.t - t0);
        CHECK(order() && !early && Dist(L.p, {0, 100}) < 35, "driven there first, then Steady Loader's (%.1f m off, %s)", Dist(L.p, {0, 100}), StateOf(w.board)["jobs"][(size_t)0]["loaderStatus"].Str().c_str());
        for (int i = 0; i < 300; i++) w.Step(1.0 / 60);
        CHECK(order() && !w.board.Runs().count("large_loader_2"), "and it stays Steady Loader's");
    }
}
// The loader full beside a truck that stands at the load place, and the card says only "waiting for a truck": it says why now
static void TestLoaderWaits() {
    printf("the loader waits with a truck at the load place: the job card says why\n");
    sim::World w; w.Quarry(1); auto& L = w.loaders[0];
    auto status = [&] { return StateOf(w.board)["jobs"][(size_t)0]["loaderStatus"].Str(); };
    auto run = [&](double sec, std::function<bool()> until) { for (int k = 0; k < sec * 60; k++) { w.Step(1.0 / 60); if (until && until()) return true; } return false; };
    L.refuses = true;   // as Steady Loader did when the truck leaned on its springs after the first bucket
    bool full = run(60, [&] { return status().rfind("full, waiting for a truck", 0) == 0 && w.board.Runs().at("hauler_2").st == Run::ToLoad; });
    std::string s = status(); printf("    on its way: %s\n", s.c_str());
    CHECK(full && s.find("next is hauler_2") != std::string::npos, "names the truck on its way: %s", s.c_str());
    CHECK(run(240, [&] { return w.board.Runs().at("hauler_2").st == Run::Loading; }), "the truck gets to the load place");
    run(5, nullptr); s = status(); printf("    just there: %s\n", s.c_str());
    CHECK(s.find("does not take it") == std::string::npos, "not at once: %s", s.c_str());
    run(12, nullptr); s = status(); printf("    a while later: %s\n", s.c_str());
    CHECK(s.find("hauler_2 has stood ready at") != std::string::npos && s.find("does not take it") != std::string::npos, "an older Steady Loader: the board says the truck stands there: %s", s.c_str());
    L.problem = "hauler_2 stands 13 deg nose up or down, too steep to load (11 at most)"; run(1, nullptr); s = status(); printf("    with the loader's reason: %s\n", s.c_str());
    CHECK(s == "full, waiting for a truck: " + L.problem, "the loader's own reason goes to the card: %s", s.c_str());
    L.refuses = false; L.problem.clear();
    CHECK(run(60, [&] { return w.board.Runs().at("hauler_2").st == Run::ToDump; }), "taken once it may be: loaded and sent on");
    // a job whose loader is not on the site (the site was reloaded, or it is another site): not "Steady Loader is not installed"
    sim::World v; v.Quarry(1); v.m.erase(std::remove_if(v.m.begin(), v.m.end(), [](const sim::SimM& x) { return x.name == "large_loader_2"; }), v.m.end()); v.loaders.clear();
    for (int k = 0; k < 60; k++) v.Step(1.0 / 60);
    s = StateOf(v.board)["jobs"][(size_t)0]["loaderStatus"].Str(); printf("    loader gone: %s\n", s.c_str());
    CHECK(s == "large_loader_2 is not on this site", "%s", s.c_str());
}
// The load place on a sideways slope (live, 16 Dec: "delivered_hauler_l30d leans 10 deg sideways, too much to load (9 at most)",
// five minutes at Load 1 before anything moved). The stand-in loader judges the truck as Steady Loader does (ready.h) off the ground
// under it. Load 1 (-5, -17), facing +x, stands on a pad that tilts 12 deg across the truck; the ground is level a few metres on
// ahead of it. Flat: as before. Tilted (the map showing it, or reading it flatter than it is, 8 deg): the truck is refused, moves on
// to flatter ground and is loaded, and comes to that stand straight away on its next trips. Tilted all round: it stays, and the card
// says to move the load place
static bool Logged(Board& b, const char* text);
static int relevelMoves = 0, relevelGaveUp = 0, loadMovedN = 0;
// More (live, 16 Dec 13:58: hauler_2 at Load 1 leaning 15 deg sideways, nothing flatter a few metres on, and the job stopped for the
// owner). "a slope 20 m wide": the stand tilts 12 deg for 10 m to either side and 30 m ahead, level ground 12 m and more off: the
// board moves the load place itself there, and loading goes on. "the ground under it changes": a level load place, loaded at,
// whose ground tilts 12 deg under the stand while the job runs (the map and the ground both): it moves before the next truck is
// refused there
static void TestRelevel() {
    printf("a load place on a sideways slope: the truck moves on to flatter ground to be loaded, or the load place moves to level ground\n");
    enum Kind { Narrow, Wide, Broad, Changes, Blind, Pour };
    struct Case { const char* what; double truth, map; Kind kind; } cs[] = {{"flat ground", 0, 0, Narrow}, {"tilted 12 deg", 0.2126, 0.2126, Narrow},
                                                                              {"tilted 12 deg, the map reads 8", 0.2126, 0.14, Narrow}, {"tilted 12 deg all round", 0.2126, 0.2126, Wide},
                                                                              {"tilted 12 deg, a slope 20 m wide", 0.2126, 0.2126, Broad}, {"level, then the ground under it changes", 0.2126, 0.2126, Changes},
                                                                              {"a slope 20 m wide that the map does not show (as live: the map said level)", 0.2126, 0, Blind},
                                                                              // (the map alone tilts under the stand as the first bucket of a load goes in: the place stays until that truck is loaded and gone)
                                                                              {"level, the map changes as the first bucket goes in", 0, 0.2126, Pour}};
    int flatLoads = 0;
    for (const Case& c : cs) {
        auto pad = [c](double k) { return [c, k](double x, double z) {
            auto ramp = [](double v, double a, double b) { return Cl((v - a) / (b - a), 0.0, 1.0); };
            const bool wide = c.kind == Wide, broad = c.kind == Broad || c.kind == Changes || c.kind == Blind || c.kind == Pour;
            double band = wide ? ramp(x, -70, -60) * (1 - ramp(x, 30, 40)) : broad ? ramp(x, -45, -41) * (1 - ramp(x, 16, 20)) : ramp(x, -20, -16) * (1 - ramp(x, -7, -3));
            const double half = wide ? 25 : broad ? 10 : 6;
            return k * Cl(z + 17, -half, half) * band; }; };
        auto flat = [](double, double) { return 0.0; };
        sim::World w; w.board.PlanOnOwnThread(false); w.bucketSeconds = 3; NavData d;
        if (c.kind == Changes || c.kind == Pour) { w.hills = MakeCostGrid(*Land(300, flat)); d.grid = Land(300, flat); }
        else { w.hills = MakeCostGrid(*Land(300, pad(c.truth))); d.grid = Land(300, pad(c.map)); }
        w.board.SetNav(d);
        relevelMoves = relevelGaveUp = loadMovedN = 0;
        static sim::World* lw; lw = &w;
        w.board.SetLog([](const char* l) { if (strstr(l, "moves on")) relevelMoves++; if (strstr(l, "move the load place to flatter ground")) relevelGaveUp++; if (strstr(l, "to level ground (")) loadMovedN++;
                                           if (getenv("FLEET_LOG") || strstr(l, "moves on") || strstr(l, "stands on a slope") || strstr(l, "level ground")) printf("      [%.0f] %s\n", lw->t, l); });
        w.Add("hauler_2", {-60, -17}, 90); w.Add("large_loader_2", {0, -7}, 0);
        sim::FakeLoader L{"large_loader_2"}; L.waits = true; L.clears = 1; L.judges = true; L.pours = c.kind == Pour; w.loaders.push_back(L); w.Step(1.0 / 60);
        int job = (int)Cmd(w.board, R"({"op":"job.set","loader":"large_loader_2"})")["id"].Num();
        int dg = (int)Cmd(w.board, R"({"op":"place.set","kind":"dig","x":0,"z":0,"h":0})")["id"].Num();
        int lp = (int)Cmd(w.board, R"({"op":"place.set","kind":"load","x":-5,"z":-17,"h":90})")["id"].Num();
        int dump = (int)Cmd(w.board, R"({"op":"place.set","kind":"dump","x":-80,"z":60,"h":0})")["id"].Num();
        char b[240]; snprintf(b, sizeof b, R"({"op":"job.set","id":%d,"dig":%d,"load":%d,"dump":%d,"buckets":2,"trucks":["hauler_2"]})", job, dg, lp, dump); Cmd(w.board, b);
        snprintf(b, sizeof b, R"({"op":"job.start","id":%d})", job); CHECK(Cmd(w.board, b)["ok"].Bool(), "start");
        // the place's ground check: judged where the truck stands (a slope 20 m wide: it says so before any truck comes)
        for (int i = 0; i < 60; i++) w.Step(1.0 / 60);
        Json g0; { for (int i = 0; i < 5; i++) StateOf(w.board); Json st = StateOf(w.board); for (size_t i = 0; i < st["places"].Size(); i++) if ((int)st["places"][i]["id"].Num() == lp) g0 = st["places"][i]["ground"]; }
        double firstAt = -1, firstBucket = -1, changedAt = -1; int loadsAtChange = 0;
        for (int i = 0; i < 60 * 600; i++) {
            w.Step(1.0 / 60); const TruckRun& r = w.board.Runs().at("hauler_2");
            if (firstAt < 0 && r.st == Run::Loading) firstAt = w.t; if (firstBucket < 0 && r.bucketsIn > 0) firstBucket = w.t;
            if (c.kind == Changes && changedAt < 0 && r.loads >= 2 && r.st == Run::ToDump) {   // the pit floor tilts under the stand
                changedAt = w.t; loadsAtChange = r.loads; w.hills = MakeCostGrid(*Land(300, pad(c.truth))); NavData d2; d2.grid = Land(300, pad(c.map)); w.board.SetNav(d2);
            }
            if (c.kind == Pour && changedAt < 0 && r.loads >= 1 && r.st == Run::Loading && r.bucketsIn == 0 && w.loaders[0].pouring) {   // (the map only: the truck stands level, and is being loaded)
                changedAt = w.t; loadsAtChange = r.loads; NavData d2; d2.grid = Land(300, pad(c.map)); w.board.SetNav(d2);
            }
        }
        const TruckRun& r = w.board.Runs().at("hauler_2"); const auto& F = w.loaders[0]; std::string card = StateOf(w.board)["jobs"][(size_t)0]["loaderStatus"].Str();
        Json pl; { Json st = StateOf(w.board); for (size_t i = 0; i < st["places"].Size(); i++) if ((int)st["places"][i]["id"].Num() == lp) pl = st["places"][i]; }
        const double movedBy = std::hypot(pl["x"].Num() + 5, pl["z"].Num() + 17);
        if (g0["notes"].Size()) printf("    ground check: %s\n", g0["notes"][(size_t)0].Str().c_str());
        printf("    %s: %d loads in 10 min (%.0f an hour); first at the load place after %.0f s, first bucket %.0f s after that; refused for its lean %d time(s) (%.0f deg at worst), moved on %d time(s), load place moved %d time(s) (%.0f m; ground check %d)%s\n",
               c.what, r.loads, r.loads * 6.0, firstAt, firstBucket < 0 ? -1.0 : firstBucket - firstAt, F.refusedLean, F.worstLeanDeg, relevelMoves, loadMovedN, movedBy, (int)g0["level"].Num(), relevelGaveUp ? "; gave up" : "");
        if (c.kind == Pour) {
            printf("    the map changed at %.0f s; buckets dropped for the truck leaving under them: %d\n", changedAt, F.dropped);
            CHECK(changedAt > 0 && F.dropped == 0, "the place does not move from under a truck as a bucket goes into it (%d bucket(s) dropped)", F.dropped);
            CHECK(loadMovedN == 1 && r.loads >= loadsAtChange + 2, "it moves once that truck is loaded and gone, and loading goes on (%d move(s), %d loads after)", loadMovedN, r.loads - loadsAtChange);
        } else if (c.truth == 0) { flatLoads = r.loads; CHECK(r.loads >= 5 && relevelMoves == 0 && F.refusedLean == 0 && loadMovedN == 0, "flat: loaded as before, nothing moved (%d loads)", r.loads); }
        else if (c.kind == Wide) {
            CHECK(r.loads == 0 && relevelGaveUp == 1 && relevelMoves <= 2 && loadMovedN == 0, "nowhere flatter within reach: it stays and says so once (%d loads, gave up %d)", r.loads, relevelGaveUp);
            CHECK(card.find("move the load place to flatter ground") != std::string::npos, "the card says to move the load place: %s", card.c_str());
        } else if (c.kind == Broad) {
            CHECK(g0["level"].Num() == 2, "the place's ground check warns before a truck comes (level %d)", (int)g0["level"].Num());
            CHECK(loadMovedN >= 1 && loadMovedN <= 2 && movedBy > 8 && movedBy <= 40 && relevelGaveUp == 0 && Logged(w.board, "moves Load 1"), "nothing flatter a few metres on: the load place moves to level ground (%d time(s), %.0f m), not stopping for the user", loadMovedN, movedBy);
            CHECK(r.loads >= flatLoads - 2, "and loading goes on from there: %d loads against %d on flat ground", r.loads, flatLoads);
        } else if (c.kind == Blind) {
            CHECK(loadMovedN >= 1 && loadMovedN <= 4 && relevelGaveUp == 0 && movedBy > 8, "the map shows nothing, the truck leans: the load place moves well away from where it leaned (%d time(s), %.0f m), not stopping for the user", loadMovedN, movedBy);
            CHECK(r.loads >= flatLoads - 3, "and loading goes on: %d loads against %d on flat ground", r.loads, flatLoads);
        } else if (c.kind == Changes) {
            CHECK(changedAt > 0 && loadMovedN == 1 && relevelGaveUp == 0, "the ground under the stand changed: the load place moved once (%d) at %.0f s", loadMovedN, changedAt);
            CHECK(r.loads >= loadsAtChange + 2 && F.refusedLean == 0, "before a truck was refused there, and loading goes on (%d loads, %d after; refused %d)", r.loads, r.loads - loadsAtChange, F.refusedLean);
        } else {
            CHECK(relevelMoves >= 1 && relevelMoves <= 2 && relevelGaveUp == 0 && loadMovedN == 0 && firstBucket > 0 && firstBucket - firstAt < 60, "refused, it moves on to flatter ground and is loaded within a minute (%d moves, first bucket %.0f s after it came)", relevelMoves, firstBucket - firstAt);
            CHECK(F.refusedLean <= relevelMoves && r.loads >= flatLoads - 1, "and on its next trips it stands there straight away: refused %d time(s) in all, %d loads against %d on flat ground", F.refusedLean, r.loads, flatLoads);
        }
    }
}
// The loader, full, waits where the trucks come in to the load place (live, 15 Dec: the truck stood waiting for the loader, the
// loader "full, waiting for a truck" for it, until the host moved the dig place). The stand-in loader waits as Steady Loader does,
// 7 m back from the pile, right on the drawn way in. Before (it does not make way): the truck stands there for good. After (it
// keeps off the way in the board publishes, FleetBoardLoadWay, with Steady Loader's own rule, core.h): the truck gets in and is loaded
static void TestLoaderClearsWay() {
    printf("the loader waits on the trucks' way in to the load place, or behind a truck that has to back out: it makes way\n");
    // layout 0: the drawn way in to Load 1 runs right through where it waits. Layout 1 (no drawn way: the board's own planning, and
    // the per-place way it keeps): a truck nose to a bank has to back out first, straight, and the loader waits right behind it
    for (int lay = 0; lay < 2; lay++) for (int clears = 0; clears < 3; clears++) {   // (2: it does not know the way in, only that the truck waits for it)
        sim::World w; w.board.PlanOnOwnThread(false); NavData d; w.bucketSeconds = 3;
        if (lay == 0) d.grid = Land(400, Flat); else d.grid = Land(200, [](double x, double z) { double o = std::max({-60 - x, x - 60, -60 - z, z - 22}); return Cl(o * 2, 0.0, 12.0); });
        w.board.SetNav(d);
        static sim::World* lw; lw = &w; if (getenv("FLEET_LOG")) w.board.SetLog([](const char* l) { printf("      [%.0f] %s\n", lw->t, l); });
        if (lay == 0) { w.Add("hauler_2", {-70, -30}, 90); w.Add("large_loader_2", {0, -7}, 0); }
        else { w.Add("hauler_2", {12, 19}, 0); w.Add("large_loader_2", {12, -2}, 180); }   // (its nose a metre from the bank; the loader at the pile, waits 7 m back: right behind the truck)
        sim::FakeLoader L{"large_loader_2"}; L.waits = true; L.clears = clears; w.loaders.push_back(L); w.Step(1.0 / 60);
        int job = (int)Cmd(w.board, R"({"op":"job.set","loader":"large_loader_2"})")["id"].Num();
        int dg = (int)Cmd(w.board, lay == 0 ? R"({"op":"place.set","kind":"dig","x":0,"z":0,"h":0})" : R"({"op":"place.set","kind":"dig","x":12,"z":-2,"h":180})")["id"].Num();
        int lp = (int)Cmd(w.board, lay == 0 ? R"({"op":"place.set","kind":"load","x":8,"z":-9,"h":90,"entry":[[-40,-9],[8,-9]]})" : R"({"op":"place.set","kind":"load","x":-25,"z":-30,"h":0})")["id"].Num();
        int dump = (int)Cmd(w.board, lay == 0 ? R"({"op":"place.set","kind":"dump","x":-80,"z":60,"h":0})" : R"({"op":"place.set","kind":"dump","x":-40,"z":10,"h":0})")["id"].Num();
        char c[240]; snprintf(c, sizeof c, R"({"op":"job.set","id":%d,"dig":%d,"load":%d,"dump":%d,"buckets":2,"trucks":["hauler_2"]})", job, dg, lp, dump); Cmd(w.board, c);
        snprintf(c, sizeof c, R"({"op":"job.start","id":%d})", job); CHECK(Cmd(w.board, c)["ok"].Bool(), "start");
        double held = 0, mostHeld = 0;
        for (int i = 0; i < 60 * 300; i++) {
            w.Step(1.0 / 60); const TruckRun& r = w.board.Runs().at("hauler_2");
            held = r.heldBy == "large_loader_2" && w.t - r.heldAt < 0.5 ? w.t - r.heldSince : 0; mostHeld = std::max(mostHeld, held);
        }
        const TruckRun& r = w.board.Runs().at("hauler_2");
        printf("    %s, %s: %d loads in 5 min, the truck stood for the loader %.0f s at most, the loader made way %d time(s); truck: %s\n", lay ? "behind a truck backing out" : "on the drawn way in",
               clears == 2 ? "makes way for the truck that waits" : clears ? "makes way" : "as before", r.loads, mostHeld, w.loaders[0].madeWay, r.why.c_str());
        // (before, B: since #39 the truck gives up backing after 8 s and asks for a way forwards, which there is not: it says so and
        // stands, Blocked. No loads all the same)
        if (!clears) CHECK(r.loads == 0 && (lay == 1 || mostHeld > 60), "before: the stand-off this is about (%d loads, held %.0f s)", r.loads, mostHeld);
        // (knowing nothing of where the truck goes, it tries a place 5 m off, away from the truck, every 25 s or so until it is clear)
        else if (clears == 2) CHECK(r.loads >= 1 && w.loaders[0].madeWay >= 1 && mostHeld < 120, "the truck says it waits, the loader moves clear for it and it is loaded (%d loads, held %.0f s at most)", r.loads, mostHeld);
        else CHECK(r.loads >= 1 && w.loaders[0].madeWay >= 1 && mostHeld < 30, "the loader makes way and the truck is loaded (%d loads, held %.0f s at most)", r.loads, mostHeld);
    }
}
static void TestGoto() {
    printf("sent to a point: hinge, front wheels, tracks; round a lake and a cliff\n");
    auto water = [](double x, double z) { return std::hypot(x, z) < 30 ? 3.0 : 0.0; };
    auto hill = [](double x, double z) { return x > 40 && z > 20 && z < 24 ? 5.0 : 0.0; };   // a wall on the way round one side
    struct K { const char* n; Obs::Steer s; Geometry g; }; K ks[] = {{"hauler_2", Obs::Steer::Hinge, {1.9, 3.0, 40 * DEG, 10.5}}, {"truck_2", Obs::Steer::Wheels, {4.2, 0, 35 * DEG, 9}}, {"dozer_2", Obs::Steer::Tracks, {1.5, 1.5, 0.5, 6}}, {"large_loader_2", Obs::Steer::Hinge, {1.76, 1.76, 40 * DEG, 9}}};
    for (auto& k : ks) for (int way = 0; way < 2; way++) {
        sim::World w; w.board.PlanOnOwnThread(false); auto& m = w.Add(k.n, {0, -60}, way ? 180 : 0); m.steer = k.s; m.geom = k.g; m.geomKnown = m.canDrive = true;
        NavData d; d.grid = Land(260, hill, water); for (int i = 0; i < 20; i++) const_cast<NavGrid&>(*d.grid).trees.push_back({-70 + i * 2.0, 10});
        w.board.SetNav(d); w.Step(1.0 / 60);
        CHECK(Cmd(w.board, way ? R"({"op":"machine.goto","name":"X"})" : R"({"op":"machine.goto","name":"nobody","x":1,"z":1})")["ok"].Bool() == false, "unknown machine refused");
        char c[200]; snprintf(c, sizeof c, way ? R"({"op":"machine.goto","name":"%s","x":0,"z":60,"h":90})" : R"({"op":"machine.goto","name":"%s","x":0,"z":60})", k.n); Json r = Cmd(w.board, c); CHECK(r["ok"].Bool(), "%s", r.Dump().c_str());
        Json dest = StateOf(w.board)["machines"]; bool shown = false; for (size_t i = 0; i < dest.Size(); i++) if (dest[i]["run"]["dest"]["z"].Num() == 60) shown = true;
        CHECK(shown, "the destination is in the state: %s", dest.Dump().c_str());
        double wet = 1e9, tree = 1e9; auto* x = w.Find(k.n); auto look = [&] { wet = std::min(wet, Len(x->p) - 30); for (V2 t : d.grid->trees) tree = std::min(tree, Dist(t, x->p)); };
        Run e = Drive(w, k.n, 200, look); double off = Dist(x->p, {0, 60}), hd = std::fabs(Wrap(x->hf - PI / 2)) / DEG;
        printf("    %s%s: %s, %.2f m off%s, %.1f m from the water, %.1f m from a tree, %.0f s\n", k.n, way ? " facing 90" : "", RunName(e), off, way ? (", " + std::to_string((int)hd) + " deg off").c_str() : "", wet, tree, w.t);
        CHECK(e == Run::Parked && off < (way ? 1.5 : 2.2) && (!way || hd < 10), "%s arrives (%s)", k.n, w.board.Runs().at(k.n).why.c_str()); CHECK(wet > 1 && tree > 1.8, "clear of water and trees");
        for (int i = 0; i < 60 * 5; i++) w.Step(1.0 / 60);
        CHECK(std::fabs(x->v) < 0.01 && x->in.brake == 1, "stays braked");
        snprintf(c, sizeof c, R"({"op":"machine.goto","name":"%s","x":60,"z":60})", k.n); Cmd(w.board, c); for (int i = 0; i < 60 * 8; i++) w.Step(1.0 / 60);
        CHECK(x->v > 0.5 || k.s == Obs::Steer::Tracks, "a second order takes it on");
        w.seated = k.n; for (int i = 0; i < 30; i++) w.Step(1.0 / 60); CHECK(!w.board.Runs().at(k.n).controlling, "hands off when the player is in it"); w.seated.clear();
        w.Step(1.0 / 60); Cmd(w.board, R"({"op":"stopall"})"); for (int i = 0; i < 60 * 4; i++) w.Step(1.0 / 60); CHECK(std::fabs(x->v) < 0.05, "stop all stops it");
    }
}

static void TestHardGround() {
    printf("no way there, no room to turn, a tip with the edge behind it, a person on the way\n");
    {   // an island
        sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {0, -80}, 0); NavData d; d.grid = Land(260, Flat, [](double x, double z) { double r = std::hypot(x, z); return r > 20 && r < 40 ? 4.0 : 0.0; }); w.board.SetNav(d); w.Step(1.0 / 60);
        Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":0,"z":0})"); Run e = Drive(w, "hauler_2", 20); std::string why = w.board.Runs().at("hauler_2").why; printf("    %s\n", why.c_str());
        CHECK(e == Run::Blocked && why.find("no way") != std::string::npos && Dist(w.Find("hauler_2")->p, {0, -80}) < 0.5, "an island: stays put and says so");
    }
    {   // nose against a wall in a blind alley 10 m wide
        sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {0, 0}, 0);
        NavData d; d.grid = Land(260, [](double x, double z) { return (std::fabs(x) > 6 && std::fabs(x) < 14 && z > -16 && z < 10) || (std::fabs(x) < 14 && z > 4 && z < 10) ? 6.0 : 0.0; }); w.board.SetNav(d); w.Step(1.0 / 60);
        Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":60,"z":40})"); double zmin = 0; auto* x = w.Find("hauler_2"); Run e = Drive(w, "hauler_2", 200, [&] { zmin = std::min(zmin, x->p.z); });
        printf("    out of a blind alley: backs to z %.0f, %s\n", zmin, w.board.Runs().at("hauler_2").why.c_str()); CHECK(e == Run::Parked && Dist(x->p, {60, 40}) < 1.5, "backs out and goes");
    }
    for (int k = 0; k < 2; k++) {   // the same alley, longer: a bank that takes more throttle to back up (0), something holding it short of where it meant to back to (1)
        sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {0, 0}, 0); auto* x = w.Find("hauler_2"); if (k) x->wallZ = -25.2; else x->bank = 1.15;
        NavData d; d.grid = Land(260, [](double x, double z) { return (std::fabs(x) > 6 && std::fabs(x) < 14 && z > -12 && z < 10) || (std::fabs(x) < 14 && z > 4 && z < 10) ? 6.0 : 0.0; }); w.board.SetNav(d); w.Step(1.0 / 60);
        Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":60,"z":40})"); double zmin = 0; bool blocked = false; Run e = Drive(w, "hauler_2", 200, [&] { zmin = std::min(zmin, x->p.z); blocked |= w.board.Runs().at("hauler_2").st == Run::Blocked; });
        printf("    %s: backs to z %.1f, %s, %.0f s%s\n", k ? "held short" : "up a bank", zmin, w.board.Runs().at("hauler_2").why.c_str(), w.t, blocked ? ", was blocked on the way" : "");
        CHECK(e == Run::Parked && Dist(x->p, {60, 40}) < 1.5 && !blocked, "backs out and goes all the same");
    }
    for (int side = 0; side < 2; side++) {   // a tip: high ground to the east of x = 0, a 4 m drop behind the truck
        sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {60, side ? 50.0 : -50.0}, 90); NavData d; d.grid = Land(260, [](double x, double) { return x < 0 ? -4.0 : 0.0; }); w.board.SetNav(d); w.Step(1.0 / 60);
        Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":7.5,"z":0,"h":90})"); auto* x = w.Find("hauler_2"); double rear = 1e9; Run e = Drive(w, "hauler_2", 200, [&] { rear = std::min(rear, (x->p - Dir(x->hf) * 1.9 - Dir(x->HR()) * 3.0).x); });
        double off = Dist(x->p, {7.5, 0}), hd = std::fabs(Wrap(x->hf - PI / 2)) / DEG; printf("    backs in to the edge: %s, %.2f m and %.1f deg off, rear axle no closer than %.1f m\n", w.board.Runs().at("hauler_2").why.c_str(), off, hd, rear);
        CHECK(e == Run::Parked && off < 1.5 && hd < 10 && rear > 1, "backs in");
    }
    {   // the threaded worker, a person in the way
        sim::World w; w.Add("hauler_2", {0, -60}, 0); w.Add("walker", {0, 0}, 0); NavData d; d.grid = Land(260, Flat); w.board.SetNav(d); w.Step(1.0 / 60);
        static sim::World* logW; logW = &w; if (getenv("FLEET_LOG")) w.board.SetLog([](const char* s) { printf("      [%.0f] %s\n", logW->t, s); });
        for (int i = 0; i < 200 && !w.board.Ground(); i++) { std::this_thread::sleep_for(std::chrono::milliseconds(10)); w.Step(1.0 / 60); }
        CHECK(w.board.Ground() != nullptr, "the ground arrives from the other thread"); Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":0,"z":60})");
        double moved = 0, near = 1e9; auto* x = w.Find("hauler_2"); auto* p = w.Find("walker"); V2 at = x->p;
        for (int i = 0; i < 400; i++) { w.Step(1.0 / 60); p->p = {0, 0}; p->pause = 9; if (w.board.Runs().at("hauler_2").planning) { moved = std::max(moved, Dist(at, x->p)); std::this_thread::sleep_for(std::chrono::milliseconds(1)); } }
        for (int i = 0; i < 60 * 40; i++) { w.Step(1.0 / 60); p->p = {0, 1.5 * std::sin(w.t * 1.2)}; p->pause = 9; near = std::min(near, Dist(p->p, x->p)); }   // (moving about there: someone who stands still is driven round)
        printf("    waits %.1f m short of the person: %s\n", near, w.board.Runs().at("hauler_2").why.c_str()); CHECK(moved < 0.05, "braked while the way is worked out"); CHECK(near > 7 && near < 30, "stops for a person: %.1f", near);
    }
}

static void TestChanges() {
    printf("the ground and the roads change under a truck on its way\n");
    sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {-100, 0}, 90); auto* x = w.Find("hauler_2");
    NavData d; d.grid = Land(300, Flat); d.roads = {{"a", "Road 1", {{-100, 0}, {-50, 0}, {0, 0}, {50, 0}, {100, 0}}}}; w.board.SetNav(d); w.Step(1.0 / 60);
    Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":100,"z":0,"h":90})"); for (int i = 0; i < 60 * 8; i++) w.Step(1.0 / 60);
    int plans = w.board.Runs().at("hauler_2").planId; d.roads.push_back({"b", "Road 2", {{40, -60}, {40, -5}}}); w.board.SetNav(d); for (int i = 0; i < 60; i++) w.Step(1.0 / 60);
    CHECK(w.board.Runs().at("hauler_2").planId == plans && x->v > 2, "a road added elsewhere does not stop it (%.1f m/s)", x->v);
    d.grid = Land(300, [](double X, double Z) { return X > 20 && X < 40 && std::fabs(Z) < 25 ? -8.0 : 0.0; }); w.board.SetNav(d); for (int i = 0; i < 60 * 8; i++) w.Step(1.0 / 60);
    CHECK(w.board.Runs().at("hauler_2").planId > plans, "a pit dug across the road: a new route");
    double in = 1e9; Run e = Drive(w, "hauler_2", 200, [&] { in = std::min(in, std::max(std::fabs(x->p.x - 30) - 10, std::fabs(x->p.z) - 25)); });
    printf("    round the pit, %.1f m clear of its edge: %s\n", in, w.board.Runs().at("hauler_2").why.c_str()); CHECK(e == Run::Parked && in > 1 && Dist(x->p, {100, 0}) < 1.5, "gets there round the pit");
    // a job with a loader that Steady Loader never answers for: Send works, and the board says why
    w.Add("large_loader_2", {60, 67}, 0); x = w.Find("hauler_2"); w.Step(1.0 / 60); Json r = Cmd(w.board, R"({"op":"dig.here","loader":"large_loader_2","x":60,"z":70,"h":0})"); int job = (int)r["job"].Num();
    int dump = (int)Cmd(w.board, R"({"op":"place.set","kind":"dump","x":-60,"z":-60,"h":180})")["id"].Num(); char c[200];
    snprintf(c, sizeof c, R"({"op":"job.set","id":%d,"dump":%d,"addTruck":"hauler_2"})", job, dump); Cmd(w.board, c); snprintf(c, sizeof c, R"({"op":"job.start","id":%d})", job); CHECK(Cmd(w.board, c)["ok"].Bool(), "start");
    for (int i = 0; i < 60 * 200 && w.board.Runs().at("hauler_2").st != Run::Loading; i++) w.Step(1.0 / 60);
    for (int i = 0; i < 10; i++) w.Step(1.0 / 60);
    auto& q = w.board.Runs().at("hauler_2"); printf("    %s\n", q.why.c_str()); CHECK(q.st == Run::Loading && q.why.find("Send") != std::string::npos, "waits for Send: %s", q.why.c_str());
    CHECK(Cmd(w.board, R"({"op":"truck.send","name":"hauler_2"})")["ok"].Bool(), "send"); for (int i = 0; i < 60 * 250 && !w.board.Runs().at("hauler_2").loads; i++) w.Step(1.0 / 60);
    CHECK(w.board.Runs().at("hauler_2").loads == 1, "tipped: %s", w.board.Runs().at("hauler_2").why.c_str());
    // sent off its job
    Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":0,"z":100})"); CHECK(StateOf(w.board)["jobs"][(size_t)0]["trucks"].Size() == 0, "taken off its job"); CHECK(Drive(w, "hauler_2", 200) == Run::Parked, "goes there");
    Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":0,"z":-100})"); for (int i = 0; i < 200; i++) w.Step(1.0 / 60); CHECK(Cmd(w.board, R"({"op":"machine.stop","name":"hauler_2"})")["ok"].Bool(), "stop"); for (int i = 0; i < 300; i++) w.Step(1.0 / 60);
    CHECK(std::fabs(x->v) < 0.05 && !w.board.Runs().count("hauler_2"), "machine.stop ends it");
}

// A truck nose to a bank that must back out first, straight, and a machine stands right behind it (the job's loader, full and
// waiting for a truck, in the game): it waited there for ever and said nothing (live, 15 Dec: Load 1 handed on to a truck that
// never got there). Now: it looks for a way forwards from where it stands, or says it cannot get there
static void TestHeldBehind() {
    for (int who = 0; who < 3; who++) {   // (2: a loader behind it, and room enough ahead to turn round in a few goes)
        sim::World w; w.board.PlanOnOwnThread(false);
        NavData d; d.grid = Land(200, [](double x, double z) { double o = std::max({-40 - x, x - 40, -45 - z, z - 22}); return Cl(o * 2, 0.0, 12.0); }); w.board.SetNav(d);
        w.Add("large_loader_2", {-20, 8.5}, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_2"}); w.loaders[0].still = true;
        w.Add("hauler_2", {12, who == 2 ? 10.0 : 16.5}, 0);   // its nose a metre or two from the bank (or 8 m)
        w.Add(who ? "large_loader_3" : "truck_9", {12, who == 2 ? -3.5 : 3.0}, 0);   // right behind it
        w.Step(1.0 / 60); static sim::World* lw; lw = &w; if (getenv("FLEET_LOG")) w.board.SetLog([](const char* l) { printf("      [%.0f] %s\n", lw->t, l); });
        int job = (int)Cmd(w.board, R"({"op":"dig.here","loader":"large_loader_2","x":-20,"z":12,"h":0})")["job"].Num(), dump = (int)Cmd(w.board, R"({"op":"place.set","kind":"dump","x":20,"z":-30,"h":180})")["id"].Num();
        char c[200]; snprintf(c, sizeof c, R"({"op":"job.set","id":%d,"dump":%d,"trucks":["hauler_2"]})", job, dump); Cmd(w.board, c); snprintf(c, sizeof c, R"({"op":"job.start","id":%d})", job); CHECK(Cmd(w.board, c)["ok"].Bool(), "start");
        double still = 0, worst = 0; std::string why;
        for (int i = 0; i < 60 * 240; i++) {
            w.Step(1.0 / 60); auto& r = w.board.Runs().at("hauler_2"); auto* x = w.Find("hauler_2");
            still = (r.st == Run::ToLoad || r.st == Run::ToDump) && std::fabs(x->v) < 0.05 ? still + 1.0 / 60 : 0; if (still > worst) worst = still, why = r.why;
        }
        auto& r = w.board.Runs().at("hauler_2");
        printf("held behind (%s): %d loads, stood at most %.0f s (%s), now %s: %s\n", who == 2 ? "a loader, room ahead" : who ? "a loader" : "a parked truck", r.loads, worst, why.c_str(), RunName(r.st), r.why.c_str());
        CHECK(worst < 60 && (r.loads > 0 || r.st == Run::Blocked), "does not stand for ever with something behind it, saying nothing: %.0f s (%s)", worst, why.c_str());
        if (who == 2) CHECK(r.loads > 0, "with room ahead it goes forwards: %d loads", r.loads);
    }
}

// two trucks, a loader, a dump close by and no roads: they used to meet head-on and each wait for the other
static void TestTwoTrucks() {
    LoadClock lc;
    for (int ground = 0; ground < 2; ground++) for (int order = 0; order < 2; order++) for (double slip : {0.88, 1.0}) for (int still1 = 0; still1 < 3; still1++) {
        sim::World w; w.slip = slip; w.board.PlanOnOwnThread(false); lc.Watch(w); w.Add("large_loader_2", {0, -8}, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_2"}); if (still1) { w.loaders[0].still = true; w.m[0].p = {0, -3.5}; w.bucketSeconds = 2; }
        w.Add(order ? "hauler_3" : "hauler_2", {40, -30}, -90); w.Add(order ? "hauler_2" : "hauler_3", {56, -30}, -90); w.Add("dozer_1", {-30, 20}, 45);
        if (ground) { NavData d; d.grid = Land(300, Flat); w.board.SetNav(d); }
        if (still1 == 2) for (auto& m : w.m) m.glue = true, m.engineDelay = 1.4;
        w.Step(1.0 / 60); int job = (int)Cmd(w.board, R"({"op":"dig.here","loader":"large_loader_2","x":0,"z":0,"h":0})")["job"].Num(), dump = (int)Cmd(w.board, R"({"op":"place.set","kind":"dump","x":-60,"z":-60,"h":-135})")["id"].Num();
        char c[200]; snprintf(c, sizeof c, R"({"op":"job.set","id":%d,"dump":%d,"trucks":["hauler_2","hauler_3"]})", job, dump); Cmd(w.board, c); snprintf(c, sizeof c, R"({"op":"job.start","id":%d})", job); CHECK(Cmd(w.board, c)["ok"].Bool(), "start");
        double still = 0, worst = 0, clear = 1e9; std::string near; int dbg = getenv("FLEET_DBG") ? 1 : 0;
        for (int i = 0; i < 60 * 60 * 20; i++) {
            w.Step(1.0 / 60); bool any = false; for (auto& m : w.m) if (m.kind == Kind::Hauler && (std::fabs(m.v) > 0.1 || w.board.Runs().at(m.name).st == Run::Loading || m.bed > 0)) any = true;
            still = any ? 0 : still + 1.0 / 60; worst = std::max(worst, still); if (i % 6 == 0) { std::string who; double cl = w.MinClearance(&who); if (cl < clear) { clear = cl; near = who + " at " + std::to_string((int)w.t) + " s"; } }
            if (dbg && (still > 25 || (i > 60 * 400 && w.board.Runs().at("hauler_2").loads + w.board.Runs().at("hauler_3").loads < 4))) { dbg = 0; for (auto& kv : w.board.Runs()) { auto* x = w.Find(kv.first); printf("    t %.0f %s: %s, %s; at %.0f,%.0f h %.0f, s %.0f of %.0f by %s goal %d\n", w.t, kv.first.c_str(), RunName(kv.second.st), kv.second.why.c_str(), x->p.x, x->p.z, x->hf / DEG, kv.second.s, kv.second.path.Length(), kv.second.blockedBy.c_str(), kv.second.holdsGoal); for (auto& q : kv.second.path.pts) printf("%.0f,%.0f ", q.p.x, q.p.z); printf("\n"); } }
        }
        int loads = 0; for (auto& kv : w.board.Runs()) loads += kv.second.loads;
        printf("two trucks, no roads, ground %s, order %d, slip %.2f, loader %s: %d loads in 20 minutes, longest standstill %.0f s, closest %.2f m\n", ground ? "known" : "unknown", order, slip, still1 == 2 ? "stands, as in glue_test" : still1 ? "stands" : "moves", loads, worst, clear);
        CHECK(loads >= 12 && worst < 60, "no jam"); CHECK(clear > 0.4, "never touch: %.2f %s", clear, near.c_str());
    }
    lc.Print("two trucks");
}

// what stands beyond a route's end does not hold a truck up unless it is close to that end
static void TestBeyondEnd() {
    printf("something beyond the route's end\n");
    for (int ground = 0; ground < 2; ground++) for (const char* who : {"hauler_9", "truck_9", "excavator_9", "walker"}) for (double D : {10.0, 30.0, 140.0}) {
        sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {0, -80}, 0); bool person = !strcmp(who, "walker"); auto& o = w.Add(who, {0, D}, person ? 180 : 90); o.pause = 1e9;   // (hauler and truck stand across the line)
        if (ground) { NavData d; d.grid = Land(400, Flat); w.board.SetNav(d); } w.Step(1.0 / 60);
        CHECK(Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":0,"z":0,"h":0})")["ok"].Bool(), "goto"); Run e = Drive(w, "hauler_2", 90); auto* x = w.Find("hauler_2"); double off = Dist(x->p, {0, 0});
        if (person && D < 12) { printf("    someone %.0f m beyond it, ground %s: stops %.1f m before the end\n", D, ground ? "known" : "unknown", off); CHECK(Dist(x->p, w.Find(who)->p) > 12, "keeps its distance: %.1f", Dist(x->p, w.Find(who)->p)); w.Find(who)->p = {40, 0}; e = Drive(w, "hauler_2", 60); off = Dist(x->p, {0, 0}); CHECK(e == Run::Parked && off < 1.5, "goes on when they have gone"); }
        else CHECK(e == Run::Parked && off < 1.5, "%s %.0f m beyond the end, ground %d: %s, %.1f m off (%s)", who, D, ground, RunName(e), off, w.board.Runs().at("hauler_2").why.c_str());
    }
    for (double from : {25.0, 40.0, 60.0}) {   // someone walks to the place while the truck comes
        sim::World w; w.Add("hauler_2", {0, -60}, 0); auto& p = w.Add("walker", {0, from}, 180); p.walkTo = {0, 0}; w.Step(1.0 / 60); Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":0,"z":0,"h":0})"); double near = 1e9;
        for (int i = 0; i < 60 * 60; i++) { w.Step(1.0 / 60); auto *x = w.Find("hauler_2"), *q = w.Find("walker"); if (Dist(q->p, {0, 0}) < 0.5) q->pause = 1e9; if (std::fabs(x->v) > 0.2) near = std::min(near, Dist(x->p, q->p)); }
        printf("    someone walks there from %.0f m: never nearer than %.1f m to the moving truck\n", from, near); CHECK(near > 8, "%.1f m", near);
    }
}

// two pits 400 m apart without roads: five trucks on one of them, and a tightly parked row sent to both
static void TestPits() {
    LoadClock lc;
    for (int ground = 0; ground < 2; ground++) for (int row = 0; row < 3; row++) {
        sim::World w; w.board.PlanOnOwnThread(false); lc.Watch(w);
        w.Add("large_loader_2", {0, -8}, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_2"}); w.Add("large_loader_5", {400, -8}, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_5"});
        for (int i = 0; i < 5; i++) w.Add("hauler_" + std::to_string(row == 2 ? 6 - i : i + 2), {200.0, -60.0 - (row ? 13 : 30) * i}, 0);
        if (ground) { auto g = std::make_shared<NavGrid>(*Land(700, Flat)); g->x0 = -200; g->z0 = -500; NavData d; d.grid = g; w.board.SetNav(d); }
        w.Step(1.0 / 60); auto cmd = [&](const std::string& j) { Json c; Json::Parse(j, c); Json r = w.board.Command(c); CHECK(r["ok"].Bool(), "%s: %s", j.c_str(), r.Dump().c_str()); return r; }; auto N = [](int i) { return std::to_string(i); };
        int a = (int)cmd(R"({"op":"dig.here","loader":"large_loader_2","x":0,"z":0,"h":0})")["job"].Num(), b = (int)cmd(R"({"op":"dig.here","loader":"large_loader_5","x":400,"z":0,"h":0})")["job"].Num();
        int d1 = (int)cmd(R"({"op":"place.set","kind":"dump","x":-60,"z":-220,"h":-90})")["id"].Num(), d2 = (int)cmd(R"({"op":"place.set","kind":"dump","x":340,"z":-220,"h":-90})")["id"].Num();
        cmd("{\"op\":\"job.set\",\"id\":" + N(a) + ",\"dump\":" + N(d1) + "}"); cmd("{\"op\":\"job.set\",\"id\":" + N(b) + ",\"dump\":" + N(d2) + "}");
        for (int i = 0; i < 5; i++) cmd("{\"op\":\"job.set\",\"id\":" + N(row && i % 2 ? b : a) + ",\"addTruck\":\"hauler_" + N(i + 2) + "\"}");
        cmd("{\"op\":\"job.start\",\"id\":" + N(a) + "}"); if (row) cmd("{\"op\":\"job.start\",\"id\":" + N(b) + "}");
        double clear = 1e9; std::string near; std::map<std::string, int> idle; int least = 99, loads = 0;
        for (int i = 0; i < 60 * 60 * 25; i++) { w.Step(1.0 / 60); if (i % 10 == 0) { std::string who; double c = w.MinClearance(&who); if (c < clear) { clear = c; near = who + " at " + std::to_string((int)w.t) + " s"; } } }
        for (auto& kv : w.board.Runs()) { loads += kv.second.loads; least = std::min(least, kv.second.loads); }
        printf("two pits, no roads, ground %s, %s: %d loads in 25 minutes, the least by one truck %d, closest %.2f m (%s)\n", ground ? "known" : "unknown", row == 2 ? "a tight row, last one first" : row ? "a tight row" : "five on one pit", loads, least, clear, near.c_str());
        if (least < 2) for (auto& kv : w.board.Runs()) { auto* x = w.Find(kv.first); printf("    %s: %s, %s; at %.0f,%.0f h %.0f, s %.0f of %.0f, blocked by %s\n", kv.first.c_str(), RunName(kv.second.st), kv.second.why.c_str(), x->p.x, x->p.z, x->hf / DEG, kv.second.s, kv.second.path.Length(), kv.second.blockedBy.c_str()); }
        CHECK(least >= 2 && loads >= 15, "every truck hauls"); CHECK(clear > 0.3, "never touch: %.2f %s", clear, near.c_str());
    }
    lc.Print("two pits");
}

// a mine and a tip with nothing but one long one-lane road between them, both ways, in a cutting: no going round, no passing.
// bays: places beside it where the ground is wide enough for two
struct LaneCase { int trucks; double len; int bays; bool known, staked; double minutes = 60; };
static void LongLane(const std::vector<LaneCase>& cs) {
    const char* only = getenv("FLEET_LANE");
    for (size_t ci = 0; ci < cs.size(); ci++) {
        if (only && atoi(only) != (int)ci) continue;
        const LaneCase c = cs[ci]; const double X1 = -60, X0 = X1 - c.len, MIN = c.minutes;   // the road runs from X1 (the mine) west to X0 (the tip), with a bend in it
        auto line = [&](double x) { return 25 * std::sin((x - X1) / c.len * PI * 2); };
        auto bay = [&](double x) { for (int b = 1; b <= c.bays; b++) if (std::fabs(x - (X1 - c.len * b / (c.bays + 1))) < 32) return true; return false; };
        sim::World w; w.board.PlanOnOwnThread(false);
        static sim::World* logW; logW = &w; if (getenv("FLEET_LOG")) w.board.SetLog([](const char* s) { printf("      [%.0f] %s\n", logW->t, s); });
        w.Add("large_loader_2", {0, -8}, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_2"});
        for (int i = 0; i < c.trucks; i++) w.Add("hauler_" + std::to_string(i + 2), {20.0 + 16 * (i % 4), -45.0 - 16 * (i / 4)}, -90);
        std::vector<V2> pts; for (double x = X1; x >= X0 - 0.1; x -= 20) pts.push_back({x, line(x)});
        if (c.known) {
            auto g = std::make_shared<NavGrid>(); g->w = (int)(c.len + 300); g->h = 260; g->step = 1; g->x0 = X0 - 120; g->z0 = -130;
            for (int z = 0; z < g->h; z++) for (int x = 0; x < g->w; x++) {
                double X = g->x0 + x, Z = g->z0 + z, d = std::fabs(Z - line(X)); bool yard = X > X1 - 5 || X < X0 + 5; double half = bay(X) ? 8.5 : 4.2;
                g->y.push_back(yard ? 0.f : (float)Cl((d - half) * 2, 0, 12)); g->water.push_back(0);
            }
            NavData d; d.grid = g; if (c.staked) d.roads.push_back({"long", "Long road", pts}); w.board.SetNav(d);
        }
        w.Step(1.0 / 60); auto cmd = [&](const std::string& j) { Json q; Json::Parse(j, q); Json r = w.board.Command(q); CHECK(r["ok"].Bool(), "%s: %s", j.c_str(), r.Dump().c_str()); return r; }; auto N = [](double i) { char b[40]; snprintf(b, sizeof b, "%g", i); return std::string(b); };
        if (!c.staked) { std::string q; for (auto& p : pts) q += (q.empty() ? "[" : ",[") + N(p.x) + "," + N(p.z) + "]"; cmd("{\"op\":\"road.set\",\"name\":\"Long road\",\"oneLane\":true,\"pts\":[" + q + "]}"); }
        int a = (int)cmd(R"({"op":"dig.here","loader":"large_loader_2","x":0,"z":0,"h":0})")["job"].Num(), t = (int)cmd("{\"op\":\"place.set\",\"kind\":\"dump\",\"x\":" + N(X0 - 70) + ",\"z\":40,\"h\":0}")["id"].Num();
        std::string q; for (int i = 0; i < c.trucks; i++) q += (i ? ",\"hauler_" : "\"hauler_") + N(i + 2) + "\""; cmd("{\"op\":\"job.set\",\"id\":" + N(a) + ",\"dump\":" + N(t) + ",\"buckets\":2,\"trucks\":[" + q + "]}"); cmd("{\"op\":\"job.start\",\"id\":" + N(a) + "}");
        double clear = 1e9, quiet = 0, worst = 0, worstAt = 0; std::string near; int both = 0, most = 0, stuck = 0, total = 0; std::set<std::string> seen; bool said = false;
        for (int i = 0; i < 60 * 60 * MIN; i++) {
            w.Step(1.0 / 60); if (i % 10) continue;
            std::string who; double cl = w.MinClearance(&who); if (cl < clear) { clear = cl; near = who + " at " + std::to_string((int)w.t) + " s"; }
            bool moving = false; std::vector<std::pair<double, int>> on; int in = 0;
            for (auto& x : w.m) if (x.kind == Kind::Hauler) { if (std::fabs(x.v) > 0.3) moving = true; if (x.p.x < X1 - 15 && x.p.x > X0 + 15 && std::fabs(x.p.z - line(x.p.x)) < 12) { in++; if (!bay(x.p.x)) on.push_back({x.p.x, Dir(x.hf).x < 0 ? -1 : 1}); } }
            most = std::max(most, in); std::sort(on.begin(), on.end());
            for (size_t k = 0; k + 1 < on.size(); k++) if (on[k].second > 0 && on[k + 1].second < 0) { bool between = false; for (double x = on[k].first; x < on[k + 1].first; x += 4) between |= bay(x); if (!between) { both++; if (getenv("FLEET_LOG") && both % 200 == 1) { printf("      [%.0f] nose to nose:", w.t); for (auto& o : on) printf(" %.0f(%+d)", o.first, o.second); printf("\n"); } } }   // nose to nose with no bay between them
            if (getenv("FLEET_LOG")) {   // the one-lane locks as they change, and the spans of each new route
                static std::string lastSec; Json st; Json::Parse(w.board.State(false), st); std::string now = st["sections"].Dump();
                if (now != lastSec) { lastSec = now; printf("      [%.0f] locks %s\n", w.t, now.c_str()); }
                static std::map<std::string, std::string> lastSp;
                for (auto& kv : w.board.Runs()) { std::string d; for (auto& sp : kv.second.path.spans) { char b[80]; snprintf(b, sizeof b, "sec %d in %d %.0f-%.0f; ", sp.sec, sp.entry, sp.s0, sp.s1); d += b; } if (d != lastSp[kv.first]) { lastSp[kv.first] = d; printf("      [%.0f] %s spans %s(len %.0f)\n", w.t, kv.first.c_str(), d.c_str(), kv.second.path.Length()); } }
            }
            if (getenv("FLEET_LOG") && atoi(getenv("FLEET_LOG")) > 1 && i % 300 == 0) for (auto& kv : w.board.Runs()) { auto* x = w.Find(kv.first); printf("      [%.0f] %s: %s | %s; at %.0f,%.0f h %.0f v %.1f, s %.0f of %.0f, by '%s' held %zu\n", w.t, kv.first.c_str(), RunName(kv.second.st), kv.second.why.c_str(), x->p.x, x->p.z, x->hf / DEG, x->v, kv.second.s, kv.second.path.Length(), kv.second.blockedBy.c_str(), kv.second.held.size()); }
            quiet = moving ? 0 : quiet + 10 / 60.0; if (quiet > worst) worst = quiet, worstAt = w.t;
            for (auto& kv : w.board.Runs()) if (kv.second.st == Run::Blocked && seen.insert(kv.first).second) { stuck++; printf("    blocked: %s at %.0f s: %s\n", kv.first.c_str(), w.t, kv.second.why.c_str()); }
            if (quiet > 180 && !said) { said = true; printf("    JAM at %.0f s\n", w.t); for (auto& kv : w.board.Runs()) { auto* x = w.Find(kv.first); printf("      %s: %s, %s; at %.0f,%.0f h %.0f, s %.0f of %.0f, blocked by '%s'\n", kv.first.c_str(), RunName(kv.second.st), (kv.second.why + " | " + kv.second.waitingFor).c_str(), x->p.x, x->p.z, x->hf / DEG, kv.second.s, kv.second.path.Length(), kv.second.blockedBy.c_str()); printf("        sPlan %.0f resvHold %.0f for '%s', backing %d backingIn %d turn %zu ask %d planning %d holdsGoal %d leaving %d v %.2f\n", kv.second.sPlan, kv.second.resvHold > 1e17 ? -1.0 : kv.second.resvHold, kv.second.resvFor.c_str(), (int)kv.second.backing, (int)kv.second.backingIn, kv.second.path.turn.size(), (int)kv.second.ask, (int)kv.second.planning, (int)kv.second.holdsGoal, kv.second.leaving, x->v); } }
        }
        int least = 99; for (auto& kv : w.board.Runs()) { total += kv.second.loads; least = std::min(least, kv.second.loads); }
        printf("long one-lane road %zu: %d trucks, %.0f m, %d bays, ground %s, %s: %d loads an hour, the least by one truck %d, up to %d on the road at once, all still for at most %.0f s (at %.0f), closest %.2f m (%s)\n", ci, c.trucks, c.len, c.bays, c.known ? "known" : "unknown", c.staked ? "grade sticks" : "drawn", total, least, most, worst, worstAt, clear, near.c_str());
        CHECK(least >= 2, "every truck hauls: %d", least); CHECK(clear > 0.3, "never touch: %.2f m, %s", clear, near.c_str()); CHECK(!both && !stuck && worst < 120, "%d nose to nose, %d stuck, all still for %.0f s", both, stuck, worst);
    }
}
static void TestLongLane() { LongLane({{2, 600, 0, true, true}, {3, 600, 0, true, true}, {4, 600, 0, true, true}, {4, 600, 0, false, false}, {4, 1000, 0, true, true}, {3, 1000, 0, true, false}, {4, 1000, 2, true, true}, {4, 300, 0, true, false}}); }

// ---- one-lane roads in harder layouts (FLEET_ONLY=lanelayouts, FLEET_LAYOUT=<a name's start> for some of them)
// Each site is level ground where `open` says (strips along lines, boxes) and steep banks everywhere else: in the cuttings
// there is no going round and no passing. The same checks as the long road: no contact, never nose to nose on a one-lane
// stretch, never all still for 2 minutes, every truck hauls.
// time at the dump: from when the truck comes within 40 m of where it tips (on its way there) until it is 40 m off again on its way back,
// sampled once a second. Backing in, lining up, creeping, the body up and down: all of it (the tip's own place is where it stood to tip)
struct DumpDwell {
    struct T { std::vector<std::pair<double, V2>> way; V2 tipAt; bool tipped = false; double gone = -1; fb::Run last = fb::Run::Idle; };
    std::map<std::string, T> t; std::vector<double> d;
    void Tick(sim::World& w) {
        for (auto& kv : w.board.Runs()) {
            auto* x = w.Find(kv.first); if (!x) continue; T& q = t[kv.first]; const fb::Run st = kv.second.st;
            if (st == fb::Run::ToDump && q.last != fb::Run::ToDump && !q.tipped) q.way.clear();
            if (st == fb::Run::ToDump || st == fb::Run::Tipping || st == fb::Run::Lowering) q.way.push_back({w.t, x->p});
            if (st == fb::Run::Tipping && !q.tipped) { q.tipped = true; q.tipAt = x->p; }
            if (q.tipped && st != fb::Run::Tipping && st != fb::Run::Lowering && (Dist(x->p, q.tipAt) > 40 || st == fb::Run::Loading)) {
                double t0 = w.t; for (size_t i = q.way.size(); i-- > 0;) { if (Dist(q.way[i].second, q.tipAt) > 40) break; t0 = q.way[i].first; }
                d.push_back(w.t - t0); q.tipped = false; q.way.clear();
            }
            q.last = st;
        }
    }
    void Print(const char* what) const {
        if (d.empty()) { printf("    at the dump (%s): no tips\n", what); return; }
        std::vector<double> s = d; std::sort(s.begin(), s.end()); double m = 0; for (double v : s) m += v; m /= s.size();
        printf("    at the dump (%s): %zu tips, mean %.1f s, median %.1f s, max %.1f s\n", what, s.size(), m, s[s.size() / 2], s.back());
    }
};
namespace lay {
struct Area { std::vector<V2> pts; double half = 0; bool box = false; };   // a strip `half` wide each side of a line (one point: a disc); box: two corners
static Area Strip(std::vector<V2> p, double half) { return Area{p, half, false}; }
static Area Box(V2 a, V2 b) { return Area{{a, b}, 0, true}; }
static double Out(const Area& a, V2 p) {   // metres outside it (< 0: inside)
    if (a.box) return std::max(std::max(a.pts[0].x - p.x, p.x - a.pts[1].x), std::max(a.pts[0].z - p.z, p.z - a.pts[1].z));
    double d = a.pts.size() == 1 ? Dist(p, a.pts[0]) : 1e9;
    for (size_t i = 0; i + 1 < a.pts.size(); i++) d = std::min(d, Dist(p, a.pts[i] + (a.pts[i + 1] - a.pts[i]) * SegT(a.pts[i], a.pts[i + 1], p)));
    return d - a.half;
}
static std::vector<V2> Line(V2 a, V2 b, double step = 20) { int k = std::max(1, (int)std::ceil(Dist(a, b) / step)); std::vector<V2> p; for (int i = 0; i <= k; i++) p.push_back(a + (b - a) * ((double)i / k)); return p; }
struct Scene {
    std::string name; double minutes = 20, watchFrom = 0, checkFrom = 0; int minLoads = 2;   // nose to nose counted from watchFrom; standstills and stuck trucks from checkFrom
    std::vector<Area> open;
    struct R { std::vector<V2> pts; int lanes = 0; }; std::vector<R> roads;   // grade-stick roads; lanes 0: from the ground
    std::vector<std::vector<V2>> lanes; std::vector<Area> passing;           // the one-lane stretches watched, and where two may meet on them
    std::function<void(sim::World&)> setup;                                  // machines, places, jobs (after the first tick)
    std::function<void(sim::World&, int)> during;                            // what happens while they work: each second
    std::vector<std::string> trucks;
    bool report = false;                                                     // a benchmark: the end-of-run line only, no checks (it does its own, in after)
    std::function<void(sim::World&)> after;                                  // at the end, the world as it is then
};
static Json Do(sim::World& w, const std::string& j) { Json q; Json::Parse(j, q); Json r = w.board.Command(q); CHECK(r["ok"].Bool(), "%s: %s", j.c_str(), r.Dump().c_str()); return r; }
static std::string N(double i) { char b[40]; snprintf(b, sizeof b, "%g", i); return b; }
// a loader digging at `dig` facing hDeg, its load place across the dig line 17 m back, and a job to `dump`, started
static int StartJob(sim::World& w, const std::string& loader, V2 dig, double hDeg, V2 dump, double dumpDeg, const std::vector<std::string>& trucks) {
    const double h = hDeg * DEG; w.Add(loader, dig - Dir(h) * 8, hDeg); w.loaders.push_back(sim::FakeLoader{loader});
    V2 lp = dig - Dir(h) * 17 + Left(h) * 4.8;
    int job = (int)Do(w, "{\"op\":\"job.set\",\"loader\":\"" + loader + "\"}")["id"].Num();
    int d = (int)Do(w, "{\"op\":\"place.set\",\"kind\":\"dig\",\"x\":" + N(dig.x) + ",\"z\":" + N(dig.z) + ",\"h\":" + N(hDeg) + "}")["id"].Num();
    int l = (int)Do(w, "{\"op\":\"place.set\",\"kind\":\"load\",\"x\":" + N(lp.x) + ",\"z\":" + N(lp.z) + ",\"h\":" + N(hDeg + 90) + "}")["id"].Num();
    int t = (int)Do(w, "{\"op\":\"place.set\",\"kind\":\"dump\",\"x\":" + N(dump.x) + ",\"z\":" + N(dump.z) + ",\"h\":" + N(dumpDeg) + "}")["id"].Num();
    std::string q; for (auto& s : trucks) q += (q.empty() ? "\"" : ",\"") + s + "\"";
    Do(w, "{\"op\":\"job.set\",\"id\":" + N(job) + ",\"dig\":" + N(d) + ",\"load\":" + N(l) + ",\"dump\":" + N(t) + ",\"buckets\":2,\"trucks\":[" + q + "]}");
    Do(w, "{\"op\":\"job.start\",\"id\":" + N(job) + "}"); return job;
}
static void RunScene(const Scene& S) {
    sim::World w; w.board.PlanOnOwnThread(false); LoadClock lc; lc.Watch(w);
    static sim::World* logW; logW = &w; if (getenv("FLEET_LOG")) w.board.SetLog([](const char* s) { printf("      [%.0f] %s\n", logW->t, s); });
    double x0 = 1e9, z0 = 1e9, x1 = -1e9, z1 = -1e9;
    for (auto& a : S.open) for (V2 p : a.pts) { x0 = std::min(x0, p.x - a.half); z0 = std::min(z0, p.z - a.half); x1 = std::max(x1, p.x + a.half); z1 = std::max(z1, p.z + a.half); }
    auto g = std::make_shared<NavGrid>(); g->step = 1; g->x0 = std::floor(x0 - 30); g->z0 = std::floor(z0 - 30); g->w = (int)(x1 - x0 + 60); g->h = (int)(z1 - z0 + 60);
    std::vector<char> lane((size_t)g->w * g->h, 0);   // the watched one-lane stretches, as a map
    for (int z = 0; z < g->h; z++) for (int x = 0; x < g->w; x++) {
        V2 p{g->x0 + x, g->z0 + z}; double d = 1e9; for (auto& a : S.open) d = std::min(d, Out(a, p));
        g->y.push_back((float)Cl(d * 2, 0, 12)); g->water.push_back(0);
        double l = 1e9; for (auto& q : S.lanes) l = std::min(l, Out(Area{q, 0}, p)); bool pass = false; for (auto& a : S.passing) pass |= Out(a, p) < 1;
        lane[(size_t)z * g->w + x] = l < 6 && !pass;
    }
    auto onLane = [&](V2 p) { int x = (int)std::lround(p.x - g->x0), z = (int)std::lround(p.z - g->z0); return x >= 0 && z >= 0 && x < g->w && z < g->h && lane[(size_t)z * g->w + x]; };
    NavData d; d.grid = g; for (size_t i = 0; i < S.roads.size(); i++) d.roads.push_back({"r" + N(i), "Road " + N(i + 1), S.roads[i].pts}); w.board.SetNav(d);
    w.Step(1.0 / 60);
    for (size_t i = 0; i < S.roads.size(); i++) if (S.roads[i].lanes) Do(w, "{\"op\":\"road.set\",\"id\":" + N(-(double)(i + 1)) + ",\"oneLane\":" + (S.roads[i].lanes == 1 ? "true" : "false") + "}");
    S.setup(w);
    if (getenv("FLEET_SECS")) {   // the roads as the board has them: each stretch's one-lane section (two: room to pass), run by run
        for (int k = 0; k < 200 && !w.board.TheNet(); k++) w.Step(1.0 / 60);
        if (const Net* n = w.board.TheNet()) for (size_t r = 0; r < S.roads.size() && r < n->info.size(); r++) {
            const auto& P = S.roads[r].pts; const auto& secs = n->info[r].secs; printf("    road %zu:", r + 1); int last = -9; double L = 0; V2 from{};
            auto say = [&] { if (last != -9) printf(" [%s %.0f m from %.0f,%.0f]", last < 0 ? "two" : ("sec " + N(last)).c_str(), L, from.x, from.z); };
            for (size_t i = 0; i + 1 < P.size() && i < secs.size(); i++) { if (secs[i] != last) { say(); last = secs[i]; L = 0; from = P[i]; } L += Dist(P[i], P[i + 1]); }
            say(); printf("\n");
        }
        if (const Net* n = w.board.TheNet()) for (auto& h : n->hints) printf("    road %d, section %d: %.0f m of one lane; a passing place beside %.1f,%.1f (its middle at %.1f,%.1f) would make it %.0f m and %.0f m (ground %.2f m off level there)\n", h.road + 1, h.sec, h.len, h.at.x, h.at.z, h.p.x, h.p.z, h.a, h.b, h.work);
    }
    if (getenv("FLEET_UNWEIGHED")) for (auto& n : S.trucks) if (auto* x = w.Find(n)) x->kgHidden = true;   // as the delivered haulers live: the board cannot weigh them
    double clear = 1e9, quiet = 0, worst = 0, worstAt = 0; std::string near; int both = 0, stuck = 0, onLaneWait = 0; std::set<std::string> seen; bool said = false; DumpDwell dwell;
    for (int i = 0; i < 60 * 60 * S.minutes; i++) {
        w.Step(1.0 / 60);
        if (i % 60 == 0) dwell.Tick(w);
        if (i % 60 == 0 && S.during) S.during(w, i / 60);
        if (i % 10) continue;
        std::string who; double cl = w.MinClearance(&who); if (cl < clear) { clear = cl; near = who + " at " + std::to_string((int)w.t) + " s"; }
        bool moving = false; for (auto& n : S.trucks) if (auto* x = w.Find(n); x && std::fabs(x->v) > 0.3) moving = true;
        // nose to nose: both on a one-lane stretch, and each one's way on along it runs through where the other stands
        if (w.t >= S.watchFrom && i % 60 == 0) {
            auto through = [&](const TruckRun& r, V2 other) {
                const auto& P = r.path.pts;
                for (size_t k = 0; k + 1 < P.size(); k++) {
                    if (P[k].s > r.s + 600) break;
                    if (P[k + 1].s < r.s) continue;
                    for (double s = std::max(P[k].s, r.s); s < P[k + 1].s; s += 2) {
                        V2 q = P[k].p + (P[k + 1].p - P[k].p) * ((s - P[k].s) / std::max(1e-6, P[k + 1].s - P[k].s));
                        if (Dist(q, other) < 3.5) return true;
                        if (s > r.s + 6 && !onLane(q)) return false;
                    }
                }
                return false;
            };
            for (auto& a : w.board.Runs()) for (auto& b : w.board.Runs()) {
                if (a.first >= b.first) continue;
                const TruckRun &A = a.second, &B = b.second; auto *pa = w.Find(a.first), *pb = w.Find(b.first);
                auto going = [](const TruckRun& r) { return r.controlling && !r.ask && !r.planning && !r.path.pts.empty() && (r.st == fb::Run::ToLoad || r.st == fb::Run::ToDump || r.st == fb::Run::ToPark); };
                if (!pa || !pb || !going(A) || !going(B) || !onLane(pa->p) || !onLane(pb->p)) continue;
                if (through(A, pb->p) && through(B, pa->p)) { both++; if (getenv("FLEET_LOG") && both % 20 == 1) printf("      [%.0f] nose to nose: %s at %.0f,%.0f and %s at %.0f,%.0f\n", w.t, a.first.c_str(), pa->p.x, pa->p.z, b.first.c_str(), pb->p.x, pb->p.z); }
            }
        }
        if (getenv("FLEET_LOG")) {   // the one-lane locks as they change, and the spans of each new route
            static std::string lastSec; Json st; Json::Parse(w.board.State(false), st); std::string now = st["sections"].Dump();
            if (now != lastSec) { lastSec = now; printf("      [%.0f] locks %s\n", w.t, now.c_str()); }
            static std::map<std::string, std::string> lastSp;
            for (auto& kv : w.board.Runs()) { std::string sp; for (auto& q : kv.second.path.spans) { char b[80]; snprintf(b, sizeof b, "sec %d in %d %.0f-%.0f; ", q.sec, q.entry, q.s0, q.s1); sp += b; } if (sp != lastSp[kv.first]) { lastSp[kv.first] = sp; printf("      [%.0f] %s spans %s(len %.0f)\n", w.t, kv.first.c_str(), sp.c_str(), kv.second.path.Length()); } }
            if (atoi(getenv("FLEET_LOG")) > 1 && i % 300 == 0) for (auto& kv : w.board.Runs()) { auto* x = w.Find(kv.first); printf("      [%.0f] %s: %s | %s; at %.0f,%.0f h %.0f v %.1f, s %.0f of %.0f, by '%s' held %zu\n", w.t, kv.first.c_str(), RunName(kv.second.st), kv.second.why.c_str(), x->p.x, x->p.z, x->hf / DEG, x->v, kv.second.s, kv.second.path.Length(), kv.second.blockedBy.c_str(), kv.second.held.size()); }
        }
        if (i % 60 == 0) for (auto& kv : w.board.Runs()) {   // a truck that stands still never means to wait on a one-lane road it has yet to go onto
            const TruckRun& r = kv.second; auto* x = w.Find(kv.first); if (!x || std::fabs(x->v) > 0.3 || !r.controlling || r.ask || r.planning || r.sPlan < 0 || r.queueFor) continue;
            if (!(r.st == fb::Run::ToLoad || r.st == fb::Run::ToDump)) continue;
            for (auto& q : r.path.spans) if (r.s < q.s0 - 1 && r.sPlan > q.s0 + 1 && r.sPlan < q.s1 && !r.held.count(q.sec)) { onLaneWait++; if (onLaneWait < 4) printf("    waits on a one-lane road it is not on: %s at %.0f s, s %.0f, means to stop at %.0f, the road %.0f-%.0f\n", kv.first.c_str(), w.t, r.s, r.sPlan, q.s0, q.s1); }
        }
        if (w.t < S.checkFrom) continue;
        quiet = moving ? 0 : quiet + 10 / 60.0; if (quiet > worst) worst = quiet, worstAt = w.t;
        for (auto& kv : w.board.Runs()) if (kv.second.st == fb::Run::Blocked && seen.insert(kv.first).second) { stuck++; printf("    blocked: %s at %.0f s: %s\n", kv.first.c_str(), w.t, kv.second.why.c_str()); }
        if (quiet > 180 && !said) { said = true; printf("    JAM at %.0f s\n", w.t); for (auto& kv : w.board.Runs()) { auto* x = w.Find(kv.first); printf("      %s: %s, %s; at %.0f,%.0f h %.0f, s %.0f of %.0f, blocked by '%s'\n", kv.first.c_str(), RunName(kv.second.st), (kv.second.why + " | " + kv.second.waitingFor).c_str(), x->p.x, x->p.z, x->hf / DEG, kv.second.s, kv.second.path.Length(), kv.second.blockedBy.c_str()); printf("        sPlan %.0f resvHold %.0f for '%s', backing %d backingIn %d turn %zu ask %d planning %d holdsGoal %d leaving %d v %.2f\n", kv.second.sPlan, kv.second.resvHold > 1e17 ? -1.0 : kv.second.resvHold, kv.second.resvFor.c_str(), (int)kv.second.backing, (int)kv.second.backingIn, kv.second.path.turn.size(), (int)kv.second.ask, (int)kv.second.planning, (int)kv.second.holdsGoal, kv.second.leaving, x->v); } }
    }
    int least = 99, total = 0; std::string per; for (auto& n : S.trucks) { auto it = w.board.Runs().find(n); int l = it == w.board.Runs().end() ? 0 : it->second.loads; total += l; least = std::min(least, l); per += " " + N(l); }
    dwell.Print(S.name.c_str());
    printf("%s: %d loads in %.0f minutes (%s), all still for at most %.0f s (at %.0f), %d nose to nose, %d stuck, closest %.2f m (%s)\n", S.name.c_str(), total, S.minutes, per.c_str() + 1, worst, worstAt, both, stuck, clear, near.c_str());
    if (S.after) S.after(w);
    if (S.report) return;
    CHECK(!onLaneWait, "no wait on a one-lane road not yet gone onto: %d", onLaneWait);
    lc.Print(S.name.substr(0, S.name.find(':')));
    CHECK(least >= S.minLoads, "every truck hauls: %d", least); CHECK(clear > 0.3, "never touch: %.2f m, %s", clear, near.c_str()); CHECK(!both && !stuck && worst < 120, "%d nose to nose, %d stuck, all still for %.0f s", both, stuck, worst);
}
}  // namespace lay

// NE-ORE's ground and roads (16 Dec, as the game has them): the open strips, the game's joins, the passing places, the pit and the dump yard
static void NeOreGround(lay::Scene& S, bool boardLanes) {
    using namespace lay;
    const std::vector<std::vector<V2>> R = {
    // Road 3 (game)
    {{354.9, -605.0}, {346.0, -577.0}, {387.6, -549.8}, {367.0, -557.3}, {358.8, -533.7}, {359.2, -526.0}, {363.6, -515.1}, {365.7, -514.6}, {393.2, -519.7}, {400.6, -512.2}, {395.3, -506.7}, {412.0, -497.1}, {422.3, -467.1}, {421.7, -456.4}, {419.6, -449.7}, {414.1, -444.6}, {408.7, -441.7}, {388.1, -430.1}, {381.3, -424.5}, {373.2, -418.1}, {361.3, -408.2}, {352.6, -400.3}, {344.2, -391.0}, {338.4, -382.9}, {333.3, -369.4}, {327.5, -359.2}, {317.5, -348.2}, {310.4, -338.9}, {303.2, -328.7}, {298.1, -321.5}, {294.7, -314.4}, {292.9, -306.8}, {292.2, -301.1}, {293.0, -293.3}, {301.9, -281.8}, {305.9, -277.9}, {309.4, -274.3}, {313.8, -268.1}, {319.2, -257.6}, {318.6, -243.3}, {317.5, -234.2}, {311.1, -221.2}, {301.4, -210.8}, {290.4, -211.2}, {285.4, -210.0}, {280.7, -204.8}, {284.5, -195.3}, {287.4, -193.1}, {291.3, -190.9}, {295.8, -188.1}, {305.9, -180.9}, {309.5, -172.8}, {312.2, -167.2}, {316.1, -159.3}, {323.1, -141.0}, {321.6, -129.2}, {316.8, -119.1}, {312.0, -106.6}, {306.5, -95.9}, {300.7, -85.5}, {293.8, -72.8}, {286.7, -60.0}, {282.4, -53.6}, {276.0, -43.3}, {272.6, -36.4}, {270.0, -29.4}, {269.7, -21.9}, {271.3, -14.6}, {273.9, -6.8}, {275.2, 0.4}, {274.2, 9.4}, {266.8, 22.4}, {262.9, 37.7}, {262.6, 49.7}, {263.5, 65.0}, {263.3, 74.1}, {260.8, 82.0}, {257.1, 90.3}, {251.0, 98.1}, {244.7, 105.0}, {239.1, 111.0}, {236.6, 118.1}},
    // Road 4 (game)
    {{234.9, 123.9}, {238.0, 129.8}, {242.6, 131.1}, {245.4, 131.8}, {256.7, 133.3}, {261.7, 132.5}, {267.4, 130.2}, {283.2, 121.1}, {294.7, 119.8}, {304.0, 118.0}, {315.0, 113.3}, {321.6, 111.5}, {328.5, 114.2}, {334.2, 121.1}, {341.1, 130.0}, {346.1, 137.1}, {351.0, 144.4}, {356.2, 150.9}, {361.2, 157.3}, {367.3, 165.3}, {370.0, 172.4}},
    // Road 1 (board)
    {{334.2, 121.1}, {370.3, 168.9}, {368.5, 175.9}},
    // Road 2 (board)
    {{242.3, 104.7}, {249.3, 100.9}, {259.9, 92.1}, {263.1, 79.8}, {265.7, 64.7}, {264.0, 48.5}, {263.1, 38.1}, {264.6, 29.3}, {272.3, 14.7}},
    // Road 3 (board)
    {{292.3, -210.5}, {300.4, -207.2}},
    };
    for (size_t i = 0; i < R.size(); i++) { S.open.push_back(Strip(R[i], 4.2)); S.roads.push_back({R[i], boardLanes && i >= 2 ? 1 : 0}); }   // (boardLanes: the board's own roads marked one-lane, as in the live plan)
    const std::vector<std::vector<V2>> J = {{{373.9, -554.8}, {365.0, -551.4}}, {{236.6, 118.1}, {234.9, 123.9}}, {{370.9, -529.3}, {359.1, -528.5}}, {{354.7, -545.1}, {361.9, -542.6}}, {{400.6, -512.2}, {406.5, -500.3}}, {{131.3, -4.2}, {124.1, -5.9}, {120.1, -1.9}, {118.9, 2.5}}, {{154.2, -5.2}, {163.4, -2.4}}, {{249.2, -22.9}, {269.7, -21.9}}, {{407.8, -531.6}, {408.1, -519.9}, {406.1, -517.9}, {400.6, -512.2}}, {{348.2, -584.0}, {354.1, -563.9}, {358.1, -555.9}, {362.1, -551.9}, {365.0, -551.4}}, {{-104.2, -178.9}, {-96.1, -174.2}}};   // the game's joins between roads
    for (auto& j : J) S.open.push_back(Strip(j, 4.2));
    S.open.push_back(Strip({{306, -96}, {276, -43}}, 8.5)); S.open.push_back(Strip({{262, 132}, {304, 118}}, 8.5));   // where two can pass
    S.open.push_back(lay::Box({345, -560}, {425, -500})); S.open.push_back(lay::Box({300, 168}, {378, 216}));               // the pit and the dump yard
}
// ---- Kyle's NE-ORE haul (16 Dec), its roads as the game has them: Load 1 at the end of a 526 m one-lane stretch (no passing
// place on it), the dump 730 m away. One truck is loaded while the next comes: that one must not wait its turn back at the dump
// or before the long stretch, but come on to the yard by the load place (FLEET_ONLY=valley)
static void TestValleyWaitAt(bool floor, bool bay = false);
// bay (FLEET_ONLY=valleybay): the same with a lay-by where the board proposes one for that stretch, beside 292,-301 (its middle): 30 m
// of level ground on the east side of the road. The stretch is two of 250 m then, and a truck going in passes one coming out there
static void TestValleyWait(bool bay = false) {
    const char* only = getenv("FLEET_LAYOUT");
    if (!only || strcmp(only, "floor")) TestValleyWaitAt(false, bay);
    if (!only || !strcmp(only, "floor")) TestValleyWaitAt(true, bay);   // (Load 1 as it is live now: on the pit floor, 18 m in from the mouth)
}
static void TestValleyWaitAt(bool floor, bool bay) {
    using namespace lay; Scene S; S.name = floor ? "valley floor: NE-ORE, Load 1 on the pit floor" : "valley: NE-ORE, a 526 m one-lane stretch to the load"; if (bay) S.name += ", with a lay-by half way along it"; S.minutes = 40; S.checkFrom = 60;
    NeOreGround(S, false);
    if (bay) S.open.push_back(Strip({{297.0, -312}, {296.4, -301}, {297.4, -290}}, 6.5));
    S.trucks = {"hauler_2", "hauler_3", "hauler_4"}; const int more = getenv("FLEET_TRUCKS") ? atoi(getenv("FLEET_TRUCKS")) - 3 : 0;   // (FLEET_TRUCKS=5: what more trucks would haul)
    for (int i = 0; i < more; i++) S.trucks.push_back("hauler_" + N(5 + i));
    S.setup = [&](sim::World& w) {
        if (floor) w.Add("large_loader_3", {375.2, -525}, 0); else w.Add("large_loader_3", {389, -525}, -151); w.loaders.push_back(sim::FakeLoader{"large_loader_3"}); if (getenv("FLEET_BUCKET")) w.bucketSeconds = atof(getenv("FLEET_BUCKET"));
        for (size_t i = 0; i < S.trucks.size(); i++) w.Add(S.trucks[i], {330.0 + 14 * (i % 3), 196.0 - 9 * (i / 3)}, 90);
        int job = (int)Do(w, R"({"op":"job.set","loader":"large_loader_3"})")["id"].Num();
        int d = (int)Do(w, floor ? R"({"op":"place.set","kind":"dig","x":375.2,"z":-517,"h":0})" : R"({"op":"place.set","kind":"dig","x":382.1,"z":-537.3,"h":-150.8})")["id"].Num();
        int l = (int)Do(w, floor ? R"({"op":"place.set","kind":"load","x":380,"z":-534,"h":90})" : R"({"op":"place.set","kind":"load","x":364.8,"z":-521.7,"h":-134.1})")["id"].Num();
        int t = (int)Do(w, R"({"op":"place.set","kind":"dump","x":314.4,"z":204.4,"h":93.4})")["id"].Num();
        Do(w, R"({"op":"job.set","id":)" + N(job) + R"(,"dig":)" + N(d) + R"(,"load":)" + N(l) + R"(,"dump":)" + N(t) + R"(,"buckets":3,"trucks":[)" + [&] { std::string q; for (auto& k : S.trucks) q += (q.empty() ? "\"" : ",\"") + k + "\""; return q; }() + "]}");
        if (const char* ws = getenv("FLEET_WAITSPOT")) Do(w, R"({"op":"place.set","id":)" + N(l) + R"(,"waits":[[)" + ws + "]]}");   // (FLEET_WAITSPOT="x,z,h": a waiting spot for Load 1, board_wait.cpp)
        Do(w, R"({"op":"job.start","id":)" + N(job) + "}");
    };
    static double far, farS, emptyFar, queued, atStand; static std::string farWho; far = farS = emptyFar = queued = atStand = 0; farWho.clear(); static int loads, longest, met; loads = longest = met = 0;
    S.during = [](sim::World& w, int) {   // standing still for its turn at the place: how far off, by the way it goes
        loads = 0; for (auto& kv : w.board.Runs()) loads += kv.second.loads;
        if (const Net* n = w.board.TheNet()) { std::vector<double> L(n->nSec, 0); for (auto& e : n->edges) if (e.sec >= 0) L[e.sec] += e.len; longest = 0; for (double l : L) longest = std::max(longest, (int)l); }
        { int to = 0, from = 0; for (auto& kv : w.board.Runs()) if (auto* x = w.Find(kv.first); x && Dist(x->p, {295, -301}) < 18) (kv.second.st == fb::Run::ToLoad ? to : from)++; if (to && from) met++; }   // one going in and one coming out, side by side in the lay-by
        for (auto& kv : w.board.Runs()) {
            const TruckRun& r = kv.second; auto* x = w.Find(kv.first);
            // empty and standing still, for whatever reason, more than 150 m short of the load place (the yard is ~60 m across)
            if (x && std::fabs(x->v) < 0.3 && r.st == fb::Run::ToLoad && !r.path.pts.empty() && r.s >= 30 && r.path.Length() - r.s > 150) {
                emptyFar += 1; }
            if (x && std::fabs(x->v) < 0.3 && r.st == fb::Run::ToLoad && !r.path.pts.empty() && r.path.Length() - r.s < 150 && r.path.Length() - r.s > 8) queued += 1;
            if (x && std::fabs(x->v) < 0.3 && r.st == fb::Run::ToLoad && r.queueFor && !r.path.pts.empty() && r.path.Length() - r.s < 2) atStand += 1;   // at the stand by the place (QueueStand)
            if (!x || std::fabs(x->v) > 0.3 || r.waitingFor.rfind("waiting its turn", 0) != 0 || r.path.pts.empty()) continue;
            const double left = r.path.Length() - r.s;
            if (r.s < 30) continue;   // (still at the place it has just left: it waits there for the one-lane road, not part way)
            {   // (behind the one whose turn it is, standing no nearer than it, it could not have come any closer)
                auto a = r.waitingFor.find('('), b = r.waitingFor.find(" is there)"); if (a != std::string::npos && b != std::string::npos && b > a) {
                    auto h = w.board.Runs().find(r.waitingFor.substr(a + 1, b - a - 1));
                    if (h != w.board.Runs().end() && !h->second.path.pts.empty() && (h->second.st == fb::Run::ToLoad || h->second.st == fb::Run::ToDump) && h->second.path.Length() - h->second.s > left - 150) continue; } }
            if (left > 150) farS += 1;
            if (left > far) { far = left; char b[200]; snprintf(b, sizeof b, "%s at %.0f s, %.0f,%.0f (%s)", kv.first.c_str(), w.t, x->p.x, x->p.z, r.waitingFor.c_str()); farWho = b; }
        }
    };
    RunScene(S);
    printf("    waits its turn at most %.0f m short of the place (%s); %.0f truck-s more than 150 m short\n", far, farWho.c_str(), farS);
    printf("    empty trucks stood %.0f truck-s more than 150 m short of the load place, %.0f truck-s within 150 m of it, %.0f of them at the stand off the way\n", emptyFar, queued, atStand);
    if (!bay) CHECK(atStand > 0, "the next truck waits its turn at the stand by the load place, up the one-lane road: %.0f truck-s", atStand);
    // (waits before the long road when there is no room at its far end, and the first time, before the way out is known: up the road
    // it would stand on its last metres, facing the one leaving. The stand by the place is the room there is: see the check above)
    CHECK(farS < 600, "waits its turn near the place: %.0f truck-s more than 150 m short, at most %.0f m (%s)", farS, far, farWho.c_str());
    printf("    the longest one-lane section %d m; %d loads; two trucks passed each other in the lay-by for %d s\n", longest, loads, met);
    if (bay) { CHECK(longest < 300, "the lay-by is found: the longest one-lane section is %d m", longest); CHECK(met > 0, "and used: one going in passes one coming out there (%d s)", met); CHECK(loads >= 9, "more loads than without it (8): %d", loads); }
}

// hand (FLEET_ONLY=valleyhand): no loader, Load 2 as it is live, loaded by hand and sent on after 40 s at the place. The next ones wait
// their turn at it, past the long one-lane stretch, for longer than the one loaded; the one sent on must still go first, at once: they
// wait for it to leave the place (NE-ORE, 16 Dec 19:40: the loaded one gave way on the stretch to one that "waited longer", which waited
// for it, and nothing moved until a truck was stopped by hand)
static void TestValleyHand() {
    using namespace lay; Scene S; S.name = "valley hand: NE-ORE, Load 2 loaded by hand, sent on"; S.minutes = 30; S.checkFrom = 60; S.minLoads = 1;
    NeOreGround(S, false);
    S.trucks = {"hauler_2", "hauler_3", "hauler_4"};
    S.setup = [&](sim::World& w) {
        w.Add("hauler_2", {360, -534}, 90); w.Add("hauler_3", {330, 196}, 90); w.Add("hauler_4", {344, 196}, 90);
        int l = (int)Do(w, R"({"op":"place.set","kind":"load","x":391.1,"z":-534.8,"h":90})")["id"].Num();
        int t = (int)Do(w, R"({"op":"place.set","kind":"dump","x":314.4,"z":204.4,"h":93.4})")["id"].Num();
        int job = (int)Do(w, R"({"op":"job.set","load":)" + N(l) + R"(,"dump":)" + N(t) + R"(,"trucks":["hauler_2","hauler_3","hauler_4"]})")["id"].Num();
        Do(w, R"({"op":"job.start","id":)" + N(job) + "}");
    };
    static std::map<std::string, int> at; static std::map<std::string, double> sent; static double slowest; static std::string slowWho; at.clear(); sent.clear(); slowest = 0; slowWho.clear();
    S.during = [](sim::World& w, int) {
        for (auto& kv : w.board.Runs()) {
            auto* x = w.Find(kv.first); if (!x) continue;
            if (kv.second.st == fb::Run::Loading) { if (++at[kv.first] == 40) { Json q; Json::Parse("{\"op\":\"truck.send\",\"name\":\"" + kv.first + "\"}", q); w.board.Command(q); sent[kv.first] = w.t; } continue; }
            at.erase(kv.first);
            auto s = sent.find(kv.first); if (s == sent.end()) continue;
            const double gone = w.t - s->second;
            if (Dist(x->p, {391.1, -534.8}) > 40) { sent.erase(s); continue; }   // off the place and on its way
            if (gone > slowest) { slowest = gone; slowWho = kv.first + ": " + kv.second.why; }
        }
    };
    RunScene(S);
    printf("    the slowest to get 40 m from the place once sent on: %.0f s (%s)\n", slowest, slowWho.c_str());
    CHECK(slowest < 90, "a truck sent on leaves the place at once, whoever waits: %.0f s (%s)", slowest, slowWho.c_str());
}

// ---- a pit with one way in and out: the load place at the end of a 7 m cut, the trucks drive in, back out and leave by the cut the
// next ones come in by (as Load 1 on NE-ORE, 16 Dec: the next truck waited its turn in the pit's only way out, the loaded one leaving
// gave way to it, and nothing moved for 5 minutes). Whoever waits keeps out of the way of the one leaving (FLEET_ONLY=pitexit)
static void TestPitExit() {
    using namespace lay;
    const char* only = getenv("FLEET_LAYOUT"); const double mins = getenv("FLEET_MIN") ? atof(getenv("FLEET_MIN")) : 25;
    struct C { double half, cut; bool lane; const char* tag; };
    for (C k : {C{3.5, 40, false, "short"}, C{3.5, 90, false, "long"}, C{5.0, 90, false, "wide"}, C{0, 0, true, "lane"}}) {
        if (only ? strcmp(only, k.tag) != 0 : !strcmp(k.tag, "long")) continue;   // (long: an 80 m single-track cut, unmarked, is a one-lane road in all but name: mark it so. FLEET_LAYOUT=long only)
        const double half = k.half, cut = k.cut;
        Scene S; S.minutes = mins; S.minLoads = 3;
        if (!k.lane) {
            S.name = std::string("pitexit ") + k.tag + ": the load place at the end of a " + N(half * 2) + " m wide, " + N(cut - 10) + " m long cut, the only way out";
            S.open = {lay::Box({-14, -30}, {18, 6}), Strip({{-10, -17}, {-cut, -17}}, half), Strip({{-cut, -17}, {-270, -17}}, 7), lay::Box({-340, -70}, {-262, 30})};
        } else {   // a one-lane road from just outside the pit right up to the dump: the loaded one waits for it by the pit, clear of the way in
            S.name = "pitexit lane: a 240 m one-lane road from beside the pit right up to the dump";
            S.open = {lay::Box({-14, -30}, {18, 6}), lay::Box({-40, -34}, {-14, 0}), Strip({{-40, -17}, {-280, -17}}, 4.2), lay::Box({-340, -70}, {-262, 30})};
            S.roads = {{Line({-38, -17}, {-280, -17})}}; S.lanes = {Line({-45, -17}, {-275, -17})};
            S.minLoads = 2;   // (one truck at a time on the lane: the lane is the limit here, not the pit)
        }
        S.trucks = {"hauler_2", "hauler_3", "hauler_4"};
        S.setup = [=](sim::World& w) { for (int i = 0; i < 3; i++) w.Add(S.trucks[i], {-320.0 + 18 * i, -50}, 0); w.Step(1.0 / 60); StartJob(w, "large_loader_2", {0, 0}, 0, {-300, 10}, 0, S.trucks); w.bucketSeconds = 4; };
        RunScene(S);
    }
}

static void TestLaneLayouts() {
    using namespace lay; const char* only = getenv("FLEET_LAYOUT"); auto want = [&](const char* n) { return !only || !strncmp(n, only, strlen(only)); };
    const Area pitA = lay::Box({-45, -55}, {60, 25});   // the pit: loader at 0,-8 digging north, the load place at 4.8,-17 facing east
    auto trucksIn = [](sim::World& w, int from, int n, V2 p0, double hDeg, V2 step) { std::vector<std::string> t; for (int i = 0; i < n; i++) { t.push_back("hauler_" + N(from + i)); w.Add(t.back(), p0 + step * i, hDeg); } return t; };
    auto names = [](int from, int n) { std::vector<std::string> t; for (int i = 0; i < n; i++) t.push_back("hauler_" + N(from + i)); return t; };
    // 1. a one-lane road with a T in the middle: a second job's trucks come up the side road and go west along half of it
    if (want("tee")) {
        const double X0 = -645, J = -345; Scene S; S.name = "tee: a T in a 600 m one-lane road, a second job joins and leaves there"; S.minutes = 30;
        S.open = {pitA, lay::Box({X0 - 100, -60}, {X0, 70}), Strip({{-40, 0}, {X0 - 5, 0}}, 4.2), Strip({{J, 0}}, 13), Strip({{J, 0}, {J, -260}}, 4.2), lay::Box({J - 55, -365}, {J + 55, -255})};
        S.roads = {{Line({-45, 0}, {X0, 0})}, {Line({J, 0}, {J, -258})}}; S.lanes = {Line({-60, 0}, {X0 + 15, 0}), Line({J, 0}, {J, -245})};
        S.trucks = names(2, 5);
        S.setup = [=](sim::World& w) {
            trucksIn(w, 2, 3, {11, -40}, -90, {16, 0}); trucksIn(w, 5, 2, {J + 25, -345}, 90, {20, 0}); w.Step(1.0 / 60);
            StartJob(w, "large_loader_2", {0, 0}, 0, {X0 - 50, 30}, 0, names(2, 3)); StartJob(w, "large_loader_5", {J, -320}, 180, {X0 - 50, -30}, 0, names(5, 2));
        };
        RunScene(S);
    }
    // 1b. two one-lane roads from the pit to the dump yard, the second a little longer (FLEET_LAYOUT=loop): a truck keeps off the one
    // that another will be on the other way, so the full ones go one way round and the empty ones the other. Against the same
    // with that switched off (meetWeight 0: everyone takes the shorter road and they take turns on it)
    if (want("loop")) {
        const double X0 = -445; int loads[2] = {0, 0}, other[2] = {0, 0}; const int NT = getenv("FLEET_LOOPN") ? atoi(getenv("FLEET_LOOPN")) : 4;
        for (int on = 0; on < 2; on++) {
            Scene S; S.name = on ? "loop: two one-lane roads, pit to dump, 4 trucks" : "loop, always the shorter road"; S.minutes = 30; S.report = !on;
            S.open = {pitA, lay::Box({X0 - 100, -150}, {X0, 70}), Strip({{-40, 0}, {X0 - 5, 0}}, 4.2), Strip({{-40, -45}, {-90, -120}, {X0 + 5, -120}}, 4.2)};
            S.roads = {{Line({-45, 0}, {X0, 0})}, {{{-42, -45}, {-66, -82}, {-90, -120}, {-150, -120}, {-210, -120}, {-270, -120}, {-330, -120}, {-390, -120}, {X0, -120}}}};
            S.lanes = {Line({-60, 0}, {X0 + 15, 0}), Line({-100, -120}, {X0 + 15, -120})};
            S.trucks = names(2, NT);
            S.setup = [=](sim::World& w) {
                Cmd(w.board, on ? R"({"op":"settings.set","settings":{"meetWeight":1}})" : R"({"op":"settings.set","settings":{"meetWeight":0}})");
                trucksIn(w, 2, NT, {-30, -40}, -90, {14, 0}); w.Step(1.0 / 60);
                StartJob(w, "large_loader_2", {0, 0}, 0, {X0 - 70, -60}, 0, names(2, NT));
            };
            static int* said; said = &other[on];
            S.after = [&, on](sim::World& w) { for (auto& kv : w.board.Runs()) loads[on] += kv.second.loads; std::string lg = StateOf(w.board)["log"].Dump(); for (size_t i = lg.find("takes another road"); i != std::string::npos; i = lg.find("takes another road", i + 1)) other[on]++; };
            RunScene(S);
        }
        printf("  two roads: %d loads taking the road nobody comes along (said %d times in the last of the log), %d always taking the shorter one\n", loads[1], other[1], loads[0]);
        CHECK(other[1] > 0 && other[0] == 0, "with two roads a truck takes the one nobody comes the other way on, and says so: %d times (switched off: %d)", other[1], other[0]);
        CHECK(loads[1] >= loads[0], "and they haul no less for it: %d loads, %d always by the shorter road", loads[1], loads[0]);
    }
    // 2. two jobs on one one-lane road, loaded both ways: pit A east dumps west, pit B west dumps east
    if (want("opposite")) {
        const double X0 = -645; Scene S; S.name = "opposite: two jobs haul both ways along one 600 m one-lane road"; S.minutes = 30;
        S.open = {lay::Box({-45, -60}, {100, 40}), lay::Box({X0 - 120, -60}, {X0, 40}), Strip({{-40, 0}, {X0 - 5, 0}}, 4.2)};
        S.roads = {{Line({-45, 0}, {X0, 0})}}; S.lanes = {Line({-60, 0}, {X0 + 15, 0})}; S.trucks = names(2, 4);
        S.setup = [=](sim::World& w) {
            trucksIn(w, 2, 2, {20, -45}, -90, {16, 0}); trucksIn(w, 4, 2, {X0 - 40, -50}, 90, {-16, 0}); w.Step(1.0 / 60);
            StartJob(w, "large_loader_2", {0, 0}, 0, {X0 - 40, 20}, 0, names(2, 2)); StartJob(w, "large_loader_5", {X0 - 80, -30}, 180, {70, 15}, 0, names(4, 2));
        };
        RunScene(S);
    }
    // 3. three one-lane sections in a row, the passing places between them shorter than two trucks (marked two-lane by hand)
    for (double B : {22.0, 35.0}) {
        std::string nm = "bays" + N(B); if (!want(nm.c_str())) continue;
        const double X0 = -945, c1 = -345, c2 = -655; Scene S; S.name = nm + ": three one-lane sections in 900 m, passing places " + N(B) + " m long between them"; S.minutes = 60;
        S.open = {pitA, lay::Box({X0 - 100, -60}, {X0, 70}), Strip({{-40, 0}, {X0 - 5, 0}}, 4.2), lay::Box({c1 - B / 2, -8.5}, {c1 + B / 2, 8.5}), lay::Box({c2 - B / 2, -8.5}, {c2 + B / 2, 8.5})};
        S.roads = {{Line({-45, 0}, {c1 + B / 2, 0})}, {Line({c1 + B / 2, 0}, {c1 - B / 2, 0}, 8), 2}, {Line({c1 - B / 2, 0}, {c2 + B / 2, 0})}, {Line({c2 + B / 2, 0}, {c2 - B / 2, 0}, 8), 2}, {Line({c2 - B / 2, 0}, {X0, 0})}};
        S.lanes = {Line({-60, 0}, {X0 + 15, 0})}; S.passing = {lay::Box({c1 - B / 2, -8.5}, {c1 + B / 2, 8.5}), lay::Box({c2 - B / 2, -8.5}, {c2 + B / 2, 8.5})}; S.trucks = names(2, 4);
        S.setup = [=](sim::World& w) { trucksIn(w, 2, 4, {-5, -40}, -90, {16, 0}); w.Step(1.0 / 60); StartJob(w, "large_loader_2", {0, 0}, 0, {X0 - 50, 30}, 0, names(2, 4)); };
        RunScene(S);
    }
    // 4. the one-lane road ends right at the load place: a small pit, the truck at the load place stands where the road comes in
    // 4b. the same, the loader standing still beside the load place the whole time (Steady Loader full and waiting for a truck, as in
    // the game on 15 Dec when Load 1 was handed on to a truck at the road's end that never got there): each truck is handed the
    // place by the one leaving it and gets there
    if (want("loadendstill")) {
        const double X0 = -420; Scene S; S.name = "loadendstill: a one-lane road that ends at the load place, the loader standing beside it"; S.minutes = 30;
        S.open = {Strip({{5, -13}}, 21), lay::Box({X0 - 100, -70}, {X0, 50}), Strip({{-10, -17}, {X0 - 5, -17}}, 4.2)};
        S.roads = {{Line({-12, -17}, {X0, -17})}}; S.lanes = {Line({-18, -17}, {X0 + 15, -17})}; S.trucks = names(2, 3);
        S.setup = [=](sim::World& w) { trucksIn(w, 2, 3, {X0 - 20, -45}, 90, {-16, 0}); w.Step(1.0 / 60); StartJob(w, "large_loader_2", {0, 0}, 0, {X0 - 50, 25}, 0, names(2, 3)); w.loaders.back().still = true; w.bucketSeconds = 2; w.Find("large_loader_2")->p = {-2, 1}; };   // (at the pile, clear of the place: right on it, the truck waits and says so)
        RunScene(S);
    }
    // 4c. the load place at the pit mouth, facing out, right where the one-lane road starts (Load 1, NE-ORE, 16 Dec 14:37: the loaded
    // truck on the place let the empty one in, that one drove up nose to nose with it, and neither moved for 6 minutes). Loading slow
    // enough that the next one comes while one is loaded, and the loaded one leaves while the next comes up
    if (want("loadmouth")) {
        const double X0 = -420; Scene S; S.name = "loadmouth: the load place at the pit mouth facing out, where a 400 m one-lane road starts"; S.minutes = 30; S.minLoads = 1;   // (75 s loads, one truck at a time on the road: no room in the pit to queue)
        S.open = {Strip({{12, -13}}, 21), lay::Box({X0 - 100, -70}, {X0, 50}), Strip({{0, -17}, {X0 - 5, -17}}, 4.2)};
        S.roads = {{Line({-8, -17}, {X0, -17})}}; S.lanes = {Line({-14, -17}, {X0 + 15, -17})}; S.trucks = names(2, 3);
        S.setup = [=](sim::World& w) {
            trucksIn(w, 2, 3, {X0 - 20, -45}, 90, {-16, 0}); w.Step(1.0 / 60);
            w.Add("large_loader_2", {16, -4}, 20); w.loaders.push_back(sim::FakeLoader{"large_loader_2"}); w.bucketSeconds = 25;
            int job = (int)Do(w, R"({"op":"job.set","loader":"large_loader_2"})")["id"].Num();
            int d = (int)Do(w, R"({"op":"place.set","kind":"dig","x":19,"z":3,"h":20})")["id"].Num();
            int l = (int)Do(w, R"({"op":"place.set","kind":"load","x":4,"z":-15,"h":-90})")["id"].Num();
            int t = (int)Do(w, "{\"op\":\"place.set\",\"kind\":\"dump\",\"x\":" + N(X0 - 50) + ",\"z\":25,\"h\":0}")["id"].Num();
            Do(w, R"({"op":"job.set","id":)" + N(job) + R"(,"dig":)" + N(d) + R"(,"load":)" + N(l) + R"(,"dump":)" + N(t) + R"(,"buckets":3,"trucks":["hauler_2","hauler_3","hauler_4"]})");
            Do(w, R"({"op":"job.start","id":)" + N(job) + "}");
        };
        RunScene(S);
    }
    if (want("loadend")) {
        const double X0 = -420; Scene S; S.name = "loadend: a 400 m one-lane road that ends right at the load place"; S.minutes = 30;
        S.open = {Strip({{5, -13}}, 21), lay::Box({X0 - 100, -70}, {X0, 50}), Strip({{-10, -17}, {X0 - 5, -17}}, 4.2)};
        S.roads = {{Line({-12, -17}, {X0, -17})}}; S.lanes = {Line({-18, -17}, {X0 + 15, -17})}; S.trucks = names(2, 3);
        S.setup = [=](sim::World& w) { trucksIn(w, 2, 3, {X0 - 20, -45}, 90, {-16, 0}); w.Step(1.0 / 60); StartJob(w, "large_loader_2", {0, 0}, 0, {X0 - 50, 25}, 0, names(2, 3)); };
        RunScene(S);
    }
    // 5. a dead-end one-lane spur off a two-lane road to a tip, with room to turn round only at its end
    if (want("spur")) {
        const double J = -245; Scene S; S.name = "spur: a 300 m dead-end one-lane spur to the tip, room to turn only at its end"; S.minutes = 30;
        S.open = {pitA, Strip({{-40, 0}, {-345, 0}}, 9), Strip({{J, 0}}, 12), Strip({{J, 0}, {J, -310}}, 4.2), Strip({{J, -318}}, 17)};
        S.roads = {{Line({-45, 0}, {-345, 0})}, {Line({J, 0}, {J, -312})}}; S.lanes = {Line({J, -16}, {J, -302})}; S.trucks = names(2, 3);
        S.setup = [=](sim::World& w) { trucksIn(w, 2, 3, {11, -40}, -90, {16, 0}); w.Step(1.0 / 60); StartJob(w, "large_loader_2", {0, 0}, 0, {J, -322}, 0, names(2, 3)); };
        RunScene(S);
    }
    // 6. a truck the board does not drive, broken down: in the passing place, and in the lane itself until it is towed away
    for (int inLane = 0; inLane < 2; inLane++) {
        std::string nm = inLane ? "brokenlane" : "brokenbay"; if (!want(nm.c_str())) continue;
        const double X0 = -645, c = -345; Scene S; S.minutes = 30;
        S.name = inLane ? "brokenlane: a broken-down truck in a 600 m one-lane road, towed away after 10 minutes" : "brokenbay: a broken-down truck in the passing place of a 600 m one-lane road";
        S.open = {pitA, lay::Box({X0 - 100, -60}, {X0, 70}), Strip({{-40, 0}, {X0 - 5, 0}}, 4.2), lay::Box({c - 32, -8.5}, {c + 32, 8.5})};
        S.roads = {{Line({-45, 0}, {X0, 0})}}; S.lanes = {Line({-60, 0}, {X0 + 15, 0})}; S.passing = {lay::Box({c - 32, -8.5}, {c + 32, 8.5})}; S.trucks = names(2, 4);
        if (inLane) { S.checkFrom = 600; S.minLoads = 1; }
        S.setup = [=](sim::World& w) { w.Add("hauler_9", inLane ? V2{-200, 0} : V2{c + 5, 6.3}, inLane ? -90 : 90); trucksIn(w, 2, 4, {-5, -40}, -90, {16, 0}); w.Step(1.0 / 60); StartJob(w, "large_loader_2", {0, 0}, 0, {X0 - 50, 30}, 0, names(2, 4)); };
        if (inLane) S.during = [](sim::World& w, int t) { if (t == 600) w.Find("hauler_9")->p = {2000, 2000}; };
        RunScene(S);
    }
    // 7. a road wide enough for two, set to one lane while trucks are on it both ways
    if (want("tonarrow")) {
        const double X0 = -645; Scene S; S.name = "tonarrow: a 600 m two-lane road set to one lane after 4 minutes, trucks on it both ways"; S.minutes = 30; S.watchFrom = 240 + 150;
        S.open = {pitA, lay::Box({X0 - 100, -60}, {X0, 70}), Strip({{-40, 0}, {X0 - 5, 0}}, 8.5)};
        S.roads = {{Line({-45, 0}, {X0, 0}), 2}}; S.lanes = {Line({-60, 0}, {X0 + 15, 0})}; S.trucks = names(2, 4);
        S.setup = [=](sim::World& w) { trucksIn(w, 2, 4, {-5, -40}, -90, {16, 0}); w.Step(1.0 / 60); StartJob(w, "large_loader_2", {0, 0}, 0, {X0 - 50, 30}, 0, names(2, 4)); };
        S.during = [](sim::World& w, int t) { if (t == 240) Do(w, R"({"op":"road.set","id":-1,"oneLane":true})"); };
        RunScene(S);
    }
    // 9. a lay-by: a 600 m one-lane road in a cutting with room on ONE side only, half way, 30 m long: the board finds it, one truck
    // pulls into it and the other goes by on the road. Without it (nolayby) the whole road is one section: the loads to compare with
    for (int bay = 0; bay < 2; bay++) {
        std::string nm = bay ? "layby" : "nolayby"; if (!want(nm.c_str()) || (!bay && !only)) continue;
        const double X0 = -645, c = -345, D = getenv("FLEET_BAYD") ? atof(getenv("FLEET_BAYD")) : 5, BL = getenv("FLEET_BAYL") ? atof(getenv("FLEET_BAYL")) : 30; Scene S; S.minutes = 40;
        S.name = bay ? "layby: a 600 m one-lane road, room on one side only half way (" + N(D) + " m deep, " + N(BL) + " m long)" : "nolayby: the same 600 m one-lane road with no room to pass at all";
        S.open = {pitA, lay::Box({X0 - 100, -60}, {X0, 70}), Strip({{-40, 0}, {X0 - 5, 0}}, 4.2)};
        if (bay) { S.open.push_back(lay::Box({c - BL / 2, 0}, {c + BL / 2, 4.2 + D})); S.passing = {lay::Box({c - BL / 2 - 12, -4.2}, {c + BL / 2 + 12, 4.2 + D})}; }
        S.roads = {{Line({-45, 0}, {X0, 0})}}; S.lanes = {Line({-60, 0}, {X0 + 15, 0})}; S.trucks = names(2, 3);
        S.setup = [=](sim::World& w) { trucksIn(w, 2, 3, {-5, -40}, -90, {16, 0}); w.Step(1.0 / 60); StartJob(w, "large_loader_2", {0, 0}, 0, {X0 - 50, 30}, 0, names(2, 3)); };
        static int secs, loads, met; static double apart; secs = loads = met = 0; apart = 99;
        S.during = [=](sim::World& w, int) {
            loads = 0; for (auto& kv : w.board.Runs()) loads += kv.second.loads;
            if (const Net* n = w.board.TheNet()) secs = n->nSec;
            // one stands in the lay-by while another goes by it: how far apart, side to side
            for (auto& a : w.m) for (auto& b : w.m) if (&a != &b && a.kind == Kind::Hauler && b.kind == Kind::Hauler && std::fabs(a.v) < 0.3 && std::fabs(b.v) > 1 && std::fabs(a.p.x - c) < BL / 2 + 8 && std::fabs(b.p.x - a.p.x) < 4 && std::fabs(a.p.z) < 12 && std::fabs(b.p.z) < 12) { met++; apart = std::min(apart, std::fabs(a.p.z - b.p.z)); }
        };
        RunScene(S);
        printf("    %d one-lane section%s, %d loads; one stood in the lay-by while another went by %d times, %.1f m apart side to side at the least\n", secs, secs == 1 ? "" : "s", loads, met, met ? apart : 0.0);
        if (bay) { CHECK(secs == 2, "the lay-by is found: %d sections", secs); CHECK(met >= 3 && apart > 3.6, "and used: one waits in it, %.1f m to the side of the one going by (%d times)", apart, met); CHECK(loads >= 11, "more loads than the 9 without it: %d", loads); }
    }
    // 8. six trucks on a 1.5 km one-lane road with one passing place
    if (want("six")) { printf("six: 6 trucks, a 1.5 km one-lane road, one passing place\n"); LongLane({{6, 1500, 1, true, true, 90}}); }
}

// the ground counts: hills, soft ground, and where places are put
static void TestTerrain() {
    printf("terrain\n");
    {
        Path p; p.pts = {{{0, 0}, 0}, {{0, 10}, 10}, {{10, 10}, 20}};
        double lat = 0;
        CHECK(p.Project({-2, 10}, 10, 15, &lat) == 10 && lat == -2, "at a bend the incoming segment wins ties");
        CHECK(p.Project({4, 10}, 11, 13) == 13 && p.At(13).x == 3, "clip to the requested path window");
        CHECK(p.Project({}, 21, 25, &lat) == 21 && lat == 0, "window beyond the end");
    }
    auto plan = [](std::shared_ptr<NavGrid> g, V2 a, V2 b, bool full, std::vector<RoadIn> roads = {}) { auto c = MakeCostGrid(*g); auto n = BuildNet(roads, c.get()); RouteAsk q; q.from = a; q.h = HeadingOf(b - a); q.to = b; q.hasH = false; q.radius = 9; q.loaded = full; RouteAnswer r = PlanRoute(q, *n, *c); CHECK(r.ok, "a way: %s", r.why.c_str()); return r.ok ? LookAt(r.path, *c) : RouteLook{}; };
    // a 6 m step up: a short 30% ramp straight on, a long 8% one off to the side, a bank nothing climbs between
    auto step = Land(400, [](double x, double z) { double len = std::fabs(x) < 14 ? 20 : x > 40 && x < 75 ? 75 : 3; return 6 * Cl((z + len / 2) / len, 0, 1); });
    RouteLook e = plan(step, {0, -70}, {0, 70}, false), f = plan(step, {0, -70}, {0, 70}, true), dn = plan(step, {0, 70}, {0, -70}, false);
    printf("    up a step: empty %.0f m, steepest %.0f%%; loaded %.0f m, steepest %.0f%%; empty down again %.0f m\n", e.len, 100 * e.up, f.len, 100 * f.up, dn.len); CHECK(f.up < 0.2 && f.len > dn.len + 10, "loaded it takes the gentle ramp"); CHECK(dn.len < 155, "down it goes straight");
    // a wet hollow right across the straight line, firm ground round its end
    auto wet = Land(400, [](double x, double z) { return std::fabs(z) < 20 && x < 30 ? -0.6 : 0.0; }, [](double x, double z) { return std::fabs(z) < 15 && x < 25 ? 0.15 : 0.0; });
    RouteLook w = plan(wet, {0, -70}, {0, 70}, true); printf("    past a shallow swamp, loaded: %.0f m, %.0f m of it soft\n", w.len, w.bog); CHECK(w.bog < 4, "goes round the soft ground");
    // a road over a gentle hill is still the way, rather than a level field beside it
    auto hill = Land(400, [](double x, double z) { return 5 * std::exp(-(x * x) / 1500 - (z * z) / 1200); }); RouteLook rd = plan(hill, {0, -90}, {0, 90}, true, {{{{0, -90}, {0, -45}, {0, 0}, {0, 45}, {0, 90}}, 1}}); printf("    a built road over a hill: %.0f%% by road\n", 100 * rd.road / rd.len); CHECK(rd.road > 0.8 * rd.len, "keeps to the road");
    // where places are put: east of x = 0 the ground falls away 25% to the side, west it is level
    auto side = MakeCostGrid(*Land(300, [](double x, double) { return x > 0 ? -0.25 * x : 0.0; })); Spot s = FindSpot(*side, PlaceKind::Load, {8, 0}, 0, 24);
    printf("    load spot on a side slope: %s; better at %.0f,%.0f\n", s.notes.empty() ? "good" : s.notes[0].c_str(), s.p.x, s.p.z); CHECK(s.level == 2 && s.better && s.p.x < 1 && CheckSpot(*side, PlaceKind::Load, s.p, s.h).level < 2, "a truck would never be filled there; a better spot is offered");
    CHECK(CheckSpot(*side, PlaceKind::Load, {-30, 0}, 0).level == 0, "level ground is good"); CHECK(CheckSpot(*side, PlaceKind::Dump, {20, 0}, 0).level == 2, "no tipping on a side slope");
    auto tr = Land(300, Flat); tr->trees.push_back({0.5, -4}); Spot t = FindSpot(*MakeCostGrid(*tr), PlaceKind::Dump, {0, 0}, 0, 24); CHECK(t.level == 2 && t.better, "a tree in the dump spot: level %d", t.level);
    // a loader told to dig where one side of its dig is a slope: the truck's spot goes to the level side. And for real, by the page's commands
    for (int good = -1; good <= 1; good += 2) {
        sim::World k; k.board.PlanOnOwnThread(false); k.Add("large_loader_2", {0, -20}, 0); NavData d; d.grid = Land(300, [good](double x, double z) { return x * good < -1 && z < -5 ? 0.28 * (x * good + 1) : 0.0; }); k.board.SetNav(d); k.Step(1.0 / 60);
        Json r = Cmd(k.board, R"({"op":"dig.here","loader":"large_loader_2","x":0,"z":0,"h":0})"); CHECK(r["ok"].Bool(), "dig.here"); for (int i = 0; i < 4; i++) StateOf(k.board); Json st = StateOf(k.board); int at = -1; for (size_t i = 0; i < st["places"].Size(); i++) if (st["places"][i]["kind"].Str() == "load") at = (int)i; const Json& L = st["places"][(size_t)at];
        // (the truck's body trails behind its front, so the front is on the one side and the body over the line)
        printf("    dig with level ground on the %s: load spot at %.0f,%.0f facing %.0f, ground %d\n", good > 0 ? "east" : "west", L["x"].Num(), L["z"].Num(), L["h"].Num(), (int)L["ground"]["level"].Num(-1)); CHECK(L["ground"].Has("level"), "the page is told"); CHECK(L["ground"]["level"].Num() < 2, "its spot can be used");
        char c[160]; snprintf(c, sizeof c, R"({"op":"place.set","id":%d,"x":%d,"z":-17})", (int)L["id"].Num(), -good * 25); Cmd(k.board, c); for (int i = 0; i < 4; i++) StateOf(k.board); snprintf(c, sizeof c, R"({"op":"place.better","id":%d})", (int)L["id"].Num()); Json b = Cmd(k.board, c); CHECK(b["ok"].Bool(), "moved off the slope: %s", b["error"].Str().c_str()); CHECK(!Cmd(k.board, c)["ok"].Bool(), "and then it stays");
    }
    // a dump spot at a feeder is never offered another place; the same spot without one is
    for (bool feeder : {true, false}) {
        sim::World k; k.board.PlanOnOwnThread(false); if (feeder) k.Add("feeder", {20, -12}, 0); k.Add("hauler_2", {-60, 0}, 0); NavData d; d.grid = Land(300, [](double x, double) { return x > 0 ? -0.25 * x : 0.0; }); k.board.SetNav(d); k.Step(1.0 / 60);
        int id = (int)Cmd(k.board, R"({"op":"place.set","kind":"dump","x":14,"z":0,"h":0})")["id"].Num(); char c[80]; snprintf(c, sizeof c, R"({"op":"place.better","id":%d})", id); CHECK(Cmd(k.board, c)["ok"].Bool() == !feeder, "dump spot %s", feeder ? "stays at its feeder" : "may move");
    }
    // driving it, with slopes that pull: a full truck up the gentle ramp and an empty one down again
    for (bool full : {true, false}) {
        sim::World k; k.board.PlanOnOwnThread(false); k.hills = MakeCostGrid(*step); auto& a = k.Add("hauler_2", full ? V2{0, -70} : V2{0, 70}, full ? 0 : 180); if (full) a.kg = 10400; NavData d; d.grid = step; k.board.SetNav(d); k.Step(1.0 / 60);
        Cmd(k.board, full ? R"({"op":"machine.goto","name":"hauler_2","x":0,"z":70})" : R"({"op":"machine.goto","name":"hauler_2","x":0,"z":-70})"); double back = 0, fast = 0; Run end = Drive(k, "hauler_2", 200, [&] { back = std::min(back, k.Find("hauler_2")->v); fast = std::max(fast, k.Find("hauler_2")->v); });
        printf("    driven %s: %s after %.0f s, fastest %.1f m/s, rolled back at %.2f m/s at most\n", full ? "up, full" : "down, empty", RunName(end), k.t, fast, -back); CHECK(end == Run::Parked && back > -0.4 && fast < 7, "arrives without rolling back or running away");
    }
}

// rough roads: potholes, washboard ruts, a hump, a dip, a step. A full truck that takes them fast spills (and stalls)
static void TestRough() {
    printf("rough roads\n");
    auto hole = [](double x, double z, double cx, double cz) { double r = std::hypot(x - cx, z - cz); return r < 0.8 ? -0.25 * (1 - (r / 0.8) * (r / 0.8)) : 0.0; };
    // all across the road, nothing to steer round: washboard, a hump, a field of holes, a dip, a step
    auto across = [&](double x, double z) {
        double y = 0;
        if (z > -100 && z < -70) y += 0.12 * std::sin(2 * PI * z / 3);
        if (z > -40 && z < -37) y += 0.35 * std::pow(std::sin(PI * (z + 40) / 3), 2);
        if (z > 0 && z < 12) for (int i = -4; i <= 4; i++) for (int k = 0; k < 3; k++) y += hole(x, z, i * 2.2 + (k % 2) * 1.1, 2 + 4 * k);
        if (z > 40 && z < 46) y -= 0.6 * std::sin(PI * (z - 40) / 6);
        if (z > 80) y += 0.2;
        return y;
    };
    // a smooth two-lane road with holes in the north-bound lane: between its wheels, under the right ones, under the left ones
    auto lane = [&](double x, double z) { return hole(x, z, -2.2, -60) + hole(x, z, -3.3, 0) + hole(x, z, -1.1, 60); };
    struct R { double t = 0; int spills = 0, stalls = 0; double kg = 0, jolt = 0, off = 0; Run e = Run::Idle; };
    auto drive = [&](std::function<double(double, double)> land, bool full, std::function<void(sim::World&)> roads, V2 from, V2 to) {
        sim::World w; w.board.PlanOnOwnThread(false); w.jolts = true; NavData d; d.grid = Land(400, land); w.hills = MakeCostGrid(*d.grid);
        auto& a = w.Add("hauler_2", from, HeadingOf(to - from) / DEG); if (full) a.kg = 10400; w.board.SetNav(d); roads(w); w.Step(1.0 / 60);
        char c[160]; snprintf(c, sizeof c, R"({"op":"machine.goto","name":"hauler_2","x":%.1f,"z":%.1f})", to.x, to.z); Cmd(w.board, c);
        auto* x = w.Find("hauler_2"); R r; double t0 = -1;
        r.e = Drive(w, "hauler_2", 400, [&] { if (t0 < 0 && std::fabs(x->v) > 0.1) t0 = w.t; for (double z : {0.0, 60.0}) if (std::fabs(x->p.z - z) < 1) r.off = std::max(r.off, std::fabs(x->p.x + 2.2)); });
        r.t = w.t - t0; r.spills = x->spills; r.stalls = x->stalls; r.kg = x->spiltKg; r.jolt = x->worstJolt; return r;
    };
    auto none = [](sim::World&) {};
    auto twoLane = [](sim::World& w) { Cmd(w.board, R"({"op":"road.set","name":"Haul road","oneLane":false,"pts":[[0,-150],[0,-50],[0,50],[0,150]]})"); };
    for (bool full : {true, false}) {
        R smooth = drive(Flat, full, none, {0, -140}, {0, 140}), rough = drive(across, full, none, {0, -140}, {0, 140});
        printf("    %s over a hump, a dip, washboard, holes, a step: %s in %.0f s (smooth ground: %.0f s), %d spills (%.0f kg), %d stalls, worst jolt %.1f m/s2\n", full ? "full" : "empty", RunName(rough.e), rough.t, smooth.t, rough.spills, rough.kg, rough.stalls, rough.jolt);
        CHECK(rough.e == Run::Parked && rough.spills == 0 && rough.stalls == 0, "slows for every one of them");
        CHECK(rough.t < smooth.t + (full ? 45 : 25), "and loses little time doing so");
    }
    for (bool full : {true, false}) {
        R smooth = drive(Flat, full, twoLane, {-2, -140}, {-2, 140}), holes = drive(lane, full, twoLane, {-2, -140}, {-2, 140});
        printf("    %s on two lanes with holes in its lane: %s in %.0f s (no holes: %.0f s), %d spills, worst jolt %.1f m/s2, line moved %.1f m\n", full ? "full" : "empty", RunName(holes.e), holes.t, smooth.t, holes.spills, holes.jolt, holes.off);
        CHECK(holes.e == Run::Parked && holes.spills == 0 && holes.stalls == 0, "no spills");
        CHECK(holes.t < smooth.t + 6, "steers round them, hardly slower");
    }
    // two roads from A to B: a straight one with washboard, and one 12% longer that is smooth
    auto wash = [&](double x, double z) { return std::fabs(x) < 8 && z > -60 && z < 60 ? 0.12 * std::sin(2 * PI * z / 3) : 0.0; };
    auto two = [](sim::World& w) {
        Cmd(w.board, R"({"op":"road.set","name":"Straight","oneLane":true,"pts":[[0,-110],[0,0],[0,110]]})");
        Cmd(w.board, R"({"op":"road.set","name":"Round","oneLane":true,"pts":[[0,-110],[30,-80],[30,80],[0,110]]})");
    };
    for (bool full : {true, false}) {
        sim::World w; w.board.PlanOnOwnThread(false); NavData d; d.grid = Land(400, wash); w.board.SetNav(d); two(w); w.Step(1.0 / 60);
        RouteAsk q; q.from = {0, -130}; q.h = 0; q.to = {0, 130}; q.hasH = false; q.radius = 9; q.loaded = full; RouteAnswer a = PlanRoute(q, *w.board.TheNet(), *w.board.Ground());
        double round = 0; for (auto& p : a.path.pts) round = std::max(round, p.p.x);
        R r = drive(wash, full, two, {0, -130}, {0, 130});
        printf("    %s, washboard on the short road: %.0f m by the %s road; driven in %.0f s, %d spills\n", full ? "full" : "empty", a.path.Length(), round > 20 ? "smooth" : "rough", r.t, r.spills);
        CHECK(a.ok && (round > 20 || !full), "full, it takes the smooth road"); CHECK(r.spills == 0 && r.stalls == 0, "no spills");
    }
}


// each trip a slightly different line where there is room, so that wheels do not all run in the same two ruts
static void TestWander() {
    printf("wander\n");
    auto lineX = [](const Path& p, double z) { for (size_t i = 0; i + 1 < p.pts.size(); i++) { V2 a = p.pts[i].p, b = p.pts[i + 1].p; if ((a.z - z) * (b.z - z) <= 0 && std::fabs(b.z - a.z) > 1e-6) return a.x + (b.x - a.x) * (z - a.z) / (b.z - a.z); } return 1e9; };
    // along z from -150 to 150, heading 0 (keep right = -x). wander -1, 0, +1
    auto plan = [](std::shared_ptr<NavGrid> land, std::vector<RoadIn> roads, double u, double most = 0.6) { auto c = MakeCostGrid(*land); auto n = BuildNet(roads, c.get()); RouteAsk q; q.from = {0, -170}; q.h = 0; q.to = {0, 170}; q.toH = 0; q.hasH = true; q.radius = 9; q.wander = u; q.wanderMax = most; RouteAnswer r = PlanRoute(q, *n, *c); CHECK(r.ok, "a way: %s", r.why.c_str()); return r.path; };
    std::vector<V2> line; for (int z = -150; z <= 150; z += 30) line.push_back({0, (double)z});
    auto flat = Land(500, Flat);
    // the steepest the line moves sideways against the usual one, m per m
    auto rate = [&](const Path& a, const Path& b) { double worst = 0, last = 0; bool any = false; for (double z = -165; z <= 165; z += 2) { double d = lineX(a, z) - lineX(b, z); if (std::fabs(d) > 50) continue; if (any) worst = std::max(worst, std::fabs(d - last) / 2); last = d; any = true; } return worst; };
    {   // two lanes: right of the usual line up to 0.6 m, left no closer than 0.3 m from the road's line (the body is 1.4 m each side)
        Path p0 = plan(flat, {{line, 2}}, 0), pr = plan(flat, {{line, 2}}, 1), pl = plan(flat, {{line, 2}}, -1), ph = plan(flat, {{line, 2}}, 0.5);
        double x0 = lineX(p0, 0), xr = lineX(pr, 0), xl = lineX(pl, 0), xh = lineX(ph, 0), e0 = lineX(p0, 160), er = lineX(pr, 160), el = lineX(pl, 160);
        printf("    two lanes, at the middle: usual line %.2f m from the road's, wander right %.2f, half right %.2f, left %.2f; 10 m before the end %.2f / %.2f / %.2f; steepest sideways %.3f m/m\n", -x0, -xr, -xh, -xl, e0, er, el, std::max(rate(pr, p0), rate(pl, p0)));
        CHECK(std::fabs((x0 - xr) - 0.6) < 0.05 && std::fabs((xl - x0) - 0.5) < 0.05 && std::fabs((x0 - xh) - 0.3) < 0.05, "0.6 m right, left 0.5 m (to 0.3 m from the road's line)");
        CHECK(-xl >= 1.4 + 0.3 - 0.01, "never closer to oncoming traffic than 0.3 m from the road's line");
        CHECK(std::fabs(er - e0) < 0.02 && std::fabs(el - e0) < 0.02, "the run-in to the place is the same every trip");
        CHECK(std::max(rate(pr, p0), rate(pl, p0)) < 0.07, "in and out gently");
        Path pn = plan(flat, {{line, 2}}, 1, 0); CHECK(std::fabs(lineX(pn, 0) - x0) < 0.01, "wander 0: the usual line");
    }
    {   // one lane: on wide ground it wanders; on a causeway 5 m wide with drops each side it keeps its line
        Path p0 = plan(flat, {{line, 1}}, 0), pr = plan(flat, {{line, 1}}, 1); double d = lineX(p0, 0) - lineX(pr, 0);
        auto bank = Land(500, [](double x, double z) { return std::fabs(z) < 120 && std::fabs(x) > 2.5 ? -3.0 : 0.0; });
        Path c0 = plan(bank, {{line, 1}}, 0), cr = plan(bank, {{line, 1}}, 1), cl = plan(bank, {{line, 1}}, -1); double worst = 0;
        for (double z = -110; z <= 110; z += 2) worst = std::max({worst, std::fabs(lineX(cr, z) - lineX(c0, z)), std::fabs(lineX(cl, z) - lineX(c0, z))});
        printf("    one lane on open ground: %.2f m to the side; on a 5 m causeway: %.2f m at most\n", d, worst);
        CHECK(std::fabs(d - 0.6) < 0.05, "a wide one-lane road has room"); CHECK(worst < 0.01, "a narrow one has one line");
    }
    {   // each truck's trips spread evenly over the width: no two of the first eight lines within 0.1 m of each other
        double near = 9; for (const char* t : {"hauler_2", "hauler_3"}) { std::vector<double> u; for (int k = 1; k <= 8; k++) u.push_back(WanderOf(t, k)); std::sort(u.begin(), u.end()); for (size_t i = 1; i < u.size(); i++) near = std::min(near, (u[i] - u[i - 1]) * 0.6); }
        printf("    eight trips: lines at least %.2f m apart\n", near); CHECK(near > 0.1, "spread out");
    }
    // a whole haul over known ground, the tyres pressing down soft ground: the deepest rut (away from the load and tip spots,
    // where every truck stands and turns the same way) with and without wander
    double deep[2] = {0, 0}; int loads[2] = {0, 0};
    for (int on = 0; on < 2; on++) {
        bool set = false; V2 at;
        auto each = [&](sim::World& w) { if (set) return; set = true; w.RutArea({-320, -200}, {120, 40}); Cmd(w.board, on ? R"({"op":"settings.set","settings":{"wander":0.6}})" : R"({"op":"settings.set","settings":{"wander":0}})"); };
        auto end = [&](sim::World& w) {
            std::vector<V2> got; auto skip = [&](V2 p) { if (Dist(p, {0, -4}) < 40 || Dist(p, {-285, -168}) < 40) return true; for (V2 g : got) if (Dist(p, g) < 8) return true; return false; };
            deep[on] = w.RutMax(skip, &at);
            if (getenv("FLEET_DBG")) for (int i = 0; i < 8; i++) { V2 q; double d = w.RutMax(skip, &q); printf("      %.2f m at %.0f,%.0f\n", d, q.x, q.z); got.push_back(q); }
        };
        RunResult r = RunQuarry(2, 40, 0.88, each, true, end); loads[on] = r.loads;
        printf("    two trucks, 40 minutes, wander %s: %d loads, deepest rut %.2f m (at %.0f,%.0f), closest %.2f m, %d lane conflicts\n", on ? "0.6 m" : "off", r.loads, deep[on], at.x, at.z, r.minClear, r.laneConflicts);
        CHECK(r.laneConflicts == 0 && r.blocked == 0 && r.minClear > 0.4, "the rules hold");
    }
    CHECK(loads[1] >= loads[0] - 1, "as many loads: %d against %d", loads[1], loads[0]);
    CHECK(deep[1] < 0.6 * deep[0], "shallower ruts: %.2f against %.2f m", deep[1], deep[0]);
}

// Kyle's own site, if its data is at hand (FLEET_REAL: a dump of the survey and the sticks)
static void TestRealGround() {
    const char* file = getenv("FLEET_REAL"); FILE* f = file ? fopen(file, "rb") : nullptr; if (!f) { printf("real ground: no data here, skipped\n"); return; }
    printf("real ground\n"); int w = 0, h = 0, k = 0, nr = 0; double st, x0, z0; size_t got = fread(&w, 4, 1, f); got = fread(&h, 4, 1, f); got = fread(&st, 8, 1, f); got = fread(&x0, 8, 1, f); got = fread(&z0, 8, 1, f); (void)got;
    std::vector<float> Y(w * h), W(w * h); got = fread(Y.data(), 4, w * h, f); got = fread(W.data(), 4, w * h, f); got = fread(&k, 4, 1, f); std::vector<float> t(k * 2); got = fread(t.data(), 4, k * 2, f);
    auto g = std::make_shared<NavGrid>(); g->w = w / 2; g->h = h / 2; g->step = 2 * st; g->x0 = x0; g->z0 = z0; for (int z = 0; z < g->h; z++) for (int x = 0; x < g->w; x++) { g->y.push_back(Y[z * 2 * w + x * 2]); g->water.push_back(W[z * 2 * w + x * 2]); }
    for (int i = 0; i < k; i++) g->trees.push_back({t[i * 2], t[i * 2 + 1]});
    NavData d; d.grid = g; got = fread(&nr, 4, 1, f); for (int i = 0; i < nr; i++) { int q[3]; got = fread(q, 4, 3, f); std::vector<float> p(q[2] * 2); got = fread(p.data(), 4, q[2] * 2, f); GameRoad r; r.key = "k" + std::to_string(i); r.name = "Road " + std::to_string(i + 1); for (int j = 0; j < q[2]; j++) r.pts.push_back({p[j * 2], p[j * 2 + 1]}); d.roads.push_back(r); }
    fclose(f);
    sim::World s; s.Add("hauler_2", {374.6, -524.5}, -73); s.board.SetNav(d); double worst = 0, slow = 0; int nslow = 0; auto ms = [] { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
    auto step = [&] { double a = ms(); s.Step(1.0 / 60); a = ms() - a; worst = std::max(worst, a); if (a > 3) slow += a, nslow++; };
    for (int i = 0; i < 500 && !s.board.Ground(); i++) { step(); std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
    printf("    ground and roads ready in %.0f ms on their own thread\n", s.board.NavMs());
    auto* x = s.Find("hauler_2"); const CostGrid& c = *s.board.Ground(); double tree, wet, along, cross; V2 last;
    auto built = [&](V2 p) { double b = 1e9; for (auto& r : d.roads) for (size_t i = 0; i + 1 < r.pts.size(); i++) b = std::min(b, Dist(p, r.pts[i] + (r.pts[i + 1] - r.pts[i]) * SegT(r.pts[i], r.pts[i + 1], p))); return b; };
    auto look = [&] { int i = c.At(x->p); V2 u = Dir(x->hf); tree = std::min(tree, (double)c.treeD[i]); wet = std::max(wet, (double)c.water[i]); along = std::max(along, std::fabs(c.gx[i] * u.x + c.gz[i] * u.z)); cross = std::max(cross, std::fabs(c.gx[i] * u.z - c.gz[i] * u.x)); };
    auto go = [&](const char* cmd, const char* what) {
        tree = 99; wet = along = cross = 0; CHECK(Cmd(s.board, cmd)["ok"].Bool(), "goto"); double t0 = s.t; Run e = Run::ToPark; int at = 0; double len = 0, near = 0; last = x->p;
        for (int i = 0; i < 60 * 900; i++) { step(); look(); double m = Dist(last, x->p); len += m; if (built(x->p) < 4) near += m; last = x->p; e = s.board.Runs().at("hauler_2").st; if (s.board.Runs().at("hauler_2").planning) std::this_thread::sleep_for(std::chrono::milliseconds(2)); if (e == Run::Parked || e == Run::Blocked) break; at++; }
        printf("    %s: %s after %.0f s, %.0f m driven, %.0f%% within 4 m of the built roads, slope along %.2f across %.2f, water %.2f m, nearest tree %.1f m\n", what, s.board.Runs().at("hauler_2").why.c_str(), s.t - t0, len, 100 * near / len, along, cross, wet, tree);
        CHECK(e == Run::Parked, "arrives"); CHECK(wet < 0.7 && tree > 1.5 && along < 0.6, "dry, clear of trees, not too steep");
        return near / len;
    };
    double share = go(R"({"op":"machine.goto","name":"hauler_2","x":290.7,"z":202.6})", "Hauler 2 to the feeder"); CHECK(share > 0.7, "by the roads that were built: %.2f", share);
    // a round from the mine's load spot, with hills that pull: up full, back empty
    if (getenv("FLEET_ROUND")) {
        s.hills = std::shared_ptr<const CostGrid>(s.board.Ground(), [](const CostGrid*) {}); x->p = {378.6, -531.1}; x->hf = -73.3 * DEG; x->g = 0; x->v = 0;
        for (bool full : {true, false}) {
            x->kg = full ? 10400 : 0; for (int i = 0; i < 30; i++) step(); double back = 0, top = 0, dnf = 0, lean = 0, stood = 0, t0 = s.t; Run e = Run::ToPark;
            Cmd(s.board, full ? R"({"op":"machine.goto","name":"hauler_2","x":290.7,"z":202.6})" : R"({"op":"machine.goto","name":"hauler_2","x":378.6,"z":-531.1,"h":-73.3})");
            for (int i = 0; i < 60 * 900; i++) { step(); if (s.board.Runs().at("hauler_2").planning) { std::this_thread::sleep_for(std::chrono::milliseconds(2)); t0 = s.t; } int k = c.At(x->p); V2 u = Dir(x->hf); double up = c.gx[k] * u.x + c.gz[k] * u.z, cr = std::fabs(c.gx[k] * u.z - c.gz[k] * u.x);
                top = std::max(top, x->v); if (s.t - t0 > 20) back = std::min(back, x->v); if (up < -0.15) dnf = std::max(dnf, x->v); lean = std::max(lean, cr * x->v * x->v); if (std::fabs(x->v) < 0.1) stood += 1.0 / 60; e = s.board.Runs().at("hauler_2").st; if (e == Run::Parked || e == Run::Blocked) break; }
            printf("    %s: %s after %.0f s, stood %.0f s, top %.1f m/s, down hills over 15%% at up to %.1f m/s, lean x speed2 %.1f, rolled back at %.2f m/s: %s\n", full ? "full, mine to sell site" : "empty, back to the mine", RunName(e), s.t - t0, stood, top, dnf, lean, -back, s.board.Runs().at("hauler_2").why.c_str());
            CHECK(e == Run::Parked && back > -0.6, "a round over the real hills");
        }
    }
    { Json st0 = StateOf(s.board); printf("    %zu roads, %zu joins in the state\n", st0["roads"].Size(), st0["links"].Size()); CHECK((int)st0["roads"].Size() == nr && st0["links"].Size() > 5, "all roads listed"); }
    go(R"({"op":"machine.goto","name":"hauler_2","x":378.594,"z":-531.0651,"h":-73.3})", "and to Load 1"); CHECK(Dist(x->p, {378.594, -531.0651}) < 1.5, "at Load 1");
    go(R"({"op":"machine.goto","name":"hauler_2","x":314.4651,"z":204.1144,"h":88.95})", "and to Dump 1, on its ramp"); CHECK(Dist(x->p, {314.4651, 204.1144}) < 1.5 && std::fabs(Wrap(x->hf - 88.95 * DEG)) < 10 * DEG, "at Dump 1, the right way round");
    // (wall-clock time: a busy computer can take the thread away for a moment. Planning in the tick would cost 100 ms and more each time)
    printf("    longest tick %.2f ms, %d over 3 ms\n", worst, nslow); CHECK(slow < 80, "the game's tick is not held up: %.0f ms in slow ticks", slow);
}

static Json WorksJob(Board& b, int id) { Json s = StateOf(b); for (size_t i = 0; i < s["works"]["jobs"].Size(); i++) if ((int)s["works"]["jobs"][i]["id"].Num() == id) return s["works"]["jobs"][i]; return Json(); }
static Json WearOf(Board& b, int road) { Json s = StateOf(b); for (size_t i = 0; i < s["works"]["roads"].Size(); i++) if ((int)s["works"]["roads"][i]["road"].Num() == road) return s["works"]["roads"][i]; return Json(); }
static void TestGrading() {
    printf("road works: a dozer grades a road in passes, keeps clear of people, and comes back when the road wears\n");
    sim::World w; w.board.PlanOnOwnThread(false);
    { auto& x = w.Add("dozer_2", {-30, -25}, 0); x.steer = Obs::Steer::Tracks; x.geom = {1.5, 1.5, 0.5, 6}; x.geomKnown = x.canDrive = true; }
    auto D = [&]() -> sim::SimM& { return *w.Find("dozer_2"); };   // (w.m moves when a machine is added)
    w.Add("hauler_2", {60, -40}, 0);
    NavData d; d.grid = Land(300, Flat); w.board.SetNav(d); w.Step(1.0 / 60);
    const std::vector<V2> line{{0, 0}, {0, 40}, {20, 80}}; const double len = 40 + std::hypot(20, 40);
    Json r = Cmd(w.board, R"({"op":"road.set","pts":[[0,0],[0,40],[20,80]],"oneLane":false})"); CHECK(r["ok"].Bool(), "%s", r.Dump().c_str());
    int road = (int)r["id"].Num(); char c[300];
    snprintf(c, sizeof c, R"({"op":"grade.set","dozer":"hauler_2","road":%d})", road); CHECK(!Cmd(w.board, c)["ok"].Bool(), "a hauler is not a dozer");
    CHECK(!Cmd(w.board, R"({"op":"grade.set","dozer":"dozer_2","road":999})")["ok"].Bool(), "no such road");
    snprintf(c, sizeof c, R"({"op":"grade.set","dozer":"dozer_2","road":%d,"width":7})", road); r = Cmd(w.board, c); CHECK(r["ok"].Bool(), "%s", r.Dump().c_str());
    int job = (int)r["id"].Num();
    auto start = [&] { snprintf(c, sizeof c, R"({"op":"grade.start","id":%d})", job); Json a = Cmd(w.board, c); CHECK(a["ok"].Bool(), "start: %s", a.Dump().c_str()); };
    auto offLine = [&](V2 p) { double best = 1e9; for (size_t i = 1; i < line.size(); i++) { double t = SegT(line[i - 1], line[i], p); best = std::min(best, Dist(p, line[i - 1] + (line[i] - line[i - 1]) * t)); } return best; };
    auto runUntil = [&](const char* st, double secs, std::function<void()> each = nullptr) { for (int k = 0; k < secs * 60; k++) { w.Step(1.0 / 60); if (each) each(); if (k % 30 == 0 && WorksJob(w.board, job)["st"].Str() == st) return true; } return false; };

    // 1. one grading: three passes over a 7 m strip, the blade down only on the road
    start(); double worstOff = 0, cutBefore = -1; std::string sts;
    bool done = runUntil("done", 900, [&] {
        if (D().blade < 0) worstOff = std::max(worstOff, offLine(D().p));
        if (cutBefore < 0 && WorksJob(w.board, job)["st"].Str() == "lowering the blade") cutBefore = D().cut;
    });
    Json jj = WorksJob(w.board, job);
    printf("    %s after %.0f s: %d passes, %.0f m graded (%.0f m with the blade down in the sim), blade down at most %.1f m off the road's line\n", jj["st"].Str().c_str(), w.t, (int)jj["passes"].Num(), jj["metres"].Num(), D().cut, worstOff);
    CHECK(done, "the job finishes (%s: %s)", jj["st"].Str().c_str(), jj["why"].Str().c_str());
    CHECK((int)jj["passes"].Num() == 3, "7 m wide: three passes");
    CHECK(cutBefore < 1, "the blade is up on the way to the road (%.1f m cut before)", cutBefore);
    CHECK(D().cut > 0.85 * 3 * len, "every pass graded with the blade down (%.0f of %.0f m)", D().cut, 3 * len);
    CHECK(worstOff < 7 / 2.0 + 1.5, "the blade is only down on the strip (%.1f m off)", worstOff);
    CHECK(D().blade > 0, "the blade is up at the end");
    for (int k = 0; k < 120; k++) w.Step(1.0 / 60);
    CHECK(std::fabs(D().v) < 0.05 && D().in.brake == 1, "braked when done");
    Json wr = WearOf(w.board, road);
    CHECK(wr["cond"].Num() > 99 && wr["graded"].t == Json::NUM && (int)wr["timesGraded"].Num() == 1, "the road is like new: %s", wr.Dump().c_str());

    // 2. a person on the road ahead: it stops short and nothing moves; it goes on when they leave; stop all stops it
    start(); runUntil("grading", 300);
    for (int k = 0; k < 60 * 4; k++) w.Step(1.0 / 60);
    Json pj = WorksJob(w.board, job); V2 ahead = D().p + Dir(D().hf) * 12;
    auto& walker = w.Add("walker_3", ahead, 0); walker.pause = 1e9; double closest = 1e9;
    for (int k = 0; k < 60 * 15; k++) { w.Step(1.0 / 60); closest = std::min(closest, Dist(D().p, walker.p)); }
    printf("    with a person %.0f m ahead on its pass: it stood %.1f m from them (%s)\n", 12.0, closest, WorksJob(w.board, job)["why"].Str().c_str());
    CHECK(closest > 4.5 && std::fabs(D().v) < 0.05, "it stops well short of a person (%.1f m, %.2f m/s)", closest, D().v);
    walker.p = {200, -200}; walker.walkTo = walker.p; V2 here = D().p;
    for (int k = 0; k < 60 * 10; k++) w.Step(1.0 / 60);
    CHECK(Dist(D().p, here) > 3, "goes on once they leave (%.1f m)", Dist(D().p, here));
    Cmd(w.board, R"({"op":"stopall"})"); for (int k = 0; k < 60 * 4; k++) w.Step(1.0 / 60);
    CHECK(std::fabs(D().v) < 0.05 && !WorksJob(w.board, job)["active"].Bool(), "stop all stops grading");

    // 3. upkeep: graded once more, then haul trucks wear the road and the dozer comes back by itself
    Cmd(w.board, R"({"op":"settings.set","settings":{"gradeEveryTrips":5}})");
    snprintf(c, sizeof c, R"({"op":"grade.set","id":%d,"upkeep":true,"below":80})", job); CHECK(Cmd(w.board, c)["ok"].Bool(), "upkeep on");
    start(); CHECK(runUntil("waiting for wear", 900), "graded, it waits for wear (%s)", WorksJob(w.board, job)["st"].Str().c_str());
    auto* h = w.Find("hauler_2"); double before = WearOf(w.board, road)["cond"].Num(); bool back = false;
    for (int lap = 0; lap < 6 && !back; lap++)
        for (double a = 0; a <= 1 && !back; a += 1.0 / (60 * 12)) {   // up and down the road at about 7 m/s
            double sa = lap % 2 ? 1 - a : a; V2 p = sa < 0.5 ? V2{0, 80 * sa} : V2{40 * (sa - 0.5), 40 + 80 * (sa - 0.5)};
            h->p = p; h->v = 0; w.Step(1.0 / 60);
            if (WorksJob(w.board, job)["active"].Bool()) back = true;
        }
    Json wn = WearOf(w.board, road);
    printf("    after the trucks: %.1f trips, condition %.0f%% (from %.0f%%), the dozer %s\n", wn["trips"].Num(), wn["cond"].Num(), before, back ? "came back" : "did not come back");
    CHECK(back, "a worn road brings the dozer back (%s)", wn.Dump().c_str());
    CHECK(WorksJob(w.board, job)["st"].Str() != "waiting for wear", "grading again");
    Cmd(w.board, R"({"op":"stopall"})");
    // 4. the plan keeps the job
    Board b2; std::string err; CHECK(b2.LoadPlan(w.board.PlanJson(), &err), "%s", err.c_str());
    Json s2; Json::Parse(b2.PlanJson(), s2); CHECK(s2["gradeJobs"].Size() == 1 && s2["gradeJobs"][(size_t)0]["upkeep"].Bool(), "saved with the plan: %s", s2["gradeJobs"].Dump().c_str());
    // 5. the controls lab moves the blade
    for (int k = 0; k < 60 * 3; k++) w.Step(1.0 / 60);
    double b0 = D().blade; CHECK(Cmd(w.board, R"({"op":"machine.test","name":"dozer_2","what":"bladedown"})")["ok"].Bool(), "blade test");
    for (int k = 0; k < 60; k++) w.Step(1.0 / 60);
    CHECK(D().blade < b0 - 0.2, "the blade went down (%.2f to %.2f)", b0, D().blade);
}

// stuck at run time on what the map does not show: a stump, a bank, a soft climb, mud, wedged between two rocks. It should notice
// soon, stop pushing, back out along its own track, remember the spot and go another way; and only when that fails stand and say so
struct StuckRes { Run end = Run::Idle; double t = 0, push = 0, longest = 0; int blocked = 0, stucks = 0; std::string why; V2 at; };
static int CountLog(Board& b) {   // times it found itself stuck (and, before, backed off from something it did not get on over)
    Json s = StateOf(b); int n = 0; for (size_t i = 0; i < s["log"].Size(); i++) { std::string t = s["log"][i]["text"].Str(); if (t.find(": stuck") != std::string::npos || t.find("does not get on there") != std::string::npos) n++; } return n;
}
static StuckRes GoStuck(sim::World& w, const std::string& cmd, double seconds, bool untilBlocked = true, std::function<void()> each = nullptr) {
    StuckRes res; auto* x = w.Find("hauler_2"); double t0 = w.t, run = 0; bool was = false; int s0 = CountLog(w.board);
    Cmd(w.board, cmd.c_str());
    for (int k = 0; k < seconds * 60; k++) {
        w.Step(1.0 / 60); if (each) each();
        const TruckRun& r = w.board.Runs().at("hauler_2");
        bool pushing = std::fabs(x->in.drive) > 0.25 && std::fabs(x->v) < 0.1; if (pushing) { res.push += 1.0 / 60; run += 1.0 / 60; res.longest = std::max(res.longest, run); } else run = 0;
        bool bl = r.st == Run::Blocked; if (bl && !was) res.blocked++; was = bl;
        if (r.st == Run::Parked || (untilBlocked && bl)) break;
    }
    const TruckRun& r = w.board.Runs().at("hauler_2"); res.end = r.st; res.t = w.t - t0; res.why = r.why; res.stucks = CountLog(w.board) - s0; res.at = x->p;
    return res;
}
static void Said(const char* what, const StuckRes& r, Board* b = nullptr) {
    if (b && getenv("FLEET_DBG")) { Json s = StateOf(*b); for (size_t i = 0; i < s["log"].Size(); i++) printf("      %5.0f %s\n", s["log"][i]["t"].Num(), s["log"][i]["text"].Str().c_str()); } printf("    %s: %s at %.0f,%.0f after %.0f s, pushed without moving %.0f s (at most %.1f s at a time), stuck %d times, blocked %d times: %s\n", what, RunName(r.end), r.at.x, r.at.z, r.t, r.push, r.longest, r.stucks, r.blocked, r.why.c_str()); }
static void TestStuck() {
    printf("stuck on what the map does not show\n");
    auto world = [](sim::World& w, std::shared_ptr<NavGrid> map) { w.board.PlanOnOwnThread(false); w.Add("hauler_2", {0, -60}, 0); NavData d; d.grid = map ? map : Land(300, Flat); w.board.SetNav(d); w.Step(1.0 / 60); };
    const std::string there = R"({"op":"machine.goto","name":"hauler_2","x":0,"z":60})", back = R"({"op":"machine.goto","name":"hauler_2","x":0,"z":-60})";
    {   // a stump on the straight line
        sim::World w; world(w, nullptr); w.rocks.push_back({{-2.2, 0}, 0.8}); StuckRes r = GoStuck(w, there, 300, false); Said("a stump on the way", r);
        CHECK(r.end == Run::Parked && Dist(w.Find("hauler_2")->p, {0, 60}) < 2.2, "gets round the stump"); CHECK(r.longest < 7, "stops pushing soon: %.1f s", r.longest); CHECK(r.blocked == 0, "not blocked on the way");
        // what it got stuck on is its own, for that trip only: nothing on the map for the others, and forgotten once it got there
        // (live 18 Dec: the board-wide "bad ground" taken away). Set down where it started: it finds its way round again
        CHECK(!StateOf(w.board).Has("badSpots"), "no bad ground on the map");
        CHECK(w.board.Runs().at("hauler_2").stuckSpots.empty(), "forgotten once it got there");
        { auto* x = w.Find("hauler_2"); x->p = {0, -60}; x->hf = 0; x->g = 0; x->v = 0; for (int i = 0; i < 60; i++) w.Step(1.0 / 60);
          StuckRes b = GoStuck(w, there, 300, false); Said("the same way again", b);
          CHECK(b.end == Run::Parked && b.blocked == 0 && b.stucks <= 2, "gets round it again (%d stucks)", b.stucks); }
    }
    {   // a bank the map does not have: 6 m up over 6 m, across the way
        sim::World w; auto truth = Land(300, [](double x, double z) { return std::fabs(x) < 12 ? 6 * Cl(std::min((z + 6) / 6, (14 - z) / 6), 0, 1) : 0.0; }); w.hills = MakeCostGrid(*truth); world(w, nullptr);
        double ymax = 0; StuckRes r = GoStuck(w, there, 300, false, [&] { ymax = std::max(ymax, w.Find("hauler_2")->y); }); Said("a bank across the way", r, &w.board); printf("    highest %.1f m\n", ymax); auto* x = w.Find("hauler_2");
        CHECK(r.end == Run::Parked && Dist(x->p, {0, 60}) < 2.2, "gets round the bank"); CHECK(r.longest < 7, "stops pushing soon: %.1f s", r.longest);
        CHECK(!StateOf(w.board).Has("badSpots"), "no bad ground on the map");
    }
    {   // a ramp the map knows, but wet: the wheels spin on it. A long gentle ramp to the side is firm
        auto step = Land(400, [](double x, double z) { double len = std::fabs(x) < 14 ? 20 : x > 40 && x < 75 ? 75 : 3; return 6 * Cl((z + len / 2) / len, 0, 1); });
        auto truth = MakeCostGrid(*step); for (int k = 0; k < truth->h; k++) for (int i = 0; i < truth->w; i++) { double X = truth->x0 + i, Z = truth->z0 + k; if (std::fabs(X) < 16 && std::fabs(Z) < 14) truth->bog[(size_t)k * truth->w + i] = 1; }
        sim::World w; w.hills = truth; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {0, -70}, 0); NavData d; d.grid = step; w.board.SetNav(d); w.Step(1.0 / 60);
        StuckRes r = GoStuck(w, R"({"op":"machine.goto","name":"hauler_2","x":0,"z":70})", 400, false); Said("wheels spin on a wet ramp", r, &w.board);
        CHECK(r.end == Run::Parked && Dist(w.Find("hauler_2")->p, {0, 70}) < 2.2, "up the other ramp"); CHECK(r.longest < 7, "stops pushing soon: %.1f s", r.longest);
    }
    {   // soft mud on the way
        sim::World w; world(w, nullptr); w.mud.push_back({{0, 0}, 7, 2.4}); StuckRes r = GoStuck(w, there, 400, false); Said("bogged in mud", r, &w.board);
        CHECK(r.end == Run::Parked && Dist(w.Find("hauler_2")->p, {0, 60}) < 2.2, "out of the mud and round it"); CHECK(r.longest < 7, "stops pushing soon: %.1f s", r.longest);
    }
    {   // wedged: a rock at its nose and one at its tail. Nothing it can do: it says so, where, and does not wear itself out
        sim::World w; world(w, nullptr); auto* x = w.Find("hauler_2"); w.rocks.push_back({{0, -57}, 0.8}); w.rocks.push_back({{0, -68.9}, 0.8});
        StuckRes r = GoStuck(w, there, 30 * 60, false); Said("wedged between two rocks, half an hour", r); Json m; Json s = StateOf(w.board); for (size_t i = 0; i < s["machines"].Size(); i++) if (s["machines"][i]["name"].Str() == "hauler_2") m = s["machines"][i]["run"];
        CHECK(r.end == Run::Blocked && Dist(x->p, {0, -60}) < 1.5, "stands, blocked"); CHECK(r.push < 120, "does not keep pushing: %.0f s in half an hour", r.push);
        CHECK(m["stuckAt"].Size() == 2 && Dist({m["stuckAt"][(size_t)0].Num(), m["stuckAt"][1].Num()}, x->p) < 8, "the place is shown: %s", m.Dump().c_str());
    }
    {   // a person walks up behind it as it would back out: it waits for them, and goes on when they have gone
        sim::World w; world(w, nullptr); w.rocks.push_back({{-2.2, 0}, 0.8}); w.Add("walker", {30, -80}, 0).pause = 1e9; auto* x = w.Find("hauler_2"); double near = 1e9, put = -1, waited = 0;
        StuckRes r = GoStuck(w, there, 400, false, [&] {
            auto* q = w.Find("walker"); if (put < 0 && x->p.z > -8 && std::fabs(x->v) < 0.05 && x->in.drive <= 0.05) { put = w.t; q->p = x->p - Dir(x->hf) * 13; }
            if (put > 0 && w.board.Runs().at("hauler_2").why.find("person") != std::string::npos) waited += 1.0 / 60;
            if (put > 0 && w.t - put > 60) q->p = {40, -40};   // and away again
            else if (put > 0 && x->v < -0.05) near = std::min(near, Dist(q->p, x->p - Dir(x->hf) * 7.5)); });
        Said("someone behind it when it backs out", r); printf("    waited %.0f s for them; its tail no nearer than %.1f m to them while it backed\n", waited, near);
        CHECK(put > 0 && near > 4 && waited > 20, "never backs at a person: %.1f m", near); CHECK(r.end == Run::Parked, "gets there once they have gone");
    }
    {   // an older page that still asks to clear the bad ground: no harm
        sim::World w; world(w, nullptr); CHECK(Cmd(w.board, R"({"op":"stuck.clear"})")["ok"].Bool(), "stuck.clear still answers");
    }
}

// two trucks that hold each other up and twitch: a creep and a stop every few ticks is no headway. Per truck on its way: the longest
// time it got no more than 5 m from where it was (its turn at the load spot, and loading and tipping, not counted)
static void TestTwitch() {
    printf("trucks that only twitch\n");
    {   // head on, no map: each stands in the other's way; the first in name order creeps up to 3 m, which clears its own hold-up,
        // and stops again: for ever, unless no headway counts
        sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {0, -40}, 0); w.Add("hauler_3", {0, 40}, 180); w.Step(1.0 / 60);
        Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":0,"z":60})"); Cmd(w.board, R"({"op":"machine.goto","name":"hauler_3","x":0,"z":-60})");
        std::map<std::string, std::pair<V2, double>> at; double worst = 0; int parked = 0;
        for (int i = 0; i < 60 * 60 * 6 && parked < 2; i++) {
            w.Step(1.0 / 60); parked = 0;
            for (auto& kv : w.board.Runs()) { auto* x = w.Find(kv.first); auto& a = at[kv.first]; if (kv.second.st == Run::Parked) parked++; if (kv.second.st != Run::ToPark || Dist(x->p, a.first) > 5) a = {x->p, w.t}; worst = std::max(worst, w.t - a.second); }
        }
        printf("    head on, no map: %d of 2 there after %.0f s, no headway for %.0f s at most, closest %.1f m\n", parked, w.t, worst, Dist(w.Find("hauler_2")->p, w.Find("hauler_3")->p));
        CHECK(parked == 2 && worst < 90, "they get past each other");
    }
    const char* only = getenv("FLEET_TWITCH");
    for (int ground = 0; ground < 2; ground++) for (int order = 0; order < 2; order++) for (double slip : {0.88, 1.0}) for (int still1 = 0; still1 < 3; still1++) {
        char key[40]; snprintf(key, sizeof key, "%d%d%d%d", ground, order, slip > 0.9, still1); if (only && strcmp(only, key) && strcmp(only, "all")) continue;
        if (!only && strcmp(key, "1101")) continue;   // (the one that jammed: two trucks twitching for 448 s)
        sim::World w; w.slip = slip; w.board.PlanOnOwnThread(false); w.Add("large_loader_2", {0, -8}, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_2"}); if (still1) { w.loaders[0].still = true; w.m[0].p = {0, -3.5}; w.bucketSeconds = 2; }
        w.Add(order ? "hauler_3" : "hauler_2", {40, -30}, -90); w.Add(order ? "hauler_2" : "hauler_3", {56, -30}, -90); w.Add("dozer_1", {-30, 20}, 45);
        if (ground) { NavData d; d.grid = Land(300, Flat); w.board.SetNav(d); }
        if (still1 == 2) for (auto& m : w.m) m.glue = true, m.engineDelay = 1.4;
        w.Step(1.0 / 60); int job = (int)Cmd(w.board, R"({"op":"dig.here","loader":"large_loader_2","x":0,"z":0,"h":0})")["job"].Num(), dump = (int)Cmd(w.board, R"({"op":"place.set","kind":"dump","x":-60,"z":-60,"h":-135})")["id"].Num();
        char c[200]; snprintf(c, sizeof c, R"({"op":"job.set","id":%d,"dump":%d,"trucks":["hauler_2","hauler_3"]})", job, dump); Cmd(w.board, c); snprintf(c, sizeof c, R"({"op":"job.start","id":%d})", job); Cmd(w.board, c);
        std::map<std::string, std::pair<V2, double>> at; double worst = 0; std::string who;
        for (int i = 0; i < 60 * 60 * 15; i++) {
            w.Step(1.0 / 60);
            for (auto& kv : w.board.Runs()) {
                const TruckRun& r = kv.second; auto* x = w.Find(kv.first); auto& a = at[kv.first];
                bool going = (r.st == Run::ToLoad || r.st == Run::ToDump) && r.waitingFor.rfind("waiting its turn", 0) != 0;
                if (!going || Dist(x->p, a.first) > 5) a = {x->p, w.t};
                if (w.t - a.second > worst) { worst = w.t - a.second; who = kv.first + ": " + r.why; }
            }
        }
        int loads = 0; for (auto& kv : w.board.Runs()) loads += kv.second.loads;
        printf("    ground %d, order %d, slip %.2f, loader %d: %d loads in 15 minutes, no headway for %.0f s at most (%s)\n", ground, order, slip, still1, loads, worst, who.c_str());
        CHECK(worst < 120, "no truck stands for ever in another's way: %.0f s", worst);
}

    }
// things that stand still on or beside the way: a truck plans round them before it gets there, rather than drive up, stop and
// go round after waiting. The time lost against the same drive without them, the closest its body comes to theirs, how long it stood
static double Gap(const sim::SimM& a, const sim::SimM& b) {
    auto discs = [](const sim::SimM& x) { std::vector<V2> d; if (x.kind == Kind::Person) return std::vector<V2>{x.p}; Geometry G = GeometryOf(x.kind); V2 hinge = x.p - Dir(x.hf) * G.lf;
        for (double k = -0.8; k <= G.lf + 0.01; k += 1.0) { d.push_back(x.p - Dir(x.hf) * k); } for (double k = 0.8; k <= G.lr + 2.6; k += 1.0) d.push_back(hinge - Dir(x.HR()) * k); return d; };
    double r = a.kind == Kind::Person || b.kind == Kind::Person ? 1.35 + 0.4 : 2.7, best = 1e9;
    for (V2 p : discs(a)) for (V2 q : discs(b)) best = std::min(best, Dist(p, q) - r);
    return best;
}
static void TestStanding() {
    printf("things that stand in the way: planned round early\n");
    const char* only = getenv("FLEET_SCN");
    struct Scn { const char* name; const char* who; V2 at; double h; bool road, cut, works; V2 from, to; double fromH; };
    const std::vector<Scn> scns{
        {"a broken-down hauler on the haul road", "hauler_9", {0, 2.2}, 90, true, false, false, {-140, 2.2}, {140, 2.2}, 90},
        {"the same in a cutting with no room beside it", "hauler_9", {0, 0}, 90, true, true, false, {-140, 0}, {140, 0}, 90},
        {"a dozer parked across a yard", "dozer_9", {0, 0}, 90, false, false, false, {0, -80}, {0, 80}, 0},
        {"a loader working next to the way", "large_loader_9", {6, 0}, -90, false, false, true, {0, -80}, {0, 80}, 0},
        {"a person standing on the road", "walker_9", {0, 2.2}, 0, true, false, false, {-140, 2.2}, {140, 2.2}, 90},
        {"a feeder at the side of the road", "feeder_9", {0, 4.5}, 90, true, false, false, {-140, 2.2}, {140, 2.2}, 90},
    };
    for (size_t si = 0; si < scns.size(); si++) {
        const Scn& sc = scns[si]; if (only && atoi(only) != (int)si) continue;
        double took = 0;
        for (int with = 0; with < 3; with++) {   // without it, there from the start, put there while the truck is on its way
            sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", sc.from, sc.fromH);
            auto put = [&] { auto& o = w.Add(sc.who, sc.at, sc.h); o.pause = 1e9; }; if (with == 1) put();
            NavData d; d.grid = Land(400, sc.cut ? [](double, double z) { return std::fabs(z) > 5 ? 6.0 : 0.0; } : std::function<double(double, double)>(Flat)); w.board.SetNav(d); w.Step(1.0 / 60);
            if (sc.road) CHECK(Cmd(w.board, R"({"op":"road.set","pts":[[-160,0],[-80,0],[0,0],[80,0],[160,0]],"oneLane":false})")["ok"].Bool(), "road");
            for (int i = 0; i < 30; i++) w.Step(1.0 / 60);
            char c[200]; snprintf(c, sizeof c, R"({"op":"machine.goto","name":"hauler_2","x":%g,"z":%g,"h":%g})", sc.to.x, sc.to.z, sc.fromH); CHECK(Cmd(w.board, c)["ok"].Bool(), "goto");
            double t0 = w.t, still = 0, gap = 1e9; int plans0 = w.board.Runs().at("hauler_2").planId; std::string why;
            Run e = Drive(w, "hauler_2", 240, [&] {
                if (with == 2 && !w.Find(sc.who) && w.t - t0 > 6) put();
                sim::SimM* o = w.Find(sc.who); sim::SimM* x = w.Find("hauler_2");
                if (o && sc.works) { double ph = std::fmod(w.t, 16.0), v = ph < 8 ? 0.4 : -0.4; o->v = -v; o->p = {3.2 + std::fabs(ph - 8) * 0.4, sc.at.z}; }   // its bucket to 1.6 m from the line and back, again and again
                if (o) gap = std::min(gap, Gap(*x, *o));
                const TruckRun& r = w.board.Runs().at("hauler_2"); if (std::fabs(x->v) < 0.1 && !r.ask && !r.planning && r.st == Run::ToPark) { still += 1.0 / 60; if (with && r.why.find("waiting") != std::string::npos) why = r.why; }
            });
            if (with && getenv("FLEET_DBG")) { for (auto& q : w.board.Runs().at("hauler_2").path.pts) printf("%.1f,%.1f%s ", q.p.x, q.p.z, q.road ? "=" : ""); printf("\n"); }
            int plans = w.board.Runs().at("hauler_2").planId - plans0; sim::SimM* x = w.Find("hauler_2");
            if (!with) { took = w.t - t0; continue; }
            bool there = e == Run::Parked && Dist(x->p, sc.to) < 1.5; double lost = w.t - t0 - took;
            printf("    %s, %s: %s in %.0f s (%.0f s lost), stood %.0f s, closest %.1f m, %d routes%s%s\n", sc.name, with == 1 ? "from the start" : "put there on the way", there ? "arrives" : RunName(e), w.t - t0, lost, still, gap, plans, why.empty() ? "" : "; ", why.c_str());
            if (sc.cut) { CHECK(!there && why.find(sc.who) != std::string::npos && gap > 3, "no room to go round: waits and says why (%s)", why.c_str()); continue; }
            CHECK(there, "%s: arrives (%s)", sc.name, w.board.Runs().at("hauler_2").why.c_str());
            CHECK(gap > (sc.works || sc.who[0] == 'w' ? 2.5 : sc.who[0] == 'f' ? 0.3 : 1.0), "%s: keeps clear (%.1f m)", sc.name, gap);   // (how long a feeder is, and which way it lies, the board does not know)
            CHECK(still < 1 && lost < 12, "%s: goes round without stopping (stood %.0f s, %.0f s lost)", sc.name, still, lost);
        }
    }
}

// moving things near a truck's route: it drives 160 m north over open ground while something moves near or across its way
//   0 a player's truck crosses at 5 m/s; 1 one crosses at 3 m/s and stops on the route for 6 s; 2 a person walks across;
//   3 a person walks down the route's edge towards it; 4 another board truck comes the other way; 5 a loader backs into its lane;
//   6 a player's truck comes the other way down the middle of the open ground at 4 m/s, and does not keep right
struct MoveRes { double arrive = -1, arrive2 = -1, clear = 1e9, person = 1e9, personMoving = 1e9, decel = 0; int contacts = 0; std::string why; };
static double BodyClear(const sim::SimM& a, const sim::SimM& b) {   // as World::MinClearance, for one pair
    auto discs = [](const sim::SimM& x) { std::vector<std::pair<V2, double>> d; if (x.kind == Kind::Person) { d.push_back({x.p, 0.4}); return d; }
        Geometry G = GeometryOf(x.kind); V2 hinge = x.p - Dir(x.hf) * G.lf;
        for (double k = -0.8; k <= G.lf + 0.01; k += 1.0) d.push_back({x.p - Dir(x.hf) * k, 1.35});
        for (double k = 0.8; k <= G.lr + 2.6; k += 1.0) d.push_back({hinge - Dir(x.HR()) * k, 1.35});
        return d; };
    double best = 1e9; for (auto& p : discs(a)) for (auto& q : discs(b)) best = std::min(best, Dist(p.first, q.first) - p.second - q.second); return best;
}
static MoveRes MoveCase(int what, double tMeet, bool ground, bool with) {
    sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {0, what == 4 ? -85.0 : -80.0}, 0);
    if (getenv("FLEET_DBG") && atoi(getenv("FLEET_DBG")) > 2) w.board.SetLog([](const char* l) { printf("        log: %s\n", l); });
    const char* other = what <= 1 || what == 6 ? "truck_9" : what <= 3 ? "walker_2" : what == 4 ? "hauler_3" : "large_loader_9";
    auto& o0 = w.Add(other, what == 4 ? V2{0, 85} : V2{300, 300}, what == 4 ? 180 : 0); o0.pause = 1e9;
    if (ground) { NavData d; d.grid = Land(400, Flat); w.board.SetNav(d); }
    w.Step(1.0 / 60); Cmd(w.board, what == 4 ? R"({"op":"machine.goto","name":"hauler_2","x":0,"z":70,"h":0})" : R"({"op":"machine.goto","name":"hauler_2","x":0,"z":80,"h":0})");
    if (what == 4 && with) Cmd(w.board, R"({"op":"machine.goto","name":"hauler_3","x":0,"z":-70,"h":180})");
    if (what == 4 && !with) o0.p = {300, 300};
    // where the scripted one is at time t (false: leave it to the simulator)
    auto script = [&](double t, V2& p, double& h, double& v) {
        if (!with || what == 4) return false;
        if (what == 0) { double x = Cl(-70 + 5 * (t - (tMeet - 14)), -70, 70); p = {x, 0}; h = 90 * DEG; v = x > -70 && x < 70 ? 5 : 0; return true; }
        if (what == 1) { double u = t - (tMeet - 70 / 3.0), x = u < 70 / 3.0 ? -70 + 3 * u : u < 70 / 3.0 + 6 ? 0 : 3 * (u - 70 / 3.0 - 6); x = Cl(x, -70, 70); p = {x, 0}; h = 90 * DEG; v = (x > -70 && x < 0) || (x > 0 && x < 70) ? 3 : 0; return true; }
        if (what == 6) { double z = Cl(100 - 4 * (t - (tMeet - 25)), -110, 100); p = {1.0, z}; h = 180 * DEG; v = z < 100 && z > -110 ? 4 : 0; return true; }
        if (what == 2) { double x = Cl(-15 + 1.2 * (t - (tMeet - 12.5)), -15, 15); p = {x, 0}; h = 90 * DEG; v = 0; return true; }
        if (what == 3) { double z = Cl(60 - 1.2 * (t - (tMeet - 50)), -60, 60); p = {2.6, z}; h = 180 * DEG; v = 0; return true; }
        // the loader stands beside the route facing away from it, backs 5 m into the lane at 1.5 m/s, waits 8 s, and drives out again
        double u = t - (tMeet - 4), x = u < 0 ? 10 : u < 3.4 ? 10 - 1.5 * u : u < 11.4 ? 4.9 : std::min(10.0, 4.9 + 1.5 * (u - 11.4)); p = {x, 0}; h = 90 * DEG; v = u > 0 && u < 3.4 ? -1.5 : u > 11.4 && x < 10 ? 1.5 : 0; return true;
    };
    MoveRes res; double vPrev = 0, tPrev = 0; std::string last;
    auto* a = w.Find("hauler_2"); auto* b = w.Find(other);
    for (int i = 0; i < 60 * 150; i++) {
        V2 p; double h, v; if (script(w.t + 1.0 / 60, p, h, v)) { b->p = p; b->hf = h; b->v = v; b->g = 0; }
        w.Step(1.0 / 60);
        if (script(w.t, p, h, v)) { b->p = p; b->hf = h; b->v = v; b->g = 0; }
        double c = BodyClear(*a, *b);
        if (b->kind == Kind::Person) { res.person = std::min(res.person, c); if (std::fabs(a->v) > 0.2 && Dot(b->p - a->p, Dir(a->hf)) > -2) res.personMoving = std::min(res.personMoving, c); }   // (driving towards them, not away)
        else { if (c < 0 && res.clear >= 0) res.contacts++; res.clear = std::min(res.clear, c); }
        if (w.t - tPrev >= 0.5) { res.decel = std::max(res.decel, (vPrev - a->v) / (w.t - tPrev)); vPrev = a->v; tPrev = w.t; }
        auto& rs = w.board.Runs(); auto r2 = rs.find("hauler_2"), r3 = rs.find("hauler_3");
        if (res.arrive < 0 && r2 != rs.end() && r2->second.st == Run::Parked) res.arrive = w.t;
        if (res.arrive2 < 0 && r3 != rs.end() && r3->second.st == Run::Parked) res.arrive2 = w.t;
        if (r2 != rs.end() && r2->second.why != last) { last = r2->second.why; if (getenv("FLEET_DBG") && atoi(getenv("FLEET_DBG")) > 1) printf("      %.1f s: %s (%.1f m/s at %.1f,%.0f, route %.1f m on at %.1f; other at %.1f,%.1f)\n", w.t, last.c_str(), a->v, a->p.x, a->p.z, r2->second.s, r2->second.path.At(r2->second.s + 10).x, b->p.x, b->p.z); }
        static std::string last3; if (r3 != rs.end() && r3->second.why != last3) { last3 = r3->second.why; if (getenv("FLEET_DBG") && atoi(getenv("FLEET_DBG")) > 1) printf("      %.1f s: hauler_3 %s (%.1f m/s at %.1f,%.1f)\n", w.t, last3.c_str(), b->v, b->p.x, b->p.z); }
        if (res.arrive > 0 && (what != 4 || !with || res.arrive2 > 0)) break;
    }
    return res;
}
static void TestMoving() {
    const char* names[] = {"a player's truck crosses at 5 m/s", "a player's truck crosses at 3 m/s and stops on the route for 6 s", "a person walks across", "a person walks down the edge of the route towards it", "another board truck comes the other way", "a loader backs into its lane", "a player's truck comes the other way and does not keep right"};
    for (int what = 0; what < 7; what++) for (int ground = 0; ground < 2; ground++) {
        if (getenv("FLEET_CASE") && atoi(getenv("FLEET_CASE")) != what) continue;
        MoveRes alone = MoveCase(what, 0, ground, false); double lost = 0, worst = 1e9, person = 1e9, personMoving = 1e9, decel = 0; int contacts = 0, n = 0, failed = 0;
        for (double tMeet : what == 4 ? std::vector<double>{0} : std::vector<double>{11, 14, 17, 20}) {
            MoveRes r = MoveCase(what, tMeet, ground, true); n++;
            if (getenv("FLEET_DBG")) printf("      meet at %.0f s: arrives %.0f s / %.0f s, clear %.2f, person %.1f / %.1f moving, braking %.1f\n", tMeet, r.arrive, r.arrive2, r.clear, r.person, r.personMoving, r.decel);
            if (r.arrive < 0 || (what == 4 && r.arrive2 < 0)) failed++;
            lost += (std::max(r.arrive, r.arrive2) < 0 ? 150 : std::max(r.arrive, r.arrive2)) - alone.arrive; worst = std::min(worst, r.clear); person = std::min(person, r.person); personMoving = std::min(personMoving, r.personMoving); decel = std::max(decel, r.decel); contacts += r.contacts;
        }
        printf("    %s, ground %s: %.0f s lost on average (alone %.0f s), ", names[what], ground ? "known" : "unknown", lost / n, alone.arrive);
        if (what == 2 || what == 3) printf("nearest the person %.1f m, %.1f m while driving towards them", person, personMoving); else printf("closest %.2f m, %d contacts", worst, contacts);
        printf(", hardest braking %.1f m/s2%s\n", decel, failed ? ", DID NOT ARRIVE" : "");
        CHECK(!failed, "arrives"); CHECK(contacts == 0, "no contact");
        if (what == 2 || what == 3) CHECK(personMoving > 6, "keeps away from the person while it drives towards them: %.1f m", personMoving); else if (what != 6) CHECK(worst > 0.5, "clear of it: %.2f m", worst);
    }
}

// Tight places: no room for a loop, so it must turn in several goes (forward, back, forward), back out along a line, or back a
// little for a better angle. The simulator has no walls: what is counted is how long any part of the body stood over ground it
// could not be on (a wall, a drop), as well as whether it got there and how many times it changed direction.
static void TestTurns() {
    printf("turning round in tight places\n");
    const char* only = getenv("FLEET_TURN");
    auto cut = [](double W, double len, double padW, double padL) { return [=](double x, double z) {   // a dead-end cutting W wide from z = -len to 0, a pad at its end
        if (z < -len) return 0.0; if (z <= 0 && std::fabs(x) < W / 2) return 0.0; if (z > 0 && z < padL && std::fabs(x) < padW / 2) return 0.0; return 6.0; }; };
    auto bay = [](double x, double z) { if (z > -46 && z < -30 && x > -80) return 0.0; if (z >= -30 && z < 0 && std::fabs(x) < 8) return 0.0; return 6.0; };   // a load bay off a 16 m bench, open to the east
    auto bench = [](double W) { return [=](double x, double) { return std::fabs(x) < W / 2 ? 0.0 : x > 0 ? 6.0 : -6.0; }; };   // a ledge along a hillside: rock above, a drop below
    struct M { const char* n; Obs::Steer s; Geometry g; };
    M hauler{"hauler_2", Obs::Steer::Hinge, {1.9, 3.0, 40 * DEG, 10.5}}, truck{"truck_2", Obs::Steer::Wheels, {4.2, 0, 35 * DEG, 9.5}}, loader{"large_loader_2", Obs::Steer::Hinge, {1.76, 1.76, 40 * DEG, 9}}, dozer{"dozer_2", Obs::Steer::Tracks, {1.5, 1.5, 0.5, 6}};
    struct C { const char* what; std::function<double(double, double)> y; M m; V2 p; double h; V2 to; double toH; std::vector<V2> road; };
    std::vector<C> cs{
        {"dead-end cutting 16 m wide, 120 m long, hauler", cut(16, 120, 16, 0), hauler, {0, -6}, 0, {0, -150}, 180, {}},
        {"dead-end cutting 16 m wide, rigid truck", cut(16, 120, 16, 0), truck, {0, -6}, 0, {0, -150}, 180, {}},
        {"dead-end cutting 13 m wide, loader", cut(13, 120, 13, 0), loader, {0, -6}, 0, {0, -150}, 180, {}},
        {"dead-end cutting 9 m wide, dozer", cut(9, 120, 9, 0), dozer, {0, -5}, 0, {0, -150}, 180, {}},
        {"load bay facing its wall, off a 16 m bench, hauler", bay, hauler, {0, -4}, 0, {110, -38}, 90, {}},
        {"load bay facing its wall, rigid truck", bay, truck, {0, -4}, 0, {110, -38}, 90, {}},
        {"bench 16 m wide, sent back the way it came, hauler", bench(16), hauler, {0, 0}, 0, {0, -90}, 180, {}},
        {"bench 18 m wide, rigid truck", bench(18), truck, {0, 0}, 0, {0, -90}, 180, {}},
        {"one-lane road ending at an 18 m pad, facing the end, hauler", cut(12, 100, 18, 18), hauler, {0, 10}, 0, {0, -125}, 180, {{0, -130}, {0, -60}, {0, 8}}},
        {"one-lane road ending at an 18 m pad, rigid truck", cut(12, 100, 18, 18), truck, {0, 10}, 0, {0, -125}, 180, {{0, -130}, {0, -60}, {0, 8}}},
    };
    if (!only || atoi(only) == 3) {
        auto grid = MakeCostGrid(*Land(320, cs[3].y));
        RouteAsk q; q.from = cs[3].p; q.to = cs[3].to; q.toH = PI; q.canBack = false; q.radius = 3.5; q.wb = 3;
        q.noBackOut = true;
        CHECK(!PlanRoute(q, *BuildNet({}, grid.get()), *grid).ok, "no pivot into a wall when reversing is forbidden");
        q.noBackOut = false;
        q.avoid.push_back({{0, -60}, 6, 4});
        CHECK(!PlanRoute(q, *BuildNet({}, grid.get()), *grid).ok, "no reverse through a standing machine");
        q.avoid.clear();
        CHECK(!PlanRoute(q, *BuildNet({{{{0, -40}, {0, -90}}, 1}}, grid.get()), *grid).ok, "no unreserved reverse onto a road");
    }
    int ok = 0, n = 0; double wallAll = 0;
    for (size_t ci = 0; ci < cs.size(); ci++) {
        if (only && atoi(only) != (int)ci) continue;
        const C& c = cs[ci]; sim::World w; w.board.PlanOnOwnThread(false); auto& m = w.Add(c.m.n, c.p, c.h); m.steer = c.m.s; m.geom = c.m.g; m.geomKnown = m.canDrive = true;
        static sim::World* logW; logW = &w; if (getenv("FLEET_LOG")) w.board.SetLog([](const char* s) { printf("      [%.0f] %s\n", logW->t, s); });
        NavData d; d.grid = Land(320, c.y); if (c.road.size()) d.roads.push_back({"r", "Cut road", c.road}); w.board.SetNav(d); w.Step(1.0 / 60);
        if (c.road.size()) Cmd(w.board, R"({"op":"road.set","id":-1,"name":"Cut road","oneLane":true})");
        char q[200]; snprintf(q, sizeof q, R"({"op":"machine.goto","name":"%s","x":%g,"z":%g,"h":%g})", c.m.n, c.to.x, c.to.z, c.toH); CHECK(Cmd(w.board, q)["ok"].Bool(), "goto");
        auto* x = w.Find(c.m.n); double wall = 0, back = 0, t0 = w.t; int cusps = 0, dir = 0, blocked = 0; bool wasB = false; Run e = Run::ToPark; V2 last = x->p; std::string firstWhy;
        for (int i = 0; i < 60 * 300; i++) {
            w.Step(1.0 / 60); const TruckRun& r = w.board.Runs().at(c.m.n); e = r.st; if (e == Run::Parked) break;
            if (e == Run::Blocked && !wasB) { blocked++; if (firstWhy.empty()) firstWhy = r.why; } wasB = e == Run::Blocked;
            double mv = Dot(x->p - last, Dir(x->hf)); if (x->v < -0.05) back += std::fabs(mv); last = x->p;
            int dd = x->v > 0.15 ? 1 : x->v < -0.15 ? -1 : 0; if (dd && dd != dir) { if (dir) cusps++; dir = dd; }
            Geometry G = c.m.g; double hr = c.m.s == Obs::Steer::Hinge ? x->HR() : x->hf; V2 hinge = x->p - Dir(x->hf) * G.lf; bool in = false;
            for (double k = -0.8; k <= G.lf + 0.01; k += 1.0) if (std::fabs(c.y((x->p - Dir(x->hf) * k).x, (x->p - Dir(x->hf) * k).z)) > 0.5) in = true;
            for (double k = 0.8; k <= G.lr + 2.6; k += 1.0) { V2 b = hinge - Dir(hr) * k; if (std::fabs(c.y(b.x, b.z)) > 0.5) in = true; }
            if (in) wall += 1.0 / 60;
            if (getenv("FLEET_LOG") && atoi(getenv("FLEET_LOG")) > 1 && i % 30 == 0) printf("      %.1f: %.1f,%.1f h %.0f g %.0f v %.1f%s | %s, %zu legs\n", w.t, x->p.x, x->p.z, x->hf / DEG, x->g / DEG, x->v, in ? " WALL" : "", r.why.c_str(), r.path.turn.size());
        }
        double off = Dist(x->p, c.to), hd = std::fabs(Wrap(x->hf - c.toH * DEG)) / DEG; bool got = e == Run::Parked && off < 2 && hd < 12; n++; ok += got; wallAll += wall;
        printf("    %zu %s: %s in %.0f s, %.1f m %.0f deg off, %d changes of direction, %.0f m backwards, %.1f s over walls or drops%s%s\n", ci, c.what, got ? "there" : RunName(e), w.t - t0, off, hd, cusps, back, wall,
               blocked ? (", blocked " + std::to_string(blocked) + "x: ").c_str() : "", firstWhy.c_str());
        CHECK(got, "%s gets there", c.what); CHECK(wall < 0.5, "%s: stays off the walls (%.1f s)", c.what, wall);
    }
    printf("    turns: %d of %d there, %.1f s over walls or drops in all\n", ok, n, wallAll);
    if (!only || atoi(only) == (int)cs.size()) {   // (FLEET_TURN=10) ground that slides it sideways as it turns (the simulator nudges it): every leg ends off its plan. It gives the turn up after a few goes and says so
        sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {0, -6}, 0); NavData d; d.grid = Land(320, cut(16, 120, 16, 0)); w.board.SetNav(d); w.Step(1.0 / 60);
        Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":0,"z":-150,"h":180})"); std::string why; double at = -1; int plans = 0;
        static int* nPlans; nPlans = &plans; w.board.SetLog([](const char* s) { if (strstr(s, "turns round in")) (*nPlans)++; });
        for (int i = 0; i < 60 * 240 && at < 0; i++) { w.Step(1.0 / 60); const TruckRun& r = w.board.Runs().at("hauler_2"); if (r.path.turn.size() && std::fabs(w.Find("hauler_2")->v) > 0.1) w.Find("hauler_2")->p.z -= 0.005; if (r.st == Run::Blocked) { why = r.why; at = w.t; } }
        printf("    sliding as it turns in the cutting: %s after %.0f s, %d turns planned\n", at < 0 ? "still at it" : why.c_str(), at, plans);
        CHECK(at > 0 && why.find("can't turn round here") != std::string::npos && plans <= 8, "gives the turn up and says why: %s", why.c_str());
    }
}

static void TestSafetyRegressions() {
    printf("safety regressions: plan.clear braking, site reload, seat locks, dig delete, guest start\n");
    {
        Board b; Snapshot s; Obs truck; truck.name = "hauler_2"; truck.kind = Kind::Hauler;
        truck.drivable = truck.headingKnown = truck.vKnown = true;
        s.m.push_back(truck); b.Tick(s);
        CHECK(Cmd(b, R"({"op":"machine.test","name":"hauler_2","what":"creep"})")["ok"].Bool(), "start lab test");
        s.t = 0.2; s.m[0].drivable = false;
        CHECK(b.Tick(s).empty(), "no lab input or release brake after a player takes over");
        s.t = 0.4; s.m[0].drivable = true;
        CHECK(b.Tick(s).empty(), "lab test stays cancelled when control returns");
        b.PlanOnOwnThread(false);
        NavData nav; nav.grid = Land(100, Flat); nav.roads.push_back({"old", "Old road", {{0, 0}, {0, 20}}});
        b.SetNav(nav); b.Tick(s);
        CHECK(b.Ground() && !b.TheNet()->edges.empty(), "old site surveyed");
        s.reset = true; b.Tick(s);
        CHECK(!b.Ground() && b.TheNet()->edges.empty(), "discard the old survey and grade sticks on reload");
    }
    // 1. plan.clear while driving must still emit a brake+park frame on the next tick
    {
        sim::World w; w.Quarry(1);
        for (int k = 0; k < 60 * 10; k++) w.Step(1.0 / 60);
        CHECK(w.board.Runs().at("hauler_2").controlling, "hauler_2 driving before plan.clear");
        CHECK(Cmd(w.board, R"({"op":"plan.clear"})")["ok"].Bool(), "plan.clear ok");
        std::vector<Controls> cs = w.board.Tick(w.Snap());
        bool braked = false;
        for (auto& c : cs) if (c.name == "hauler_2" && c.drive == 0 && c.brake == 1 && c.park == 1) braked = true;
        CHECK(braked, "plan.clear still emits brake+park on next tick");
        cs = w.board.Tick(w.Snap());
        CHECK(cs.empty(), "and writes nothing more after braking");
    }
    // 2. Site reload (time jumps backwards) must reset timers so a job starts promptly
    {
        sim::World w; w.Quarry(1);
        w.t = 3600;
        for (int k = 0; k < 60 * 6; k++) w.Step(1.0 / 60);
        w.t = 5.0;
        w.Step(1.0 / 60);
        CHECK(Cmd(w.board, R"({"op":"job.start","id":1})")["ok"].Bool(), "restart job after reload");
        for (int k = 0; k < 60 * 6; k++) w.Step(1.0 / 60);
        CHECK(w.board.Runs().at("hauler_2").st != Run::Idle, "truck sets off after time jumped backwards (%s)", RunName(w.board.Runs().at("hauler_2").st));
    }
    // 3. Player entering a truck releases its one-lane & spot locks
    {
        sim::World w; w.Quarry(2);
        for (int k = 0; k < 60 * 25; k++) w.Step(1.0 / 60);
        w.seated = "hauler_2";
        w.Step(1.0 / 60);
        CHECK(w.board.Runs().at("hauler_2").held.empty() && !w.board.Runs().at("hauler_2").holdsGoal, "seated truck releases locks");
    }
    // 4. Deleting a job's dig place stops the job and bumps order_version
    {
        Board b;
        Json r = Cmd(b, R"({"op":"dig.here","loader":"large_loader_2","x":0,"z":0,"h":0})");
        int job = (int)r["job"].Num(), dig = (int)r["dig"].Num();
        int dump = (int)Cmd(b, R"({"op":"place.set","kind":"dump","x":50,"z":0,"h":0})")["id"].Num();
        char buf[200]; snprintf(buf, sizeof buf, R"({"op":"job.set","id":%d,"dump":%d,"addTruck":"hauler_2"})", job, dump);
        Cmd(b, buf);
        snprintf(buf, sizeof buf, R"({"op":"job.start","id":%d})", job);
        CHECK(Cmd(b, buf)["ok"].Bool(), "start before dig delete");
        FleetLoaderOrder o1{}; CHECK(b.LoaderOrder("large_loader_2", &o1) == 1 && o1.active, "active before dig delete");
        snprintf(buf, sizeof buf, R"({"op":"place.del","id":%d})", dig);
        CHECK(Cmd(b, buf)["ok"].Bool(), "delete dig place");
        Json st = StateOf(b);
        CHECK(!st["jobs"][(size_t)0]["active"].Bool(), "job stopped when dig place deleted");
    }
    // 5. Guest cannot start jobs
    {
        Board b;
        Snapshot s; s.t = 1; s.host = false;
        b.Tick(s);
        int load = (int)Cmd(b, R"({"op":"place.set","kind":"load","x":0,"z":0,"h":0})")["id"].Num();
        int dump = (int)Cmd(b, R"({"op":"place.set","kind":"dump","x":50,"z":0,"h":0})")["id"].Num();
        char buf[200]; snprintf(buf, sizeof buf, R"({"op":"job.set","load":%d,"dump":%d,"addTruck":"hauler_2"})", load, dump);
        int job = (int)Cmd(b, buf)["id"].Num();
        snprintf(buf, sizeof buf, R"({"op":"job.start","id":%d})", job);
        CHECK(!Cmd(b, buf)["ok"].Bool(), "guest cannot start job");
    }
}

static void TestFeed() {
    printf("a dozer feeds a loader's dig face: pushes towards it, never into the loader's room; waits while the pile is high\n");
    for (int tall = 0; tall < 2; tall++) {
        sim::World w; w.board.PlanOnOwnThread(false);
        { auto& x = w.Add("dozer_2", {-30, 40}, 0); x.steer = Obs::Steer::Tracks; x.geom = {1.5, 1.5, 0.5, 6}; x.geomKnown = x.canDrive = true; }
        w.Add("large_loader_2", {0, -8}, 0);   // facing north into the pile, its bucket at the dig place
        auto D = [&]() -> sim::SimM& { return *w.Find("dozer_2"); };
        NavData d; d.grid = Land(300, tall ? std::function<double(double, double)>([](double x, double z) { return z > 0 && z < 40 && std::fabs(x) < 15 ? 3.0 : 0.0; }) : std::function<double(double, double)>(Flat));
        w.board.SetNav(d); w.Step(1.0 / 60);
        Json r = Cmd(w.board, R"({"op":"place.set","kind":"dig","x":0,"z":0,"h":0})"); int dig = (int)r["id"].Num();
        char c[300]; snprintf(c, sizeof c, R"({"op":"grade.set","feed":true,"dozer":"dozer_2","dig":%d,"width":8,"reach":25})", dig); r = Cmd(w.board, c); CHECK(r["ok"].Bool(), "%s", r.Dump().c_str());
        int job = (int)r["id"].Num();
        CHECK(!Cmd(w.board, R"({"op":"grade.set","feed":true,"dig":999})")["ok"].Bool(), "a dig place is needed");
        snprintf(c, sizeof c, R"({"op":"grade.start","id":%d})", job); r = Cmd(w.board, c); CHECK(r["ok"].Bool(), "start: %s", r.Dump().c_str());
        double nearest = 1e9, cutFar = 0; int maxPush = 0; std::string sts;
        for (int k = 0; k < 60 * 300; k++) {
            w.Step(1.0 / 60);
            nearest = std::min(nearest, Dist(D().p, w.Find("large_loader_2")->p));
            if (D().blade < 0 && D().p.z < 8) cutFar = std::max(cutFar, 8 - D().p.z);   // blade down in the loader's room
            if (k % 60 == 0) { Json j = WorksJob(w.board, job); maxPush = std::max(maxPush, (int)j["pushes"].Num()); std::string st = j["st"].Str(); if (sts.find(st) == std::string::npos) sts += st + ", "; }
        }
        Json j = WorksJob(w.board, job);
        printf("    %s: %d pushes in 5 min, closest to the loader %.1f m, now %s (%s); went through: %s\n", tall ? "pile already tall" : "flat face", maxPush, nearest, j["st"].Str().c_str(), j["why"].Str().c_str(), sts.c_str());
        if (!tall) {
            CHECK(maxPush >= 4, "it keeps pushing (%d)", maxPush);
            CHECK(D().cut > 3 * 20, "the blade is down on the pushes (%.0f m)", D().cut);
        } else {
            CHECK(maxPush == 0 && j["st"].Str() == "pile is high enough", "it waits while the pile at the face is tall (%s)", j["st"].Str().c_str());
            CHECK(j["pile"].Num() > 2.5, "pile height read from the ground (%.1f)", j["pile"].Num());
            NavData flat; flat.grid = Land(300, Flat); w.board.SetNav(flat);   // the loader digs it down
            bool resumed = false; for (int k = 0; k < 60 * 20 && !resumed; k++) { w.Step(1.0 / 60); if (WorksJob(w.board, job)["st"].Str() != "pile is high enough") resumed = true; }
            CHECK(resumed, "once the pile is dug down it goes back to work (%s)", WorksJob(w.board, job)["st"].Str().c_str());
        }
        CHECK(nearest > 8, "never close to the loader (%.1f m)", nearest);
        CHECK(cutFar == 0, "the blade never down inside the loader's room");
        Cmd(w.board, R"({"op":"stopall"})"); for (int k = 0; k < 60 * 4; k++) w.Step(1.0 / 60);
        CHECK(std::fabs(D().v) < 0.05 && !WorksJob(w.board, job)["active"].Bool(), "stop all stops it");
    }
}

static void TestClear() {
    printf("clear ahead: trees and wet ground on a road are found; a dozer drives its blade through each stand of trees\n");
    sim::World w; w.board.PlanOnOwnThread(false);
    { auto& x = w.Add("dozer_2", {-20, -10}, 0); x.steer = Obs::Steer::Tracks; x.geom = {1.5, 1.5, 0.5, 6}; x.geomKnown = x.canDrive = true; }
    auto D = [&]() -> sim::SimM& { return *w.Find("dozer_2"); };
    auto g = Land(300, Flat, [](double x, double z) { return z > 85 && z < 90 && std::fabs(x) < 6 ? 0.6 : 0.0; });
    g->trees = {{1, 30}, {-1, 33}, {0.5, 36}, {2, 70}, {10, 50}};   // a stand of 3, a lone one, one well off the road
    NavData d; d.grid = g; w.board.SetNav(d); w.Step(1.0 / 60);
    Json r = Cmd(w.board, R"({"op":"road.set","pts":[[0,0],[0,100]],"oneLane":false})"); int road = (int)r["id"].Num();
    for (int k = 0; k < 60 * 2; k++) w.Step(1.0 / 60);
    Json wr = WearOf(w.board, road);
    printf("    the road: %d trees on it, %.0f m wet\n", (int)wr["trees"].Num(), wr["wet"].Num());
    CHECK((int)wr["trees"].Num() == 4, "the trees on the road, not the one off it (%d)", (int)wr["trees"].Num());
    CHECK(wr["wetAt"].Size() == 1 && wr["wetAt"][(size_t)0]["from"][(size_t)1].Num() >= 80 && wr["wetAt"][(size_t)0]["to"][(size_t)1].Num() <= 95, "where the wet stretch is (%s)", wr["wetAt"].Dump().c_str());
    CHECK(wr["wet"].Num() >= 3 && wr["wet"].Num() <= 12, "the wet stretch (5 m of it, read off the coarser ground) (%.1f m)", wr["wet"].Num());
    char c[300]; snprintf(c, sizeof c, R"({"op":"grade.set","clear":true,"dozer":"dozer_2","road":%d,"width":7})", road);
    r = Cmd(w.board, c); CHECK(r["ok"].Bool(), "%s", r.Dump().c_str()); int job = (int)r["id"].Num();
    snprintf(c, sizeof c, R"({"op":"grade.start","id":%d})", job); CHECK(Cmd(w.board, c)["ok"].Bool(), "start");
    // the sim has no trees of its own: a blade down within 2.5 m of a tree knocks it over, but the one at (2,70) will not go
    int knocked = 0; bool bladeOffRoad = false;
    for (int k = 0; k < 60 * 600 && WorksJob(w.board, job)["active"].Bool(); k++) {
        w.Step(1.0 / 60);
        if (D().blade < 0 && std::fabs(D().p.x) > 4.5) bladeOffRoad = true;
        if (D().blade < 0 && k % 30 == 0) {
            auto n = std::make_shared<NavGrid>(*g); size_t before = n->trees.size();
            n->trees.erase(std::remove_if(n->trees.begin(), n->trees.end(), [&](V2 t) { return Dist(t, D().p) < 2.5 && !(t.x == 2 && t.z == 70); }), n->trees.end());
            if (n->trees.size() != before) { knocked += (int)(before - n->trees.size()); g = n; NavData nd; nd.grid = g; w.board.SetNav(nd); }
        }
    }
    Json j = WorksJob(w.board, job);
    printf("    %d knocked down, now %s (%s)\n", knocked, j["st"].Str().c_str(), j["why"].Str().c_str());
    CHECK(knocked == 3, "the stand of three is cleared (%d)", knocked);
    CHECK(j["st"].Str() == "done" && j["why"].Str().find("1 tree still standing") != std::string::npos, "the one that would not go is reported (%s)", j["why"].Str().c_str());
    CHECK(!bladeOffRoad, "the blade only down on the road's strip");
    bool tree50 = false; for (V2 t : g->trees) if (t.x == 10 && t.z == 50) tree50 = true;
    CHECK(tree50, "the tree off the road is left standing");
    for (int k = 0; k < 60 * 3; k++) w.Step(1.0 / 60);
    CHECK((int)WearOf(w.board, road)["trees"].Num() == 1, "the road's count is read again (%d)", (int)WearOf(w.board, road)["trees"].Num());
    // the road is redrawn away from the last tree and the wet: its warnings follow at once
    snprintf(c, sizeof c, R"({"op":"road.set","id":%d,"pts":[[-30,0],[-30,100]]})", road); CHECK(Cmd(w.board, c)["ok"].Bool(), "redraw");
    for (int k = 0; k < 60 * 2; k++) w.Step(1.0 / 60);
    wr = WearOf(w.board, road);
    CHECK((int)wr["trees"].Num() == 0 && wr["wet"].Num() == 0 && wr["wetAt"].Size() == 0, "a redrawn road's trees and wet are read again (%s)", wr.Dump().c_str());
    // trees on opposite sides of a wide road: a pass each, not one down the middle that misses both
    {
        auto g2 = std::make_shared<NavGrid>(*g); g2->trees = {{3.5, 120}, {-3.5, 123}}; NavData nd; nd.grid = g2; w.board.SetNav(nd);
        Json rr = Cmd(w.board, R"({"op":"road.set","pts":[[0,105],[0,140]],"oneLane":false})"); int wide = (int)rr["id"].Num();
        snprintf(c, sizeof c, R"({"op":"grade.set","clear":true,"dozer":"dozer_2","road":%d,"width":10})", wide); int jw = (int)Cmd(w.board, c)["id"].Num();
        snprintf(c, sizeof c, R"({"op":"grade.start","id":%d})", jw); Cmd(w.board, c); w.Step(1.0 / 60);
        Json jj = WorksJob(w.board, jw);
        CHECK((int)jj["passes"].Num() == 2, "two trees 7 m apart across the road: two passes (%d)", (int)jj["passes"].Num());
        Cmd(w.board, R"({"op":"stopall"})"); for (int k = 0; k < 60; k++) w.Step(1.0 / 60);
    }
    // the sides: trees up to `side` m beyond the road's edges are cleared too, not those further out or past its ends,
    // and not one whose pass would go through water (reported as out of reach)
    {
        auto wetSide = [](double x, double z) { return x > 88 && x < 96.5 && z > -62 && z < -48 ? 1.0 : 0.0; };
        auto g3 = Land(300, Flat, wetSide); g3->trees = {{106, -80}, {112, -70}, {100, -33}, {94, -55}};
        NavData nd; nd.grid = g3; w.board.SetNav(nd); w.Step(1.0 / 60);
        Json rr = Cmd(w.board, R"({"op":"road.set","pts":[[100,-100],[100,-40]],"oneLane":false})"); int sr = (int)rr["id"].Num();
        snprintf(c, sizeof c, R"({"op":"grade.set","clear":true,"dozer":"dozer_2","road":%d,"width":7,"side":0})", sr); int j0 = (int)Cmd(w.board, c)["id"].Num();
        snprintf(c, sizeof c, R"({"op":"grade.start","id":%d})", j0); Cmd(w.board, c);
        for (int k = 0; k < 60; k++) w.Step(1.0 / 60);
        CHECK(WorksJob(w.board, j0)["why"].Str().find("no trees") != std::string::npos, "no margin: the trees beside the road are not its (%s)", WorksJob(w.board, j0)["why"].Str().c_str());
        snprintf(c, sizeof c, R"({"op":"grade.set","clear":true,"dozer":"dozer_2","road":%d,"width":7,"side":3})", sr); Json js = Cmd(w.board, c); int j3 = (int)js["id"].Num();
        CHECK(WorksJob(w.board, j3)["side"].Num() == 3, "the margin is kept (%s)", WorksJob(w.board, j3).Dump().c_str());
        snprintf(c, sizeof c, R"({"op":"grade.start","id":%d})", j3); Cmd(w.board, c);
        int got = 0; bool wet = false; auto gs = g3;
        for (int k = 0; k < 60 * 600 && WorksJob(w.board, j3)["active"].Bool(); k++) {
            w.Step(1.0 / 60);
            if (D().blade < 0 && wetSide(D().p.x, D().p.z) > 0) wet = true;
            if (D().blade < 0 && k % 30 == 0) {
                auto n = std::make_shared<NavGrid>(*gs); size_t before = n->trees.size();
                n->trees.erase(std::remove_if(n->trees.begin(), n->trees.end(), [&](V2 t) { return Dist(t, D().p) < 2.5; }), n->trees.end());
                if (n->trees.size() != before) { got += (int)(before - n->trees.size()); gs = n; NavData n2; n2.grid = gs; w.board.SetNav(n2); }
            }
        }
        bool far = false, end = false, inWater = false, side = false;
        for (V2 t : gs->trees) { far |= t.x == 112; end |= t.z == -33; inWater |= t.x == 94; side |= t.x == 106; }
        Json jj = WorksJob(w.board, j3);
        printf("    sides: %d knocked down, %s (%s)\n", got, jj["st"].Str().c_str(), jj["why"].Str().c_str());
        CHECK(!side && got == 1, "the tree 2.5 m beyond the edge is cleared (%d knocked)", got);
        CHECK(far && end && inWater, "not the one further out, the one past the road's end, or the one in the water");
        CHECK(!wet, "the blade never down in the water beside the road");
        CHECK(jj["why"].Str().find("1 tree still standing") != std::string::npos, "the one out of reach is reported (%s)", jj["why"].Str().c_str());
        Cmd(w.board, R"({"op":"stopall"})"); for (int k = 0; k < 60; k++) w.Step(1.0 / 60);
        NavData back; back.grid = g; w.board.SetNav(back); w.Step(1.0 / 60);
    }
    // a road with no trees: nothing to do
    r = Cmd(w.board, R"({"op":"road.set","pts":[[60,0],[60,100]],"oneLane":false})"); int road2 = (int)r["id"].Num();
    snprintf(c, sizeof c, R"({"op":"grade.set","clear":true,"dozer":"dozer_2","road":%d})", road2); int job2 = (int)Cmd(w.board, c)["id"].Num();
    snprintf(c, sizeof c, R"({"op":"grade.start","id":%d})", job2); Cmd(w.board, c);
    for (int k = 0; k < 60 * 2; k++) w.Step(1.0 / 60);
    CHECK(!WorksJob(w.board, job2)["active"].Bool() && WorksJob(w.board, job2)["why"].Str().find("no trees") != std::string::npos, "no trees: done straight away (%s)", WorksJob(w.board, job2)["why"].Str().c_str());
}

static void TestDrainAndStats() {
    printf("drain bot and fleet analytics\n");
    sim::World w;
    w.Add("hauler_2", {0, 0}, 0);
    int load = (int)Cmd(w.board, R"({"op":"place.set","kind":"load","x":0,"z":40,"h":0})")["id"].Num();
    int dump = (int)Cmd(w.board, R"({"op":"place.set","kind":"dump","x":0,"z":90,"h":0})")["id"].Num();
    int park = (int)Cmd(w.board, R"({"op":"place.set","kind":"park","name":"Yard","x":30,"z":90,"h":90})")["id"].Num();
    (void)park;
    char b[200]; snprintf(b, sizeof b, R"({"op":"job.set","load":%d,"dump":%d,"addTruck":"hauler_2"})", load, dump);
    int job = (int)Cmd(w.board, b)["id"].Num();
    snprintf(b, sizeof b, R"({"op":"job.start","id":%d})", job); CHECK(Cmd(w.board, b)["ok"].Bool(), "start job");
    // Drive to load, send it loaded toward dump
    for (int k = 0; k < 60 * 40 && w.board.Runs().at("hauler_2").st != Run::Loading; k++) w.Step(1.0 / 60);
    CHECK(w.board.Runs().at("hauler_2").st == Run::Loading, "reached load");
    CHECK(Cmd(w.board, R"({"op":"truck.send","name":"hauler_2"})")["ok"].Bool(), "send loaded");
    for (int k = 0; k < 60 * 5; k++) w.Step(1.0 / 60);
    CHECK(w.board.Runs().at("hauler_2").st == Run::ToDump, "heading to dump before drain");
    // Trigger Finish & Park (job.drain): truck must finish dumping and then drive to Yard and park
    snprintf(b, sizeof b, R"({"op":"job.drain","id":%d})", job);
    CHECK(Cmd(w.board, b)["ok"].Bool(), "job.drain accepted");
    for (int k = 0; k < 60 * 120; k++) {
        w.Step(1.0 / 60);
        if (w.board.Runs().at("hauler_2").st == Run::Parked) break;
    }
    CHECK(w.board.Runs().at("hauler_2").loads == 1, "finished dumping current load (%d)", w.board.Runs().at("hauler_2").loads);
    CHECK(w.board.Runs().at("hauler_2").st == Run::Parked, "parked at Yard after dump (%s)", RunName(w.board.Runs().at("hauler_2").st));
    Json st = StateOf(w.board);
    CHECK(!st["jobs"][(size_t)0]["active"].Bool() && !st["jobs"][(size_t)0]["draining"].Bool(), "job auto-completed after all trucks parked");
    CHECK(st["jobs"][(size_t)0]["stats"]["totalS"].Num() > 10, "analytics accumulated active seconds");
    {   // the operator KPIs: every active second of the truck in exactly one part of its cycle; the dump counted, with a rate
        const Json& k = st["jobs"][(size_t)0]["kpi"]; double sum = 0, act = st["jobs"][(size_t)0]["stats"]["activeS"].Num();
        CHECK(k["trucks"].Size() == 1, "kpi: one truck (%d)", (int)k["trucks"].Size());
        if (k["trucks"].Size() == 1) for (size_t i = 0; i < 6; i++) sum += k["trucks"][(size_t)0]["ph"][i].Num();
        CHECK(std::fabs(sum - act) <= 3, "kpi: the cycle's parts add up to the job's active time (%.0f of %.0f s)", sum, act);
        CHECK(k["n"].Num() == 1 && k["trucks"][(size_t)0]["d"].Num() == 1, "kpi: one dump counted");
        CHECK(act < 120 ? k["r"][(size_t)2].t == Json::NUL : k["r"][(size_t)2].Num() > 0, "kpi: a rate since the start once it ran 2 min (%.0f s)", act);
    }
    std::string csv = w.board.StatsCsv();
    CHECK(csv.find("hauler_2") != std::string::npos && csv.find("job,truck,loads") == 0, "StatsCsv header and row present");

    // 2. "Keep going" (job.start while draining) wakes parked trucks back onto the job
    {
        sim::World w2;
        w2.Add("hauler_2", {0, 0}, 0);
        w2.Add("hauler_3", {15, 0}, 0);
        int l2 = (int)Cmd(w2.board, R"({"op":"place.set","kind":"load","x":0,"z":40,"h":0})")["id"].Num();
        int d2 = (int)Cmd(w2.board, R"({"op":"place.set","kind":"dump","x":0,"z":90,"h":0})")["id"].Num();
        int p2 = (int)Cmd(w2.board, R"({"op":"place.set","kind":"park","name":"Yard","x":30,"z":0,"h":90})")["id"].Num(); (void)p2;
        snprintf(b, sizeof b, R"({"op":"job.set","load":%d,"dump":%d,"addTruck":"hauler_2"})", l2, d2);
        int j2 = (int)Cmd(w2.board, b)["id"].Num();
        snprintf(b, sizeof b, R"({"op":"job.set","id":%d,"addTruck":"hauler_3"})", j2); Cmd(w2.board, b);
        snprintf(b, sizeof b, R"({"op":"job.start","id":%d})", j2); Cmd(w2.board, b);
        for (int k = 0; k < 60 * 40 && w2.board.Runs().at("hauler_2").st != Run::Loading; k++) w2.Step(1.0 / 60);
        Cmd(w2.board, R"({"op":"truck.send","name":"hauler_2"})");
        for (int k = 0; k < 60 * 3; k++) w2.Step(1.0 / 60);
        // Drain: hauler_3 (empty) parks immediately while hauler_2 finishes dumping
        snprintf(b, sizeof b, R"({"op":"job.drain","id":%d})", j2); Cmd(w2.board, b);
        for (int k = 0; k < 60 * 50 && w2.board.Runs().at("hauler_3").st != Run::Parked; k++) w2.Step(1.0 / 60);
        CHECK(w2.board.Runs().at("hauler_3").st == Run::Parked, "empty truck parked during drain");
        // Now click "Keep going" (job.start while still active & draining)
        snprintf(b, sizeof b, R"({"op":"job.start","id":%d})", j2); CHECK(Cmd(w2.board, b)["ok"].Bool(), "keep going ok");
        for (int k = 0; k < 60 * 10; k++) w2.Step(1.0 / 60);
        CHECK(w2.board.Runs().at("hauler_3").st != Run::Parked, "parked truck wakes up on keep going (%s)", RunName(w2.board.Runs().at("hauler_3").st));
    }

    // 3. Truck leaving site does not hold drain open forever
    {
        sim::World w3;
        w3.Add("hauler_2", {0, 0}, 0);
        int l3 = (int)Cmd(w3.board, R"({"op":"place.set","kind":"load","x":0,"z":40,"h":0})")["id"].Num();
        int d3 = (int)Cmd(w3.board, R"({"op":"place.set","kind":"dump","x":0,"z":90,"h":0})")["id"].Num();
        snprintf(b, sizeof b, R"({"op":"job.set","load":%d,"dump":%d,"addTruck":"hauler_2"})", l3, d3);
        int j3 = (int)Cmd(w3.board, b)["id"].Num();
        snprintf(b, sizeof b, R"({"op":"job.start","id":%d})", j3); Cmd(w3.board, b);
        for (int k = 0; k < 60 * 10; k++) w3.Step(1.0 / 60);
        snprintf(b, sizeof b, R"({"op":"job.drain","id":%d})", j3); Cmd(w3.board, b);
        w3.m.clear();   // truck leaves the site
        for (int k = 0; k < 60 * 7; k++) w3.Step(1.0 / 60);
        Json st3 = StateOf(w3.board);
        CHECK(!st3["jobs"][(size_t)0]["active"].Bool() && !st3["jobs"][(size_t)0]["draining"].Bool(), "drain finishes when truck leaves site");
    }

    // 4. With no park place, draining stops an empty truck clear of a one-lane section (not inside it)
    {
        sim::World w4;
        w4.Add("hauler_2", {0, 0}, 0);
        int l4 = (int)Cmd(w4.board, R"({"op":"place.set","kind":"load","x":0,"z":120,"h":0})")["id"].Num();
        int d4 = (int)Cmd(w4.board, R"({"op":"place.set","kind":"dump","x":0,"z":160,"h":0})")["id"].Num();
        Cmd(w4.board, R"({"op":"road.set","pts":[[0,20],[0,80]],"oneLane":true})");
        snprintf(b, sizeof b, R"({"op":"job.set","load":%d,"dump":%d,"addTruck":"hauler_2"})", l4, d4);
        int j4 = (int)Cmd(w4.board, b)["id"].Num();
        snprintf(b, sizeof b, R"({"op":"job.start","id":%d})", j4); Cmd(w4.board, b);
        // Wait until truck is inside the one-lane road (z in [25, 70])
        for (int k = 0; k < 60 * 40 && w4.Find("hauler_2")->p.z < 35; k++) w4.Step(1.0 / 60);
        CHECK(w4.Find("hauler_2")->p.z >= 35 && w4.Find("hauler_2")->p.z < 75, "truck entered one-lane road (z=%.1f)", w4.Find("hauler_2")->p.z);
        snprintf(b, sizeof b, R"({"op":"job.drain","id":%d})", j4); Cmd(w4.board, b);
        for (int k = 0; k < 60 * 40 && StateOf(w4.board)["jobs"][(size_t)0]["active"].Bool(); k++) w4.Step(1.0 / 60);
        CHECK(w4.Find("hauler_2")->p.z > 80, "truck exited one-lane road before stopping (z=%.1f)", w4.Find("hauler_2")->p.z);
        CHECK(!StateOf(w4.board)["jobs"][(size_t)0]["active"].Bool(), "drain completed clear of one-lane road");
    }

    // 5. Guest cannot drain a running job
    {
        sim::World w5;
        w5.Add("hauler_2", {0, 0}, 0);
        int l5 = (int)Cmd(w5.board, R"({"op":"place.set","kind":"load","x":0,"z":40,"h":0})")["id"].Num();
        int d5 = (int)Cmd(w5.board, R"({"op":"place.set","kind":"dump","x":0,"z":90,"h":0})")["id"].Num();
        snprintf(b, sizeof b, R"({"op":"job.set","load":%d,"dump":%d,"addTruck":"hauler_2"})", l5, d5);
        int j5 = (int)Cmd(w5.board, b)["id"].Num();
        snprintf(b, sizeof b, R"({"op":"job.start","id":%d})", j5); Cmd(w5.board, b);
        Snapshot gs = w5.Snap(); gs.host = false; w5.board.Tick(gs);
        snprintf(b, sizeof b, R"({"op":"job.drain","id":%d})", j5);
        CHECK(!Cmd(w5.board, b)["ok"].Bool(), "guest cannot drain a job");
    }
}

static void TestOldSpotterPlan() {   // the safety spotter is gone: a plan saved while it was there still loads
    printf("a plan with the old spotter settings\n");
    Board b; std::string e;
    CHECK(b.LoadPlan(R"({"fleetBoardPlan":1,"nextId":1,"places":[],"roads":[],"jobs":[],"spotter":{"near":7,"stop":2.5,"autoStop":true}})", &e), "%s", e.c_str());
    Json s; Json::Parse(b.PlanJson(), s); CHECK(!s.Has("spotter"), "and does not save it again");
    CHECK(!Cmd(b, R"({"op":"spotter.set","autoStop":true})")["ok"].Bool(), "spotter commands are gone");
}


// ---- several people on one board: who may do what, versions against lost edits, and who did what in the log
static Json CmdAs(Board& b, const Actor& a, const std::string& j) { Json c; Json::Parse(j, c); return b.Command(c, a); }
static Json Find(const Json& arr, int id) { for (size_t i = 0; i < arr.Size(); i++) if ((int)arr[i]["id"].Num() == id) return arr[i]; return Json(); }
static bool LogHas(Board& b, const std::string& text, const std::string& who = "") { Json s = StateOf(b); for (size_t i = 0; i < s["log"].Size(); i++) if (s["log"][i]["text"].Str().find(text) != std::string::npos && (who.empty() || s["log"][i]["who"].Str() == who)) return true; return false; }
// a request as web.cpp hands it on: the team says yes or answers itself, and the board does the rest. Only the
// connection's own address (peer) and the token count: any other header a page sends is not even passed on
static TeamOut Ask(Team& w, Board& b, const char* method, const std::string& path, const std::string& body, const std::string& peer, const std::string& token = "", const std::string& doing = "", bool marked = true) {
    TeamReq q; q.method = method; q.path = path; size_t qm = path.find('?'); if (qm != std::string::npos) { q.path = path.substr(0, qm); q.query = path.substr(qm + 1); }
    q.body = body; q.peer = peer; q.token = token; q.doing = doing; q.marked = marked;
    TeamOut r; Actor who; if (!w.Check(q, r, who)) return r;
    Json cmd; std::string err;
    if (q.path == "/api/state") r.body = w.WithState(b.State(true), q, 8787);
    else if (q.path == "/api/cmd" && Json::Parse(body, cmd)) r.body = b.Command(cmd, who).Dump();
    else if (q.path == "/api/plan" && q.method == "POST") r.body = b.LoadPlan(body, &err, who) ? "{\"ok\":true}" : "{\"ok\":false}";
    else r.body = "{}";
    return r;
}
static Json Body(const TeamOut& r) { Json j; Json::Parse(r.body, j); return j; }
static void TestTeam() {
    printf("team\n");
    {   // versions: an edit made on an old view of a place, road or job is refused, naming who changed it
        Board b; Actor ana{"a1", "Ana"}, ben{"b2", "Ben"};
        Json r = CmdAs(b, ana, R"({"op":"place.set","kind":"dump","x":10,"z":20,"h":0})"); int id = (int)r["id"].Num();
        CHECK(r["ok"].Bool() && r["ver"].Num() == 1, "made, version 1: %s", r.Dump().c_str());
        Json p = Find(StateOf(b)["places"], id); CHECK(p["ver"].Num() == 1 && p["by"].Str() == "Ana", "the state says its version and who %s", p.Dump().c_str());
        CHECK(LogHas(b, "Ana added Dump 1", "Ana"), "the log says who added it");
        int seq = (int)StateOf(b)["planSeq"].Num(); CHECK((int)StateOf(b)["planSeq"].Num() == seq, "planSeq stays while nothing changes");
        r = CmdAs(b, ben, "{\"op\":\"place.set\",\"id\":" + std::to_string(id) + ",\"x\":30,\"z\":20,\"ver\":1}");
        CHECK(r["ok"].Bool() && r["ver"].Num() == 2, "Ben moves it: %s", r.Dump().c_str());
        CHECK((int)StateOf(b)["planSeq"].Num() > seq, "planSeq goes up with an edit, so that pages ask for the plan at once");
        CHECK(LogHas(b, "Ben moved Dump 1", "Ben"), "Ben moved Dump 1 in the log");
        r = CmdAs(b, ana, "{\"op\":\"place.set\",\"id\":" + std::to_string(id) + ",\"x\":50,\"z\":50,\"ver\":1}");
        CHECK(!r["ok"].Bool() && r["stale"].Bool() && r["by"].Str() == "Ben" && r["error"].Str().find("Ben changed Dump 1") != std::string::npos, "Ana's edit on the old view is refused: %s", r.Dump().c_str());
        CHECK(Find(StateOf(b)["places"], id)["x"].Num() == 30, "Ben's move stands");
        r = CmdAs(b, ben, "{\"op\":\"place.set\",\"id\":" + std::to_string(id) + ",\"h\":90,\"ver\":1}");
        CHECK(r["ok"].Bool() && r["ver"].Num() == 3, "Ben's own change since is not lost by Ben: %s", r.Dump().c_str());
        CHECK(LogHas(b, "Ben turned Dump 1"), "turned");
        r = CmdAs(b, ana, "{\"op\":\"place.set\",\"id\":" + std::to_string(id) + ",\"name\":\"North tip\",\"ver\":3}");
        CHECK(r["ok"].Bool(), "with the version she saw it goes: %s", r.Dump().c_str()); CHECK(LogHas(b, "Ana renamed Dump 1 to North tip"), "renamed");
        r = CmdAs(b, ana, "{\"op\":\"place.set\",\"id\":" + std::to_string(id) + ",\"x\":1,\"z\":1}"); CHECK(r["ok"].Bool(), "without a version (an older page, a tool) it goes as before");
        CHECK(CmdAs(b, ben, "{\"op\":\"place.del\",\"id\":" + std::to_string(id) + ",\"ver\":5}")["ok"].Bool(), "Ben deletes it");
        r = CmdAs(b, ana, "{\"op\":\"place.set\",\"id\":" + std::to_string(id) + ",\"x\":5,\"z\":5,\"ver\":5}");
        CHECK(!r["ok"].Bool() && r["error"].Str().find("Ben deleted North tip") != std::string::npos, "an edit of a deleted place says who deleted it: %s", r.Dump().c_str());
        CHECK(StateOf(b)["places"].Size() == 0, "and makes no new place");
        // roads and jobs the same way
        r = CmdAs(b, ana, R"({"op":"road.set","pts":[[0,0],[50,0],[90,30]]})"); int rd = (int)r["id"].Num();
        CHECK(CmdAs(b, ben, "{\"op\":\"road.set\",\"id\":" + std::to_string(rd) + ",\"oneLane\":false,\"ver\":1}")["ok"].Bool(), "Ben makes it two lanes");
        r = CmdAs(b, ana, "{\"op\":\"road.set\",\"id\":" + std::to_string(rd) + ",\"pts\":[[0,0],[60,10]],\"ver\":1}");
        CHECK(!r["ok"].Bool() && r["stale"].Bool(), "Ana's reshape on the old road is refused"); CHECK(RoadOf(b, rd)["pts"].Size() == 3 && RoadOf(b, rd)["ver"].Num() == 2, "the road is Ben's");
        r = CmdAs(b, ana, R"({"op":"job.set","name":"North haul"})"); int jb = (int)r["id"].Num();
        CHECK(CmdAs(b, ben, "{\"op\":\"job.set\",\"id\":" + std::to_string(jb) + ",\"buckets\":3,\"ver\":1}")["ok"].Bool(), "Ben sets 3 buckets");
        CHECK(CmdAs(b, ana, "{\"op\":\"job.set\",\"id\":" + std::to_string(jb) + ",\"buckets\":5,\"ver\":1}")["stale"].Bool(), "Ana's 5 on the old job is refused");
        CHECK(Find(StateOf(b)["jobs"], jb)["buckets"].Num() == 3, "3 buckets stand");
        CHECK(CmdAs(b, ana, "{\"op\":\"job.set\",\"id\":" + std::to_string(jb) + ",\"addTruck\":\"hauler_2\"}")["ok"].Bool() && LogHas(b, "Ana put hauler_2 on North haul"), "adding a truck needs no version, and is told");
        CHECK(CmdAs(b, ben, R"({"op":"stopall"})")["ok"].Bool() && LogHas(b, "STOP: every job stopped", "Ben"), "STOP ALL in the log with who pressed it");
        int v = (int)Find(StateOf(b)["jobs"], jb)["ver"].Num();
        CHECK(CmdAs(b, ana, "{\"op\":\"job.start\",\"id\":" + std::to_string(jb) + ",\"ver\":1}")["error"].Str().find("set a load place") != std::string::npos, "starting is never refused as an old view");
        CHECK((int)Find(StateOf(b)["jobs"], jb)["ver"].Num() == v, "a job's running or not is no new version");
    }
    // the web server: roles from the connection itself, the PIN, presence
    Board b; Team w; w.Use(&b, true, "");
    const std::string HOST = "127.0.0.1", ANA = "192.168.1.20", BEN = "192.168.1.21";
    TeamOut r = Ask(w, b, "GET", "/api/state", "", HOST); Json st = Body(r);
    CHECK(r.code == 200 && st["team"]["me"]["manager"].Bool() && st["team"]["me"]["host"].Bool(), "the host's browser manages without saying who it is: %d", r.code);
    r = Ask(w, b, "POST", "/api/hello", R"({"name":"Kyle"})", HOST); std::string kyle = Body(r)["token"].Str();
    CHECK(r.code == 200 && kyle.size() == 32, "the host's page gets a token");
    r = Ask(w, b, "POST", "/api/hello", R"({"name":"  A\u0001na  "})", ANA); std::string ana = Body(r)["token"].Str();
    CHECK(r.code == 200 && !Body(r)["team"]["me"]["manager"].Bool() && Body(r)["team"]["me"]["name"].Str() == "Ana", "Ana joins from another device, to watch: %s", r.body.c_str());
    CHECK(LogHas(b, "Ana opened the board, to watch"), "the log says Ana came");
    r = Ask(w, b, "POST", "/api/cmd", R"({"op":"place.set","kind":"dump","x":1,"z":2})", ANA, ana);
    CHECK(r.code == 403 && Body(r)["viewer"].Bool() && Body(r)["error"].Str().find("watching") != std::string::npos, "a watcher's edit is refused by the server: %s", r.body.c_str());
    CHECK(StateOf(b)["places"].Size() == 0, "and nothing was made");
    r = Ask(w, b, "POST", "/api/cmd", R"({"op":"place.set","kind":"dump","x":1,"z":2})", ANA, ana);
    CHECK(r.code == 403 && StateOf(b)["places"].Size() == 0, "again: what a page says about itself (Host, X-Forwarded-For) never reaches the decision");
    r = Ask(w, b, "POST", "/api/cmd", R"({"op":"place.set","kind":"dump","x":1,"z":2})", ANA, kyle);
    CHECK(r.code == 403, "nor with the host's token from another device");
    r = Ask(w, b, "POST", "/api/cmd", R"({"op":"place.set","kind":"dump","x":1,"z":2})", ANA);
    CHECK(r.code == 403, "nor without a token");
    r = Ask(w, b, "POST", "/api/plan", b.PlanJson(), ANA, ana); CHECK(r.code == 403, "a watcher cannot load a plan");
    r = Ask(w, b, "POST", "/api/cmd", R"({"op":"stopall"})", ANA, ana);
    CHECK(r.code == 200 && Body(r)["ok"].Bool() && LogHas(b, "STOP: every job stopped", "Ana"), "STOP ALL works for a watcher too, normally: %s", r.body.c_str());
    r = Ask(w, b, "POST", "/api/team", R"({"op":"access","others":"manage"})", ANA, ana); CHECK(r.code == 403, "only the host sets who may do what");
    r = Ask(w, b, "POST", "/api/team", R"({"op":"access","others":"manage","stopAll":"managers"})", HOST, kyle); CHECK(r.code == 200 && w.GetAccess().othersManage && !w.GetAccess().stopAllEveryone, "the host lets others manage");
    r = Ask(w, b, "POST", "/api/cmd", R"({"op":"place.set","kind":"dump","x":1,"z":2})", ANA, ana);
    CHECK(r.code == 200 && Body(r)["ok"].Bool() && LogHas(b, "Ana added Dump 1", "Ana"), "now Ana's edit goes, and the log says it was hers: %s", r.body.c_str());
    r = Ask(w, b, "POST", "/api/hello", R"({"name":"Ana"})", BEN); std::string ben = Body(r)["token"].Str();
    CHECK(Body(r)["team"]["me"]["name"].Str() == "Ana 2", "a second Ana is told apart: %s", Body(r)["team"]["me"]["name"].Str().c_str());
    r = Ask(w, b, "POST", "/api/hello", "{\"name\":\"Ben\",\"token\":\"" + ben + "\"}", BEN); CHECK(Body(r)["token"].Str() == ben && LogHas(b, "Ana 2 is now called Ben"), "and can take another name");
    std::string benId = Body(r)["team"]["me"]["id"].Str();
    r = Ask(w, b, "POST", "/api/team", "{\"op\":\"role\",\"id\":\"" + benId + "\",\"role\":\"watch\"}", HOST, kyle); CHECK(r.code == 200, "the host makes Ben a watcher");
    r = Ask(w, b, "POST", "/api/cmd", R"({"op":"stopall"})", BEN, ben);
    CHECK(r.code == 403 && Body(r)["error"].Str().find("STOP ALL") != std::string::npos, "with STOP ALL for managers only, a watcher's is refused");
    st = Body(Ask(w, b, "GET", "/api/state", "", HOST, kyle)); Json ps = st["team"]["people"];
    CHECK(ps.Size() == 3, "three people on the board: %s", ps.Dump().c_str());
    int seen = 0; for (size_t i = 0; i < ps.Size(); i++) { std::string n = ps[i]["name"].Str(); if (n == "Kyle") seen += ps[i]["host"].Bool() && ps[i]["manager"].Bool() && ps[i]["me"].Bool(); if (n == "Ana") seen += ps[i]["manager"].Bool(); if (n == "Ben") seen += !ps[i]["manager"].Bool() && ps[i]["role"].Str() == "watch"; }
    CHECK(seen == 3, "each with their role: %s", ps.Dump().c_str());
    CHECK(st["team"]["lan"].Bool() && st["team"]["addrs"].t == Json::ARR, "the addresses to share are in the state");
    Ask(w, b, "GET", "/api/state", "", ANA, ana, "moving%20Dump%201");
    st = Body(Ask(w, b, "GET", "/api/state", "", HOST, kyle)); for (size_t i = 0; i < st["team"]["people"].Size(); i++) if (st["team"]["people"][i]["name"].Str() == "Ana") CHECK(st["team"]["people"][i]["doing"].Str() == "moving Dump 1", "what Ana is doing shows to the others");
    w.Later(30); Ask(w, b, "GET", "/api/state", "", HOST, kyle); st = Body(Ask(w, b, "GET", "/api/state", "", HOST, kyle));
    for (size_t i = 0; i < st["team"]["people"].Size(); i++) CHECK(st["team"]["people"][i]["away"].Bool() == (st["team"]["people"][i]["name"].Str() != "Kyle"), "a page not heard from for 30 s shows as away");
    // a PIN: other devices see nothing until they give it, and guessing is slowed down
    r = Ask(w, b, "POST", "/api/team", R"({"op":"access","pin":"12"})", HOST, kyle); CHECK(r.code == 400, "a PIN of 2 is too short");
    r = Ask(w, b, "POST", "/api/team", R"({"op":"access","pin":"4321"})", HOST, kyle); CHECK(r.code == 200, "the host sets a PIN");
    CHECK(Body(Ask(w, b, "GET", "/api/state", "", HOST, kyle))["team"]["pin"].Str() == "4321", "the host sees it");
    r = Ask(w, b, "GET", "/api/state", "", ANA, ana); CHECK(r.code == 401 && Body(r)["needPin"].Bool(), "Ana must give the new PIN: %d", r.code);
    CHECK(Ask(w, b, "GET", "/api/plan", "", ANA, ana).code == 401 && Ask(w, b, "GET", "/api/trails", "", ANA).code == 401, "nor the plan nor anything else without it");
    CHECK(Ask(w, b, "GET", "/", "", ANA).code == 200, "the page itself shows, to ask for it");
    r = Ask(w, b, "POST", "/api/hello", "{\"name\":\"Ana\",\"token\":\"" + ana + "\",\"pin\":\"1111\"}", ANA); CHECK(r.code == 403 && Body(r)["needPin"].Bool(), "a wrong PIN is refused");
    r = Ask(w, b, "POST", "/api/hello", "{\"name\":\"Ana\",\"token\":\"" + ana + "\",\"pin\":\"4321\"}", ANA); CHECK(r.code == 200 && Body(r)["token"].Str() == ana, "the right one lets her in: %s", r.body.c_str());
    CHECK(Ask(w, b, "GET", "/api/state", "", ANA, ana).code == 200, "she sees the board again");
    CHECK(Body(Ask(w, b, "GET", "/api/state", "", ANA, ana))["team"]["pin"].t == Json::NUL, "others are not shown the PIN");
    const std::string EVE = "192.168.1.66";
    for (int i = 0; i < 5; i++) Ask(w, b, "POST", "/api/hello", R"({"name":"Eve","pin":"0000"})", EVE);
    r = Ask(w, b, "POST", "/api/hello", R"({"name":"Eve","pin":"4321"})", EVE); CHECK(r.code == 403 && Body(r)["error"].Str().find("wait") != std::string::npos, "after 5 wrong PINs even the right one waits: %s", r.body.c_str());
    w.Later(31); r = Ask(w, b, "POST", "/api/hello", R"({"name":"Eve","pin":"4321"})", EVE); CHECK(r.code == 200, "half a minute later it is let in");
    r = Ask(w, b, "POST", "/api/team", R"({"op":"access","others":"watch"})", HOST, kyle, "", false); CHECK(r.code == 403 && w.GetAccess().othersManage, "no X-Fleet-Board header: refused (a stray web page)");
    r = Ask(w, b, "GET", "/api/state?t=" + ana, "", ANA); CHECK(r.code == 200, "a plain link (Save a copy) carries the token in the address");
    r = Ask(w, b, "POST", "/api/cmd", R"({"op":"stopall"})", ANA, "", "", true); CHECK(r.code == 401, "but a command never: without its token Ana is a stranger");
}


// people the game may have left behind: a player who got into a machine leaves their figure standing where they got in
// (the glue drops it when it can tell; tools/glue_test). The board says who a truck waits for; a figure that has not moved
// at all for a minute may be passed by for 2 minutes at the host's word, and counts again the moment it moves
static Json PersonOf(Board& b, const char* n) { Json s = StateOf(b); for (size_t i = 0; i < s["machines"].Size(); i++) if (s["machines"][i]["name"].Str() == n) return s["machines"][i]; return Json(); }
static void TestGhostWalkers() {
    printf("people on foot who may not be there\n");
    auto site = [](sim::World& w) { w.board.PlanOnOwnThread(false); w.Add("hauler_2", {0, -80}, 0); auto& p = w.Add("walker_2", {0, 0}, 0); p.pause = 1e9; w.Step(1.0 / 60);
        CHECK(Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":0,"z":60,"h":0})")["ok"].Bool(), "goto"); };
    {   // someone stands still on the way: respected, named, and not to be ignored while they may just be standing there
        sim::World w; site(w); auto* x = w.Find("hauler_2");
        for (int i = 0; i < 60 * 40; i++) w.Step(1.0 / 60);
        std::string why = w.board.Runs().at("hauler_2").why; printf("    after 40 s: %s, %.1f m from them\n", why.c_str(), Dist(x->p, {0, 0}));
        CHECK(Dist(x->p, {0, 0}) > 12 && std::fabs(x->v) < 0.05, "waits short of the person: %.1f m", Dist(x->p, {0, 0}));
        CHECK(why.rfind("waiting: a person (walker_2) ", 0) == 0 && why.find(" m ahead") != std::string::npos, "says who and how far: %s", why.c_str());
        CHECK(!PersonOf(w.board, "walker_2")["stale"].Bool() && PersonOf(w.board, "walker_2")["still"].Num() >= 39, "still for 40 s, not stale yet");
        Json r = Cmd(w.board, R"({"op":"person.ignore","name":"walker_2"})"); CHECK(!r["ok"].Bool(), "not ignored before a minute of not moving at all");
        CHECK(!Cmd(w.board, R"({"op":"person.ignore","name":"hauler_2"})")["ok"].Bool(), "only people");
        for (int i = 0; i < 60 * 30; i++) w.Step(1.0 / 60);
        why = w.board.Runs().at("hauler_2").why; printf("    after 70 s: %s\n", why.c_str());
        CHECK(PersonOf(w.board, "walker_2")["stale"].Bool() && why.find("(walker_2, not moved for 1 min)") != std::string::npos, "flagged: %s", why.c_str());
        CHECK(Dist(x->p, {0, 0}) > 12, "still waits: being flagged changes nothing by itself");
        // a guest's board cannot do it
        { sim::World g; site(g); for (int i = 0; i < 60 * 65; i++) g.Step(1.0 / 60); Snapshot sn = g.Snap(); sn.host = false; g.board.Tick(sn); CHECK(!Cmd(g.board, R"({"op":"person.ignore","name":"walker_2"})")["ok"].Bool(), "not on a guest's board"); }
        r = Cmd(w.board, R"({"op":"person.ignore","name":"walker_2"})"); CHECK(r["ok"].Bool(), "ignored: %s", r.Dump().c_str());
        w.Step(1.0 / 60); CHECK(PersonOf(w.board, "walker_2")["ignored"].Num() > 115, "the page is told for how long");
        double t0 = w.t; Run e = Drive(w, "hauler_2", 90); printf("    ignored: %s after %.0f s\n", RunName(e), w.t - t0);
        CHECK(e == Run::Parked && Dist(x->p, {0, 60}) < 1.5, "passes the figure and gets there");
    }
    {   // ignored, and then it moves: a person after all. The truck stops again at once
        sim::World w; site(w); auto* x = w.Find("hauler_2"); auto* p = w.Find("walker_2");
        for (int i = 0; i < 60 * 62; i++) w.Step(1.0 / 60);
        CHECK(Cmd(w.board, R"({"op":"person.ignore","name":"walker_2"})")["ok"].Bool(), "ignored");
        for (int i = 0; i < 60 * 2; i++) w.Step(1.0 / 60);
        double v0 = x->v; p->p = {0.6, 0.8}; double near = 1e9, vEnd = 0;
        for (int i = 0; i < 60 * 15; i++) { w.Step(1.0 / 60); near = std::min(near, Dist(x->p, p->p)); vEnd = x->v; }
        std::string why = w.board.Runs().at("hauler_2").why; printf("    it moved while ignored (truck at %.1f m/s): stops %.1f m from it: %s\n", v0, near, why.c_str());
        CHECK(v0 > 0.5 && near > 8 && std::fabs(vEnd) < 0.05, "stops for them again: %.1f m", near);
        CHECK(why.find("walker_2") != std::string::npos && PersonOf(w.board, "walker_2")["ignored"].t == Json::NUL, "counted again: %s", why.c_str());
    }
    {   // the 2 minutes run out
        sim::World w; w.board.PlanOnOwnThread(false); auto& p = w.Add("walker_2", {0, 0}, 0); p.pause = 1e9;
        for (int i = 0; i < 60 * 61; i++) w.Step(1.0 / 60);
        CHECK(Cmd(w.board, R"({"op":"person.ignore","name":"walker_2"})")["ok"].Bool(), "ignored");
        for (int i = 0; i < 60 * 119; i++) w.Step(1.0 / 60); CHECK(PersonOf(w.board, "walker_2")["ignored"].t != Json::NUL, "for 2 minutes");
        for (int i = 0; i < 60 * 2; i++) w.Step(1.0 / 60); CHECK(PersonOf(w.board, "walker_2")["ignored"].t == Json::NUL, "and no longer");
        CHECK(Cmd(w.board, R"({"op":"person.ignore","name":"walker_2"})")["ok"].Bool() && Cmd(w.board, R"({"op":"person.ignore","name":"walker_2","on":false})")["ok"].Bool(), "and taken back by hand");
        w.Step(1.0 / 60); CHECK(PersonOf(w.board, "walker_2")["ignored"].t == Json::NUL, "taken back");
    }
    {   // someone who walks about is never flagged
        sim::World w; w.Add("walker_2", {0, 0}, 0); double most = 0;
        for (int i = 0; i < 60 * 150; i++) { w.Step(1.0 / 60); if (i % 60 == 0) most = std::max(most, PersonOf(w.board, "walker_2")["still"].Num()); }
        CHECK(!PersonOf(w.board, "walker_2")["stale"].Bool() && most < 40, "walking: never stale (stood at most %.0f s)", most);
    }
    {   // the glue stops reporting a figure (its player got into a machine): the truck goes on within a moment
        sim::World w; site(w); for (int i = 0; i < 60 * 30; i++) w.Step(1.0 / 60);
        w.m.erase(std::remove_if(w.m.begin(), w.m.end(), [](const sim::SimM& q) { return q.name == "walker_2"; }), w.m.end());
        double t0 = w.t; Run e = Drive(w, "hauler_2", 60); printf("    the figure is no longer reported: %s %.0f s later\n", RunName(e), w.t - t0);
        CHECK(e == Run::Parked, "goes on");
    }
}


// multiplayer: machines another player's game runs reach the host late, in steps, or not at all
static bool Logged(Board& b, const char* text) { Json s = StateOf(b); for (size_t i = 0; i < s["log"].Size(); i++) if (s["log"][i]["text"].Str().find(text) != std::string::npos) return true; return false; }
static void TestRemote() {
    printf("another player's machines: frozen, jumping, left standing, gone\n");
    for (int ground = 0; ground < 2; ground++) {
        {   // it crosses the route, its news stops 14 m short of it while it drives on across, and comes back 6 s later where it got to
            sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {0, -80}, 0); auto& o = w.Add("hauler_9", {-30, 0}, 90); o.remote = true;
            if (ground) { NavData d; d.grid = Land(400, Flat); w.board.SetNav(d); } w.Step(1.0 / 60);
            CHECK(Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":0,"z":60,"h":0})")["ok"].Bool(), "goto");
            double clear = 1e9, frozeAt = -1, vMax = 0; std::string near, card; bool jumped = false;
            Run e = Drive(w, "hauler_2", 150, [&] {
                auto* x = w.Find("hauler_2"); auto* r = w.Find("hauler_9");
                if (w.t > 1 && r->in.drive == 0 && r->p.x < 0) r->in.drive = 0.4;
                if (frozeAt < 0 && r->p.x > -14) { frozeAt = w.t; r->news = false; }
                if (frozeAt > 0 && w.t > frozeAt + 6) r->news = true;
                if (r->p.x > 40) { r->in.drive = 0; r->in.brake = 1; }
                std::string who; double cl = w.MinClearance(&who); if (cl < clear) { clear = cl; near = who + " at " + std::to_string((int)w.t) + " s"; }
                const std::string& why = w.board.Runs().at("hauler_2").why; if (why.find("hauler_9") != std::string::npos && (card.empty() || why.find("no news") != std::string::npos)) card = why;
                if (getenv("FLEET_DBG") && int(w.t * 60) % 30 == 0) printf("      t %.1f us z %.1f v %.1f, it x %.1f (news x %.1f): %s\n", w.t, x->p.z, x->v, r->p.x, r->newsP.x, why.c_str());
                Json st = StateOf(w.board)["machines"]; for (size_t i = 0; i < st.Size(); i++) if (st[i]["name"].Str() == "hauler_9") { vMax = std::max(vMax, std::fabs(st[i]["v"].Num())); if (st[i]["remote"]["jumped"].Bool()) jumped = true; }
            });
            auto* x = w.Find("hauler_2");
            printf("    frozen, then a jump, ground %s: %s %.1f m off at %.0f s, closest %.2f m (%s), fastest it seemed %.1f m/s\n      card: %s\n", ground ? "known" : "unknown", RunName(e), Dist(x->p, {0, 60}), w.t, clear, near.c_str(), vMax, card.c_str());
            CHECK(frozeAt > 0 && e == Run::Parked && Dist(x->p, {0, 60}) < 1.5, "arrives: %s", w.board.Runs().at("hauler_2").why.c_str());
            CHECK(clear > 1.0, "kept clear of where it went while its news stood still: %.2f m (%s)", clear, near.c_str());
            CHECK(jumped && Logged(w.board, "hauler_9 (another player's) jumped"), "the jump is seen and said");
            CHECK(vMax < 6, "a jump is not taken for speed: %.1f m/s", vMax);
            CHECK(card.find("hauler_9 in the way (another player's") != std::string::npos && card.find("waiting") != std::string::npos, "the card says what it waits for and how long: %s", card.c_str());
        }
        {   // it drives ahead on the route and its news stops as it stops there for good (its player left the game)
            sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {0, -80}, 0); auto& o = w.Add("hauler_9", {0, -30}, 0); o.remote = true; o.in.drive = 0.4;
            if (ground) { NavData d; d.grid = Land(400, Flat); w.board.SetNav(d); } for (int i = 0; i < 60; i++) w.Step(1.0 / 60);   // it is on its way when the route is made
            Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":0,"z":60,"h":0})");
            std::string frozen, aged; double clear = 1e9;
            Run e = Drive(w, "hauler_2", 200, [&] {
                auto* r = w.Find("hauler_9"); if (w.t > 4 && r->news) { r->news = false; r->in.drive = 0; r->in.brake = 1; }
                clear = std::min(clear, w.MinClearance());
                const std::string& why = w.board.Runs().at("hauler_2").why;
                if (why.find("kept clear") != std::string::npos) frozen = why;
                if (why.find("taken as standing") != std::string::npos) aged = why;
            });
            auto* x = w.Find("hauler_2");
            printf("    left standing on the route, ground %s: %s %.1f m off at %.0f s, closest %.2f m\n      card: %s\n      then: %s\n", ground ? "known" : "unknown", RunName(e), Dist(x->p, {0, 60}), w.t, clear, frozen.c_str(), aged.c_str());
            CHECK(!frozen.empty() && !aged.empty() && aged.find(", waiting ") != std::string::npos, "the card says it waits for another player's machine, what it makes of it, and for how long");
            CHECK(Logged(w.board, "taken as standing where it was last seen"), "ages out, and says so");
            CHECK(e == Run::Parked && Dist(x->p, {0, 60}) < 1.5, "goes round it and on: %s %s", RunName(e), w.board.Runs().at("hauler_2").why.c_str());
            CHECK(clear > 0.4, "never touches it: %.2f", clear);
        }
        {   // it stands across the route, then is gone from the site (its player took it away)
            sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {0, -80}, 0); auto& o = w.Add("hauler_9", {-3, 0}, 90); o.remote = true;
            if (ground) { NavData d; d.grid = Land(400, Flat); w.board.SetNav(d); } w.Step(1.0 / 60);
            Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":0,"z":60,"h":0})");
            double goneAt = -1, movedAt = -1;
            Run e = Drive(w, "hauler_2", 120, [&] {
                const TruckRun& r = w.board.Runs().at("hauler_2");
                if (goneAt < 0 && r.blockedBy == "hauler_9" && w.t - r.blockedSince > 2) { goneAt = w.t; for (size_t i = 0; i < w.m.size(); i++) if (w.m[i].name == "hauler_9") { w.m.erase(w.m.begin() + i); break; } }
                if (goneAt > 0 && movedAt < 0 && w.Find("hauler_2")->v > 0.5) movedAt = w.t;
            });
            auto* x = w.Find("hauler_2");
            printf("    gone from the site, ground %s: on again %.1f s later, %s %.1f m off\n", ground ? "known" : "unknown", movedAt - goneAt, RunName(e), Dist(x->p, {0, 60}));
            CHECK(goneAt > 0 && movedAt > 0 && movedAt - goneAt < 3.5, "goes on once it is gone: %.1f s", movedAt - goneAt);
            CHECK(Logged(w.board, "hauler_9 (another player's) is no longer on the site"), "says it is gone");
            CHECK(e == Run::Parked && Dist(x->p, {0, 60}) < 1.5, "arrives");
            for (int i = 0; i < 60 * 11; i++) w.Step(1.0 / 60);
            bool still = false; Json st = StateOf(w.board)["machines"]; for (size_t i = 0; i < st.Size(); i++) if (st[i]["name"].Str() == "hauler_9") still = true;
            CHECK(!still, "and off the map after 10 s");
        }
    }
}


// ---------------------------------------------------------------------------------------------------------------
// ore sites: an area a loader works through, point by point
static Json SiteOf(Board& b, int id) { Json s = StateOf(b); for (size_t i = 0; i < s["sites"].Size(); i++) if ((int)s["sites"][i]["id"].Num() == id) return s["sites"][i]; return Json(); }
static void TestSiteCommands() {
    printf("ore sites: commands, order of the points, plan\n");
    Board b; b.PlanOnOwnThread(false);
    Snapshot sn; sn.t = 1; Obs lo; lo.name = "large_loader_2"; lo.kind = Kind::Loader; lo.p = {0, -20}; lo.headingKnown = true; sn.m.push_back(lo); b.Tick(sn);
    CHECK(!Cmd(b, R"({"op":"site.set","pts":[[0,0],[10,0]]})")["ok"].Bool(), "two corners refused");
    CHECK(!Cmd(b, R"({"op":"site.set","pts":[[0,0],[2,0],[2,2],[0,2]]})")["ok"].Bool(), "a tiny area refused");
    CHECK(!Cmd(b, R"({"op":"site.set","pts":[[0,0],[20,0],["a",20]]})")["ok"].Bool(), "a bad point refused");
    CHECK(!Cmd(b, R"({"op":"site.set","pts":[[0,0],[20,0],[20,20]],"step":-3})")["ok"].Bool(), "a bad step refused");
    CHECK(!Cmd(b, R"({"op":"site.set","pts":[[0,0],[20,0],[20,20]],"loader":""})")["ok"].Bool(), "an empty loader refused");
    CHECK(!Cmd(b, R"({"op":"site.set","pts":[[0,0],[20,0],[20,20]],"job":99})")["ok"].Bool(), "no such job");
    CHECK(!Cmd(b, R"({"op":"site.set","id":99,"depth":2})")["ok"].Bool(), "no such site");
    CHECK(!Cmd(b, R"({"op":"site.set","name":"x"})")["ok"].Bool(), "a new site needs its outline");
    CHECK(!Cmd(b, R"({"op":"site.skip","id":99})")["ok"].Bool() && !Cmd(b, R"({"op":"site.del"})")["ok"].Bool(), "skip, del: no such site");
    CHECK(StateOf(b)["sites"].Size() == 0, "nothing was made by the refused ones");
    // 30 m across, 12 m deep, north of the loader (z up): it digs facing +z, the row at z 0 first, from the west end (x -)
    Json r = Cmd(b, R"({"op":"site.set","pts":[[-15,0],[15,0],[15,12],[-15,12]],"loader":"large_loader_2","step":6,"loads":2})");
    CHECK(r["ok"].Bool() && r["job"].Num() > 0, "%s", r.Dump().c_str());
    int site = (int)r["id"].Num(), job = (int)r["job"].Num();
    Json st = SiteOf(b, site);
    CHECK(st["cells"].Size() == 10 && std::fabs(st["h"].Num()) < 1e-6, "10 points facing north: %d, h %.1f", (int)st["cells"].Size(), st["h"].Num());
    CHECK(st["cells"][(size_t)0][(size_t)1].Num() == 0 && st["cells"][(size_t)4][(size_t)1].Num() == 0 && st["cells"][(size_t)5][(size_t)1].Num() == 6, "the near row first");
    CHECK(std::fabs(st["cells"][(size_t)4][(size_t)0].Num() - st["cells"][(size_t)5][(size_t)0].Num()) < 1e-6, "the next row starts where the last ended");
    CHECK(st["cur"].Num() == 0 && st["job"].Num() == job, "the job digs its first point");
    FleetLoaderOrder o;
    CHECK(b.LoaderOrder("large_loader_2", &o) == 1 && std::fabs(o.dig_x - st["cells"][(size_t)0][(size_t)0].Num()) < 1e-6 && std::fabs(o.dig_z) < 1e-6 && std::fabs(o.dig_heading) < 1e-6, "the loader's order is the first point (%.1f,%.1f)", o.dig_x, o.dig_z);
    CHECK(o.load_z < -10, "a load spot behind the face (%.1f,%.1f)", o.load_x, o.load_z);
    unsigned v0 = o.order_version;
    CHECK(Cmd(b, (R"({"op":"site.skip","id":)" + std::to_string(site) + "}").c_str())["ok"].Bool(), "skip");
    sn.t = 2; b.Tick(sn);
    CHECK(SiteOf(b, site)["cur"].Num() == 1 && SiteOf(b, site)["done"].Str().substr(0, 2) == "10", "skipped on to the second: %s", SiteOf(b, site)["done"].Str().c_str());
    CHECK(b.LoaderOrder("large_loader_2", &o) && o.order_version != v0 && std::fabs(o.dig_x + 6) < 1e-6, "the loader is told the new point (%.1f)", o.dig_x);
    // the plan keeps it all, progress too; an older plan without sites still loads
    std::string plan = b.PlanJson();
    Board b2; std::string err;
    CHECK(b2.LoadPlan(plan, &err), "%s", err.c_str());
    CHECK(b2.PlanJson() == plan, "plan round trip with a site");
    CHECK(SiteOf(b2, site)["cur"].Num() == 1 && SiteOf(b2, site)["job"].Num() == job && SiteOf(b2, site)["cells"].Size() == 10, "progress kept");
    Json old; Json::Parse(plan, old); Json stripped = Json::Obj(); for (auto& kv : old.o) if (kv.first != "sites") stripped.Set(kv.first, kv.second);
    Board b3; CHECK(b3.LoadPlan(stripped.Dump(), &err), "a plan from before ore sites: %s", err.c_str());
    CHECK(StateOf(b3)["sites"].Size() == 0 && StateOf(b3)["jobs"][(size_t)0]["site"].t == Json::NUL, "no site, the job's link to it dropped");
    // a job can be put on a site, and off it; a site goes with one job only
    Json j2 = Cmd(b, (R"({"op":"job.set","name":"Other","site":)" + std::to_string(site) + "}").c_str());
    CHECK(j2["ok"].Bool() && SiteOf(b, site)["job"].Num() == j2["id"].Num(), "moved to the other job");
    CHECK(!Cmd(b, R"({"op":"job.set","id":1,"site":12345})")["ok"].Bool(), "job.set: no such site");
    // the outline changed: what was dug stays dug
    CHECK(Cmd(b, (R"({"op":"site.set","id":)" + std::to_string(site) + R"(,"pts":[[-15,0],[15,0],[15,18],[-15,18]]})").c_str())["ok"].Bool(), "bigger");
    st = SiteOf(b, site); CHECK(st["cells"].Size() == 15 && st["done"].Str()[0] == '1' && st["cur"].Num() == 1, "15 points, the first still done (%s, cur %d)", st["done"].Str().c_str(), (int)st["cur"].Num());
    CHECK(Cmd(b, (R"({"op":"site.set","id":)" + std::to_string(site) + R"(,"h":90})").c_str())["ok"].Bool(), "dug the other way across");
    st = SiteOf(b, site); { int d = 0; for (char ch : st["done"].Str()) d += ch == '1'; CHECK(d == 1 && st["cells"].Size() == 15 && std::fabs(st["h"].Num() - 90) < 1e-6, "turned: the dug cell still dug (%s)", st["done"].Str().c_str()); }
    CHECK(Cmd(b, (R"({"op":"site.del","id":)" + std::to_string(site) + "}").c_str())["ok"].Bool() && StateOf(b)["sites"].Size() == 0, "deleted");
    CHECK(StateOf(b)["jobs"][(size_t)1]["site"].t == Json::NUL, "its job has no site now");
}
// the ground over the point comes down (the survey sees the digging): on to the next. With a grade, points down to it are passed over
static void TestSiteGround() {
    printf("ore sites: dug down by the ground\n");
    Board b; b.PlanOnOwnThread(false);
    double dug[3] = {99, 99, 99};   // x of the cells dug down so far
    auto land = [&](double depthAt0) { NavData d; d.grid = Land(120, [&](double x, double z) { for (double c : dug) if (std::fabs(x - c) <= 3 && z >= 0 && z <= 6) return 5.0 - depthAt0; return 5.0; }); b.SetNav(d); };
    land(0);
    Snapshot sn; double t = 1; auto tick = [&] { sn.t = t += 0.1; b.Tick(sn); };
    tick();
    Json r = Cmd(b, R"({"op":"site.set","pts":[[-9,0],[9,0],[9,6],[-9,6]],"h":0,"step":6,"depth":1.5,"loads":50,"job":0})");
    int site = (int)r["id"].Num(); Json j = Cmd(b, (R"({"op":"job.set","loader":"large_loader_2","site":)" + std::to_string(site) + "}").c_str());
    CHECK(j["ok"].Bool(), "%s", j.Dump().c_str());
    tick(); Json st = SiteOf(b, site);
    CHECK(st["cells"].Size() == 3 && st["cur"].Num() == 0 && std::fabs(st["y0"].Num() - 5) < 1e-3, "3 points, the first started at 5 m (%s)", st["y0"].Dump().c_str());
    double x0 = st["cells"][(size_t)0][(size_t)0].Num(); dug[0] = x0;
    land(1.0); tick(); CHECK(SiteOf(b, site)["cur"].Num() == 0, "1 m down is not enough (1.5 asked)");
    CHECK(std::fabs(SiteOf(b, site)["down"].Num() - 1) < 1e-3, "the page is told how far down: %s", SiteOf(b, site)["down"].Dump().c_str());
    land(1.6); tick(); st = SiteOf(b, site);
    CHECK(st["cur"].Num() == 1 && st["done"].Str() == "100", "1.6 m down: on to the next (%s)", st["done"].Str().c_str());
    // a grade at 3.5 m: the third point is already down to it, so it is passed over; the second is done once it is too
    dug[2] = st["cells"][(size_t)2][(size_t)0].Num(); land(1.6);
    CHECK(Cmd(b, (R"({"op":"site.set","id":)" + std::to_string(site) + R"(,"grade":3.5})").c_str())["ok"].Bool(), "grade");
    FleetLoaderOrder o; CHECK(b.LoaderOrder("large_loader_2", &o) && o.has_grade && o.grade_y == 3.5, "the dig place cuts to the grade");
    tick(); CHECK(SiteOf(b, site)["cur"].Num() == 1, "the second is not down yet");
    dug[1] = st["cells"][(size_t)1][(size_t)0].Num(); land(1.6); tick(); st = SiteOf(b, site);
    CHECK(st["cur"].Num() == 3 && st["done"].Str() == "111", "all dug: %s, cur %d", st["done"].Str().c_str(), (int)st["cur"].Num());
    CHECK(!Cmd(b, (R"({"op":"job.start","id":)" + std::to_string((int)j["id"].Num()) + "}").c_str())["ok"].Bool(), "a dug-out site does not start");
    CHECK(Cmd(b, (R"({"op":"site.reset","id":)" + std::to_string(site) + "}").c_str())["ok"].Bool() && SiteOf(b, site)["cur"].Num() == 0, "start over");
}
// the quarry with the loader on a site: it goes from point to point (a truckload each here), the load spot follows, trucks keep hauling
static void TestSiteHaul() {
    printf("ore sites: a job works through the site\n");
    sim::World w; w.Quarry(3);
    Json r = Cmd(w.board, R"({"op":"site.set","pts":[[-15,0],[15,0],[15,12],[-15,12]],"loader":"large_loader_2","step":6,"loads":1})");
    CHECK(r["ok"].Bool() && r["job"].Num() == 1, "%s", r.Dump().c_str());
    int site = (int)r["id"].Num(); Json st0 = SiteOf(w.board, site);
    V2 load0; { Json s = StateOf(w.board); for (size_t i = 0; i < s["places"].Size(); i++) if (s["places"][i]["kind"].Str() == "load") load0 = {s["places"][i]["x"].Num(), s["places"][i]["z"].Num()}; }
    int curAtMove = -1, loadsAtMove = 0; double minClear = 1e9; std::string who; int lastCur = 0, steps = 0;
    for (int k = 0; k < 60 * 60 * 16; k++) {
        w.Step(1.0 / 60);
        if (k % 30) continue;
        Json st = SiteOf(w.board, site); int cur = (int)st["cur"].Num(); if (cur != lastCur) { steps++; lastCur = cur; }
        int loads = 0; for (auto& kv : w.board.Runs()) loads += kv.second.loads;
        if (curAtMove < 0) { Json s = StateOf(w.board); for (size_t i = 0; i < s["places"].Size(); i++) if (s["places"][i]["kind"].Str() == "load" && Dist(load0, {s["places"][i]["x"].Num(), s["places"][i]["z"].Num()}) > 5) { curAtMove = cur; loadsAtMove = loads; } }
        // the loader is told the current point
        FleetLoaderOrder o; if (cur < (int)st["cells"].Size() && w.board.LoaderOrder("large_loader_2", &o)) CHECK(std::fabs(o.dig_x - st["cells"][(size_t)cur][(size_t)0].Num()) < 1e-6, "order at the point");
        std::string c; double d = w.MinClearance(&c); if (d < minClear) { minClear = d; who = c; }
    }
    Json st = SiteOf(w.board, site); int loads = 0; for (auto& kv : w.board.Runs()) loads += kv.second.loads;
    printf("    %d loads, site at point %d of %d (%s), load spot moved at point %d, %d loads after that; closest %.2f m (%s)\n", loads, (int)st["cur"].Num() + 1, (int)st["cells"].Size(), st["done"].Str().c_str(), curAtMove + 1, loads - loadsAtMove, minClear, who.c_str());
    CHECK(steps >= 5 && st["cur"].Num() >= 5, "went through several points: %d steps", steps);
    CHECK(curAtMove >= 5, "the load spot followed once the loader had gone far (at point %d)", curAtMove + 1);
    CHECK(loads - loadsAtMove >= 2, "trucks kept hauling to the moved load spot: %d loads after", loads - loadsAtMove);
    CHECK(minClear > 0.2, "no contacts: %.2f m (%s)", minClear, who.c_str());
}


// fill sites: an area the loads are spread over, a spot at a time
static void TestFillCommands() {
    printf("fill sites: commands and the plan file\n");
    Board b; char c[400];
    CHECK(!Cmd(b, R"({"op":"place.set","kind":"fill","x":0,"z":0})")["ok"].Bool(), "no area");
    CHECK(!Cmd(b, R"({"op":"place.set","kind":"fill","pts":[[0,0],[10,0]]})")["ok"].Bool(), "two corners");
    CHECK(!Cmd(b, R"({"op":"place.set","kind":"fill","pts":[[0,0],[3,0],[3,3]]})")["ok"].Bool(), "too small");
    CHECK(!Cmd(b, R"({"op":"place.set","kind":"fill","pts":[[0,0],[2000,0],[0,50]]})")["ok"].Bool(), "too big");
    CHECK(!Cmd(b, R"({"op":"place.set","kind":"fill","pts":[[0,0],["a",0],[0,50]]})")["ok"].Bool(), "bad corner");
    CHECK(!Cmd(b, R"({"op":"place.set","kind":"fill","pts":[[0,0],[40,0],[40,30],[0,30]],"step":2})")["ok"].Bool(), "spacing too small");
    CHECK(!Cmd(b, R"({"op":"place.set","kind":"fill","pts":[[0,0],[40,0],[40,30],[0,30]],"target":"high"})")["ok"].Bool(), "bad target");
    CHECK(!Cmd(b, R"({"op":"place.set","kind":"fill","pts":[[0,0],[790,0],[790,790],[0,790]],"step":4})")["ok"].Bool(), "too many spots");
    int load = (int)Cmd(b, R"({"op":"place.set","kind":"load","x":20,"z":100,"h":0})")["id"].Num();
    Json r = Cmd(b, R"({"op":"place.set","kind":"fill","pts":[[0,0],[40,0],[40,30],[0,30]]})"); CHECK(r["ok"].Bool(), "%s", r.Dump().c_str());
    int fill = (int)r["id"].Num(), n = (int)r["spots"].Num(); CHECK(n >= 9 && n <= 16, "a 40 x 30 m area at 10 m: %d spots", n);
    Json p; { Json s = StateOf(b); for (size_t i = 0; i < s["places"].Size(); i++) if ((int)s["places"][i]["id"].Num() == fill) p = s["places"][i]; }
    CHECK(p["kind"].Str() == "fill" && p["name"].Str() == "Fill 1" && p["pts"].Size() == 4 && (int)p["spots"].Size() == n, "%s", p.Dump().c_str());
    CHECK(std::fabs(p["h"].Num()) < 5, "faces the load spot to the north: %.0f", p["h"].Num());   // (heading 0 is +z)
    CHECK(p["spots"][(size_t)0][(size_t)1].Num() < p["spots"][(size_t)(n - 1)][(size_t)1].Num(), "the far side first");
    CHECK((int)p["fill"]["next"].Num() == 0 && (int)p["fill"]["open"].Num() == n, "%s", p["fill"].Dump().c_str());
    int job = (int)Cmd(b, R"({"op":"job.set","name":"Fill job","addTruck":"hauler_2"})")["id"].Num();
    snprintf(c, sizeof c, R"({"op":"job.set","id":%d,"load":%d,"dump":%d})", job, fill, fill); CHECK(!Cmd(b, c)["ok"].Bool(), "a fill site is no load spot");
    snprintf(c, sizeof c, R"({"op":"job.set","id":%d,"load":%d,"dump":%d})", job, load, fill); CHECK(Cmd(b, c)["ok"].Bool(), "a fill site is a dump");
    snprintf(c, sizeof c, R"({"op":"fill.spot","id":%d,"i":%d,"used":true})", fill, n); CHECK(!Cmd(b, c)["ok"].Bool(), "no such spot");
    snprintf(c, sizeof c, R"({"op":"fill.spot","id":%d,"i":0,"used":true})", load); CHECK(!Cmd(b, c)["ok"].Bool(), "not a fill site");
    snprintf(c, sizeof c, R"({"op":"fill.spot","id":%d,"i":0,"used":true})", fill); CHECK(Cmd(b, c)["ok"].Bool(), "spot 1 used");
    snprintf(c, sizeof c, R"({"op":"place.set","id":%d,"target":12.5,"step":12})", fill); CHECK(Cmd(b, c)["ok"].Bool(), "target and spacing");
    // the plan keeps it, and what was tipped
    std::string plan = b.PlanJson(); Board b2; std::string err;
    CHECK(b2.LoadPlan(plan, &err), "%s", err.c_str()); CHECK(b2.PlanJson() == plan, "plan round trip with a fill site");
    Json q; Json::Parse(plan, q); bool tipped = false; for (size_t i = 0; i < q["places"].Size(); i++) if (q["places"][i]["kind"].Str() == "fill") tipped = q["places"][i]["spots"][(size_t)0][(size_t)2].Num() == 1 && q["places"][i]["target"].Num() == 12.5 && q["places"][i]["step"].Num() == 12;
    CHECK(tipped, "tips, target and spacing saved");
    // an older plan without fill sites, and one whose fill site has no spots yet: they are laid on loading
    CHECK(b2.LoadPlan(R"({"fleetBoardPlan":1,"nextId":5,"places":[{"id":2,"kind":"dump","name":"D","x":1,"z":2,"h":90,"grade":null},{"id":3,"kind":"fill","name":"F","x":0,"z":0,"h":0,"pts":[[0,0],[30,0],[30,30],[0,30]]}],"roads":[],"jobs":[{"id":4,"name":"J","dump":3}]})", &err), "%s", err.c_str());
    { Json s = StateOf(b2); CHECK(s["places"].Size() == 2 && s["places"][(size_t)1]["spots"].Size() >= 4 && s["jobs"][(size_t)0]["dump"].Num() == 3, "%s", s["places"].Dump().c_str()); }
    // moved: the spots and their tips go with it
    snprintf(c, sizeof c, R"({"op":"place.set","id":%d,"x":120,"z":-15})", fill); CHECK(Cmd(b, c)["ok"].Bool(), "move");
    { Json s = StateOf(b); for (size_t i = 0; i < s["places"].Size(); i++) if ((int)s["places"][i]["id"].Num() == fill) { const Json& f = s["places"][i]; CHECK(std::fabs(f["x"].Num() - 120) < 0.01 && f["spots"][(size_t)0][(size_t)0].Num() > 90 && f["spots"][(size_t)0][(size_t)2].Num() == 1, "%s", f.Dump().c_str()); } }
    snprintf(c, sizeof c, R"({"op":"fill.reset","id":%d})", fill); CHECK(Cmd(b, c)["ok"].Bool(), "start over");
    snprintf(c, sizeof c, R"({"op":"fill.del","id":%d})", load); CHECK(!Cmd(b, c)["ok"].Bool(), "fill.del: not a fill site");
    CHECK(Cmd(b, R"({"op":"fill.set","pts":[[300,0],[340,0],[340,30],[300,30]],"step":8})")["ok"].Bool(), "fill.set makes one too");
    snprintf(c, sizeof c, R"({"op":"fill.del","id":%d})", fill); CHECK(Cmd(b, c)["ok"].Bool(), "delete");
    { Json s = StateOf(b); CHECK(s["jobs"][(size_t)0]["dump"].Num() == 0, "the job lost its dump"); }
}
// a job tips over a fill site: several spots, no contact, the trucks keep going round
static void TestFillHaul() {
    for (int k = 0; k < 5; k++) {   // over known ground and not, 2 and 3 trucks; and last a small site that fills up
        const int ground = k < 2 || k == 4, trucks = k % 2 ? 3 : 2 + (k == 4), small = k == 4; if (getenv("FLEET_FILLK") && atoi(getenv("FLEET_FILLK")) != k) continue;
        sim::World w; w.board.PlanOnOwnThread(false); w.Add("large_loader_2", {0, -8}, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_2"});
        std::string list; for (int i = 0; i < trucks; i++) { std::string n = "hauler_" + std::to_string(i + 2); w.Add(n, {40.0 + 16 * i, -30}, -90); list += (i ? ",\"" : "\"") + n + "\""; }
        if (ground) { NavData d; d.grid = Land(300, Flat); w.board.SetNav(d); }
        w.Step(1.0 / 60); int job = (int)Cmd(w.board, R"({"op":"dig.here","loader":"large_loader_2","x":0,"z":0,"h":0})")["job"].Num();
        Json r = Cmd(w.board, small ? R"({"op":"place.set","kind":"fill","pts":[[-110,-60],[-50,-60],[-50,-105],[-110,-105]]})" : R"({"op":"place.set","kind":"fill","pts":[[-130,-55],[-40,-55],[-40,-125],[-130,-125]]})"); CHECK(r["ok"].Bool(), "%s", r.Dump().c_str()); int fill = (int)r["id"].Num();
        char c[300]; snprintf(c, sizeof c, R"({"op":"job.set","id":%d,"dump":%d,"trucks":[%s]})", job, fill, list.c_str()); CHECK(Cmd(w.board, c)["ok"].Bool(), "set");
        snprintf(c, sizeof c, R"({"op":"job.start","id":%d})", job); CHECK(Cmd(w.board, c)["ok"].Bool(), "start");
        double clear = 1e9; std::string near; std::set<std::string> blocked; int both = 0; std::map<int, int> at;   // spot -> tips seen
        for (int i = 0; i < 60 * 60 * 25; i++) {
            w.Step(1.0 / 60); if (i % 6) continue;
            std::string who; double cl = w.MinClearance(&who); if (cl < clear) { clear = cl; near = who + " at " + std::to_string((int)w.t) + " s"; }
            int tipping = 0; for (auto& kv : w.board.Runs()) { if (kv.second.st == Run::Tipping) tipping++; if (kv.second.st == Run::Blocked && kv.second.why.rfind("Fill 1", 0) != 0 && !blocked.count(kv.first)) { blocked.insert(kv.first); printf("    blocked: %s at %.0f s: %s\n", kv.first.c_str(), w.t, kv.second.why.c_str()); } }
            if (tipping > 1) both++;
        }
        int loads = 0; for (auto& kv : w.board.Runs()) loads += kv.second.loads;
        if (loads < 10) for (auto& kv : w.board.Runs()) { auto* x = w.Find(kv.first); printf("    %s: %s, %s; at %.0f,%.0f h %.0f, goal %d, s %.0f of %.0f, by %s\n", kv.first.c_str(), RunName(kv.second.st), kv.second.why.c_str(), x->p.x, x->p.z, x->hf / DEG, kv.second.goal, kv.second.s, kv.second.path.Length(), kv.second.blockedBy.c_str()); }
        Json s = StateOf(w.board), f; for (size_t i = 0; i < s["places"].Size(); i++) if ((int)s["places"][i]["id"].Num() == fill) f = s["places"][i];
        int spots = 0, tips = 0, most = 0; for (size_t i = 0; i < f["spots"].Size(); i++) { int t = (int)f["spots"][i][(size_t)2].Num(); if (t) spots++; tips += t; most = std::max(most, t); }
        printf("fill site%s, %d trucks, ground %s: %d loads in 25 minutes on %d of %d spots, %.1f s with two tipping at once, closest %.2f m (%s)\n", small ? " that fills up" : "", trucks, ground ? "known" : "unknown", loads, spots, (int)f["spots"].Size(), both / 10.0, clear, near.c_str());
        if (small) CHECK(spots == (int)f["spots"].Size() && f["fill"]["full"].Str() == "Fill 1 is full", "it fills up, then the trucks wait: %d of %d spots", spots, (int)f["spots"].Size());
        else CHECK(loads >= (trucks == 2 ? 12 : 15), "trucks keep going round: %d loads", loads); CHECK(tips == loads && most == 1 && spots == loads, "each load on a spot of its own: %d loads, %d tips, %d spots", loads, tips, spots);
        CHECK(clear > (ground ? 0.4 : 0.3), "never touch: %.2f %s", clear, near.c_str()); CHECK(blocked.empty(), "never stuck");   // (straight across unknown ground they pass closer, as in RunQuarry)
    }
}


// ---------------------------------------------------------------------------------------------------------------
// road condition: potholes, ruts, heaps, washboard and side slope found in the surveyed heights, and nothing on a good road
namespace rc {
// a rolling site; road A (z = -40) smooth; road B (z = 0, one lane) with a pothole, two ruts, a heap and washboard;
// road C (a diagonal) with a stretch of side slope (10 % on top of the site's own 3-5 %) and a pothole on it
const V2 C0{-80, 60}, C1{80, 140};
double Bowl(double d, double r) { return d < r ? 0.5 * (1 + std::cos(PI * d / r)) : 0; }
double Ground(double x, double z) {
    double y = 0.03 * x + 2 * std::sin(x / 40) + 0.5 * std::sin(z / 30);
    if (std::fabs(z) < 6) {   // road B
        y -= 0.15 * Bowl(std::hypot(x + 50, z), 0.75);                                                       // pothole, 1.5 m across, 15 cm
        if (x > -20 && x < 20) for (double o : {-1.2, 1.2}) { double d = std::fabs(z - o); y -= 0.10 * (d < 0.25 ? 1 : d < 0.45 ? (0.45 - d) / 0.2 : 0); }   // ruts, 10 cm
        y += 0.40 * Bowl(std::hypot(x - 50, z - 0.3), 1.2);                                                  // spilled load, 40 cm
        if (x > 70 && x < 90) y += 0.02 * std::sin(2 * PI * x / 0.8);                                        // washboard, 4 cm, 0.8 m waves
    }
    if (x > -40 && x < 40) for (double o : {29.5, 31.5}) { double d = std::fabs(z - o); y -= 0.10 * (d < 0.25 ? 1 : d < 0.45 ? (0.45 - d) / 0.2 : 0); }   // road D: ruts between the 1 m samples
    V2 d = C1 - C0; double L = Len(d); V2 u = d * (1 / L), lf{u.z, -u.x}; V2 p{x, z}; double s = Dot(p - C0, u), lat = Dot(p - C0, lf);
    if (std::fabs(lat) < 6) {
        double on = Cl((s - 60) / 5, 0, 1) * Cl((110 - s) / 5, 0, 1); y += 0.10 * lat * on;                 // side slope 10 %, s 60..110
        y -= 0.20 * Bowl(Dist(p, C0 + u * 150 + lf * 0.5), 0.8);                                            // pothole, 20 cm
    }
    return y;
}
std::vector<RoadCondIn> Roads() {
    RoadCondIn a; a.id = 1; a.name = "A"; a.pts = {{-100, -40}, {0, -40}, {100, -40}};
    RoadCondIn b; b.id = 2; b.name = "B"; b.pts = {{-100, 0}, {100, 0}};
    RoadCondIn c; c.id = 3; c.name = "C"; c.pts = {C0, C1};
    RoadCondIn d; d.id = 4; d.name = "D"; d.pts = {{-100, 30.5}, {100, 30.5}};
    return {a, b, c, d};
}
const RoadSpot* Find(const RoadCondition& r, SpotKind k, V2 near, double tol) { for (auto& p : r.spots) if (p.kind == k && Dist(p.p, near) < tol) return &p; return nullptr; }
int Count(const RoadCondition& r, SpotKind k) { int n = 0; for (auto& p : r.spots) n += p.kind == k; return n; }
std::shared_ptr<FineGround> Fine(const std::vector<std::vector<V2>>& lines, int cells, double step, std::function<double(double, double)> y) {
    double x0 = -cells * step / 2;
    return ReadStrips(lines, 6, cells, cells, step, x0, x0, [&](int k, int i0, int n, float* out) { for (int i = 0; i < n; i++) out[i] = (float)y(x0 + (i0 + i) * step, x0 + k * step); return true; });
}
}  // namespace rc
static void TestRoadCondition() {
    printf("road condition\n");
    auto roads = rc::Roads(); std::vector<std::vector<V2>> lines; for (auto& r : roads) lines.push_back(r.pts);
    auto ms = [] { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
    // the game's own 0.25 m heights along the roads (as the survey reads them)
    double t0 = ms(); auto fine = rc::Fine(lines, 1600, 0.25, rc::Ground); double tRead = ms() - t0;
    auto coarse = Land(400, [](double x, double z) { return std::round(rc::Ground(x, z) * 100) / 100; });   // the NavGrid: 1 m, to 1 cm
    t0 = ms(); auto c = SurveyRoads(roads, *coarse, fine.get()); double tRun = ms() - t0;
    printf("    fine ground: %zu blocks read in %.0f ms; four roads in %.0f ms\n", fine->blocks.size(), tRead, tRun);
    const RoadCondition &A = c->roads[0], &B = c->roads[1], &C = c->roads[2];
    auto say = [](const RoadCondition& r) {
        printf("    road %s at %.2f m: score %.0f, %zu spots:", r.name.c_str(), r.res, r.score, r.spots.size());
        for (auto& p : r.spots) printf(" %s(%.0f,%.0f %+.0f cm %.1fx%.1f m)", SpotKindName(p.kind), p.p.x, p.p.z, p.depth * 100, p.len, p.wid);
        printf("\n");
    };
    const RoadCondition& D = c->roads[3]; say(A); say(B); say(C); say(D);
    CHECK(A.known && B.known && C.known && A.res == 0.25 && A.seesRuts, "read from the fine ground");
    CHECK(A.spots.empty(), "nothing on the smooth road: %zu spots", A.spots.size());
    double worstA = 0; for (auto& t : A.stretches) worstA = std::max(worstA, t.score); CHECK(worstA < 15, "the smooth road is good all along: worst %.0f", worstA);
    const RoadSpot* ph = rc::Find(B, SpotKind::Pothole, {-50, 0}, 1.5); CHECK(ph && ph->depth < -0.11 && ph->depth > -0.19 && ph->wid < 2.5, "the pothole: %.2f m", ph ? ph->depth : 0);
    int ruts = 0; for (auto& p : B.spots) if (p.kind == SpotKind::Rut && std::fabs(std::fabs(p.off) - 1.2) < 0.3 && p.len > 30 && p.depth < -0.07) ruts++;
    CHECK(ruts == 2, "both ruts, the length of them: %d", ruts);
    const RoadSpot* hp = rc::Find(B, SpotKind::Heap, {50, 0.3}, 1.5); CHECK(hp && hp->depth > 0.33 && hp->depth < 0.45 && hp->vol > 0.2, "the heap: %.2f m, %.2f m3", hp ? hp->depth : 0, hp ? hp->vol : 0);
    const RoadSpot* wb = rc::Find(B, SpotKind::Washboard, {80, 0}, 6); CHECK(wb && wb->len > 12 && wb->depth > 0.025, "the washboard: %.0f m, %.3f m", wb ? wb->len : 0, wb ? wb->depth : 0);
    CHECK(rc::Count(B, SpotKind::Pothole) == 1 && rc::Count(B, SpotKind::Heap) == 1 && rc::Count(B, SpotKind::Rut) == 2 && rc::Count(B, SpotKind::Washboard) == 1 && B.spots.size() == 5, "nothing else on B");
    V2 u = (rc::C1 - rc::C0) * (1 / Dist(rc::C0, rc::C1));
    const RoadSpot* cs = rc::Find(C, SpotKind::CrossSlope, rc::C0 + u * 85, 15); CHECK(cs && cs->depth > 0.09 && cs->depth < 0.17 && cs->len > 40 && cs->len < 56, "the side slope: %.3f over %.0f m", cs ? cs->depth : 0, cs ? cs->len : 0);
    CHECK(rc::Find(C, SpotKind::Pothole, rc::C0 + u * 150, 1.5), "the pothole on the diagonal");
    CHECK(rc::Count(C, SpotKind::Rut) + rc::Count(C, SpotKind::Heap) + rc::Count(C, SpotKind::Ridge) == 0, "nothing more on C");
    CHECK(B.score > 30 && B.level >= 2 && A.level == 0, "B is poor, A good: %.0f %.0f", B.score, A.score);
    const RoadStretch* rs = B.At(100); CHECK(rs && rs->rut > 0.08 && rs->level >= 1, "the rutted stretch: rut %.2f, score %.0f", rs ? rs->rut : 0, rs ? rs->score : 0);
    { const RoadCondition* on = nullptr; const RoadStretch* t = c->StretchAt({0, 1}, 3, &on); CHECK(t && on && on->id == 2 && t == rs, "StretchAt finds B's stretch"); CHECK(!c->StretchAt({0, 20}), "and nothing off the roads"); }
    // the same over the NavGrid alone (1 m, to 1 cm): it says it cannot see ruts, finds the heap, and still nothing on A
    auto k = SurveyRoads(roads, *coarse, nullptr); say(k->roads[0]); say(k->roads[1]);
    CHECK(k->roads[1].res == 1 && !k->roads[1].seesRuts, "1 m: says it cannot see ruts");
    CHECK(k->roads[0].spots.empty(), "1 m: nothing on the smooth road");
    CHECK(rc::Find(k->roads[1], SpotKind::Heap, {50, 0.3}, 2), "1 m: the heap");
    // ruts that fall between the 1 m samples: plain at 0.25 m, not there at all at 1 m (what the 1 m ground cannot tell)
    say(k->roads[3]); CHECK(rc::Count(D, SpotKind::Rut) == 2 && D.spots.size() == 2, "0.25 m: road D's ruts"); CHECK(k->roads[3].spots.empty(), "1 m: road D looks smooth");
    // grade sticks: the road's middle against them
    { RoadCondIn g = roads[0]; g.pts = {{-100, -40}, {-50, -40}, {0, -40}, {50, -40}, {100, -40}}; for (V2 p : g.pts) g.grade.push_back(rc::Ground(p.x, p.z) - 0.2);
      RoadCondition r = SurveyRoad(g, *fine); int n = 0; double worst = 0; for (auto& t : r.stretches) if (t.sticks) { n += t.sticks; worst = std::max(worst, std::fabs(t.toGrade - 0.2)); }
      CHECK(n == 5 && worst < 0.03, "20 cm above its grade sticks: %d sticks, off by %.3f", n, worst); }

    // the board: worked out when the ground comes, in the state, and the roll / regrade button
    {
        sim::World w; w.board.PlanOnOwnThread(false); NavData d; d.grid = coarse; d.fine = fine;
        d.roads.push_back({"b", "Road B", {{-100, 0}, {-50, 0}, {0, 0}, {50, 0}, {100, 0}}, {}});
        w.board.SetNav(d); Cmd(w.board, R"({"op":"road.set","name":"Smooth","oneLane":false,"pts":[[-100,-40],[100,-40]]})"); for (int i = 0; i < 200; i++) w.Step(1.0 / 60);
        Json st = StateOf(w.board); const Json& rcj = st["roadCond"]["roads"];
        CHECK(rcj.Size() == 2, "both roads in the state: %zu", rcj.Size());
        const Json* jb = nullptr; const Json* js = nullptr; for (size_t i = 0; i < rcj.Size(); i++) (rcj[i]["name"].Str() == "Road B" ? jb : js) = &rcj[i];
        CHECK(jb && js && (*jb)["spots"].Size() == 5 && (*js)["spots"].Size() == 0 && (*js)["width"].Num() == 8 && (*jb)["width"].Num() == 4, "spots and widths in the state");
        if (jb) {
            CHECK((*jb)["stretches"].Size() == 20 && (*jb)["stretches"][(size_t)0]["pts"].Size() >= 2, "stretches with their lines");
            char q[160]; snprintf(q, sizeof q, R"({"op":"road.fix","road":%d,"spot":0})", (int)(*jb)["id"].Num()); Json r = Cmd(w.board, q);
            CHECK(r["ok"].Bool() && !r["queued"].Bool() && !r["note"].Str().empty(), "the button answers, nothing wired: %s", r.Dump().c_str());
            // with a grading job on the road (board_works.cpp), "regrade" starts it; and the road works' condition has the surface in it
            { Json wr = StateOf(w.board)["works"]["roads"]; double cb = -1, cs = -1, sb = -1; int nb = -1;
              for (size_t i = 0; i < wr.Size(); i++) { if (wr[i]["name"].Str() == "Road B") { cb = wr[i]["cond"].Num(); sb = wr[i]["surface"].Num(-1); nb = (int)wr[i]["spots"].Num(); } if (wr[i]["name"].Str() == "Smooth") cs = wr[i]["cond"].Num(); }
              printf("    road works' condition: Road B %.0f%% (surface %.0f, %d spots), Smooth %.0f%%\n", cb, sb, nb, cs);
              CHECK(sb > 30 && nb == 5 && cb < cs - 10 && cs > 90, "the surface feeds the road works' condition"); }
            CHECK(r["note"].Str().find("Road works") != std::string::npos, "regrade with no grading job: says where to set one up");
            { auto& x = w.Add("dozer_2", {-90, -10}, 0); x.steer = Obs::Steer::Tracks; x.geom = {1.5, 1.5, 0.5, 6}; x.geomKnown = x.canDrive = true; w.Step(1.0 / 60);
              char g[160]; snprintf(g, sizeof g, R"({"op":"grade.set","dozer":"dozer_2","road":%d})", (int)(*jb)["id"].Num()); CHECK(Cmd(w.board, g)["ok"].Bool(), "grading job");
              Json a = Cmd(w.board, q); Json jobs = StateOf(w.board)["works"]["jobs"];
              CHECK(a["ok"].Bool() && a["queued"].Bool() && jobs.Size() == 1 && jobs[(size_t)0]["active"].Bool(), "regrade starts the road's grading job: %s", a.Dump().c_str());
              Cmd(w.board, R"({"op":"stopall"})"); }
            RoadFixAsk got; w.board.SetRoadFixHook([&](const RoadFixAsk& a) { got = a; Json o = Json::Obj(); o.Set("ok", true); o.Set("queued", true); return o; });
            r = Cmd(w.board, q); CHECK(r["queued"].Bool() && got.road == (int)(*jb)["id"].Num() && got.spot == 0 && got.s1 > got.s0, "a hook gets the spot: %s %.0f-%.0f", got.how.c_str(), got.s0, got.s1);
            CHECK(got.how == (got.kind == SpotKind::Heap ? "regrade" : "roll"), "roll or regrade by its kind");
        }
        // the ground changes (the heap is taken away): worked out again
        auto clean = rc::Fine(lines, 1600, 0.25, [](double x, double z) { return rc::Ground(x, z) - (std::fabs(z) < 6 ? 0.40 * rc::Bowl(std::hypot(x - 50, z - 0.3), 1.2) : 0); });
        int v0 = w.board.RoadCond()->ver; d.fine = clean; w.board.SetNav(d); for (int i = 0; i < 60 * 3; i++) w.Step(1.0 / 60);
        auto now = w.board.RoadCond(); const RoadCondition* nb = nullptr; for (auto& r : now->roads) if (r.name == "Road B") nb = &r;
        CHECK(now->ver > v0 && nb && !rc::Find(*nb, SpotKind::Heap, {50, 0.3}, 2), "the heap is gone from it once the ground changed");
    }
    // a big site: 4 km2 at 0.25 m (8000 x 8000 cells), 24 roads of 500 m; and over a 2000 x 2000 NavGrid alone
    {
        std::vector<RoadCondIn> many; std::vector<std::vector<V2>> ls;
        for (int i = 0; i < 24; i++) { RoadCondIn r; r.id = i + 1; r.name = "R" + std::to_string(i); double a = i * 0.26; V2 o{-600.0 + 50 * (i % 12), -400.0 + 400 * (i / 12)}; r.pts = {o, o + Dir(a) * 250, o + Dir(a + 0.3) * 500}; r.width = i % 2 ? 8 : 4; many.push_back(r); ls.push_back(r.pts); }
        auto bump = [](double x, double z) { return 0.02 * x + 3 * std::sin(z / 50) + (std::fmod(std::fabs(x * 7 + z * 3), 37) < 1 ? 0.12 : 0); };
        t0 = ms(); auto big = rc::Fine(ls, 8000, 0.25, bump); double tr = ms() - t0;
        t0 = ms(); auto bc = SurveyRoads(many, *Land(10, Flat), big.get()); double tf = ms() - t0;
        auto g2 = std::make_shared<NavGrid>(); g2->w = g2->h = 2000; g2->step = 1; g2->x0 = g2->z0 = -1000; g2->y.resize(4000000); for (int z = 0; z < 2000; z++) for (int x = 0; x < 2000; x++) g2->y[(size_t)z * 2000 + x] = (float)bump(x - 1000.0, z - 1000.0);
        t0 = ms(); auto bn = SurveyRoads(many, *g2, nullptr); double tn = ms() - t0;
        int sp = 0; bool all = true; for (auto& r : bc->roads) { sp += (int)r.spots.size(); all = all && r.known && r.res == 0.25; }
        printf("    big site: %zu blocks (%.0f MB) read in %.0f ms; 12 km of road worked out in %.0f ms at 0.25 m (%d spots), %.0f ms over a 1 m NavGrid\n", big->blocks.size(), big->Cells() * 4 / 1e6, tr, tf, sp, tn);
        CHECK(all && tf < 3000 && tn < 1500, "quick enough, off the tick");
    }
}


// a roller rolls a road that a haul job uses at the same time: a two-lane road and a one-lane one (the quarry's)
static int rollAside = 0;
static void TestRoll() {
    struct C { const char* road; int passes; double minutes; Obs::Steer steer; bool ground; };
    for (C c : {C{"Dump road", 2, 30, Obs::Steer::Hinge, false}, C{"Narrow cut", 2, 60, Obs::Steer::Hinge, false}, C{"Narrow cut", 1, 30, Obs::Steer::Wheels, true}}) {
        static int ci = -1; ci++; if (getenv("FLEET_ROLL") && atoi(getenv("FLEET_ROLL")) != ci) continue;
        sim::World w; w.Quarry(3, false); if (c.ground) { w.board.PlanOnOwnThread(false); NavData d; d.grid = Land(700, Flat); w.board.SetNav(d); }
        w.Find("walker")->p = {-140, -40}; w.Find("walker")->walkTo = {-140, -40};   // (off the cut: the roller stops for people, but this test is about trucks)
        // (and the other one off the pit road: it wandered onto it by the cut's mouth and stood a truck there for 150 s, holding the
        // cut, so one at the far end gave way to it and then to the roller, two waits back to back: people, not the roll, held it)
        // (the narrow cut's cases only: its mouth is on the pit road, the dump road's is not)
        if (c.road == std::string("Narrow cut")) { w.Find("walker_2")->p = {20, 60}; w.Find("walker_2")->walkTo = {20, 60}; }
        auto& ro = w.AddRoller(c.steer == Obs::Steer::Hinge ? "compactor" : "compactor_w", {-182, -124}, -60, c.steer); (void)ro;
        rollAside = 0; w.board.SetLog([](const char* s) { if (strstr(s, "aside on")) rollAside++; if (getenv("FLEET_LOG")) printf("      %s\n", s); });
        w.Step(1.0 / 60);
        Json st = StateOf(w.board); int road = 0; for (size_t i = 0; i < st["roads"].Size(); i++) if (st["roads"][i]["name"].Str() == c.road) road = (int)st["roads"][i]["id"].Num();
        CHECK(road, "road %s", c.road);
        char b[300]; snprintf(b, sizeof b, R"({"op":"roll.set","roller":"%s","road":%d,"passes":%d,"speed":5})", ro.name.c_str(), road, c.passes);
        Json r = Cmd(w.board, b); CHECK(r["ok"].Bool(), "%s", r.Dump().c_str()); int id = (int)r["id"].Num();
        snprintf(b, sizeof b, R"({"op":"roll.start","id":%d})", id); r = Cmd(w.board, b); CHECK(r["ok"].Bool(), "%s", r.Dump().c_str());
        Cmd(w.board, R"({"op":"job.start","id":1})");
        std::vector<V2> cut{{-80, -40}, {-120, -80}, {-160, -100}, {-200, -110}};
        auto inCut = [&](V2 p, double h, int& dir) {
            for (size_t i = 0; i + 1 < cut.size(); i++) { V2 a = cut[i], bb = cut[i + 1]; V2 q = a + (bb - a) * SegT(a, bb, p); if (Dist(p, q) > 3.5) continue; if (Dist(p, cut.front()) < 8 || Dist(p, cut.back()) < 8) return false; dir = Dot(Dir(h), bb - a) > 0 ? 1 : -1; return true; }
            return false;
        };
        double clear = 1e9, worstStill = 0, doneAt = -1; std::string near, worstWhy; std::map<std::string, double> still; int conflicts = 0; Json rs;
        for (int k = 0; k < c.minutes * 3600; k++) {
            w.Step(1.0 / 60);
            if (k % 6) continue;
            std::string who; double cl = w.MinClearance(&who); if (cl < clear) { clear = cl; near = who + " at " + std::to_string((int)w.t) + " s"; }
            for (auto& kv : w.board.Runs()) {   // a truck on its way that stands
                const TruckRun& t = kv.second; const sim::SimM* x = w.Find(kv.first); if (!x || x->kind != Kind::Hauler) continue;
                bool onWay = t.st == Run::ToLoad || t.st == Run::ToDump; double& s = still[kv.first];
                s = onWay && std::fabs(x->v) < 0.1 ? s + 0.1 : 0; if (getenv("FLEET_RDBG") && s > 30 && k % 600 == 0) printf("   [%.0f] %s still %.0f: %s | %s | by '%s' resv %.0f for '%s' s %.0f/%.0f at %.0f,%.0f held %zu\n", w.t, kv.first.c_str(), s, t.why.c_str(), t.waitingFor.c_str(), t.blockedBy.c_str(), t.resvHold > 1e17 ? -1.0 : t.resvHold, t.resvFor.c_str(), t.s, t.path.Length(), x->p.x, x->p.z, t.held.size()); if (s > worstStill) { worstStill = s; worstWhy = kv.first + ": " + t.why + " at " + std::to_string((int)w.t) + " s"; }
            }
            int fwd = 0, back = 0; for (auto& x : w.m) if (x.kind == Kind::Hauler || x.kind == Kind::Roller) { int d; if (std::fabs(x.v) > 0.2 && inCut(x.p, x.hf, d) && x.kind == Kind::Hauler) (d > 0 ? fwd : back)++; }
            if (fwd && back) conflicts++;
            if (k % 600 == 0 && doneAt < 0) { Json s2; Json::Parse(w.board.State(false), s2); rs = s2["rolls"][(size_t)0]; if (rs["done"].Bool()) doneAt = w.t; }
        }
        Json s2; Json::Parse(w.board.State(false), s2); rs = s2["rolls"][(size_t)0]; if (rs["done"].Bool() && doneAt < 0) doneAt = w.t;
        int loads = 0; for (auto& kv : w.board.Runs()) loads += kv.second.loads;
        printf("roll %s, %s roller, %d passes, ground %s: %s after %.0f s (%d of %d strip passes, %d strips), pulled aside %d times; %d loads hauled meanwhile, a truck stood at most %.0f s (%s), closest %.2f m (%s), %d lane conflicts\n",
               c.road, c.steer == Obs::Steer::Hinge ? "articulated" : "front-wheel", c.passes, c.ground ? "known" : "unknown", rs["done"].Bool() ? "done" : rs["why"].Str().c_str(), doneAt, (int)rs["got"].Num(), (int)rs["need"].Num(), (int)rs["strips"].Num(), rollAside, loads, worstStill, worstWhy.c_str(), clear, near.c_str(), conflicts);
        CHECK(rs["done"].Bool() && rs["got"].Num() == rs["need"].Num() && rs["need"].Num() > 0, "every strip rolled: %s", rs.Dump().c_str());
        CHECK(clear > 0.3, "no contact: %.2f m (%s)", clear, near.c_str());
        CHECK(worstStill < 150, "trucks are not held up long: %.0f s", worstStill);
        CHECK(loads >= 6, "the haul goes on: %d loads", loads);
        CHECK(conflicts == 0, "never both ways in the one-lane cut");
        w.board.SetLog(nullptr);
    }
    {   // commands: the roller kind, marking, a stretch too short, changes while it rolls
        CHECK(KindFromName("compactor_2") == Kind::Roller && KindFromName("hauler_2") == Kind::Hauler, "the game's compactor is a roller");
        sim::World w; w.Add("hauler_2", {0, 0}, 0); w.AddRoller("compactor", {0, 20}, 0); w.Step(1.0 / 60);
        int road = (int)Cmd(w.board, R"({"op":"road.set","oneLane":false,"pts":[[0,30],[0,130]]})")["id"].Num(); char b[200];
        CHECK(Cmd(w.board, R"({"op":"machine.mark","name":"hauler_2","roller":true})")["ok"].Bool(), "mark");
        Json s = StateOf(w.board); bool marked = false; for (size_t i = 0; i < s["machines"].Size(); i++) if (s["machines"][i]["name"].Str() == "hauler_2") marked = s["machines"][i]["roller"].Bool(); CHECK(marked, "marked as a roller");
        snprintf(b, sizeof b, R"({"op":"roll.set","roller":"compactor","road":%d,"from":10,"to":15})", road); int id = (int)Cmd(w.board, b)["id"].Num();
        snprintf(b, sizeof b, R"({"op":"roll.start","id":%d})", id); CHECK(!Cmd(w.board, b)["ok"].Bool(), "too short a stretch");
        snprintf(b, sizeof b, R"({"op":"roll.set","id":%d,"to":-1,"passes":1,"vibrate":true})", id); Cmd(w.board, b);
        Cmd(w.board, R"({"op":"settings.set","settings":{"vibInput":0}})"); CHECK(StateOf(w.board)["settings"]["vibInput"].Num() == -1, "never the drive input");
        Cmd(w.board, R"({"op":"settings.set","settings":{"vibInput":9}})");
        snprintf(b, sizeof b, R"({"op":"roll.start","id":%d})", id); CHECK(Cmd(w.board, b)["ok"].Bool(), "start");
        snprintf(b, sizeof b, R"({"op":"roll.set","id":%d,"road":%d,"from":20})", id, road); CHECK(!Cmd(w.board, b)["ok"].Bool(), "no new stretch while it rolls");
        bool vib = false, vibOff = false; for (int k = 0; k < 60 * 120; k++) { auto cs = w.board.Tick(w.Snap()); for (auto& c : cs) if (c.name == "compactor") { if (c.aux == 9 && c.auxV == 1) vib = true; if (c.aux == 9 && c.auxV == 0) vibOff = true; } w.Step(1.0 / 60); }
        CHECK(vib && vibOff, "vibration on while it rolls, off between (input 9 as set)");
        std::string plan = w.board.PlanJson(); Board b2; std::string err; CHECK(b2.LoadPlan(plan, &err) && b2.PlanJson() == plan, "the roll job is in the plan");
        CHECK(Cmd(w.board, R"({"op":"stopall"})")["ok"].Bool(), "stop all"); CHECK(!StateOf(w.board)["rolls"][(size_t)0]["active"].Bool(), "stops the roll job");
    }
}


// ---------------------------------------------------------------------------------------------------------------
// regrading a road with a dozer: a one-lane road with a heap, two ruts and a pothole
static double RoadBump(double x, double z) {
    double y = 0.004 * z;   // a gentle grade along it
    if (std::fabs(x) <= 1.6) {
        double r2 = (x + 0.5) * (x + 0.5) + (z + 45) * (z + 45); if (r2 < 9) y += 0.7 * (1 - r2 / 9);   // a heap, 3 m round
        if (z > -25 && z < -5 && std::fabs(std::fabs(x) - 1) < 0.5) y -= 0.12;                    // two ruts, 20 m long
        double p2 = (x - 0.5) * (x - 0.5) + (z - 20) * (z - 20); if (p2 < 2.25) y -= 0.3 * (1 - p2 / 2.25);   // a pothole
    }
    return y;
}
struct RegradeResult { bool done = false; int rounds = 0; double hi = 0, lo = 0, minClear = 1e9, near = 1e9, deepest = 0, t = 0, offMean = 0, offWorst = 0, spare = 0; int conflicts = 0, loads = 0; std::string closest, why, balance; };
// extra: more of the job's settings ("depth", "gradeGroup"); lower: how far below the road's line (0.004 z) the job is
// asked to finish, for offMean / offWorst (the finished middle of the stretch against that); sticks: grade sticks in the game;
// s0, s1: the stretch, m along the road (from z = -70)
static RegradeResult RunRegrade(bool seen, bool traffic, bool crown, double minutes, const char* extra = "", double lower = 0, std::vector<GradeStick> sticks = {}, int s0 = 10, int s1 = 130) {
    sim::World w; w.board.PlanOnOwnThread(false); w.earth = Land(260, RoadBump); w.sticks = sticks;
    auto& d = w.Add("dozer_2", {6, -72}, 0); d.steer = Obs::Steer::Tracks; d.geom = {1.5, 1.5, 0.5, 6}; d.geomKnown = d.canDrive = true; d.bladeSeen = seen;
    if (traffic) { w.Add("hauler_2", {0, -95}, 0); w.Add("walker", {4, 10}, 0); }
    w.Resurvey(); w.Step(1.0 / 60);
    int road = (int)Cmd(w.board, R"({"op":"road.set","name":"Haul road","oneLane":true,"pts":[[0,-70],[0,0],[0,70]]})")["id"].Num();
    char b[300]; snprintf(b, sizeof b, R"({"op":"regrade.set","machine":"dozer_2","road":%d,"s0":%d,"s1":%d,"crown":%s,"tol":0.08,"maxRounds":5%s})", road, s0, s1, crown ? "true" : "false", extra);
    int id = (int)Cmd(w.board, b)["id"].Num(); w.Step(1.0 / 60);
    std::vector<float> before = w.earth->y;
    Cmd(w.board, R"({"op":"lab.bladeok","name":"dozer_2"})");   // checked in the controls lab
    snprintf(b, sizeof b, R"({"op":"regrade.start","id":%d})", id); Json r = Cmd(w.board, b); CHECK(r["ok"].Bool(), "start: %s", r.Dump().c_str());
    RegradeResult res; auto* h = w.Find("hauler_2"); auto* dz = w.Find("dozer_2"); int leg = 0;
    if (h) Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":0,"z":95})");
    for (int k = 0; k < minutes * 3600; k++) {
        w.Step(1.0 / 60);
        if (h && w.board.Runs().count("hauler_2") && w.board.Runs().at("hauler_2").st == Run::Parked && (k % 600) == 0) { leg++; res.loads++; Cmd(w.board, leg % 2 ? R"({"op":"machine.goto","name":"hauler_2","x":0,"z":-95})" : R"({"op":"machine.goto","name":"hauler_2","x":0,"z":95})"); }
        if (getenv("FLEET_DBG") && k % 600 == 0) { auto& rr = w.board.Runs().at("dozer_2"); printf("      %4.0f s: dozer %.1f,%.1f h %.0f v %.2f blade %.2f carried %.2f; %s: %s; s %.1f of %.1f\n", w.t, dz->p.x, dz->p.z, dz->hf / DEG, dz->v, dz->blade, dz->carried, RunName(rr.st), rr.why.c_str(), rr.s, rr.path.Length()); }
        if (k % 6) continue;
        std::string who; double c = w.MinClearance(&who); if (c < res.minClear) { res.minClear = c; res.closest = who; }
        if (traffic && std::fabs(dz->v) > 0.2) { auto* p = w.Find("walker"); res.near = std::min(res.near, Dist(p->p, dz->p + Dir(dz->hf) * 1.5) - 2.0); }
        // both ways at once on the one-lane road (z -62 .. 62, within 3.5 m of x = 0), both moving
        if (h && std::fabs(h->v) > 0.2 && std::fabs(dz->v) > 0.2 && std::fabs(h->p.x) < 3.5 && std::fabs(dz->p.x) < 3.5 && std::fabs(h->p.z) < 62 && std::fabs(dz->p.z) < 62 && Dot(Dir(h->hf), Dir(dz->hf)) < -0.5) res.conflicts++;
        Json st = StateOf(w.board)["regrades"][(size_t)0]; if (!st["active"].Bool() && st["phase"].Str() != "off") { res.done = st["phase"].Str() == "done"; res.why = st["why"].Str(); break; }
    }
    Json st = StateOf(w.board)["regrades"][(size_t)0]; res.rounds = (int)st["round"].Num(); res.hi = st["hi"].Num(); res.lo = st["lo"].Num(); res.t = w.t; if (res.why.empty()) res.why = st["why"].Str();
    res.spare = st["spareM3"].Num(); res.balance = st["balance"].Str();
    {   // the middle of the stretch (clear of where the target eases in at its ends) against the depth asked for
        double sum = 0; int n = 0; for (int z = s0 - 70 + 15; z <= s1 - 70 - 15; z++) for (int x = -1; x <= 1; x++) { size_t i = (size_t)(z + 130) * 260 + (x + 130); double e = w.earth->y[i] - (0.004 * z - lower); sum += e; n++; res.offWorst = std::max(res.offWorst, std::fabs(e)); }
        res.offMean = sum / n;
    }
    // never deeper than needed: nowhere on the road cut more than tolerance below the target (the smoothed line, here the grade itself)
    for (int z = -58; z <= 58; z++) for (int x = -2; x <= 2; x++) { size_t i = (size_t)(z + 130) * 260 + (x + 130); double target = 0.004 * z - (crown ? 0.02 * std::fabs(x) : 0); res.deepest = std::max(res.deepest, std::min((double)before[i], target) - w.earth->y[i]); }
    printf("    %s%s%s: %s in %.0f s, %d rounds; %.0f cm high, %.0f cm low; deepest under the line %.0f cm; cut %.1f m3, dropped %.1f m3; closest %.2f m (%s)%s\n", seen ? "blade height read" : "blade height counted", traffic ? ", a hauler and a person on the road" : "", crown ? ", crowned" : "",
           res.why.c_str(), res.t, res.rounds, res.hi * 100, res.lo * 100, res.deepest * 100, w.cutM3, w.fillM3, res.minClear, res.closest.c_str(), traffic ? (", person " + std::to_string(res.near).substr(0, 4) + " m from it, " + std::to_string(res.loads) + " hauler trips, " + std::to_string(res.conflicts) + " both-way ticks").c_str() : "");
    return res;
}
static void TestRegrade() {
    printf("regrade a road: a heap, two ruts and a pothole\n");
    {   // the blade's input not set: refused, and said how to find it
        sim::World w; w.board.PlanOnOwnThread(false); w.earth = Land(200, RoadBump); auto& d = w.Add("dozer_2", {6, -72}, 0); d.steer = Obs::Steer::Tracks; d.geomKnown = d.canDrive = true; d.geom = {1.5, 1.5, 0.5, 6}; d.bladeCtl = false;
        w.Add("hauler_2", {10, -60}, 0); w.Resurvey(); w.Step(1.0 / 60);
        int road = (int)Cmd(w.board, R"({"op":"road.set","oneLane":true,"pts":[[0,-70],[0,70]]})")["id"].Num(); char b[200];
        snprintf(b, sizeof b, R"({"op":"regrade.set","machine":"dozer_2","road":%d})", road); int id = (int)Cmd(w.board, b)["id"].Num();
        snprintf(b, sizeof b, R"({"op":"regrade.start","id":%d})", id); Json r = Cmd(w.board, b);
        CHECK(!r["ok"].Bool() && r["error"].Str().find("dozer blade input") != std::string::npos, "refused without the blade input: %s", r.Dump().c_str());
        CHECK(!Cmd(w.board, R"({"op":"machine.test","name":"dozer_2","what":"bladeup"})")["ok"].Bool(), "the lab's blade test says so too");
        snprintf(b, sizeof b, R"({"op":"regrade.set","id":%d,"machine":"hauler_2"})", id); Cmd(w.board, b); snprintf(b, sizeof b, R"({"op":"regrade.start","id":%d})", id);
        CHECK(!Cmd(w.board, b)["ok"].Bool(), "a hauler cannot regrade");
        // and the lab's blade test, once it is set: the blade goes up, the log says which input moved
        w.Find("dozer_2")->bladeCtl = true; w.Step(1.0 / 60); double y0 = w.Find("dozer_2")->blade;
        Json t = Cmd(w.board, R"({"op":"machine.test","name":"dozer_2","what":"bladeup"})"); CHECK(t["ok"].Bool(), "%s", t.Dump().c_str());
        for (int i = 0; i < 60 * 5; i++) w.Step(1.0 / 60);
        std::string lg = StateOf(w.board)["log"].Dump(); CHECK(w.Find("dozer_2")->blade > y0 + 0.3 && lg.find("the right way") != std::string::npos && lg.find("+0C 0.00>1.00") != std::string::npos, "blade test: %.2f -> %.2f", y0, w.Find("dozer_2")->blade);
        snprintf(b, sizeof b, R"({"op":"regrade.set","id":%d,"machine":"dozer_2"})", id); Cmd(w.board, b); snprintf(b, sizeof b, R"({"op":"regrade.start","id":%d})", id);
        r = Cmd(w.board, b); CHECK(!r["ok"].Bool() && r["error"].Str().find("The blade works") != std::string::npos, "and refused until it is checked in the lab: %s", r.Dump().c_str());
        CHECK(Cmd(w.board, R"({"op":"lab.bladeok","name":"dozer_2"})")["ok"].Bool(), "checked");
        r = Cmd(w.board, b); CHECK(r["ok"].Bool(), "then it starts: %s", r.Dump().c_str()); snprintf(b, sizeof b, R"({"op":"regrade.stop","id":%d})", id); Cmd(w.board, b);
        // a depth to grade, and grade sticks: kept with the job; sticks of a colour there are none of: refused, and said so
        snprintf(b, sizeof b, R"({"op":"regrade.set","id":%d,"depth":0.25,"gradeGroup":5})", id); Cmd(w.board, b); snprintf(b, sizeof b, R"({"op":"regrade.start","id":%d})", id);
        r = Cmd(w.board, b); CHECK(!r["ok"].Bool() && r["error"].Str().find("no purple grade sticks") != std::string::npos, "no sticks of its colour: %s", r.Dump().c_str());
        Json j0 = StateOf(w.board)["regrades"][(size_t)0]; CHECK(j0["depth"].Num() == 0.25 && j0["gradeGroup"].Num() == 5, "depth and grade sticks in the state: %s", j0.Dump().c_str());
        std::string plan = w.board.PlanJson(), e; Board b2; CHECK(b2.LoadPlan(plan, &e) && b2.PlanJson() == plan && plan.find("\"depth\":0.25") != std::string::npos && plan.find("\"gradeGroup\":5") != std::string::npos, "a regrade job is kept in the plan, its depth and sticks too");
        // finished above grade: the road has no earth for that, and the job says so before it starts
        snprintf(b, sizeof b, R"({"op":"regrade.set","id":%d,"depth":-0.2,"gradeGroup":-1})", id); Cmd(w.board, b); snprintf(b, sizeof b, R"({"op":"regrade.start","id":%d})", id);
        r = Cmd(w.board, b); j0 = StateOf(w.board)["regrades"][(size_t)0];
        CHECK(r["ok"].Bool() && j0["shortM3"].Num() > 5 && j0["balance"].Str().find("short") != std::string::npos, "20 cm above grade: earth short, said so: %s", j0.Dump().c_str());
        snprintf(b, sizeof b, R"({"op":"regrade.stop","id":%d})", id); Cmd(w.board, b);
    }
    RegradeResult a = RunRegrade(true, false, false, 40);
    CHECK(a.done && a.rounds <= 4 && a.hi <= 0.08 && a.lo <= 0.08, "within tolerance in a few rounds: %s", a.why.c_str());
    CHECK(a.deepest < 0.08, "never cut deeper than needed: %.2f m", a.deepest);
    RegradeResult b = RunRegrade(false, false, false, 40);
    CHECK(b.done && b.rounds <= 5, "with its blade height counted from time: %s", b.why.c_str());
    CHECK(b.deepest < 0.1, "never cut deeper than needed: %.2f m", b.deepest);
    RegradeResult c = RunRegrade(true, true, false, 50);
    CHECK(c.done && c.rounds <= 5, "among traffic: %s", c.why.c_str());
    CHECK(c.deepest < 0.1, "never cut deeper than needed: %.2f m", c.deepest);
    CHECK(c.minClear > 0.3 && c.conflicts == 0, "no contact with the hauler (%.2f m, %s), never both ways on the one-lane road (%d)", c.minClear, c.closest.c_str(), c.conflicts);
    CHECK(c.loads >= 2, "the hauler got through: %d trips", c.loads);
    CHECK(c.near > 1.0, "keeps clear of the person: %.1f m", c.near);
    // a depth to grade: the target that far under grade (the road's line, or yellow grade sticks 10 cm under it, set off to its
    // sides so not all in a line), not lowered only as far as the holes need; the spoil it makes said before it starts
    auto first = [&](const char* extra, std::vector<GradeStick> sticks) {
        sim::World w; w.board.PlanOnOwnThread(false); w.earth = Land(260, RoadBump); w.sticks = sticks;
        auto& d = w.Add("dozer_2", {6, -72}, 0); d.steer = Obs::Steer::Tracks; d.geom = {1.5, 1.5, 0.5, 6}; d.geomKnown = d.canDrive = true;
        w.Resurvey(); w.Step(1.0 / 60); Cmd(w.board, R"({"op":"lab.bladeok","name":"dozer_2"})");
        char b[300]; int road = (int)Cmd(w.board, R"({"op":"road.set","oneLane":true,"pts":[[0,-70],[0,0],[0,70]]})")["id"].Num();
        snprintf(b, sizeof b, R"({"op":"regrade.set","machine":"dozer_2","road":%d,"s0":10,"s1":130%s})", road, extra); int id = (int)Cmd(w.board, b)["id"].Num();
        snprintf(b, sizeof b, R"({"op":"regrade.start","id":%d})", id); Json r = Cmd(w.board, b); CHECK(r["ok"].Bool(), "%s: %s", extra, r.Dump().c_str());
        Json st = StateOf(w.board)["regrades"][(size_t)0]; snprintf(b, sizeof b, R"({"op":"regrade.stop","id":%d})", id); Cmd(w.board, b); return st;
    };
    std::vector<GradeStick> st; for (int z = -80; z <= 80; z += 10) st.push_back({2, {z % 20 ? 7.0 : -7.0, (double)z}, 0.004 * z - 0.1});
    st.push_back({1, {0, 0}, 5.0});   // a blue one: not theirs
    Json f0 = first("", {}), f1 = first(R"(,"depth":0.3)", {}), f2 = first(R"(,"gradeGroup":2)", st), f3 = first(R"(,"gradeGroup":2,"depth":-0.1)", st);
    printf("    first look, cm high at worst: %.0f on the line (lowered %.0f cm), %.0f 30 cm under it, %.0f to the sticks, %.0f on the sticks' grade; spoil %.0f, %.0f, %.0f, %.0f m3\n", f0["firstHi"].Num() * 100, f0["lowered"].Num() * 100,
           f1["firstHi"].Num() * 100, f2["firstHi"].Num() * 100, f3["firstHi"].Num() * 100, f0["spareM3"].Num(), f1["spareM3"].Num(), f2["spareM3"].Num(), f3["spareM3"].Num());
    double area = 120 * 4.5;
    CHECK(std::fabs(f1["firstHi"].Num() - f0["firstHi"].Num() - (0.3 - f0["lowered"].Num())) < 0.03 && f1["lowered"].Num() == 0, "30 cm under the line: the target 30 cm down, not lowered for earth besides");
    CHECK(std::fabs(f1["spareM3"].Num() - 0.3 * area) < 0.15 * 0.3 * area && f1["balance"].Str().find("spoil") != std::string::npos, "and the spoil said: %s", f1["balance"].Str().c_str());
    CHECK(std::fabs(f2["firstHi"].Num() - f0["firstHi"].Num() - (0.1 - f0["lowered"].Num())) < 0.03, "to the sticks, 10 cm under the line: %.2f against %.2f", f2["firstHi"].Num(), f0["firstHi"].Num());
    CHECK(std::fabs(f3["firstHi"].Num() - f0["firstHi"].Num() + f0["lowered"].Num()) < 0.03 && std::fabs(f3["spareM3"].Num() - f0["spareM3"].Num()) < 3, "10 cm above the sticks: on the road's line again, its earth as before: %s", f3["balance"].Str().c_str());
    // and graded to a depth, on a stretch short enough for its spoil to go off the ends: the ruts' 30 m, 10 cm under the line
    RegradeResult dp = RunRegrade(true, false, false, 30, R"(,"depth":0.1)", 0.1, {}, 40, 70);
    printf("      10 cm under the line: the middle %.1f cm off on average, %.1f cm at worst; %s\n", dp.offMean * 100, dp.offWorst * 100, dp.balance.c_str());
    CHECK(dp.done && std::fabs(dp.offMean) < 0.04 && dp.offWorst < 0.1, "graded 10 cm under the line: %s, %.2f m off on average", dp.why.c_str(), dp.offMean);
}


// ---------------------------------------------------------------------------------------------------------------
// The soak: a simulated hour on a mixed site with everything going on at once. FLEET_ONLY=soak (not in the default run).
//   FLEET_SOAK_MIN    simulated minutes (60)            FLEET_SOAK_SEED  trees, people and the world's dice (1)
//   FLEET_SOAK_TOP    how many of the worst events to list (15)
//   FLEET_SOAK_THREAD 1: routes on the board's own thread, as in the game (runs then differ a little from one to the next)
//   FLEET_SOAK_LOG    1: the board's log as it goes
// (Even with one seed, runs differ on a busy computer: nav.cpp stops a back-out search after 2 s of wall-clock time.)
// The site: 800 x 600 m of surveyed, hilly ground with trees. Two jobs share a two-lane trunk staked with grade sticks:
//   Job A: Pit A (large_loader_2; hauler_2..4) - spur A (drawn, two lanes; set to one lane and back) - trunk - a 260 m
//          one-lane road (grade sticks) - Dump A
//   Job B: Pit B (large_loader_5; hauler_5..8) - a 58 m one-lane cutting through a ridge (drawn) - trunk - a two-lane drawn road - Dump B
// Also on it: the player in truck_7 (not the board's) driving a loop along the trunk and the meadow beside it; an
// excavator parked on the trunk's verge; walker_2 crossing the trunk and walker_3 crossing Dump B's road now and then;
// walker and walker_4 wandering near Dump A and spur A.
// Done to it on the way (fractions of the run): spur A one lane 0.15, two again 0.30; Dump B dragged 0.25; job B paused
// 0.40, resumed 0.47; STOP ALL 0.60, both jobs started again 0.62; a point of Dump A's road dragged 0.70.
// It reports loads per job per hour, the longest standstill of a truck, Blocked trucks and why, the closest truck-truck
// and truck-person approaches (against the README's gaps), one-lane "both ways at once" moments, and the worst events.
static std::string Clock(double t) { char b[24]; snprintf(b, sizeof b, "%02d:%02d", (int)t / 60, (int)t % 60); return b; }
static void TestSoak() {
    const double MIN = getenv("FLEET_SOAK_MIN") ? atof(getenv("FLEET_SOAK_MIN")) : 60, D = MIN * 60;
    const unsigned seed = getenv("FLEET_SOAK_SEED") ? (unsigned)atoi(getenv("FLEET_SOAK_SEED")) : 1;
    const size_t TOP = getenv("FLEET_SOAK_TOP") ? (size_t)atoi(getenv("FLEET_SOAK_TOP")) : 15;
    const bool thread = getenv("FLEET_SOAK_THREAD") && atoi(getenv("FLEET_SOAK_THREAD"));
    printf("soak: a mixed site, %.0f simulated minutes, seed %u%s\n", MIN, seed, thread ? ", routes on their own thread" : "");
    // the gaps the README promises: 12 m from a person ahead, nothing moves with someone within 4 m, 8 m to whatever is ahead
    // (ahead: measured from the front axle to someone who has been in its way for 3 s. Under 12 m is listed; under 8 m fails,
    // as in the other tests: braking from speed and a walking person's own steps take up to 4 m of the 12)
    const double PERSON_AHEAD = 12, AHEAD_FAIL = 8, PERSON_NEAR = 4;
    std::mt19937 rnd(seed); auto U = [&](double a, double b) { return std::uniform_real_distribution<double>(a, b)(rnd); };

    // ---- the roads (plan view, m)
    auto trunkZ = [](double x) { return 5 * std::sin(x / 70); };
    std::vector<V2> trunk; for (int i = 0; i <= 14; i++) { double x = 200 - 25 * i; trunk.push_back({x, trunkZ(x)}); }
    std::vector<V2> lane; for (double t = 0; t <= 240.1; t += 20) lane.push_back({-150 - t, trunkZ(-150) - 0.42 * t - 10 * std::sin(t / 40)});
    V2 E = trunk.front(), W = trunk.back(), L = lane.back();
    std::vector<V2> spurA{E, {240, 50}, {258, 105}}, spurB{E, {215, -40}}, cut{{215, -40}, {222, -68}, {230, -95}}, spurB2{{230, -95}, {245, -122}};
    std::vector<V2> roadA{L, L + V2{-12, -30}, L + V2{-15, -50}}, roadB{W, {-200, 50}, {-260, 110}};
    V2 digA{262, 150}, digB{250, -168}, dumpA = L + V2{-16, -64}, dumpB{-272, 124};
    double dumpAH = HeadingOf(dumpA - roadA.back()), dumpBH = HeadingOf(dumpB - roadB.back());
    std::vector<V2> yard; for (int i = 0; i < 7; i++) yard.push_back({100.0 + 16 * i, 30});
    // the player's loop: east along the trunk on its right (north) side, off over the meadow and back
    std::vector<V2> loop; for (double x = -110; x <= 60; x += 10) loop.push_back({x, trunkZ(x) + 2.4});
    for (V2 p : std::vector<V2>{{78, 22}, {70, 55}, {0, 70}, {-80, 65}, {-115, 42}, {-120, 15}}) loop.push_back(p);
    struct Walk { std::string name; std::vector<V2> route; V2 home; double reach = 0; size_t i = 0; };
    std::vector<Walk> walks{{"walker_2", {{-30, -35}, {-30, 40}}, {}, 0}, {"walker_3", {{-255, 55}, {-205, 105}}, {}, 0},
                            {"walker", {}, {-385, -150}, 35}, {"walker_4", {}, {215, 65}, 40}};
    V2 parked{40, trunkZ(40) - 7};   // the excavator on the trunk's south verge, 7 m off its line
    auto distTo = [](const std::vector<V2>& pl, V2 p) { double b = 1e9; for (size_t i = 0; i + 1 < pl.size(); i++) b = std::min(b, Dist(p, pl[i] + (pl[i + 1] - pl[i]) * SegT(pl[i], pl[i + 1], p))); return b; };
    std::vector<const std::vector<V2>*> allRoads{&trunk, &lane, &spurA, &spurB, &cut, &spurB2, &roadA, &roadB, &loop};

    // ---- the ground: rolling hills (up to about 10%), level at the pits, dumps and yard; a ridge the cutting goes through
    std::vector<V2> level{digA, digB, dumpA, dumpB, yard[0], yard[3], yard[6]};
    auto g = std::make_shared<NavGrid>(); g->w = 800; g->h = 600; g->step = 1; g->x0 = -450; g->z0 = -300;
    for (int k = 0; k < g->h; k++) for (int i = 0; i < g->w; i++) {
        double X = g->x0 + i, Z = g->z0 + k, mask = 1; for (V2 p : level) mask = std::min(mask, Cl((Dist({X, Z}, p) - 25) / 30, 0, 1));
        double hill = 3.5 * std::sin(X / 85 + 1) * std::cos(Z / 65) + 1.5 * std::sin((X - Z) / 45);
        double ridge = 7 * std::exp(-std::pow((Z + 68) / 12, 2)) * Cl((X - 120) / 20, 0, 1);
        if (ridge > 0.05) { double d = std::min(distTo(spurB, {X, Z}), std::min(distTo(cut, {X, Z}), distTo(spurB2, {X, Z}))); ridge *= Cl((d - 4.5) / 4, 0, 1); }
        g->y.push_back((float)(hill * mask + ridge)); g->water.push_back(0);
    }
    // trees in clumps, kept off the roads, the loop, the places and the walkers' ways
    for (int c = 0; c < 30; c++) {
        V2 at{U(-430, 330), U(-280, 280)};
        for (int t = 0; t < 10; t++) {
            V2 p = at + V2{U(-14, 14), U(-14, 14)}; bool ok = g->x0 + 3 < p.x && p.x < g->x0 + g->w - 3 && g->z0 + 3 < p.z && p.z < g->z0 + g->h - 3;
            for (auto* r : allRoads) ok = ok && distTo(*r, p) > 12;
            for (V2 q : level) ok = ok && Dist(p, q) > 35;
            for (auto& wk : walks) { ok = ok && (wk.route.empty() ? Dist(p, wk.home) > wk.reach + 5 : distTo(wk.route, p) > 6); }
            if (ok && Dist(p, parked) > 15) g->trees.push_back(p);
        }
    }

    // ---- the world
    sim::World w; w.rng.seed(seed); w.board.PlanOnOwnThread(thread); w.hills = MakeCostGrid(*g);
    static sim::World* soakW; soakW = &w; if (getenv("FLEET_SOAK_LOG")) w.board.SetLog([](const char* s) { printf("      [%s] %s\n", Clock(soakW->t).c_str(), s); });
    w.Add("large_loader_2", digA - Dir(0) * 8, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_2"});
    w.Add("large_loader_5", digB - Dir(PI) * 8, 180); w.loaders.push_back(sim::FakeLoader{"large_loader_5"});
    std::vector<std::string> trucksA{"hauler_2", "hauler_3", "hauler_4"}, trucksB{"hauler_5", "hauler_6", "hauler_7", "hauler_8"};
    std::map<std::string, char> jobOf; for (auto& n : trucksA) jobOf[n] = 'A'; for (auto& n : trucksB) jobOf[n] = 'B';
    { int i = 0; for (auto& kv : jobOf) w.Add(kv.first, yard[i++], 90); }
    { auto& p = w.Add("truck_7", loop[0], 90); p.steer = Obs::Steer::Wheels; p.geomKnown = true; p.geom = GeometryOf(Kind::Truck); w.seated = "truck_7"; }
    w.Add("excavator_3", parked, 90).in.park = 1;
    for (auto& wk : walks) w.Add(wk.name, wk.route.empty() ? wk.home : wk.route[0], 0);
    NavData nd; nd.grid = g; nd.roads = {{"trunk", "Trunk", trunk}, {"lane", "Long lane", lane}}; w.board.SetNav(nd);
    for (int i = 0; i < 200 && !w.board.Ground(); i++) { w.Step(1.0 / 60); if (thread) std::this_thread::sleep_for(std::chrono::milliseconds(10)); }
    CHECK(w.board.Ground() != nullptr, "the ground is known");

    // ---- the plan, as the page would set it up
    auto cmd = [&](const std::string& j) { Json c; Json::Parse(j, c); Json r = w.board.Command(c); CHECK(r["ok"].Bool(), "%s: %s", j.c_str(), r.Dump().c_str()); return r; };
    auto N = [](double v) { char b[40]; snprintf(b, sizeof b, "%.2f", v); return std::string(b); };
    auto ptsJ = [&](const std::vector<V2>& pl) { std::string s = "["; for (size_t i = 0; i < pl.size(); i++) s += (i ? ",[" : "[") + N(pl[i].x) + "," + N(pl[i].z) + "]"; return s + "]"; };
    auto road = [&](const char* name, const std::vector<V2>& pl, bool one) { return (int)cmd(std::string("{\"op\":\"road.set\",\"name\":\"") + name + "\",\"oneLane\":" + (one ? "true" : "false") + ",\"pts\":" + ptsJ(pl) + "}")["id"].Num(); };
    int idTrunk = 0, idLane = 0; { Json s = StateOf(w.board); for (size_t i = 0; i < s["roads"].Size(); i++) { const Json& r = s["roads"][i]; if (r["name"].Str() == "Trunk") idTrunk = (int)r["id"].Num(); if (r["name"].Str() == "Long lane") idLane = (int)r["id"].Num(); } }
    CHECK(idTrunk < 0 && idLane < 0, "the staked roads are listed (%d, %d)", idTrunk, idLane);
    cmd("{\"op\":\"road.set\",\"id\":" + N(idTrunk) + ",\"oneLane\":false}"); cmd("{\"op\":\"road.set\",\"id\":" + N(idLane) + ",\"oneLane\":true}");
    int idSpurA = road("Spur A", spurA, false); road("Spur B", spurB, false); road("The cutting", cut, true); road("Pit B road", spurB2, false);
    int idRoadA = road("Dump A road", roadA, false); road("Dump B road", roadB, false);
    auto makeJob = [&](const char* loader, V2 dig, double digDeg, V2 dump, double dumpH, const char* name, const std::vector<std::string>& trucks) {
        int job = (int)cmd("{\"op\":\"dig.here\",\"loader\":\"" + std::string(loader) + "\",\"x\":" + N(dig.x) + ",\"z\":" + N(dig.z) + ",\"h\":" + N(digDeg) + "}")["job"].Num();
        int d = (int)cmd("{\"op\":\"place.set\",\"kind\":\"dump\",\"x\":" + N(dump.x) + ",\"z\":" + N(dump.z) + ",\"h\":" + N(dumpH / DEG) + "}")["id"].Num();
        std::string t; for (auto& n : trucks) t += (t.empty() ? "\"" : ",\"") + n + "\"";
        cmd("{\"op\":\"job.set\",\"id\":" + N(job) + ",\"name\":\"" + name + "\",\"dump\":" + N(d) + ",\"buckets\":2,\"trucks\":[" + t + "]}");
        cmd("{\"op\":\"job.start\",\"id\":" + N(job) + "}");
        return std::make_pair(job, d);
    };
    // TODO(dig site): once a dig site (an area the loader works through) is in, give Job A one instead of dig.here's single
    //   point, e.g. {"op":"dig.area",...} over the pit, and count its loads the same way (jobOf / loads below need no change).
    int jobA = makeJob("large_loader_2", digA, 0, dumpA, dumpAH, "Pit A to Dump A", trucksA).first;
    // TODO(fill site): once fill sites (an area trucks spread their loads over) are in, make Job B's dump one and check
    //   where the loads went: spread over the area, none on the roads (dumpB below is then the area's middle).
    auto jb = makeJob("large_loader_5", digB, 180, dumpB, dumpBH, "Pit B to Dump B", trucksB); int jobB = jb.first, dumpBId = jb.second;

    // ---- what is done to it on the way. Lanes: the one-lane roads as they are now, for the "both ways at once" count
    std::map<std::string, std::vector<V2>> oneLane{{"long lane", lane}, {"cutting", cut}}; double laneChanged = -1e9;
    bool stopped = false, pausedB = false; std::map<std::string, V2> stopAt; double stopMoved = 0; std::string stopMover;
    struct Act { double at; std::string what; std::function<void()> f; bool done = false; };
    std::vector<Act> acts{
        {0.15, "spur A set to one lane", [&] { cmd("{\"op\":\"road.set\",\"id\":" + N(idSpurA) + ",\"oneLane\":true}"); oneLane["spur A"] = spurA; laneChanged = w.t; }},
        {0.25, "Dump B dragged 6 m and turned 10 deg", [&] { V2 p = dumpB + Left(dumpBH) * 6; cmd("{\"op\":\"place.set\",\"id\":" + N(dumpBId) + ",\"x\":" + N(p.x) + ",\"z\":" + N(p.z) + ",\"h\":" + N(dumpBH / DEG + 10) + "}"); }},
        {0.30, "spur A two lanes again", [&] { cmd("{\"op\":\"road.set\",\"id\":" + N(idSpurA) + ",\"oneLane\":false}"); oneLane.erase("spur A"); laneChanged = w.t; }},
        {0.40, "job B paused", [&] { cmd("{\"op\":\"job.pause\",\"id\":" + N(jobB) + "}"); pausedB = true; }},
        {0.47, "job B resumed", [&] { cmd("{\"op\":\"job.resume\",\"id\":" + N(jobB) + "}"); pausedB = false; }},
        {0.60, "STOP ALL", [&] { cmd(R"({"op":"stopall"})"); stopped = true; stopAt.clear(); }},
        {0.62, "both jobs started again", [&] { cmd("{\"op\":\"job.start\",\"id\":" + N(jobA) + "}"); cmd("{\"op\":\"job.start\",\"id\":" + N(jobB) + "}"); stopped = false; }},
        {0.70, "a point of Dump A's road dragged 4 m", [&] { auto r = roadA; r[1] = r[1] + V2{4, 0}; cmd("{\"op\":\"road.set\",\"id\":" + N(idRoadA) + ",\"pts\":" + ptsJ(r) + "}"); }},
        // TODO(multiplayer): a second named user (a manager) changing the plan here, and a guest's board that must drive nothing.
    };

    // ---- the record
    struct Ev { double t, score; std::string text; }; std::vector<Ev> evs;
    struct Ep { bool on = false; double t0 = 0, last = 0, worst = 1e9, worstT = 0; std::string what; };   // something that lasts a while: its worst moment
    std::map<std::string, Ep> eps;
    // open/extend an episode (`v`: its value now, the lower the worse); it is written up once it has not held for `gap` s
    auto mark = [&](const std::string& key, double v, const std::string& what) { Ep& e = eps[key]; if (!e.on) { e = Ep(); e.on = true; e.t0 = w.t; } e.last = w.t; if (v < e.worst) { e.worst = v; e.worstT = w.t; e.what = what; } };
    std::function<void(const std::string&, const Ep&)> close;
    auto sweep = [&](bool all) { for (auto& kv : eps) if (kv.second.on && (all || w.t - kv.second.last > 3)) { kv.second.on = false; close(kv.first, kv.second); } };
    int laneBoth = 0, laneBothGrace = 0, personAhead = 0, personNear = 0, blocked = 0; double laneSeconds = 0;
    close = [&](const std::string& key, const Ep& e) {
        std::string k = key.substr(0, key.find(':')); char b[400];
        if (k == "lane") { bool grace = e.t0 - laneChanged < 60; (grace ? laneBothGrace : laneBoth)++; snprintf(b, sizeof b, "both ways at once on the %s for %.1f s%s: %s", key.substr(5).c_str(), e.last - e.t0 + 0.1, grace ? " (within a minute of its lanes changing)" : "", e.what.c_str()); evs.push_back({e.t0, grace ? 60.0 : 100.0, b}); }
        else if (k == "ahead") { bool bad = e.worst < AHEAD_FAIL; personAhead += bad; snprintf(b, sizeof b, "%s a person in its way: %s, %.1f m", bad ? "drove on at" : "came nearer than 12 m to", e.what.c_str(), e.worst); evs.push_back({e.worstT, (bad ? 80 : 20) + (PERSON_AHEAD - e.worst), b}); }
        else if (k == "near") { if (e.last - e.t0 >= 1.5 || e.worst < 1) { personNear++; snprintf(b, sizeof b, "kept moving %.1f s with a person within %.0f m: %s, %.1f m", e.last - e.t0 + 0.1, PERSON_NEAR, e.what.c_str(), e.worst); evs.push_back({e.t0, 75 + (PERSON_NEAR - e.worst), b}); } }
        else if (k == "close") { snprintf(b, sizeof b, "close: %s, %.2f m", e.what.c_str(), e.worst); evs.push_back({e.worstT, 40 + 40 * (1 - e.worst), b}); }
    };
    std::map<std::string, int> lastLoads; std::map<char, int> loads; std::map<std::string, int> loadsOf;
    std::map<std::string, double> still, inAhead; std::map<std::string, std::string> stillWhy; std::map<std::string, Run> lastSt;
    bool jamSaid = false; double worstStill = 0, worstStillT = 0, quiet = 0, worstQuiet = 0, worstQuietT = 0; std::string worstStillWho;
    double tt = 1e9, to = 1e9, tp = 1e9, ahead = 1e9; std::string ttWho, toWho, tpWho, aheadWho;
    auto discs = [](const sim::SimM& x, std::vector<std::pair<V2, double>>& out) {
        out.clear(); if (x.kind == Kind::Person) { out.push_back({x.p, 0.4}); return; }
        Geometry G = x.G();
        if (x.kind == Kind::Hauler || x.kind == Kind::Loader) { V2 hinge = x.p - Dir(x.hf) * G.lf; for (double k = -0.8; k <= G.lf + 0.01; k += 1.0) out.push_back({x.p - Dir(x.hf) * k, 1.35}); for (double k = 0.8; k <= G.lr + 2.6; k += 1.0) out.push_back({hinge - Dir(x.HR()) * k, 1.35}); }
        else if (x.kind == Kind::Truck) for (double k = -1.0; k <= G.len - 2; k += 1.0) out.push_back({x.p - Dir(x.hf) * k, 1.25});
        else for (double k = -2.5; k <= 2.51; k += 1.0) out.push_back({x.p - Dir(x.hf) * k, 1.6});
    };
    auto clear = [](const std::vector<std::pair<V2, double>>& a, const std::vector<std::pair<V2, double>>& b) { double c = 1e9; for (auto& p : a) for (auto& q : b) c = std::min(c, Dist(p.first, q.first) - p.second - q.second); return c; };
    std::vector<std::vector<std::pair<V2, double>>> ds;

    // ---- the player (truck_7): pure pursuit round its loop; stops for people near it or in front, and for machines in
    // its way (after 20 s of waiting only for what is right in front, as a player would squeeze by)
    size_t li = 1; double playerWait = 0;
    auto player = [&] {
        sim::SimM* x = w.Find("truck_7"); Geometry G = x->G(); V2 rear = x->p - Dir(x->hf) * G.lf;
        for (int n = 0; n < (int)loop.size() && Dist(rear, loop[li]) < 9; n++) li = (li + 1) % loop.size();
        V2 tg = loop[li]; double a = Wrap(HeadingOf(tg - rear) - x->hf), Ld = std::max(4.0, Dist(rear, tg));
        x->in.steer = Cl(-std::atan(2 * G.lf * std::sin(a) / Ld) / G.gmax, -1, 1);
        bool hold = false;
        for (auto& o : w.m) if (&o != x) {
            V2 d = o.p - x->p; double along = Dot(d, Dir(x->hf)), lat = std::fabs(Dot(d, Left(x->hf)));
            if (o.kind == Kind::Person) hold |= Len(d) < 7 || (along > 0 && along < 18 && lat < 4);
            else if (o.kind != Kind::Loader) hold |= along > -2 && along < (playerWait > 20 ? 9 : 16) && lat < 3.4;
        }
        double vt = std::fabs(a) > 0.35 ? 2.5 : 5.5; playerWait = hold ? playerWait + 1.0 / 60 : 0;
        if (hold) { x->in.drive = 0; x->in.brake = 1; } else { x->in.drive = Cl(0.6 * (vt - x->v) + 0.15, 0, 1); x->in.brake = x->v > vt + 0.8 ? 0.5 : 0; }
        x->in.park = 0;
    };

    // ---- run
    const int ticks = (int)(D * 60);
    std::map<std::string, std::set<std::string>> inCorr;   // truck -> people in its way now (for how long: inAhead)
    for (int k = 0; k < ticks; k++) {
        for (auto& a : acts) if (!a.done && w.t >= a.at * D) { a.done = true; printf("    %s %s\n", Clock(w.t).c_str(), a.what.c_str()); evs.push_back({w.t, 0, "(scripted) " + a.what}); a.f(); }
        for (auto& wk : walks) {
            sim::SimM* p = w.Find(wk.name);
            if (wk.route.empty()) { if (Dist(p->p, wk.home) > wk.reach && Dist(p->walkTo, wk.home) > 1) p->walkTo = wk.home; continue; }
            if (Dist(p->p, wk.route[wk.i]) < 0.5) { wk.i = (wk.i + 1) % wk.route.size(); p->pause = U(40, 150); }
            p->walkTo = wk.route[wk.i];
        }
        player();
        w.Step(1.0 / 60);
        if (thread && k % 30 == 0) for (auto& kv : w.board.Runs()) if (kv.second.planning) { std::this_thread::sleep_for(std::chrono::milliseconds(2)); break; }
        // loads, Blocked
        for (auto& kv : w.board.Runs()) {
            const TruckRun& r = kv.second; int& l = lastLoads[kv.first];
            if (r.loads > l) { loads[jobOf[kv.first]] += r.loads - l; loadsOf[kv.first] += r.loads - l; }
            l = r.loads;
            if (r.st == Run::Blocked && lastSt[kv.first] != Run::Blocked) { blocked++; V2 p = w.Find(kv.first)->p; evs.push_back({w.t, 90, kv.first + " Blocked at " + N(p.x) + "," + N(p.z) + ": " + r.why}); printf("    %s %s Blocked: %s\n", Clock(w.t).c_str(), kv.first.c_str(), r.why.c_str()); }
            lastSt[kv.first] = r.st;
        }
        if (k % 6) continue;
        const double dt = 0.1;
        // STOP ALL: nothing moves once it has had 8 s to brake
        if (stopped && w.t > 0.60 * D + 8) for (auto& x : w.m) if (x.kind == Kind::Hauler) { if (!stopAt.count(x.name)) stopAt[x.name] = x.p; double m = Dist(stopAt[x.name], x.p); if (m > stopMoved) stopMoved = m, stopMover = x.name; }
        // standstills: a truck on its way (not loading, tipping, parked, paused or stopped) and not moving
        bool anyMoving = false, anyWorking = false;
        for (auto& x : w.m) if (x.kind == Kind::Hauler) {
            auto it = w.board.Runs().find(x.name); if (it == w.board.Runs().end()) continue; const TruckRun& r = it->second;
            bool onWay = (r.st == Run::ToLoad || r.st == Run::ToDump || r.st == Run::ToPark || r.st == Run::Blocked) && r.why != "paused";
            if (std::fabs(x.v) > 0.1 || r.st == Run::Loading || r.st == Run::Tipping || r.st == Run::Lowering) anyMoving = true;
            if (onWay || r.st == Run::Loading || r.st == Run::Tipping || r.st == Run::Lowering) anyWorking = true;
            double& s = still[x.name];
            if (onWay && std::fabs(x.v) < 0.1) { s += dt; stillWhy[x.name] = std::string(RunName(r.st)) + ": " + r.why + (r.waitingFor.empty() ? "" : " | waiting for " + r.waitingFor) + (r.blockedBy.empty() ? "" : " | by " + r.blockedBy) + " at " + N(x.p.x) + "," + N(x.p.z); }
            else if (s > 0) {
                if (s > worstStill) worstStill = s, worstStillT = w.t - s, worstStillWho = x.name + " (" + stillWhy[x.name] + ")";
                if (s > 45) evs.push_back({w.t - s, 30 + s / 6, x.name + " stood " + N(s) + " s: " + stillWhy[x.name]});
                s = 0;
            }
        }
        quiet = anyWorking && !anyMoving ? quiet + dt : 0; if (quiet > worstQuiet) worstQuiet = quiet, worstQuietT = w.t - quiet;
        if (!quiet) jamSaid = false;
        if (quiet >= 120 && !jamSaid) {   // a jam: how every truck stands, once per jam
            jamSaid = true;
            printf("    %s JAM: every working truck still for 120 s\n", Clock(w.t).c_str());
            for (auto& kv : w.board.Runs()) { auto* x = w.Find(kv.first); const TruckRun& r = kv.second; printf("      %s: %s, %s | %s; at %.0f,%.0f h %.0f, s %.0f of %.0f, by '%s', has its place's turn %d\n", kv.first.c_str(), RunName(r.st), r.why.c_str(), r.waitingFor.c_str(), x->p.x, x->p.z, x->hf / DEG, r.s, r.path.Length(), r.blockedBy.c_str(), r.holdsGoal); }
            evs.push_back({w.t - quiet, 95, "JAM: every working truck still (the run's lines at " + Clock(w.t) + " show each)"});
        }
        // closest approaches
        ds.resize(w.m.size()); for (size_t i = 0; i < w.m.size(); i++) discs(w.m[i], ds[i]);
        for (size_t i = 0; i < w.m.size(); i++) {
            const sim::SimM& h = w.m[i]; if (h.kind != Kind::Hauler) continue;
            for (size_t j = 0; j < w.m.size(); j++) {
                const sim::SimM& o = w.m[j]; if (j == i || o.kind == Kind::Loader) continue;
                if (Dist(h.p, o.p) > 40) { if (o.kind == Kind::Person) inAhead[h.name + "/" + o.name] = 0; continue; }
                if (o.kind == Kind::Hauler && j < i) continue;
                double c = clear(ds[i], ds[j]); std::string who = h.name + " / " + o.name;
                auto at = [&] { auto it = w.board.Runs().find(h.name); return who + " (" + h.name + " " + (it == w.board.Runs().end() ? "-" : RunName(it->second.st)) + " at " + N(h.v) + " m/s, " + N(h.p.x) + "," + N(h.p.z) + "; " + o.name + (o.kind == Kind::Person ? (o.pause > 0 ? " standing" : " walking") : std::fabs(o.v) > 0.2 ? " moving" : " standing") + " at " + N(o.p.x) + "," + N(o.p.z) + ")"; };
                if (o.kind == Kind::Hauler) { if (c < tt) tt = c, ttWho = who + " at " + Clock(w.t); if (c < 1) mark("close:" + who, c, at()); continue; }
                if (o.kind != Kind::Person) { if (std::fabs(h.v) > 0.2) { if (c < to) to = c, toWho = who + " at " + Clock(w.t); if (c < 1) mark("close:" + who, c, at()); } continue; }
                // a person: the body gap while it moves, and the gap ahead of it to someone who has been in its way 3 s or more
                if (std::fabs(h.v) > 0.3) { if (c < tp) tp = c, tpWho = who + " at " + Clock(w.t); if (c < PERSON_NEAR) mark("near:" + who, c, at()); }
                bool rev = h.v < -0.05; V2 nose = rev ? h.p - Dir(h.hf) * h.G().lf - Dir(h.HR()) * h.G().lr : h.p;   // the front axle, or backing: the rear one
                V2 fw = rev ? Dir(h.HR()) * -1 : Dir(h.hf), d = o.p - nose; double along = Dot(d, fw), lat = std::fabs(Dot(d, Left(HeadingOf(fw))));
                std::string key = h.name + "/" + o.name;
                if (along > 0 && along < 40 && lat < 3.5) inAhead[key] += dt; else inAhead[key] = 0;
                if (inAhead[key] >= 3 && std::fabs(h.v) > 0.5) { if (along < ahead) ahead = along, aheadWho = who + " at " + Clock(w.t); if (along < PERSON_AHEAD) mark("ahead:" + who, along, at()); }
            }
        }
        // one lane, both ways at once: trucks moving on it (8 m in from its ends) facing both ways
        for (auto& kv : oneLane) {
            const std::vector<V2>& pl = kv.second; int fwd = 0, back = 0; std::string who;
            for (auto& x : w.m) if (x.kind == Kind::Hauler && std::fabs(x.v) > 0.2) for (size_t s = 0; s + 1 < pl.size(); s++) {
                V2 a = pl[s], b = pl[s + 1]; V2 q = a + (b - a) * SegT(a, b, x.p);
                if (Dist(x.p, q) > 3.5 || Dist(x.p, pl.front()) < 8 || Dist(x.p, pl.back()) < 8) continue;
                (Dot(Dir(x.hf), b - a) * (x.v > 0 ? 1 : -1) > 0 ? fwd : back)++; who += x.name + " "; break;
            }
            if (fwd && back) { laneSeconds += dt; mark("lane:" + kv.first, 0, who); }
        }
        sweep(false);
    }
    for (auto& kv : still) if (kv.second > worstStill) worstStill = kv.second, worstStillT = w.t - kv.second, worstStillWho = kv.first + " (" + stillWhy[kv.first] + ", still standing at the end)";
    sweep(true);

    // ---- the report
    double hours = D / 3600; int least = 99; std::string leastWho;
    for (auto& kv : jobOf) if (loadsOf[kv.first] < least) least = loadsOf[kv.first], leastWho = kv.first;
    printf("    loads: job A (3 trucks, long one-lane road) %d = %.1f an hour; job B (4 trucks, cutting) %d = %.1f an hour; the least by one truck %d (%s)\n", loads['A'], loads['A'] / hours, loads['B'], loads['B'] / hours, least, leastWho.c_str());
    printf("    per truck:"); for (auto& kv : jobOf) printf(" %s %d", kv.first.c_str(), loadsOf[kv.first]); printf("\n");
    printf("    longest standstill of a truck on its way: %.0f s from %s, %s\n", worstStill, Clock(worstStillT).c_str(), worstStillWho.c_str());
    printf("    longest time every working truck stood still at once: %.0f s from %s\n", worstQuiet, Clock(worstQuietT).c_str());
    printf("    Blocked: %d\n", blocked);
    printf("    closest truck-truck %.2f m (%s); moving truck to another machine %.2f m (%s)\n", tt, ttWho.c_str(), to, toWho.c_str());
    printf("    closest moving truck to a person %.2f m (%s; within %.0f m for 1.5 s or more, or 1 m at all: %d times)\n", tp, tpWho.c_str(), PERSON_NEAR, personNear);
    printf("    nearest a moving truck came to a person in its way for 3 s or more: %.1f m (%s; under %.0f m: %d times)\n", ahead, aheadWho.c_str(), AHEAD_FAIL, personAhead);
    printf("    one lane both ways at once: %d times (%.1f s), and %d more within a minute of a road's lanes changing\n", laneBoth, laneSeconds, laneBothGrace);
    printf("    STOP ALL: a truck moved %.2f m while stopped%s%s\n", stopMoved, stopMover.empty() ? "" : ": ", stopMover.c_str());
    std::vector<Ev> worst; for (auto& e : evs) if (e.score > 0) worst.push_back(e);
    std::stable_sort(worst.begin(), worst.end(), [](const Ev& a, const Ev& b) { return a.score > b.score; });
    printf("    the worst events (%zu in all):\n", worst.size()); for (size_t i = 0; i < worst.size() && i < TOP; i++) printf("      %s  %s\n", Clock(worst[i].t).c_str(), worst[i].text.c_str());
    // the checks: the README's promises, and that the work gets done
    if (MIN >= 30) CHECK(least >= 2, "every truck hauls: %s did %d", leastWho.c_str(), least);
    CHECK(blocked == 0, "no truck Blocked (%d)", blocked);
    CHECK(tt > 0.3 && to > 0.3, "trucks touch nothing: %.2f m (%s), %.2f m (%s)", tt, ttWho.c_str(), to, toWho.c_str());
    CHECK(personAhead == 0 && personNear == 0, "the gaps to people: %d times under %.0f m ahead, %d moving within %.0f m", personAhead, AHEAD_FAIL, personNear, PERSON_NEAR);
    CHECK(laneBoth == 0, "one lane, one way at a time: %d", laneBoth);
    CHECK(stopMoved < 0.5, "STOP ALL holds: %s moved %.2f m", stopMover.c_str(), stopMoved);
    CHECK(worstQuiet < 120, "no jam: all still %.0f s", worstQuiet);
    (void)pausedB;
}

// ---------------------------------------------------------------------------------------------------------------
// tipping, closed loop (TipStep): the pose is checked before the body goes up, the load is followed out, a load that sticks gets
// two more raises at most and is then flagged (and never sent to tip again), weight or no weight
struct TipSite { int job = 0, dump = 0; V2 mark{0, 120}; };
static TipSite TipJob(sim::World& w, bool feeder) {
    w.Add("hauler_2", {0, 0}, 0);
    if (feeder) w.Add("feeder", {5.5, 120 - 5.68 - 3}, 0);   // behind the dump spot, a little to the side (out of the way there)
    TipSite s; int load = (int)Cmd(w.board, R"({"op":"place.set","kind":"load","x":0,"z":40,"h":0})")["id"].Num();
    s.dump = (int)Cmd(w.board, R"({"op":"place.set","kind":"dump","x":0,"z":120,"h":0})")["id"].Num();
    char b[200]; snprintf(b, sizeof b, R"({"op":"job.set","load":%d,"dump":%d,"addTruck":"hauler_2"})", load, s.dump); s.job = (int)Cmd(w.board, b)["id"].Num();
    snprintf(b, sizeof b, R"({"op":"job.start","id":%d})", s.job); Cmd(w.board, b); return s;
}
static Run StateOfTruck(sim::World& w) { return w.board.Runs().at("hauler_2").st; }
static bool StepUntil(sim::World& w, double seconds, std::function<bool()> done, std::function<void()> each = nullptr) {
    for (int k = 0; k < seconds * 60; k++) { w.Step(1.0 / 60); if (each) each(); if (done()) return true; }
    return false;
}
// a hand-loaded round to the dump: `atTip` once, the tick it gets there; returns the front's distance off the mark (along its heading) when the body starts up
struct TipRound { bool tipped = false; double eUp = 99, maxAhead = 0, secs = 0, bedMoving = 0; int raises = 0; };   // secs: from stopping at the tip to driving off
static TipRound TipOnce(sim::World& w, double kg, std::function<void(sim::SimM&)> atTip = nullptr, V2 mark = {0, 120}) {
    TipRound out; auto* x = w.Find("hauler_2");
    if (!StepUntil(w, 120, [&] { return StateOfTruck(w) == Run::Loading; })) return out;
    x->kg = kg; for (int k = 0; k < 60; k++) w.Step(1.0 / 60);
    Cmd(w.board, R"({"op":"truck.send","name":"hauler_2"})");
    if (!StepUntil(w, 120, [&] { return StateOfTruck(w) == Run::Tipping; })) return out;
    if (atTip) atTip(*x);
    bool wasUp = false; V2 p0 = x->p; bool rose = false; const double t0 = w.t;
    out.tipped = StepUntil(w, 240, [&] { return StateOfTruck(w) == Run::ToLoad; }, [&] { out.secs = w.t - t0; if (StateOfTruck(w) != Run::Tipping && StateOfTruck(w) != Run::Lowering && std::fabs(x->v) > 0.05) out.bedMoving = std::max(out.bedMoving, x->bed);   // (it shakes, and lowers rolling forward, with the body up: that is the tip, not driving off)
        if (x->bed > 3 && !rose) { rose = true; out.eUp = Dot(x->p - mark, Dir(x->hf)); p0 = x->p; }
        if (rose) out.maxAhead = std::max(out.maxAhead, Dist(x->p, p0));
        bool up = x->bed > 30; if (up && !wasUp) out.raises++; wasUp = up;
    });
    for (int k = 0; k < 8 * 60; k++) { w.Step(1.0 / 60); if (std::fabs(x->v) > 0.05) out.bedMoving = std::max(out.bedMoving, x->bed); }   // driving off: the body the rest of the way down
    return out;
}
// buckets per truck: the job's number for every truck, whatever the size of its body, and a change takes at once (live 18 Dec:
// set to 2, a big mod truck was still loaded with 3)
static void TestBucketsAsSet() {
    printf("buckets per truck: as set, for a big truck too\n");
    sim::World w; w.Add("large_loader_2", {0, 0}, 0); w.Add("hauler_2", {10, 10}, 0); w.Find("hauler_2")->bodySize = 1.6;
    Json r = Cmd(w.board, R"({"op":"dig.here","loader":"large_loader_2","x":0,"z":30,"h":0})"); int job = (int)r["job"].Num();
    int dump = (int)Cmd(w.board, R"({"op":"place.set","kind":"dump","x":0,"z":-150,"h":0})")["id"].Num();
    char b[200]; snprintf(b, sizeof b, R"({"op":"job.set","id":%d,"dump":%d,"addTruck":"hauler_2","buckets":2})", job, dump); Cmd(w.board, b);
    for (int k = 0; k < 30; k++) w.Step(1.0 / 60);
    snprintf(b, sizeof b, R"({"op":"job.start","id":%d})", job); Cmd(w.board, b); for (int k = 0; k < 30; k++) w.Step(1.0 / 60);
    FleetLoaderOrder o; w.board.LoaderOrder("large_loader_2", &o);
    CHECK(o.truck_count == 1 && o.buckets_per_truck == 2 && o.trucks[0].buckets_wanted == 2, "2 set, a truck with a body 1.6 times the size: wants %d (%d)", o.buckets_per_truck, o.truck_count ? o.trucks[0].buckets_wanted : -1);
    snprintf(b, sizeof b, R"({"op":"job.set","id":%d,"buckets":3})", job); Cmd(w.board, b); for (int k = 0; k < 2; k++) w.Step(1.0 / 60);
    w.board.LoaderOrder("large_loader_2", &o);
    CHECK(o.buckets_per_truck == 3 && o.trucks[0].buckets_wanted == 3, "changed to 3 while it runs: wants %d", o.buckets_per_truck);
}
// a dump at a feeder found from the ground (place.toplant, Board::PlantDump): the feeder sunk in a pit, level ground on one side only
static void TestPlantDump() {
    printf("a dump at a feeder, found from the ground round it\n");
    for (int side = 0; side < 2; side++) {   // the level pad to the east (x > 3), then to the north (z > 3)
        sim::World w; w.board.PlanOnOwnThread(false);
        w.earth = Land(200, [side](double x, double z) {
            double a = side ? z : x, b = side ? x : z;               // a: across to the pad, b: along its edge
            if (std::fabs(a) <= 3 && std::fabs(b) <= 3) return -3.0;  // the pit the feeder stands in
            if (a > 3) return std::fabs(b) < 30 ? 0.0 : 0.6 * (std::fabs(b) - 30);   // the pad, and the way in to it
            return 4.0 + 0.4 * std::max(0.0, std::fabs(a) - 3) + 0.4 * std::max(0.0, std::fabs(b) - 3);   // a steep bank on the other sides
        });
        w.Resurvey(); w.Add("feeder", {0, 0}, 0); w.Add("hauler_2", {60, 60}, 0);
        for (int k = 0; k < 30; k++) w.Step(1.0 / 60);
        Json r = Cmd(w.board, R"({"op":"place.toplant","plant":"feeder"})");
        double x = r["x"].Num(), z = r["z"].Num(), h = r["h"].Num(); const double ab = 5.68;
        double a = side ? z : x, b = side ? x : z, want = side ? 0.0 : 90.0;
        printf("    pad to the %s: at %.2f,%.2f facing %.0f deg, %s\n", side ? "north" : "east", x, z, h, r["wall"].Bool() ? "its tail over the drop" : "no drop found");
        CHECK(r["ok"].Bool() && r["wall"].Bool(), "found, at the drop: %s", r.Dump().c_str());
        CHECK(std::fabs(Wrap((h - want) * DEG)) < 6 * DEG, "facing away from the feeder, out over the pad: %.0f deg", h);
        CHECK(std::fabs(b) < 0.6, "lined up through the feeder's middle: %.2f m to the side", b);
        CHECK(a - ab > 3.0 && a - ab < 5.0, "its rear axle just before the drop at 3 m: %.2f m", a - ab);
        if (side == 0) {   // and a dump place put by hand near it: moved there, put in the job
            int id = (int)Cmd(w.board, R"({"op":"place.set","kind":"dump","x":15,"z":4,"h":70})")["id"].Num();
            char b2[120]; snprintf(b2, sizeof b2, R"({"op":"place.toplant","plant":"feeder","id":%d})", id); Json m = Cmd(w.board, b2);
            Json ps = StateOf(w.board)["places"]; double px = 1e9, pz = 1e9; for (size_t i = 0; i < ps.Size(); i++) if ((int)ps[i]["id"].Num() == id) { px = ps[i]["x"].Num(); pz = ps[i]["z"].Num(); }
            CHECK(m["ok"].Bool() && std::fabs(px - x) < 0.3 && std::fabs(pz - z) < 0.3, "a dump put by hand moved to it: %.2f,%.2f", px, pz);
        }
    }
}
static void TestSureTip() {
    printf("tipping: the pose first, the load followed out, a stuck load flagged and never tipped again\n");
    {   // off the mark when it stops: it creeps back onto it before the body goes up (into a feeder: within half a metre)
        sim::World w; TipJob(w, true);
        TipRound r = TipOnce(w, 10000, [](sim::SimM& x) { x.p = x.p + Dir(x.hf) * 1.6; });
        printf("    1.6 m past where it should stand: %.2f m off when the body went up, %.1f s at the tip\n", r.eUp, r.secs);
        CHECK(r.tipped, "tipped and went on");
        CHECK(std::fabs(r.eUp) < 0.5, "corrected onto the mark before tipping: %.2f m off", r.eUp);
        CHECK(LogHas(w.board, "creeps back"), "said it crept back");
        Json t = StateOf(w.board)["machines"]; Json tip; for (size_t i = 0; i < t.Size(); i++) if (t[i]["name"].Str() == "hauler_2") tip = t[i]["run"]["tip"];
        CHECK(tip["creeps"].Num() == 1 && !tip["flagged"].Bool() && tip["left"].Num() < 300, "its tip on its card: %s", tip.Dump().c_str());
        CHECK(r.maxAhead < 0.6, "into a feeder only a short rock with the body up, the tail kept over the hopper: %.2f m", r.maxAhead);
        // its tail meets the hopper's apron 1 m short of the mark: it stops there, learns it, and stops short of it from then on
        w.Find("hauler_2")->wallZ = 121.0;
        TipRound r2 = TipOnce(w, 10000, [](sim::SimM& x) { x.p = x.p + Dir(x.hf) * 1.6; });
        CHECK(r2.tipped && LogHas(w.board, "touched the hopper"), "learned where the hopper is (%.2f m)", r2.eUp);
        TipRound r3 = TipOnce(w, 10000, [](sim::SimM& x) { x.p = x.p + Dir(x.hf) * 1.6; });
        double lip = r3.eUp - 1.0; printf("    against a hopper 1 m short: then %.2f m from it when tipping, %.1f s at the tip\n", lip, r3.secs);
        CHECK(r3.tipped && lip > -0.05 && lip < 0.5, "stands by the hopper, not against it: %.2f m", lip);
    }
    {   // the load sticks (3 t stays in whatever is done): two more raises at most, flagged, and not sent to tip it again
        sim::World w; TipSite s = TipJob(w, false); w.Find("hauler_2")->stickKg = 3000;
        TipRound r = TipOnce(w, 10000);
        printf("    3 t stuck: %d raises, %.1f s at the tip\n", r.raises, r.secs);
        CHECK(r.tipped, "goes on after all");
        CHECK(r.raises >= 2 && r.raises <= 3, "raised again, bounded: %d", r.raises);
        CHECK(LogHas(w.board, "stayed in the body"), "said so");
        Json t = StateOf(w.board)["machines"]; Json run; for (size_t i = 0; i < t.Size(); i++) if (t[i]["name"].Str() == "hauler_2") run = t[i]["run"];
        CHECK(run["tipFlag"].Str().find("3.0 t stayed") != std::string::npos && run["tip"]["flagged"].Bool(), "flagged on its card: %s", run.Dump().c_str());
        Json jobs = StateOf(w.board)["jobs"]; CHECK(jobs.Size() == 1 && jobs[(size_t)0]["tips"]["flagged"].Num() == 1 && jobs[(size_t)0]["tips"]["retries"].Num() >= 1, "and in the job: %s", jobs[(size_t)0]["tips"].Dump().c_str());
        // stopped and started with the 3 t still in it: it goes to be loaded, not to tip the stuck load again (the loop #28 took away)
        char b[80]; snprintf(b, sizeof b, R"({"op":"job.stop","id":%d})", s.job); Cmd(w.board, b); for (int k = 0; k < 60; k++) w.Step(1.0 / 60);
        snprintf(b, sizeof b, R"({"op":"job.start","id":%d})", s.job); Cmd(w.board, b);
        StepUntil(w, 10, [&] { return StateOfTruck(w) != Run::Idle; });
        CHECK(StateOfTruck(w) == Run::ToLoad, "with only the stuck load in it: to be loaded (%s)", RunName(StateOfTruck(w)));
    }
    {   // a load that comes out only as it is shaken (6 t, 0.7 t a shake): shaken and raised again till the body is empty, not
        // driven off with most of it still in (live 18 Dec: 1.7 t of 2.1 t stayed in after one shake a raise and three raises)
        sim::World w; TipJob(w, false); auto* x = w.Find("hauler_2");
        TipRound r = TipOnce(w, 10000, [](sim::SimM& m) { m.lumpKg = 6000; m.lumpPer = 700; });
        printf("    6 t that shakes loose 0.7 t at a time: %d raises, %.0f kg left, %.1f s at the tip\n", r.raises, x->kg, r.secs);
        CHECK(r.tipped && x->kg < 500, "emptied: %.0f kg left", x->kg);
        CHECK(!LogHas(w.board, "stayed in the body"), "not flagged as stuck");
        CHECK(r.bedMoving < 6.5, "never drives off with the body up: %.1f deg", r.bedMoving);
    }
    {   // a tonne that hangs at the tailgate while the body is up (not weighed then) and slides back in as it comes down: weighed again
        // with the body down and raised again, not driven off with it (live 18 Dec: 1.0 t of 11.4 t, 0.5 t of 3.8 t, after one raise)
        sim::World w; TipJob(w, true); auto* x = w.Find("hauler_2");
        TipRound r = TipOnce(w, 11400, [](sim::SimM& m) { m.backKg = 1000; });
        printf("    1 t that slides back in as the body comes down: %d raises, %.0f kg left, %.1f s at the tip\n", r.raises, x->kg, r.secs);
        CHECK(r.tipped && x->kg < 500, "emptied: %.0f kg left", x->kg);
        CHECK(r.raises >= 2, "raised again once it came back: %d raises", r.raises);
        CHECK(LogHas(w.board, "came back into the body"), "said why");
        CHECK(r.bedMoving < 6.5, "never drives off with the body up: %.1f deg", r.bedMoving);
    }
    {   // the game does not say what is in the body: by the body's angle and time; into a feeder it never pulls ahead
        sim::World w; TipJob(w, true); w.Find("hauler_2")->kgHidden = true;
        TipRound r = TipOnce(w, 10000);
        printf("    not weighed: tipped %s, %.2f m off, moved %.2f m with the body up, %.1f s at the tip\n", r.tipped ? "yes" : "no", r.eUp, r.maxAhead, r.secs);
        CHECK(r.tipped && r.raises == 1, "tipped: up at once and held right up, so not raised again (%d)", r.raises);
        CHECK(r.bedMoving < 6.5, "never drives with the body up: %.1f deg at most while moving", r.bedMoving);
        CHECK(r.maxAhead < 0.6, "the tail stays over the hopper: a short rock only, %.2f m", r.maxAhead);
        Json t = StateOf(w.board)["machines"]; Json tip; for (size_t i = 0; i < t.Size(); i++) if (t[i]["name"].Str() == "hauler_2") tip = t[i]["run"]["tip"];
        CHECK(tip["left"].t == Json::NUL && !tip["weighed"].Bool(), "what is left not claimed: %s", tip.Dump().c_str());
    }
    {   // what it has in its body when the weight is not known: kept when it is taken off a job and put back; forgotten when it is a new truck
        sim::World w; TipSite s = TipJob(w, false); auto* x = w.Find("hauler_2"); x->kgHidden = true;
        StepUntil(w, 120, [&] { return StateOfTruck(w) == Run::Loading; }); x->kg = 10000;
        Cmd(w.board, R"({"op":"truck.send","name":"hauler_2"})"); StepUntil(w, 5, [&] { return StateOfTruck(w) == Run::ToDump; });
        char b[160]; snprintf(b, sizeof b, R"({"op":"job.set","id":%d,"removeTruck":"hauler_2"})", s.job); Cmd(w.board, b); for (int k = 0; k < 120; k++) w.Step(1.0 / 60);
        snprintf(b, sizeof b, R"({"op":"job.set","id":%d,"addTruck":"hauler_2"})", s.job); Cmd(w.board, b);
        StepUntil(w, 10, [&] { auto it = w.board.Runs().find("hauler_2"); return it != w.board.Runs().end() && it->second.st != Run::Idle; });
        CHECK(StateOfTruck(w) == Run::ToDump, "taken off loaded and put back: to tip (%s)", RunName(StateOfTruck(w)));
        snprintf(b, sizeof b, R"({"op":"job.stop","id":%d})", s.job); Cmd(w.board, b); for (int k = 0; k < 60; k++) w.Step(1.0 / 60);
        x->p = x->p + V2{90, 0}; for (int k = 0; k < 60; k++) w.Step(1.0 / 60);   // sold and bought again: turns up elsewhere
        snprintf(b, sizeof b, R"({"op":"job.start","id":%d})", s.job); Cmd(w.board, b);
        StepUntil(w, 10, [&] { return StateOfTruck(w) != Run::Idle; });
        CHECK(StateOfTruck(w) == Run::ToLoad, "a truck that turns up elsewhere is taken for empty (%s)", RunName(StateOfTruck(w)));
    }
    {   // a truck whose weight is not believed at first and is from its first bucket on (a mod's truck, mod_load.h): loaded and sent as
        // any other, and its tip is by weight
        sim::World w; TipJob(w, true); auto* x = w.Find("hauler_2"); x->kgHidden = true;
        StepUntil(w, 120, [&] { return StateOfTruck(w) == Run::Loading; }); for (int k = 0; k < 120; k++) w.Step(1.0 / 60);
        x->kg = 5200; x->kgHidden = false; for (int k = 0; k < 120; k++) w.Step(1.0 / 60);
        CHECK(StateOfTruck(w) == Run::Loading, "weighed from its first bucket: still being loaded (%s)", RunName(StateOfTruck(w)));
        x->kg = 10400; Cmd(w.board, R"({"op":"truck.send","name":"hauler_2"})");
        StepUntil(w, 400, [&] { return w.board.Runs().at("hauler_2").loads > 0; });
        Json t = StateOf(w.board)["machines"]; Json tip; for (size_t i = 0; i < t.Size(); i++) if (t[i]["name"].Str() == "hauler_2") tip = t[i]["run"]["tip"];
        CHECK(tip["weighed"].Bool() && tip["carried"].Num() > 9000 && tip["left"].Num() < 600, "its tip is weighed: %s", tip.Dump().c_str());
    }
    {   // a mod's truck, weighed by the game's own figure for its body (mod_load.h): believed only once that figure has changed
        fb::LoadGate g; bool any = false; for (int k = 0; k < 600; k++) any |= g.See(0);
        CHECK(!any && !g.live, "a figure that stays 0 is never believed");
        fb::LoadGate c; for (int k = 0; k < 600; k++) any |= c.See(18250 + (k % 7) * 20);
        CHECK(!any && !c.live, "nor one that stands still at a weight (a wrong place in the game): %.0f to %.0f", c.lo, c.hi);
        CHECK(!g.See(350) && g.See(5200) && g.See(0), "a bucket lands in the body: believed from then on, and when it is empty again");
        fb::LoadGate t; t.See(21000); CHECK(!t.live && t.See(20500) && t.See(300), "a truck that was full when first seen: believed as its load goes out");
        fb::LoadGate n; n.See(1000); CHECK(!n.See(NAN) && !n.See(9000) && !n.See(0) && n.bad, "one reading that is no weight, and it is never believed");
        fb::LoadGate h; CHECK(!h.See(-900) && h.bad && !fb::LoadGate().See(4e5), "well below nothing, or more than any truck carries: no weight");
        fb::LoadGate z; z.See(9000); CHECK(z.See(-0.02) && !z.bad && z.lo == 0 && z.last == 0, "a hair under nothing as the body empties is nothing: still believed");
    }
    {   // to one side of the mark: not put right by a creep, but counted and said
        sim::World w; TipJob(w, true);
        TipRound r = TipOnce(w, 10000, [](sim::SimM& x) { x.p = x.p + Left(x.hf) * 1.2; });
        Json t = StateOf(w.board)["machines"]; Json tip; for (size_t i = 0; i < t.Size(); i++) if (t[i]["name"].Str() == "hauler_2") tip = t[i]["run"]["tip"];
        CHECK(r.tipped && tip["misses"].Num() == 1 && LogHas(w.board, "to the side of the mark"), "1.2 m to the side: a miss (%s)", tip.Dump().c_str());
    }
    for (int k = 0; k < 2; k++) {   // with Steady Loader: 0, weighed: a truck full by weight waits while the last bucket still pours in; 1, not weighed: what it carries from the buckets
        sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {30, -40}, 0); if (k) w.Find("hauler_2")->kgHidden = true;
        int job = lay::StartJob(w, "large_loader_2", {0, 0}, 0, {0, 160}, 0, {"hauler_2"}); w.loaders.back().pours = true;
        if (!k) lay::Do(w, "{\"op\":\"job.set\",\"id\":" + lay::N(job) + ",\"truckKg\":9000}");
        bool sent = StepUntil(w, 400, [&] { return w.board.Runs().at("hauler_2").loads >= 1; });
        Json t = StateOf(w.board)["machines"]; Json tip; for (size_t i = 0; i < t.Size(); i++) if (t[i]["name"].Str() == "hauler_2") tip = t[i]["run"]["tip"];
        printf("    %s: tipped %d, buckets given up %d, carried %s\n", k ? "not weighed" : "full by weight mid-bucket", sent, w.loaders.back().dropped, tip["carried"].Dump().c_str());
        CHECK(sent && w.loaders.back().dropped == 0, "no bucket given up for the truck leaving (%d)", w.loaders.back().dropped);
        if (k) CHECK(!tip["weighed"].Bool() && tip["carried"].Num() > 9000 && tip["carried"].Num() < 11000 && tip["left"].t == Json::NUL, "carried from its buckets: %s", tip.Dump().c_str());
    }
    for (int mode = 0; mode < 3; mode++) {   // over the ground: backing in to a feeder. 0: its apron 1 m short of the mark; 1: knocked off its line on the way in
        sim::World w; w.board.PlanOnOwnThread(false); static sim::World* lw; lw = &w; if (getenv("FLEET_LOG")) w.board.SetLog([](const char* s) { printf("      [%.0f] %s\n", lw->t, s); });
        NavData d; d.grid = Land(300, Flat); w.board.SetNav(d);
        w.Add("hauler_2", {0, 130}, 180); w.Add("feeder", {5.5, 60 - 5.68 - 3}, 0); auto* x = w.Find("hauler_2"); w.Step(1.0 / 60);
        int load = (int)Cmd(w.board, R"({"op":"place.set","kind":"load","x":0,"z":110,"h":180})")["id"].Num();
        int dump = (int)Cmd(w.board, R"({"op":"place.set","kind":"dump","x":0,"z":60,"h":0})")["id"].Num();
        char b[200]; snprintf(b, sizeof b, R"({"op":"job.set","load":%d,"dump":%d,"addTruck":"hauler_2"})", load, dump); int job = (int)Cmd(w.board, b)["id"].Num();
        snprintf(b, sizeof b, R"({"op":"job.start","id":%d})", job); Cmd(w.board, b);
        if (mode == 0) x->wallZ = 61.0;
        if (mode == 2) x->wallZ = 62.5;   // 2: something 2.5 m short of the mark (a heap): not taken for the hopper

        // knocked 5 m off its line 8 m from the mark while backing in: it pulls forward along the mark's line and backs in again
        bool knocked = false;
        std::function<void()> knock = [&] { const TruckRun& r = w.board.Runs().at("hauler_2"); if (mode == 1 && !knocked && r.backingIn && x->p.z < 70) { knocked = true; x->p.x += 5; x->v = 0; } };
        auto touches = [&] { int n = 0; Json lg = StateOf(w.board)["log"]; for (size_t i = 0; i < lg.Size(); i++) n += lg[i]["text"].Str().find("touched the hopper") != std::string::npos; return n; };
        DumpDwell dwell; int fr = 0; std::function<void()> tick = [&] { if (fr++ % 60 == 0) dwell.Tick(w); knock(); };
        if (!StepUntil(w, 120, [&] { return StateOfTruck(w) == Run::Loading; })) { CHECK(false, "mode %d: loads", mode); continue; }
        x->kg = 10000; for (int k = 0; k < 60; k++) w.Step(1.0 / 60); Cmd(w.board, R"({"op":"truck.send","name":"hauler_2"})");
        bool at = StepUntil(w, 200, [&] { return StateOfTruck(w) == Run::Tipping; }, tick);
        double e = Dot(x->p - V2{0, 60}, Dir(x->hf));
        printf("    %s: at the tip %.2f m in front of the mark, %.2f m to the side\n", mode == 2 ? "a heap 2.5 m short" : mode ? "knocked off its line" : "an apron 1 m short", e, x->p.x);
        if (mode == 2) { CHECK(touches() == 0, "a heap 2.5 m out is not learned as the hopper"); continue; }
        if (mode == 0) {
            CHECK(at && touches() == 1 && std::fabs(e - 1.0) < 0.1, "stopped at the apron in 1.5 s, learned it (%.2f m)", e);
            StepUntil(w, 150, [&] { return !dwell.d.empty(); }, tick);
            TipRound r2 = TipOnce(w, 10000, nullptr, V2{0, 60});
            printf("    the next load: %.2f m from the apron, touched it %d times in all\n", r2.eUp - 1.0, touches());
            CHECK(r2.tipped && touches() == 1 && r2.eUp - 1.0 > 0.05 && r2.eUp - 1.0 < 0.5, "next time it stops short of it: %.2f m", r2.eUp - 1.0);
        } else {
            CHECK(knocked && at && LogHas(w.board, "pulls forward") && !LogHas(w.board, "tries again in 30 s"), "pulled forward and backed in again");
            CHECK(std::fabs(e) < 0.6 && std::fabs(x->p.x) < 0.9, "onto the same mark (%.2f m, %.2f m to the side)", e, x->p.x);
        }
        StepUntil(w, 150, [&] { return !dwell.d.empty(); }, tick);
        dwell.Print(mode ? "backing in to a feeder, knocked off its line" : "backing in to a feeder, apron 1 m short");
    }
}

// backing in to a tip from flat ground: where the straight line out from the tip runs over a slope and there is a flat pad to one side
// within reach of a bend, the truck turns round (stops and changes direction) on the flat and backs in from there; where all of it
// slopes it still backs in. FLEET_ONLY=flatback
static void TestBackInFlat() {
    printf("backing in to a tip from flat ground\n");
    auto ss = [](double t) { t = Cl(t, 0.0, 1.0); return t * t * (3 - 2 * t); };
    struct C { const char* what; std::function<double(double, double)> y; V2 from; double h; bool flatPad; };
    std::vector<C> cs{
        {"straight out runs over a 17% hump, flat ground beyond it and to the west", [&](double x, double z) { return 0.17 * std::max(0.0, std::min(z - 12.5, 22.0 - z)) * ss((x + 10) / 9); }, {-50, 50}, 135, true},
        {"straight out runs along a 10% side slope, a flat pad to the west", [&](double x, double z) { return 0.10 * (Cl(x, -1.0, 40.0) + 1) * ss((z - 10) / 5); }, {0, 90}, 180, true},
        {"sloped all round (12% along, 6% across)", [](double x, double z) { return 0.12 * z + 0.06 * x; }, {0, 90}, 180, false},
    };
    for (auto& c : cs) {
        auto grid = MakeCostGrid(*Land(300, c.y)); auto net = BuildNet({}, grid.get());
        RouteAsk q; q.from = c.from; q.h = c.h * DEG; q.to = {0, 0}; q.toH = 0; q.hasH = true; q.backFirst = true; q.loaded = true; q.wb = 4.9; q.lr = 3.0;
        q.radius = 1.15 * (1.9 * std::cos(40 * DEG) + 3.0) / std::sin(40 * DEG);   // a hauler, as AskRoute has it
        RouteAnswer r = PlanRoute(q, *net, *grid); const auto& L = r.path.backIn;
        double back = 0; for (size_t i = 0; i + 1 < L.size(); i++) back += Dist(L[i], L[i + 1]);
        double al = 0, cr = 0, oa = 0, oc = 0;   // the worst along and across the reverse line (all of it but the straight onto the mark, which no way in can miss); and where it is 3 m and more off the mark's line (the bend's first metres are where the straight would be)
        auto tilt = [&](V2 p, V2 d, double& a, double& x) { int i = grid->At(p); a = std::fabs(grid->gx[i] * d.x + grid->gz[i] * d.z); x = std::fabs(grid->gx[i] * d.z - grid->gz[i] * d.x); };
        for (size_t i = 0; i + 1 < L.size(); i++) { if (Dist(L[i], q.to) < 11) continue; V2 d = L[i + 1] - L[i]; if (Len(d) < 0.2) continue; double a, x; tilt(L[i], Dir(HeadingOf(d)), a, x); al = std::max(al, a); cr = std::max(cr, x); if (std::fabs(Dot(L[i] - q.to, Left(q.toH))) > 3) { oa = std::max(oa, a); oc = std::max(oc, x); } }
        double pa = 0, px = 0, n = 0;   // where it stands to change direction: the body behind the front axle, on average
        if (L.size() > 2) { V2 f = L[0], d = Dir(HeadingOf(f - L[2])); for (double s = 1; s >= -6.9; s -= 1) for (double w : {-1.2, 0.0, 1.2}) { double a, x; tilt(f + d * s + Left(HeadingOf(d)) * w, d, a, x); pa += a; px += x; n++; } pa /= n; px /= n; }
        printf("    %s: %s in %.0f ms, turns at %.1f,%.1f standing %.1f%% along %.1f%% across; the line at worst %.1f%% along %.1f%% across (off the mark's line %.1f%%, %.1f%%), %.0f m back\n", c.what, r.ok && L.size() ? "backs in" : "does not back in", r.ms,
               L.size() ? L[0].x : 0.0, L.size() ? L[0].z : 0.0, 100 * pa, 100 * px, 100 * al, 100 * cr, 100 * oa, 100 * oc, back);
        CHECK(r.ok && L.size() > 4, "%s: backs in", c.what);
        if (c.flatPad) {
            CHECK(pa < 0.05 && px < 0.04, "%s: turns round on the flat (%.1f%% along, %.1f%% across)", c.what, 100 * pa, 100 * px);
            CHECK(oa < 0.05 && oc < 0.04, "%s: backs in over flat ground once off the mark's line (at worst %.1f%% along, %.1f%% across)", c.what, 100 * oa, 100 * oc);
        }
        bool straight = true; for (double s = 1; s < 10; s += 1) { V2 p = q.to + Dir(q.toH) * s; double best = 99; for (V2 x : L) best = std::min(best, Dist(x, p)); if (best > 0.8) straight = false; }
        CHECK(straight, "%s: still comes onto the mark straight", c.what);
    }
}
// ---- honk to send (FLEET_ONLY=honk): loading by hand from the seat of a machine that is not a hauler, a honk sends off the job truck
// waiting at the load place nearest, as "Loaded, go tip". One a honk, none within 3 s of the last; a truck on its way is not sent
static void TestHonkSend() {
    printf("honk: the truck you loaded goes to tip\n");
    sim::World w; TipJob(w, false); w.Add("delivered_electric_rope_shovel", {12, 44}, 270); w.seated = "delivered_electric_rope_shovel";
    const V2 me{12, 44}; auto logHas = [&](const char* s) { Json l = StateOf(w.board)["log"]; for (size_t i = 0; i < l.Size(); i++) if (l[i]["text"].Str().find(s) != std::string::npos) return true; return false; };
    StepUntil(w, 10, [&] { return StateOfTruck(w) == Run::ToLoad; });
    CHECK(w.board.HonkSend(w.seated, me).empty() && StateOfTruck(w) == Run::ToLoad, "on its way to the load place: not sent (%s)", RunName(StateOfTruck(w)));
    CHECK(logHas("honk: no truck waiting near you"), "no truck near: said in the log");
    CHECK(StepUntil(w, 120, [&] { return StateOfTruck(w) == Run::Loading; }), "it gets to the load place");
    for (int k = 0; k < 4 * 60; k++) w.Step(1.0 / 60);
    CHECK(w.board.HonkSend("hauler_2", me).empty(), "a hauler's own horn sends nothing");
    CHECK(w.board.HonkSend(w.seated, {200, 200}).empty() && StateOfTruck(w) == Run::Loading, "honked far from it: not sent");
    CHECK(w.board.HonkSend(w.seated, me).empty(), "a honk within 3 s of the last: ignored");
    for (int k = 0; k < 2 * 60; k++) w.Step(1.0 / 60);
    CHECK(StateOfTruck(w) == Run::Loading, "still waiting for its load (%s)", RunName(StateOfTruck(w)));
    for (int k = 0; k < 2 * 60; k++) w.Step(1.0 / 60);
    std::string sent = w.board.HonkSend(w.seated, me);
    CHECK(sent == "hauler_2", "honked beside it: it is sent (%s)", sent.c_str());
    CHECK(StepUntil(w, 5, [&] { return StateOfTruck(w) == Run::ToDump; }), "and drives to tip (%s)", RunName(StateOfTruck(w)));
    CHECK(logHas("honk: hauler_2 loaded, goes to tip"), "said in the log");
    Json h = StateOf(w.board)["honk"]; CHECK(h["n"].Num() >= 2 && h["text"].Str() == "hauler_2 loaded, goes to tip", "the page is told: %s", h.Dump().c_str());
    Json c; Json::Parse(R"({"op":"settings.set","settings":{"honkSend":false}})", c); w.board.Command(c);
    CHECK(!w.board.HonkOn() && w.board.HonkSend(w.seated, me).empty(), "the setting turns it off");
}

// stuck close to the tip's mark, the spot it stuck on (at its nose) now kept clear of: it still finds a way, back in again or on to the
// load, and does not give up with "no room to turn round". FLEET_ONLY=stuckattip
static void TestStuckAtTip() {
    printf("stuck close to a tip's mark\n");
    auto land = [](double x, double z) { return z < -7 ? -3.0 : 0.0; };   // the tip's edge behind the mark (the hopper below)
    auto grid = MakeCostGrid(*Land(300, land)); auto net = BuildNet({}, grid.get());
    for (int k = 0; k < 6; k++) {   // (4, 5: stuck twice, the careful way: the spot kept 7.5 m clear of)
        RouteAsk q; q.wb = 4.9; q.lr = 3.0; q.radius = 1.15 * (1.9 * std::cos(40 * DEG) + 3.0) / std::sin(40 * DEG); q.hasH = true;
        V2 at = k < 2 ? V2{0, 0} : V2{-3.4, -1}; double h = k < 2 ? 0 : 20 * DEG; q.from = at; q.h = h;
        q.avoid.push_back({at + Dir(h) * 2, k >= 4 ? 7.5 : 4, -1, true});   // where it stuck: its nose (as AskRoute has a bad spot)
        bool back = k % 2 == 0; if (back) { q.to = {0, 0}; q.toH = 0; q.backFirst = true; q.loaded = true; } else { q.to = {0, 90}; q.toH = 0; }
        RouteAnswer r = PlanRoute(q, *net, *grid);
        printf("    %s, %s: %s%s (%.0f ms, %.0f m, back %.0f, backIn %zu, turn legs %zu)\n", k < 2 ? "on the mark" : k < 4 ? "3 m off it and 20 deg round" : "the same, the careful way", back ? "backing in again" : "on to the load",
               r.ok ? "a way" : "no way: ", r.ok ? "" : r.why.c_str(), r.ms, r.path.Length(), r.path.back, r.path.backIn.size(), r.path.turn.size());
        CHECK(r.ok, "stuck at the tip (%d): a way on (%s)", k, r.why.c_str());
    }
}

// lining up on a feeder (LineUp): backed in off the mark's line or crooked, it pulls forward along the line and backs in again until its
// tail is within 0.2 m of the line and its back half within 3 deg (three times at most); no room ahead: it tips where it stands, counted
struct LineRound { bool tipped = false; double side = 99, turn = 99, straight = 0, farOut = 0; int lineups = -1, misses = -1; Json tip, jobTips; };
static LineRound LineUpRound(int mode, Geometry geom = Geometry{0, 0, 0, 0}, std::vector<std::pair<double, double>> knocks = {{1.0, 15}}, bool drawn = false) {
    // knocked (m to the side, deg round its rear axle) as it comes onto the mark, once each time it backs in. mode 0: so; 1: the same with
    // a machine parked on the mark's line ahead of it (no room to pull forward); 2: nothing done to it (how straight it comes in by itself)
    LineRound out; sim::World w; w.board.PlanOnOwnThread(false); static sim::World* lw; lw = &w; if (getenv("FLEET_LOG")) w.board.SetLog([](const char* s) { printf("      [%.0f] %s\n", lw->t, s); });
    NavData d; d.grid = Land(300, Flat); w.board.SetNav(d);
    w.Add("hauler_2", {0, 130}, 180); w.Add("feeder", {0.4, 60 - 5.68 - 3}, 0); w.Add("hauler_9", {80, -40}, 90); w.Step(1.0 / 60);
    auto* x = w.Find("hauler_2"); if (geom.lf > 0) { x->geomKnown = true; x->geom = geom; }
    int load = (int)Cmd(w.board, R"({"op":"place.set","kind":"load","x":0,"z":110,"h":180})")["id"].Num();
    int dump = (int)Cmd(w.board, R"({"op":"place.set","kind":"dump","x":0,"z":60,"h":0})")["id"].Num();
    char b[200];
    if (drawn) { snprintf(b, sizeof b, R"({"op":"place.set","id":%d,"entry":[[0,116],[0,60]],"entryRev":true})", dump); Cmd(w.board, b); }   // a drawn way in: backing 56 m along the mark's line (live: Dump 1 at the feeder)
    snprintf(b, sizeof b, R"({"op":"job.set","load":%d,"dump":%d,"addTruck":"hauler_2"})", load, dump); int job = (int)Cmd(w.board, b)["id"].Num();
    snprintf(b, sizeof b, R"({"op":"job.start","id":%d})", job); Cmd(w.board, b);
    if (!StepUntil(w, 120, [&] { return StateOfTruck(w) == Run::Loading; })) return out;
    x->kg = 10000; for (int k = 0; k < 60; k++) w.Step(1.0 / 60); Cmd(w.board, R"({"op":"truck.send","name":"hauler_2"})");
    const Geometry G = x->G(); const V2 mark{0, 60};
    auto pose = [&](double& side, double& turn) { V2 rear = x->p - Dir(x->hf) * G.lf - Dir(x->HR()) * G.lr, tail = rear - Dir(x->HR()) * 2.2; side = Dot(tail - mark, Left(0)); turn = Wrap(x->HR()) / DEG; };
    size_t knocked = 0; bool armed = true, seen = false, reground = false;
    std::function<void()> each = [&] {
        const TruckRun& r = w.board.Runs().at("hauler_2");
        if (r.backingIn && !seen) {   // the straight its planned way in ends with, along the mark's heading (front axle's points and the rear axle's)
            seen = true; const auto& L = r.path.backIn; double len = 0;
            for (size_t i = L.size(); i-- > 1;) { if (std::fabs(L[i - 1].x) > 0.05 || std::fabs(L[i].x) > 0.05) break; len += Dist(L[i], L[i - 1]); }
            out.straight = len;
        }
        if (!r.backingIn) armed = true;
        if (knocked > 0) out.farOut = std::max(out.farOut, Dist(x->p, mark));   // after it first came onto the mark: how far it goes from it to line up
        if (drawn && knocked > 0 && !reground && !r.backingIn && r.path.direct) { reground = true; NavData d2; d2.grid = Land(300, Flat); w.board.SetNav(d2); }   // new ground while it pulls forward (live: the loader digs all the time)
        if (mode < 2 && armed && knocked < knocks.size() && r.backingIn && Dist(x->p, mark) < 2.5) {
            double turn = knocks[knocked].second * DEG, aside = knocks[knocked].first; knocked++; armed = false; V2 rear = x->p - Dir(x->hf) * G.lf - Dir(x->HR()) * G.lr;
            x->hf = Wrap(x->hf + turn); x->p = rear + Dir(x->HR()) * G.lr + Dir(x->hf) * G.lf + V2{aside, 0}; x->v = 0;   // round its rear axle, and to the side
            if (mode == 1) { auto* o = w.Find("hauler_9"); o->p = {0.5, 80}; o->hf = 0; o->v = 0; x = w.Find("hauler_2"); }
        }
    };
    bool at = StepUntil(w, 300, [&] { return StateOfTruck(w) == Run::Tipping; }, each);
    if (!at) return out;
    StepUntil(w, 20, [&] { const TruckRun& r = w.board.Runs().at("hauler_2"); return r.tipPh == 1 || r.st != Run::Tipping; });
    pose(out.side, out.turn);
    out.tipped = StepUntil(w, 120, [&] { return StateOfTruck(w) == Run::ToLoad; });
    Json t = StateOf(w.board)["machines"]; for (size_t i = 0; i < t.Size(); i++) if (t[i]["name"].Str() == "hauler_2") { out.tip = t[i]["run"]["tip"]; out.lineups = (int)out.tip["lineups"].Num(); out.misses = (int)out.tip["misses"].Num(); }
    Json jobs = StateOf(w.board)["jobs"]; out.jobTips = jobs[(size_t)0]["tips"];
    return out;
}
static void TestLineUp() {
    printf("lining up on a feeder: off the line or crooked, it pulls forward along it and backs in again\n");
    {
        LineRound r = LineUpRound(2);
        printf("    straight in: tail %.2f m off the line, %.1f deg; the planned way in ends with %.1f m straight\n", r.side, r.turn, r.straight);
        CHECK(r.tipped && std::fabs(r.side) < 0.2 && std::fabs(r.turn) < 3, "on the line by itself (%.2f m, %.1f deg)", r.side, r.turn);
        CHECK(r.straight >= 4.9 + 6 + 4.9 - 1.6, "the way in ends straight along the mark's heading: %.1f m", r.straight);
    }
    {
        LineRound r = LineUpRound(0);
        printf("    knocked 1 m aside and 15 deg round at the mark: then %.2f m off, %.1f deg, after %d line-ups\n", r.side, r.turn, r.lineups);
        CHECK(r.tipped && r.lineups >= 1 && r.lineups <= 3, "lined up again, bounded (%d)", r.lineups);
        CHECK(std::fabs(r.side) < 0.2 && std::fabs(r.turn) < 3, "within 0.2 m and 3 deg: %.2f m, %.1f deg", r.side, r.turn);
        CHECK(std::fabs(r.tip["side"].Num() - r.side) < 0.05 && std::fabs(r.tip["turn"].Num() - r.turn) < 0.5 && r.tip["lineups"].Num() == r.lineups, "on its card: %s", r.tip.Dump().c_str());
        CHECK(r.jobTips["lineups"].Num() == r.lineups && r.jobTips.Has("sideMax") && r.jobTips.Has("turnMax") && std::fabs(r.jobTips["sideAvg"].Num() - std::fabs(r.side)) < 0.05, "and in the job: %s", r.jobTips.Dump().c_str());
    }
    {   // knocked again each time it comes in, less each time: three line-ups at most, then it tips where it is
        LineRound r = LineUpRound(0, Geometry{0, 0, 0, 0}, {{1.0, 15}, {0.6, 8}, {0.35, 5}, {0.3, 4}});
        printf("    knocked each time it comes in: %d line-ups, then %.2f m off, %.1f deg, %d misses\n", r.lineups, r.side, r.turn, r.misses);
        CHECK(r.tipped && r.lineups == 3 && r.misses == 1, "three at most, then tipped there and counted (%d, %d)", r.lineups, r.misses);
    }
    {   // knocked the same each time: a line-up that gets it no closer is not tried again
        LineRound r = LineUpRound(0, Geometry{0, 0, 0, 0}, {{1.0, 15}, {1.0, 15}, {1.0, 15}, {1.0, 15}});
        printf("    knocked the same each time: %d line-ups\n", r.lineups);
        CHECK(r.tipped && r.lineups == 1, "gave up when it got no closer (%d)", r.lineups);
    }
    {   // a long articulated hauler (rear axle some 7 m behind the front one, as the modded l40d)
        LineRound r = LineUpRound(0, Geometry{2.6, 4.4, 40 * DEG, 13.5});
        printf("    a long articulated one, knocked the same: %.2f m off, %.1f deg, after %d line-ups; its way in ends with %.1f m straight\n", r.side, r.turn, r.lineups, r.straight);
        CHECK(r.tipped && r.lineups >= 1 && r.lineups <= 3, "lined up again (%d)", r.lineups);
        CHECK(std::fabs(r.side) < 0.2 && std::fabs(r.turn) < 3, "within 0.2 m and 3 deg: %.2f m, %.1f deg", r.side, r.turn);
    }
    {
        sim::World* none = nullptr; (void)none; LineRound r = LineUpRound(1);
        printf("    knocked, a machine parked on its line ahead: %.2f m off, %.1f deg, %d line-ups, %d misses\n", r.side, r.turn, r.lineups, r.misses);
        CHECK(r.tipped && r.lineups == 0 && r.misses >= 1, "no room to pull forward: tips where it stands, counted as a miss (%d line-ups, %d misses)", r.lineups, r.misses);
    }
    {   // with a drawn way in (live 18 Dec: trucks backed in, drove all the way out to the start of the drawn line, backed in again)
        LineRound r = LineUpRound(0, Geometry{0, 0, 0, 0}, {{1.0, 15}}, true);
        printf("    with a drawn way in, knocked: %.2f m off, %.1f deg, after %d line-ups, %.0f m out from the mark at most\n", r.side, r.turn, r.lineups, r.farOut);
        CHECK(r.tipped && r.lineups >= 1 && r.lineups <= 3, "lined up again (%d)", r.lineups);
        CHECK(r.farOut < 30, "pulled forward along its line, not back out the whole drawn way: %.0f m from the mark at most", r.farOut);
    }
    {   // "Line up with feeder": the dump place's line through the feeder's anchor, its heading kept
        sim::World w; w.Add("feeder", {1.3, 110}, 0); w.Step(1.0 / 60);
        int dump = (int)Cmd(w.board, R"({"op":"place.set","kind":"dump","x":0,"z":120,"h":0})")["id"].Num();
        char b[80]; snprintf(b, sizeof b, R"({"op":"place.lineup","id":%d})", dump); Json r = Cmd(w.board, b);
        Json ps = StateOf(w.board)["places"]; Json p; for (size_t i = 0; i < ps.Size(); i++) if ((int)ps[i]["id"].Num() == dump) p = ps[i];
        CHECK(r["ok"].Bool() && std::fabs(p["x"].Num() - 1.3) < 0.01 && std::fabs(p["z"].Num() - 120) < 0.01 && std::fabs(p["h"].Num()) < 0.01, "moved onto the feeder's line: %s", p.Dump().c_str());
        int load = (int)Cmd(w.board, R"({"op":"place.set","kind":"load","x":0,"z":40,"h":0})")["id"].Num();
        snprintf(b, sizeof b, R"({"op":"place.lineup","id":%d})", load); CHECK(!Cmd(w.board, b)["ok"].Bool(), "only a dump place");
    }
}

// ---- scale: the board's Tick runs on the game's main thread every frame, so it must stay short with many machines and
// pages polling State(). FLEET_ONLY=perf: 4, 10 and 20 haulers on three jobs, people about, roads with one-lane stretches,
// three pages each asking for the state four times a second (full every 2.5 s) and for the trails every 4 s.
// FLEET_TRACE=file: every tick's controls, runs, places and the State() and Trails() text, to compare two builds (the same
// decisions and the same pages, only faster).
#ifdef _WIN32
static double CpuMs() { return clock() * 1e3 / CLOCKS_PER_SEC; }
#else
static double CpuMs() { timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return t.tv_sec * 1e3 + t.tv_nsec * 1e-6; }
#endif
static void PerfSite(sim::World& w, int n, bool ground) {
    w.Quarry(n, false);
    if (ground) { w.board.PlanOnOwnThread(false); NavData d; d.grid = Land(700, Flat); w.board.SetNav(d); }
    for (V2 p : {V2{-100, -55}, V2{-180, -95}, V2{30, -40}, V2{-240, -150}, V2{0, -60}, V2{90, -60}}) w.Add("walker_" + std::to_string(w.m.size()), p, 0);
    Cmd(w.board, R"({"op":"road.set","name":"Yard road","oneLane":true,"pts":[[20,-50],[60,-80],[100,-100],[130,-100]]})");
    w.Add("large_loader_3", {-50, 8}, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_3"});
    w.Add("large_loader_4", {150, -100}, -90); w.loaders.push_back(sim::FakeLoader{"large_loader_4"});
    Cmd(w.board, R"({"op":"dig.here","loader":"large_loader_3","x":-50,"z":10,"h":0})");
    Cmd(w.board, R"({"op":"dig.here","loader":"large_loader_4","x":150,"z":-100,"h":-90})");
    Json st = StateOf(w.board); int dump = 0; for (size_t i = 0; i < st["places"].Size(); i++) if (st["places"][i]["kind"].Str() == "dump") dump = (int)st["places"][i]["id"].Num();
    std::vector<int> ids; for (size_t i = 0; i < st["jobs"].Size(); i++) ids.push_back((int)st["jobs"][i]["id"].Num());
    for (size_t k = 0; k < ids.size(); k++) {   // haulers dealt out to the jobs in turn, eight at most each
        std::string t; for (int i = (int)k; i < n; i += (int)ids.size()) t += std::string(t.empty() ? "" : ",") + "\"hauler_" + std::to_string(i + 2) + "\"";
        char b[600]; snprintf(b, sizeof b, R"({"op":"job.set","id":%d,"dump":%d,"buckets":2,"trucks":[%s]})", ids[k], dump, t.c_str()); Cmd(w.board, b);
        snprintf(b, sizeof b, R"({"op":"job.start","id":%d})", ids[k]); Cmd(w.board, b);
    }
}
static void TestPerf() {
    FILE* tr = getenv("FLEET_TRACE") ? fopen(getenv("FLEET_TRACE"), "w") : nullptr;
    double minutes = getenv("FLEET_PERF_MIN") ? atof(getenv("FLEET_PERF_MIN")) : 6;
    const char* oneN = getenv("FLEET_PERF_N"); const char* oneG = getenv("FLEET_PERF_GROUND");   // (one case only, for a profile)
    for (int ground = 0; ground < 2; ground++) for (int n : {4, 10, 20}) {
        if ((oneN && atoi(oneN) != n) || (oneG && atoi(oneG) != ground)) continue;
        sim::World w; PerfSite(w, n, ground);
        int ticks = (int)(minutes * 3600); double sum = 0, worst = 0, lockWorst = 0, stSum = 0, stWorst = 0, fullWorst = 0, trWorst = 0; int stN = 0, counted = 0; size_t bytes = 0, fullBytes = 0;
        std::vector<double> all; uint64_t hash = 1469598103934665603ull;
        auto mix = [&](const void* p, size_t l) { const unsigned char* c = (const unsigned char*)p; for (size_t i = 0; i < l; i++) hash = (hash ^ c[i]) * 1099511628211ull; };
        for (int k = 0; k < ticks; k++) {
            int plans0 = 0; for (auto& kv : w.board.Runs()) plans0 += kv.second.planId;
            const void* net0 = w.board.TheNet();
            w.Step(1.0 / 60);
            int plans1 = 0; for (auto& kv : w.board.Runs()) plans1 += kv.second.planId;
            if (plans1 == plans0 && net0 == w.board.TheNet()) { sum += w.tickCpu; worst = std::max(worst, w.tickCpu); all.push_back(w.tickCpu); counted++; }   // (a route worked out in the tick: the game does that on its own thread)
            for (int page = 0; page < 3; page++) if ((k + 5 * page) % 15 == 0) {   // each page every 250 ms; the full state every 2.5 s
                bool full = (k / 15) % 10 == page; double a = CpuMs(); std::string s = w.board.State(full); a = CpuMs() - a;
                stSum += a; stN++; stWorst = std::max(stWorst, a); lockWorst = std::max(lockWorst, w.board.StateLockedMs()); if (full) { fullWorst = std::max(fullWorst, a); fullBytes = s.size(); } else bytes = s.size(); mix(s.data(), s.size());
            }
            if (k % 240 == 0) { double a = CpuMs(); std::string t = w.board.Trails(); trWorst = std::max(trWorst, CpuMs() - a); mix(t.data(), t.size()); }
            for (auto& c : w.lastControls) { mix(c.name.data(), c.name.size()); mix(&c.drive, sizeof c.drive); mix(&c.steer, sizeof c.steer); mix(&c.brake, sizeof c.brake); mix(&c.park, sizeof c.park); mix(&c.tip, sizeof c.tip); }
            for (auto& kv : w.board.Runs()) { int st = (int)kv.second.st; mix(&st, sizeof st); mix(kv.second.why.data(), kv.second.why.size()); mix(&kv.second.s, sizeof kv.second.s); }
            for (auto& x : w.m) { mix(&x.p, sizeof x.p); mix(&x.hf, sizeof x.hf); }
            if (tr) fprintf(tr, "%d %d %d %016llx\n", ground, n, k, (unsigned long long)hash);
        }
        std::sort(all.begin(), all.end());
        int loads = 0; for (auto& kv : w.board.Runs()) loads += kv.second.loads;
        printf("perf: %s, %2d haulers, %.0f min: Tick mean %.3f ms, p99 %.3f, worst %.3f (CPU) | State() mean %.3f ms, worst %.3f (full %.3f, %zu kB; light %zu kB), lock held %.3f at most | Trails worst %.3f | %d loads | trace %016llx\n",
               ground ? "ground" : "roads ", n, minutes, sum / std::max(1, counted), all.empty() ? 0 : all[all.size() * 99 / 100], worst, stSum / std::max(1, stN), stWorst, fullWorst, fullBytes / 1024, bytes / 1024, lockWorst, trWorst, loads, (unsigned long long)hash);
    }
    if (tr) fclose(tr);
}

// ---------------------------------------------------------------------------------------------------------------
// ways drawn by hand (manual.cpp): entry and exit paths of places, waypoints a leg passes, exact roads
static std::string mlog;
static double OffLine(const std::vector<V2>& l, V2 p, double* along = nullptr) {   // how far p is from the line, and how far along it
    double best = 1e9, s = 0, bs = 0;
    for (size_t i = 0; i + 1 < l.size(); i++) { double t = SegT(l[i], l[i + 1], p), L = Dist(l[i], l[i + 1]); double d = Dist(p, l[i] + (l[i + 1] - l[i]) * t); if (d < best) { best = d; bs = s + t * L; } s += L; }
    if (along) *along = bs; return best;
}
static double LineLen(const std::vector<V2>& l) { double s = 0; for (size_t i = 1; i < l.size(); i++) s += Dist(l[i - 1], l[i]); return s; }
static sim::World* mW;
static void MWorld(sim::World& w) { w.board.PlanOnOwnThread(false); NavData d; d.grid = Land(400, Flat); w.board.SetNav(d); w.Step(1.0 / 60); mlog.clear(); mW = &w; w.board.SetLog([](const char* s) { mlog += s; mlog += "\n"; if (getenv("FLEET_LOG")) printf("      [%.0f] %s\n", mW->t, s); }); }
static void TestManualPaths() {
    printf("ways drawn by hand: entry and exit paths, waypoints, exact roads\n");
    const double R = TurnRadius(GeometryOf(Kind::Hauler), Obs::Steer::Hinge);
    {   // the commands, and the plan file
        sim::World w; MWorld(w);
        Json r = Cmd(w.board, R"({"op":"place.set","kind":"park","x":0,"z":40,"h":0,"entry":[[-20,30],[-3,30],[0,33],[0,40]]})");
        CHECK(!r["ok"].Bool() && r["error"].Str().find("too tight") != std::string::npos, "a bend no truck makes is refused, saying why: %s", r["error"].Str().c_str());
        r = Cmd(w.board, R"({"op":"place.set","kind":"park","x":0,"z":40,"h":0,"entry":[[-20,10],[0,30],[-20,31]]})");
        CHECK(!r["ok"].Bool() && r["error"].Str().find("ends on its place") != std::string::npos, "an entry path ends on its mark: %s", r["error"].Str().c_str());
        r = Cmd(w.board, R"({"op":"path.check","pts":[[0,0],[0,20],[2,21]]})"); CHECK(r["ok"].Bool() && !r["good"].Bool() && r["why"].Str().find("turns back") == std::string::npos && r["why"].Str().find("too tight") != std::string::npos, "path.check says why: %s", r.Dump().c_str());
        r = Cmd(w.board, R"({"op":"path.check","pts":[[0,0],[0,20],[0,0]]})"); CHECK(!r["good"].Bool() && r["why"].Str().find("turns back") != std::string::npos, "a line that turns back: %s", r["why"].Str().c_str());
        r = Cmd(w.board, R"({"op":"place.set","kind":"dump","x":0,"z":40,"h":30,"entry":[[-40,-10],[-40,10],[0,30],[0,39]],"exit":[[0.5,40],[0,60],[20,90]]})");
        CHECK(r["ok"].Bool(), "a good entry path: %s", r.Dump().c_str()); int id = (int)r["id"].Num();
        Json st = StateOf(w.board), p; for (size_t i = 0; i < st["places"].Size(); i++) if ((int)st["places"][i]["id"].Num() == id) p = st["places"][i];
        CHECK(std::fabs(p["h"].Num()) < 0.5 && p["entry"].Size() == 4 && p["entry"][3][(size_t)1].Num() == 40 && p["exit"][(size_t)0][(size_t)1].Num() == 40, "its ends on the mark, the place facing the way it comes in: %s", p.Dump().c_str());
        char c[300]; snprintf(c, sizeof c, R"({"op":"place.set","id":%d,"x":10,"z":40})", id); Cmd(w.board, c); st = StateOf(w.board); for (size_t i = 0; i < st["places"].Size(); i++) if ((int)st["places"][i]["id"].Num() == id) p = st["places"][i];
        CHECK(p["entry"][(size_t)0][(size_t)0].Num() == -30, "the paths move with their place: %s", p["entry"].Dump().c_str());
        int w1 = (int)Cmd(w.board, R"({"op":"way.set","x":50,"z":0,"h":90})")["id"].Num(), w2 = (int)Cmd(w.board, R"({"op":"way.set","x":50,"z":-40})")["id"].Num();
        snprintf(c, sizeof c, R"({"op":"job.set","dump":%d,"viaDump":[%d,%d],"viaLoad":[%d]})", id, w1, w2, w2); r = Cmd(w.board, c); CHECK(r["ok"].Bool(), "waypoints on a job: %s", r.Dump().c_str()); int job = (int)r["id"].Num();
        snprintf(c, sizeof c, R"({"op":"job.set","id":%d,"viaDump":[999]})", job); CHECK(!Cmd(w.board, c)["ok"].Bool(), "no unknown waypoints");
        r = Cmd(w.board, R"({"op":"road.set","pts":[[0,-50],[0,50]],"exact":true})"); CHECK(r["ok"].Bool(), "an exact road");
        std::string plan = w.board.PlanJson(), err; Board b2; CHECK(b2.LoadPlan(plan, &err), "%s", err.c_str()); CHECK(b2.PlanJson() == plan, "the plan file keeps it all: %s", plan.c_str());
        CHECK(plan.find("\"waypoints\"") != std::string::npos && plan.find("\"viaDump\"") != std::string::npos && plan.find("\"exact\":true") != std::string::npos && plan.find("\"entryRev\"") != std::string::npos, "saved");
        snprintf(c, sizeof c, R"({"op":"way.del","id":%d})", w2); Cmd(w.board, c); st = StateOf(w.board);
        CHECK(st["waypoints"].Size() == 1 && st["jobs"][(size_t)0]["viaDump"].Size() == 1 && !st["jobs"][(size_t)0].Has("viaLoad"), "a waypoint deleted leaves the jobs: %s", st["jobs"].Dump().c_str());
        Board b3; CHECK(b3.LoadPlan(R"({"fleetBoardPlan":1,"nextId":3,"places":[{"id":1,"kind":"dump","name":"Dump 1","x":1,"z":2,"h":0}],"roads":[{"id":2,"name":"Road 1","oneLane":true,"pts":[[0,0],[9,9]]}],"jobs":[]})", &err), "an old plan loads: %s", err.c_str());
        CHECK(b3.PlanJson().find("entry") == std::string::npos && b3.PlanJson().find("exact") == std::string::npos && b3.PlanJson().find("waypoints") == std::string::npos, "and saves as it was");
    }
    std::vector<V2> in1 = {{-40, -30}, {-40, -5}, {0, 15}, {0, 40}};
    {   // forwards along an entry path, then out along an exit path
        sim::World w; auto& x = w.Add("hauler_2", {-120, -120}, 0); MWorld(w);
        int id = (int)Cmd(w.board, R"({"op":"place.set","kind":"park","x":0,"z":40,"h":0,"entry":[[-40,-30],[-40,-5],[0,15],[0,40]]})")["id"].Num(); char c[200];
        snprintf(c, sizeof c, R"({"op":"machine.goto","name":"hauler_2","place":%d})", id); Cmd(w.board, c);
        std::vector<V2> L = SmoothLine(in1, R * 1.15); bool on = false; double worst = 0, ms = -1;
        Run e = Drive(w, "hauler_2", 240, [&] { double a; double d = OffLine(L, x.p, &a); if (!on && Dist(x.p, L[0]) < 2) on = true; if (on && a > 0.5 && a < LineLen(L) - 1 && d > worst) { worst = d; if (getenv("FLEET_DBG")) printf("      worst %.2f at %.1f,%.1f along %.1f v %.1f\n", d, x.p.x, x.p.z, a, x.v); } ms = std::max(ms, w.board.Runs().at("hauler_2").path.manualS); });
        double off = Dist(x.p, {0, 40}), hd = std::fabs(Wrap(x.hf)) / DEG; printf("    forwards in: %s, %.2f m from the line at worst, at the mark %.2f m and %.1f deg off\n", RunName(e), worst, off, hd);
        CHECK(e == Run::Parked && on && ms >= 0, "drives to its start and along it (%s)", w.board.Runs().at("hauler_2").why.c_str());
        CHECK(worst < 1.0 && off < 1.5 && hd < 8, "follows it: %.2f m, %.2f m, %.1f deg", worst, off, hd);
        // out: forwards, a bend to the right, then on to a point
        snprintf(c, sizeof c, R"({"op":"place.set","id":%d,"exit":[[0,40],[0,60],[40,80]]})", id); CHECK(Cmd(w.board, c)["ok"].Bool(), "an exit path");
        Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":120,"z":0})");
        std::vector<V2> X = SmoothLine({{0, 40}, {0, 60}, {40, 80}}, R * 1.15); double worstX = 0, nearEnd = 1e9; bool left = false;
        e = Drive(w, "hauler_2", 240, [&] { double a; double d = OffLine(X, x.p, &a); nearEnd = std::min(nearEnd, Dist(x.p, X.back())); if (Dist(x.p, X.back()) < 2) left = true; if (!left) worstX = std::max(worstX, d); });
        printf("    out along its exit path: %.2f m from the line at worst, passes its end %.2f m off\n", worstX, nearEnd);
        CHECK(e == Run::Parked && worstX < 1.0 && nearEnd < 1.0, "leaves along it: %s %.2f %.2f", RunName(e), worstX, nearEnd);
    }
    {   // backing in along a drawn line (a tip), the planner's own way of backing in left out
        sim::World w; auto& x = w.Add("hauler_2", {60, 100}, 180); MWorld(w);
        int id = (int)Cmd(w.board, R"({"op":"place.set","kind":"dump","x":0,"z":0,"h":0,"entry":[[30,45],[0,25],[0,0]],"entryRev":true})")["id"].Num(); char c[200];
        snprintf(c, sizeof c, R"({"op":"machine.goto","name":"hauler_2","place":%d})", id); Cmd(w.board, c);
        std::vector<V2> L = SmoothLine({{30, 45}, {0, 25}, {0, 0}}, R * 1.15); double worst = 0, vmin = 0; bool backing = false; const Geometry G = x.G();
        Run e = Drive(w, "hauler_2", 300, [&] {
            V2 rear = x.p - Dir(x.hf) * G.lf - Dir(x.HR()) * G.lr; double a; double d = OffLine(L, rear, &a); vmin = std::min(vmin, x.v);
            if (w.board.Runs().at("hauler_2").backingIn) { backing = true; if (a > 3 && a < LineLen(L) - 1) worst = std::max(worst, d); } });
        double off = Dist(x.p, {0, 0}), hd = std::fabs(Wrap(x.hf)) / DEG; printf("    backs in: %s, back axle %.2f m from the line at worst, at the mark %.2f m and %.1f deg off\n", RunName(e), worst, off, hd);
        CHECK(e == Run::Parked && backing && vmin < -0.3, "backs along it");
        CHECK(worst < 1.2 && off < 1.5 && hd < 8, "follows it: %.2f m, %.2f m, %.1f deg", worst, off, hd);
        CHECK(mlog.find("once more") == std::string::npos, "straight in the first time");
        // and out backing along a drawn line, then on forwards
        snprintf(c, sizeof c, R"({"op":"place.set","id":%d,"exit":[[0,0],[0,-25],[20,-50]],"exitRev":true})", id); CHECK(Cmd(w.board, c)["ok"].Bool(), "a way out, backing");
        Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":100,"z":-120})");
        std::vector<V2> X = SmoothLine({{0, 0}, {0, -25}, {20, -50}}, R * 1.15); double worstX = 0, nearEnd = 1e9; bool out = false; vmin = 0;
        e = Drive(w, "hauler_2", 300, [&] { V2 rear = x.p - Dir(x.hf) * G.lf - Dir(x.HR()) * G.lr; double a; double d = OffLine(X, rear, &a); vmin = std::min(vmin, x.v);
            nearEnd = std::min(nearEnd, Dist(rear, X.back())); if (Dist(rear, X.back()) < 1.5) out = true; if (!out && a > 4 && a < LineLen(X) - 1) worstX = std::max(worstX, d); });
        printf("    backs out along its exit path: back axle %.2f m from the line at worst, passes its end %.2f m off, then %s\n", worstX, nearEnd, RunName(e));
        CHECK(e == Run::Parked && vmin < -0.3 && out && worstX < 1.2, "backs out along it, then goes on");
    }
    for (int mode = 0; mode < 2; mode++) {   // a job's way to the dump through two waypoints, in order, one more way found half way (0: a pond on its way; 1: W2 flooded a while, so it stands blocked and tries again)
        sim::World w; auto& x = w.Add("hauler_2", {0, 30}, 0); MWorld(w);
        int load = (int)Cmd(w.board, R"({"op":"place.set","kind":"load","x":0,"z":60,"h":0})")["id"].Num(), dump = (int)Cmd(w.board, R"({"op":"place.set","kind":"dump","x":0,"z":-60,"h":0})")["id"].Num();
        int w1 = (int)Cmd(w.board, R"({"op":"way.set","x":70,"z":20,"h":180})")["id"].Num(), w2 = (int)Cmd(w.board, R"({"op":"way.set","x":70,"z":-60})")["id"].Num();
        char c[300]; snprintf(c, sizeof c, R"({"op":"job.set","load":%d,"dump":%d,"addTruck":"hauler_2","viaDump":[%d,%d]})", load, dump, w1, w2); int job = (int)Cmd(w.board, c)["id"].Num();
        snprintf(c, sizeof c, R"({"op":"job.start","id":%d})", job); Cmd(w.board, c);
        for (int k = 0; k < 60 * 60 && w.board.Runs().at("hauler_2").st != Run::Loading; k++) w.Step(1.0 / 60);
        CHECK(w.board.Runs().at("hauler_2").st == Run::Loading, "at the load place");
        Cmd(w.board, R"({"op":"truck.send","name":"hauler_2"})");
        double n1 = 1e9, n2 = 1e9, t1 = -1, t2 = -1, h1 = 0, dryAt = -1; int visits1 = 0; bool in1 = false, flooded = false, blocked = false;
        for (int k = 0; k < 60 * 240 && w.board.Runs().at("hauler_2").st != Run::Tipping; k++) {
            w.Step(1.0 / 60); double d1 = Dist(x.p, {70, 20}), d2 = Dist(x.p, {70, -60});
            if (d1 < n1) { n1 = d1; t1 = w.t; h1 = x.hf; } if (d2 < n2) { n2 = d2; t2 = w.t; }
            blocked |= w.board.Runs().at("hauler_2").st == Run::Blocked;
            if (mode == 1 && flooded && dryAt < 0 && w.board.Runs().at("hauler_2").st == Run::Blocked) { dryAt = w.t; NavData d; d.grid = Land(400, Flat); w.board.SetNav(d); }
            if (d1 < 4 && !in1) visits1++; in1 = d1 < 4;
            if (!flooded && w.board.Runs().at("hauler_2").viaDone >= 1 && d1 > 12) {   // past W1: a pond appears on its way to W2
                flooded = true; NavData d; d.grid = mode ? Land(400, Flat, [](double X, double Z) { return std::hypot(X - 70, Z + 60) < 9 ? 3.0 : 0.0; }) : Land(400, Flat, [](double X, double Z) { return std::hypot(X - 70, Z + 25) < 7 ? 3.0 : 0.0; }); w.board.SetNav(d);
            }
        }
        printf("    %s: by W1 %.1f m (at %.0f s, facing %.0f deg), W2 %.1f m (at %.0f s), W1 %d time(s)%s\n", mode ? "W2 flooded a while" : "a pond on the way", n1, t1, Wrap(h1) / DEG, n2, t2, visits1, blocked ? ", stood blocked" : "");
        CHECK(w.board.Runs().at("hauler_2").st == Run::Tipping, "gets to the dump: %s", w.board.Runs().at("hauler_2").why.c_str());
        CHECK(n1 < 2.5 && n2 < 2.5 && t1 < t2 && visits1 == 1 && flooded, "through W1, then W2, W1 once only");
        CHECK(std::fabs(Wrap(h1 - PI)) < 20 * DEG, "facing the way W1 says as it passes: %.0f deg", Wrap(h1) / DEG);
        if (mode) CHECK(blocked && dryAt > 0, "it stood blocked, and went on from there");
        if (!mode) CHECK(mlog.find("the way changed") != std::string::npos || mlog.find("again to") != std::string::npos, "it did find a new way half way");
    }
    for (int exact = 0; exact < 2; exact++) {   // an exact road: on its line, whatever the wander; a plain one-lane road: its trips wander
        sim::World w; auto& x = w.Add("hauler_2", {-100, -140}, 0); MWorld(w);
        Cmd(w.board, R"({"op":"settings.set","settings":{"wander":1.2}})");
        Cmd(w.board, exact ? R"({"op":"road.set","pts":[[-100,-110],[-100,0],[-100,110]],"exact":true,"oneLane":false})" : R"({"op":"road.set","pts":[[-100,-110],[-100,0],[-100,110]],"oneLane":true})"); w.Step(1.0 / 60);
        double worstPath = 0, worstTrack = 0;
        for (int trip = 0; trip < 3; trip++) {
            Cmd(w.board, trip % 2 ? R"({"op":"machine.goto","name":"hauler_2","x":-100,"z":-140})" : R"({"op":"machine.goto","name":"hauler_2","x":-100,"z":140})");
            Drive(w, "hauler_2", 200, [&] { const Path& p = w.board.Runs().at("hauler_2").path; for (auto& t : p.pts) if (t.road && std::fabs(t.p.z) < 70) worstPath = std::max(worstPath, std::fabs(t.p.x + 100)); if (std::fabs(x.p.z) < 70) worstTrack = std::max(worstTrack, std::fabs(x.p.x + 100)); });
        }
        printf("    %s: its line %.2f m off the road's at most, the truck %.2f m\n", exact ? "exact road" : "plain road", worstPath, worstTrack);
        if (exact) CHECK(worstPath < 0.05 && worstTrack < 0.5, "an exact road is driven on its line");
        else CHECK(worstPath > 0.3, "(a plain road's line does wander: the test sees it)");
    }
    {   // a line too tight for this truck (the place's check is for a hauler; this one turns wider): its own way in, saying why
        sim::World w; auto& x = w.Add("hauler_2", {-60, -60}, 0); x.geomKnown = true; x.geom = Geometry{3.0, 4.5, 30 * DEG, 13}; MWorld(w);
        int id = (int)Cmd(w.board, R"({"op":"place.set","kind":"park","x":0,"z":40,"h":0,"entry":[[-10,30],[0,30],[0,40]]})")["id"].Num(); char c[200];
        snprintf(c, sizeof c, R"({"op":"machine.goto","name":"hauler_2","place":%d})", id); Cmd(w.board, c);
        double ms = -1; Run e = Drive(w, "hauler_2", 240, [&] { ms = std::max(ms, w.board.Runs().at("hauler_2").path.manualS); }); std::string why = w.board.Runs().at("hauler_2").why;
        CHECK(e == Run::Parked && ms < 0, "it gets there its own way (%s: %s)", RunName(e), why.c_str());
        CHECK(mlog.find("hauler_2: the drawn way in to Park 1 is too tight for it") != std::string::npos, "saying why: %s", mlog.c_str());
    }
}

// ---- editing roads (FLEET_ONLY=roadedit): a road cut in two at a point, two joined, names, a road copied from the game's
// ("from"). What refers to a road by its id (rolls, regrades, the road condition) goes with the part it is on
static Json RoadsOf(Board& b) { return StateOf(b)["roads"]; }
static void TestRoadEdit() {
    printf("editing roads: split, join, names, copied from the game\n");
    {   // the commands
        sim::World w; MWorld(w);
        Json r = Cmd(w.board, R"({"op":"road.set","pts":[[0,0],[0,100]],"oneLane":true,"exact":true})"); const int a = (int)r["id"].Num();
        CHECK(r["ok"].Bool() && RoadOf(w.board, a)["name"].Str() == "Road 1", "a road: %s", r.Dump().c_str());
        char c[300];
        snprintf(c, sizeof c, R"({"op":"road.split","id":%d,"x":2,"z":40})", a); r = Cmd(w.board, c); const int b = (int)r["id2"].Num();
        CHECK(r["ok"].Bool() && (int)r["id"].Num() == a && b > 0 && b != a, "split: %s", r.Dump().c_str());
        Json A = RoadOf(w.board, a), B = RoadOf(w.board, b);
        CHECK(A["pts"].Size() == 2 && A["pts"][1][(size_t)1].Num() == 40 && A["pts"][1][(size_t)0].Num() == 0 && B["pts"].Size() == 2 && B["pts"][(size_t)0][(size_t)1].Num() == 40 && B["pts"][1][(size_t)1].Num() == 100, "cut at the point of the line nearest: %s %s", A["pts"].Dump().c_str(), B["pts"].Dump().c_str());
        CHECK(A["name"].Str() == "Road 1" && B["name"].Str() == "Road 2" && B["oneLane"].Bool() && B["exact"].Bool() && A["exact"].Bool(), "the first part keeps it all, the second gets the next name and the same lanes: %s", B.Dump().c_str());
        snprintf(c, sizeof c, R"({"op":"road.split","id":%d,"x":0,"z":70,"name":"  Ramp  "})", b); r = Cmd(w.board, c); const int d = (int)r["id2"].Num();
        CHECK(r["ok"].Bool() && RoadOf(w.board, d)["name"].Str() == "Ramp", "a name for the new part, trimmed: %s", RoadOf(w.board, d)["name"].Str().c_str());
        // refused
        snprintf(c, sizeof c, R"({"op":"road.split","id":%d,"x":0,"z":2})", a); r = Cmd(w.board, c); CHECK(!r["ok"].Bool() && r["error"].Str().find("too near the road's end") != std::string::npos, "not 3 m from an end: %s", r["error"].Str().c_str());
        snprintf(c, sizeof c, R"({"op":"road.split","id":%d,"x":10,"z":20})", a); r = Cmd(w.board, c); CHECK(!r["ok"].Bool() && r["error"].Str().find("10.0 m from the road's line") != std::string::npos, "not far off the line: %s", r["error"].Str().c_str());
        CHECK(!Cmd(w.board, R"({"op":"road.split","id":999,"x":0,"z":20})")["ok"].Bool(), "no such road");
        snprintf(c, sizeof c, R"({"op":"road.join","id":%d,"id2":%d})", a, a); CHECK(!Cmd(w.board, c)["ok"].Bool(), "not to itself");
        Json far = Cmd(w.board, R"({"op":"road.set","pts":[[60,0],[100,0]]})"); const int f = (int)far["id"].Num();
        snprintf(c, sizeof c, R"({"op":"road.join","id":%d,"id2":%d})", a, f); r = Cmd(w.board, c);
        CHECK(!r["ok"].Bool() && r["error"].Str().find("60.0 m apart") != std::string::npos, "ends that do not meet: how far apart: %s", r["error"].Str().c_str());
        snprintf(c, sizeof c, R"({"op":"road.set","id":%d,"pts":[[0,0]]})", a); r = Cmd(w.board, c);
        CHECK(!r["ok"].Bool() && r["error"].Str().find("two points") != std::string::npos && RoadOf(w.board, a)["pts"].Size() == 2, "a road keeps two points at least: %s", r["error"].Str().c_str());
        CHECK(!Cmd(w.board, R"({"op":"road.set","pts":[[0,0]],"name":"x"})")["ok"].Bool() && RoadsOf(w.board).Size() == 4, "nothing made of a refused road");
        // names
        snprintf(c, sizeof c, R"({"op":"road.set","id":%d,"name":"   "})", a); r = Cmd(w.board, c); CHECK(!r["ok"].Bool() && RoadOf(w.board, a)["name"].Str() == "Road 1", "no empty name: %s", r["error"].Str().c_str());
        snprintf(c, sizeof c, R"({"op":"road.set","id":%d,"name":"Ramp"})", a); Cmd(w.board, c); CHECK(RoadOf(w.board, a)["name"].Str() == "Ramp (2)", "a name taken: %s", RoadOf(w.board, a)["name"].Str().c_str());
        snprintf(c, sizeof c, R"({"op":"road.set","id":%d,"name":"Ramp"})", f); Cmd(w.board, c); CHECK(RoadOf(w.board, f)["name"].Str() == "Ramp (3)", "and the next: %s", RoadOf(w.board, f)["name"].Str().c_str());
        snprintf(c, sizeof c, R"({"op":"road.set","id":%d,"name":"Ramp"})", d); Cmd(w.board, c); CHECK(RoadOf(w.board, d)["name"].Str() == "Ramp", "its own name is not taken");
        snprintf(c, sizeof c, R"({"op":"road.set","id":%d,"name":"%s"})", f, std::string(60, 'x').c_str()); Cmd(w.board, c); CHECK(RoadOf(w.board, f)["name"].Str() == std::string(40, 'x'), "40 at most");
        snprintf(c, sizeof c, R"({"op":"road.set","id":%d,"name":"%s"})", a, std::string(60, 'x').c_str()); Cmd(w.board, c); CHECK(RoadOf(w.board, a)["name"].Str() == std::string(36, 'x') + " (2)", "40 with its number: %s", RoadOf(w.board, a)["name"].Str().c_str());
        // joined again: one road, as it was
        snprintf(c, sizeof c, R"({"op":"road.join","id":%d,"id2":%d})", b, d); r = Cmd(w.board, c); CHECK(r["ok"].Bool() && (int)r["id"].Num() == b, "join: %s", r.Dump().c_str());
        snprintf(c, sizeof c, R"({"op":"road.join","id":%d,"id2":%d})", a, b); r = Cmd(w.board, c); CHECK(r["ok"].Bool(), "join: %s", r.Dump().c_str());
        Json roads = RoadsOf(w.board); A = RoadOf(w.board, a);
        CHECK(roads.Size() == 2 && RoadOf(w.board, b).t == Json::NUL && RoadOf(w.board, d).t == Json::NUL, "two roads left: %s", roads.Dump().c_str());
        CHECK(A["pts"].Size() == 4 && A["pts"][(size_t)0][(size_t)1].Num() == 0 && A["pts"][3][(size_t)1].Num() == 100 && A["exact"].Bool(), "the whole line again, its points where it was cut: %s", A["pts"].Dump().c_str());
        // the other way round: one that ends 3 m off this one's start, drawn towards it
        r = Cmd(w.board, R"({"op":"road.set","pts":[[0,-60],[0,-3]],"oneLane":false})"); const int g = (int)r["id"].Num();
        snprintf(c, sizeof c, R"({"op":"road.join","id":%d,"id2":%d})", g, a); r = Cmd(w.board, c); A = RoadOf(w.board, g);
        CHECK(r["ok"].Bool() && A["pts"].Size() == 6 && A["pts"][(size_t)0][(size_t)1].Num() == -60 && A["pts"][5][(size_t)1].Num() == 100 && !A["oneLane"].Bool(), "joined end to start, keeping id's settings: %s", A.Dump().c_str());
        r = Cmd(w.board, R"({"op":"road.set","pts":[[0,160],[0,101]]})"); const int h = (int)r["id"].Num();
        snprintf(c, sizeof c, R"({"op":"road.join","id":%d,"id2":%d})", g, h); r = Cmd(w.board, c); A = RoadOf(w.board, g);
        CHECK(r["ok"].Bool() && A["pts"].Size() == 8 && A["pts"][6][(size_t)1].Num() == 101 && A["pts"][7][(size_t)1].Num() == 160, "end to end: the other turned round, 1 m between them kept: %s", A["pts"].Dump().c_str());
    }
    {   // what refers to a road: rolls, regrades, the condition, wear
        sim::World w; MWorld(w);
        const int a = (int)Cmd(w.board, R"({"op":"road.set","pts":[[0,-80],[0,80]]})")["id"].Num(); char c[300];
        snprintf(c, sizeof c, R"({"op":"roll.set","roller":"r1","road":%d,"from":100,"to":150})", a); const int r1 = (int)Cmd(w.board, c)["id"].Num();
        snprintf(c, sizeof c, R"({"op":"roll.set","roller":"r2","road":%d,"from":10,"to":-1})", a); const int r2 = (int)Cmd(w.board, c)["id"].Num();
        snprintf(c, sizeof c, R"({"op":"regrade.set","machine":"d1","road":%d,"s0":20,"s1":50})", a); const int g1 = (int)Cmd(w.board, c)["id"].Num();
        for (int k = 0; k < 4 * 60; k++) w.Step(1.0 / 60);
        auto condIds = [&] { std::set<int> s; Json st = StateOf(w.board); for (size_t i = 0; i < st["roadCond"]["roads"].Size(); i++) s.insert((int)st["roadCond"]["roads"][i]["id"].Num()); return s; };
        CHECK(condIds() == std::set<int>{a}, "the road's condition is read");
        snprintf(c, sizeof c, R"({"op":"road.split","id":%d,"x":0,"z":0})", a); Json r = Cmd(w.board, c); const int b = (int)r["id2"].Num();
        auto job = [&](const char* arr, int id) { return Find(StateOf(w.board)[arr], id); };
        Json R1 = job("rolls", r1), R2 = job("rolls", r2), G1 = job("regrades", g1);
        CHECK((int)R1["road"].Num() == b && R1["from"].Num() == 20 && R1["to"].Num() == 70, "a roll on the second part: there, from its start: %s", R1.Dump().c_str());
        CHECK((int)R2["road"].Num() == b && R2["from"].Num() == 0 && R2["to"].Num() == -1, "one across the cut keeps its longer part: %s", R2.Dump().c_str());
        CHECK((int)G1["road"].Num() == a && G1["s0"].Num() == 20 && G1["s1"].Num() == 50, "a regrade on the first part stays: %s", G1.Dump().c_str());
        std::set<int> ids = condIds(); CHECK(!ids.count(a) && !ids.count(b), "the old reading is gone at once");
        for (int k = 0; k < 4 * 60; k++) w.Step(1.0 / 60);
        ids = condIds(); CHECK(ids == (std::set<int>{a, b}), "both parts read: %d ids", (int)ids.size());
        snprintf(c, sizeof c, R"({"op":"road.fix","road":%d,"how":"roll"})", b); r = Cmd(w.board, c); CHECK(r["error"].Str().find("no such road") == std::string::npos, "the new part can be fixed: %s", r.Dump().c_str());
        // joined back the other way round: the second part first
        snprintf(c, sizeof c, R"({"op":"road.join","id":%d,"id2":%d})", b, a); r = Cmd(w.board, c); CHECK(r["ok"].Bool(), "%s", r.Dump().c_str());
        R1 = job("rolls", r1); R2 = job("rolls", r2); G1 = job("regrades", g1);
        CHECK((int)R1["road"].Num() == b && R1["from"].Num() == 100 && R1["to"].Num() == 150, "the roll where it was on the line: %s", R1.Dump().c_str());
        CHECK((int)G1["road"].Num() == b && G1["s0"].Num() == 20 && G1["s1"].Num() == 50, "and the regrade: %s", G1.Dump().c_str());
        CHECK(RoadOf(w.board, b)["pts"][(size_t)0][(size_t)1].Num() == -80, "drawn from where the first was");
        for (int k = 0; k < 4 * 60; k++) w.Step(1.0 / 60);
        CHECK(condIds() == std::set<int>{b}, "one road's condition");
        Json st = StateOf(w.board); bool dangling = false;
        for (const char* arr : {"rolls", "regrades"}) for (size_t i = 0; i < st[arr].Size(); i++) if ((int)st[arr][i]["road"].Num() != b) dangling = true;
        CHECK(!dangling, "nothing refers to a road that is gone");
    }
    {   // a road copied from the game, and names: the plan file keeps them
        sim::World w; MWorld(w);
        { NavData d; d.grid = Land(400, Flat); d.roads = {{"stake:7", "Road 9", {{0, 0}, {0, 50}}}}; w.board.SetNav(d); w.Step(1.0 / 60); }
        Json gr = RoadOf(w.board, -1); CHECK(gr["src"].Str() == "game" && gr["key"].Str() == "stake:7", "a game road says its key: %s", gr.Dump().c_str());
        Json r = Cmd(w.board, (R"({"op":"road.set","pts":[[0,0],[0,50]],"name":"Haul in","oneLane":false,"from":")" + gr["key"].Str() + "\"}").c_str()); const int a = (int)r["id"].Num();
        CHECK(r["ok"].Bool() && RoadOf(w.board, a)["from"].Str() == "stake:7" && RoadOf(w.board, a)["src"].Str() == "board", "adopted: %s", RoadOf(w.board, a).Dump().c_str());
        char c[200]; snprintf(c, sizeof c, R"({"op":"road.split","id":%d,"x":0,"z":20})", a); const int b = (int)Cmd(w.board, c)["id2"].Num();
        CHECK(RoadOf(w.board, b)["from"].Str() == "stake:7", "both parts lie on the game's road");
        std::string plan = w.board.PlanJson(), err; Board b2; CHECK(b2.LoadPlan(plan, &err), "%s", err.c_str()); CHECK(b2.PlanJson() == plan, "round trip");
        Json p; Json::Parse(b2.PlanJson(), p); Json q = Find(p["roads"], a);
        CHECK(q["from"].Str() == "stake:7" && q["name"].Str() == "Haul in" && Find(p["roads"], b)["name"].Str() == "Road 1", "kept: %s", p["roads"].Dump().c_str());
        r = Cmd(w.board, R"({"op":"road.split","id":-1,"x":0,"z":20})"); CHECK(!r["ok"].Bool() && r["error"].Str().find("built in the game") != std::string::npos, "a game road is not split: %s", r["error"].Str().c_str());
        // joined: the copy's "from" stays when the road it goes onto has none
        r = Cmd(w.board, R"({"op":"road.set","pts":[[0,-30],[0,0]]})"); const int e = (int)r["id"].Num();
        snprintf(c, sizeof c, R"({"op":"road.join","id":%d,"id2":%d})", e, a); r = Cmd(w.board, c);
        CHECK(r["ok"].Bool() && RoadOf(w.board, e)["from"].Str() == "stake:7", "a join keeps the copy's from: %s", RoadOf(w.board, e).Dump().c_str());
    }
    {   // a game road copied onto the board: the copy is the road the trucks drive; deleted, the game's is back
        sim::World w; auto& x = w.Add("hauler_2", {2, -170}, 0); MWorld(w);
        { NavData d; d.grid = Land(400, Flat); d.roads = {{"stake:7", "Road 9", {{0, -150}, {0, 0}, {0, 150}}}}; w.board.SetNav(d); w.Step(1.0 / 60); }
        Cmd(w.board, R"({"op":"road.set","id":-1,"oneLane":true})"); w.Step(1.0 / 60);
        auto edges = [&](int road, bool oneLane) { int n = 0; for (auto& E : w.board.TheNet()->edges) if (E.road == road && (!oneLane || E.sec >= 0)) n++; return n; };
        CHECK(edges(0, true) > 0, "the game's road, one lane, is in the net");
        Json r = Cmd(w.board, R"({"op":"road.set","pts":[[0,-150],[0,0],[0,150]],"name":"Road 9","oneLane":false,"from":"stake:7"})"); const int a = (int)r["id"].Num(); w.Step(1.0 / 60);
        CHECK(RoadOf(w.board, a)["name"].Str() == "Road 9", "the copy takes the game road's name: %s", RoadOf(w.board, a)["name"].Str().c_str());
        int secs = 0; for (auto& E : w.board.TheNet()->edges) if (E.sec >= 0) secs++;
        CHECK(edges(0, false) == 0 && edges(1, false) > 0 && secs == 0, "the copy, two lanes, stands for it: %d edges of the game's, %d of the copy, %d one-lane", edges(0, false), edges(1, false), secs);
        CHECK(Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":0,"z":165})")["ok"].Bool(), "goto");
        bool held = false; Run e = Drive(w, "hauler_2", 240, [&] { if (!w.board.Runs().at("hauler_2").held.empty()) held = true; });
        CHECK(e == Run::Parked && Dist(x.p, {0, 165}) < 2 && !held, "driven as two lanes: %s, held a one-lane lock %d", RunName(e), held);
        for (int k = 0; k < 4 * 60; k++) w.Step(1.0 / 60);
        Json st = StateOf(w.board); bool gameRead = false; for (size_t i = 0; i < st["roadCond"]["roads"].Size(); i++) if ((int)st["roadCond"]["roads"][i]["id"].Num() == -1) gameRead = true;
        CHECK(!gameRead, "its condition is the copy's, not the game road's");
        char c[100]; snprintf(c, sizeof c, R"({"op":"road.del","id":%d})", a); Cmd(w.board, c); w.Step(1.0 / 60);
        CHECK(edges(0, true) > 0, "the copy deleted: the game's road is back, one lane");
    }
    {   // split, then driven: one lane on the first part, two on the second
        sim::World w; auto& x = w.Add("hauler_2", {2, -170}, 0); MWorld(w);
        const int a = (int)Cmd(w.board, R"({"op":"road.set","pts":[[0,-150],[0,-50],[0,50],[0,150]],"oneLane":true})")["id"].Num(); char c[200];
        snprintf(c, sizeof c, R"({"op":"road.split","id":%d,"x":1,"z":0})", a); const int b = (int)Cmd(w.board, c)["id2"].Num();
        snprintf(c, sizeof c, R"({"op":"road.set","id":%d,"oneLane":false})", b); Cmd(w.board, c); w.Step(1.0 / 60);
        Json A = RoadOf(w.board, a), B = RoadOf(w.board, b); bool oneA = A["secs"].Size() > 0, twoB = B["secs"].Size() > 0;
        for (size_t i = 0; i < A["secs"].Size(); i++) oneA = oneA && A["secs"][i].Num() >= 0;
        for (size_t i = 0; i < B["secs"].Size(); i++) twoB = twoB && B["secs"][i].Num() < 0;
        CHECK(oneA && twoB, "one-lane sections on the first part only: %s %s", A["secs"].Dump().c_str(), B["secs"].Dump().c_str());
        CHECK(Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":0,"z":165})")["ok"].Bool(), "goto");
        bool heldOnA = false, heldOnB = false, spansOnB = false;
        Run e = Drive(w, "hauler_2", 240, [&] {
            const TruckRun& t = w.board.Runs().at("hauler_2");
            if (x.p.z > -130 && x.p.z < -20 && !t.held.empty()) heldOnA = true;
            if (x.p.z > 20 && x.p.z < 140 && !t.held.empty()) heldOnB = true;
            for (auto& sp : t.path.spans) for (auto& q : t.path.pts) if (q.s > sp.s0 + 1 && q.s < sp.s1 - 1 && q.p.z > 3) spansOnB = true;
        });
        const Path& p = w.board.Runs().at("hauler_2").path; double on = 0; for (size_t i = 0; i + 1 < p.pts.size(); i++) if (p.pts[i].road) on += p.pts[i + 1].s - p.pts[i].s;
        printf("    %s, %.1f m from the goal, %.0f m, %.0f%% by road\n", RunName(e), Dist(x.p, {0, 165}), p.Length(), 100 * on / std::max(1.0, p.Length()));
        CHECK(e == Run::Parked && Dist(x.p, {0, 165}) < 2, "drives the whole way over both parts: %s %.1f m off", RunName(e), Dist(x.p, {0, 165}));
        CHECK(on > 0.8 * p.Length(), "by road: %.0f of %.0f m", on, p.Length());
        CHECK(heldOnA && !heldOnB && !spansOnB, "the one-lane lock on the first part only (held on it %d, on the second %d, spans there %d)", heldOnA, heldOnB, spansOnB);
    }
}

// ---- a drawn way in or out too tight for one truck (FLEET_ONLY=tight): live, a big hauler (min turn 8.6 m) was "blocked: cannot get
// to Load 2: its entry path: the bend at point 5 is too tight" while the smaller ones drove it. The big one now comes (and leaves) its
// own way, said once in the log and on the place's card; the small ones still drive the drawn ways
// a drawn way out that the ground no longer lets it drive (live 18 Dec: the loader dug by Load 1's way out, and a loaded truck stood
// blocked on the load spot, the whole job behind it): it comes its own way, and says why
static void TestExitPathGoneBad() {
    printf("a drawn way out the ground no longer allows: its own way, not blocked\n");
    sim::World w; w.Add("hauler_2", {0, 0}, 0); MWorld(w);
    int load = (int)Cmd(w.board, R"({"op":"place.set","kind":"load","x":0,"z":40,"h":0,"exit":[[0,40],[0,60],[0,90]]})")["id"].Num();
    int dump = (int)Cmd(w.board, R"({"op":"place.set","kind":"dump","x":0,"z":170,"h":0})")["id"].Num();
    char c[200]; snprintf(c, sizeof c, R"({"op":"job.set","load":%d,"dump":%d,"addTruck":"hauler_2"})", load, dump); int job = (int)Cmd(w.board, c)["id"].Num();
    snprintf(c, sizeof c, R"({"op":"job.start","id":%d})", job); Cmd(w.board, c);
    for (int k = 0; k < 120 * 60 && w.board.Runs().at("hauler_2").st != Run::Loading; k++) w.Step(1.0 / 60);
    CHECK(w.board.Runs().at("hauler_2").st == Run::Loading, "at the load place");
    { NavData d; d.grid = Land(400, Flat, [](double X, double Z) { return std::fabs(X) < 4 && Z > 62 && Z < 70 ? 1.5 : 0.0; }); w.board.SetNav(d); w.Step(1.0 / 60); }   // dug out: a hole full of water across the drawn way out
    w.Find("hauler_2")->kg = 12000; Cmd(w.board, R"({"op":"truck.send","name":"hauler_2"})");
    bool blocked = false, tipped = false; std::string why;
    for (int k = 0; k < 240 * 60 && !tipped; k++) { w.Step(1.0 / 60); const TruckRun& t = w.board.Runs().at("hauler_2"); if (t.st == Run::Blocked) { blocked = true; why = t.why; } tipped = t.st == Run::Tipping; }
    printf("    blocked %s, tipped %s%s%s\n", blocked ? "yes" : "no", tipped ? "yes" : "no", why.empty() ? "" : ": ", why.c_str());
    CHECK(!blocked && tipped, "never blocked, on to the dump: %s", why.c_str());
    CHECK(mlog.find("the drawn way out of Load 1 cannot be driven by it") != std::string::npos, "said why: %s", mlog.c_str());
}
static void TestTightWayIn() {
    printf("a drawn way in and out too tight for one truck: it goes its own way, the others the drawn one\n");
    sim::World w;
    w.Add("hauler_2", {40, -40}, 0); w.Add("hauler_3", {55, -40}, 0);
    { auto& big = w.Add("hauler_big", {25, -40}, 0); big.geomKnown = true; big.geom = GeometryOf(Kind::Hauler); big.geom.lr = 4.7; big.geom.gmax = 45 * DEG; }
    MWorld(w);
    Obs bo; bo.kind = Kind::Hauler; bo.geomKnown = true; bo.lf = 1.9; bo.lr = 4.7; bo.maxSteer = 45 * DEG;
    const double rBig = PlanRadius(bo) / 1.15, rSmall = TurnRadius(GeometryOf(Kind::Hauler), Obs::Steer::Hinge);
    // the way in: on 52 deg to the left 7.5 m before the last stretch (room for a turn of 7.7 m), and out: 52 deg to the right
    const V2 din{-std::sin(52 * DEG), std::cos(52 * DEG)}, dout{std::sin(52 * DEG), std::cos(52 * DEG)};
    const V2 p3{0, 20}, p2 = p3 - din * 7.5, p1 = p3 - din * 30, q2{0, 55}, q3 = q2 + dout * 7.5, q4 = q2 + dout * 30;
    char c[600];
    snprintf(c, sizeof c, R"({"op":"place.set","kind":"load","x":0,"z":40,"h":0,"entry":[[%.2f,%.2f],[%.2f,%.2f],[0,20],[0,40]],"exit":[[0,40],[0,55],[%.2f,%.2f],[%.2f,%.2f]]})", p1.x, p1.z, p2.x, p2.z, q3.x, q3.z, q4.x, q4.z);
    Json r = Cmd(w.board, c); CHECK(r["ok"].Bool(), "a way in and out the small trucks can drive: %s", r.Dump().c_str()); const int load = (int)r["id"].Num();
    printf("    the bends: room for %.1f m; small trucks %.1f m, the big one %.1f m\n", 3.75 / std::tan(26 * DEG), rSmall, rBig);
    const int dump = (int)Cmd(w.board, R"({"op":"place.set","kind":"dump","x":0,"z":160,"h":0})")["id"].Num();
    snprintf(c, sizeof c, R"({"op":"job.set","load":%d,"dump":%d,"addTruck":"hauler_2"})", load, dump); const int job = (int)Cmd(w.board, c)["id"].Num();
    for (const char* t : {"hauler_3", "hauler_big"}) { snprintf(c, sizeof c, R"({"op":"job.set","id":%d,"addTruck":"%s"})", job, t); Cmd(w.board, c); }
    snprintf(c, sizeof c, R"({"op":"job.start","id":%d})", job); Cmd(w.board, c);
    const std::vector<std::string> names{"hauler_2", "hauler_3", "hauler_big"};
    std::map<std::string, double> ms, loadedAt, nearQ4; std::map<std::string, bool> loaded, tipped; std::map<std::string, Run> was;
    for (auto& n : names) { ms[n] = -1; loadedAt[n] = -1; nearQ4[n] = 1e9; }
    for (int k = 0; k < 900 * 60; k++) {
        w.Step(1.0 / 60);
        bool all = true;
        for (auto& n : names) {
            const TruckRun& t = w.board.Runs().at(n); auto* x = w.Find(n);
            if (t.st == Run::ToLoad) ms[n] = std::max(ms[n], t.path.manualS);
            if (t.st == Run::Loading && !loaded[n]) { if (loadedAt[n] < 0) loadedAt[n] = w.t; if (w.t - loadedAt[n] > 3) { x->kg = 12000; snprintf(c, sizeof c, R"({"op":"truck.send","name":"%s"})", n.c_str()); Cmd(w.board, c); loaded[n] = true; } }
            if (loaded[n] && t.st == Run::ToDump) nearQ4[n] = std::min(nearQ4[n], Dist(x->p, q4));
            if (loaded[n] && t.st == Run::Tipping) tipped[n] = true;
            if (getenv("FLEET_DBG") && was[n] != t.st) { printf("      [%.0f] %s %s %s\n", w.t, n.c_str(), RunName(t.st), t.why.c_str()); was[n] = t.st; }
            all = all && tipped[n];
        }
        if (all) break;
    }
    for (auto& n : names) printf("    %s: on the drawn way in %s, loaded %s, tipped %s, %.1f m from the end of the drawn way out at nearest\n", n.c_str(), ms[n] >= 0 ? "yes" : "no", loaded[n] ? "yes" : "no", tipped[n] ? "yes" : "no", nearQ4[n]);
    CHECK(loaded["hauler_big"] && tipped["hauler_big"], "the big truck gets to the load place, is loaded and tips (%s)", w.board.Runs().at("hauler_big").why.c_str());
    CHECK(ms["hauler_big"] < 0, "it came its own way in, not the drawn one");
    CHECK(loaded["hauler_2"] && loaded["hauler_3"] && ms["hauler_2"] >= 0 && ms["hauler_3"] >= 0, "the small trucks drive the drawn way in (%.0f, %.0f)", ms["hauler_2"], ms["hauler_3"]);
    CHECK(nearQ4["hauler_2"] < 1.5 && nearQ4["hauler_3"] < 1.5, "and the drawn way out (%.1f m, %.1f m)", nearQ4["hauler_2"], nearQ4["hauler_3"]);
    CHECK(nearQ4["hauler_big"] > 3, "the big one leaves its own way (%.1f m)", nearQ4["hauler_big"]);
    auto count = [&](const std::string& s) { int n = 0; for (size_t at = mlog.find(s); at != std::string::npos; at = mlog.find(s, at + 1)) n++; return n; };
    snprintf(c, sizeof c, "hauler_big: the drawn way in to Load 1 is too tight for it (7.7 m, needs %.1f m): comes its own way", rBig);
    CHECK(count(c) == 1, "said once in the log: '%s' (%d times)\n%s", c, count(c), mlog.c_str());
    CHECK(count("hauler_big: the drawn way out of Load 1 is too tight for it") == 1, "and its way out, once");
    CHECK(count("hauler_2: the drawn way") == 0 && count("hauler_3: the drawn way") == 0 && count("cannot get to") == 0, "nothing for the small ones, nobody blocked");
    Json st = StateOf(w.board), pw; for (size_t i = 0; i < st["places"].Size(); i++) if ((int)st["places"][i]["id"].Num() == load) pw = st["places"][i]["pathWarn"];
    std::string ws = pw.Dump(); snprintf(c, sizeof c, "entry path: the way in is too tight for hauler_big (7.7 m, needs %.1f m): it comes its own way in. Move point 3 out or delete it", rBig);
    CHECK(ws.find(c) != std::string::npos && ws.find("exit path: the way out is too tight for hauler_big") != std::string::npos, "the place's card says so: %s", ws.c_str());
    CHECK(ws.find("hauler_2") == std::string::npos && ws.find("hauler_3") == std::string::npos, "not for the small ones");
}

// a job's route drawn whole (manual.cpp): its trucks drive it as drawn both ways, not the planner's shorter way; one lane, so two
// never meet nose to nose on it; ground nothing can drive under it: the planner's way, said in the log; the plan file keeps it
// (FLEET_ONLY=route)
static void TestJobRoutes() {
    printf("a job's route drawn whole\n");
    {   // the commands, and the plan file
        sim::World w; MWorld(w);
        int load = (int)Cmd(w.board, R"({"op":"place.set","kind":"load","x":0,"z":60,"h":0})")["id"].Num(), dump = (int)Cmd(w.board, R"({"op":"place.set","kind":"dump","x":0,"z":-60,"h":0})")["id"].Num();
        char c[400]; snprintf(c, sizeof c, R"({"op":"job.set","load":%d,"dump":%d})", load, dump); int job = (int)Cmd(w.board, c)["id"].Num();
        snprintf(c, sizeof c, R"({"op":"job.set","id":%d,"route":{"toDump":[[0,0]]}})", job); Json r = Cmd(w.board, c);
        CHECK(!r["ok"].Bool() && r["error"].Str().find("two points") != std::string::npos, "one point is no route: %s", r["error"].Str().c_str());
        snprintf(c, sizeof c, R"({"op":"job.set","id":%d,"route":{"toDump":[[0,0],[0,40],[3,41]]}})", job); r = Cmd(w.board, c);
        CHECK(!r["ok"].Bool() && r["error"].Str().find("too tight") != std::string::npos, "a bend no truck makes is refused: %s", r["error"].Str().c_str());
        snprintf(c, sizeof c, R"({"op":"job.set","id":%d,"route":[1,2]})", job); CHECK(!Cmd(w.board, c)["ok"].Bool(), "a route is an object");
        snprintf(c, sizeof c, R"({"op":"job.set","id":%d,"route":{"toDump":[[30,60],[80,40],[80,-40],[30,-60]],"toLoad":[[30,-60],[60,-80]],"twoLane":true}})", job); r = Cmd(w.board, c);
        CHECK(r["ok"].Bool(), "a route: %s", r.Dump().c_str());
        snprintf(c, sizeof c, R"({"op":"job.set","id":%d,"route":{"toLoad":null,"both":true}})", job); Cmd(w.board, c);
        Json j = StateOf(w.board)["jobs"][(size_t)0];
        CHECK(j["route"]["toDump"].Size() == 4 && !j["route"].Has("toLoad") && j["route"]["both"].Bool() && j["route"]["twoLane"].Bool() && j.Has("routeWarn"), "the keys given are set, the rest kept: %s", j.Dump().c_str());
        std::string plan = w.board.PlanJson(), err; Board b2; CHECK(b2.LoadPlan(plan, &err), "%s", err.c_str()); CHECK(b2.PlanJson() == plan && plan.find("\"route\"") != std::string::npos, "the plan file keeps it: %s", plan.c_str());
        CHECK(plan.find("routeWarn") == std::string::npos, "(its warnings are not saved)");
        snprintf(c, sizeof c, R"({"op":"job.set","id":%d,"route":null})", job); Cmd(w.board, c);
        CHECK(!StateOf(w.board)["jobs"][(size_t)0].Has("route") && w.board.PlanJson().find("\"route\"") == std::string::npos, "null: no route");
    }
    // a hauling job: loader at (0,-8) digging north, a tip 150 m south. Its route swings 90 m east; the planner's way is straight
    for (int mode = 0; mode < 4; mode++) { if (getenv("FLEET_MODE") && atoi(getenv("FLEET_MODE")) != mode) continue;   // 0: one lane, the same way both ways, two trucks; 1: two lanes, the same; 2: one truck, each way its own line; 3: a pond on it
        const char* name[] = {"one lane, both ways, two trucks", "two lanes, both ways, two trucks", "a line each way, one truck", "a pond on it"};
        sim::World w; w.board.PlanOnOwnThread(false); w.Add("large_loader_2", {0, -8}, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_2"});
        const int nt = mode == 0 || mode == 1 ? 2 : 1;
        w.Add("hauler_2", {-25, -60}, 0); if (nt > 1) w.Add("hauler_3", {-25, -80}, 0);   // (off the drawn lines)
        NavData d; d.grid = mode == 3 ? Land(500, Flat, [](double X, double Z) { return std::hypot(X - 90, Z + 85) < 9 ? 3.0 : 0.0; }) : Land(500, Flat); w.board.SetNav(d);
        w.Step(1.0 / 60); mlog.clear(); mW = &w; w.board.SetLog([](const char* s) { mlog += s; mlog += "\n"; if (getenv("FLEET_LOG")) printf("      [%.0f] %s\n", mW->t, s); });
        int job = (int)Cmd(w.board, R"({"op":"dig.here","loader":"large_loader_2","x":0,"z":0,"h":0})")["job"].Num(), dump = (int)Cmd(w.board, R"({"op":"place.set","kind":"dump","x":-10,"z":-160,"h":0})")["id"].Num();
        const std::vector<V2> there = {{30, -20}, {90, -55}, {90, -115}, {30, -150}}, back = {{-40, -150}, {-90, -115}, {-90, -55}, {-30, -20}};
        auto pts = [](const std::vector<V2>& l) { std::string o = "["; for (auto& p : l) { char b[40]; snprintf(b, sizeof b, "%s[%.0f,%.0f]", o.size() > 1 ? "," : "", p.x, p.z); o += b; } return o + "]"; };
        std::string rt = mode == 2 ? "{\"toDump\":" + pts(there) + ",\"toLoad\":" + pts(back) + "}" : "{\"toDump\":" + pts(there) + ",\"both\":true" + (mode == 1 ? ",\"twoLane\":true" : "") + "}";
        char c[600]; snprintf(c, sizeof c, R"({"op":"job.set","id":%d,"dump":%d,"trucks":[%s],"route":%s})", job, dump, nt > 1 ? "\"hauler_2\",\"hauler_3\"" : "\"hauler_2\"", rt.c_str());
        CHECK(Cmd(w.board, c)["ok"].Bool(), "%s: set", name[mode]);
        snprintf(c, sizeof c, R"({"op":"job.start","id":%d})", job); CHECK(Cmd(w.board, c)["ok"].Bool(), "start");
        // per truck and leg: how close it came to the far side of the route (east: (90,-85); mode 2's way back: (-90,-85))
        std::map<std::string, std::pair<int, int>> legsOn;   // legs that passed the route's far side, legs driven
        std::map<std::string, Run> lastSt; std::map<std::string, double> nearE, nearW;
        int conflicts = 0, spansBad = 0, spansGood = 0; double clear = 1e9, minEast = 1e9; std::string near;
        auto onRoute = [&](V2 p, double h, int& dir) {   // within 4 m of its middle part, and which way along it
            for (size_t i = 0; i + 1 < there.size(); i++) { V2 a = there[i], b = there[i + 1]; double t = SegT(a, b, p); if (Dist(p, a + (b - a) * t) > 4.5) continue; if (Dist(p, there.front()) < 15 || Dist(p, there.back()) < 15) return false; dir = Dot(Dir(h), b - a) > 0 ? 1 : -1; return true; }
            return false;
        };
        const int ticks = 60 * 60 * (mode == 3 ? 8 : 22);
        for (int k = 0; k < ticks; k++) {
            w.Step(1.0 / 60);
            for (auto& kv : w.board.Runs()) {
                const TruckRun& r = kv.second; auto* x = w.Find(kv.first); if (!x) continue;
                Run st = r.st == Run::Blocked ? r.resume : r.st;
                if (st == Run::ToDump || st == Run::ToLoad) { minEast = std::min(minEast, Dist(x->p, {90, -85})); nearE[kv.first] = std::min(nearE.count(kv.first) ? nearE[kv.first] : 1e9, Dist(x->p, {90, -85})); nearW[kv.first] = std::min(nearW.count(kv.first) ? nearW[kv.first] : 1e9, Dist(x->p, {-90, -85})); }
                if (lastSt.count(kv.first) && lastSt[kv.first] != st && (lastSt[kv.first] == Run::ToDump || lastSt[kv.first] == Run::ToLoad)) {   // a leg ended
                    const bool toDump = lastSt[kv.first] == Run::ToDump; double n = mode == 2 && !toDump ? nearW[kv.first] : nearE[kv.first];
                    auto& lo = legsOn[kv.first]; lo.second++; if (n < 6) lo.first++;
                    if (getenv("FLEET_DBG")) printf("      [%.0f] %s: %s leg ended, %.1f m from the route's far side\n", w.t, kv.first.c_str(), toDump ? "to-dump" : "to-load", n);
                    nearE[kv.first] = nearW[kv.first] = 1e9;
                }
                lastSt[kv.first] = st;
                if (k % 30 == 0 && r.path.routeS1 > r.path.routeS0 + 40 && mode != 1) {   // one span over the drawn stretch (its middle), entered by an end
                    bool ok = false; for (auto& sp : r.path.spans) if (sp.s0 <= r.path.routeS0 + 15 && sp.s1 >= r.path.routeS1 - 15 && sp.entry >= 0) ok = true;
                    if (ok) spansGood++; else { if (!spansBad && getenv("FLEET_DBG")) { if (const Net* N = w.board.TheNet()) for (size_t q = 0; q < N->nodes.size(); q++) if (N->nodes[q].edges.size() != 2 && !N->nodes[q].edges.empty()) printf("      node %d at %.0f,%.0f: %d edges\n", (int)q, N->nodes[q].p.x, N->nodes[q].p.z, (int)N->nodes[q].edges.size()); printf("      path start %.0f,%.0f route start %.0f,%.0f\n", r.path.pts[0].p.x, r.path.pts[0].p.z, r.path.At(r.path.routeS0).x, r.path.At(r.path.routeS0).z); printf("      spans of %s (route %.0f-%.0f):", kv.first.c_str(), r.path.routeS0, r.path.routeS1); for (auto& sp : r.path.spans) printf(" sec %d in %d %.0f-%.0f;", sp.sec, sp.entry, sp.s0, sp.s1); printf("\n"); } spansBad++; }
                }
            }
            if (k % 6) continue;
            std::string who; double cl = w.MinClearance(&who); if (cl < clear) { clear = cl; near = who + " at " + std::to_string((int)w.t) + " s"; }
            int fwd = 0, bk = 0; for (auto& x : w.m) if (x.kind == Kind::Hauler) { int dd; if (std::fabs(x.v) > 0.2 && onRoute(x.p, x.hf, dd)) (dd > 0 ? fwd : bk)++; }
            if (fwd && bk) { if (getenv("FLEET_DBG") && conflicts % 40 == 0) for (auto& kv : w.board.Runs()) { auto* x = w.Find(kv.first); printf("      [%.0f] conflict: %s %s at %.0f,%.0f v %.1f s %.0f/%.0f route %.0f-%.0f held %d spans %d why %s\n", w.t, kv.first.c_str(), RunName(kv.second.st), x->p.x, x->p.z, x->v, kv.second.s, kv.second.path.Length(), kv.second.path.routeS0, kv.second.path.routeS1, (int)kv.second.held.size(), (int)kv.second.path.spans.size(), kv.second.why.c_str()); } conflicts++; }
        }
        int loads = 0, on = 0, legs = 0; double lane = 0; for (auto& kv : w.board.Runs()) { loads += kv.second.loads; lane += kv.second.tWaitLane; }
        for (auto& kv : legsOn) { on += kv.second.first; legs += kv.second.second; }
        printf("    %s: %d loads, %d of %d legs along the route, %d times both ways on it at once, spans over it %d good %d not, closest %.2f m (%s), %.0f s waiting for a lane\n", name[mode], loads, on, legs, conflicts, spansGood, spansBad, clear, near.c_str(), lane);
        if (mode == 3) {
            CHECK(Logged(w.board, "leaves the drawn route of") && loads >= 2, "%s: the planner's way instead, said in the log, and loads go on (%d, %.0f m)", name[mode], loads, minEast);
            continue;
        }
        CHECK(loads >= (nt > 1 ? 8 : 4) && legs >= 2 * loads - 2 && on >= legs - nt, "%s: the trucks drive the drawn route, both ways, loads go on", name[mode]);
        CHECK(clear > 0.4, "%s: never touch: %.2f %s", name[mode], clear, near.c_str());
        if (mode == 0) CHECK(conflicts == 0 && lane > 1, "%s: one lane: never both ways on it at once (%d), one waits its turn (%.0f s)", name[mode], conflicts, lane);
        if (mode == 1) CHECK(conflicts > 0, "%s: two lanes: they pass on it (%d)", name[mode], conflicts);
        if (mode != 1) CHECK(spansGood > 0 && spansBad == 0, "%s: its one-lane section covers the drawn stretch (%d, %d)", name[mode], spansGood, spansBad);
    }
}

// ---- ore first (board_site.cpp): the ground's material says where the ore is; the board digs it rather than dirt
static std::shared_ptr<OreGrid> OreLand(int n, std::function<double(double, double)> ore, double y = 0) {   // ore: m of rusty_ore on top there (0: dirt)
    auto g = std::make_shared<OreGrid>(); g->w = g->h = n; g->step = 1; g->x0 = g->z0 = -n / 2.0; g->mats = {"dirt", "rusty_ore", "rock"};
    for (int z = 0; z < n; z++) for (int x = 0; x < n; x++) { double t = ore(g->x0 + x, g->z0 + z); g->ore.push_back((float)t); g->top.push_back(t > 0 ? 1 : 0); g->y.push_back((float)y); }
    return g;
}
static void TestOreNames() {
    printf("ore first: what counts as ore\n");
    for (const char* m : {"rusty_ore", "rusty_ore_2", "blue_ore_2", "quartz", "quartz_gravel"}) CHECK(IsOre(m), "%s is ore", m);
    for (const char* m : {"rock", "gravel", "asphalt", "concrete", "roadmix", "sand", "ice", "snow", "dirt", "duff", ""}) CHECK(!IsOre(m), "%s is not ore", m);
}
static void TestOreSite() {
    printf("ore first: an ore site passes over its points with no ore on top\n");
    for (int mode = 0; mode < 4; mode++) {   // 0: ore over the middle point only; 1: no ore anywhere (dug as drawn); 2: ore first turned off; 3: as 0, with a grade under the ore
        Board b; b.PlanOnOwnThread(false);
        double oreX = 1e9, oreT = 1.2, skin = 0;   // the ore: over the cell of the point at x = oreX, its bottom at 3.8 m; skin: dug to its bottom, some ore left on half of it
        auto inOre = [&](double x, double z) { return mode != 1 && std::fabs(x - oreX) < 2.5 && z >= 0 && z <= 6; };
        auto land = [&] {
            NavData d; d.grid = Land(120, [&](double x, double z) { return mode != 1 && std::fabs(x - oreX) <= 3.01 && z >= 0 && z <= 6 ? 3.8 + oreT + skin : 5.0; });   // (the loader digs its whole cell)
            d.ore = OreLand(120, [&](double x, double z) { return inOre(x, z) ? (skin > 0 ? ((int)std::floor(x) + (int)std::floor(z)) % 2 ? skin : 0.0 : oreT) : 0.0; });
            auto o = std::const_pointer_cast<OreGrid>(d.ore); for (size_t i = 0; i < o->y.size(); i++) o->y[i] = d.grid->y[i];
            b.SetNav(d);
        };
        Snapshot sn; double t = 1; auto tick = [&] { sn.t = t += 0.1; b.Tick(sn); };
        if (mode == 2) Cmd(b, R"({"op":"settings.set","settings":{"oreFirst":false}})");
        land(); tick();
        Json r = Cmd(b, R"({"op":"site.set","pts":[[-9,0],[9,0],[9,6],[-9,6]],"h":0,"step":6,"depth":1.5,"loads":50})");
        int site = (int)r["id"].Num(); Json st = SiteOf(b, site);
        CHECK(st["cells"].Size() == 3, "3 points (%d)", (int)st["cells"].Size());
        if (st["cells"].Size() != 3) continue;
        oreX = st["cells"][(size_t)1][(size_t)0].Num(); land();
        Json j = Cmd(b, (R"({"op":"job.set","loader":"large_loader_2","site":)" + std::to_string(site) + "}").c_str());
        CHECK(j["ok"].Bool(), "%s", j.Dump().c_str());
        if (mode == 3) CHECK(Cmd(b, (R"({"op":"site.set","id":)" + std::to_string(site) + R"(,"grade":-5})").c_str())["ok"].Bool(), "grade");
        tick(); tick(); st = SiteOf(b, site);
        if (mode == 3) {
            FleetLoaderOrder o; CHECK(b.LoaderOrder("large_loader_2", &o) && std::fabs(o.dig_x - oreX) < 1e-6 && o.has_grade && std::fabs(o.grade_y - 3.8) < 1e-6, "the grade (-5) is not cut below the ore's bottom: %.2f", o.grade_y);
            oreT = 0; skin = 0.1; land(); tick(); tick(); st = SiteOf(b, site);   // down to the ore's bottom, ore left in patches over half of it
            CHECK(st["cur"].Num() == 3 && st["done"].Str() == "111", "dug down to the ore's bottom: on (cur %d, %s)", (int)st["cur"].Num(), st["done"].Str().c_str());
        } else if (mode == 0) {
            CHECK(st["cur"].Num() == 1 && st["done"].Str() == "100", "the first point has no ore on top: passed over (cur %d, %s)", (int)st["cur"].Num(), st["done"].Str().c_str());
            FleetLoaderOrder o; CHECK(b.LoaderOrder("large_loader_2", &o) && std::fabs(o.dig_x - oreX) < 1e-6, "the loader digs at the ore");
            oreT = 0.5; land(); tick(); CHECK(SiteOf(b, site)["cur"].Num() == 1, "ore still on top: it stays");
            oreT = 0; land(); tick(); st = SiteOf(b, site);   // dug out: done, and the last one (no ore) is passed over too
            CHECK(st["cur"].Num() == 3 && st["done"].Str() == "111", "the ore is dug out: the site is done (cur %d, %s)", (int)st["cur"].Num(), st["done"].Str().c_str());
        } else CHECK(st["cur"].Num() == 0 && st["done"].Str() == "000", "%s: dug as drawn (cur %d, %s)", mode == 1 ? "no ore anywhere" : "ore first off", (int)st["cur"].Num(), st["done"].Str().c_str());
    }
}
static void TestOreDigPlace() {
    printf("ore first: a job's dig place on dirt stays; the card says where the ore is\n");
    struct Case { const char* what; double x0, x1; bool on, start; };
    for (Case c : {Case{"ore 12 m to the side", 10, 16, true, true}, Case{"ore 40 m away", 40, 46, true, true}, Case{"ore first off", 10, 16, false, true}, Case{"not started", 10, 16, true, false}, Case{"ore where the trucks stand", -3, 3, true, true}}) {
        Board b; b.PlanOnOwnThread(false);
        bool behind = c.x0 < 0;   // the last: the ore lies about the load spot, 12 to 22 m back
        NavData d; d.grid = Land(200, Flat); d.ore = OreLand(200, [&](double x, double z) { return x >= c.x0 && x <= c.x1 && (behind ? z >= -22 && z <= -12 : z >= 0 && z <= 10) ? 1.5 : 0.0; }); b.SetNav(d);
        if (!c.on) Cmd(b, R"({"op":"settings.set","settings":{"oreFirst":false}})");
        Snapshot sn; double t = 1; auto tick = [&] { sn.t = t += 3; b.Tick(sn); };
        Json r = Cmd(b, R"({"op":"dig.here","loader":"large_loader_2","x":0,"z":0,"h":0,"grade":-5})");
        int job = (int)r["job"].Num(); char buf[200];
        int dump = (int)Cmd(b, R"({"op":"place.set","kind":"dump","x":-100,"z":0,"h":0})")["id"].Num();
        snprintf(buf, sizeof buf, R"({"op":"job.set","id":%d,"dump":%d,"addTruck":"hauler_2"})", job, dump); Cmd(b, buf);
        if (c.start) { snprintf(buf, sizeof buf, R"({"op":"job.start","id":%d})", job); CHECK(Cmd(b, buf)["ok"].Bool(), "start"); }
        for (int k = 0; k < 4; k++) tick();
        FleetLoaderOrder o; b.LoaderOrder("large_loader_2", &o);
        Json js = StateOf(b)["jobs"][(size_t)0]; std::string note = js["oreNote"].Str();
        bool moved = Dist({o.dig_x, o.dig_z}, {0, 0}) > 1;
        if (!strcmp(c.what, "ore 12 m to the side")) {
            CHECK(!moved, "%s: it stays where it was put (dig at %.1f, %.1f)", c.what, o.dig_x, o.dig_z);
            CHECK(note.find("digging dirt") == 0 && note.find("rusty_ore") != std::string::npos && note.find("move the dig place there") != std::string::npos, "the card says where the ore is: %s", note.c_str());
            CHECK(o.has_grade && o.grade_y == -5, "on dirt: the grade as set (%.2f)", o.grade_y);
            for (int k = 0; k < 20; k++) tick();   // a minute on: still not moved
            b.LoaderOrder("large_loader_2", &o);
            CHECK(Dist({o.dig_x, o.dig_z}, {0, 0}) < 1e-6 && !Logged(b, " m onto "), "a minute on, it still stays (%.1f, %.1f)", o.dig_x, o.dig_z);
            // moved by hand away from the ore: it stays, and says there is none near
            snprintf(buf, sizeof buf, R"({"op":"place.set","id":%d,"x":-60,"z":0})", (int)js["dig"].Num()); Cmd(b, buf);
            for (int k = 0; k < 4; k++) tick();
            b.LoaderOrder("large_loader_2", &o); note = StateOf(b)["jobs"][(size_t)0]["oreNote"].Str();
            CHECK(std::fabs(o.dig_x - -60) < 1e-6 && note.find("no ore within 25 m") != std::string::npos, "moved by hand away from the ore: it stays (%.1f) and says why: %s", o.dig_x, note.c_str());
        } else if (!strcmp(c.what, "ore 40 m away")) {
            CHECK(!moved, "%s: it stays (%.1f)", c.what, o.dig_x);
            CHECK(note == "digging dirt \xe2\x80\x94 no ore within 25 m", "the card says so: %s", note.c_str());
        } else if (behind) {
            CHECK(!moved && note.find("is where the trucks stand to load") != std::string::npos, "%s: it stays (%.1f, %.1f): %s", c.what, o.dig_x, o.dig_z, note.c_str());
        } else if (!strcmp(c.what, "ore first off")) {
            CHECK(!moved && note == "digging dirt" && o.grade_y == -5, "%s: it stays (%.1f): %s", c.what, o.dig_x, note.c_str());
        } else {
            CHECK(!moved && note.find("move the dig place there") != std::string::npos, "%s: it stays (%.1f) and says where the ore is: %s", c.what, o.dig_x, note.c_str());
        }
    }
}
// the quarry with ore beside the dig place: what goes into the trucks, with ore first on and off (as the sell point weighs it).
// The board does not move the dig place onto the ore (the owner's rule): with ore first on the card says where it is, and the
// trucks get what is dug where the user put it
static void TestOreHaul() {
    printf("ore first: ore beside the dig place: the card says where, the dig place stays\n");
    double share[2] = {0, 0};
    for (int on = 1; on >= 0; on--) {
        sim::World w; w.Quarry(3, false);
        if (!on) Cmd(w.board, R"({"op":"settings.set","settings":{"oreFirst":false}})");
        w.ore = OreLand(300, [](double x, double z) { return x >= 8 && x <= 20 && z >= 0 && z <= 14 ? 1.0 : 0.0; }); w.OreSurvey();
        Cmd(w.board, R"({"op":"job.start","id":1})");
        for (int k = 0; k < 60 * 60 * 12; k++) w.Step(1.0 / 60);
        double all = w.oreKg + w.dirtKg; share[on] = all > 0 ? w.oreKg / all : 0;
        std::string note = StateOf(w.board)["jobs"][(size_t)0]["oreNote"].Str();
        printf("  ore first %s: %.0f t loaded, %.0f%% ore; %s\n", on ? "on" : "off", all / 1000, 100 * share[on], note.c_str());
        CHECK(all > 20000, "loads went out (%.0f kg)", all);
        if (on) CHECK(note.find("rusty_ore") != std::string::npos && note.find("move the dig place there") != std::string::npos, "ore first: the card says where the ore is: %s", note.c_str());
    }
    CHECK(share[1] < 0.2, "ore first: the dig place stays on the dirt where it was put (%.0f%% ore)", 100 * share[1]);
    CHECK(share[0] < 0.2, "without: the dirt at the dig place (%.0f%% ore)", 100 * share[0]);
}

// the loader finds nothing to dig at its dig place (Steady Loader: "the bucket comes up empty: move the dig place"): the board does
// not move it (the owner's rule: only on along its line as the face goes back); the card asks the user, once, and the job stays on
static void TestDigFail() {
    printf("nothing to dig: the dig place stays, and the card asks the user to move it\n");
    for (int c = 0; c < 4; c++) {   // 0: a bank 12 m ahead; 1: ore 35 m to the side (cut to a grade); 2: nothing anywhere near;
                                    // 3: as 0, but most of the bank was dug away since the survey, and the loader's words never change
        sim::World w; w.board.PlanOnOwnThread(false); w.Quarry(3, false); w.loaders[0].thin = true;
        if (c == 0) { w.earth = Land(700, [](double x, double z) { return std::fabs(x) <= 15 && z >= 20 && z <= 40 ? 3.0 : 0.0; }); w.Resurvey(); }
        if (c == 1) {
            w.ore = OreLand(300, [](double x, double z) { return x >= 30 && x <= 40 && z >= 0 && z <= 12 ? 1.0 : 0.0; }); w.OreSurvey();
            int dig = 0; Json s = StateOf(w.board); for (size_t i = 0; i < s["places"].Size(); i++) if (s["places"][i]["kind"].Str() == "dig") dig = (int)s["places"][i]["id"].Num();
            Cmd(w.board, ("{\"op\":\"place.set\",\"id\":" + std::to_string(dig) + ",\"grade\":-2}").c_str());
        }
        if (c == 2) { w.earth = Land(700, Flat); w.Resurvey(); }
        if (c == 3) {
            w.earth = Land(700, [](double x, double z) { return std::fabs(x) <= 15 && z >= 20 && z <= 40 ? 3.0 : 0.0; }); w.Resurvey();
            w.earth = Land(700, [](double x, double z) { return x >= 8 && x <= 15 && z >= 20 && z <= 40 ? 3.0 : 0.0; });   // (no new survey)
            w.loaders[0].sticky = true;
        }
        Cmd(w.board, R"({"op":"job.start","id":1})");
        double movedAt = -1, kgAtMove = 0; V2 to;
        for (int k = 0; k < 60 * 60 * 10; k++) {
            w.Step(1.0 / 60);
            if (k % 60 || movedAt >= 0) continue;
            FleetLoaderOrder o; if (w.board.LoaderOrder("large_loader_2", &o) && Dist({o.dig_x, o.dig_z}, {0, 0}) > 1) { movedAt = w.t; kgAtMove = w.oreKg + w.dirtKg; to = {o.dig_x, o.dig_z}; }
        }
        Json js = StateOf(w.board)["jobs"][(size_t)0]; double got = w.oreKg + w.dirtKg - kgAtMove;
        FleetLoaderOrder fo; w.board.LoaderOrder("large_loader_2", &fo); V2 last{fo.dig_x, fo.dig_z}; int moves = 0; { Json st = StateOf(w.board); for (size_t i = 0; i < st["log"].Size(); i++) if (st["log"][i]["text"].Str().find("moves its dig place") != std::string::npos) moves++; }
        printf("  case %d: moved at %.0f s to %.1f, %.1f (%d moves, now at %.1f, %.1f); %.0f t after; %d empty buckets; %s\n", c, movedAt, to.x, to.z, moves, last.x, last.z, got / 1000, w.loaders[0].empties, js["digMoved"].Str().c_str());
        int asks = 0; { Json st = StateOf(w.board); for (size_t i = 0; i < st["log"].Size(); i++) if (st["log"][i]["text"].Str().find("found nothing to dig at") != std::string::npos) asks++; }
        printf("  case %d: asked the user %d times\n", c, asks);
        CHECK(js["active"].Bool(), "case %d: the job keeps going", c);
        CHECK(movedAt < 0 && moves == 0 && Dist(last, {0, 0}) < 1e-6, "case %d: the board does not move the dig place (now at %.1f, %.1f)", c, last.x, last.z);
        CHECK(asks == 1 && js["digMoved"].Str().find("move the dig place") != std::string::npos, "case %d: asks the user once: %s", c, js["digMoved"].Str().c_str());
        if (c == 0) {   // the user moves it to the bank's foot: the loader goes on from there by itself
            Cmd(w.board, ("{\"op\":\"place.set\",\"id\":" + std::to_string((int)js["dig"].Num()) + ",\"x\":0,\"z\":15,\"h\":0}").c_str());
            double kg0 = w.oreKg + w.dirtKg;
            for (int k = 0; k < 60 * 60 * 8; k++) w.Step(1.0 / 60);
            double after = w.oreKg + w.dirtKg - kg0; Json j2 = StateOf(w.board)["jobs"][(size_t)0];
            printf("  case 0: moved by hand to the bank's foot: %.0f t after; %s\n", after / 1000, w.loaders[0].problem.c_str());
            CHECK(j2["active"].Bool() && w.loaders[0].problem.empty() && after > 20000, "case 0: moved by hand, loads go out from there (%.0f kg)", after);
        }
    }
}

// the face goes back as it is dug: Steady Loader asks the board to move the dig place along its own line (core.h FollowFace,
// FleetBoardDigAdvance). 0: it moves, says so, the loader is told no new place (no stop) and loads go on from there; and not more
// than 8 m further from the load spot than where it was put. 1: ore first, and the ore ends just past the dig place: it stays.
// 2: a bank surveyed at the dig place, dug back since without a new survey: it moves (the old survey does not hold it).
// 3: a tall bank really stands where it would go: it stays
static void TestDigAdvance() {
    printf("the dig place follows the face along its line\n");
    for (int c = 0; c < 5; c++) {
        sim::World w; w.board.PlanOnOwnThread(false); w.Quarry(3, false);
        if (c == 2) { w.earth = Land(700, [](double x, double z) { return std::fabs(x) <= 15 && z >= 1 && z <= 30 ? 3.0 : 0.0; }); w.Resurvey();
                      w.earth = Land(700, [](double x, double z) { return std::fabs(x) <= 15 && z >= 9 && z <= 30 ? 3.0 : 0.0; }); }   // (no new survey)
        if (c == 3) { w.earth = Land(700, [](double x, double z) { return std::fabs(x) <= 15 && z >= 1 && z <= 30 ? std::min(6.0, (z - 1) * 1.5) : 0.0; }); w.Resurvey(); }
        if (c == 1) { w.ore = OreLand(300, [](double x, double z) { return std::fabs(x) <= 10 && z >= -2 && z <= 4 ? 1.0 : 0.0; }); w.OreSurvey(); }
        Cmd(w.board, R"({"op":"job.start","id":1})");
        for (int k = 0; k < 60 * 60; k++) w.Step(1.0 / 60);
        if (c == 4) {   // a grade set by hand, rising 5% along the dig line: the place moves along the same plane
            Json st = StateOf(w.board); int id = 0; for (size_t i = 0; i < st["places"].Size(); i++) if (st["places"][i]["kind"].Str() == "dig") id = (int)st["places"][i]["id"].Num();
            char g[160]; snprintf(g, sizeof g, R"({"op":"place.set","id":%d,"grade":1.0,"gradeSlope":5,"onGrade":true})", id); Cmd(w.board, g);
        }
        FleetLoaderOrder a; CHECK(w.board.LoaderOrder("large_loader_2", &a), "case %d: an order", c);
        double x = 0, z = 0; const double ask = c == 3 ? 10 : c == 2 ? 8 : 4; int r = w.board.DigAdvance("large_loader_2", ask, &x, &z);
        FleetLoaderOrder b; w.board.LoaderOrder("large_loader_2", &b);
        V2 d = V2{b.dig_x, b.dig_z} - V2{a.dig_x, a.dig_z}; double along = Dot(d, Dir(a.dig_heading)), side = Dot(d, Left(a.dig_heading));
        printf("  case %d: asked %.0f m on: %s, now at %.1f, %.1f (%.1f m along, %.1f across), order version %u -> %u\n", c, ask, r ? "moved" : "stays", b.dig_x, b.dig_z, along, side, a.order_version, b.order_version);
        if (c == 1) {
            CHECK(!r && std::fabs(along) < 0.01 && Logged(w.board, "the ore ends there"), "case 1: off the ore: it stays, and says why");
            continue;
        }
        if (c == 2) { CHECK(r == 1 && std::fabs(along - 8) < 0.01, "case 2: dug back since the survey: it moves"); continue; }
        if (c == 3) { CHECK(!r && std::fabs(along) < 0.01 && Logged(w.board, "the ground there is poor"), "case 3: a bank stands there: it stays, and says why"); continue; }
        if (c == 4) {
            double gs = 0; const int og = w.board.DigGrade("large_loader_2", &gs);
            printf("  case 4: grade %.2f m at the place before, %.2f m after, rising %.1f%%\n", a.grade_y, b.grade_y, gs * 100);
            CHECK(r == 1 && a.has_grade && b.has_grade && og && std::fabs(gs - 0.05) < 1e-9 && std::fabs(b.grade_y - (a.grade_y + 0.05 * along)) < 0.005, "case 4: the grade at the place goes up its own slope with it: the same plane (%.2f, then %.2f, %.1f m on)", a.grade_y, b.grade_y, along);
            continue;
        }
        CHECK(r == 1 && std::fabs(along - 4) < 0.01 && std::fabs(side) < 0.01 && std::fabs(x - b.dig_x) < 1e-9 && std::fabs(z - b.dig_z) < 1e-9, "case 0: moved 4 m along its own line, and said where to");
        CHECK(a.order_version == b.order_version && std::fabs(b.dig_heading - a.dig_heading) < 1e-9, "case 0: not a new order (the loader goes on without stopping)");
        CHECK(Logged(w.board, "moves Dig 1 4 m along its line to the face"), "case 0: logged");
        { double bx = 0, bz = 0; int back = w.board.DigAdvance("large_loader_2", -1, &bx, &bz); FleetLoaderOrder c2; w.board.LoaderOrder("large_loader_2", &c2);
          CHECK(!back && Dist({c2.dig_x, c2.dig_z}, {b.dig_x, b.dig_z}) < 1e-9, "case 0: never back toward the loader (asked 1 m back: %s)", back ? "moved" : "stays"); }
        { Json st = StateOf(w.board); bool on = false; for (size_t i = 0; i < st["places"].Size(); i++) if (st["places"][i]["kind"].Str() == "dig") on = std::fabs(st["places"][i]["x"].Num() - b.dig_x) < 0.01 && std::fabs(st["places"][i]["z"].Num() - b.dig_z) < 0.01; CHECK(on, "case 0: the map shows it where it is now"); }
        double kg0 = w.oreKg + w.dirtKg;
        for (int k = 0; k < 60 * 60 * 8; k++) w.Step(1.0 / 60);
        Json js = StateOf(w.board)["jobs"][(size_t)0]; double got = w.oreKg + w.dirtKg - kg0;
        CHECK(js["active"].Bool() && w.loaders[0].problem.empty() && got > 20000, "case 0: the job goes on, loads go out from there (%.0f kg)", got);
        // on and on: no more than 15 m further from the load spot than where it was set
        bool hasLoad = false; V2 lp; { Json st = StateOf(w.board); for (size_t i = 0; i < st["places"].Size(); i++) if (st["places"][i]["kind"].Str() == "load") { hasLoad = true; lp = {st["places"][i]["x"].Num(), st["places"][i]["z"].Num()}; } }
        int more = 0; V2 home{a.dig_x, a.dig_z}; while (more < 20 && w.board.DigAdvance("large_loader_2", 3, &x, &z)) more++;
        FleetLoaderOrder e; w.board.LoaderOrder("large_loader_2", &e); V2 now{e.dig_x, e.dig_z};
        double grew = hasLoad ? Dist(now, lp) - Dist(home, lp) : 0;
        printf("  case 0: then %d more 3 m moves, %.1f m further from the load spot than where it was put\n", more, grew);
        CHECK(hasLoad && more < 20 && grew <= 8.01 && grew > 4 && Logged(w.board, "further from"), "case 0: it stops within 8 m further from the load spot, and says so");
    }
}

// ore on a hillside beside a flat dirt floor (as at NE-ORE): the dig place goes to the toe of the bank on the flat, facing up into
// it, on ground its own check calls good, and never onto the slope
static void TestOreOnSlope() {
    printf("ore first: ore on a hillside, dirt on the flat floor: the card points to the toe of the bank\n");
    Board b; b.PlanOnOwnThread(false);
    auto hill = [](double x, double z) { return std::fabs(x) <= 12 && z > 10 ? std::min(z - 10, 30.0) * 0.5 : 0.0; };   // 50% up from z = 10
    NavData d; d.grid = Land(300, hill); d.ore = OreLand(300, [](double x, double z) { return std::fabs(x) <= 12 && z >= 10 && z <= 40 ? 1.0 : 0.0; });
    { auto o = std::const_pointer_cast<OreGrid>(d.ore); for (size_t i = 0; i < o->y.size(); i++) o->y[i] = d.grid->y[i]; }
    b.SetNav(d);
    Snapshot sn; double t = 1; auto tick = [&] { sn.t = t += 3; b.Tick(sn); };
    tick(); tick();
    Json r = Cmd(b, R"({"op":"dig.here","loader":"large_loader_2","x":-22,"z":2,"h":90})");   // on the flat, west of the hill, facing away
    int job = (int)r["job"].Num(); char buf[200];
    int dump = (int)Cmd(b, R"({"op":"place.set","kind":"dump","x":-100,"z":-60,"h":0})")["id"].Num();
    snprintf(buf, sizeof buf, R"({"op":"job.set","id":%d,"dump":%d,"addTruck":"hauler_2"})", job, dump); Cmd(b, buf);
    snprintf(buf, sizeof buf, R"({"op":"job.start","id":%d})", job); CHECK(Cmd(b, buf)["ok"].Bool(), "start");
    for (int k = 0; k < 6; k++) tick();
    FleetLoaderOrder o; b.LoaderOrder("large_loader_2", &o); V2 p{o.dig_x, o.dig_z}; double h = o.dig_heading;
    Json js = StateOf(b)["jobs"][(size_t)0]; std::string note = js["oreNote"].Str();
    const CostGrid* g = b.Ground(); Spot sp = g ? CheckSpot(*g, PlaceKind::Dig, p, h) : Spot();
    double foot = hill(p.x, p.z), ahead = hill(p.x + Dir(h).x * 6, p.z + Dir(h).z * 6);
    printf("  dig place at %.1f, %.1f facing %.0f deg; ground %.1f m, 6 m on %.1f m; check level %d; %s\n", p.x, p.z, h / DEG, foot, ahead, sp.level, note.c_str());
    CHECK(Dist(p, {-22, 2}) < 1e-6, "the dig place stays where it was put (%.1f, %.1f)", p.x, p.z);
    CHECK(note.find("ironstone") != std::string::npos || note.find("rusty_ore") != std::string::npos, "the card names the ore: %s", note.c_str());
    // where the card points: the toe of the bank on the flat, within 25 m, on ground its own check calls good
    double ax = NAN, az = NAN; size_t at = note.rfind(" at "); if (at != std::string::npos) sscanf(note.c_str() + at + 4, "%lf, %lf", &ax, &az);
    V2 q{ax, az}; double qf = hill(q.x, q.z);
    printf("  the card points to %.0f, %.0f (ground %.1f m)\n", q.x, q.z, qf);
    CHECK(std::isfinite(ax) && Dist(q, {-22, 2}) > 1 && Dist(q, {-22, 2}) <= 26 && qf < 0.3 && std::fabs(q.x) <= 14 && q.z < 11, "it points to the toe of the bank on the flat (%.0f, %.0f)", q.x, q.z);
    CHECK(g && note.find("move the dig place there") != std::string::npos, "and asks the user to move it there: %s", note.c_str());
}

// NE-ORE, December 2026: the dig line ran up an ore bank (ore on top of nearly all of it, deeper than is read) and the loads sold
// as dirt: the loader cuts to its grade from where the ground first stands above it, and a floor of dirt lay 0.8 m over the grade
// in front of the bank. The card goes by what the bucket cuts, says what the last bites were, and moves nothing for it
static void TestOreApron() {
    printf("ore first: a dirt floor over the grade in front of an ore bank\n");
    Board b; b.PlanOnOwnThread(false);
    double apron = 0.8, bank = 0;   // m of dirt over the grade (0) in front of the bank (z >= 10); m dug off the bank's first 4 m
    auto land = [&] {
        auto y = [&](double x, double z) { (void)x; return z < 10 ? apron : 0.8 + (z - 10) * 0.5 - (z < 14 ? bank : 0); };
        NavData d; d.grid = Land(200, y); auto o = OreLand(200, [&](double x, double z) { (void)x; return z >= 10 || apron <= 0 ? 20.0 : 0.0; });
        o->gap.assign(o->ore.size(), 0); o->under.assign(o->ore.size(), 0);
        for (int k = 0; k < o->h; k++) for (int i = 0; i < o->w; i++) { size_t n = (size_t)k * o->w + i; o->y[n] = d.grid->y[n]; if (o->z0 + k < 10 && apron > 0) { o->gap[n] = (uint8_t)std::lround(apron / OreGrid::STEP); o->under[n] = 255; } }
        d.ore = o; b.SetNav(d);
    };
    Snapshot sn; double t = 1; auto tick = [&] { sn.t = t += 3; b.Tick(sn); };
    land(); tick();
    Json r = Cmd(b, R"({"op":"dig.here","loader":"large_loader_2","x":0,"z":7,"h":0,"grade":0})");
    CHECK(r["ok"].Bool(), "%s", r.Dump().c_str());
    {   // the job runs: the board moves no dig place for what the bucket cuts or what came out (the note is advice)
        int job = (int)r["job"].Num(); char buf[200]; int dump = (int)Cmd(b, R"({"op":"place.set","kind":"dump","x":-80,"z":-40,"h":0})")["id"].Num();
        snprintf(buf, sizeof buf, R"({"op":"job.set","id":%d,"dump":%d,"addTruck":"hauler_2"})", job, dump); Cmd(b, buf);
        snprintf(buf, sizeof buf, R"({"op":"job.start","id":%d})", job); CHECK(Cmd(b, buf)["ok"].Bool(), "start");
    }
    tick(); tick();
    auto note = [&] { return StateOf(b)["jobs"][(size_t)0]["oreNote"].Str(); };
    std::string n1 = note(); printf("  %s\n", n1.c_str());
    CHECK(n1.find("digging dirt") == 0 && n1.find("further up the bank") != std::string::npos, "ore up the bank, dirt under the bucket: it says dirt: %s", n1.c_str());
    CHECK(n1.find("m of it") == std::string::npos && n1.find("moved") == std::string::npos, "and no depth of ore: %s", n1.c_str());
    apron = 0; land(); tick(); tick();   // the dirt is cut away down to the grade: ore under it, and the bank
    std::string n2 = note(); printf("  %s\n", n2.c_str());
    CHECK(n2.find("digging rusty_ore (over 12 m of it; ~100% ore in what it cuts first)") == 0, "the dirt gone: ore, deeper than is read: %s", n2.c_str());
    CHECK(n2.find("last bites ~0% ore") != std::string::npos && n2.find("move the dig place") != std::string::npos, "what came out was dirt, and it says so: %s", n2.c_str());
    bank = 1; land(); tick(); tick();    // a metre off the bank: ore
    std::string n3 = note(); printf("  %s\n", n3.c_str()); size_t at = n3.find("last bites ~"); double pc = at == std::string::npos ? -1 : atof(n3.c_str() + at + 12);
    CHECK(pc >= 50 && pc <= 65, "then ore: the last 15 m3 before and these 20 (%.0f%%): %s", pc, n3.c_str());
    CHECK(Logged(b, "the ore is not where the bucket cuts") && !Logged(b, "moved"), "logged once as advice, and nothing moved");
    FleetLoaderOrder o; CHECK(b.LoaderOrder("large_loader_2", &o) && std::fabs(o.dig_x) < 1e-6 && std::fabs(o.dig_z - 7) < 1e-6, "the dig place is where it was put (%.1f, %.1f)", o.dig_x, o.dig_z);
}

#include "tests_digger.inl"
#include "tests_goal.inl"
// a pit with one way out (a cut to the west): the load place the board picks faces the way out, so a loaded truck drives off forwards
static void TestLoadFacesOut() {
    printf("load place in a pit faces its way out\n");
    for (int west = 0; west < 2; west++) {
        double sx = west ? 1 : -1;   // the cut leaves towards +x (west = 1) or -x
        auto y = [&](double x, double z) { bool pit = std::fabs(x) <= 14 && z >= -32 && z <= 2, cut = std::fabs(z + 17) <= 4.5 && x * sx > 0 && x * sx < 120; return pit || cut ? 0.0 : 6.0; };
        auto g = MakeCostGrid(*Land(300, y));
        Spot sp = PlanLoad(*g, nullptr, {0, 0}, 0);
        double out = Dot(Dir(sp.h), {sx, 0});
        printf("    cut to %s: load place at %.1f, %.1f facing %.0f deg\n", west ? "+x" : "-x", sp.p.x, sp.p.z, sp.h / DEG);
        CHECK(out > 0.9, "faces the way out (%.2f)", out);
    }
}


// ---- waiting spots (FLEET_ONLY=waitspot): the user says where trucks wait their turn for a load or dump place (board_wait.cpp)
static void TestWaitSpots() {
    using lay::N; using lay::Do; printf("waiting spots\n");
    struct Out { double atSpot = 0, elsewhere = 0, off = 0, hOff = 0, two = 0, onMark = 0, worst = 0; int loads = 0, least = 1 << 30, went = 0, queued = 0; std::string where, log; };
    // a loader at 0,0 digging north, its load place beside it; the dump 110 m off. what: 0 spots at the load place, 1 one at the dump,
    // 2 at the load place with a drawn way in, 3 a spot that is no use (on the dump's mark), 4 none (as it always was), 5 one by the dump
    auto run = [](int what, int trucks, double minutes) {
        static std::string wlog; wlog.clear(); static sim::World* W; sim::World w; W = &w; w.board.PlanOnOwnThread(false); NavData d; d.grid = Land(400, Flat); w.board.SetNav(d);
        w.board.SetLog([](const char* l) { wlog += l; wlog += "\n"; if (getenv("FLEET_LOG")) printf("      [%.0f] %s\n", W->t, l); });
        w.Add("large_loader_2", {0, -8}, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_2"}); w.loaders[0].still = true; w.m[0].p = {0, -3.5};
        w.bucketSeconds = what == 1 ? 1 : what == 8 ? 3 : 9;   // (slow loading: they queue at the load place; quick: at the dump)
        std::vector<std::string> names; for (int i = 0; i < trucks; i++) { names.push_back("hauler_" + N(i + 2)); w.Add(names.back(), {60.0 + 16 * i, -90}, -90); }
        w.Step(1.0 / 60);
        Json dh = Cmd(w.board, R"({"op":"dig.here","loader":"large_loader_2","x":0,"z":0,"h":0})"); const int job = (int)dh["job"].Num(), load = (int)dh["load"].Num();
        const int dump = (int)Do(w, R"({"op":"place.set","kind":"dump","x":-90,"z":-70,"h":-90})")["id"].Num();
        std::string q; for (auto& n : names) q += (q.empty() ? "\"" : ",\"") + n + "\"";
        Do(w, "{\"op\":\"job.set\",\"id\":" + N(job) + ",\"dump\":" + N(dump) + ",\"buckets\":" + N(what == 1 ? 1 : 3) + ",\"trucks\":[" + q + "]}");
        const Place* lp = nullptr; for (auto& p : w.board.Places()) if (p.id == load) lp = &p;
        const V2 L0 = lp ? lp->p : V2{};
        std::vector<fb::WaitSpot> spots; int at = load;
        if (what == 0) spots = {{{-35, -30}, 70 * DEG}, {{-35, -44}, 70 * DEG}};   // (beside the way in from the dump, short of the place)
        if (what == 1) { spots = {{{-60, -35}, -90 * DEG}}; at = dump; }
        if (what == 2) { spots = {{{70, -75}, -45 * DEG}}; Do(w, "{\"op\":\"place.set\",\"id\":" + N(load) + ",\"entry\":[[" + N(L0.x + 26) + "," + N(L0.z - 14) + "],[" + N(L0.x + 14) + "," + N(L0.z) + "],[" + N(L0.x) + "," + N(L0.z) + "]]}"); }
        if (getenv("FLEET_WAITFAR")) { if (what == 0) spots = {{{45, -48}, -90 * DEG}, {{45, -60}, -90 * DEG}}; if (what == 2) spots = {{{50, -50}, -90 * DEG}}; }   // (spots on the far side of the loader from the dump: trucks cross the loading ground to them)
        if (what == 3) spots = {{{-92, -70}, -90 * DEG}};
        if (what == 6) { spots = {{{-35, -30}, 70 * DEG}, {{-35, -44}, 70 * DEG}}; w.rocks.push_back({{-35, -30}, 1.6}); }   // (a boulder the map does not show, right on the first spot: nobody gets its front there)
        if (what == 7 || what == 8) spots = {{{-78, -44}, 70 * DEG}, {{-70, -32}, 70 * DEG}, {{-62, -20}, 70 * DEG}};   // (three spots by the dump, 90 m short of the load place: the turn comes to trucks still on their way to them)
        if (what == 5) spots = {{{-70, -40}, 70 * DEG}};   // (by the dump, 100 m short of the load place: they wait there from the start of the way)
        if (!spots.empty()) { std::string a; for (auto& sp : spots) a += (a.empty() ? "[" : ",[") + N(sp.p.x) + "," + N(sp.p.z) + "," + N(sp.h / DEG) + "]"; Json r = Do(w, "{\"op\":\"place.set\",\"id\":" + N(at) + ",\"waits\":[" + a + "]}"); CHECK((r["warnings"].Size() > 0) == (what == 3), "a spot on another place's mark is said at once, a good one is not: %s", r.Dump().c_str()); }
        Do(w, "{\"op\":\"job.start\",\"id\":" + N(job) + "}");
        if (getenv("FLEET_WAITMIN")) minutes = atof(getenv("FLEET_WAITMIN"));
        Out o; std::map<std::string, int> wasAt; std::map<std::string, double> still;
        for (int i = 0; i < 60 * 60 * minutes; i++) {
            w.Step(1.0 / 60); if (i % 6) continue;
            std::map<int, int> perSlot;
            if (getenv("FLEET_DBG") && i % 1200 == 0) for (auto& kv : w.board.Runs()) { auto* x = w.Find(kv.first); printf("    t %.0f %s: %s, %s; at %.0f,%.0f h %.0f v %.1f, s %.0f of %.0f goal %d turn %d slot %d standFor %d blockedBy %s heldBy %s ask %d\n", w.t, kv.first.c_str(), RunName(kv.second.st), kv.second.why.c_str(), x->p.x, x->p.z, x->hf / DEG, x->v, kv.second.s, kv.second.path.Length(), kv.second.goal, kv.second.holdsGoal, kv.second.queueSlot, kv.second.standFor, kv.second.blockedBy.c_str(), kv.second.heldBy.c_str(), kv.second.ask || kv.second.planning); }
            for (auto& kv : w.board.Runs()) {
                const TruckRun& r = kv.second; auto* x = w.Find(kv.first); if (!x) continue;
                const bool stands = std::fabs(x->v) < 0.2, going = r.st == fb::Run::ToLoad || r.st == fb::Run::ToDump;
                still[kv.first] = stands && going ? still[kv.first] + 0.1 : 0; if (still[kv.first] > o.worst) { o.worst = still[kv.first]; o.where = kv.first + " at " + N(std::round(w.t)) + " s: " + r.why; }
                if (r.queueSlot >= 0 && r.queueFor) { if (++perSlot[r.queueFor * 10 + r.queueSlot] > 1) o.two += 0.1; }
                if (going && r.goal == at && r.queueSlot >= 0 && !wasAt[kv.first]) { o.queued++; wasAt[kv.first] = 1; }
                if (w.board.AtWaitSpot(r) && stands) {
                    o.atSpot += 0.1; wasAt[kv.first] = 2; const fb::WaitSpot& sp = spots[r.queueSlot];
                    o.off = std::max(o.off, Dist(x->p, sp.p)); o.hOff = std::max(o.hOff, std::fabs(Wrap(x->hf - sp.h)));
                } else if (going && r.goal == at && stands && !r.holdsGoal && !r.ask && !r.planning && r.waitingFor.rfind("waiting its turn", 0) == 0 && still[kv.first] > 3) o.elsewhere += 0.1;
                if (wasAt[kv.first] == 2 && r.goal == at && (r.st == fb::Run::Loading || r.st == fb::Run::Tipping)) { o.went++; wasAt[kv.first] = 0; }   // from the spot to the place, and at work there
                if (!going) wasAt[kv.first] = wasAt[kv.first] == 2 ? 2 : 0;
                // waiting its turn for the load place, it never stands on the dump's mark (nor the other way round)
                if (stands && going && !r.holdsGoal && still[kv.first] > 3 && r.leaving == 0) for (auto& p : w.board.Places()) if (p.id != r.goal && (p.kind == fb::PlaceKind::Dump || p.kind == fb::PlaceKind::Load) && Dist(x->p, p.p) < 4) o.onMark += 0.1;
            }
        }
        for (auto& kv : w.board.Runs()) { o.loads += kv.second.loads; o.least = std::min(o.least, kv.second.loads); }
        o.log = wlog; return o;
    };
    const int only = getenv("FLEET_WAIT") ? atoi(getenv("FLEET_WAIT")) : 0;
    if (!only || only == 1) {   // 1. the load place: two spots, three trucks and slow loading. They wait at the spots, the first spot first, and go on from there
        Out o = run(0, 3, 10), n = run(4, 3, 10);
        printf("  load place, 2 spots, 3 trucks: %d loads (least %d; none set: %d), %.0f truck-s at a spot, %.0f waiting elsewhere, %d went on from a spot, at most %.1f m and %.0f deg off it, longest standstill %.0f s (%s)\n", o.loads, o.least, n.loads, o.atSpot, o.elsewhere, o.went, o.off, o.hOff / DEG, o.worst, o.where.c_str());
        CHECK(o.atSpot > 30 && o.went >= 3, "trucks wait their turn for the load place at its waiting spots, and go on from them: %.0f s, %d times", o.atSpot, o.went);
        CHECK(o.elsewhere < 5, "and nowhere else while a spot is free: %.0f truck-s", o.elsewhere);
        CHECK(o.worst < 150, "no jam: longest standstill %.0f s (%s)", o.worst, o.where.c_str());
        CHECK(o.off < 2 && o.hOff < 15 * DEG, "they stand on the spot, facing the way it says: %.1f m, %.0f deg off", o.off, o.hOff / DEG);
        CHECK(o.two == 0, "one truck to a spot: %.0f s with two", o.two);
        CHECK(o.least >= 1 && o.loads >= n.loads - 4, "every truck gets its loads, about as many as without spots: %d (least %d), without %d", o.loads, o.least, n.loads);
        CHECK(n.atSpot == 0 && n.queued == 0, "a place without spots is as it was");
    }
    auto count = [](const std::string& l, const char* what) { int n = 0; for (size_t i = l.find(what); i != std::string::npos; i = l.find(what, i + 1)) n++; return n; };
    if (!only || only == 6) {   // 6. a spot it cannot quite get to (live 22 Dec: 20 "stuck" a metre or two short of a waiting spot)
        Out o = run(6, 3, 10);
        const int stuck = count(o.log, "stuck at"), shortN = count(o.log, "waits where it stands");
        printf("  a boulder on the first spot, 3 trucks: %d loads (least %d), %d times stuck, %d times it waited short of the spot, %.0f truck-s at a spot, %d went on from one, longest standstill %.0f s (%s)\n", o.loads, o.least, stuck, shortN, o.atSpot, o.went, o.worst, o.where.c_str());
        CHECK(stuck == 0 && shortN >= 1, "a truck that cannot make the last metres to its waiting spot waits where it stands, not stuck: %d stuck, %d short", stuck, shortN);
        CHECK(o.went >= 3 && o.least >= 1 && o.loads >= 7, "and goes on to the place from there when its turn comes: %d times, %d loads (least %d)", o.went, o.loads, o.least);
        CHECK(o.worst < 150 && o.two == 0, "no jam, one truck to a spot: longest standstill %.0f s (%s)", o.worst, o.where.c_str());
    }
    if (!only || only == 7) {   // 7. one turn, one truck: a truck given the turn on its way to a spot keeps it while its new way is worked out
        Out o = run(7, 5, 14);
        const int early = count(o.log, "before it got to its waiting spot"), sent = count(o.log, "to wait its turn (");
        printf("  load place, 3 spots 90 m off, 5 trucks: %d loads (least %d), %d times a turn came on the way to a spot, %d times sent to a spot, longest standstill %.0f s (%s)\n", o.loads, o.least, early, sent, o.worst, o.where.c_str());
        CHECK(early <= o.loads + 5 && sent <= 2 * o.loads + 5, "a turn goes to one truck, which keeps it while its way is worked out: %d turns on the way and %d sendings to a spot for %d loads", early, sent, o.loads);
        CHECK(o.least >= 1 && o.worst < 240, "and every truck gets its loads: least %d, longest standstill %.0f s (%s)", o.least, o.worst, o.where.c_str());
    }
    if (!only || only == 8) {   // 8. the same with quick loading: the turn comes while they are still on their way to the spots
        Out o = run(8, 5, 12);
        const int early = count(o.log, "before it got to its waiting spot"), sent = count(o.log, "to wait its turn (");
        printf("  the same, quick loading: %d loads (least %d), %d times a turn came on the way to a spot, %d times sent to a spot, longest standstill %.0f s (%s)\n", o.loads, o.least, early, sent, o.worst, o.where.c_str());
        CHECK(early <= o.loads + 5 && sent <= 2 * o.loads + 5, "a turn goes to one truck, which keeps it while its new way is worked out: %d turns on the way and %d sendings to a spot for %d loads", early, sent, o.loads);
        CHECK(o.least >= 1 && o.worst < 240, "and every truck gets its loads: least %d, longest standstill %.0f s (%s)", o.least, o.worst, o.where.c_str());
    }
    if (!only || only == 2) {   // 2. the dump: one spot, four trucks, quick loading and a short haul: they wait for the dump at its spot, then back in
        Out o = run(1, 4, 10);
        printf("  dump, 1 spot, 4 trucks: %d loads (least %d), %.0f truck-s at the spot, %d went on from it, at most %.1f m and %.0f deg off it, longest standstill %.0f s (%s)\n", o.loads, o.least, o.atSpot, o.went, o.off, o.hOff / DEG, o.worst, o.where.c_str());
        CHECK(o.atSpot > 5 && o.went >= 2, "trucks wait their turn for the dump at its waiting spot, and tip from there: %.0f s, %d times", o.atSpot, o.went);
        CHECK(o.off < 2 && o.hOff < 15 * DEG && o.two == 0, "on the spot, one at a time: %.1f m, %.0f deg, %.0f s", o.off, o.hOff / DEG, o.two);
        CHECK(o.least >= 1 && o.loads >= 6 && o.worst < 150, "no jam with four trucks: least %d loads, longest standstill %.0f s (%s)", o.least, o.worst, o.where.c_str());
    }
    if (!only || only == 3) {   // 3. with a drawn way in: from the spot it goes to the start of that way, and in along it
        Out o = run(2, 3, 8);
        printf("  load place with a drawn way in, 1 spot, 3 trucks: %d loads (least %d), %.0f truck-s at the spot, %d went on from it, longest standstill %.0f s (%s)\n", o.loads, o.least, o.atSpot, o.went, o.worst, o.where.c_str());
        CHECK(o.atSpot > 10 && o.went >= 2 && o.least >= 1, "the spot works with a drawn way in: %.0f s, %d times, least %d loads", o.atSpot, o.went, o.least);
        CHECK(o.log.find("too tight") == std::string::npos && o.log.find("cannot get to") == std::string::npos, "and the way in is driven as drawn");
    }
    if (!only || only == 4) {   // 4. a spot on the dump's mark: never used, and the card says why
        Out o = run(3, 3, 5);
        printf("  a spot on the dump's mark: %d loads, %d trucks sent to it, %.0f truck-s waiting on another place's mark\n", o.loads, o.queued, o.onMark);
        CHECK(o.queued == 0 && o.atSpot == 0, "a waiting spot on another place's mark is never used: %d", o.queued);
        CHECK(o.onMark == 0, "nor does a truck wait its turn standing on another place's mark: %.0f truck-s", o.onMark);
        CHECK(o.loads >= 3, "and the job runs as without it: %d loads", o.loads);
    }
    if (!only || only == 6) {   // 6. a spot at the start of the way, by the dump: trucks whose turn it is not wait there, not further on
        Out o = run(5, 3, 8);
        printf("  load place, 1 spot by the dump, 3 trucks: %d loads (least %d), %.0f truck-s at the spot, %d went on from it, %.0f waiting elsewhere, longest standstill %.0f s (%s)\n", o.loads, o.least, o.atSpot, o.went, o.elsewhere, o.worst, o.where.c_str());
        CHECK(o.atSpot > 10 && o.went >= 2, "trucks wait at a spot at the start of their way: %.0f s, %d times", o.atSpot, o.went);
        CHECK(o.least >= 1 && o.worst < 150 && o.two == 0, "and every truck hauls: least %d loads, longest standstill %.0f s (%s)", o.least, o.worst, o.where.c_str());
    }
    if (!only || only == 5) {   // 5. commands, the state and the plan
        Board b; std::string err;
        const int l = (int)Cmd(b, R"({"op":"place.set","kind":"load","x":0,"z":0,"h":0})")["id"].Num(), dg = (int)Cmd(b, R"({"op":"place.set","kind":"dig","x":80,"z":0,"h":0})")["id"].Num();
        const int du = (int)Cmd(b, R"({"op":"place.set","kind":"dump","x":0,"z":100,"h":0})")["id"].Num();
        auto set = [&](int id, const char* w) { char c[300]; snprintf(c, sizeof c, R"({"op":"place.set","id":%d,"waits":%s})", id, w); return Cmd(b, c); };
        CHECK(!set(dg, "[[60,0,0]]")["ok"].Bool(), "no waiting spot on a dig place");
        { auto row = [](int n) { std::string a; for (int i = 0; i < n; i++) a += (i ? ",[" : "[") + std::to_string(20 + 15 * i) + ",80,0]"; return "[" + a + "]"; }; CHECK(!set(l, row(13).c_str())["ok"].Bool(), "twelve at most"); CHECK(set(l, row(12).c_str())["ok"].Bool(), "twelve are fine"); }
        CHECK(!set(l, "[[10,40]]")["ok"].Bool() && !set(l, "[[10,5000,0]]")["ok"].Bool(), "x, z and h, not miles away");
        Json r = set(l, "[[10,40,90],[10,52,90]]"); CHECK(r["ok"].Bool() && !r["warnings"].Size(), "two spots: %s", r.Dump().c_str());
        r = set(du, "[[1,3,0]]"); CHECK(r["ok"].Bool() && r["warnings"].Size() == 1, "a spot on the load place's mark is taken, with a warning: %s", r.Dump().c_str());
        Cmd(b, R"({"op":"keepout.set","pts":[[0,30],[30,30],[30,46],[0,46]]})");
        Json st = StateOf(b); int seen = 0;
        for (size_t i = 0; i < st["places"].Size(); i++) { const Json& p = st["places"][i];
            if ((int)p["id"].Num() == l) { seen++; CHECK(p["waits"].Size() == 2 && p["waits"][(size_t)1][(size_t)1].Num() == 52 && p["waits"][(size_t)0][(size_t)2].Num() == 90, "the state has them: %s", p["waits"].Dump().c_str()); CHECK(p["waitWarn"].Size() == 1 && p["waitWarn"][(size_t)0].Str().find("keep-out") != std::string::npos, "the one in a keep-out zone is warned of: %s", p["waitWarn"].Dump().c_str()); }
            if ((int)p["id"].Num() == du) { seen++; CHECK(p["waitWarn"].Size() == 1 && p["waitWarn"][(size_t)0].Str().find("mark") != std::string::npos, "and the one on a mark: %s", p["waitWarn"].Dump().c_str()); }
            if ((int)p["id"].Num() == dg) CHECK(!p.Has("waits"), "none on the dig place"); }
        CHECK(seen == 2, "both places in the state");
        std::string plan = b.PlanJson(); Board b2; CHECK(b2.LoadPlan(plan, &err), "%s", err.c_str()); CHECK(b2.PlanJson() == plan && plan.find("\"waits\"") != std::string::npos, "the plan keeps the waiting spots");
        { size_t n = 0; for (auto& p : b2.Places()) n += p.waits.size(); CHECK(n == 3, "all three loaded again: %zu", n); }
        CHECK(set(l, "null")["ok"].Bool(), "cleared"); { size_t n = 0; for (auto& p : b.Places()) if (p.id == l) n = p.waits.size(); CHECK(n == 0, "none left: %zu", n); }
        std::string old = b.PlanJson(); CHECK(old.find("[1,3,0]") != std::string::npos, "the dump's stays");
        { Json j; Json::Parse(plan, j); Board b3; std::string e2; std::string bare = plan; size_t a; while ((a = bare.find("\"waits\"")) != std::string::npos) bare.replace(a, 7, "\"wasWaits\""); CHECK(b3.LoadPlan(bare, &e2), "a plan without waiting spots loads as ever: %s", e2.c_str()); size_t n = 0; for (auto& p : b3.Places()) n += p.waits.size(); CHECK(n == 0 && b3.Places().size() == 3, "with none"); }
    }
}

// ---- keep-out zones (FLEET_ONLY=keepout): polygons no machine drives into (board_keepout.cpp, CostGrid::keep)
static void TestKeepOut() {
    printf("keep-out zones\n");
    const std::vector<V2> box{{-18, -10}, {18, -10}, {18, 10}, {-18, 10}};
    auto boxJ = [](const std::vector<V2>& z, const char* extra = "") { std::string s = R"({"op":"keepout.set","pts":[)"; char b[64]; for (size_t i = 0; i < z.size(); i++) { snprintf(b, sizeof b, "%s[%.1f,%.1f]", i ? "," : "", z[i].x, z[i].z); s += b; } return s + "]" + extra + "}"; };
    // the body's corners: the front axle's middle, the rear axle's, each 1.3 m to the side
    auto clearOf = [](sim::SimM* x, const std::vector<V2>& z) { V2 rear = x->p - Dir(x->hf) * 1.9 - Dir(x->HR()) * 3.0; double d = 1e9; for (V2 c : {x->p, rear}) for (double s : {-1.5, 1.5}) d = std::min(d, PolyDist(z, c + Left(x->hf) * s)); return d; };   // (its half width 1.5 m)
    // the planned line (from where it is on): no closer to a zone than KEEP_CLEAR, so the check under way never throws it out again
    auto lineOf = [](Board& b, const std::vector<V2>& z) { const auto& r = b.Runs().at("hauler_2"); double d = 1e9; if (r.path.planned) for (double t = r.s + 3; t < r.path.Length() - 3; t += 1) d = std::min(d, PolyDist(z, r.path.At(t))); return d; };
    {   // 1. the straight way crosses the zone: without it the route goes through, with it round, and the truck never enters it
        auto g = MakeCostGrid(*Land(260, Flat)); auto n = BuildNet({}, g.get()); RouteAsk q; q.from = {0, -60}; q.h = 0; q.to = {0, 60}; q.hasH = false; q.radius = 9;
        RouteAnswer a = PlanRoute(q, *n, *g); double through = 1e9; for (auto& p : a.path.pts) through = std::min(through, PolyDist(box, p.p));
        CHECK(a.ok && through == 0, "without the zone the way goes straight through it (%.1f m)", through);
        StampKeepOut(*g, {box}, {"Crew"}); RouteAnswer b = PlanRoute(q, *n, *g); double clear = 1e9; for (auto& p : b.path.pts) clear = std::min(clear, PolyDist(box, p.p));
        printf("    planned: %.0f m straight, %.0f m round the zone, %.1f m clear of it\n", a.path.Length(), b.path.Length(), clear); CHECK(b.ok && clear >= 2, "round it: %s", b.why.c_str());
        sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {0, -60}, 0); NavData d; d.grid = Land(260, Flat); w.board.SetNav(d); w.Step(1.0 / 60);
        Json r = Cmd(w.board, boxJ(box, R"(,"name":"Crew")").c_str()); CHECK(r["ok"].Bool() && r["id"].Num() > 0, "keepout.set: %s", r.Dump().c_str());
        CHECK(!Cmd(w.board, R"({"op":"keepout.set","pts":[[0,0],[1,1]]})")["ok"].Bool(), "two corners refused");
        Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":0,"z":60})"); auto* x = w.Find("hauler_2"); double near = 1e9;
        Run e = Drive(w, "hauler_2", 200, [&] { near = std::min(near, clearOf(x, box)); });
        printf("    driven round it: %s, %.1f m off the end, the body %.1f m clear of the zone at the closest\n", RunName(e), Dist(x->p, {0, 60}), near);
        CHECK(e == Run::Parked && Dist(x->p, {0, 60}) < 2.5, "gets there: %s", w.board.Runs().at("hauler_2").why.c_str()); CHECK(near > 0.95, "a metre clear of the zone (%.2f m)", near);
    }
    {   // 2. drawn while it drives, far ahead on its way: a new route at once, round it
        sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {-110, 0}, 90); auto* x = w.Find("hauler_2"); NavData d; d.grid = Land(300, Flat); w.board.SetNav(d); w.Step(1.0 / 60);
        Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":110,"z":0})"); for (int i = 0; i < 60 * 6; i++) w.Step(1.0 / 60);
        const std::vector<V2> wall{{20, -40}, {40, -40}, {40, 40}, {20, 40}}; int plans = w.board.Runs().at("hauler_2").planId; double ahead = 20 - x->p.x;
        CHECK(x->v > 1 && ahead > 40, "on its way, %.0f m short of where the zone goes", ahead);
        Json r = Cmd(w.board, boxJ(wall).c_str()); CHECK(r["ok"].Bool(), "%s", r.Dump().c_str()); double near = 1e9;
        Run e = Drive(w, "hauler_2", 240, [&] { near = std::min(near, clearOf(x, wall)); });
        printf("    drawn %.0f m ahead of it: %d new plan(s), %s, %.1f m clear at the closest\n", ahead, w.board.Runs().at("hauler_2").planId - plans, RunName(e), near);
        CHECK(w.board.Runs().at("hauler_2").planId > plans, "a new route"); CHECK(e == Run::Parked && Dist(x->p, {110, 0}) < 2.5 && near > 0.95, "round it and there: %s", w.board.Runs().at("hauler_2").why.c_str());
    }
    {   // 3. the only way in covered: blocked, and the zone named. Then a place inside a zone. Then switched off: it goes
        auto walls = [](double X, double Z) { bool in = std::fabs(X) < 30 && std::fabs(Z) < 30, ring = in && (std::fabs(X) > 24 || std::fabs(Z) > 24), gap = Z < -20 && std::fabs(X) < 6; return ring && !gap ? 7.0 : 0.0; };
        sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {0, -90}, 0); NavData d; d.grid = Land(260, walls); w.board.SetNav(d); w.Step(1.0 / 60);
        int id = (int)Cmd(w.board, boxJ({{-12, -40}, {12, -40}, {12, -18}, {-12, -18}}, R"(,"name":"Gate")").c_str())["id"].Num();
        Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":0,"z":0})"); Run e = Drive(w, "hauler_2", 30); std::string why = w.board.Runs().at("hauler_2").why; printf("    the only way in covered: %s\n", why.c_str());
        CHECK(e == Run::Blocked && why.find("keep-out zone Gate") != std::string::npos && Dist(w.Find("hauler_2")->p, {0, -90}) < 1, "blocked, the zone named");
        Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":0,"z":-30})"); e = Drive(w, "hauler_2", 30); why = w.board.Runs().at("hauler_2").why; printf("    sent into the zone: %s\n", why.c_str());
        CHECK(e == Run::Blocked && why.find("in keep-out zone Gate") != std::string::npos, "a point in a zone: says so");
        int dump = (int)Cmd(w.board, R"({"op":"place.set","kind":"dump","x":0,"z":-30,"h":0})")["id"].Num(); Json st = StateOf(w.board); bool warned = false;
        for (size_t i = 0; i < st["keepOuts"].Size(); i++) for (size_t k = 0; k < st["keepOuts"][i]["places"].Size(); k++) warned |= (int)st["keepOuts"][i]["places"][k].Num() == dump;
        CHECK(warned && st["keepOuts"][(size_t)0]["ver"].Num() >= 1, "the state says the dump is in the zone");
        char c[160]; snprintf(c, sizeof c, R"({"op":"keepout.set","id":%d,"on":false})", id); CHECK(Cmd(w.board, c)["ok"].Bool(), "switched off");
        Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":0,"z":0})"); e = Drive(w, "hauler_2", 200); CHECK(e == Run::Parked, "switched off, it goes in: %s", w.board.Runs().at("hauler_2").why.c_str());
    }
    {   // 4. saved with the plan, on or off; an old plan without them; plan.clear; deleted; Steady Loader's side of the link
        Board b; b.PlanOnOwnThread(false); std::string e;
        int a = (int)Cmd(b, boxJ(box, R"(,"name":"North pit")").c_str())["id"].Num(); std::vector<V2> many; for (int i = 0; i < 40; i++) many.push_back({100 + 20 * std::cos(i * 2 * PI / 40), 20 * std::sin(i * 2 * PI / 40)});
        int c2 = (int)Cmd(b, boxJ(many, R"(,"on":false)").c_str())["id"].Num(); char c[120]; snprintf(c, sizeof c, R"({"op":"keepout.set","id":%d,"on":true})", c2); Cmd(b, c);
        snprintf(c, sizeof c, R"({"op":"keepout.set","id":%d,"on":false})", a); Cmd(b, c);
        std::string plan = b.PlanJson(); Board b2; CHECK(b2.LoadPlan(plan, &e), "%s", e.c_str()); auto ks = b2.KeepOutList();
        CHECK(ks.size() == 2 && ks[0].id == a && ks[0].name == "North pit" && !ks[0].on && ks[0].pts.size() == 4 && ks[1].on && ks[1].pts.size() == 40, "zones survive save and load (%d)", (int)ks.size());
        int nid = (int)Cmd(b2, R"({"op":"place.set","kind":"park","x":0,"z":90,"h":0})")["id"].Num(); CHECK(nid > c2, "new ids after the zones' (%d)", nid);
        FleetKeepOut k; std::memset(&k, 0, sizeof k); k.size = sizeof k; CHECK(b2.KeepOuts(0, &k) == 1 && k.id == c2 && k.count == 40 && k.seq > 0 && k.version == FLEET_KEEPOUT_VERSION, "the link: only zones that are on, all 40 corners (%d)", k.count);
        CHECK(std::fabs(k.x[0] - 120) < 0.01f && std::fabs(k.z[0]) < 0.01f && std::string(k.name) == "Keep out 1", "its corners and name");
        CHECK(b2.KeepOuts(1, &k) == 0, "no second zone that is on");
        FleetKeepOut small; std::memset(&small, 0x5a, sizeof small); small.size = (int)offsetof(FleetKeepOut, count); CHECK(b2.KeepOuts(0, &small) == 1 && small.id == c2 && *(unsigned char*)&small.count == 0x5a, "a smaller (older) struct: nothing written past its size");
        Board b3; CHECK(b3.LoadPlan(R"({"fleetBoardPlan":1,"nextId":3,"places":[],"roads":[],"jobs":[]})", &e) && b3.KeepOutList().empty(), "an old plan loads, no zones");
        Cmd(b2, R"({"op":"plan.clear"})"); CHECK(b2.KeepOutList().empty(), "plan.clear clears them");
        snprintf(c, sizeof c, R"({"op":"keepout.del","id":%d})", a); CHECK(Cmd(b, c)["ok"].Bool() && b.KeepOutList().size() == 1, "deleted"); CHECK(!Cmd(b, c)["ok"].Bool(), "and gone");
    }
    {   // 5. a roll job whose stretch runs into a zone is stopped, saying why
        sim::World w; w.Quarry(3, false); auto& ro = w.AddRoller("compactor", {-182, -124}, -60, Obs::Steer::Hinge); w.Step(1.0 / 60);
        Json st = StateOf(w.board); int road = 0; Json pts; for (size_t i = 0; i < st["roads"].Size(); i++) if (st["roads"][i]["name"].Str() == "Dump road") { road = (int)st["roads"][i]["id"].Num(); pts = st["roads"][i]["pts"]; }
        char b[300]; snprintf(b, sizeof b, R"({"op":"roll.set","roller":"%s","road":%d,"passes":2})", ro.name.c_str(), road); int id = (int)Cmd(w.board, b)["id"].Num();
        snprintf(b, sizeof b, R"({"op":"roll.start","id":%d})", id); CHECK(Cmd(w.board, b)["ok"].Bool(), "roll started"); for (int i = 0; i < 60; i++) w.Step(1.0 / 60);
        V2 m{pts[pts.Size() / 2][(size_t)0].Num(), pts[pts.Size() / 2][(size_t)1].Num()}; Cmd(w.board, boxJ({m + V2{-6, -6}, m + V2{6, -6}, m + V2{6, 6}, m + V2{-6, 6}}).c_str());
        for (int i = 0; i < 120; i++) w.Step(1.0 / 60);
        Json rl = StateOf(w.board)["rolls"][(size_t)0]; printf("    roll job: %s\n", rl["why"].Str().c_str()); CHECK(!rl["active"].Bool() && rl["why"].Str().find("keep-out zone") != std::string::npos, "the roll job stops for the zone");
    }
    {   // 6. standing right by a zone (in its margin) with the only way on through it: out of the zone's edge, never across it
        auto walls = [](double X, double Z) { bool in = std::fabs(X) < 30 && std::fabs(Z) < 30, ring = in && (std::fabs(X) > 24 || std::fabs(Z) > 24), gap = Z < -20 && std::fabs(X) < 6; return ring && !gap ? 7.0 : 0.0; };
        sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {0, -41}, 0); NavData d; d.grid = Land(260, walls); w.board.SetNav(d); w.Step(1.0 / 60);
        const std::vector<V2> gate{{-12, -40}, {12, -40}, {12, -18}, {-12, -18}}; Cmd(w.board, boxJ(gate, R"(,"name":"Gate")").c_str());
        Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":0,"z":0})"); auto* x = w.Find("hauler_2"); double deepest = 0;
        Run e = Drive(w, "hauler_2", 40, [&] { if (InPoly(gate, x->p)) deepest = std::max(deepest, x->p.z + 40); }); std::string why = w.board.Runs().at("hauler_2").why;
        printf("    standing by the zone, the way on through it: %s\n", why.c_str()); CHECK(e == Run::Blocked && why.find("keep-out zone Gate") != std::string::npos && deepest < 1, "it does not cross it (%.1f m in)", deepest);
    }
    {   // 7. a two-lane road 3 m from a zone's edge, driven both ways: the lane offset and the wander keep the body out of it
        sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {-100, 0}, 90); auto* x = w.Find("hauler_2"); NavData d; d.grid = Land(300, Flat); w.board.SetNav(d); w.Step(1.0 / 60);
        Cmd(w.board, R"({"op":"road.set","name":"By the zone","oneLane":false,"pts":[[-110,0],[-40,0],[0,0],[40,0],[110,0]]})");
        for (const std::vector<V2>& z : {std::vector<V2>{{-30, 3}, {30, 3}, {30, 30}, {-30, 30}}, std::vector<V2>{{-30, -3}, {30, -3}, {30, -30}, {-30, -30}}}) {
            Cmd(w.board, R"({"op":"plan.clear"})"); Cmd(w.board, R"({"op":"road.set","name":"By the zone","oneLane":false,"pts":[[-110,0],[-40,0],[0,0],[40,0],[110,0]]})"); Cmd(w.board, boxJ(z).c_str()); w.Step(1.0 / 60);
            for (int leg = 0; leg < 2; leg++) {
                Cmd(w.board, leg ? R"({"op":"machine.goto","name":"hauler_2","x":-100,"z":0})" : R"({"op":"machine.goto","name":"hauler_2","x":100,"z":0})"); double near = 1e9, line = 1e9; int lost = 0; bool was = false, drawn = false;
                Run e = Drive(w, "hauler_2", 200, [&] { near = std::min(near, clearOf(x, z)); const bool pl = w.board.Runs().at("hauler_2").path.planned; if (was && !pl) lost++; was = pl; line = std::min(line, lineOf(w.board, z));
                    if (!drawn && std::fabs(x->p.x) < 50) { drawn = true; Json k = Cmd(w.board, boxJ({{200, 200}, {210, 200}, {210, 210}}).c_str()); Cmd(w.board, (R"({"op":"keepout.del","id":)" + std::to_string((int)k["id"].Num()) + "}").c_str()); } });   // a zone drawn (and gone) far off: the net is built again
                printf("    along a road 3 m from a zone, %s: %s, the body %.1f m clear of it, its line %.1f m, %d new plan(s) on the way\n", leg ? "back" : "there", RunName(e), near, line, lost);
                CHECK(e == Run::Parked && near > 0.95, "a metre clear of the zone (%.2f)", near);
                CHECK(line > KEEP_CLEAR && lost == 0, "its line %.2f m from it, never thrown out on the way (%d)", line, lost);
            }
        }
    }
    {   // 9. a board road that adopted a game road (from) runs through a zone: refused there like any road, and the zone lists it (not the game's)
        sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {-100, 0}, 90); auto* x = w.Find("hauler_2");
        NavData d; d.grid = Land(300, Flat); d.roads = {{"stake:3", "Game road", {{-110, 0}, {-40, 0}, {0, 0}, {40, 0}, {110, 0}}}}; w.board.SetNav(d); w.Step(1.0 / 60);
        Json r = Cmd(w.board, R"({"op":"road.set","pts":[[-110,0],[-40,0],[0,0],[40,0],[110,0]],"name":"Adopted","oneLane":false,"from":"stake:3"})"); const int a = (int)r["id"].Num();
        CHECK(r["ok"].Bool() && RoadOf(w.board, a)["from"].Str() == "stake:3", "adopted: %s", r.Dump().c_str());
        const std::vector<V2> z{{-10, -6}, {10, -6}, {10, 6}, {-10, 6}}; Cmd(w.board, boxJ(z).c_str()); for (int i = 0; i < 10; i++) w.Step(1.0 / 60);
        Json st = StateOf(w.board); std::vector<int> ids; for (size_t i = 0; i < st["keepOuts"][(size_t)0]["roads"].Size(); i++) ids.push_back((int)st["keepOuts"][(size_t)0]["roads"][i].Num());
        CHECK(ids == std::vector<int>{a}, "the zone lists the adopted road only (%d listed)", (int)ids.size());
        CHECK(RoadOf(w.board, a)["bad"].Num() > 5, "its stretch in the zone cannot be driven: %.0f m", RoadOf(w.board, a)["bad"].Num());
        Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":100,"z":0})"); double near = 1e9;
        double line = 1e9; int lost = 0; bool was = false;
        Run e = Drive(w, "hauler_2", 200, [&] { near = std::min(near, clearOf(x, z)); line = std::min(line, lineOf(w.board, z)); const bool pl = w.board.Runs().at("hauler_2").path.planned; if (was && !pl) lost++; was = pl; });
        printf("    an adopted game road through a zone: %s, the body %.1f m clear of it, its line %.1f m, %d new plan(s) on the way\n", RunName(e), near, line, lost);
        CHECK(e == Run::Parked && near > 0.95, "round the zone, off its road, a metre clear (%.2f)", near);
        CHECK(line > KEEP_CLEAR && lost == 0, "its line %.2f m from it, never thrown out on the way (%d)", line, lost);
    }
    {   // 10. standing in zone A, which overlaps B (one zone then), or in a zone against a 7 m wall: it drives out to open ground and on, never deeper
        for (int two = 0; two < 2; two++) {
            sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {10, 0}, 0); NavData d; d.grid = Land(300, Flat); w.board.SetNav(d); w.Step(1.0 / 60);
            const std::vector<V2> A{{-30, -30}, {20, -30}, {20, 30}, {-30, 30}}, B{{15, -30}, {60, -30}, {60, 30}, {15, 30}};
            Cmd(w.board, boxJ(A, R"(,"name":"A")").c_str()); if (two) Cmd(w.board, boxJ(B, R"(,"name":"B")").c_str());
            Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":0,"z":90})"); auto* x = w.Find("hauler_2"); double deeper = 0; const double z0 = x->p.z;
            Run e = Drive(w, "hauler_2", 200, [&] { if (InPoly(A, x->p) || (two && InPoly(B, x->p))) deeper = std::max(deeper, std::fabs(x->p.x - 10) > 25 ? 99.0 : z0 - x->p.z); });
            printf("    in zone A%s, sent out of it: %s, %s\n", two ? " (B overlapping it)" : "", RunName(e), w.board.Runs().at("hauler_2").why.c_str());
            CHECK(e == Run::Parked && Dist(x->p, {0, 90}) < 2.5 && deeper < 3, "out and there (%.1f m deeper at most)", deeper);
        }
        auto walls = [](double X, double Z) { bool in = std::fabs(X) < 30 && std::fabs(Z) < 30, ring = in && (std::fabs(X) > 24 || std::fabs(Z) > 24), gap = Z < -20 && std::fabs(X) < 6; return ring && !gap ? 7.0 : 0.0; };
        for (double x0 : {12.0, 21.0}) {
            sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {x0, 0}, 0); NavData d; d.grid = Land(260, walls); w.board.SetNav(d); w.Step(1.0 / 60);
            Cmd(w.board, boxJ({{6, -12}, {24, -12}, {24, 12}, {6, 12}}, R"(,"name":"Bank")").c_str());
            Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":-12,"z":0})"); auto* x = w.Find("hauler_2");
            Run e = Drive(w, "hauler_2", 200); printf("    in a zone against a wall, %.0f m from it: %s, %s\n", 24 - x0, RunName(e), w.board.Runs().at("hauler_2").why.c_str());
            CHECK(e == Run::Parked && Dist(x->p, {-12, 0}) < 2.5, "it drives out of the zone and on");
        }
        {   // in zone A, walled in but for a gap, and another zone (Gate) across the gap: it never drives through Gate on its way out of A
            sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {0, 0}, 0); NavData d; d.grid = Land(260, walls); w.board.SetNav(d); w.Step(1.0 / 60);
            const std::vector<V2> gate{{-9, -34}, {9, -34}, {9, -21}, {-9, -21}};
            Cmd(w.board, boxJ({{-12, -12}, {12, -12}, {12, 12}, {-12, 12}}, R"(,"name":"A")").c_str()); Cmd(w.board, boxJ(gate, R"(,"name":"Gate")").c_str());
            Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":0,"z":-70})"); auto* x = w.Find("hauler_2"); bool inGate = false;
            Run e = Drive(w, "hauler_2", 120, [&] { inGate = inGate || InPoly(gate, x->p); }); std::string why = w.board.Runs().at("hauler_2").why; printf("    in zone A, the only way on through zone Gate: %s\n", why.c_str());
            CHECK(e == Run::Blocked && why.find("Gate") != std::string::npos && !inGate, "it does not cross Gate, and says so");
        }
        {   // a zone drawn right beside it (or over it): from 5 m outside to 6 m inside its edge, facing along it, away or into it,
            // and sent off ahead and away: it steers out on its own circle (the old rule left it no room to turn: blocked for good)
            const std::vector<V2> Z{{0, -40}, {60, -40}, {60, 40}, {0, 40}}; int bad = 0, n = 0; std::string say;
            for (double x0 : {-5.0, -2.5, -1.0, 0.0, 1.5, 3.0, 4.5, 6.0}) for (double hd : {0.0, 45.0, 90.0, 180.0, 270.0}) {
                sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {x0, 0}, hd); NavData d; d.grid = Land(300, Flat); w.board.SetNav(d); w.Step(1.0 / 60);
                Cmd(w.board, boxJ(Z, R"(,"name":"Z")").c_str()); auto* x = w.Find("hauler_2");
                Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":-60,"z":50})"); Run e = Drive(w, "hauler_2", 150); n++;
                if (!(e == Run::Parked && Dist(x->p, {-60, 50}) < 3)) { bad++; char b[200]; snprintf(b, sizeof b, " [%.1f m in, facing %.0f: %s]", x0, hd, w.board.Runs().at("hauler_2").why.c_str()); say += b; }
            }
            printf("    a zone drawn beside it, %d starts: %d stuck%s\n", n, bad, say.c_str());
            CHECK(bad == 0, "it gets out from every start");
        }
        {   // sent deeper into the zone it stands in: refused
            sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {10, 0}, 0); NavData d; d.grid = Land(300, Flat); w.board.SetNav(d); w.Step(1.0 / 60);
            Cmd(w.board, boxJ({{-30, -30}, {20, -30}, {20, 30}, {-30, 30}}, R"(,"name":"A")").c_str());
            Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":-5,"z":5})"); auto* x = w.Find("hauler_2"); V2 p0 = x->p;
            Run e = Drive(w, "hauler_2", 30); std::string why = w.board.Runs().at("hauler_2").why; printf("    sent deeper into its zone: %s\n", why.c_str());
            CHECK(e == Run::Blocked && why.find("in keep-out zone A") != std::string::npos && Dist(x->p, p0) < 1, "refused, it stays");
        }
        {   // boxed in by zones on every side: says so
            sim::World w; w.board.PlanOnOwnThread(false); w.Add("hauler_2", {0, 0}, 0); NavData d; d.grid = Land(260, [](double X, double Z) { return std::max(std::fabs(X), std::fabs(Z)) > 20 && std::max(std::fabs(X), std::fabs(Z)) < 26 ? 7.0 : 0.0; }); w.board.SetNav(d); w.Step(1.0 / 60);
            Cmd(w.board, boxJ({{-19, -19}, {19, -19}, {19, 19}, {-19, 19}}, R"(,"name":"Pen")").c_str());
            Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":0,"z":80})"); Run e = Drive(w, "hauler_2", 30); std::string why = w.board.Runs().at("hauler_2").why; printf("    walled in, in a zone: %s\n", why.c_str());
            CHECK(e == Run::Blocked && why.find("no way out") != std::string::npos, "says it cannot get out of the zone");
        }
    }
    {   // 8. no surveyed ground (routes by the roads only): a zone over the only road to the dump: it waits, naming the zone, and never enters it
        sim::World w; w.Quarry(1, true); auto* x = w.Find("hauler_2"); const std::vector<V2> cut{{-150, -105}, {-130, -105}, {-130, -80}, {-150, -80}};
        CHECK(Cmd(w.board, boxJ(cut, R"(,"name":"Cut works")").c_str())["ok"].Bool(), "drawn"); double near = 1e9; std::string why;
        for (int i = 0; i < 60 * 300 && why.find("keep-out zone") == std::string::npos; i++) { w.Step(1.0 / 60); near = std::min(near, clearOf(x, cut)); why = w.board.Runs().at("hauler_2").why; }
        printf("    no ground: %s; %.0f m clear of the zone; %d loads tipped\n", why.c_str(), near, w.board.Runs().at("hauler_2").loads); CHECK(why.find("keep-out zone Cut works") != std::string::npos && near > 0 && w.board.Runs().at("hauler_2").loads == 0, "waits, naming the zone");
    }
}

// ---- whose turn, and stuck or not, by a waiting spot (FLEET_ONLY=turnpast). Live 22 Dec, NE-ORE
// ---- FLEET_ONLY=spotorder: who gets which waiting spot, onto a drawn way in from beside it, and the mod's own log file
// ---- several load points for one dump (FLEET_ONLY=loadpoints): two loaders, each with its own dig and load place, one dump, the
// trucks shared. Each empty truck goes to the point with the fewest trucks at it or on the way
static void TestLoadPoints() {
    using lay::N; using lay::Do; printf("several load points for one dump: trucks go to the least busy one\n");
    auto run = [](bool two, int& loadsA, int& loadsB, int& worstIdle, std::string& plan, bool pauseB) {
        static std::string log; log.clear(); static sim::World* W; sim::World w; W = &w; w.board.PlanOnOwnThread(false); NavData d; d.grid = Land(600, Flat); w.board.SetNav(d);
        w.board.SetLog([](const char* l) { log += l; log += "\n"; if (getenv("FLEET_LOG")) printf("      [%.0f] %s\n", W->t, l); });
        w.Add("large_loader_2", {0, -8}, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_2"}); w.loaders[0].still = true; w.m[0].p = {0, -3.5};
        w.Add("large_loader_3", {0, 112}, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_3"}); w.loaders[1].still = true; w.m[1].p = {0, 116.5};
        w.bucketSeconds = 25;
        const char* T[4] = {"hauler_2", "hauler_3", "hauler_4", "hauler_5"}; for (int i = 0; i < 4; i++) w.Add(T[i], {60.0 + 14 * i, 60}, -90);
        w.Step(1.0 / 60);
        Json a = Cmd(w.board, R"({"op":"dig.here","loader":"large_loader_2","x":0,"z":0,"h":0})"); const int jA = (int)a["job"].Num(), loadA = (int)a["load"].Num();
        const int dump = (int)Do(w, R"({"op":"place.set","kind":"dump","x":-160,"z":60,"h":-90})")["id"].Num();
        Do(w, "{\"op\":\"job.set\",\"id\":" + N(jA) + ",\"dump\":" + N(dump) + ",\"buckets\":3,\"trucks\":[\"hauler_2\",\"hauler_3\",\"hauler_4\",\"hauler_5\"]}");
        int jB = 0, loadB = 0;
        if (two) {
            Json b = Cmd(w.board, R"({"op":"dig.here","loader":"large_loader_3","x":0,"z":120,"h":0})"); jB = (int)b["job"].Num(); loadB = (int)b["load"].Num();
            Json g = Do(w, "{\"op\":\"job.set\",\"id\":" + N(jB) + ",\"buckets\":3,\"group\":" + N(jA) + "}");
            CHECK(g["ok"].Bool(), "a second load point is put on the first one's job (%s)", g["error"].Str().c_str());
            Json st; Json::Parse(w.board.State(true), st); int gA = 0, gB = 0, dB = 0; for (size_t i = 0; i < st["jobs"].Size(); i++) { const Json& q = st["jobs"][i]; if ((int)q["id"].Num() == jA) gA = (int)q["group"].Num(); if ((int)q["id"].Num() == jB) { gB = (int)q["group"].Num(); dB = (int)q["dump"].Num(); } }
            CHECK(gA && gA == gB && dB == dump, "both are one group, with the one dump (group %d and %d, dump %d)", gA, gB, dB);
            Do(w, "{\"op\":\"job.start\",\"id\":" + N(jB) + "}");
        }
        Do(w, "{\"op\":\"job.start\",\"id\":" + N(jA) + "}");
        loadsA = loadsB = 0; worstIdle = 0; int idle = 0; std::map<std::string, bool> was; bool paused = false; int toBAfter = 0, pausedOut = 0, edits = 0;
        const int secs = 30 * 60;
        for (int i = 0; i < 60 * secs; i++) {
            w.Step(1.0 / 60);
            if (i % 60) continue;
            if (pauseB && !paused && w.t > 600) { Do(w, "{\"op\":\"job.pause\",\"id\":" + N(jB) + "}"); paused = true; }
            int atA = 0, atB = 0;
            for (auto& kv : w.board.Runs()) {
                const auto& r = kv.second; if (r.name.rfind("hauler", 0)) continue;
                const bool ld = r.st == Run::Loading; if (ld && !was[r.name]) { (r.goal == loadA ? loadsA : loadsB)++; }
                was[r.name] = ld;
                const bool coming = !r.loaded && (r.st == Run::ToLoad || r.st == Run::Loading);
                if (coming && r.goal == loadA) atA++; if (coming && r.goal == loadB) atB++;
                if (paused && w.t > 700 && r.st == Run::ToLoad && r.goal == loadB && !r.holdsGoal) toBAfter++;   // (the one whose turn it is there stays in the bay)
                if (paused && w.t > 620 && r.why == "paused") if (auto* x = w.Find(r.name); x && Dist(x->p, V2{0, 120}) > 30) pausedOut++;
            }
            // a truck waits at one while nobody is at, or on the way to, the other
            if (two && !paused && ((atA >= 3 && atB == 0) || (atB >= 3 && atA == 0))) { idle++; worstIdle = std::max(worstIdle, idle); } else idle = 0;
            // the trucks of a group, as the page edits them: put on a point it is on already (by way of the other), a truck goes on hauling
            // with its figures; taken off by way of the other point, it is off both
            if (two && !pauseB && !edits && w.t > 900) {
                edits = 1; std::string onB, onA; Json st; Json::Parse(w.board.State(true), st);
                for (size_t k = 0; k < st["jobs"].Size(); k++) { const Json& q = st["jobs"][k]; if (q["trucks"].Size()) ((int)q["id"].Num() == jB ? onB : onA) = q["trucks"][(size_t)0].Str(); }
                if (!onB.empty()) {
                    int loads0 = 0, st0 = 0; for (auto& kv : w.board.Runs()) if (kv.first == onB) { loads0 = kv.second.loads; st0 = (int)kv.second.st; }
                    Do(w, "{\"op\":\"job.set\",\"id\":" + N(jA) + ",\"addTruck\":\"" + onB + "\"}");
                    int loads1 = -1, st1 = -1, job1 = 0; for (auto& kv : w.board.Runs()) if (kv.first == onB) { loads1 = kv.second.loads; st1 = (int)kv.second.st; job1 = kv.second.job; }
                    CHECK(job1 == jB && st1 == st0 && loads1 == loads0, "a truck put on a load point while it is on the other stays as it is (job %d, state %d then %d, loads %d then %d)", job1, st0, st1, loads0, loads1);
                    Do(w, "{\"op\":\"job.set\",\"id\":" + N(jA) + ",\"removeTruck\":\"" + onB + "\"}");
                    Json s2; Json::Parse(w.board.State(true), s2); int on = 0; for (size_t k = 0; k < s2["jobs"].Size(); k++) for (size_t t = 0; t < s2["jobs"][k]["trucks"].Size(); t++) on += s2["jobs"][k]["trucks"][t].Str() == onB;
                    CHECK(on == 0, "taken off by way of the other load point, it is off both (still on %d)", on);
                    Do(w, "{\"op\":\"job.set\",\"id\":" + N(jA) + ",\"addTruck\":\"" + onB + "\"}");
                } else CHECK(false, "a truck is on the second load point after 15 min");
            }
        }
        if (pauseB) CHECK(toBAfter == 0, "a paused load point gets no more trucks: %d truck-seconds on the way to it", toBAfter);
        if (pauseB) CHECK(pausedOut == 0, "no truck stands paused out on the road: %d truck-seconds", pausedOut);
        plan = w.board.PlanJson();
        if (getenv("FLEET_DBG")) for (auto& kv : w.board.Runs()) printf("      %s job %d st %d why %s\n", kv.first.c_str(), kv.second.job, (int)kv.second.st, kv.second.why.c_str());
    };
    int a1, b1, i1, a2, b2, i2, a3, b3, i3; std::string p1, p2, p3;
    run(false, a1, b1, i1, p1, false); printf("  one load point, 4 trucks, 30 min: %d loads\n", a1);
    run(true, a2, b2, i2, p2, false); printf("  two load points, 4 trucks, 30 min: %d and %d loads; longest with 3 at one and none at the other %d s\n", a2, b2, i2);
    CHECK(a2 >= 3 && b2 >= 3, "both load points load trucks (%d and %d)", a2, b2);
    CHECK(a2 + b2 > a1, "two load points load more than one (%d against %d)", a2 + b2, a1);
    CHECK(i2 < 45, "no three trucks at one point while the other has none for long (%d s)", i2);
    CHECK(p2.find("\"group\"") != std::string::npos && p1.find("\"group\"") == std::string::npos, "the plan keeps the group, and has none for a job on its own");
    run(true, a3, b3, i3, p3, true); printf("  two load points, the second paused after 10 min: %d and %d loads\n", a3, b3);
    CHECK(a3 > a2 * 0.8, "with one point paused the trucks all load at the other (%d there)", a3);
    {   // the plan read back: the group is still there; a plan from before has none and loads as it did
        Board b2; std::string err; const bool ok = b2.LoadPlan(p2, &err); Json st; Json::Parse(b2.State(true), st); int n = 0; for (size_t i = 0; i < st["jobs"].Size(); i++) n += (int)st["jobs"][i]["group"].Num() > 0;
        CHECK(ok && n == 2 && b2.PlanJson() == p2, "read back, both jobs are still one group and the plan is the same (%d of %d jobs; %s)", n, (int)st["jobs"].Size(), err.c_str());
        Board b1; CHECK(b1.LoadPlan(p1, &err) && b1.PlanJson() == p1, "a plan with one job on its own reads back as it was (%s)", err.c_str());
    }
}

static void TestSpotOrder() {
    using lay::N; using lay::Do; printf("waiting spots in the order trucks get there, a drawn way in from beside it, the log file\n");
    {   // 1. three spots in a row on the way in. The far truck is promised spot 1 first; the near one must not be sent to spot 2, in its way
        static std::string log; log.clear(); static sim::World* W; sim::World w; W = &w; w.board.PlanOnOwnThread(false); NavData d; d.grid = Land(500, Flat); w.board.SetNav(d);
        w.board.SetLog([](const char* l) { log += l; log += "\n"; if (getenv("FLEET_LOG")) printf("      [%.0f] %s\n", W->t, l); });
        w.Add("large_loader_2", {0, -8}, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_2"}); w.loaders[0].still = true; w.m[0].p = {0, -3.5}; w.bucketSeconds = 30;
        w.Add("hauler_2", {185, -30}, -90); w.Add("hauler_3", {100, -30}, -90); w.Add("hauler_4", {24, -24}, -90);   // far, near, and the one that is loaded first
        w.Step(1.0 / 60);
        Json dh = Cmd(w.board, R"({"op":"dig.here","loader":"large_loader_2","x":0,"z":0,"h":0})"); const int job = (int)dh["job"].Num(), load = (int)dh["load"].Num();
        const int dump = (int)Do(w, R"({"op":"place.set","kind":"dump","x":-150,"z":-60,"h":-90})")["id"].Num();
        Do(w, "{\"op\":\"job.set\",\"id\":" + N(job) + ",\"dump\":" + N(dump) + ",\"buckets\":3,\"trucks\":[\"hauler_4\"]}");
        const V2 S[3] = {{42, -30}, {57, -30}, {72, -30}};
        Do(w, "{\"op\":\"place.set\",\"id\":" + N(load) + ",\"waits\":[[42,-30,-90],[57,-30,-90],[72,-30,-90]]}");
        Do(w, "{\"op\":\"job.start\",\"id\":" + N(job) + "}");
        // (the place is taken; the far one is put on the job and is promised spot 1 where it stands; then the near one)
        for (int i = 0; i < 60 * 4; i++) w.Step(1.0 / 60);
        Do(w, "{\"op\":\"job.set\",\"id\":" + N(job) + ",\"trucks\":[\"hauler_4\",\"hauler_2\"]}");
        for (int i = 0; i < 60 * 3; i++) w.Step(1.0 / 60);
        int far0 = -9; for (auto& kv : w.board.Runs()) if (kv.first == "hauler_2") far0 = kv.second.queueFor == load ? kv.second.queueSlot : -1;
        CHECK(far0 == 0, "the far truck is promised spot 1 first (the test's own setting up): %d", far0 + 1);
        Do(w, "{\"op\":\"job.set\",\"id\":" + N(job) + ",\"trucks\":[\"hauler_4\",\"hauler_2\",\"hauler_3\"]}");
        int slot2 = -9, slot3 = -9, first3 = -9; double d2 = 99, d3 = 99;
        for (int i = 0; i < 60 * 55; i++) {
            w.Step(1.0 / 60);
            for (auto& kv : w.board.Runs()) { const auto& r = kv.second; auto* x = w.Find(kv.first); if (!x || r.queueFor != load || r.queueSlot < 0) continue;
                if (kv.first == "hauler_3" && first3 == -9 && !r.ask && !r.planning) first3 = r.queueSlot;
                if (std::fabs(x->v) < 0.1 && r.path.Length() - r.s < 2) { const double dd = Dist(x->p, S[r.queueSlot]); if (kv.first == "hauler_2") { slot2 = r.queueSlot; d2 = dd; } if (kv.first == "hauler_3") { slot3 = r.queueSlot; d3 = dd; } } }
        }
        auto count = [&](const char* q) { int n = 0; for (size_t p = log.find(q); p != std::string::npos; p = log.find(q, p + 1)) n++; return n; };
        printf("  the near truck's first spot %d, it stands at spot %d (%.1f m off); the far one at spot %d (%.1f m off); %d times a way round another, %d stuck\n", first3 + 1, slot3 + 1, d3, slot2 + 1, d2, count(": round hauler"), count("stuck"));
        CHECK(slot3 == 0 && d3 < 9, "the truck that gets there first stands at spot 1 (it is at %d, %.1f m off)", slot3 + 1, d3);
        CHECK(slot2 == 1 && d2 < 9, "and the one that came after it at spot 2 (it is at %d, %.1f m off)", slot2 + 1, d2);
        CHECK(count(": round hauler") == 0 && count("stuck") == 0, "nobody has to find a way round a truck at a spot: %d, %d stuck", count(": round hauler"), count("stuck"));
    }
    for (int skew : {0, 30}) {   // 1c. the way to a free spot goes through a truck that waits at another one, in a cut with no room to pass (live 25 Dec, NE-ORE: spot 2 past
        // spot 3, not in a row by 0.1 m; the one behind stood there, its tail in the way out of the loaded one, and that one gave way to it). They change spots
        static std::string log; log.clear(); static sim::World* W; sim::World w; W = &w; w.board.PlanOnOwnThread(false); NavData d;
        d.grid = Land(500, [](double x, double z) { return x > 52 && std::fabs(z + 30) > 8 ? 12.0 : 0.0; }); w.board.SetNav(d);
        w.board.SetLog([](const char* l) { log += l; log += "\n"; if (getenv("FLEET_LOG")) printf("      [%.0f] %s\n", W->t, l); });
        w.Add("large_loader_2", {0, -8}, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_2"}); w.loaders[0].still = true; w.m[0].p = {0, -3.5}; w.bucketSeconds = 70;
        w.Add("hauler_2", {150, -30}, -90); w.Add("hauler_3", {100, -30}, -90); w.Add("hauler_4", {24, -24}, -90);
        w.Step(1.0 / 60);
        Json dh = Cmd(w.board, R"({"op":"dig.here","loader":"large_loader_2","x":0,"z":0,"h":0})"); const int job = (int)dh["job"].Num(), load = (int)dh["load"].Num();
        const int dump = (int)Do(w, R"({"op":"place.set","kind":"dump","x":-150,"z":-60,"h":-90})")["id"].Num();
        Do(w, "{\"op\":\"job.set\",\"id\":" + N(job) + ",\"dump\":" + N(dump) + ",\"buckets\":3,\"trucks\":[\"hauler_4\"]}");
        const V2 S[2] = {{64, -30}, {36, -62}};
        Do(w, "{\"op\":\"place.set\",\"id\":" + N(load) + ",\"waits\":[[64,-30," + N(-90 - skew) + "]]}");
        Do(w, "{\"op\":\"job.start\",\"id\":" + N(job) + "}");
        for (int i = 0; i < 60 * 4; i++) w.Step(1.0 / 60);
        Do(w, "{\"op\":\"job.set\",\"id\":" + N(job) + ",\"trucks\":[\"hauler_4\",\"hauler_3\"]}");
        for (int i = 0; i < 60 * 30; i++) w.Step(1.0 / 60);
        const double at3 = Dist(w.Find("hauler_3")->p, S[0]);
        Do(w, "{\"op\":\"place.set\",\"id\":" + N(load) + ",\"waits\":[[64,-30," + N(-90 - skew) + "],[36,-62,180]]}");
        Do(w, "{\"op\":\"job.set\",\"id\":" + N(job) + ",\"trucks\":[\"hauler_4\",\"hauler_3\",\"hauler_2\"]}");
        double both = -1; const double t0 = w.t;
        for (int i = 0; i < 60 * 100 && both < 0; i++) { w.Step(1.0 / 60); if (Dist(w.Find("hauler_2")->p, S[0]) < 4.5 && std::fabs(w.Find("hauler_2")->v) < 0.1 && Dist(w.Find("hauler_3")->p, S[1]) < 4.5 && std::fabs(w.Find("hauler_3")->v) < 0.1) both = w.t - t0; }
        int n = 0; for (size_t p = log.find("change waiting spots"); p != std::string::npos; p = log.find("change waiting spots", p + 1)) n++;
        printf("  a truck in the way to a free spot, at a spot itself, set %d deg across the way: %s after %.0f s, changed %d times (it stood %.1f m from its own)\n", skew, both < 0 ? "still in the way" : "both at a spot", both < 0 ? w.t - t0 : both, n, at3);
        CHECK(at3 < 4.5, "the first one waits at the spot in the cut (the test's own setting up): %.1f m off", at3);
        CHECK(both >= 0, "the one at the spot in the way goes on to the free one, and the one behind takes its spot");
        CHECK(n == 1, "they change spots once (%d)", n);
    }
    for (V2 spot : {V2{40, -37}, V2{36, -22}}) {   // 1d. a waiting spot just past the end of the one-lane road in: the truck that stands there keeps no claim on that road, so the loaded one goes out by it
        static std::string log; log.clear(); static sim::World* W; sim::World w; W = &w; w.board.PlanOnOwnThread(false); NavData d;
        d.grid = Land(500, [](double x, double z) { return x > 56 && std::fabs(z + 30) > 5 ? 12.0 : 0.0; }); w.board.SetNav(d);
        w.board.SetLog([](const char* l) { log += l; log += "\n"; if (getenv("FLEET_LOG")) printf("      [%.0f] %s\n", W->t, l); });
        w.Add("large_loader_2", {0, -8}, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_2"}); w.loaders[0].still = true; w.m[0].p = {0, -3.5}; w.bucketSeconds = 25;
        w.Add("hauler_3", {110, -30}, -90); w.Add("hauler_4", {24, -24}, -90); w.Step(1.0 / 60);
        Do(w, R"({"op":"road.set","name":"Way in","lanes":"one","pts":[[190,-30],[120,-30],[44,-30]]})");
        Json dh = Cmd(w.board, R"({"op":"dig.here","loader":"large_loader_2","x":0,"z":0,"h":0})"); const int job = (int)dh["job"].Num(), load = (int)dh["load"].Num();
        const int dump = (int)Do(w, R"({"op":"place.set","kind":"dump","x":205,"z":-30,"h":90})")["id"].Num();
        Do(w, "{\"op\":\"job.set\",\"id\":" + N(job) + ",\"dump\":" + N(dump) + ",\"buckets\":3,\"trucks\":[\"hauler_4\"]}");
        Do(w, "{\"op\":\"place.set\",\"id\":" + N(load) + ",\"waits\":[[" + N((int)spot.x) + "," + N((int)spot.z) + ",-90]]}");
        Do(w, "{\"op\":\"job.start\",\"id\":" + N(job) + "}"); for (int i = 0; i < 60 * 4; i++) w.Step(1.0 / 60);
        Do(w, "{\"op\":\"job.set\",\"id\":" + N(job) + ",\"trucks\":[\"hauler_4\",\"hauler_3\"]}");
        double at = 1e9, out = -1, full = -1; for (int i = 0; i < 60 * 300 && out < 0; i++) { w.Step(1.0 / 60); auto* h4 = w.Find("hauler_4"); if (full < 0) at = std::min(at, Dist(w.Find("hauler_3")->p, spot)); if (full < 0 && w.board.Runs().at("hauler_4").st == Run::ToDump) full = w.t; if (h4->p.x > 100) out = w.t; }
        printf("  a truck at a spot just past the one-lane road's end (%.1f m from it): the loaded one %s\n", at, out < 0 ? "never got out" : ("is through " + std::to_string((int)(out - full)) + " s after it was full").c_str());
        CHECK(at < 4.5 && full > 0, "one waits at the spot, the other is loaded (the test's own setting up): %.1f m off", at);
        CHECK(out > 0 && out - full < 90, "the loaded truck goes out past the one at the spot: %.0f s", out < 0 ? -1.0 : out - full);
    }
    {   // 2. a drawn way in, and a truck that stands beside its first point, or a little past it, facing along it: on, forwards
        auto grid = MakeCostGrid(*Land(300, Flat)); auto net = BuildNet({}, grid.get());
        struct C { V2 from; double off; const char* what; } cs[] = {{{39, 2}, 10, "1 m along it, 2 m to the side, 10 deg off"}, {{43, -1.5}, -8, "3 m short of its first point, 1.5 m to the side"}, {{30, 3}, 0, "10 m along it, 3 m to the side"}, {{36, 0.4}, 12, "4 m along it and nearly on it"}};
        for (auto& c : cs) {
            RouteAsk q; q.wb = 4.9; q.lr = 3.0; q.radius = 1.15 * (1.9 * std::cos(40 * DEG) + 3.0) / std::sin(40 * DEG); q.from = c.from; q.h = HeadingOf(V2{-1, 0}) + c.off * DEG; q.to = {0, 0}; q.toH = HeadingOf(V2{-1, 0}); q.hasH = true;
            auto M = std::make_shared<fb::ManualAsk>(); M->entry = {{40, 0}, {0, 0}}; M->place = "Load 1"; M->ownOk = true; M->ownTo = q.to; M->ownToH = q.toH; M->ownHasH = true; q.manual = M;
            RouteAnswer a = fb::PlanManual(q, *net, *grid);
            const bool fwd = a.ok && a.path.back <= 0 && a.path.backOut.empty() && a.path.turn.empty() && a.path.backIn.empty();
            const double end = a.ok ? Dist(a.path.pts.back().p, q.to) : 99;
            printf("  %s: %s, %.0f m%s%s\n", c.what, a.ok ? "a way" : a.why.c_str(), a.ok ? a.path.Length() : 0.0, fwd ? ", forwards all the way" : a.ok ? ", backing or turning round" : "", a.entryNote.empty() ? "" : ", not by the drawn way in");
            CHECK(fwd && a.path.Length() < Dist(c.from, q.to) + 6 && end < 0.5 && a.entryNote.empty(), "%s: forwards onto the drawn way in and along it to the mark (%s, %.0f m, ends %.1f m off)", c.what, a.ok ? "a way" : a.why.c_str(), a.ok ? a.path.Length() : 0.0, end);
        }
    }
    for (double gap : {15.0, 12.0}) {   // 1b. the line moves up: three spots in a row (15 m apart, and 12), five trucks. When the front spot comes free those behind drive on to it, and a truck
        // that comes later takes the spot at the end: never one ahead of a truck that has waited longer
        static std::string log; log.clear(); static sim::World* W; sim::World w; W = &w; w.board.PlanOnOwnThread(false); NavData d; d.grid = Land(500, Flat); w.board.SetNav(d);
        w.board.SetLog([](const char* l) { log += l; log += "\n"; if (getenv("FLEET_LOG")) printf("      [%.0f] %s\n", W->t, l); });
        w.Add("large_loader_2", {0, -8}, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_2"}); w.loaders[0].still = true; w.m[0].p = {0, -3.5}; w.bucketSeconds = 30;
        const char* T[5] = {"hauler_2", "hauler_3", "hauler_4", "hauler_5", "hauler_6"}; for (int i = 0; i < 5; i++) w.Add(T[i], {30.0 + 22 * i, -30}, -90);
        w.Step(1.0 / 60);
        Json dh = Cmd(w.board, R"({"op":"dig.here","loader":"large_loader_2","x":0,"z":0,"h":0})"); const int job = (int)dh["job"].Num(), load = (int)dh["load"].Num();
        const int dump = (int)Do(w, R"({"op":"place.set","kind":"dump","x":150,"z":45,"h":90})")["id"].Num();
        Do(w, "{\"op\":\"job.set\",\"id\":" + N(job) + ",\"dump\":" + N(dump) + ",\"buckets\":3,\"trucks\":[\"hauler_2\",\"hauler_3\",\"hauler_4\",\"hauler_5\",\"hauler_6\"]}");
        Do(w, "{\"op\":\"place.set\",\"id\":" + N(load) + ",\"waits\":[[42,-30,-90],[" + N(42 + gap) + ",-30,-90],[" + N(42 + 2 * gap) + ",-30,-90]]}");
        Do(w, "{\"op\":\"job.start\",\"id\":" + N(job) + "}");
        int empty = 0; double sentAt = -1;
        int ahead = 0, loads = 0; std::map<std::string, bool> was, held; std::map<std::string, int> slotWas; std::string who;
        for (int i = 0; i < 60 * 60 * 20; i++) {
            w.Step(1.0 / 60); if (i % 60) continue;
            std::vector<const TruckRun*> q; for (auto& kv : w.board.Runs()) { const auto& r = kv.second; if (r.queueFor == load && r.goal == load && r.queueSlot >= 0 && r.spotAt >= 0 && !r.holdsGoal) q.push_back(&r);
                const bool ld = r.st == Run::Loading; if (ld && !was[r.name]) { loads++; if (sentAt >= 0) empty += (int)(w.t - sentAt); sentAt = -1; } if (!ld && was[r.name]) sentAt = w.t; was[r.name] = ld; }
            // a truck is given a spot ahead of one that stands waiting in the row; or the turn while one stands ahead of it
            for (auto& kv : w.board.Runs()) { const auto& r = kv.second; if (r.name.rfind("hauler", 0)) continue;
                const int sl = r.queueFor == load && r.goal == load ? r.queueSlot : -1; const bool fresh = sl >= 0 && slotWas.count(r.name) && slotWas[r.name] < 0, turn = r.holdsGoal && r.goal == load && !held[r.name];
                for (auto* a : q) if (a != &r && ((fresh && a->queueSlot > sl) || (turn && slotWas[r.name] > a->queueSlot && slotWas[r.name] >= 0))) { ahead++; if (who.empty()) who = r.name + (fresh ? " put ahead of " : " called before ") + a->name + " at " + std::to_string((int)w.t) + " s"; }
                if (!(r.holdsGoal && r.goal == load)) slotWas[r.name] = sl; held[r.name] = r.holdsGoal && r.goal == load; }
        }
        auto count = [&](const char* k) { int n = 0; for (size_t p = log.find(k); p != std::string::npos; p = log.find(k, p + 1)) n++; return n; };
        printf("  the line at three spots in a row %.0f m apart, 5 trucks, 20 min: %d loads, the bay empty %d s between trucks, moved up %d times, %d times a truck was put or called ahead of one waiting in front of it%s%s, backed onto a spot or went on past it %d times\n", gap, loads, empty, count("moves up from"), ahead, who.empty() ? "" : ": ", who.c_str(), count("could only back onto"));
        if (gap > 13) CHECK(count("moves up from") >= 3, "trucks at spots move up when the one ahead comes free (%d times)", count("moves up from"));
        CHECK(ahead == 0, "no truck is put, or called, ahead of one that waits in front of it (%d times%s%s)", ahead, who.empty() ? "" : ": ", who.c_str());
        CHECK(count("could only back onto") == 0, "none is sent to a spot it can only back onto: %d", count("could only back onto"));
        CHECK(loads >= 8, "and they haul: %d loads in 20 min", loads);
    }
    {   // 3. the log file: one file, the last two hours
        const std::string file = std::string(getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp") + "/fleet_board_test.log"; remove(file.c_str());
        auto read = [&] { std::vector<std::string> l; if (FILE* f = fopen(file.c_str(), "rb")) { char b[512]; while (fgets(b, sizeof b, f)) l.push_back(b); fclose(f); } return l; };
        const std::time_t t0 = 1798000000;
        { fb::RollLog L; L.Open(file, t0); for (int i = 0; i < 3 * 3600; i += 20) L.Line("line " + std::to_string(i), t0 + i); }
        auto l = read(); const size_t n1 = l.size();
        CHECK(n1 >= 2 * 3600 / 20 - 1 && n1 <= 2 * 3600 / 20 + 300 / 20 + 2, "after three hours of lines the file holds the last two: %zu lines", n1);
        CHECK(!l.empty() && l.back().find("line 10780") != std::string::npos && l.front().find("line 0\n") == std::string::npos, "the newest line is there and the oldest is gone: %s", l.empty() ? "" : l.front().c_str());
        { fb::RollLog L; L.Open(file, t0 + 3 * 3600 + 3600); L.Line("after a restart", t0 + 4 * 3600); }
        l = read();
        CHECK(l.size() < n1 / 2 + 3 && l.size() > 10 && l.back().find("after a restart") != std::string::npos, "started again an hour later: the hour that is still within two is kept, and added to (%zu lines)", l.size());
        { fb::RollLog L; L.Open(file, t0 + 9 * 3600); }
        CHECK(read().empty(), "started again much later: nothing old is kept (%zu lines)", read().size());
        remove(file.c_str());
    }
}

// a truck stays at its waiting spot until the one before it is out of the way (live 24 Dec, Load 1: called up with it 22 to 35 m off)
static void TestWaitTillClear() {
    using lay::N; using lay::Do; printf("trucks at waiting spots wait until the one before is clear\n");
    for (int lay = 0; lay < 3; lay++) {   // spots on the way out; the live layout's (35 m off, side by side); at the dump, on its way out
        static std::string log; log.clear(); static sim::World* W; sim::World w; W = &w; w.board.PlanOnOwnThread(false); NavData d; d.grid = Land(500, Flat); w.board.SetNav(d);
        w.board.SetLog([](const char* l) { log += l; log += "\n"; if (getenv("FLEET_LOG")) printf("      [%.0f] %s\n", W->t, l); });
        w.Add("large_loader_2", {0, -8}, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_2"}); w.loaders[0].still = true; w.m[0].p = {0, -3.5}; w.bucketSeconds = lay == 2 ? 8 : 25;
        const char* T[4] = {"hauler_2", "hauler_3", "hauler_4", "hauler_5"}; for (int i = 0; i < 4; i++) w.Add(T[i], {40.0 + 22 * i, -34}, -90);
        w.Step(1.0 / 60);
        Json dh = Cmd(w.board, R"({"op":"dig.here","loader":"large_loader_2","x":0,"z":0,"h":0})"); const int job = (int)dh["job"].Num(), load = (int)dh["load"].Num();
        const int dump = (int)Do(w, R"({"op":"place.set","kind":"dump","x":170,"z":-60,"h":90})")["id"].Num();
        Do(w, "{\"op\":\"job.set\",\"id\":" + N(job) + ",\"dump\":" + N(dump) + ",\"buckets\":3,\"trucks\":[\"hauler_2\",\"hauler_3\",\"hauler_4\",\"hauler_5\"]}");
        const int at = lay == 2 ? dump : load;
        Do(w, "{\"op\":\"place.set\",\"id\":" + N(at) + (lay == 0 ? ",\"waits\":[[42,-30,-90],[57,-30,-90]]}" : lay == 1 ? ",\"waits\":[[36,-28,-142],[24,-38,-100]]}" : ",\"waits\":[[130,-60,90],[115,-60,90]]}"));
        Do(w, "{\"op\":\"job.start\",\"id\":" + N(job) + "}");
        const V2 P = [&] { Json s = StateOf(w.board); for (size_t i = 0; i < s["places"].Size(); i++) if ((int)s["places"][i]["id"].Num() == at) return V2{s["places"][i]["x"].Num(), s["places"][i]["z"].Num()}; return V2{}; }();
        std::map<std::string, bool> held, spot; std::string last; double least = 1e9, sum = 0, worst = 0; int n = 0, loads = 0; std::map<std::string, double> movedAt; std::map<std::string, V2> movedP; std::map<std::string, Run> was;
        for (int i = 0; i < 60 * 60 * 15; i++) {
            w.Step(1.0 / 60);
            for (auto& kv : w.board.Runs()) { const auto& r = kv.second; auto* x = w.Find(kv.first); if (!x || kv.first.rfind("hauler", 0)) continue;
                const bool h = r.holdsGoal && r.goal == at;
                if (h && !held[kv.first] && spot[kv.first] && !last.empty() && last != kv.first) { const double g = Dist(w.Find(last)->p, P); least = std::min(least, g); sum += g; n++; }
                held[kv.first] = h; spot[kv.first] = r.queueFor == at && r.queueSlot >= 0;
                if (r.st != was[kv.first]) { if (r.st == Run::Loading) loads++; if (r.goal == at && (r.st == Run::Loading || r.st == Run::Tipping)) last = kv.first; was[kv.first] = r.st; }
                if (Dist(movedP[kv.first], x->p) > 0.5) { movedP[kv.first] = x->p; movedAt[kv.first] = w.t; } worst = std::max(worst, w.t - movedAt[kv.first]); }
        }
        const char* what[3] = {"spots on the way out", "spots side by side 35 m off", "spots before the dump"};
        printf("  %s: called up %d times, the one before %.0f m from the place at least, %.0f m on average; %d loads in 15 min, longest standstill %.0f s\n", what[lay], n, n ? least : 0, n ? sum / n : 0, loads, worst);
        CHECK(n >= 2 && least > 38, "%s: nobody sets off from a waiting spot before the one ahead is clear: %.0f m (%d times)", what[lay], least, n);
        CHECK(loads >= 6 && worst < 300, "%s: and it goes on: %d loads, longest standstill %.0f s", what[lay], loads, worst);
        CHECK(log.find("stuck") == std::string::npos, "%s: nobody is stuck", what[lay]);
    }
}
// more than three waiting spots: seven in a row, 90 m long, eight trucks
// a mod's loader with twice the bucket is put on a job: as much a truck as before, unless the number is given with it
static void TestScoop() {
    using lay::N; using lay::Do; printf("a loader with a bigger bucket\n");
    sim::World w; w.Add("large_loader_2", {0, -8}, 0); w.Add("big_loader", {20, -8}, 0).scoop = 1.96; w.Add("hauler_2", {40, -30}, -90); w.Step(1.0 / 60);
    const int a = (int)Cmd(w.board, R"({"op":"dig.here","loader":"large_loader_2","x":0,"z":0,"h":0})")["job"].Num(), b = (int)Cmd(w.board, R"({"op":"dig.here","loader":"big_loader","x":60,"z":0,"h":0})")["job"].Num();
    auto n = [&](int id) { Json s = StateOf(w.board); for (size_t i = 0; i < s["jobs"].Size(); i++) if ((int)s["jobs"][i]["id"].Num() == id) return (int)s["jobs"][i]["buckets"].Num(); return -1; };
    CHECK(n(a) == 2 && n(b) == 1, "a new job: 2 of the game's own loader's buckets, 1 of the big one's: %d and %d", n(a), n(b));
    Do(w, "{\"op\":\"job.set\",\"id\":" + N(b) + ",\"loader\":\"\"}"); CHECK(n(b) == 1, "its loader taken off: %d", n(b));
    Do(w, "{\"op\":\"job.set\",\"id\":" + N(a) + ",\"buckets\":4}"); Do(w, "{\"op\":\"job.set\",\"id\":" + N(a) + ",\"loader\":\"big_loader\"}"); CHECK(n(a) == 2, "4 become 2: %d", n(a));
    Do(w, "{\"op\":\"job.set\",\"id\":" + N(a) + ",\"loader\":\"large_loader_2\"}"); CHECK(n(a) == 4, "and 4 again: %d", n(a));
    Do(w, "{\"op\":\"job.set\",\"id\":" + N(a) + ",\"loader\":\"big_loader\",\"buckets\":3}"); CHECK(n(a) == 3, "a number given with it is kept: %d", n(a));
    Do(w, "{\"op\":\"job.set\",\"id\":" + N(a) + ",\"loader\":\"large_loader_2\",\"buckets\":3}"); Do(w, "{\"op\":\"job.set\",\"id\":" + N(a) + ",\"loader\":\"big_loader\"}"); CHECK(n(a) == 1, "3 become 1, not 2 (a third more than before, and it ran over the sides): %d", n(a));
}
static void TestLongRow() {
    using lay::N; using lay::Do; printf("a long row of waiting spots\n");
    sim::World w; w.board.PlanOnOwnThread(false); NavData d; d.grid = Land(500, Flat); w.board.SetNav(d);
    w.Add("large_loader_2", {0, -8}, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_2"}); w.loaders[0].still = true; w.m[0].p = {0, -3.5}; w.bucketSeconds = 25;
    std::string l; for (int i = 0; i < 8; i++) { const std::string n = "hauler_" + N(i + 2); w.Add(n, {40.0 + 18 * i, -30}, -90); l += (i ? ",\"" : "\"") + n + "\""; } w.Step(1.0 / 60);
    Json dh = Cmd(w.board, R"({"op":"dig.here","loader":"large_loader_2","x":0,"z":0,"h":0})"); const int job = (int)dh["job"].Num(), load = (int)dh["load"].Num();
    const int dump = (int)Do(w, R"({"op":"place.set","kind":"dump","x":120,"z":60,"h":90})")["id"].Num();
    Do(w, "{\"op\":\"job.set\",\"id\":" + N(job) + ",\"dump\":" + N(dump) + ",\"buckets\":3,\"trucks\":[" + l + "]}");
    std::string a; for (int i = 0; i < 7; i++) a += (i ? ",[" : "[") + N(42 + 15 * i) + ",-30,-90]"; Do(w, "{\"op\":\"place.set\",\"id\":" + N(load) + ",\"waits\":[" + a + "]}");
    Do(w, "{\"op\":\"job.start\",\"id\":" + N(job) + "}");
    int deepest = -1, most = 0, loads = 0, ahead = 0; std::map<std::string, Run> was; std::map<std::string, bool> held; std::map<std::string, int> slot;
    for (int i = 0; i < 60 * 60 * 20; i++) {
        w.Step(1.0 / 60); if (i % 30) continue; int at = 0;
        for (auto& kv : w.board.Runs()) { const auto& r = kv.second; if (kv.first.rfind("hauler", 0)) continue;
            const bool h = r.holdsGoal && r.goal == load;
            if (h && !held[kv.first] && slot[kv.first] > 0) for (auto& o : w.board.Runs()) if (o.first != kv.first && o.second.goal == load && o.second.queueFor == load && o.second.spotAt >= 0 && o.second.queueSlot >= 0 && o.second.queueSlot < slot[kv.first]) { ahead++; break; }
            held[kv.first] = h; slot[kv.first] = r.queueFor == load && r.goal == load ? r.queueSlot : -1;
            if (r.queueFor == load && r.goal == load && r.spotAt >= 0) { at++; deepest = std::max(deepest, r.queueSlot); }
            if (r.st != was[kv.first]) { if (r.st == Run::Loading) loads++; was[kv.first] = r.st; } }
        most = std::max(most, at);
    }
    printf("  seven spots in a row, 8 trucks, 20 min: %d loads, up to %d trucks at spots, the last one used %d, %d times one was called past a truck ahead of it\n", loads, most, deepest + 1, ahead);
    CHECK(most >= 5 && deepest >= 4, "the spots past the third are used: %d trucks at once, up to spot %d", most, deepest + 1);
    CHECK(ahead == 0, "called in turn (%d not)", ahead); CHECK(loads >= 8, "and it goes on: %d loads", loads);
}
static void TestTurnPast() {
    using lay::N; using lay::Do; printf("the turn at a place, a one-lane road and a waiting spot\n");
    struct Out { int loads = 0, least = 1 << 30, handed = 0, stucks = 0, stuckAll = 0, changed = 0; double worst = 0, atSpot = 0; std::string where, log; };
    // a loader at 0,0, quick loading; the dump 260 m east, a one-lane road that ends 38 m short of it, and one waiting spot for the dump
    // before the road's near end. With the dump taken and the spot taken, the next truck drives on and waits by the dump, past the road:
    // the room there is. Then the turn goes to the one at the spot, which has no room past the road, and waits for it
    // what: 0 that; 1 no road, and a stump a metre short of the spot (the truck cannot stand quite on it); 2 room for one past the
    // road; 3 no spot or road, a stump on the way to the dump, and the ground surveyed afresh twice a second
    auto run = [](int what, int trucks, double minutes) {
        static std::string log; log.clear(); static sim::World* W; sim::World w; W = &w; w.board.PlanOnOwnThread(false); NavData d; d.grid = Land(700, Flat); w.board.SetNav(d);
        w.board.SetLog([](const char* l) { log += l; log += "\n"; if (getenv("FLEET_LOG")) printf("      [%.0f] %s\n", W->t, l); });
        w.Add("large_loader_2", {0, -8}, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_2"}); w.loaders[0].still = true; w.m[0].p = {0, -3.5};
        w.bucketSeconds = 1;
        std::vector<std::string> names; for (int i = 0; i < trucks; i++) { names.push_back("hauler_" + N(i + 2)); w.Add(names.back(), {40.0 + 16 * i, -100}, -90); }
        w.Step(1.0 / 60);
        Json dh = Cmd(w.board, R"({"op":"dig.here","loader":"large_loader_2","x":0,"z":0,"h":0})"); const int job = (int)dh["job"].Num();
        const int dump = (int)Do(w, R"({"op":"place.set","kind":"dump","x":260,"z":-40,"h":-90})")["id"].Num();
        if (what == 0) Do(w, R"({"op":"road.set","name":"Lane","oneLane":true,"pts":[[70,-40],[120,-40],[170,-40],[222,-40]]})");
        if (what == 2) Do(w, R"({"op":"road.set","name":"Lane","oneLane":true,"pts":[[70,-40],[120,-40],[150,-40],[185,-40]]})");   // (room for one past it)
        const V2 spot = what != 1 ? V2{48, -52} : V2{150, -60}; const double sh = HeadingOf(V2{1, 0});
        if (what != 3 && !getenv("FLEET_NOSPOT")) Do(w, "{\"op\":\"place.set\",\"id\":" + N(dump) + ",\"waits\":[[" + N(spot.x) + "," + N(spot.z) + "," + N(sh / DEG) + "]]}");
        if (what == 1) w.rocks.push_back({spot + Dir(sh) * 1.9, 0.8});

        std::string q; for (auto& n : names) q += (q.empty() ? "\"" : ",\"") + n + "\"";
        Do(w, "{\"op\":\"job.set\",\"id\":" + N(job) + ",\"dump\":" + N(dump) + ",\"buckets\":1,\"trucks\":[" + q + "]}");
        Do(w, "{\"op\":\"job.start\",\"id\":" + N(job) + "}");
        Out o; std::map<std::string, double> still; std::map<std::string, std::pair<int, int>> was;   // (its slot and stuck count a moment ago)
        for (int i = 0; i < 60 * 60 * minutes; i++) {
            w.Step(1.0 / 60);
            if (what == 3 && w.rocks.empty()) for (auto& kv : w.board.Runs()) if (kv.second.st == fb::Run::ToDump && kv.second.path.pts.size() > 2 && kv.second.path.Length() > kv.second.s + 60) w.rocks.push_back({kv.second.path.At(kv.second.s + 40), 0.8});   // (on its way, 40 m ahead)
            if (what == 3 && i % 30 == 0) { NavData nd; nd.grid = Land(700, Flat); w.board.SetNav(nd); }   // (the same ground, read again: as when someone digs somewhere)
            if (i % 6) continue;
            for (auto& kv : w.board.Runs()) { auto& p = was[kv.first]; if (p.first >= 0 && kv.second.unstuck > p.second) o.stucks++; p = {kv.second.queueFor ? kv.second.queueSlot : -1, kv.second.unstuck}; }   // stuck coming up to its waiting spot, or at it
            if (getenv("FLEET_DBG") && i % 1200 == 0) for (auto& kv : w.board.Runs()) { auto* x = w.Find(kv.first); printf("    t %.0f %s: %s, %s; at %.0f,%.0f v %.1f, s %.0f of %.0f turn %d slot %d stood %.0f\n", w.t, kv.first.c_str(), RunName(kv.second.st), kv.second.why.c_str(), x->p.x, x->p.z, x->v, kv.second.s, kv.second.path.Length(), kv.second.holdsGoal, kv.second.queueSlot, kv.second.turnStandT < 0 ? -1.0 : w.t - kv.second.turnStandT); }
            for (auto& kv : w.board.Runs()) {
                const TruckRun& r = kv.second; auto* x = w.Find(kv.first); if (!x) continue;
                const bool stands = std::fabs(x->v) < 0.2, going = r.st == fb::Run::ToLoad || r.st == fb::Run::ToDump || r.st == fb::Run::Blocked;
                still[kv.first] = stands && going ? still[kv.first] + 0.1 : 0; if (still[kv.first] > o.worst) { o.worst = still[kv.first]; o.where = kv.first + " at " + N(std::round(w.t)) + " s: " + r.why; }
                if (w.board.AtWaitSpot(r) && stands) o.atSpot += 0.1;
            }
        }
        for (auto& kv : w.board.Runs()) { o.loads += kv.second.loads; o.least = std::min(o.least, kv.second.loads); }
        auto count = [&](const char* what2) { int n = 0; for (size_t p = log.find(what2); p != std::string::npos; p = log.find(what2, p + 1)) n++; return n; };
        o.handed = count("it is past the one-lane road"); o.stuckAll = count(": stuck at"); o.changed = count("the way changed"); o.log = log; return o;
    };
    const int only = getenv("FLEET_TURN") ? atoi(getenv("FLEET_TURN")) : 0;
    if (!only || only == 1) {
        Out o = run(0, 4, 6);
        printf("  dump past a one-lane road, its waiting spot before it, 4 trucks: %d loads (least %d), the turn handed on %d times, longest standstill %.0f s (%s)\n", o.loads, o.least, o.handed, o.worst, o.where.c_str());
        CHECK(o.worst < 150, "the truck with the turn does not wait for ever before the road for room that the next one stands in: longest standstill %.0f s (%s)", o.worst, o.where.c_str());
        CHECK(o.loads >= 1, "and trucks tip: %d loads", o.loads);
    }
    if (only == 3 || (!only && !getenv("FLEET_SHARD"))) {   // (the longest of them: not in the sharded smoke run)
        Out o = run(2, 5, 7);
        printf("  the same, room for one past the road, 5 trucks: %d loads (least %d), the turn handed on %d times, longest standstill %.0f s (%s)\n", o.loads, o.least, o.handed, o.worst, o.where.c_str());
        CHECK(o.worst < 250 && o.loads >= 3, "no jam with one waiting past the road and one at the spot: least %d loads, longest standstill %.0f s (%s)", o.least, o.worst, o.where.c_str());
    }
    if (!only || only == 2) {
        Out o = run(1, 3, 5);
        printf("  a stump a metre short of the dump's waiting spot, 3 trucks: %d loads (least %d), %d stuck, %d times the way changed, %.0f truck-s at the spot, longest standstill %.0f s (%s)\n", o.loads, o.least, o.stucks, o.changed, o.atSpot, o.worst, o.where.c_str());
        CHECK(o.stucks == 0, "a truck that cannot make the last metre to its waiting spot is not stuck: it waits there (%d times stuck coming up to it)", o.stucks);
        CHECK(o.atSpot > 5, "and counts as at its spot: %.0f truck-s", o.atSpot);
        CHECK(o.loads >= 2 && o.worst < 150, "no jam: %d loads (least %d), longest standstill %.0f s (%s)", o.loads, o.least, o.worst, o.where.c_str());
    }
    if (!only || only == 4) {
        Out o = run(3, 1, 3);
        printf("  a stump on the way, the ground read afresh twice a second, 1 truck: %d loads, %d stuck, %d times the way changed\n", o.loads, o.stuckAll, o.changed);
        CHECK(o.stuckAll >= 1, "it gets stuck on the stump (%d)", o.stuckAll);
        CHECK(o.changed == 0, "backing off where it stuck is not taken for a way that changed: %d times", o.changed);
        CHECK(o.loads >= 1, "and it gets round it: %d loads", o.loads);
    }
    if (!only || only == 5) {   // 5. a drawn way in whose start lies at the closed end of a cut, facing out: nose first there is no way onto it
        auto land = [](double x, double z) { return x > 20 && (std::fabs(z) > 5.5 || x > 62) ? 4.0 : 0.0; };
        auto grid = MakeCostGrid(*Land(300, land)); auto net = BuildNet({}, grid.get());
        RouteAsk q; q.wb = 4.9; q.lr = 3.0; q.radius = 1.15 * (1.9 * std::cos(40 * DEG) + 3.0) / std::sin(40 * DEG); q.from = {-40, -40}; q.h = HeadingOf(V2{1, 0}); q.to = {0, 0}; q.toH = HeadingOf(V2{-1, 0}); q.hasH = true;
        auto M = std::make_shared<fb::ManualAsk>(); M->entry = {{52, 0}, {30, 0}, {0, 0}}; M->place = "Load 1"; M->ownTo = q.to; M->ownToH = q.toH; M->ownHasH = true;
        q.manual = M; RouteAnswer a = fb::PlanManual(q, *net, *grid);
        auto M2 = std::make_shared<fb::ManualAsk>(*M); M2->ownOk = true; q.manual = M2; RouteAnswer b = fb::PlanManual(q, *net, *grid);
        printf("  a drawn way in that starts at the closed end of a cut: %s; with its own way allowed: %s (%.0f m) %s\n", a.ok ? "a way" : a.why.c_str(), b.ok ? "a way" : b.why.c_str(), b.ok ? b.path.Length() : 0.0, b.entryNote.c_str());
        CHECK(!a.ok && a.why.rfind("on the way to the start of its entry path", 0) == 0, "nose first there is no way onto it: %s", a.ok ? "a way" : a.why.c_str());
        CHECK(b.ok && !b.entryNote.empty(), "a load place: its own way in this time, and a line for the log: %s", b.ok ? b.entryNote.c_str() : b.why.c_str());
    }
}


// FLEET_SHARD=i/n (CI): run only every n-th test of the default list, starting at the i-th (0-based), so n processes
// together run them all. FLEET_TIME=1: how long each test took.
static int shardI = 0, shardN = 1, shardK = 0;
static void RunTest(void (*test)(), const char* name) {
    if (shardK++ % shardN != shardI) return;
    auto t0 = std::chrono::steady_clock::now();
    test();
    if (getenv("FLEET_TIME")) printf("[time] %s %.1f s\n", name, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
}
#define T(t) RunTest(t, #t)

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    if (const char* o = getenv("FLEET_ONLY"); o && !strcmp(o, "goal")) { TestGoalBench(); printf("\n%d checks, %d failed\n", checks, fails); return fails ? 1 : 0; }
    if (const char* o = getenv("FLEET_ONLY"); o && !strcmp(o, "clearsway")) { TestLoaderClearsWay(); printf("\n%d checks, %d failed\n", checks, fails); return fails ? 1 : 0; }
    bool quick = argc > 1 && !strcmp(argv[1], "quick");
    bool smoke = argc > 1 && !strcmp(argv[1], "smoke");
    if (const char* sh = getenv("FLEET_SHARD")) { if (sscanf(sh, "%d/%d", &shardI, &shardN) != 2 || shardN < 1 || shardI < 0 || shardI >= shardN) { fprintf(stderr, "FLEET_SHARD=i/n, 0 <= i < n\n"); return 2; } }
    if (const char* o = getenv("FLEET_ONLY")) { std::string s = o; if (s == "digger") { TestExcavatorJob(); TestExcavatorAutoSetup(); } if (s == "loaderfar") TestLoaderFar(); if (s == "longrow") TestLongRow(); if (s == "scoop") TestScoop(); if (s == "tillclear") TestWaitTillClear(); if (s == "removeroad") { TestRemoveStaked(); TestRemoveStakedUnderway(); } if (s == "pits") TestPits(); if (s == "turnpast") TestTurnPast(); if (s == "spotorder") TestSpotOrder(); if (s == "loadpoints") TestLoadPoints(); if (s == "loadexit") TestLoadFacesOut(); if (s == "end") TestBeyondEnd(); if (s == "two") TestTwoTrucks(); if (s == "behind") TestHeldBehind(); if (s == "real") TestRealGround(); if (s == "terrain") TestTerrain(); if (s == "haul") TestHaul(); if (s == "lane") TestLongLane(); if (s == "grade") TestGrading(); if (s == "feed") TestFeed(); if (s == "clear") TestClear(); if (s == "lanelayouts") TestLaneLayouts(); if (s == "valley") TestValleyWait(); if (s == "valleyhand") TestValleyHand(); if (s == "valleybay") TestValleyWait(true); if (s == "bays") TestBays(); if (s == "pitexit") TestPitExit(); if (s == "stuck") TestStuck(); if (s == "twitch") TestTwitch(); if (s == "standing") TestStanding(); if (s == "hard") TestHardGround(); if (s == "moving") TestMoving(); if (s == "haul6") { double held = 0; int k = 0; RunResult r = RunQuarry(6, 40, 0.80, [&](sim::World& w) { if (++k == 1 && getenv("FLEET_SEED")) w.rng.seed(atoi(getenv("FLEET_SEED"))); if (k % 60) return; for (auto& kv : w.board.Runs()) if (kv.second.why.find("person") != std::string::npos) { held += 1; if (getenv("FLEET_DBG")) { auto* x = w.Find(kv.first); printf("  %.0f %s at %.0f,%.0f v %.1f s %.0f/%.0f:", w.t, kv.first.c_str(), x->p.x, x->p.z, x->v, kv.second.s, kv.second.path.Length()); for (auto& q : w.m) if (q.kind == Kind::Person) printf(" %s %.0f,%.0f -> %.0f,%.0f pause %.0f;", q.name.c_str(), q.p.x, q.p.z, q.walkTo.x, q.walkTo.z, q.pause); printf("\n"); } } }); printf("held for people %.0f truck-s\n", held); printf("haul6: %d loads, closest %.2f m (%s), %d conflicts, %d stuck\n", r.loads, r.minClear, r.closest.c_str(), r.laneConflicts, r.blocked); } if (s == "safety") TestSafetyRegressions(); if (s == "drain") TestDrainAndStats(); if (s == "spot") TestOldSpotterPlan(); if (s == "team") TestTeam(); if (s == "ghost") TestGhostWalkers(); if (s == "remote") TestRemote(); if (s == "fill") { TestFillCommands(); TestFillHaul(); } if (s == "site") { TestSiteCommands(); TestSiteGround(); TestSiteHaul(); } if (s == "ore") { TestOreApron(); TestOreNames(); TestOreSite(); TestOreDigPlace(); TestOreHaul(); TestOreOnSlope(); TestDigFail(); TestDigAdvance(); } if (s == "digfail") { TestDigFail(); TestDigAdvance(); } if (s == "digadvance") TestDigAdvance(); if (s == "oreslope") TestOreOnSlope(); if (s == "oreapron") TestOreApron(); if (s == "roadcond") TestRoadCondition(); if (s == "roller") TestRoll(); if (s == "regrade") TestRegrade(); if (s == "rough") TestRough(); if (s == "wander") TestWander(); if (s == "soak") TestSoak(); if (s == "perf") TestPerf(); if (s == "turns") TestTurns(); if (s == "goto") TestGoto(); if (s == "person") TestPersonAndSeat(); if (s == "buckets") TestBucketsAsSet(); if (s == "plantdump") TestPlantDump(); if (s == "tip") { TestSureTip(); TestLineUp(); } if (s == "lineup") TestLineUp(); if (s == "flatback") TestBackInFlat(); if (s == "stuckattip") TestStuckAtTip(); if (s == "loaderwaits") TestLoaderWaits(); if (s == "relevel") TestRelevel(); if (s == "manual") TestManualPaths(); if (s == "route") TestJobRoutes(); if (s == "honk") TestHonkSend(); if (s == "tight") TestTightWayIn(); if (s == "exitbad") TestExitPathGoneBad(); if (s == "roadedit") TestRoadEdit(); if (s == "keepout") TestKeepOut(); if (s == "waitspot") TestWaitSpots(); printf("\n%d checks, %d failed\n", checks, fails); return fails ? 1 : 0; }
    T(TestJson); T(TestCommands); T(TestLoadFacesOut); T(TestHandLoading); T(TestBucketsAsSet); T(TestPlantDump); T(TestSureTip); T(TestLineUp); T(TestBackInFlat); T(TestStuckAtTip); T(TestNoRoads); T(TestPersonAndSeat); T(TestSafetyRegressions); T(TestDrainAndStats); T(TestOldSpotterPlan); T(TestTeam);
    T(TestStakedRoads); T(TestRemoveStaked); T(TestRemoveStakedUnderway); T(TestBays); T(TestGoto); T(TestLoaderFar); T(TestExcavatorJob); T(TestExcavatorAutoSetup); T(TestGrading); T(TestFeed); T(TestClear); T(TestHardGround); T(TestTerrain); T(TestChanges); T(TestBeyondEnd); T(TestLoaderWaits); T(TestRelevel); T(TestManualPaths); T(TestRoadEdit); T(TestTightWayIn); T(TestExitPathGoneBad); T(TestHeldBehind); T(TestKeepOut); T(TestWaitSpots); T(TestTurnPast); T(TestSpotOrder); T(TestLoadPoints);
    if (!smoke) T(TestJobRoutes);
    if (!smoke) { T(TestTwoTrucks); T(TestPits); T(TestRealGround); T(TestStuck); T(TestTwitch); T(TestMoving); T(TestTurns); T(TestGhostWalkers); T(TestRemote); T(TestSiteCommands); T(TestSiteGround); T(TestSiteHaul); T(TestOreNames); T(TestOreSite); T(TestOreDigPlace); T(TestOreHaul); T(TestOreOnSlope); T(TestOreApron); T(TestDigFail); T(TestDigAdvance); T(TestFillCommands); T(TestFillHaul); T(TestRoadCondition); T(TestRoll); T(TestRegrade); T(TestRough); T(TestWander); }
    if (!quick && !smoke) T(TestLongLane);
    T(TestLoaderClearsWay); T(TestWaitTillClear); T(TestLongRow); T(TestScoop);
    if (!quick && !smoke) T(TestHaul);
    printf("\n%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
