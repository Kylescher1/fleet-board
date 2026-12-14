// Fleet Board tests: the JSON code, routing and one-lane rules, and whole haul cycles in the simulator.
#include "sim.h"
#include "../src/nav.h"
#include "../src/roadcond.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <functional>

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

// whole cycles: run the quarry for `minutes`, check every tick
struct RunResult { int loads = 0; double minClear = 1e9; std::string closest; int laneConflicts = 0; int blocked = 0; };
static std::shared_ptr<NavGrid> Land(int n, std::function<double(double, double)> y, std::function<double(double, double)> water = nullptr);
static RunResult RunQuarry(int trucks, double minutes, double slip, std::function<void(sim::World&)> each = nullptr, bool ground = false) {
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
    for (int k = 0; k < 60 * 120 && w.board.Runs().at("hauler_2").st != Run::Loading; k++) w.Step(1.0 / 60);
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
    CHECK(!Cmd(w.board, R"({"op":"road.del","id":-2})")["ok"].Bool(), "nor can it be deleted");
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
        for (int i = 0; i < 200 && !w.board.Ground(); i++) { std::this_thread::sleep_for(std::chrono::milliseconds(10)); w.Step(1.0 / 60); }
        CHECK(w.board.Ground() != nullptr, "the ground arrives from the other thread"); Cmd(w.board, R"({"op":"machine.goto","name":"hauler_2","x":0,"z":60})");
        double moved = 0, near = 1e9; auto* x = w.Find("hauler_2"); auto* p = w.Find("walker"); V2 at = x->p;
        for (int i = 0; i < 400; i++) { w.Step(1.0 / 60); p->p = {0, 0}; p->pause = 9; if (w.board.Runs().at("hauler_2").planning) { moved = std::max(moved, Dist(at, x->p)); std::this_thread::sleep_for(std::chrono::milliseconds(1)); } }
        for (int i = 0; i < 60 * 40; i++) { w.Step(1.0 / 60); p->p = {0, 0}; p->pause = 9; near = std::min(near, Dist(p->p, x->p)); }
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

// two trucks, a loader, a dump close by and no roads: they used to meet head-on and each wait for the other
static void TestTwoTrucks() {
    for (int ground = 0; ground < 2; ground++) for (int order = 0; order < 2; order++) for (double slip : {0.88, 1.0}) for (int still1 = 0; still1 < 3; still1++) {
        sim::World w; w.slip = slip; w.board.PlanOnOwnThread(false); w.Add("large_loader_2", {0, -8}, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_2"}); if (still1) { w.loaders[0].still = true; w.m[0].p = {0, -3.5}; w.bucketSeconds = 2; }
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
    for (int ground = 0; ground < 2; ground++) for (int row = 0; row < 3; row++) {
        sim::World w; w.board.PlanOnOwnThread(false);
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
}

// a mine and a tip with nothing but one long one-lane road between them, both ways, in a cutting: no going round, no passing.
// bays: places beside it where the ground is wide enough for two
static void TestLongLane() {
    const char* only = getenv("FLEET_LANE");
    struct C { int trucks; double len; int bays; bool known, staked; }; std::vector<C> cs{{2, 600, 0, true, true}, {3, 600, 0, true, true}, {4, 600, 0, true, true}, {4, 600, 0, false, false}, {4, 1000, 0, true, true}, {3, 1000, 0, true, false}, {4, 1000, 2, true, true}, {4, 300, 0, true, false}};
    for (size_t ci = 0; ci < cs.size(); ci++) {
        if (only && atoi(only) != (int)ci) continue;
        const C c = cs[ci]; const double X1 = -60, X0 = X1 - c.len, MIN = 60;   // the road runs from X1 (the mine) west to X0 (the tip), with a bend in it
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
            if (quiet > 180 && !said) { said = true; printf("    JAM at %.0f s\n", w.t); for (auto& kv : w.board.Runs()) { auto* x = w.Find(kv.first); printf("      %s: %s, %s; at %.0f,%.0f h %.0f, s %.0f of %.0f, blocked by '%s'\n", kv.first.c_str(), RunName(kv.second.st), (kv.second.why + " | " + kv.second.waitingFor).c_str(), x->p.x, x->p.z, x->hf / DEG, kv.second.s, kv.second.path.Length(), kv.second.blockedBy.c_str()); } }
        }
        int least = 99; for (auto& kv : w.board.Runs()) { total += kv.second.loads; least = std::min(least, kv.second.loads); }
        printf("long one-lane road %zu: %d trucks, %.0f m, %d bays, ground %s, %s: %d loads an hour, the least by one truck %d, up to %d on the road at once, all still for at most %.0f s (at %.0f), closest %.2f m (%s)\n", ci, c.trucks, c.len, c.bays, c.known ? "known" : "unknown", c.staked ? "grade sticks" : "drawn", total, least, most, worst, worstAt, clear, near.c_str());
        CHECK(least >= 2, "every truck hauls: %d", least); CHECK(clear > 0.3, "never touch: %.2f m, %s", clear, near.c_str()); CHECK(!both && !stuck && worst < 120, "%d nose to nose, %d stuck, all still for %.0f s", both, stuck, worst);
    }
}

// the ground counts: hills, soft ground, and where places are put
static void TestTerrain() {
    printf("terrain\n");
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

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    bool quick = argc > 1 && !strcmp(argv[1], "quick");
    if (const char* o = getenv("FLEET_ONLY")) { std::string s = o; if (s == "pits") TestPits(); if (s == "end") TestBeyondEnd(); if (s == "two") TestTwoTrucks(); if (s == "real") TestRealGround(); if (s == "terrain") TestTerrain(); if (s == "haul") TestHaul(); if (s == "lane") TestLongLane(); if (s == "grade") TestGrading(); if (s == "roadcond") TestRoadCondition(); printf("\n%d checks, %d failed\n", checks, fails); return fails ? 1 : 0; }
    TestJson(); TestCommands(); TestHandLoading(); TestNoRoads(); TestPersonAndSeat();
    TestStakedRoads(); TestGoto(); TestGrading(); TestHardGround(); TestTerrain(); TestChanges(); TestBeyondEnd(); TestTwoTrucks(); TestPits(); TestRoadCondition(); TestRealGround();
    if (!quick) TestLongLane();
    if (!quick) TestHaul();
    printf("\n%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
