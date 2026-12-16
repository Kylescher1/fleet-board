// congest: a benchmark of many machines close together. Several haul scenes where trucks meet, queue, cross, back in and
// share one-lane roads with a loader at work; each is run for a while and measured. The numbers go in PRs that change traffic.
//   ./build/congest [scene-prefix] [--minutes N] [--log]
// Per scene: loads and loads per hour; truck-seconds stood still on the way (waiting for others); how close two bodies came, how
// (traffic; queueing for the load or dump place counted apart) how close two bodies came, how
// often they touched (< 0 m) or nearly did (< 1 m); standoffs (a truck on its way that gets no 2 m further for 30 s) and the
// longest; how often a route was asked for again on the way ("round X", "off its route", "the way changed"); park-brake toggles
// per truck-minute; the board's CPU per tick.
#include "sim.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

using namespace fb;
namespace {

struct Area { std::vector<V2> pts; double half = 0; bool box = false; };
Area Strip(std::vector<V2> p, double half) { return Area{p, half, false}; }
Area BoxA(V2 a, V2 b) { return Area{{a, b}, 0, true}; }
double Out(const Area& a, V2 p) {
    if (a.box) return std::max({a.pts[0].x - p.x, p.x - a.pts[1].x, a.pts[0].z - p.z, p.z - a.pts[1].z});
    double d = 1e9; for (size_t i = 0; i + 1 < a.pts.size(); i++) { V2 q = a.pts[i] + (a.pts[i + 1] - a.pts[i]) * SegT(a.pts[i], a.pts[i + 1], p); d = std::min(d, Dist(p, q)); }
    if (a.pts.size() == 1) d = Dist(p, a.pts[0]); return d - a.half;
}
// ground: level inside the open areas, a wall climbing out of them (or all of it level when there are none)
std::shared_ptr<NavGrid> Ground(const std::vector<Area>& open, V2 lo, V2 hi) {
    auto g = std::make_shared<NavGrid>(); g->step = 1; g->x0 = lo.x; g->z0 = lo.z; g->w = (int)(hi.x - lo.x); g->h = (int)(hi.z - lo.z);
    for (int z = 0; z < g->h; z++) for (int x = 0; x < g->w; x++) {
        V2 p{g->x0 + x, g->z0 + z}; double d = open.empty() ? -1 : 1e9; for (auto& a : open) d = std::min(d, Out(a, p));
        g->y.push_back((float)Cl(d * 2, 0, 12)); g->water.push_back(0);
    }
    return g;
}
std::string N(double v) { char b[40]; snprintf(b, sizeof b, "%g", v); return b; }
Json Do(sim::World& w, const std::string& j) { Json q; Json::Parse(j, q); Json r = w.board.Command(q); if (!r["ok"].Bool()) fprintf(stderr, "  %s -> %s\n", j.c_str(), r.Dump().c_str()); return r; }
int AddDump(sim::World& w, V2 p, double hDeg) { return (int)Do(w, "{\"op\":\"place.set\",\"kind\":\"dump\",\"x\":" + N(p.x) + ",\"z\":" + N(p.z) + ",\"h\":" + N(hDeg) + "}")["id"].Num(); }
// a loader digging at `dig` facing hDeg, its load place across the dig line 17 m back, and a job to dump place `dump`, started
void StartJob(sim::World& w, const std::string& loader, V2 dig, double hDeg, int dump, const std::vector<std::string>& trucks) {
    const double h = hDeg * DEG; w.Add(loader, dig - Dir(h) * 8, hDeg); w.loaders.push_back(sim::FakeLoader{loader}); w.Step(1.0 / 60);
    V2 lp = dig - Dir(h) * 17 + Left(h) * 4.8;
    int job = (int)Do(w, "{\"op\":\"job.set\",\"loader\":\"" + loader + "\"}")["id"].Num();
    int d = (int)Do(w, "{\"op\":\"place.set\",\"kind\":\"dig\",\"x\":" + N(dig.x) + ",\"z\":" + N(dig.z) + ",\"h\":" + N(hDeg) + "}")["id"].Num();
    int l = (int)Do(w, "{\"op\":\"place.set\",\"kind\":\"load\",\"x\":" + N(lp.x) + ",\"z\":" + N(lp.z) + ",\"h\":" + N(hDeg + 90) + "}")["id"].Num();
    std::string q; for (auto& s : trucks) q += (q.empty() ? "\"" : ",\"") + s + "\"";
    Do(w, "{\"op\":\"job.set\",\"id\":" + N(job) + ",\"dig\":" + N(d) + ",\"load\":" + N(l) + ",\"dump\":" + N(dump) + ",\"buckets\":2,\"trucks\":[" + q + "]}");
    Do(w, "{\"op\":\"job.start\",\"id\":" + N(job) + "}");
}
std::vector<std::string> Row(sim::World& w, int from, int n, V2 p0, double hDeg, V2 step) {
    std::vector<std::string> t; for (int i = 0; i < n; i++) { t.push_back("hauler_" + N(from + i)); w.Add(t.back(), p0 + step * i, hDeg); } return t;
}

struct Scene { std::string name, about; std::function<void(sim::World&)> setup; };
sim::World* logW = nullptr; int replans = 0; bool showLog = false;
void OnLog(const char* s) {
    if (strstr(s, ": round ") || strstr(s, "goes round") || strstr(s, "off its route") || strstr(s, "the way changed") || strstr(s, "again to") || strstr(s, "no headway")) replans++;
    if (showLog) printf("      [%.0f] %s\n", logW ? logW->t : 0, s);
}

struct Res { int loads = 0, touch = 0, near = 0, standoffs = 0, replans = 0, parkFlips = 0; double wait = 0, queue = 0, clear = 1e9, longest = 0, still = 0, cpuMean = 0, cpuMax = 0, truckMin = 0; std::string closest; };
Res RunScene(const Scene& S, double minutes) {
    sim::World w; logW = &w; replans = 0; w.board.PlanOnOwnThread(false); w.board.SetLog(OnLog);
    S.setup(w);
    Res r; struct Prog { V2 p; double t = 0; bool in = false; }; std::map<std::string, Prog> prog; std::map<std::string, int> park;
    double quiet = 0, cpu = 0; long n = 0; const int ticks = (int)(minutes * 3600);
    for (int i = 0; i < ticks; i++) {
        w.Step(1.0 / 60); cpu += w.tickCpu; r.cpuMax = std::max(r.cpuMax, w.tickCpu); n++;
        for (auto& c : w.lastControls) { int& k = park[c.name]; int now = c.park > 0.5 ? 1 : 0; if (k != -1 && ((k & 1) != now)) r.parkFlips++; k = now; }
        if (i % 10) continue;
        const double dt = 10 / 60.0; std::string who; double cl = w.MinClearance(&who);
        if (cl < r.clear) { r.clear = cl; r.closest = who + " at " + N(std::floor(w.t)) + " s"; }
        if (cl < 0) r.touch++; else if (cl < 1) r.near++;
        bool any = false;
        for (auto& kv : w.board.Runs()) {
            const TruckRun& t = kv.second; const sim::SimM* x = w.Find(kv.first); if (!x || !t.controlling) continue;
            r.truckMin += dt / 60;
            bool on = t.st == Run::ToLoad || t.st == Run::ToDump || t.st == Run::ToPark;
            if (std::fabs(x->v) > 0.3 || t.st == Run::Loading || t.st == Run::Tipping || t.st == Run::Lowering) any = true;
            const bool queue = t.waitingFor.rfind("waiting its turn", 0) == 0;   // in the queue for the load or dump place: not traffic
            if (on && std::fabs(x->v) < 0.3) (queue ? r.queue : r.wait) += dt;
            Prog& p = prog[kv.first];
            if (!on || queue || Dist(x->p, p.p) > 2) { if (p.in && w.t - p.t > 30) { r.standoffs++; } p.p = x->p; p.t = w.t; p.in = false; }
            else if (w.t - p.t > 30 && !p.in) { p.in = true; if (showLog) printf("      [%.0f] standoff: %s (%s)\n", w.t, kv.first.c_str(), t.why.c_str()); }
            if (on) r.longest = std::max(r.longest, w.t - p.t);
        }
        quiet = any ? 0 : quiet + dt; r.still = std::max(r.still, quiet);
    }
    for (auto& kv : prog) if (kv.second.in) r.standoffs++;
    for (auto& kv : w.board.Runs()) r.loads += kv.second.loads;
    r.replans = replans; r.cpuMean = cpu / std::max(1L, n);
    if (showLog) for (auto& kv : w.board.Runs()) { auto* x = w.Find(kv.first); printf("      end %s: %s | %s at %.0f,%.0f\n", kv.first.c_str(), RunName(kv.second.st), kv.second.why.c_str(), x->p.x, x->p.z); }
    return r;
}

std::vector<Scene> Scenes() {
    std::vector<Scene> s;
    // 1. a tight pad: five trucks parked nose to tail beside the loader, a dump close by, open level ground and no roads. They all
    // queue for the one load place and the one dump, cross each other's ways all the time and back in to tip
    s.push_back({"pad5", "5 trucks, a loader, a dump 120 m off, open ground", [](sim::World& w) {
        NavData d; d.grid = Ground({}, {-250, -250}, {250, 250}); w.board.SetNav(d); auto t = Row(w, 2, 5, {14, -36}, -90, {13, 0}); w.Step(1.0 / 60);
        StartJob(w, "large_loader_2", {0, 0}, 0, AddDump(w, {-70, -105}, -135), t); }});
    // 2. the same with the load pad in a pit and one 200 m one-lane cut to the tip, no bays: traffic both ways on it
    s.push_back({"cut4", "4 trucks, a pit, a 200 m one-lane cut to a tip yard", [](sim::World& w) {
        std::vector<Area> open{BoxA({-45, -55}, {60, 25}), Strip({{-40, -15}, {-260, -15}}, 4.2), BoxA({-340, -75}, {-255, 45})};
        NavData d; d.grid = Ground(open, {-380, -120}, {110, 80}); std::vector<V2> rd; for (double x = -45; x >= -258; x -= 20) rd.push_back({x, -15}); d.roads.push_back({"r0", "Cut", rd}); w.board.SetNav(d);
        auto t = Row(w, 2, 4, {11, -40}, -90, {13, 0}); w.Step(1.0 / 60); Do(w, R"({"op":"road.set","id":-1,"oneLane":true})");
        StartJob(w, "large_loader_2", {0, 0}, 0, AddDump(w, {-310, 20}, 0), t); }});
    // 3. the simulator's quarry with five trucks, on known level ground: a two-lane loop, one long one-lane stretch, roads to a tip
    s.push_back({"quarry5", "World::Quarry, 5 trucks, ground known", [](sim::World& w) {
        w.Quarry(5); NavData d; d.grid = Ground({}, {-350, -350}, {350, 350}); w.board.SetNav(d); }});
    // 4. two loaders side by side, three trucks each, one shared dump: two queues that cross and merge
    s.push_back({"twojobs", "2 loaders 60 m apart, 3 trucks each, one shared dump", [](sim::World& w) {
        NavData d; d.grid = Ground({}, {-250, -250}, {250, 250}); w.board.SetNav(d);
        auto a = Row(w, 2, 3, {-20, -45}, 90, {-13, 0}); auto b = Row(w, 5, 3, {80, -45}, -90, {13, 0}); w.Step(1.0 / 60);
        int dump = AddDump(w, {30, -140}, 180); StartJob(w, "large_loader_2", {0, 0}, 0, dump, a); StartJob(w, "large_loader_5", {60, 0}, 0, dump, b); }});
    // 5. a one-lane spur right up to the load place (as at the owner's Load 1), three trucks: one leaves while the others come in
    s.push_back({"spur3", "3 trucks, a one-lane spur into the load pad", [](sim::World& w) {
        std::vector<Area> open{BoxA({-30, -40}, {30, 15}), Strip({{0, -40}, {0, -160}}, 4.2), BoxA({-60, -240}, {60, -155})};
        NavData d; d.grid = Ground(open, {-100, -280}, {100, 50}); std::vector<V2> rd; for (double z = -38; z >= -158; z -= 20) rd.push_back({0, z}); d.roads.push_back({"r0", "Spur", rd}); w.board.SetNav(d);
        auto t = Row(w, 2, 3, {-40, -200}, 90, {0, -14}); w.Step(1.0 / 60); Do(w, R"({"op":"road.set","id":-1,"oneLane":true})");
        StartJob(w, "large_loader_2", {-5, 5}, 0, AddDump(w, {30, -225}, 180), t); }});
    return s;
}
}  // namespace

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    std::string only; double minutes = 30;
    for (int i = 1; i < argc; i++) { if (!strcmp(argv[i], "--minutes") && i + 1 < argc) minutes = atof(argv[++i]); else if (!strcmp(argv[i], "--log")) showLog = true; else only = argv[i]; }
    printf("%-8s %6s %7s %9s %11s %8s %6s %5s %9s %8s %7s %7s %8s %9s\n", "scene", "loads", "loads/h", "queue t-s", "traffic t-s", "closest", "touch", "near", "standoffs", "longest", "allstill", "replans", "park/tm", "cpu ms");
    Res tot; for (auto& S : Scenes()) {
        if (!only.empty() && S.name.rfind(only, 0) != 0) continue;
        Res r = RunScene(S, minutes);
        printf("%-8s %6d %7.1f %9.0f %11.0f %8.2f %6d %5d %9d %7.0fs %7.0fs %7d %8.2f %5.3f/%.1f\n", S.name.c_str(), r.loads, r.loads * 60 / minutes, r.queue, r.wait, r.clear, r.touch, r.near, r.standoffs, r.longest, r.still, r.replans, r.parkFlips / std::max(1e-9, r.truckMin), r.cpuMean, r.cpuMax);
        if (r.clear < 0.5) printf("         closest: %s\n", r.closest.c_str());
        tot.loads += r.loads; tot.wait += r.wait; tot.queue += r.queue; tot.touch += r.touch; tot.near += r.near; tot.standoffs += r.standoffs; tot.replans += r.replans;
    }
    printf("%-8s %6d %7s %9.0f %11.0f %8s %6d %5d %9d %8s %8s %7d\n", "total", tot.loads, "", tot.queue, tot.wait, "", tot.touch, tot.near, tot.standoffs, "", "", tot.replans);
    return 0;
}
