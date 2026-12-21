#include <cstddef>
#include "fleet_link.h"
// a fake Dirt Town: a site laid out as build 5c25db8fe242 lays it out, with simple machines driven by their control inputs
#include "modloader.h"
#include <windows.h>
#include <unistd.h>
#include <algorithm>
#define _strdup strdup
using std::max; using std::min;
// a stand-in for the Dirt Town Mod Loader's version.dll: just enough of MLApi for fleet_board.dll

#include <cstdio>
#include <cstdarg>
#include <cstring>
static MLApi api;
void* g_tick = nullptr;
double g_player[3] = {30, 0, 30};
static void Log(const char* mod, const char* fmt, ...) { va_list a; va_start(a, fmt); printf("[log] %s: ", mod); vprintf(fmt, a); printf("\n"); va_end(a); fflush(stdout); }
static int Subscribe(const char* mod, int ev, void* fn) { if (ev == ML_TICK) { g_tick = fn; return 1; } return 0; }
static int Zero(const char*, const char*) { return 0; }
static int KeyName(const char*, const char* n, char* out, int len) { snprintf(out, len, "%s", !strcmp(n, "open the board") ? "F5" : ""); return 1; }
static int Setting(const char*, const char* name, char* out, int n) {
    const char* v = getenv(!strcmp(name, "port") ? "FB_PORT" : "FB_NONE");
    if (!v) return 0; snprintf(out, n, "%s", v); return 1;
}
static int SetSetting(const char*, const char*, const char*) { return 1; }
static void Toast(const char* t) { printf("[toast] %s\n", t); fflush(stdout); }
static uintptr_t Controlled(uintptr_t) { return 0; }
static int PlayerPos(uintptr_t, double xyz[3]) { memcpy(xyz, g_player, sizeof g_player); return 1; }
// FB_GHOST=1: a multiplayer game this game hosts, with a guest (player 1) whose figure is left standing when they get into
// a machine (the bug: trucks waited behind players on foot who were not there)
static bool g_ghost = getenv("FB_GHOST") != nullptr;
// FB_MP=1: a multiplayer game this one hosts, where player 1's game runs hauler_9 (see Remote below)
static bool g_mp = getenv("FB_MP") != nullptr; static uintptr_t g_remote = 0;
// FB_BLIND=1: a mod loader that does not know this build (2.4.0 on 8bc760ee0dcf): it says "no session" and -2 for every machine
static bool g_blind = getenv("FB_BLIND") != nullptr;
static int Session(int* p) { if (p) *p = 0; return !g_blind && (g_ghost || g_mp) ? 1 : 0; }
int32_t* g_owner = nullptr; uintptr_t* g_list = nullptr; size_t g_n = 0;   // whose game runs each machine
static int Simulator(uintptr_t, uintptr_t m) { if (g_blind) return -2; if (g_mp) return m == g_remote ? 1 : 0; for (size_t i = 0; i < g_n; i++) if (g_list[i] == m) return g_owner[i]; return -2; }
// the step's one call of the function that resets the run flags (exe+0xEE84C0): ML_TICK first, then the reset
static uint8_t g_run[64]; static void (*g_hook)(uintptr_t) = nullptr;
static void ResetPart(uintptr_t site) { ((void (*)(uintptr_t))g_tick)(site); memset(g_run, 0, sizeof g_run); }
static int HookCall(const char*, uint32_t site, uint32_t target, void* fn, void** orig) {
    if (site != 0x10F57E9 || target != 0xEE84C0) return 0;
    *orig = (void*)&ResetPart; g_hook = (void (*)(uintptr_t))fn; return 1;
}
const MLApi* ModLoaderApi(int v) {
    api.version = 5; api.loader_version = "fake"; api.game = nullptr;
    api.Log = Log; api.Subscribe = Subscribe; api.KeyHeld = Zero; api.KeyPressed = Zero; api.KeyName = KeyName;
    api.Setting = Setting; api.SetSetting = SetSetting; api.Toast = Toast; api.Controlled = Controlled; api.PlayerPos = PlayerPos;
    api.game_id = "5c25db8fe242"; api.game_version = "0.2.0"; api.steam_branch = ""; api.Session = Session; api.Simulator = Simulator; api.HookCall = HookCall;
    return &api;
}

const MLApi* (*g_bind)() = []() { return ModLoaderApi(5); };
BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID);
extern "C" int FleetBoardLoaderOrder(const char*, FleetLoaderOrder*);
extern "C" void FleetBoardLoaderReport(const char*, const FleetLoaderReport*);

#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include "fleet_link.h"
typedef void (*TickFn)(uintptr_t);
static const double DEG = M_PI / 180;
struct Mach { uint8_t* mem; std::string name; double x, z, h, g, v, bed; bool art; };
static std::vector<Mach> ms;
static void* vtable[32];
// slot 23: fn(double out[4], machine) -> the machine's place (kept at +0x1500 in this fake)
static void* PosFn(double* out, uintptr_t m) { memcpy(out, (void*)(m + 0x1500), 24); out[3] = 0; return out; }
static void Pose(uint8_t* m, int off, double x, double y, double z, double h, double pitch) {
    // rows: x axis (left), y axis (up), z axis (forward); pitch tilts the forward axis up
    double s = sin(h), c = cos(h), cp = cos(pitch), sp = sin(pitch);
    float R[3][4] = {{(float)c, 0, (float)-s, 0}, {(float)(-s * -sp), (float)cp, (float)(-c * -sp), 0}, {(float)(s * cp), (float)sp, (float)(c * cp), 0}};
    // y row for a pitch about x: y' = cp*y - sp*z ; z' = sp*y + cp*z
    float Y[3] = {(float)(-sp * s), (float)cp, (float)(-sp * c)}; memcpy(R[1], Y, 12);
    memcpy(m + off, R, sizeof R); double P[3] = {x, y, z}; memcpy(m + off + 0x40, P, 24);
}
static void Write(Mach& k) {
    double P[3] = {k.x, 0, k.z}; memcpy(k.mem + 0x1500, P, 24);
    if (k.name.rfind("large_loader", 0) == 0) {
        Pose(k.mem, 0x1100, k.x, 0, k.z, k.h, 0);
        double hx = k.x - sin(k.h) * 1.32, hz = k.z - cos(k.h) * 1.32, hr = k.h - k.g;
        Pose(k.mem, 0x1160, hx - sin(hr) * 0.88, 0, hz - cos(hr) * 0.88, hr, 0);
        float kg = 1234; memcpy(k.mem + 0x1280, &kg, 4);
    } else if (k.name.rfind("hauler", 0) == 0) {
        Pose(k.mem, 0x1280, k.x, 0, k.z, k.h, 0);
        double hx = k.x - sin(k.h) * 1.75, hz = k.z - cos(k.h) * 1.75, hr = k.h - k.g;
        double rx = hx - sin(hr) * 2.525, rz = hz - cos(hr) * 2.525;
        Pose(k.mem, 0x12E0, rx, 0, rz, hr, 0);
        Pose(k.mem, 0x11A0, rx, 1, rz, hr, k.bed * DEG);
    }
}
static void Figure(Mach& k, double x, double z) { double P[3] = {x, 0, z}; memcpy(k.mem + 0x10A0, P, 24); k.x = x; k.z = z; }   // a figure on foot: its place at +0x10A0
static Mach& Add(const char* name, double x, double z, double hdeg) {
    Mach k; k.mem = (uint8_t*)calloc(1, 0x1600); k.name = name; k.x = x; k.z = z; k.h = hdeg * DEG; k.g = 0; k.v = 0; k.bed = 0;
    *(void***)k.mem = vtable;
    struct Str { const char* p; uint64_t n; } s{_strdup(name), strlen(name)}; memcpy(k.mem + 8, &s, sizeof s);
    ms.push_back(k); Write(ms.back()); return ms.back();
}
int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    double seconds = argc > 1 ? atof(argv[1]) : 60, speedup = argc > 2 ? atof(argv[2]) : 4;
    for (auto& v : vtable) v = (void*)&PosFn;
    Add("large_loader_2", 0, -3.5, 0); Add("large_loader_2_bucket", 0, -0.5, 0);
    Add("hauler_2", 40, -30, -90); Add("hauler_3", 56, -30, -90); Add("dozer_1", -30, 20, 45);
    size_t figs = ms.size();   // the players' figures stand after the machines here: the host's, then the guest's
    if (g_ghost) { Figure(Add("walker", 80, 60, 0), 80, 60); Figure(Add("walker_2", 33, -30, 0), 33, -30); }
    if (g_mp) g_remote = (uintptr_t)Add("hauler_9", 20, -75, 0).mem;   // last in the list, so that it can leave it
    uint8_t* site = (uint8_t*)calloc(1, 0x25000);
    uintptr_t* list = (uintptr_t*)calloc(ms.size(), 8); for (size_t i = 0; i < ms.size(); i++) list[i] = (uintptr_t)ms[i].mem;
    uint8_t* ctl = (uint8_t*)calloc(ms.size(), 0xE4);
    auto put = [&](uintptr_t off, uint64_t v) { memcpy(site + off, &v, 8); };
    put(0x15770, (uintptr_t)list); put(0x15778, (uintptr_t)(list + ms.size()));
    put(0x15978, (uintptr_t)ctl); put(0x15980, (uintptr_t)(ctl + 0xE4 * ms.size()));
    put(0x15E60, (uintptr_t)g_run); put(0x15E68, (uintptr_t)(g_run + ms.size()));
    put(0x156A0, g_ghost ? figs : ms.size()); int seat = -1; memcpy(site + 0x15B5C, &seat, 4);
    // the owners list, right behind the player's number (0x15C14): the host runs everything, the guest their own figure
    g_owner = (int32_t*)calloc(ms.size(), 4); g_list = list; g_n = ms.size(); if (g_ghost) g_owner[figs + 1] = 1;
    put(0x15C18, (uintptr_t)g_owner); put(0x15C20, (uintptr_t)(g_owner + ms.size()));
    size_t dozer = 4, guest = figs + 1; int phase = 0;
    DllMain(nullptr, DLL_PROCESS_ATTACH, nullptr);
    TickFn tick = (TickFn)g_tick; auto order = &FleetBoardLoaderOrder; auto report = &FleetBoardLoaderReport;
    if (!tick || !order || !report) { printf("missing tick %p order %p report %p\n", (void*)tick, (void*)order, (void*)report); return 1; }
    int ticks = (int)(seconds * 60); double loadingSince = -1; std::string loadingTruck; int dumps = 0; bool wasUp[8] = {};
    for (int t = 0; t < ticks; t++) {
        memcpy(site + 0x173A4, &t, 4);
        if (g_ghost) {   // the guest: on foot in front of hauler_2 (0-3 s), in dozer_1 (3-60 s, the figure stays put), out again beside it
            double s = t / 60.0; Mach& w = ms[guest];
            if (s < 3) Figure(w, 33 + 1.0 * sin(s * 3), -30);   // walks about a little first (a figure that moved counts for good in single player)
            else if (s < 60) { if (phase == 0) { phase = 1; g_owner[dozer] = 1; printf("t=%.0f the guest gets into dozer_1; their figure stays at (%.1f, %.1f)\n", s, w.x, w.z); } }
            else { if (phase == 1) { phase = 2; g_owner[dozer] = 0; printf("t=%.0f the guest gets out beside dozer_1\n", s); } Figure(w, -27 + 0.5 * sin(s), 22); }
        }
        memset(ctl, 0, ms.size() * 0xE4); for (size_t i = 0; i < ms.size(); i++) ((float*)(ctl + 0xE4 * i))[15] = 1;   // the game clears the inputs each frame
        if (g_hook) g_hook((uintptr_t)site); else ResetPart((uintptr_t)site);
        double dt = 1 / 60.0;
        for (size_t i = 0; i < ms.size(); i++) {
            Mach& k = ms[i]; if (k.name.rfind("hauler", 0) != 0 || (uintptr_t)k.mem == g_remote) continue;
            float* c = (float*)(ctl + 0xE4 * i);
            double drive = c[0], steer = c[1], tip = c[2], brake = c[4];
            // nobody in it: the engine runs only while its flag is set, and without it drive and tip are dropped
            uint8_t& eng = k.mem[0xC90]; static double start[64]; if (!g_run[i]) eng = 0; else if (eng == 0) { eng = 1; start[i] = 0.45; } else if (eng == 1 && (start[i] -= dt) <= 0) eng = 2;
            if (eng != 2) drive = tip = 0;
            double target = drive * 7.0; if (brake > 0.5) target = 0;
            double acc = target > k.v ? 2.0 : -4.5; if (fabs(target - k.v) < fabs(acc) * dt) k.v = target; else k.v += acc * dt;
            double gt = -steer * 0.7; k.g += std::max(-0.9 * dt, std::min(0.9 * dt, gt - k.g));
            double kap = sin(k.g) / (1.9 * cos(k.g) + 3.0);
            k.h += k.v * kap * dt; k.x += sin(k.h) * k.v * dt; k.z += cos(k.h) * k.v * dt;
            k.bed = std::max(0.0, std::min(55.0, k.bed + tip * 8 * dt));
            if (k.bed > 35 && !wasUp[i]) { wasUp[i] = true; dumps++; printf("t=%.0f %s tipped (%.0f deg)\n", t / 60.0, k.name.c_str(), k.bed); }
            if (k.bed < 2) wasUp[i] = false;
            Write(k);
        }
        // player 1's hauler_9 as this game hears of it: news ten times a second; it drives north across the yard at 3 m/s,
        // the news stops at 12 s (it drives on), comes back at 20 s where it got to (a jump), stops for good at 40 s (its
        // player left, the machine stays) and at 100 s it is gone from the site
        if (g_mp) {
            Mach& k = ms.back(); double ts = t / 60.0; static double tz = -75; static bool gone = false;
            if (ts > 5 && ts < 45) tz += 3.0 / 60;
            bool news = t % 6 == 0 && ts < 40 && !(ts > 12 && ts < 20);
            if (news) { k.z = tz; Write(k); }
            if (ts >= 100 && !gone) {
                put(0x15778, (uintptr_t)(list + 5)); put(0x15980, (uintptr_t)(ctl + 0xE4 * 5)); put(0x156A0, 5);
                printf("t=%.0f hauler_9 left the site\n", ts); gone = true;
            }
        }
        // Steady Loader, as the link expects it: load the truck that stands ready, 2 s a bucket
        if (t % 6 == 0) {
            FleetLoaderOrder o{}; FleetLoaderReport r{}; r.version = FLEET_LINK_VERSION;
            if (order("large_loader_2", &o) && o.active) {
                strcpy(r.state, "digging");
                for (int k = 0; k < o.truck_count; k++) if (o.trucks[k].ready) {
                    if (loadingTruck != o.trucks[k].name) { loadingTruck = o.trucks[k].name; loadingSince = t / 60.0; }
                    snprintf(r.loading, sizeof r.loading, "%s", loadingTruck.c_str()); strcpy(r.state, "loading");
                    r.buckets_in = (int)((t / 60.0 - loadingSince) / 2);
                    if (r.buckets_in >= o.buckets_per_truck) { snprintf(r.done_truck, sizeof r.done_truck, "%s", loadingTruck.c_str()); printf("t=%.0f loaded %s\n", t / 60.0, loadingTruck.c_str()); loadingTruck.clear(); }
                    break;
                }
            } else strcpy(r.state, "waiting for the board");
            report("large_loader_2", &r);
        }
        if (t % 600 == 0) { printf("t=%3.0f", t / 60.0); for (auto& k : ms) if (k.name.rfind("hauler", 0) == 0) printf("  %s (%.1f,%.1f) h%.0f v%.1f bed%.0f", k.name.c_str(), k.x, k.z, k.h / DEG, k.v, k.bed); printf("\n"); }
        usleep((useconds_t)(1e6 / 60.0 / speedup));
    }
    printf("done: %d dumps\n", dumps);
    return 0;
}
