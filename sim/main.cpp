// fleet_sim: the board on a simulated site, with the same web page and API the game mod serves.
//   ./build/fleet_sim [--port 8787] [--speed 1] [--trucks 3] [--empty] [--nojob]
// --empty: machines only, no places, roads or job (to try setting a site up from the page).
#include "../sim/sim.h"
#include "../src/web.h"
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

static std::atomic<bool> g_run{true};
static void OnSig(int) { g_run = false; }
static void Say(const char* s) { printf("%s\n", s); fflush(stdout); }

int main(int argc, char** argv) {
    int port = 8787, trucks = 3; double speed = 1; bool empty = false, nojob = false;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--port") && i + 1 < argc) port = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--speed") && i + 1 < argc) speed = atof(argv[++i]);
        else if (!strcmp(argv[i], "--trucks") && i + 1 < argc) trucks = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--empty")) empty = true;
        else if (!strcmp(argv[i], "--nojob")) nojob = true;
    }
    signal(SIGINT, OnSig); signal(SIGTERM, OnSig);
#ifdef SIGPIPE
    signal(SIGPIPE, SIG_IGN);
#endif
    sim::World w;
    w.board.SetLog(Say);
    if (empty) {
        w.Add("large_loader_2", {0, -8}, 0); w.loaders.push_back(sim::FakeLoader{"large_loader_2"});
        for (int i = 0; i < trucks; i++) w.Add("hauler_" + std::to_string(i + 2), {75.0 + 16 * i, -30.0}, -90);
        w.Add("walker", {-140, -70}, 0); w.Add("dozer_2", {-60, 25}, 30);
    } else w.Quarry(trucks, !nojob);
    fb::WebServer web; fb::WebConfig cfg; cfg.port = port; cfg.log = Say;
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
