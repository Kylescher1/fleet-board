// congest: a benchmark of many machines close together. Several haul scenes where trucks meet, queue, cross, back in and
// share one-lane roads with a loader at work; each is run for a while and measured. The numbers go in PRs that change traffic.
//   ./build/congest [scene-prefix] [--minutes N] [--runs N] [--delay s] [--log]
// Per scene: loads and loads per hour; truck-seconds stood still on the way (waiting for others); how close two bodies came, how
// (traffic; queueing for the load or dump place counted apart) how close two bodies came, how
// often they touched (< 0 m) or nearly did (< 1 m); standoffs (a truck on its way that gets no 2 m further for 30 s) and the
// longest; how often a route was asked for again on the way ("round X", "off its route", "the way changed"); park-brake toggles
// per truck-minute; the board's CPU per tick.
#include "sim.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <algorithm>
#include <map>
#include <deque>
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
sim::World* logW = nullptr; bool showLog = false;
void OnLog(const char* s) { if (showLog) printf("      [%.0f] %s\n", logW ? logW->t : 0, s); }

// Every figure here comes from the runs' fields and the machines, not from what the board says in words, so a change to its
// wording changes nothing here. Stood-still time on the way is split three ways: waiting for a one-lane road (yielding, or no
// room past it), queueing for the load or dump place (without its turn there), and the rest (traffic)
struct Res {
    int loads = 0, touch = 0, near = 0, standoffs = 0, reroutes = 0, moving = 0, pingPong = 0, long2x = 0, parkFlips = 0, flips = 0, parkMax = 0, meetFlips = 0;
    double queue = 0, lane = 0, traffic = 0, clear = 1e9, longest = 0, still = 0, worstRatio = 0, truckMin = 0, tickP99 = 0, tickMean = 0; std::string closest;
};
Res RunScene(const Scene& S, double minutes, double slip, double planDelay) {
    sim::World w; logW = &w; w.slip = slip; w.board.PlanOnOwnThread(false); w.board.PlanDelay(planDelay); w.board.SetLog(OnLog);
    S.setup(w);
    Res r; struct Prog { V2 p; double t = 0; bool in = false; }; std::map<std::string, Prog> prog; std::map<std::string, int> park; std::map<std::string, std::deque<double>> parkT;   // (park: on or off; parkT: when it changed in the last minute)
    // a new route on the same leg (same state, same goal) is a reroute; its length against the straight way there
    struct Leg { Run st = Run::Idle; int goal = 0; const void* pts = nullptr; double len = -1; size_t n = 0; std::string by; double t = -1; }; std::map<std::string, Leg> legs;
    std::map<std::string, std::pair<std::string, double>> lastRound;   // who last went round whom, and when
    std::vector<double> tick; double quiet = 0; const int ticks = (int)(minutes * 3600);
    for (int i = 0; i < ticks; i++) {
        double plan0 = w.board.PlanCpuMs(); w.Step(1.0 / 60); tick.push_back(std::max(0.0, w.tickCpu - (w.board.PlanCpuMs() - plan0)));
        for (auto& c : w.lastControls) { int& k = park[c.name]; int now = c.park > 0.5 ? 1 : 0; if (k != now) { r.parkFlips++; auto& q = parkT[c.name]; q.push_back(w.t); while (!q.empty() && q.front() < w.t - 60) q.pop_front(); r.parkMax = std::max(r.parkMax, (int)q.size()); if (getenv("PARKDBG")) { auto it = w.board.Runs().find(c.name); const sim::SimM* x = w.Find(c.name); printf("      [%.1f] park %d %s %s | %s v %.2f drive %.2f brake %.2f\n", w.t, now, c.name.c_str(), it == w.board.Runs().end() ? "?" : RunName(it->second.st), it == w.board.Runs().end() ? "" : it->second.why.c_str(), x ? x->v : 0, c.drive, c.brake); } } k = now; }
        for (auto& kv : w.board.Runs()) {
            const TruckRun& t = kv.second; Leg& L = legs[kv.first]; const bool on = t.st == Run::ToLoad || t.st == Run::ToDump || t.st == Run::ToPark;
            if (!on || t.path.pts.empty()) { if (t.st != L.st) L = Leg(); L.st = t.st; L.goal = t.goal; continue; }
            if (t.st == L.st && t.goal == L.goal && L.len >= 0 && (std::fabs(t.path.Length() - L.len) > 0.01 || t.path.pts.size() != L.n)) {
                r.reroutes++; const sim::SimM* x = w.Find(kv.first); if (x && std::fabs(x->v) > 0.5) r.moving++; double straight = 1;   // (moving: taken while it drove on, a look ahead)
                if (x && !t.path.pts.empty()) straight = std::max(20.0, Dist(x->p, t.path.pts.back().p));
                double ratio = (t.path.Length() - t.s) / straight; r.worstRatio = std::max(r.worstRatio, ratio); if (ratio > 2 && t.path.Length() > 60) r.long2x++;
                if (!L.by.empty()) { auto o = lastRound.find(L.by); if (o != lastRound.end() && o->second.first == kv.first && w.t - o->second.second < 90) r.pingPong++; lastRound[kv.first] = {L.by, w.t}; }
                if (showLog) printf("      [%.0f] reroute %s: %.0f m (x%.1f the straight way), held by '%s'\n", w.t, kv.first.c_str(), t.path.Length(), ratio, L.by.c_str());
            }
            L.st = t.st; L.goal = t.goal; L.len = t.path.Length(); L.n = t.path.pts.size(); if (!t.blockedBy.empty()) L.by = t.blockedBy, L.t = w.t; else if (w.t - L.t > 5) L.by.clear();
        }
        if (i % 10) continue;
        const double dt = 10 / 60.0; std::string who; double cl = w.MinClearance(&who);
        if (cl < r.clear) { r.clear = cl; r.closest = who + " at " + N(std::floor(w.t)) + " s"; }
        if (cl < 0) r.touch++; else if (cl < 1) r.near++;
        if (showLog && cl < 0.9) { printf("      [%.0f] close %.2f m: %s\n", w.t, cl, who.c_str()); for (auto& kv : w.board.Runs()) { auto* x = w.Find(kv.first); printf("        %s %s v %.1f at %.1f,%.1f h %.0f s %.0f/%.0f | %s | by '%s'\n", kv.first.c_str(), RunName(kv.second.st), x->v, x->p.x, x->p.z, x->hf / DEG, kv.second.s, kv.second.path.Length(), kv.second.why.c_str(), kv.second.blockedBy.c_str()); } }
        bool any = false;
        for (auto& kv : w.board.Runs()) {
            const TruckRun& t = kv.second; const sim::SimM* x = w.Find(kv.first); if (!x || !t.controlling) continue;
            r.truckMin += dt / 60;
            const bool on = t.st == Run::ToLoad || t.st == Run::ToDump || t.st == Run::ToPark;
            if (std::fabs(x->v) > 0.3 || t.st == Run::Loading || t.st == Run::Tipping || t.st == Run::Lowering) any = true;
            const bool lane = t.yielding || t.noRoom, queue = on && !lane && t.st != Run::ToPark && !t.holdsGoal;
            if (on && std::fabs(x->v) < 0.3) (queue ? r.queue : lane ? r.lane : r.traffic) += dt;
            Prog& p = prog[kv.first];
            if (!on || queue || lane || Dist(x->p, p.p) > 2) { if (p.in) r.standoffs++; p.p = x->p; p.t = w.t; p.in = false; }
            else if (w.t - p.t > 30 && !p.in) { p.in = true; if (showLog) printf("      [%.0f] standoff: %s (%s)\n", w.t, kv.first.c_str(), t.why.c_str()); }
            if (on) r.longest = std::max(r.longest, w.t - p.t);
        }
        quiet = any ? 0 : quiet + dt; r.still = std::max(r.still, quiet);
    }
    for (auto& kv : prog) if (kv.second.in) r.standoffs++;
    for (auto& kv : w.board.Runs()) r.loads += kv.second.loads;
    r.flips = w.board.Flips(); r.meetFlips = w.board.MeetFlips();
    std::sort(tick.begin(), tick.end()); double sum = 0; for (double t : tick) sum += t; r.tickMean = sum / std::max<size_t>(1, tick.size()); r.tickP99 = tick.empty() ? 0 : tick[tick.size() * 99 / 100];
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
    // 4b. two jobs whose hauls cross at right angles on open ground, three trucks each: a crossroads with no rules but the board's
    s.push_back({"cross", "2 jobs, 3 trucks each, hauls crossing at right angles", [](sim::World& w) {
        NavData d; d.grid = Ground({}, {-250, -300}, {250, 200}); w.board.SetNav(d);
        auto a = Row(w, 2, 3, {-30, 10}, 180, {-13, 0}); auto b = Row(w, 5, 3, {130, -60}, -90, {0, -13}); w.Step(1.0 / 60);
        StartJob(w, "large_loader_2", {0, 40}, 0, AddDump(w, {0, -210}, 180), a); StartJob(w, "large_loader_5", {150, -100}, 90, AddDump(w, {-120, -100}, -90), b); }});
    // 5. a one-lane spur right up to a small load pad (as at the owner's Load 1), three trucks: one turns round to leave in several
    // goes while the others come in
    s.push_back({"spur3", "3 trucks, a one-lane spur into a tight load pad", [](sim::World& w) {
        std::vector<Area> open{BoxA({-16, -40}, {20, 12}), Strip({{0, -40}, {0, -160}}, 4.2), BoxA({-60, -240}, {60, -155})};
        NavData d; d.grid = Ground(open, {-100, -280}, {100, 50}); std::vector<V2> rd; for (double z = -38; z >= -158; z -= 20) rd.push_back({0, z}); d.roads.push_back({"r0", "Spur", rd}); w.board.SetNav(d);
        auto t = Row(w, 2, 3, {-40, -200}, 90, {0, -14}); w.Step(1.0 / 60); Do(w, R"({"op":"road.set","id":-1,"oneLane":true})");
        StartJob(w, "large_loader_2", {-5, 5}, 0, AddDump(w, {30, -225}, 180), t); }});
    // 6. the pad of 1, with a truck nobody drives parked beside the way in to the load place, and a walker about
    s.push_back({"parked", "5 trucks, a parked truck by the load place's approach", [](sim::World& w) {
        NavData d; d.grid = Ground({}, {-250, -250}, {250, 250}); w.board.SetNav(d); auto t = Row(w, 2, 5, {14, -36}, -90, {13, 0});
        w.Add("truck_9", {-22, -20}, 10); w.Step(1.0 / 60);
        StartJob(w, "large_loader_2", {0, 0}, 0, AddDump(w, {-70, -105}, -135), t); }});
    // Recon scenarios from the game (the coordination work's list): S2, S3 and S5.
    // S2. a crossing while one truck turns round in several goes: job A loads at the end of a tight bay off a corridor and has to
    // turn round in it, job B hauls along the corridor right across the bay's mouth
    s.push_back({"s2turn", "S2: 2 jobs, one turns round in a dead-end bay, the other hauls across its mouth", [](sim::World& w) {
        std::vector<Area> open{BoxA({-170, -12}, {170, 12}), BoxA({-14, 12}, {16, 58}), BoxA({-230, -45}, {-170, 45}), BoxA({170, -45}, {230, 45})};
        NavData d; d.grid = Ground(open, {-260, -80}, {260, 80}); w.board.SetNav(d);
        auto a = Row(w, 2, 2, {-120, 4}, 90, {-14, 0}); auto b = Row(w, 4, 3, {120, -5}, 90, {14, 0}); w.Step(1.0 / 60);
        // job A: the load place at the bay's end, nose in (north); the loader beside it. Out again it turns round in the bay
        w.Add("large_loader_2", {11, 48}, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_2"}); w.Step(1.0 / 60);
        int job = (int)Do(w, "{\"op\":\"job.set\",\"loader\":\"large_loader_2\"}")["id"].Num();
        int dg = (int)Do(w, "{\"op\":\"place.set\",\"kind\":\"dig\",\"x\":11,\"z\":56,\"h\":0}")["id"].Num();
        int l = (int)Do(w, "{\"op\":\"place.set\",\"kind\":\"load\",\"x\":-5,\"z\":40,\"h\":0}")["id"].Num();
        int dump = AddDump(w, {-200, 25}, -90);
        Do(w, "{\"op\":\"job.set\",\"id\":" + N(job) + ",\"dig\":" + N(dg) + ",\"load\":" + N(l) + ",\"dump\":" + N(dump) + ",\"buckets\":2,\"trucks\":[\"hauler_2\",\"hauler_3\"]}");
        Do(w, "{\"op\":\"job.start\",\"id\":" + N(job) + "}");
        StartJob(w, "large_loader_4", {215, 0}, 90, AddDump(w, {-200, -25}, -90), b); }});
    // S3. head on in a corridor no wider than one truck and a bit (8 m between banks, not marked one lane), two jobs hauling both
    // ways along it; and the same 11 m wide, where two can just pass. The park/tm and pk/min columns count the parking brake going
    // on and off (pk/min: the most for one truck in any minute): a truck that waits sets it once and lets it off once
    s.push_back({"s3narrow", "S3: 2 jobs haul both ways along a 250 m corridor 8 m wide", [](sim::World& w) {
        std::vector<Area> open{Strip({{-130, 0}, {130, 0}}, 4.0), BoxA({-210, -45}, {-128, 45}), BoxA({128, -45}, {210, 45})};
        NavData d; d.grid = Ground(open, {-240, -80}, {240, 80}); w.board.SetNav(d);
        auto a = Row(w, 2, 2, {-150, -30}, 90, {-14, 0}); auto b = Row(w, 4, 2, {150, 30}, -90, {14, 0}); w.Step(1.0 / 60);
        StartJob(w, "large_loader_2", {-190, 10}, -90, AddDump(w, {185, -25}, 90), a);
        StartJob(w, "large_loader_4", {190, -10}, 90, AddDump(w, {-185, 25}, -90), b); }});
    s.push_back({"s3pass", "S3: the same corridor 11 m wide", [](sim::World& w) {
        std::vector<Area> open{Strip({{-130, 0}, {130, 0}}, 5.5), BoxA({-210, -45}, {-128, 45}), BoxA({128, -45}, {210, 45})};
        NavData d; d.grid = Ground(open, {-240, -80}, {240, 80}); w.board.SetNav(d);
        auto a = Row(w, 2, 2, {-150, -30}, 90, {-14, 0}); auto b = Row(w, 4, 2, {150, 30}, -90, {14, 0}); w.Step(1.0 / 60);
        StartJob(w, "large_loader_2", {-190, 10}, -90, AddDump(w, {185, -25}, 90), a);
        StartJob(w, "large_loader_4", {190, -10}, 90, AddDump(w, {-185, 25}, -90), b); }});
    // S5. trucks back in to a load place the loader works right beside: it goes to and fro at the pile, and comes to the truck's
    // body as soon as the truck says it is ready, while the next one backs in close by
    s.push_back({"s5backin", "S5: 3 trucks back in to a load place 10 m from where the loader works", [](sim::World& w) {
        NavData d; d.grid = Ground({}, {-200, -200}, {200, 200}); w.board.SetNav(d); auto t = Row(w, 2, 3, {30, -50}, -90, {13, 0}); w.Step(1.0 / 60);
        const double h = 0; w.Add("large_loader_2", V2{0, 0} - Dir(h) * 8, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_2"}); w.Step(1.0 / 60);
        V2 lp = V2{0, 0} - Dir(h) * 12 + Left(h) * 4.5;
        int job = (int)Do(w, "{\"op\":\"job.set\",\"loader\":\"large_loader_2\"}")["id"].Num();
        int dg = (int)Do(w, "{\"op\":\"place.set\",\"kind\":\"dig\",\"x\":0,\"z\":0,\"h\":0}")["id"].Num();
        int l = (int)Do(w, "{\"op\":\"place.set\",\"kind\":\"load\",\"x\":" + N(lp.x) + ",\"z\":" + N(lp.z) + ",\"h\":180}")["id"].Num();
        int dump = AddDump(w, {-60, -110}, -135); std::string q; for (auto& n : t) q += (q.empty() ? "\"" : ",\"") + n + "\"";
        Do(w, "{\"op\":\"job.set\",\"id\":" + N(job) + ",\"dig\":" + N(dg) + ",\"load\":" + N(l) + ",\"dump\":" + N(dump) + ",\"buckets\":2,\"trucks\":[" + q + "]}");
        Do(w, "{\"op\":\"job.start\",\"id\":" + N(job) + "}"); }});
    return s;
}
}  // namespace

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    std::string only; double minutes = 30, delay = 1.0; int runs = 3;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--minutes") && i + 1 < argc) minutes = atof(argv[++i]);
        else if (!strcmp(argv[i], "--delay") && i + 1 < argc) delay = atof(argv[++i]);
        else if (!strcmp(argv[i], "--runs") && i + 1 < argc) runs = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--log")) showLog = true; else only = argv[i];
    }
    // each scene `runs` times, with the tyres slipping more or less (the board is not told): the routes come out a little different
    const double slips[] = {0.88, 0.80, 0.95};
    printf("%d min each, %d runs (slip 0.88 / 0.80 / 0.95), routes reach the trucks %.1f s after they are asked for; sums over the runs, loads/h the mean\n", (int)minutes, runs, delay);
    printf("%-8s %5s %7s %6s %6s %8s %7s %5s %5s %6s %7s %7s %9s %5s %5s %5s %6s %8s %7s %6s %11s\n", "scene", "loads", "loads/h", "queue", "lane", "traffic", "closest", "touch", "near", "stndf", "longest", "still", "rerte", "flip", "meet", "ping", "worstx", "longx2", "park/tm", "pk/min", "tick ms");
    printf("%-8s %5s %7s %6s %6s %8s %7s %5s %5s %6s %7s %7s %9s %5s %5s %5s %6s %8s %7s %6s %11s\n", "", "", "", "t-s", "t-s", "t-s", "m", "smpl", "smpl", "", "s", "s", "all/moving", "60s", "flip", "", "", "", "", "max", "mean/p99");
    Res tot; tot.clear = 1e9;
    for (auto& S : Scenes()) {
        if (!only.empty() && S.name.rfind(only, 0) != 0) continue;
        Res a; a.clear = 1e9; std::string per;
        for (int k = 0; k < runs; k++) {
            Res r = RunScene(S, minutes, slips[k % 3], delay); per += (per.empty() ? "" : " ") + N(r.loads);
            a.loads += r.loads; a.queue += r.queue; a.lane += r.lane; a.traffic += r.traffic; a.touch += r.touch; a.near += r.near; a.standoffs += r.standoffs; a.reroutes += r.reroutes; a.moving += r.moving; a.flips += r.flips; a.meetFlips += r.meetFlips; a.pingPong += r.pingPong; a.long2x += r.long2x;
            a.parkFlips += r.parkFlips; a.parkMax = std::max(a.parkMax, r.parkMax); a.truckMin += r.truckMin; a.longest = std::max(a.longest, r.longest); a.still = std::max(a.still, r.still); a.worstRatio = std::max(a.worstRatio, r.worstRatio);
            a.tickMean += r.tickMean / runs; a.tickP99 = std::max(a.tickP99, r.tickP99); if (r.clear < a.clear) { a.clear = r.clear; a.closest = r.closest; }
        }
        printf("%-8s %5d %7.1f %6.0f %6.0f %8.0f %7.2f %5d %5d %6d %7.0f %7.0f %5d/%-3d %5d %5d %5d %6.1f %8d %7.2f %6d %5.3f/%.3f   (loads %s)\n", S.name.c_str(), a.loads, a.loads * 60 / minutes / runs, a.queue, a.lane, a.traffic, a.clear, a.touch, a.near, a.standoffs, a.longest, a.still, a.reroutes, a.moving, a.flips, a.meetFlips, a.pingPong, a.worstRatio, a.long2x, a.parkFlips / std::max(1e-9, a.truckMin), a.parkMax, a.tickMean, a.tickP99, per.c_str());
        if (a.clear < 0.5) printf("         closest: %s\n", a.closest.c_str());
        tot.loads += a.loads; tot.queue += a.queue; tot.lane += a.lane; tot.traffic += a.traffic; tot.touch += a.touch; tot.near += a.near; tot.standoffs += a.standoffs; tot.reroutes += a.reroutes; tot.moving += a.moving; tot.flips += a.flips; tot.meetFlips += a.meetFlips; tot.pingPong += a.pingPong; tot.long2x += a.long2x;
    }
    printf("%-8s %5d %7s %6.0f %6.0f %8.0f %7s %5d %5d %6d %7s %7s %5d/%-3d %5d %5d %5d %6s %8d\n", "total", tot.loads, "", tot.queue, tot.lane, tot.traffic, "", tot.touch, tot.near, tot.standoffs, "", "", tot.reroutes, tot.moving, tot.flips, tot.meetFlips, tot.pingPong, "", tot.long2x);
    return 0;
}
