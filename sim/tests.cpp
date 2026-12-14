// Fleet Board tests: the JSON code, routing and one-lane rules, and whole haul cycles in the simulator.
#include "sim.h"
#include "../src/nav.h"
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

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    bool quick = argc > 1 && !strcmp(argv[1], "quick");
    if (const char* o = getenv("FLEET_ONLY")) { std::string s = o; if (s == "pits") TestPits(); if (s == "end") TestBeyondEnd(); if (s == "two") TestTwoTrucks(); if (s == "real") TestRealGround(); if (s == "terrain") TestTerrain(); if (s == "haul") TestHaul(); if (s == "lane") TestLongLane(); if (s == "soak") TestSoak(); printf("\n%d checks, %d failed\n", checks, fails); return fails ? 1 : 0; }
    TestJson(); TestCommands(); TestHandLoading(); TestNoRoads(); TestPersonAndSeat();
    TestStakedRoads(); TestGoto(); TestHardGround(); TestTerrain(); TestChanges(); TestBeyondEnd(); TestTwoTrucks(); TestPits(); TestRealGround();
    if (!quick) TestLongLane();
    if (!quick) TestHaul();
    printf("\n%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
