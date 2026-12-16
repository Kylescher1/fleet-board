// perf: what the board costs the game's thread over a long session. The quarry with its job running, on ground with a road
// surface (so the full state has what a real site's has), and a page that asks as the dashboard does: the state 4 times a
// second, all of it every 2.5 s; the ground at the dig changes every 3 s, as when a loader digs.   ./build/perf [--minutes N] [--trucks N] [--still]
// Per 5 minutes of the site's time: the board's Tick (CPU ms a tick, route planning left out: the game does that on its own
// thread), and what a state costs: how long the board is locked for it (the game's tick waits that long) and the whole of it.
// A number that grows from one row to the next is a cost that grows with the session.
#include "sim.h"
#include "../src/roadcond.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <algorithm>
using namespace fb;
static double Wall() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
struct Stat { double sum = 0, max = 0; int n = 0; void Add(double v) { sum += v; max = std::max(max, v); n++; } double Avg() const { return n ? sum / n : 0; } };
int main(int argc, char** argv) {
    int minutes = 60, trucks = 3; bool still = false;
    for (int i = 1; i < argc; i++) { if (!strcmp(argv[i], "--minutes") && i + 1 < argc) minutes = atoi(argv[++i]); else if (!strcmp(argv[i], "--trucks") && i + 1 < argc) trucks = atoi(argv[++i]); else if (!strcmp(argv[i], "--still")) still = true; }
    sim::World w; w.board.PlanOnOwnThread(false); w.Quarry(trucks, true); NavData nav;
    {   // level ground with a pothole, ruts and a heap on the Pit road (as fleet_sim --surface)
        auto y = [](double x, double z) {
            double v = 0, d = std::hypot(x + 35, z + 15); if (d < 0.8) v -= 0.16 * 0.5 * (1 + std::cos(3.14159 * d / 0.8));
            if (x > -58 && x < -42) for (double o : {-16.2, -13.8}) if (std::fabs(z - o) < 0.35) v -= 0.1;
            d = std::hypot(x + 70, z + 27); if (d < 1.3) v += 0.45 * 0.5 * (1 + std::cos(3.14159 * d / 1.3));
            return v; };
        auto g = std::make_shared<NavGrid>(); g->w = g->h = 700; g->step = 1; g->x0 = g->z0 = -350; g->y.assign(700 * 700, 0); g->water.assign(700 * 700, 0);
        for (int k = 0; k < 700; k++) for (int i = 0; i < 700; i++) g->y[(size_t)k * 700 + i] = (float)y(-350.0 + i, -350.0 + k);
        nav.grid = g; NavData& d = nav; d.fine = ReadStrips(w.board.RoadLines(), 6, 2800, 2800, 0.25, -350, -350, [&](int k, int i0, int n, float* out) { for (int i = 0; i < n; i++) out[i] = (float)y(-350 + (i0 + i) * 0.25, -350 + k * 0.25); return true; });
        w.board.SetNav(d);
    }
    printf("perf: the quarry, %d trucks, %d minutes; a page asking for the state 4 times a second, in full every 2.5 s\n", trucks, minutes);
    printf("  %-9s %-22s %-28s %-28s %s\n", "minutes", "tick ms avg/p99/max", "state: locked, whole, kB", "full: locked, whole, kB", "loads");
    std::string perfText; std::vector<double> ticks; Stat sl, sw, fl, fw; size_t sBytes = 0, fBytes = 0; int loads = 0;
    const int perRow = 5 * 60 * 60;
    for (int i = 1; i <= minutes * 3600; i++) {
        if (!still && i % 180 == 0) {   // the ground changes as the loader digs: a new survey every 3 s, as in the game (--still: never)
            auto g = std::make_shared<NavGrid>(*nav.grid); int k = (i / 180) % 40; for (int z = 0; z < 3; z++) for (int x = 0; x < 3; x++) g->y[(size_t)(352 + z + k / 8) * 700 + 348 + x + k % 8] -= 0.05f;
            nav.grid = g; NavData d = nav; w.board.SetNav(d);
        }
        double plan0 = w.board.PlanCpuMs(); w.Step(1.0 / 60); ticks.push_back(std::max(0.0, w.tickCpu - (w.board.PlanCpuMs() - plan0)));
        if (i % 15 == 0) {
            const bool full = i % 150 == 0; double t0 = Wall(); std::string s = w.board.State(full); double ms = Wall() - t0;
            if (full) { fl.Add(w.board.StateLockedMs()); fw.Add(ms); fBytes = s.size(); } else { sl.Add(w.board.StateLockedMs()); sw.Add(ms); sBytes = s.size(); }
            if (full) { size_t at = s.find("\"perf\":"); if (at != std::string::npos) { size_t e = s.find('}', at); perfText = s.substr(at + 7, e - at - 6); } }
            if (ms > 5 && getenv("PERF_DBG")) printf("    slow state at %.1f s: %.1f ms whole, %.2f locked (cpu)\n", w.t, ms, w.board.StateLockedMs());
        }
        if (i % perRow == 0) {
            std::sort(ticks.begin(), ticks.end()); double sum = 0; for (double v : ticks) sum += v;
            loads = 0; for (auto& kv : w.board.Runs()) loads += kv.second.loads;
            char a[64], b[80], c[80]; snprintf(a, sizeof a, "%.3f/%.3f/%.2f", sum / ticks.size(), ticks[ticks.size() * 99 / 100], ticks.back());
            snprintf(b, sizeof b, "%.2f/%.2f, %.2f/%.2f, %.0f", sl.Avg(), sl.max, sw.Avg(), sw.max, sBytes / 1024.0);
            snprintf(c, sizeof c, "%.2f/%.2f, %.2f/%.2f, %.0f", fl.Avg(), fl.max, fw.Avg(), fw.max, fBytes / 1024.0);
            printf("  %3d-%-5d %-22s %-28s %-28s %d\n", i / 3600 - 5, i / 3600, a, b, c, loads); fflush(stdout);
            ticks.clear(); sl = sw = fl = fw = Stat();
        }
    }
    printf("  the board's own count of the last minute (\"perf\" in the state): %s\n", perfText.c_str());
    return 0;
}
