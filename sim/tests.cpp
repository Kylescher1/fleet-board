// Fleet Board tests: the JSON code, routing and one-lane rules, and whole haul cycles in the simulator.
#include "sim.h"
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
    CHECK(Json::Parse(R"({"a":[1,2.5,-3e2,true,null,"x\"yé😀"],"b":{}})", j, &e), "%s", e.c_str());
    CHECK(j["a"][2].Num() == -300, "num");
    CHECK(j["a"][(size_t)5].Str() == "x\"y\xc3\xa9\xf0\x9f\x98\x80", "unicode %s", j["a"][(size_t)5].Str().c_str());
    CHECK(j.Dump() == R"({"a":[1,2.5,-300,true,null,"x\"y)" "\xc3\xa9\xf0\x9f\x98\x80" R"("],"b":{}})", "round trip %s", j.Dump().c_str());
    CHECK(!Json::Parse("{\"a\":1,}", j, &e), "trailing comma refused");
    CHECK(!Json::Parse("[1 2]", j, &e), "missing comma refused");
    CHECK(!Json::Parse(std::string(200, '['), j, &e), "deep nesting refused");
    CHECK(Json(0.1 + 0.2).Dump() == "0.3", "short numbers %s", Json(0.1 + 0.2).Dump().c_str());
    CHECK(j["missing"]["deeper"].Num(7) == 7, "missing keys read as defaults");
    // strict JSON numbers & surrogate validation
    CHECK(!Json::Parse("nan", j, &e), "nan refused");
    CHECK(!Json::Parse("inf", j, &e), "inf refused");
    CHECK(!Json::Parse("0x10", j, &e), "hex refused");
    CHECK(!Json::Parse("+5", j, &e), "leading plus refused");
    CHECK(!Json::Parse("\"\\uD800\\u0041\"", j, &e), "invalid surrogate pair refused");
    CHECK(Json::Parse("1.234567890123456789012345678901234567890123456789", j, &e) && std::fabs(j.Num() - 1.2345678901234567) < 1e-12, "long decimal parsed");
    CHECK(Json(1e20).Dump().find("1e") != std::string::npos || Json(1e20).Dump() == "1e+20", "large number formatted cleanly (%s)", Json(1e20).Dump().c_str());
    CHECK(Json(-0.00001).Dump() == "0", "negative tiny rounds to 0 not -0 (%s)", Json(-0.00001).Dump().c_str());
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
    // incremental logSeq state & lock-free trails serialization
    {
        Json sFull, sInc, sAfter;
        CHECK(Json::Parse(b.State(true), sFull), "full state valid JSON");
        int seq = (int)sFull["logSeq"].Num();
        CHECK(seq > 0 && sFull["log"].Size() > 0, "full state has logs");
        CHECK(Json::Parse(b.State(false, seq), sInc), "incremental state valid JSON");
        CHECK(sInc["logDelta"].Bool() && sInc["log"].Size() == 0, "no duplicate logs when unchanged");
        Cmd(b, R"({"op":"stopall"})");
        CHECK(Json::Parse(b.State(false, seq), sAfter), "incremental state after log valid JSON");
        CHECK(sAfter["log"].Size() >= 1 && (int)sAfter["logSeq"].Num() > seq, "only new logs emitted");
        Json tr; CHECK(Json::Parse(b.Trails(), tr), "trails valid JSON");
    }
}

// whole cycles: run the quarry for `minutes`, check every tick
struct RunResult { int loads = 0; double minClear = 1e9; std::string closest; int laneConflicts = 0; int blocked = 0; };
static RunResult RunQuarry(int trucks, double minutes, double slip, std::function<void(sim::World&)> each = nullptr) {
    sim::World w; w.slip = slip; w.Quarry(trucks);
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
    return res;
}

static void TestHaul() {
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

int main(int argc, char** argv) {
    bool quick = argc > 1 && !strcmp(argv[1], "quick");
    TestJson(); TestCommands(); TestHandLoading(); TestNoRoads(); TestPersonAndSeat();
    if (!quick) TestHaul();
    printf("\n%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
