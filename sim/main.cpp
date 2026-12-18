// fleet_sim: the board on a simulated site, with the same web page and API the game mod serves.
//   ./build/fleet_sim [--port 8787] [--speed 1] [--trucks 3] [--empty] [--nojob] [--lan] [--surface] [--staked]
// --lan: other devices on the network can open it too (as "allow other devices" in the game)
// --empty: machines only, no places, roads or job (to try setting a site up from the page).
// --excavator: also a mod excavator (its setup answered as Steady Loader would: 40 s after Start or Set up) and the game's own one (which cannot load)
// --surface: flat ground under the quarry, with a pothole, ruts and a heap on the Pit road (the Road surface layer).
#include "../sim/sim.h"
#include "../src/web.h"
#include "../src/roadcond.h"
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
// --real <real.bin> <state.json>: a saved copy of a real site's ground and machines (as TestRealGround loads it), for trying the page on
static bool Real(sim::World& w, const char* bin, const char* state) {
    using namespace fb; FILE* f = fopen(bin, "rb"); if (!f) return false; int W = 0, H = 0, k = 0, nr = 0; double st, x0, z0; size_t g0 = fread(&W, 4, 1, f); g0 = fread(&H, 4, 1, f); g0 = fread(&st, 8, 1, f); g0 = fread(&x0, 8, 1, f); g0 = fread(&z0, 8, 1, f);
    std::vector<float> Y(W * H), A(W * H); g0 = fread(Y.data(), 4, W * H, f); g0 = fread(A.data(), 4, W * H, f); g0 = fread(&k, 4, 1, f); std::vector<float> t(k * 2); g0 = fread(t.data(), 4, k * 2, f); (void)g0;
    auto g = std::make_shared<NavGrid>(); g->w = W / 2; g->h = H / 2; g->step = 2 * st; g->x0 = x0; g->z0 = z0; for (int z = 0; z < g->h; z++) for (int x = 0; x < g->w; x++) { g->y.push_back(Y[z * 2 * W + x * 2]); g->water.push_back(A[z * 2 * W + x * 2]); }
    for (int i = 0; i < k; i++) g->trees.push_back({t[i * 2], t[i * 2 + 1]});
    NavData d; d.grid = g; g0 = fread(&nr, 4, 1, f); for (int i = 0; i < nr; i++) { int q[3]; g0 = fread(q, 4, 3, f); std::vector<float> p(q[2] * 2); g0 = fread(p.data(), 4, q[2] * 2, f); GameRoad r; r.key = "k" + std::to_string(i); r.name = "Road " + std::to_string(i + 1); for (int j = 0; j < q[2]; j++) r.pts.push_back({p[j * 2], p[j * 2 + 1]}); d.roads.push_back(r); } fclose(f);
    std::string txt; if (FILE* q = fopen(state, "rb")) { char b[65536]; size_t n; while ((n = fread(b, 1, sizeof b, q)) > 0) txt.append(b, n); fclose(q); } Json s; if (!Json::Parse(txt, s)) return false;
    auto add = [&](const std::string& n, V2 p, double h) { auto& m = w.Add(n, p, h); if (m.kind == Kind::Person) { m.pause = 1e9; return; } m.canDrive = n == "truck" || n == "hooklift"; if (m.canDrive) { m.steer = Obs::Steer::Wheels; m.geomKnown = true; m.geom = GeometryOf(m.kind); } };
    for (size_t i = 0; i < s["machines"].Size(); i++) { const Json& m = s["machines"][i]; add(m["name"].Str(), {m["x"].Num(), m["z"].Num()}, m["h"].Num()); }
    add("hauler_3", {352, -500}, 107); add("hauler_4", {338, -497}, 107); w.loaders.push_back(sim::FakeLoader{"large_loader_3"});
    w.hills = MakeCostGrid(*g); w.board.SetNav(d); std::string err; w.board.LoadPlan(txt, &err); return true;
}

// --surface: the quarry on flat ground with a damaged Pit road (a pothole, ruts, a heap), to try the Road surface layer on
// --staked: flat ground, and two roads staked out in the game, to try a staked road's card and copying it to the board
static void Surface(sim::World& w, bool damage, bool staked) {
    using namespace fb; auto y = [damage](double x, double z) {
        if (!damage) return 0.0;
        double v = 0, d = std::hypot(x + 35, z + 15); if (d < 0.8) v -= 0.16 * 0.5 * (1 + std::cos(3.14159 * d / 0.8));
        if (x > -58 && x < -42) for (double o : {-16.2, -13.8}) if (std::fabs(z - o) < 0.35) v -= 0.1;
        d = std::hypot(x + 70, z + 27); if (d < 1.3) v += 0.45 * 0.5 * (1 + std::cos(3.14159 * d / 1.3));
        return v; };
    auto g = std::make_shared<NavGrid>(); g->w = g->h = 700; g->step = 1; g->x0 = g->z0 = -350; g->y.assign(700 * 700, 0); g->water.assign(700 * 700, 0);
    for (int k = 0; k < 700; k++) for (int i = 0; i < 700; i++) g->y[(size_t)k * 700 + i] = (float)y(-350.0 + i, -350.0 + k);
    NavData d; d.grid = g; d.fine = ReadStrips(w.board.RoadLines(), 6, 2800, 2800, 0.25, -350, -350, [&](int k, int i0, int n, float* out) { for (int i = 0; i < n; i++) out[i] = (float)y(-350 + (i0 + i) * 0.25, -350 + k * 0.25); return true; });
    if (staked) {
        d.roads.push_back(GameRoad{"s1", "Road 1", {{-150, 60}, {-110, 70}, {-60, 72}, {-10, 60}, {40, 62}}, {}});
        d.roads.push_back(GameRoad{"s2", "Road 2", {{60, -120}, {100, -110}, {150, -112}}, {}});
    }
    w.board.SetNav(d);
}

static std::atomic<bool> g_run{true};
static void OnSig(int) { g_run = false; }
static void Say(const char* s) { printf("%s\n", s); fflush(stdout); }

int main(int argc, char** argv) {
    int port = 8787, trucks = 3; double speed = 1; bool empty = false, nojob = false, lan = false, surface = false, exc = false, staked = false; const char *real = nullptr, *state = nullptr;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--port") && i + 1 < argc) port = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--speed") && i + 1 < argc) speed = atof(argv[++i]);
        else if (!strcmp(argv[i], "--trucks") && i + 1 < argc) trucks = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--empty")) empty = true;
        else if (!strcmp(argv[i], "--nojob")) nojob = true;
        else if (!strcmp(argv[i], "--lan")) lan = true;
        else if (!strcmp(argv[i], "--surface")) surface = true;
        else if (!strcmp(argv[i], "--excavator")) exc = true;
        else if (!strcmp(argv[i], "--staked")) staked = true;
        else if (!strcmp(argv[i], "--real") && i + 2 < argc) real = argv[++i], state = argv[++i];
    }
    signal(SIGINT, OnSig); signal(SIGTERM, OnSig);
#ifdef SIGPIPE
    signal(SIGPIPE, SIG_IGN);
#endif
    sim::World w;
    w.board.SetLog(Say);
    if (real) { if (!Real(w, real, state)) { printf("cannot read %s\n", real); return 1; } }
    else if (empty) {
        w.Add("large_loader_2", {0, -8}, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_2"});
        for (int i = 0; i < trucks; i++) w.Add("hauler_" + std::to_string(i + 2), {75.0 + 16 * i, -30.0}, -90);
        w.Add("walker", {-140, -70}, 0); w.Add("dozer_2", {-60, 25}, 30);
        w.AddRoller("compactor", {-50, 40}, 0);
    } else { w.Quarry(trucks, !nojob); w.AddRoller("compactor", {-182, -124}, -60); }   // a roller, parked beside the dump road
    if ((surface || staked) && !real) Surface(w, surface, staked);
    if (exc) {
        w.Add("excavator_2", {30, 20}, 0); sim::FakeLoader L{"excavator_2"}; L.still = true; L.digger = true; w.loaders.push_back(L);
        w.Add("excavator_9", {50, 20}, 0).digWhyNot = "it is the game's own excavator, and Steady Loader cannot read its arm. Use a mod excavator (such as the DRM EX-55 or the Long Reach Excavator)";
    }
    fb::WebServer web; fb::WebConfig cfg; cfg.port = port; cfg.lan = lan; cfg.log = Say;
    // the page from disk when run from the source folder, so it can be edited and reloaded
    if (FILE* f = fopen("web/index.html", "rb")) { fclose(f); cfg.pageFile = "web/index.html"; }
    if (!web.Start(&w.board, cfg)) return 1;
    auto t0 = std::chrono::steady_clock::now(); long ticks = 0;
    while (g_run) {
        double real = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        long want = (long)(real * 60 * speed);
        int n = 0;
        while (ticks < want && n++ < 600) { w.Step(1.0 / 60); ticks++; }
        std::this_thread::sleep_for(std::chrono::milliseconds(8));
    }
    web.Stop();
    return 0;
}
