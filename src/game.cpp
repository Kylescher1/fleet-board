// Fleet Board: the game glue, for Dirt Town 0.2.0 and the Dirt Town Mod Loader (API 3 or newer). The
// builds of the game it knows, and where each keeps things, are in builds.h.
//
// Each simulation step (ML_TICK, the game's main thread) it reads every machine from the site, hands the board a
// Snapshot, and writes the Controls the board returns into those machines' control inputs. The web server runs on its
// own thread (web.cpp). Nothing of AutoDump is used or touched: this reads the game's own memory, as Steady Loader does.
//
// What is known, and how (the numbers here are build 5c25db8fe242's; NEWBUILD.md has the others):
//   from the running game: the machine list, seat, player, first figure, tick; the per-machine control inputs (drive +0,
//             steer +4, positive right, lift +8, tilt +C, brake +10, park +14; a dozer's tracks are +30 left, +34 right);
//             a machine's position (vtable slot 23) and the frames in SPECS below. A pose is 3 rows of float4 (the third
//             row points forward) with the position as 3 doubles 0x40 further on.
//   from its code: a machine nobody sits in has its engine off, and the game drops the drive, lift and tilt inputs of a
//             machine whose engine is not running (exe+0x457F30). What starts an empty machine is a flag a machine at
//             site+0x15E60, which the game sets for the ones it drives itself. Every step resets it (inside
//             exe+0xEE84C0, just after ML_TICK), then reads it. So the flags are set right after that call: see AfterReset.
//   NOT seen yet: where a hauler keeps its load ("hauler load", off by default).
//   A mod's machines (hauler_l60d, a maz, the D11) are shown on the map but not driven: their insides are not known.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "board.h"
#include "builds.h"
#include "mod_load.h"
#include "web.h"
#include "modloader.h"
#include "rolllog.h"
#include <windows.h>
#include <shellapi.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <mutex>
#include <set>
#include <string>
#include <thread>

using namespace fb;

namespace {
const char* MOD = "fleet_board";
const MLApi* ml = nullptr;
Board* board = nullptr;
WebServer* web = nullptr;
Survey* survey = nullptr;               // the ground for the map, read on its own thread (survey.cpp)
bool known = false, started = false, failed = false;
std::string dir;                       // this DLL's folder, with a trailing backslash

// ---- the same in every build known (what moves is in builds.h)
constexpr size_t CTL_STRIDE = 0xE4;
constexpr uintptr_t CTL_DRIVE = 0x0, CTL_STEER = 0x4, CTL_BRAKE = 0x10, CTL_PARK = 0x14;
constexpr uintptr_t CTL_LEFT = 0x30, CTL_RIGHT = 0x34;       // a tracked machine's two levers

// the game's own machines the board can drive. at: its frames (builds.h), front: the one whose place and
// heading the board goes by; rear: the other half of an articulated machine (0: one frame). ahead: how far in front of that frame's origin the place given to
// the board is (a truck's front axle). The lengths are from the game's machine files.
struct Spec { const char* name; Frames Build::*at; Obs::Steer steer; double lf, lr, maxDeg, len, ahead; };
const Spec SPECS[] = {
    {"large_loader", &Build::largeLoader,  Obs::Steer::Hinge, 1.76, 1.76, 40, 9.0, 0},
    {"hauler",       &Build::hauler,       Obs::Steer::Hinge, 1.90, 3.00, 45, 10.5, 0},
    {"compactor",    &Build::compactor,    Obs::Steer::Hinge, 1.51, 1.48, 36, 6.0, 0},    // the drum leads; the cab is on the rear half
    {"truck",        &Build::truck,        Obs::Steer::Wheels, 3.327, 0, 35, 6.0, 1.9235},
    {"hooklift",     &Build::hooklift,     Obs::Steer::Wheels, 5.085, 0, 35, 8.5, 2.6375},    // to the middle of the rear pair
    {"dozer",        &Build::dozer,        Obs::Steer::Tracks, 0, 0, 0, 5.5, 0},
};

// settings (mod_configs\fleet_board.ini)
int tipOffset = 0x08; bool tipReversed = false; int bladeOffset = 0x08; bool bladeReversed = false; int haulerKgOffset = -1; bool driveMachines = true;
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
    __try {   // (only ever a function of the game itself)
        uintptr_t fn = (*(uintptr_t**)m)[build->posSlot]; if (imageHi && (fn < imageLo || fn >= imageHi)) return false;
        // into a buffer of its own, far bigger than a place: a wrong slot (a new build) must not write over this stack
        alignas(32) double t[16] = {}; ((void* (*)(double*, uintptr_t))fn)(t, m); memcpy(c, t, 4 * sizeof(double)); return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
#else
// MinGW (the test build): no __try, so check the memory first (per-tick 8-slot cache avoids VirtualQuery thrashing and stale unmaps)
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
    if (!ReadRaw(m, &vt, 8) || !ReadRaw(vt + 8 * build->posSlot, &fn, 8) || (imageHi && (fn < imageLo || fn >= imageHi))) return false;
    alignas(32) double t[16] = {}; ((void* (*)(double*, uintptr_t))fn)(t, m); memcpy(c, t, 4 * sizeof(double)); return true;
}
#endif
template <class T> bool Rd(uintptr_t a, T& v) { return ReadRaw(a, &v, sizeof v); }
template <class T> T RdOr(uintptr_t a, T def) { T v; return Rd(a, v) ? v : def; }
bool ListAt2(uintptr_t a, uint64_t stride, uintptr_t& b, uintptr_t& e) { uint64_t v[2]; if (!Rd(a, v)) return false; ListEnds(v, stride); b = (uintptr_t)v[0]; e = (uintptr_t)v[1]; return true; }   // a list's first item and end (builds.h)

struct Pose { float R[3][4]; double P[3]; };
bool ReadPose(uintptr_t m, uintptr_t off, Pose& p) {
    if (!ReadRaw(m + off, p.R, sizeof p.R) || !ReadRaw(m + off + 0x40, p.P, sizeof p.P)) return false;
    for (int i = 0; i < 3; i++) { if (!std::isfinite(p.P[i])) return false; for (int j = 0; j < 3; j++) if (!std::isfinite(p.R[i][j])) return false; }
    double f = std::sqrt(p.R[2][0] * p.R[2][0] + p.R[2][1] * p.R[2][1] + p.R[2][2] * p.R[2][2]);
    return f > 0.9 && f < 1.1;   // a rotation: its rows have length 1
}
double Yaw(const Pose& p) { return std::atan2((double)p.R[2][0], (double)p.R[2][2]); }   // plan view heading (geom.h)
// How far a hauler's bed is up. The frame at haulerBody is its TAILGATE, which hangs straight down whatever the bed does (seen in the
// game: bed up 41 degrees, that frame turned by 0.9). But the gate's hinge sits on the bed: where it stands round the bed's pivot
// is the angle. From hauler.toml: pivot 0.55 up and 2.075 back in the rear frame, the hinge 0.745 up and 0.421 forward of it.
bool BedAngle(const Pose& r, const Pose& gate, double& deg) {
    double d[3] = {gate.P[0] - r.P[0], gate.P[1] - r.P[1], gate.P[2] - r.P[2]}, y = -0.55, z = 2.075;
    for (int j = 0; j < 3; j++) { y += r.R[1][j] * d[j]; z += r.R[2][j] * d[j]; }
    if (std::fabs(std::hypot(y, z) - 0.8557) > 0.08) return false;       // not where the hinge can be: the angle is not known then
    deg = (std::atan2(y, z) - std::atan2(0.745, 0.421)) / DEG; return deg > -15 && deg < 75;
}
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
// the game's own machine of that kind ("hauler", "hauler_2"), not a mod's ("hauler_l60d"): the offsets above are the game's own
bool IsStock(const std::string& s, const char* kind) {
    if (!StartsWith(s, kind)) return false;
    size_t i = strlen(kind); if (i == s.size()) return true;
    if (s[i] != '_' || i + 1 == s.size()) return false;
    for (i++; i < s.size(); i++) if (s[i] < '0' || s[i] > '9') return false;
    return true;
}
const Spec* SpecOf(const std::string& n) { for (const Spec& s : SPECS) if (IsStock(n, s.name)) return &s; return nullptr; }
#include "mod_truck.inl"
#include "mod_digger.inl"
#include "mod_loader.inl"
std::map<uintptr_t, ModTruck> modTrucks;   // by machine
void ForgetModKg(uintptr_t m);
uintptr_t exeBase = 0;
ModTruck* ModTruckAt(uintptr_t m, const std::string& nm) {
    if (!exeBase) exeBase = (uintptr_t)GetModuleHandleA(nullptr);
    uintptr_t vt = 0, spec = 0; if (!build->dataVtable() || !Rd(m, vt) || vt != exeBase + build->dataVtable() || !Rd(m + MOD_SPEC, spec) || !spec) return nullptr;
    ModTruck& t = modTrucks[m]; if (t.spec == spec) return &t;
    t = ReadModTruck(m, spec); ForgetModKg(m);   // (another machine where one was: what was learnt of its load is not this one's)
    if (t.ok) if (ModBed bed = FindModBed(nm); bed.ok) t.size = Cl(bed.volume / STOCK_BED, 0.3, 6);
    if (t.ok) ml->Log(MOD, "%s: a mod's dump truck, %s; %.1f + %.1f m, last axle %.1f m back, body up to %.0f deg; inputs drive %d steer %d tip %d brake %d park %d", nm.c_str(),
        t.steer == MT_HINGE ? "bends in the middle" : t.steer == MT_WHEELS ? "steers its front wheels" : "on tracks", t.lf, t.lr, t.axleBack, t.bedMax, t.cDrive, t.cSteer, t.cTip, t.cBrake, t.cPark);
    return &t;
}
// what a mod's truck carries, kg, or -1: the game's own figure for its body (mod_load.h), believed once it has been seen to change
struct ModKg { LoadGate gate; std::string said; bool first = false, believed = false; };
std::map<uintptr_t, ModKg> modKgs;   // by machine
bool modKgOn = true;
void ForgetModKg(uintptr_t m) { modKgs.erase(m); }
double ModLoadKg(uintptr_t m, const ModTruck& t, const std::string& nm) {
    const Build::ModLoad at = build->modLoad(); ModKg& k = modKgs[m]; const char* why = nullptr;
    uint8_t has = 0; int num = -1; float kg = NAN;
    if (!modKgOn) why = "\"mod truck load\" is off in the mod's settings";
    else if (!at.kg) why = "where the game keeps it is not known in this build of the game";
    else if (k.gate.bad) return -1;
    else if (!Rd(t.spec + at.has, has) || !has) why = "its file has no [[container]]";
    else if (!Rd(m + at.number, num) || num < 0 || num > 4096) why = "the game has given its body no container";
    else if (!Rd(m + at.kg, kg)) why = "it could not be read";
    if (why) { if (k.said != why) { k.said = why; ml->Log(MOD, "%s: body load not read: %s. It tips by time", nm.c_str(), why); } return -1; }
    k.said.clear();
    if (!k.gate.See(kg)) {
        if (k.gate.bad) ml->Log(MOD, "%s: body load not read: what the game holds for it (container %d) is no weight (%g). It tips by time", nm.c_str(), num, (double)kg);
        else if (!k.first) { k.first = true; ml->Log(MOD, "%s: body load read as %.0f kg via the game's own figure for its body (container %d): not believed until it is seen to change (it tips by time till then)", nm.c_str(), (double)kg, num); }
        return -1;
    }
    if (!k.believed) { k.believed = true; ml->Log(MOD, "%s: body load read as %.0f kg via the game's own figure for its body (container %d): it changes (%.0f to %.0f kg seen), so the board weighs this truck from now on", nm.c_str(), (double)kg, num, k.gate.lo, k.gate.hi); }
    return std::max(0.0f, kg);
}
// the horn of a mod's machine (mods' class of machines, mod_truck.inl): its control named so in its file, k in the row's inputs
// (MOD_INPUTS + 4 k). The player's hand on it shows there as on any other control. -1: it has none (or not of that class)
struct Horn { uintptr_t spec = 0; int k = -1; bool heard = false; };
std::map<uintptr_t, Horn> horns;   // by machine
int HornInput(uintptr_t m, const std::string& nm) {
    if (!exeBase) exeBase = (uintptr_t)GetModuleHandleA(nullptr);
    uintptr_t vt = 0, spec = 0; if (!build->dataVtable() || !Rd(m, vt) || vt != exeBase + build->dataVtable() || !Rd(m + MOD_SPEC, spec) || !spec) return -1;
    Horn& h = horns[m]; if (h.spec == spec) return h.k;
    h = Horn{}; h.spec = spec; uintptr_t con = 0; int nc = ListAt(spec + MOD_CTL, MOD_CTL_EACH, con, 64);
    for (int k = 0; k < nc && MOD_INPUTS / 4 + k < 57; k++) if (TextAt(con + MOD_CTL_EACH * k).find("horn") != std::string::npos) { h.k = k; break; }
    if (h.k >= 0) ml->Log(MOD, "%s: its horn is its input %d: honk from its seat to send off the truck you loaded", nm.c_str(), h.k);
    else ml->Log(MOD, "%s: no control named horn found (%d controls): the honk key sends off the truck you loaded", nm.c_str(), nc);
    return h.k;
}
bool hornWas = false;   // the seat's horn down at the last tick

std::map<uintptr_t, ModDigger> modDiggers;   // mods' machines that are excavators (mod_digger.inl): Steady Loader works them for a job
// mods' wheel loaders (mod_loader.inl): Steady Loader works them for a job, the board drives them to it as it drives a mod's truck
std::map<uintptr_t, ModLoader> modLoaders; std::map<uintptr_t, ModTruck> loaderDrive; std::map<uintptr_t, std::pair<uintptr_t, double>> scoopOf;   // scoopOf: the bucket on it, and how much that holds against the game's own loader's
ModLoader* ModLoaderAt(uintptr_t m, const std::string& nm) {
    if (!exeBase) exeBase = (uintptr_t)GetModuleHandleA(nullptr);
    if (!build->dataVtable()) return nullptr;
    ModLoader* l = ModLoaderIn(modLoaders, m, nm, exeBase + build->dataVtable()); if (!l || (!l->ok && l->why.empty())) return nullptr;
    ModTruck& t = loaderDrive[m]; if (l->ok && t.spec != l->spec) {
        t = ModTruck(); t.spec = l->spec; t.ok = true; t.front = l->front; t.rear = l->rear; t.steer = MT_HINGE; t.lf = l->axleF - l->hinge; t.lr = l->hinge - l->axleR; t.maxSteer = l->steer; t.ahead = l->axleF; t.len = 2.6 * (t.lf + t.lr);
        t.held = l->held; t.cDrive = l->cDrive; t.cSteer = l->cSteer; t.cBrake = l->cBrake; t.cPark = l->cPark; ml->Log(MOD, "%s: a mod's wheel loader, hinge %.1f and %.1f m from its axles", nm.c_str(), t.lf, t.lr); }
    return l;
}
bool DiggerAt(uintptr_t m) {
    if (!exeBase) exeBase = (uintptr_t)GetModuleHandleA(nullptr);
    uintptr_t vt = 0, spec = 0; if (!build->dataVtable() || !Rd(m, vt) || vt != exeBase + build->dataVtable() || !Rd(m + MOD_SPEC, spec) || !spec) return false;
    ModDigger& d = modDiggers[m]; if (d.spec != spec) d = ReadModDigger(m, spec);
    return d.ok;
}
std::string WhyNot(const std::string& n) {   // a machine with no Spec
    auto has = [&](const char* s) { return n.find(s) != std::string::npos; };
    if (has("_tipper") || IsStock(n, "flatrack")) return "it is a body the hooklift carries, with no engine of its own";
    if (has("claw") || has("bucket")) return "it is a tool that hangs on another machine";
    if (has("station")) return "it stands where it was put and has nothing to steer";
    if (has("crusher") || has("screener") || has("feeder") || has("trailer")) return "it is plant you tow or place, not something to drive to a point";
    if (has("dirtbike") || has("snowmobile")) return "it needs a rider to keep it up";
    if (IsStock(n, "excavator")) return "the board does not drive it, and Steady Loader cannot read its arm, so it cannot be a job's loader either";
    if (IsStock(n, "medium_loader") || IsStock(n, "bandvagn")) return "its place and steering in the game are not mapped yet";
    return "it is not one of the game's own machines, so the board does not know its steering";
}
bool FigurePos(uintptr_t m, double c[3]) {
    if (!ReadRaw(m + build->figurePos, c, 24)) return false;
    for (int i = 0; i < 3; i++) if (!std::isfinite(c[i]) || std::fabs(c[i]) > 1e5) return false;
    return c[0] != 0 || c[2] != 0;
}

// ---- the log: the board may log from the web thread too
std::mutex logMu;
static fb::RollLog rollLog;   // fleet_board.log beside the DLL: the last two hours, to look back at (rolllog.h)
static void TraceLine(const char* s) { rollLog.Line(s); }   // (only into that file: where each machine is, each route asked for, each command)
void LogLine(const char* s) { { std::lock_guard<std::mutex> l(logMu); if (ml) ml->Log(MOD, "%s", s); } rollLog.Line(s); }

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
    if (tipOffset + 4 > (int)CTL_STRIDE) tipOffset = -1;
    tipReversed = Yes(Setting("hauler tip reversed", "false"));
    bladeOffset = Offset(Setting("dozer blade input", "+08"), 0x08);   // not seen in the game yet: the lift lever every machine has
    if (bladeOffset >= (int)CTL_STRIDE || bladeOffset == (int)CTL_LEFT || bladeOffset == (int)CTL_RIGHT) bladeOffset = -1;
    bladeReversed = Yes(Setting("dozer blade reversed", "false"));
    haulerKgOffset = Offset(Setting("hauler load", "none"), -1);
    modKgOn = Yes(Setting("mod truck load", "true"));
}

std::string Url() { char b[64]; snprintf(b, sizeof b, "http://127.0.0.1:%d/", port); return b; }

void Start() {
    started = true;
    ReadSettings();
    board = new Board();
    rollLog.Open(dir + "fleet_board.log"); rollLog.Line("---- Fleet Board started ----");
    board->SetLog(&LogLine); board->SetTrace(&TraceLine);
    WebConfig wc; wc.port = port; wc.lan = lan; wc.log = &LogLine;
    std::string page = dir + "web\\index.html";
    if (GetFileAttributesA(page.c_str()) != INVALID_FILE_ATTRIBUTES) wc.pageFile = page;
    wc.planFile = dir + "plan.json";
    wc.teamFile = dir + "team.json";   // who may do what, as the host set it on the page
    if (known) { survey = new Survey(); survey->Start(nullptr, &LogLine); wc.survey = survey; }
    web = new WebServer();
    wc.wait = true;
    if (!web->Start(board, wc)) { failed = true; if (ml) ml->Toast("Fleet Board: its port is taken (see mods\\modloader.log)"); return; }
    if (ml) {
        char key[32] = {}; ml->KeyName(MOD, "open the board", key, sizeof key);
        std::string t = "Fleet Board: " + Url() + (key[0] ? std::string(" (") + key + " opens it)" : std::string());
        ml->Toast(t.c_str());
        char tip[16] = "none"; if (tipOffset >= 0) snprintf(tip, sizeof tip, "+%02X", tipOffset);
        ml->Log(MOD, "board at %s; hauler tip input %s%s, hauler load setting %s, drive machines %s", Url().c_str(), tip,
                tipReversed ? " (reversed)" : "", haulerKgOffset < 0 ? "not read" : "read", driveMachines ? "on" : "off (watch only)");
        char bl[16] = "none"; if (bladeOffset >= 0) snprintf(bl, sizeof bl, "+%02X", bladeOffset);
        ml->Log(MOD, "dozer blade input %s%s (not seen in the game yet: check it in the controls lab before regrading)", bl, bladeReversed ? " (reversed)" : "");
    }
}

// ---- the engines of the machines the board drives
// The game resets the flags at build->run in every step and reads them a moment later, so they are set in between, with the
// step's own call of that function sent through here. This is all the board writes besides the control inputs. It needs no
// undoing: a machine left out of `run` has its flag back at 0 the next step, and its engine stops.
typedef void (*StepPart)(uintptr_t);
StepPart origReset = nullptr; bool canStart = false;
std::vector<int> run; uintptr_t runSite = 0;   // filled by OnTick, which the game calls inside origReset
void AfterReset(uintptr_t site) {
    run.clear();
    origReset(site);
    if (run.empty() || site != runSite) return;
    uintptr_t b = 0, e = 0;
    if (!ListAt2(site + build->run, 1, b, e) || e < b || e - b > 5000) { run.clear(); return; }
    const uint8_t one = 1;
    for (int i : run) if (i >= 0 && (uintptr_t)i < e - b) WriteRaw(b + i, &one, 1);
    run.clear();
}
// what is kept about each machine the board drives: when it was last asked to do something, and whether it answered
struct Drive { double lastWork = -1e9, askT = -1, x = 0, z = 0; bool said = false, ok = false; V2 last; double lastT = -1, turnT = -1, turnAt = 0, turnAsk = 0; bool turnOk = false; bool parkBrake = false; double restT = -1; bool resting = false, sleptSaid = false; };
std::map<std::string, Drive> drives;
constexpr double IDLE_OFF = 30;   // s: an engine is kept running this long after the last thing it was asked
// A machine the board holds still is let go of once it has stood braked this long: its brakes set once, then nothing written
// and its engine let stop, so the game can put it to sleep. Live 18 Dec: held braked, 5 haulers and the loader stayed awake
// 100% at about 1 ms a step each (step 17.6 ms, 41 fps); let go of, they slept and the step took 9.8 ms (58 fps).
// It is driven again the moment the board asks it for anything (its engine takes a second or so to start).
constexpr double REST_AFTER = 4;
uint8_t FlagAt(uintptr_t vec, int i) { uintptr_t b = 0, e = 0; return ListAt2(vec, 1, b, e) && e > b && (uintptr_t)i < e - b ? RdOr<uint8_t>(b + i, 0xFF) : 0xFF; }
std::string Row(const float* r) {
    char t[160]; snprintf(t, sizeof t, "drive %.2f steer %.2f lift %.2f tilt %.2f brake %.2f park %.2f tracks %.2f %.2f range %.2f speed %.2f",
                          r[0], r[1], r[2], r[3], r[4], r[5], r[12], r[13], r[14], r[15]);
    return t;
}

// ---- one step
struct Seen { uintptr_t m; int idx; const Spec* spec; V2 p; float row[16]; ModTruck* mod = nullptr; double h = 0, g = 0, v = 0; };
// the other players' figures. Those nobody uses stand somewhere too: one counts as a person once it has moved.
// A player who gets into a machine leaves their figure standing where they got in (it is still in the list, at its last
// place): while that player drives, it is not a person, unless it moves (sx, sz: where it stood when they got in).
struct Figure { double x = 0, z = 0; bool moved = false, seated = false; double sx = 0, sz = 0; };
std::map<uintptr_t, Figure> figuresSeen;
uintptr_t lastSite = 0; double lastSiteTime = 0;
bool ownTick = false;   // the step comes from the board's own hooks, not from the loader's event
bool saidLost = false, saidOwners = false; uint32_t navSeen = 0, roadLinesTick = 0;
void OnTick(uintptr_t site) {
    if (!site || failed) return;
    if (!started) Start();
    if (failed || !board) return;
    // (perf) the whole of this tick, reading the site and writing the inputs with it: into the board's "cost:" line each minute
    struct Timed { std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now(); ~Timed() { if (board) board->PerfGlue(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count()); } } timed;
    if (survey && ++roadLinesTick % 120 == 1) survey->SetRoadLines(board->RoadLines());   // the drawn roads, for the fine ground along them
    if (ml->KeyPressed(MOD, "open the board")) {
        std::string url = Url();
        std::thread([url] {
#ifdef _WIN32
            HMODULE ole = LoadLibraryA("ole32.dll");
            using CoInitExFn = HRESULT(WINAPI*)(LPVOID, DWORD);
            using CoUninitFn = void(WINAPI*)();
            CoInitExFn coInit = ole ? (CoInitExFn)(void*)GetProcAddress(ole, "CoInitializeEx") : nullptr;
            CoUninitFn coUninit = ole ? (CoUninitFn)(void*)GetProcAddress(ole, "CoUninitialize") : nullptr;
            bool comOk = coInit && SUCCEEDED(coInit(nullptr, 0x2 | 0x4));   // COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE
#endif
            ShellExecuteA(nullptr, "open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#ifdef _WIN32
            if (comOk && coUninit) coUninit();
            if (ole) FreeLibrary(ole);
#endif
        }).detach();
    }
    if (ml->KeyPressed(MOD, "stop everything")) {
        Json c = Json::Obj(); c.Set("op", "stopall"); board->Command(c);
        ml->Toast("Fleet Board: everything stopped");
    }

#ifndef _MSC_VER
    ClearMemCache();
#endif
    Snapshot snap;
    int myPlayer = 0; bool session = false;   // session: playing with others
    if (ml->version >= 5 && ml->Session) { int p = 0; if (ml->Session(&p)) { session = true; myPlayer = p; snap.host = (p == 0); } }
    if (!known) { board->Tick(snap); return; }   // a game build this glue does not know: the page still works, empty

    uintptr_t b = 0, e = 0, cb = 0, ce = 0;
    if (!ListAt2(site + build->machines, 8, b, e) || e < b || (e - b) / 8 > 5000) return;
    ListAt2(site + build->ctl, CTL_STRIDE, cb, ce);
    size_t n = (size_t)(e - b) / 8, nctl = (ce > cb) ? (size_t)(ce - cb) / CTL_STRIDE : 0;
    int seat = RdOr<int>(site + build->seat, -1);
    // build->figures is the list's first figure on foot (one for each player). Machines delivered later stand AFTER the
    // figures, so the whole list is read and the figures are picked out by name.
    const int64_t figs = RdOr<int64_t>(site + build->figures, -1);
    int64_t me = figs;
    if (me >= 0) me += RdOr<int>(site + build->player, 0);
    bool onFoot = seat < 0 || seat == me, placed = false;
    int tick = 0;
    if (!Rd(site + build->tick, tick)) return;
    snap.t = tick / 60.0;
    snap.reset = lastSite && (site != lastSite || snap.t < lastSiteTime - 0.5);
    if (site != lastSite || snap.reset) {
        lastSite = site; figuresSeen.clear(); drives.clear(); modTrucks.clear(); modKgs.clear(); modDiggers.clear(); modLoaders.clear(); loaderDrive.clear(); scoopOf.clear();
        saidLost = saidOwners = false; navSeen = 0;
        if (survey) survey->SetSite(site);
    }
    lastSiteTime = snap.t;
    // Guests need navigation only while a dashboard is open. Tick discards old routes on reset.
    if (!snap.reset && survey && (snap.host || survey->Wanted())) {
        NavData nd; if (survey->TakeNav(&navSeen, &nd)) board->SetNav(std::move(nd));
    }

    // playing with others: whose game runs each machine. From the game's own list: a loader that does not know this build
    // cannot say (it answers -2 for every machine). Not exactly one entry a machine: not what we think it is, so no answer
    uintptr_t ob = 0, oe = 0; const uint32_t OW = build->player + OWNERS_AFTER_PLAYER;
    const bool ownersOk = ListAt2(site + OW, 4, ob, oe) && oe > ob && (oe - ob) == n * 4;
    // A loader that does not know this build (2.4.0 on 8bc760ee0dcf) says "no session" in one and answers -2 for every machine:
    // then the game's own numbers say. This game's player number not 0 (a guest), or another player's game running anything
    // (each guest's game runs at least their own figure): playing with others. In single player both are all 0.
    const bool loaderSays = session;
    if (!session && ownersOk) {
        int p = RdOr<int>(site + build->player, 0); bool other = p > 0 && p < 256;
        for (size_t i = 0; i < n && !other; i++) { int o = RdOr<int>(ob + 4 * i, 0); other = o > 0 && o < 256; }
        if (other) { session = true; myPlayer = p > 0 && p < 256 ? p : 0; snap.host = myPlayer == 0; }
    }
    const bool simOk = loaderSays && ml->version >= 5 && ml->Simulator;   // the loader's per-machine answer, only where it knows the build
    bool owners = session && ownersOk;
    auto ownerOf = [&](size_t i, uintptr_t m) {   // -1: not known
        int o = owners ? RdOr<int>(ob + 4 * i, -1) : -1, l = simOk ? ml->Simulator(site, m) : -1;
        if (o > 255) o = -1;
        return o < 0 ? (l < 0 ? -1 : l) : l >= 0 && l != o ? -1 : o;   // both known: they must agree
    };
    if (session && !saidOwners) { saidOwners = true; ml->Log(MOD, myPlayer ? "multiplayer: you are a guest (player %d): the board only watches, the host's board drives" : owners ? (loaderSays ? "multiplayer: you are the host (player %d): the board drives every machine no other player is using" : "multiplayer: you are the host (player %d), told by the game's own list of who runs each machine (the mod loader does not know this build): the board drives every machine no other player is using") : simOk ? "multiplayer: you are the host (player %d): the mod loader says whose machine is whose; the board drives those it says are yours" : "multiplayer: you are the host (player %d), but this build does not say whose machine is whose: the board drives none", myPlayer); }
    if (!session) saidOwners = false;

    // the other players who drive a machine now: its game is theirs (sdk: "its driver's, the host's when nobody drives it").
    // The host's game also runs every empty machine, so this tells only of guests, and only on the host's game, which drives
    std::set<int> driving;
    if (session && snap.host) for (size_t i = 0; i < n; i++) {
        uintptr_t m = 0; if (!Rd(b + 8 * i, m) || !m) continue;
        std::string nm = Name(m); if (nm.empty() || StartsWith(nm, "walker") || IsPart(nm)) continue;
        int who = ownerOf(i, m); if (who > 0 && who != myPlayer) driving.insert(who);
    }

    snap.m.reserve(n + 1);
    V2 seatAt; bool seatKnown = false, seatHorn = false;   // the machine you sit in: where, and its horn down now
    std::map<std::string, Seen> byName;
    for (size_t i = 0; i < n; i++) {
        uintptr_t m = 0; if (!Rd(b + 8 * i, m) || !m) continue;
        std::string nm = Name(m); if (nm.empty()) continue;
        if (StartsWith(nm, "walker")) {
            double c[3]; if (!FigurePos(m, c)) continue;
            Obs o; o.kind = Kind::Person; o.p = {c[0], c[2]}; o.y = c[1];
            if ((int64_t)i == me) { if (!onFoot) continue; o.name = "walker_you"; placed = true; }
            else {
                // a figure the game says is not on the site (a player who left, say) is nobody, wherever it was last
                if (session && simOk && ml->Simulator(site, m) == -2) { figuresSeen.erase(m); continue; }
                auto r = figuresSeen.emplace(m, Figure{c[0], c[2], false}); Figure& f = r.first->second;
                if (std::hypot(c[0] - f.x, c[2] - f.z) > 0.5) f.moved = true;
                // its player drives a machine: the figure only marks where they got in. Should it move all the same, it is somebody
                int64_t k = figs >= 0 ? (int64_t)i - figs : -1;
                if (k > 0 && k < 256 && driving.count((int)k)) {
                    if (!f.seated) { f.seated = true; f.sx = c[0]; f.sz = c[2]; }
                    if (std::hypot(c[0] - f.sx, c[2] - f.sz) < 0.5) continue;
                } else f.seated = false;
                int who = session ? ownerOf(i, m) : -1;   // the spare figures never move; but one that another player's game runs is a person, standing still or not
                if (!f.moved && !(session && who != myPlayer && who >= 0)) continue;
                o.name = nm;
            }
            snap.m.push_back(o); continue;
        }
        // a bucket on a mod loader's arm is a part of it, as the game's own loader's bucket is
        const uintptr_t armOf = modLoaders.empty() || !build->dataVtable() ? 0 : PinnedTo(m, exeBase + build->dataVtable());
        if (auto l = modLoaders.find(armOf); armOf && l != modLoaders.end() && l->second.ok) {
            auto& s = scoopOf[armOf]; if (s.first != m) { s = {m, 1}; ModFiles(nm, [&](const std::string& t) { ModBucket k = ParseModBucket(t); if (k.ok) s.second = Cl(SCOOP_KG * k.volume / STOCK_SCOOP, 0.2, 5); return k.ok; }); }
            continue;
        }
        Obs o; o.name = nm; o.kind = KindFromName(nm);
        if ((int)i == seat) snap.seated = nm;
        bool posOk = false;
        alignas(32) double at[4] = {};
        bool atOk = CallPos(m, at) && std::isfinite(at[0]) && std::isfinite(at[2]);
        const Spec* sp = SpecOf(nm); ModTruck* mt = sp ? nullptr : ModTruckAt(m, nm); ModLoader* wl = sp || (mt && mt->ok) ? nullptr : ModLoaderAt(m, nm);
        if (mt && mt->ok) {
            Pose f, r, bd; uintptr_t live = 0; auto at3 = [&](int k) { return live - m + MOD_BODY_EACH * (uintptr_t)k + 0x20; };
            if (Rd(m + MOD_BODIES, live) && live && ReadPose(m, at3(mt->front), f) && ReadPose(m, at3(mt->rear), r) && ReadPose(m, at3(mt->bed), bd)) {
                o.kind = Kind::Hauler; o.p = {f.P[0] + f.R[2][0] * mt->ahead, f.P[2] + f.R[2][2] * mt->ahead}; o.y = f.P[1]; posOk = true; o.headingKnown = true; o.h = Yaw(f); o.g = mt->steer == MT_HINGE ? Wrap(Yaw(f) - Yaw(r)) : 0;
                o.steer = mt->steer == MT_HINGE ? Obs::Steer::Hinge : mt->steer == MT_WHEELS ? Obs::Steer::Wheels : Obs::Steer::Tracks; o.bodySize = mt->size; o.geomKnown = true; o.lf = mt->lf; o.lr = mt->lr; o.maxSteer = mt->maxSteer; o.len = mt->len; o.axleBack = mt->axleBack; o.bedKnown = true; o.bedDeg = TurnBetween(r, bd); o.bedMax = mt->bedMax;
                if (double kg = ModLoadKg(m, *mt, nm); kg >= 0) { o.kgKnown = true; o.kg = kg; }
                int who = session ? ownerOf(i, m) : myPlayer;
                if (!driveMachines) o.whyNot = "\"drive machines\" is off in the mod's settings"; else if (!canStart) o.whyNot = "the board could not get at its engine in this game (see mods\\modloader.log)";
                else if (who != myPlayer) o.whyNot = who < 0 ? "in multiplayer, and it cannot be told whose game runs it" : snap.host ? "another player is using it" : "the host's game runs it";
                else if (i >= nctl) o.whyNot = "its control inputs were not found"; else o.drivable = true;
            } else o.whyNot = "its place in the game could not be read";
        } else if (wl) {   // a wheel loader
            o.kind = Kind::Loader; o.whyNot = o.digWhyNot = wl->why; Pose f, r; uintptr_t live = 0; auto at3 = [&](int k) { return live - m + MOD_BODY_EACH * (uintptr_t)k + 0x20; };
            if (wl->ok && Rd(m + MOD_BODIES, live) && live && ReadPose(m, at3(wl->front), f) && ReadPose(m, at3(wl->rear), r)) {
                mt = &loaderDrive[m]; o.p = {f.P[0] + f.R[2][0] * mt->ahead, f.P[2] + f.R[2][2] * mt->ahead}; o.y = f.P[1]; posOk = true; o.headingKnown = true; o.h = Yaw(f); o.g = Wrap(Yaw(f) - Yaw(r));
                o.steer = Obs::Steer::Hinge; o.geomKnown = true; o.lf = mt->lf; o.lr = mt->lr; o.maxSteer = mt->maxSteer; o.len = mt->len;
                if (auto s = scoopOf.find(m); s != scoopOf.end()) o.scoop = s->second.second;
                float kg = 0; if (Rd(m + ModLoaderKg(), kg) && std::isfinite(kg) && kg >= 0 && kg < 1e5) { o.kgKnown = true; o.kg = kg; }
                int who = session ? ownerOf(i, m) : myPlayer;
                if (!driveMachines) o.whyNot = "\"drive machines\" is off in the mod's settings"; else if (!canStart) o.whyNot = "the board could not get at its engine in this game (see mods\\modloader.log)";
                else if (who != myPlayer) o.whyNot = who < 0 ? "in multiplayer, and it cannot be told whose game runs it" : snap.host ? "another player is using it" : "the host's game runs it";
                else if (i >= nctl) o.whyNot = "its control inputs were not found"; else o.drivable = true;
            } else if (wl->ok) o.whyNot = "its place and heading could not be read";
        } else if (mt && DiggerAt(m)) {
            // its place and heading: the house's (the swing's centre, and the way the arm points), as Steady Loader reads it (digger_glue.inl ReadDigger)
            const ModDigger& dg = modDiggers[m]; Pose hs; uintptr_t live = 0; auto at3 = [&](int k) { return live - m + MOD_BODY_EACH * (uintptr_t)k + 0x20; };
            if (dg.house >= 0 && Rd(m + MOD_BODIES, live) && live && ReadPose(m, at3(dg.house), hs)) { o.p = {hs.P[0], hs.P[2]}; o.y = hs.P[1]; o.h = Yaw(hs); o.headingKnown = true; posOk = true; }
            o.kind = Kind::Excavator; o.whyNot = "an excavator: the board does not drive it, but Steady Loader works it as a job's loader (choose it as a job's loader; it sets itself up the first time)"; }
        else if (mt && !mt->why.empty() && mt->bed >= 0) o.whyNot = mt->why;
        if (sp) {
            Pose f, r; const Frames at2 = build->*sp->at; bool two = at2.rear != 0;
            // the game's own answer for its place must be at one of the two frames, or these are not the frames
            auto isAt = [&](const Pose& q) { return std::hypot(q.P[0] - at[0], q.P[2] - at[2]) < 0.5; };
            if (atOk && ReadPose(m, at2.front, f) && (!two || ReadPose(m, at2.rear, r)) && (isAt(f) || (two && isAt(r)))) {
                o.p = {f.P[0] + f.R[2][0] * sp->ahead, f.P[2] + f.R[2][2] * sp->ahead}; o.y = f.P[1]; posOk = true;
                o.headingKnown = true; o.h = Yaw(f); if (two) o.g = Wrap(Yaw(f) - Yaw(r));
                o.steer = sp->steer; o.geomKnown = true; o.lf = sp->lf; o.lr = sp->lr; o.maxSteer = sp->maxDeg * DEG; o.len = sp->len;
                float kg;
                if (o.kind == Kind::Loader && Rd(m + build->loaderKg, kg) && std::isfinite(kg) && kg >= 0 && kg < 1e5) { o.kgKnown = true; o.kg = kg; }
                if (o.kind == Kind::Hauler) {
                    Pose bd; if (ReadPose(m, build->haulerBody, bd)) o.bedKnown = BedAngle(r, bd, o.bedDeg);
                    o.axleBack = 5.68;   // hauler.toml: hinge 1.75 and 2.525, last axle 1.405
                    int at3 = haulerKgOffset >= 0 ? haulerKgOffset : build->haulerKg() ? (int)build->haulerKg() : -1;
                    if (at3 >= 0 && Rd(m + at3, kg) && std::isfinite(kg) && kg >= 0 && kg < 2e5) { o.kgKnown = true; o.kg = kg; }
                }
                // playing alone every machine is this game's; a loader that does not know the build answers "unknown" then
                int who = session ? ownerOf(i, m) : myPlayer; bool sim = who == myPlayer;
                if (!driveMachines) o.whyNot = "\"drive machines\" is off in the mod's settings";
                else if (!canStart) o.whyNot = "the board could not get at its engine in this game (see mods\\modloader.log)";
                else if (!sim) o.whyNot = who < 0 ? "in multiplayer, and it cannot be told whose game runs it" : snap.host ? "another player is using it" : "the host's game runs it";
                else if (i >= nctl) o.whyNot = "its control inputs were not found";
                else o.drivable = true;
            } else { sp = nullptr; o.whyNot = "its place and heading could not be read"; }
        } else if (!wl && o.kind != Kind::Excavator && (!mt || (!mt->ok && mt->bed < 0))) o.whyNot = WhyNot(nm);
        if (o.kind == Kind::Excavator && !(mt && DiggerAt(m))) {   // the board cannot read its arm, and Steady Loader reads it the same way (mod_digger.inl)
            if (IsStock(nm, "excavator")) o.digWhyNot = "it is the game's own excavator, and Steady Loader cannot read its arm. Use a mod excavator (such as the DRM EX-55 or the Long Reach Excavator)";
            else if (mt) { auto d = modDiggers.find(m); o.digWhyNot = "Steady Loader cannot read its arm: " + (d != modDiggers.end() && !d->second.why.empty() ? d->second.why : std::string("its parts are not an excavator's")); }
            else o.digWhyNot = "Steady Loader can work only excavators that are mods built from parts (such as the DRM EX-55 or the Long Reach Excavator)";
        }
        if (!posOk) {
            if (!atOk) continue;
            o.p = {at[0], at[2]}; o.y = at[1];
        }
        // another player's game runs it: its place here is what came over the network, so the board allows for lag, freezes and jumps
        if (session) { int who = ownerOf(i, m); o.remote = who >= 0 && who != myPlayer; }
        if (i < nctl) { o.nctl = (int)(CTL_STRIDE / 4); ReadRaw(cb + CTL_STRIDE * i, o.ctl, sizeof o.ctl); }   // the whole row (57 inputs)
        if ((int)i == seat) { seatAt = o.p; seatKnown = true;
            if (i < nctl) if (int k = HornInput(m, nm); k >= 0) { seatHorn = o.ctl[MOD_INPUTS / 4 + k] > 0.5f; Horn& h = horns[m];
                if (seatHorn && !h.heard) { h.heard = true; ml->Log(MOD, "%s: its horn heard (input %d)", nm.c_str(), k); } } }
        if (sp && !strcmp(sp->name, "dozer")) { o.bladeCtl = bladeOffset >= 0; o.bladeInput = bladeOffset; }
        // Only build the write-back table for machines we still own this frame.
        // A pending stop or lab input can outlive a multiplayer ownership change.
        if (!snap.host || !o.drivable) { snap.m.push_back(std::move(o)); continue; }
        Seen sn{m, (int)i, sp, o.p, {}}; memcpy(sn.row, o.ctl, sizeof sn.row);
        if (mt && mt->ok && o.geomKnown) { sn.mod = mt; sn.h = o.h; sn.g = o.g; Drive& d = drives[nm]; if (d.lastT >= 0 && snap.t > d.lastT) sn.v = Dot(o.p - d.last, Dir(o.h)) / (snap.t - d.lastT); d.last = o.p; d.lastT = snap.t; }
        byName[nm] = sn;
        snap.m.push_back(std::move(o));
    }
    // (the loader's PlayerPos answers 0, 0, 0 for a player on foot in this build, so it is only good when it does not)
    if (onFoot && !placed) {
        double xyz[3] = {};
        if (!ownTick && ml->PlayerPos(site, xyz) &&   // (a loader that does not know this build may look in the wrong place)
            (xyz[0] != 0 || xyz[2] != 0)) {
            Obs o; o.name = "walker_you"; o.kind = Kind::Person; o.p = {xyz[0], xyz[2]}; o.y = xyz[1]; snap.m.push_back(o); placed = true;
        }
    }
    bool lost = onFoot && !placed;   // you are out there somewhere: nothing the board drives may move
    if (lost && !saidLost) { saidLost = true; ml->Log(MOD, "cannot tell where you stand: the board keeps its machines braked"); }

    std::vector<Controls> out = board->Tick(snap);
    {   // a honk from the seat of the machine you load with: the truck you loaded goes to tip (Board::HonkSend). The key is asked every
        // tick, so a press made on foot is not kept for later
        bool key = ml->KeyPressed(MOD, "honk key"), horn = seatHorn && !hornWas; hornWas = seatHorn;
        if ((key || horn) && seatKnown && !snap.seated.empty() && board->HonkOn()) board->HonkSend(snap.seated, seatAt);
    }
    if (!snap.host || !driveMachines) return;
    const bool allowSeated = board->DriveWhileSeated();
    for (Controls c : out) {
        if (lost) { c.drive = 0; c.steer = 0; c.tip = 0; c.blade = 0; c.brake = 1; }
        auto it = byName.find(c.name); if (it == byName.end() || it->second.idx >= (int)nctl) continue;
        if (it->second.idx == seat && !allowSeated) continue;   // never fight the player's own hands unless driveWhileSeated is enabled
        const Seen& sn = it->second; if (!sn.spec && !sn.mod) continue;   // only machines whose inputs are known
        {   // standing still, braked, asked for nothing: let it rest (REST_AFTER)
            Drive& dr = drives[c.name];
            const bool stand = !lost && std::fabs(c.drive) < 1e-3 && c.tip == 0 && c.blade == 0 && c.aux < 0 && c.brake >= 0.5;
            if (stand && std::fabs(sn.v) < 0.05) { if (dr.restT < 0) dr.restT = snap.t; }
            else { dr.restT = -1; dr.resting = false; }
            if (dr.restT >= 0 && snap.t - dr.restT > REST_AFTER) {
                if (dr.resting) {
                    if (!dr.sleptSaid && FlagAt(site + build->asleep, sn.idx) == 1) { dr.sleptSaid = true; ml->Log(MOD, "%s: stands braked, let rest: the game put it to sleep", c.name.c_str()); }
                    continue;
                }
                dr.resting = true; c.steer = 0; c.brake = 1; c.park = 1;   // (set once, as when the board lets a machine go)
            }
        }
        uintptr_t a = cb + CTL_STRIDE * (size_t)sn.idx;
        auto put = [&](uintptr_t off, double v) { float f = (float)v; WriteRaw(a + off, &f, 4); };
        double drive = Cl(c.drive, -1, 1), steer = Cl(c.steer, -1, 1), tip = 0;
        if (sn.mod) {   // a mod's truck: its own list of controls. Its steering counts to the left, the game's own machines' to the right
            ModTruck& t = *sn.mod; auto in = [&](int k, double v) { if (k >= 0 && k < 32) put(MOD_INPUTS + 4 * k, v); }; tip = Cl(c.tip, -1, 1);
            in(t.cDrive, drive); in(t.cTip, tip);
            // a lever that turns the hinge for as long as it is held over: as far over as the hinge is from the angle asked for, and let go when it stands
            if (t.held) { const double e = -steer * t.maxSteer - sn.g; in(t.cSteer, std::fabs(e) < 0.5 * DEG || (drive == 0 && c.brake >= 0.5) ? 0 : Cl(e / (8 * DEG), -1, 1)); }
            else in(t.cSteer, -steer * t.sign);
            double br = Cl(c.brake, 0, 1), pk = Cl(c.park, 0, 1);
            // (no service brake: the parking brake is its brake. Not at every touch of the brake the speed control gives as it creeps up a
            // queue (16 a minute in the game): held on from a firm brake at a crawl until it lets go of the brake or is asked to drive; any
            // other braking passes as it is)
            if (t.cBrake >= 0) in(t.cBrake, br);
            else { Drive& pb = drives[c.name]; if (br >= 0.6 && std::fabs(sn.v) < 0.5) pb.parkBrake = true; else if (br < 0.15 || std::fabs(drive) > 0.02) pb.parkBrake = false; pk = std::max(pk, pb.parkBrake ? 1.0 : br); }
            in(t.cPark, pk);
            // does it turn the way it was asked to? If it plainly goes the other way, its controls are the other way round
            Drive& d = drives[c.name]; double now = t.steer == MT_HINGE ? sn.g : sn.h, ask = t.steer == MT_WHEELS ? steer * (sn.v > 0 ? 1 : -1) : steer;
            if (t.held || std::fabs(steer) < 0.35 || (t.steer == MT_WHEELS && std::fabs(sn.v) < 0.5) || (d.turnT >= 0 && ask * d.turnAsk < 0)) d.turnT = -1;
            else if (d.turnT < 0) { d.turnT = snap.t; d.turnAt = now; d.turnAsk = ask; }
            else if (!d.turnOk) { double went = Wrap(now - d.turnAt); if (went * ask < 0 && std::fabs(went) > 5 * DEG) d.turnOk = true; else if (went * ask > 0 && std::fabs(went) > 8 * DEG && snap.t - d.turnT > 1) { t.sign = -t.sign; d.turnT = -1; ml->Log(MOD, "%s: steers the other way round, turned about", c.name.c_str()); } }
        } else if (sn.spec->steer == Obs::Steer::Tracks) {   // both levers, eased together when a turn asks one for more than it has
            double l = drive + steer, r = drive - steer, k = std::max({1.0, std::fabs(l), std::fabs(r)});
            put(CTL_LEFT, l / k); put(CTL_RIGHT, r / k);
        } else { put(CTL_DRIVE, drive); put(CTL_STEER, steer); }
        if (!sn.mod) { put(CTL_BRAKE, Cl(c.brake, 0, 1)); put(CTL_PARK, Cl(c.park, 0, 1)); }
        if (!sn.mod && tipOffset >= 0 && StartsWith(c.name, "hauler")) { tip = Cl(tipReversed ? -c.tip : c.tip, -1, 1); put(tipOffset, tip); }
        double blade = 0;   // a dozer's blade (board_works.cpp): +1 up, -1 down, 0 hold
        // the game's own dozer only: other tracked machines' inputs are their own
        if (!sn.mod && bladeOffset >= 0 && !strcmp(sn.spec->name, "dozer")) { blade = Cl(bladeReversed ? -c.blade : c.blade, -1, 1); put(bladeOffset, blade); }
        // one more input the user found in the controls lab (a roller's drum vibration: the board's vibInput setting). Never one of
        // the inputs above: the board refuses those numbers, and so does this (nor a hauler's tip or a dozer's blade input)
        double aux = 0;
        if (!sn.mod && c.aux >= 0 && (size_t)c.aux < CTL_STRIDE / 4 && c.aux != 0 && c.aux != 1 && c.aux != 4 && c.aux != 5 && c.aux != 12 && c.aux != 13
            && !(4 * c.aux == tipOffset && StartsWith(c.name, "hauler")) && !(4 * c.aux == bladeOffset && !strcmp(sn.spec->name, "dozer"))) { aux = Cl(c.auxV, -1, 1); put(4 * (uintptr_t)c.aux, aux); }

        // its engine: on for as long as there is work, and a little longer
        Drive& d = drives[c.name];
        if (drive != 0 || tip != 0 || blade != 0 || aux != 0 || (steer != 0 && c.brake < 0.5)) d.lastWork = snap.t;
        if (snap.t - d.lastWork < IDLE_OFF && !d.resting) { run.push_back(sn.idx); runSite = site; }
        // did it answer? Said once for each machine, with what is needed to find out why when it did not
        bool asked = std::fabs(drive) > 0.15 && c.brake < 0.5;
        if (!asked) d.askT = -1;
        else if (d.askT < 0) { d.askT = snap.t; d.x = sn.p.x; d.z = sn.p.z; }
        else if (std::hypot(sn.p.x - d.x, sn.p.z - d.z) > 0.5) {
            if (!d.ok) { d.ok = true; ml->Log(MOD, "%s: drives with nobody in it (moving %.1f s after it was asked)", c.name.c_str(), snap.t - d.askT); }
            d.said = false; d.askT = snap.t; d.x = sn.p.x; d.z = sn.p.z;
        } else if (!d.said && snap.t - d.askT > 8) {
            d.said = true; float now[16] = {}; ReadRaw(a, now, sizeof now);
            ml->Log(MOD, "%s does not respond: asked to drive for 8 s, moved under 0.5 m", c.name.c_str());
            ml->Log(MOD, "  inputs before the board: %s", Row(sn.row).c_str());
            ml->Log(MOD, "  inputs after: %s", Row(now).c_str());
            ml->Log(MOD, "  engine state %d (2 runs), wanted %d, %.0f rpm; run flag last step %d; parking brake %s; asleep %d; machine %d of %d",
                    RdOr<uint8_t>(sn.m + build->engineState, 0xFF), RdOr<uint8_t>(sn.m + build->engineWanted, 0xFF), RdOr<float>(sn.m + build->rpm, -1),
                    FlagAt(site + build->run, sn.idx), RdOr<uint8_t>(sn.m + build->parkReleased, 0xFF) ? "released" : "on", FlagAt(site + build->asleep, sn.idx), sn.idx, (int)n);
        }
    }
}

// ---- the step without the loader's help
// A loader older than the game gives no events on it, but its HookCall works on any build. The board then takes the same
// two calls the loader's own tick uses (builds.h), runs first and passes the call on, as the loader does.
StepPart origTick[2] = {};
void GuardedTick(uintptr_t site) {   // the loader guards its events; here nobody else does
    if (!ownTick || failed) return;
#ifdef _MSC_VER
    __try { OnTick(site); }
    __except (EXCEPTION_EXECUTE_HANDLER) { failed = true; if (ml) ml->Log(MOD, "a fault in the board's step: the board is off until the game is started again"); }
#else
    OnTick(site);
#endif
}
void Tick0(uintptr_t site) { GuardedTick(site); origTick[0](site); }
void Tick1(uintptr_t site) { GuardedTick(site); origTick[1](site); }
bool HookTick() {
    if (!known || !build->tickFn || !ml->HookCall) return false;
    StepPart mine[2] = {&Tick0, &Tick1};
    for (int i = 0; i < 2; i++)
        if (!ml->HookCall(MOD, build->tickCall[i], build->tickFn, (void*)mine[i], (void**)&origTick[i]) || !origTick[i]) return false;   // (a lone first hook only passes the call on)
    return ownTick = true;
}

}  // namespace

// ---- Steady Loader asks here what its loader should do, and says how it went (fleet_link.h)
extern "C" __declspec(dllexport) int FleetBoardLoaderOrder(const char* loader, FleetLoaderOrder* out) {
    return (board && loader && out) ? board->LoaderOrder(loader, out) : 0;
}
extern "C" __declspec(dllexport) int FleetBoardDigGrade(const char* loader, double* slope) {
    return (board && loader && slope) ? board->DigGrade(loader, slope) : 0;
}
extern "C" __declspec(dllexport) int FleetBoardDigAdvance(const char* loader, double by, double* x, double* z) {
    return (board && loader && x && z) ? board->DigAdvance(loader, by, x, z) : 0;
}
extern "C" __declspec(dllexport) int FleetBoardDiggerGet(const char* machine, FleetDiggerSetup* out) {
    return (board && machine && out) ? board->DiggerGet(machine, out) : 0;
}
extern "C" __declspec(dllexport) void FleetBoardDiggerPut(const char* machine, const FleetDiggerSetup* in) {
    if (board && machine && in) board->DiggerPut(machine, in);
}
extern "C" __declspec(dllexport) void FleetBoardLoaderReport(const char* loader, const FleetLoaderReport* rep) {
    if (board && loader && rep) board->LoaderReport(loader, rep);
}
extern "C" __declspec(dllexport) void FleetBoardPutPlan(const char* loader, const FleetPlan* plan) {
    if (board && loader && plan) board->LoaderPlan(loader, plan);
}
extern "C" __declspec(dllexport) int FleetBoardGetPlan(const char* loader, int i, FleetPlan* out) {
    return (board && loader && out) ? board->TruckPlan(loader, i, out) : 0;
}
extern "C" __declspec(dllexport) int FleetBoardLoadWay(const char* loader, FleetLoadWay* out) {
    return (board && loader && out) ? board->LoadWay(loader, out) : 0;
}
extern "C" __declspec(dllexport) int FleetBoardKeepOuts(int i, FleetKeepOut* out) {
    return (board && out) ? board->KeepOuts(i, out) : 0;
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
        const char* id = ml->version >= 3 && ml->game_id ? ml->game_id : "?";
        build = FindBuild(id); known = build != nullptr; SetModLayout(id);
        if (!known) ml->Log(MOD, "this version does not know game build %s: the board shows no machines, and it reads and changes nothing in the game", id);
        else {
            canStart = ml->HookCall && ml->HookCall(MOD, build->resetCall, build->resetFn, (void*)&AfterReset, (void**)&origReset) && origReset;
            if (!canStart) ml->Log(MOD, "could not hook the step at exe+0x%X: engines of empty machines stay off, so the board only watches", build->resetCall);
        }
        if (!ml->Subscribe(MOD, ML_TICK, (void*)&OnTick)) {
            if (HookTick()) ml->Log(MOD, "the loader gives no tick event on this build of the game: the board hooked the step itself");
            else ml->Log(MOD, "no tick event, so the board does nothing: this mod loader does not give it on this build of the game (a newer loader may)");
        }
    } else if (why == DLL_PROCESS_DETACH) {
        // The game is closing: the plan is saved about once a second already, and the server's thread goes with the
        // game. (Its thread cannot be joined here, under the loader lock, so this mod is not made for hot reload.)
    }
    return TRUE;
}
