// Fleet Board: the game glue, for Dirt Town 0.2.0 build 5c25db8fe242 and the Dirt Town Mod Loader (API 3 or newer).
//
// Each simulation step (ML_TICK, the game's main thread) it reads every machine from the site, hands the board a
// Snapshot, and writes the Controls the board returns into those machines' control inputs. The web server runs on its
// own thread (web.cpp). Nothing of AutoDump is used or touched: this reads the game's own memory, as Steady Loader does.
//
// What is measured (Kyle's game, December 2026) and what is not:
//   measured: the machine list, seat, player, first figure, tick; the per-machine control inputs (drive +0, steer +4,
//             positive right, lift +8, tilt +C, brake +10, park +14); a machine's position (vtable slot 23); the
//             loader's frames (+0x1100 front, +0x1160 rear), bucket kg (+0x1280, float); the hauler's frames
//             (+0x1280 front, +0x12E0 rear, +0x11A0 body). A pose is 3 rows of float4 (the third row points forward)
//             with the position as 3 doubles 0x40 further on.
//   NOT measured: that inputs written into a machine nobody sits in drive it (the board's "Test" buttons check this
//             in a minute); which input tips a hauler's body ("hauler tip input", default +08 as the loader's lift);
//             where a hauler keeps its load ("hauler load", off by default).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "board.h"
#include "web.h"
#include "modloader.h"
#include <windows.h>
#include <shellapi.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>

using namespace fb;

namespace {
const char* MOD = "fleet_board";
const char* KNOWN_BUILD = "5c25db8fe242";
const MLApi* ml = nullptr;
Board* board = nullptr;
WebServer* web = nullptr;
bool known = false, started = false, failed = false;
std::string dir;                       // this DLL's folder, with a trailing backslash

// ---- 5c25db8fe242
constexpr uintptr_t SITE_MACHINES = 0x15770, SITE_CTL = 0x15978, SITE_SEAT = 0x15B5C, SITE_PLAYER = 0x15C14;
constexpr uintptr_t SITE_FIGURES = 0x156A0, SITE_TICK = 0x173A4;
constexpr int POS_SLOT = 23;
constexpr size_t CTL_STRIDE = 0xE4;
constexpr uintptr_t CTL_DRIVE = 0x0, CTL_STEER = 0x4, CTL_BRAKE = 0x10, CTL_PARK = 0x14;
constexpr uintptr_t LOADER_FRONT = 0x1100, LOADER_REAR = 0x1160, LOADER_KG = 0x1280;
constexpr uintptr_t HAULER_FRONT = 0x1280, HAULER_REAR = 0x12E0, HAULER_BODY = 0x11A0;

// settings (mod_configs\fleet_board.ini)
int tipOffset = 0x08; bool tipReversed = false; int haulerKgOffset = -1; bool driveMachines = true;
int port = 8787; bool lan = false;

// ---- reading the game's memory without falling over a bad pointer
uintptr_t imageLo = 0, imageHi = 0;
#ifdef _MSC_VER
bool ReadRaw(uintptr_t a, void* out, size_t n) {
    if (a < 0x10000) return false;
    __try { memcpy(out, (const void*)a, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool WriteRaw(uintptr_t a, const void* in, size_t n) {
    if (a < 0x10000) return false;
    __try { memcpy((void*)a, in, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool CallPos(uintptr_t m, double c[4]) {
    __try { (*(void* (***)(double*, uintptr_t))m)[POS_SLOT](c, m); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
#else
// MinGW (the test build): no __try, so check the memory first (small per-tick cache avoids VirtualQuery thrashing and stale unmaps)
struct MemRegion { uintptr_t lo = 0, hi = 0; bool w = false; };
MemRegion memCache[8];
int memCacheCount = 0;
void ClearMemCache() { memCacheCount = 0; }
bool Usable(uintptr_t a, size_t n, bool write) {
    if (a < 0x10000 || a + n < a) return false;
    for (int i = 0; i < memCacheCount; i++) {
        if (a >= memCache[i].lo && a + n <= memCache[i].hi && (!write || memCache[i].w)) return true;
    }
    MEMORY_BASIC_INFORMATION mb;
    if (!VirtualQuery((void*)a, &mb, sizeof mb) || mb.State != MEM_COMMIT || (mb.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
    uintptr_t b = (uintptr_t)mb.BaseAddress, e = b + mb.RegionSize;
    bool canW = mb.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_WRITECOPY);
    if (a + n > e || (write && !canW)) return false;
    int slot = memCacheCount < 8 ? memCacheCount++ : 0;
    memCache[slot] = {b, e, canW};
    return true;
}
bool ReadRaw(uintptr_t a, void* out, size_t n) { if (!Usable(a, n, false)) return false; memcpy(out, (const void*)a, n); return true; }
bool WriteRaw(uintptr_t a, const void* in, size_t n) { if (!Usable(a, n, true)) return false; memcpy((void*)a, in, n); return true; }
bool CallPos(uintptr_t m, double c[4]) {
    uintptr_t vt = 0, fn = 0;
    if (!ReadRaw(m, &vt, 8) || !ReadRaw(vt + 8 * POS_SLOT, &fn, 8) || (imageHi && (fn < imageLo || fn >= imageHi))) return false;
    ((void* (*)(double*, uintptr_t))fn)(c, m); return true;
}
#endif
template <class T> bool Rd(uintptr_t a, T& v) { return ReadRaw(a, &v, sizeof v); }
template <class T> T RdOr(uintptr_t a, T def) { T v; return Rd(a, v) ? v : def; }

struct Pose { float R[3][4]; double P[3]; };
bool ReadPose(uintptr_t m, uintptr_t off, Pose& p) {
    if (!ReadRaw(m + off, p.R, sizeof p.R) || !ReadRaw(m + off + 0x40, p.P, sizeof p.P)) return false;
    for (int i = 0; i < 3; i++) { if (!std::isfinite(p.P[i])) return false; for (int j = 0; j < 3; j++) if (!std::isfinite(p.R[i][j])) return false; }
    double f = std::sqrt(p.R[2][0] * p.R[2][0] + p.R[2][1] * p.R[2][1] + p.R[2][2] * p.R[2][2]);
    return f > 0.9 && f < 1.1;   // a rotation: its rows have length 1
}
double Yaw(const Pose& p) { return std::atan2((double)p.R[2][0], (double)p.R[2][2]); }   // plan view heading (geom.h)
double TurnBetween(const Pose& a, const Pose& b) {   // the angle of the turn from one frame to the other, degrees
    double tr = 0; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) tr += (double)a.R[i][j] * b.R[i][j];
    return std::acos(Cl((tr - 1) / 2, -1, 1)) / DEG;
}

std::string Name(uintptr_t m) {
    struct Str { const char* p; uint64_t n; } s{};
    char buf[96];
    if (!Rd(m + 8, s) || !s.p || s.n == 0 || s.n >= sizeof buf || !ReadRaw((uintptr_t)s.p, buf, (size_t)s.n)) return "";
    return std::string(buf, (size_t)s.n);
}
bool StartsWith(const std::string& s, const char* p) { return s.compare(0, strlen(p), p) == 0; }

// ---- the log: the board may log from the web thread too
std::mutex logMu;
void LogLine(const char* s) { std::lock_guard<std::mutex> l(logMu); if (ml) ml->Log(MOD, "%s", s); }

std::string Setting(const char* name, const char* def) {
    char buf[128] = {};
    if (!ml || !ml->Setting(MOD, name, buf, sizeof buf)) return def;
    std::string s = buf; while (!s.empty() && (s.back() == ' ' || s.back() == '\r')) s.pop_back();
    while (!s.empty() && s[0] == ' ') s.erase(0, 1);
    return s.empty() ? def : s;
}
bool Yes(const std::string& s) { return s == "true" || s == "yes" || s == "on" || s == "1"; }
int Offset(const std::string& s, int def) {   // "+08", "0x08", "8" -> 8; "none", "off" -> -1
    if (s == "none" || s == "off" || s == "") return -1;
    const char* p = s.c_str(); if (*p == '+') p++;
    char* e = nullptr; long v = strtol(p, &e, 16);
    return (e && e != p && v >= 0 && v + 4 <= (long)CTL_STRIDE + 0x2000) ? (int)v : def;
}

void ReadSettings() {
    port = atoi(Setting("port", "8787").c_str()); if (port <= 0 || port > 65535) port = 8787;
    lan = Yes(Setting("allow other devices", "false"));
    driveMachines = Yes(Setting("drive machines", "true"));
    tipOffset = Offset(Setting("hauler tip input", "+08"), 0x08);
    if (tipOffset >= (int)CTL_STRIDE) tipOffset = -1;
    tipReversed = Yes(Setting("hauler tip reversed", "false"));
    haulerKgOffset = Offset(Setting("hauler load", "none"), -1);
}

std::string Url() { char b[64]; snprintf(b, sizeof b, "http://127.0.0.1:%d/", port); return b; }

void Start() {
    started = true;
    ReadSettings();
    board = new Board();
    board->SetLog(&LogLine);
    WebConfig wc; wc.port = port; wc.lan = lan; wc.log = &LogLine;
    std::string page = dir + "web\\index.html";
    if (GetFileAttributesA(page.c_str()) != INVALID_FILE_ATTRIBUTES) wc.pageFile = page;
    wc.planFile = dir + "plan.json";
    web = new WebServer();
    if (!web->Start(board, wc)) { failed = true; if (ml) ml->Toast("Fleet Board: its port is taken (see mods\\modloader.log)"); return; }
    if (ml) {
        char key[32] = {}; ml->KeyName(MOD, "open the board", key, sizeof key);
        std::string t = "Fleet Board: " + Url() + (key[0] ? std::string(" (") + key + " opens it)" : std::string());
        ml->Toast(t.c_str());
        char tip[16] = "none"; if (tipOffset >= 0) snprintf(tip, sizeof tip, "+%02X", tipOffset);
        ml->Log(MOD, "board at %s; hauler tip input %s%s, hauler load %s, drive machines %s", Url().c_str(), tip,
                tipReversed ? " (reversed)" : "", haulerKgOffset < 0 ? "not read" : "read", driveMachines ? "on" : "off (watch only)");
    }
}

// ---- one step
struct Seen { uintptr_t m; int idx; };
Snapshot reuseSnap;
std::unordered_map<std::string, Seen> reuseByName;
unsigned idleSkipTick = 0;

void OnTick(uintptr_t site) {
    if (!site || failed) return;
    if (!started) Start();
    if (failed || !board) return;
    if (ml->KeyPressed(MOD, "open the board")) {
        std::string url = Url();
        std::thread([url] { ShellExecuteA(nullptr, "open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL); }).detach();
    }
    if (ml->KeyPressed(MOD, "stop everything")) {
        Json c = Json::Obj(); c.Set("op", "stopall"); board->Command(c);
        ml->Toast("Fleet Board: everything stopped");
    }

    // Idle throttling: when no jobs/tests/recording are active and no browser has polled recently (e.g. guests or closed tab),
    // skip scanning game memory altogether. When watching the map with no active jobs, scan at 15 Hz instead of 60 Hz.
    bool active = board->HasActiveWork() || board->WatchingLab();
    if (!active) {
        if (!board->BrowserActive()) { idleSkipTick = 0; return; }
        if ((idleSkipTick++ & 3) != 0) return;
    } else {
        idleSkipTick = 0;
    }
#ifndef _MSC_VER
    ClearMemCache();
#endif

    reuseSnap.m.clear();
    reuseSnap.seated.clear();
    reuseSnap.host = true;
    int myPlayer = 0;
    if (ml->version >= 5 && ml->Session) { int p = 0; if (ml->Session(&p)) { myPlayer = p; reuseSnap.host = (p == 0); } }
    if (!known) { board->Tick(reuseSnap); return; }   // a game build this glue does not know: the page still works, empty

    uintptr_t b = 0, e = 0, cb = 0, ce = 0;
    if (!Rd(site + SITE_MACHINES, b) || !Rd(site + SITE_MACHINES + 8, e) || e < b || (e - b) / 8 > 5000) return;
    Rd(site + SITE_CTL, cb); Rd(site + SITE_CTL + 8, ce);
    size_t n = (size_t)(e - b) / 8, nctl = (ce > cb) ? (size_t)(ce - cb) / CTL_STRIDE : 0;
    int seat = RdOr<int>(site + SITE_SEAT, -1);
    int64_t figures = RdOr<int64_t>(site + SITE_FIGURES, (int64_t)n);
    if (figures < 0 || figures > (int64_t)n) figures = (int64_t)n;
    reuseSnap.t = RdOr<int>(site + SITE_TICK, 0) / 60.0;

    reuseByName.clear();
    bool watchingLab = board->WatchingLab();
    for (size_t i = 0; i < (size_t)figures; i++) {
        uintptr_t m = 0; if (!Rd(b + 8 * i, m) || !m) continue;
        std::string nm = Name(m); if (nm.empty()) continue;
        if ((int)i == seat) reuseSnap.seated = nm;
        if (IsPart(nm)) continue;   // skip buckets/pipes/blades before calling virtual CallPos or reading ctl
        Obs o; o.name = nm; o.kind = KindFromName(nm);
        bool posOk = false;
        if (StartsWith(nm, "large_loader")) {
            Pose f, r;
            if (ReadPose(m, LOADER_FRONT, f) && ReadPose(m, LOADER_REAR, r)) {
                o.p = {f.P[0], f.P[2]}; o.y = f.P[1]; posOk = true;
                o.headingKnown = true; o.h = Yaw(f); o.g = Wrap(Yaw(f) - Yaw(r));
                float kg; if (Rd(m + LOADER_KG, kg) && std::isfinite(kg) && kg >= 0 && kg < 1e5) { o.kgKnown = true; o.kg = kg; }
            }
        } else if (StartsWith(nm, "hauler")) {
            Pose f, r, bd;
            if (ReadPose(m, HAULER_FRONT, f) && ReadPose(m, HAULER_REAR, r)) {
                o.p = {f.P[0], f.P[2]}; o.y = f.P[1]; posOk = true;
                o.headingKnown = true; o.h = Yaw(f); o.g = Wrap(Yaw(f) - Yaw(r));
                if (ReadPose(m, HAULER_BODY, bd)) { o.bedKnown = true; o.bedDeg = TurnBetween(r, bd); }
                float kg; if (haulerKgOffset >= 0 && Rd(m + haulerKgOffset, kg) && std::isfinite(kg) && kg >= 0 && kg < 2e5) { o.kgKnown = true; o.kg = kg; }
                // the board drives it only where this game simulates it and its inputs are there
                bool sim = !(ml->version >= 5 && ml->Simulator) || ml->Simulator(site, m) == myPlayer;
                o.drivable = driveMachines && sim && i < nctl;
            }
        }
        if (!posOk) {
            alignas(32) double c[4] = {};
            if (!CallPos(m, c) || !std::isfinite(c[0]) || !std::isfinite(c[2])) continue;
            o.p = {c[0], c[2]}; o.y = c[1];
        }
        if (watchingLab && i < nctl && board->IsWatchingLab(nm)) { o.nctl = 16; ReadRaw(cb + CTL_STRIDE * i, o.ctl, sizeof o.ctl); }
        reuseByName.emplace(nm, Seen{m, (int)i});
        reuseSnap.m.push_back(std::move(o));
    }
    // the player on foot: the game's figure position is not reliable, the loader's is
    if (seat < 0 || seat >= figures) {
        double xyz[3];
        if (ml->PlayerPos(site, xyz)) { Obs o; o.name = "walker_you"; o.kind = Kind::Person; o.p = {xyz[0], xyz[2]}; o.y = xyz[1]; reuseSnap.m.push_back(std::move(o)); }
    }

    std::vector<Controls> out = board->Tick(reuseSnap);
    if (!reuseSnap.host || !driveMachines) return;
    for (const Controls& c : out) {
        auto it = reuseByName.find(c.name); if (it == reuseByName.end() || it->second.idx >= (int)nctl) continue;
        if (it->second.idx == seat) continue;   // never fight the player's own hands
        uintptr_t a = cb + CTL_STRIDE * (size_t)it->second.idx;
        float drive = (float)Cl(c.drive, -1, 1), steer = (float)Cl(c.steer, -1, 1), brake = (float)Cl(c.brake, 0, 1), park = (float)Cl(c.park, 0, 1);
        WriteRaw(a + CTL_DRIVE, &drive, 4); WriteRaw(a + CTL_STEER, &steer, 4);
        WriteRaw(a + CTL_BRAKE, &brake, 4); WriteRaw(a + CTL_PARK, &park, 4);
        if (tipOffset >= 0 && StartsWith(c.name, "hauler")) { float tip = (float)Cl(tipReversed ? -c.tip : c.tip, -1, 1); WriteRaw(a + tipOffset, &tip, 4); }
    }
}
}  // namespace

// ---- Steady Loader asks here what its loader should do, and says how it went (fleet_link.h)
extern "C" __declspec(dllexport) int FleetBoardLoaderOrder(const char* loader, FleetLoaderOrder* out) {
    return (board && loader && out) ? board->LoaderOrder(loader, out) : 0;
}
extern "C" __declspec(dllexport) void FleetBoardLoaderReport(const char* loader, const FleetLoaderReport* rep) {
    if (board && loader && rep) board->LoaderReport(loader, rep);
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD why, LPVOID) {
    if (why == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(self);
        char p[MAX_PATH] = {}; DWORD k = GetModuleFileNameA(self, p, MAX_PATH);
        dir.assign(p, k); size_t s = dir.find_last_of("\\/"); dir = s == std::string::npos ? std::string() : dir.substr(0, s + 1);
        ml = MLBind();
        if (!ml) return TRUE;   // no mod loader: do nothing
        if (ml->game) {
            auto dos = (IMAGE_DOS_HEADER*)ml->game; auto nt = (IMAGE_NT_HEADERS64*)(ml->game + dos->e_lfanew);
            imageLo = (uintptr_t)ml->game; imageHi = imageLo + nt->OptionalHeader.SizeOfImage;
        }
        known = ml->version >= 3 && ml->game_id && !strcmp(ml->game_id, KNOWN_BUILD);
        if (!known) ml->Log(MOD, "game build %s is not the one this version knows (%s): the board shows no machines",
                            ml->version >= 3 && ml->game_id ? ml->game_id : "?", KNOWN_BUILD);
        if (!ml->Subscribe(MOD, ML_TICK, (void*)&OnTick)) ml->Log(MOD, "could not get the tick event: is \"tick\" in mod.toml's events?");
    } else if (why == DLL_PROCESS_DETACH) {
        // The game is closing: the plan is saved about once a second already, and the server's thread goes with the
        // game. (Its thread cannot be joined here, under the loader lock, so this mod is not made for hot reload.)
    }
    return TRUE;
}
