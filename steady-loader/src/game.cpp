// Steady Loader: the game glue, for the Dirt Town Mod Loader (API 3 or newer). It works only on the builds of the game that
// are in builds.h, and does nothing at all on any other.
//
// Each simulation step (ML_TICK, the game's main thread) it reads the site, gives each working loader's Core (core.h) what
// it needs and writes what the Core answers into that loader's control inputs: drive, steer, lift, tilt, brake. Orders come
// from Fleet Board when it is installed (board_link.h), or from this mod's own keys. Nothing of AutoDump is used or touched.
//
// What is known, and how (found on build 5c25db8fe242; the offsets named here are that build's):
//   measured in the running game while a large_loader was driven and dug: the machine list, seat, control inputs (drive +0,
//             steer +4 positive right, lift +8 positive up, tilt +C positive rolls the bucket in, brake +10), the front, rear
//             and bucket frames, the speed, the bucket's load. The boom and bucket angles are worked out from the bucket
//             frame's place and slant against the front frame; that matches the game's machine file to a millimetre.
//   from its code: a machine nobody sits in has its engine off and gets no drive, lift or tilt. The flag a machine at
//             site+0x15E60 turns it on; each step resets it inside exe+0xEE84C0, right after ML_TICK, so it is set after that.
//   NOT seen yet in the real game: this mod driving an empty loader.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core.h"
#include "digger.h"
#include "ground.h"
#include "board_link.h"
#include "ready.h"
#include "builds.h"
#include "modloader.h"
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <memory>
#include <string>
#include <vector>

using namespace sl;

namespace {
const char* MOD = "steady_loader";
const MLApi* ml = nullptr;

const Build* B = nullptr;                         // this game's numbers (builds.h); null: do nothing
uintptr_t exeBase = 0, imageLo = 0, imageHi = 0;

// ---- reading the game's memory without falling over a bad pointer
bool ReadRaw(uintptr_t a, void* out, size_t n) {
    if (a < 0x10000) return false;
    __try { memcpy(out, (const void*)a, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool WriteRaw(uintptr_t a, const void* in, size_t n) {
    if (a < 0x10000) return false;
    __try { memcpy((void*)a, in, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool CallPos(uintptr_t m, double c[4]) {
    if (m < 0x10000) return false;
    __try {   // (only ever a function of the game itself)
        uintptr_t fn = (*(uintptr_t**)m)[B->posSlot];
        if (imageHi && (fn < imageLo || fn >= imageHi)) return false;
        // into a buffer of its own, far bigger than a place: a wrong slot (a new build) must not write over this stack
        alignas(32) double t[16] = {}; ((void* (*)(double*, uintptr_t))fn)(t, m); memcpy(c, t, 4 * sizeof(double)); return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
template <class T> bool Rd(uintptr_t a, T& v) { return ReadRaw(a, &v, sizeof v); }
bool ListAt2(uintptr_t a, uint64_t stride, uintptr_t& b, uintptr_t& e) { uint64_t v[2]; if (!Rd(a, v)) return false; ListEnds(v, stride); b = (uintptr_t)v[0]; e = (uintptr_t)v[1]; return true; }   // a list's first item and end (builds.h)
template <class T> T RdOr(uintptr_t a, T def) { T v; return Rd(a, v) ? v : def; }

struct Frame { float R[3][4]; double P[3]; };      // rows: left, up, forward
bool ReadFrame(uintptr_t m, uintptr_t off, Frame& p) {
    if (!ReadRaw(m + off, p.R, sizeof p.R) || !ReadRaw(m + off + 0x40, p.P, sizeof p.P)) return false;
    for (int i = 0; i < 3; i++) {
        if (!std::isfinite(p.P[i])) return false;
        double l = 0; for (int j = 0; j < 3; j++) { if (!std::isfinite(p.R[i][j])) return false; l += (double)p.R[i][j] * p.R[i][j]; }
        if (l < 0.8 || l > 1.2) return false;
    }
    return true;
}
#include "mod_truck.inl"
#include "mod_loader.inl"
double Yaw(const Frame& p) { return atan2((double)p.R[2][0], (double)p.R[2][2]); }
V2 At(const Frame& p) { return {p.P[0], p.P[2]}; }
double Into(const Frame& f, int row, const double d[3]) { return f.R[row][0] * d[0] + f.R[row][1] * d[1] + f.R[row][2] * d[2]; }

std::string NameOf(uintptr_t m) {
    struct Str { const char* p; uint64_t n; } s{}; char buf[96];
    if (!Rd(m + 8, s) || !s.p || s.n == 0 || s.n >= sizeof buf || !ReadRaw((uintptr_t)s.p, buf, (size_t)s.n)) return "";
    return std::string(buf, (size_t)s.n);
}
bool Begins(const std::string& s, const char* p) { return s.compare(0, strlen(p), p) == 0; }
// the game's own machine of that kind ("hauler", "hauler_2"), not a mod's ("hauler_l60d")
bool IsStock(const std::string& s, const char* kind) {
    if (!Begins(s, kind)) return false;
    size_t i = strlen(kind); if (i == s.size()) return true;
    if (s[i] != '_' || i + 1 == s.size()) return false;
    for (i++; i < s.size(); i++) if (s[i] < '0' || s[i] > '9') return false;
    return true;
}

// ---- settings and words
std::string Setting(const char* name, const char* def) {
    char buf[128] = {}; if (!ml->Setting(MOD, name, buf, sizeof buf)) return def;
    std::string s = buf; while (!s.empty() && (s.back() == ' ' || s.back() == '\r')) s.pop_back();
    while (!s.empty() && s[0] == ' ') s.erase(0, 1);
    return s.empty() ? def : s;
}
bool ParseDoubleAscii(const char* s, double& out) {
    if (!s) return false;
    while (*s == ' ' || *s == '\t') s++;
    bool neg = false; if (*s == '-' || *s == '+') neg = (*s++ == '-');
    double v = 0; bool any = false;
    while (*s >= '0' && *s <= '9') { v = v * 10.0 + (*s++ - '0'); any = true; }
    if (*s == '.' || *s == ',') {
        s++; double f = 0.1;
        while (*s >= '0' && *s <= '9') { v += (*s++ - '0') * f; f *= 0.1; any = true; }
    }
    if (!any) return false;
    if (*s == 'e' || *s == 'E') {
        s++; bool eneg = false; if (*s == '-' || *s == '+') eneg = (*s++ == '-');
        int ex = 0; bool eany = false;
        while (*s >= '0' && *s <= '9') { if (ex < 1000) ex = ex * 10 + (*s - '0'); s++; eany = true; }
        if (eany) v *= pow(10.0, eneg ? -ex : ex);
    }
    out = neg ? -v : v;
    return std::isfinite(out);
}
double Number(const char* name, double def, double lo, double hi) {
    std::string s = Setting(name, ""); double v = 0;
    return s.empty() || !ParseDoubleAscii(s.c_str(), v) ? def : Cl(v, lo, hi);
}
std::string speaking;                             // the loader whose Core is running, for its log lines
void CoreLog(const char* s) { ml->Log(MOD, "%s: %s", speaking.c_str(), s); }
void CoreToast(const char* s) { ml->Toast(s); }
std::string Key(const char* name) { char k[32] = {}; ml->KeyName(MOD, name, k, sizeof k); return k[0] ? k : "(no key)"; }

// ---- the ground
struct Grid { uintptr_t at = 0; uint32_t w = 0, h = 0; float cell = 0; int ox = 0, oz = 0; };
bool ReadGrid(uintptr_t site, Grid& g) {
    uintptr_t b = site + B->grid; uint64_t v[2];
    if (!Rd(b + B->gridW, g.w) || !Rd(b + B->gridH, g.h) || !Rd(b + B->gridCell, g.cell) || !Rd(b + B->gridOx, g.ox) || !Rd(b + B->gridOz, g.oz) || !Rd(b + B->gridSurface, v)) return false;
    ListEnds(v, 4);
    if (g.w < 64 || g.h < 64 || g.w > 16384 || g.h > 16384 || !(g.cell > 0.05f && g.cell < 4.0f) || v[1] - v[0] != (uint64_t)g.w * g.h * 4) return false;
    g.at = v[0]; return true;
}
bool GroundAt(const Grid& g, V2 p, double& y) {
    double i = floor(p.x / g.cell) - g.ox, j = floor(p.z / g.cell) - g.oz; float v;
    if (i < 0 || j < 0 || i >= g.w || j >= g.h || !Rd(g.at + ((uintptr_t)j * g.w + (uintptr_t)i) * 4, v) || !std::isfinite(v)) return false;
    y = v; return true;
}
bool FindFoot(const Grid& g, V2 p, double h, Site& s) { return sl::FindDig([&](V2 q, double& y) { return GroundAt(g, q, y); }, p, h, s); }

// ---- one loader
struct Unit {
    std::string name; uintptr_t m = 0; int idx = -1;
    Core core; BoardLink link; unsigned planTick = 0; int restN = 0;   // ticks it has waited standing still (let rest after 240)
    bool own = false, waitOut = false;             // started with this mod's key; it waits until the player has got out
    bool stopped = false, failed = false;          // the player said stop; it gave up. Either lasts until it is started anew
    bool ordered = false, go = false; int offT = 0;                      // the board has a job for it; it is at work
    double ox = 0, oz = 0, oh = 0, gy = 0, gs = 0; bool hasGy = false, onGrade = false;           // the dig place as ordered
    std::string problem; int sayT = 0, rescans = 0;
    bool keepFail = false;   // it stopped for a keep-out zone: goes on by itself once the zone is moved, switched off or deleted
    bool coreFail = false;   // it gave up on its own (no way found, ...): tried again when the keep-out zones change
    unsigned keepSeq = 0; int keepT = 0; std::vector<std::vector<V2>> keepPolys; std::vector<std::string> keepNames; std::vector<Box> keepBoxes;   // keep-out zones on the board's map (FleetBoardKeepOuts)
    std::string vetoKey, veto; int vetoN = 0;      // full and waiting, while the truck the board says is ready is not taken: why (for the board)
    std::string taken; V2 takenAt;                 // the truck it has taken, and where that stood then (ready.h: how far it has moved since)
    V2 leftAt; double leftH = 0; bool parked = false, holdRoll = false, lastMine = true; int still = 0;
    float wrote[5] = {}; bool writing = false;
    // a mod's loader (mod_loader.inl): its sizes with the bucket that is on it, where it was a step ago, its hinge now
    Machine mach; bool mod = false, held = false, hingeOk = false; uintptr_t bucket = 0, spec = 0; std::string bucketWhy; Seat seat; HingeLever hand; ModBucket shape; double scoop = STOCK_SCOOP, hingeNow = 0, hingeTurn = 0, vNow = 0; V2 wasAt; unsigned wasTick = 0; uintptr_t row[5] = {}; int park = -1;
    bool proven = false, waitsClear = false; int step = 0, stepT = 0, first = -1; double tiltWas = 0, was = 0, aim = 0; V2 from; int way = 0;   // its controls check (Prove)
    std::map<std::string, int> ids;
    std::string NameOfTruck(int id) const { for (auto& k : ids) if (k.second == id) return k.first; return ""; }
    int Id(const std::string& n) { return ids.emplace(n, (int)ids.size() + 1).first->second; }
};
std::map<std::string, std::unique_ptr<Unit>> units;
bool ownTick = false, broken = false;              // the step comes from this mod's own hooks (a loader that does not know the build); a fault there
uintptr_t lastSite = 0; bool canStart = false, saidLost = false;
struct Figure { double x = 0, z = 0; bool moved = false, seated = false; double sx = 0, sz = 0; };   // seated: its player drives a machine (sx, sz: where it stood then)
std::map<uintptr_t, Figure> figures;
struct Still { V2 p; int n = 0; };
std::map<uintptr_t, Still> still;

typedef void (*StepPart)(uintptr_t);
StepPart origReset = nullptr; std::vector<int> run; uintptr_t runSite = 0;
void AfterReset(uintptr_t site) {                  // the game calls OnTick inside origReset, then this turns the engines on
    run.clear(); origReset(site);
    if (run.empty() || site != runSite) return;
    uintptr_t b = 0, e = 0; const uint8_t one = 1;
    if (ListAt2(site + B->runFlags, 1, b, e) && e >= b && e - b < 5000)
        for (int i : run) if (i >= 0 && (uintptr_t)i < e - b) WriteRaw(b + i, &one, 1);
    run.clear();
}

// what is on the site this step
struct Thing { std::string name; uintptr_t m; int idx; V2 p; uintptr_t on = 0; };   // on: the loader it is pinned to (a mod's bucket)
struct HaulerSeen { std::string name; Truck k; Stance st; };
struct Scene { std::vector<Thing> loaders, others; std::vector<HaulerSeen> haulers; std::vector<V2> people; int seat = -1; bool onFoot = false, placed = false; V2 me; };

std::map<uintptr_t, ModLoader> modLoaders; std::map<uintptr_t, uintptr_t> pinned; unsigned siteTick = 0;   // pinned: a mod's loader, and what is on its arm
void Halt(Unit& u, const char* why); void Config(Unit& u);
ModLoader* ModLoaderAt(uintptr_t m, const std::string& nm) {
    if (!B->dataVtable() || !exeBase) return nullptr;
    const size_t n = modLoaders.size(); auto was = modLoaders.find(m); const uintptr_t spec = was == modLoaders.end() ? 0 : was->second.spec;
    ModLoader* l = ModLoaderIn(modLoaders, m, nm, exeBase + B->dataVtable());
    if (l && (modLoaders.size() != n || l->spec != spec) && (l->ok || !l->why.empty())) {
        if (l->ok) ml->Log(MOD, "%s: a mod's wheel loader, axles %.1f m apart, wheels %.2f m, hinge %.0f deg; inputs drive %d steer %d%s brake %d park %d lift %d tilt %d", nm.c_str(), l->axleF - l->axleR, l->radius, l->steer / DEG, l->cDrive, l->cSteer, l->held ? " (held over)" : "", l->cBrake, l->cPark, l->cLift, l->cTilt);
        else ml->Log(MOD, "%s: %s", nm.c_str(), l->why.c_str()); }
    return l && l->ok ? l : nullptr;
}
bool ReadStockLoader(uintptr_t m, In& in, std::string& bad) {
    Frame f, r, b; alignas(32) double at[4] = {};
    auto isAt = [&](const Frame& q) { return hypot(q.P[0] - at[0], q.P[2] - at[2]) < 0.5; };   // the game's own answer for its place
    if (!CallPos(m, at) || !ReadFrame(m, B->loaderFront, f) || !ReadFrame(m, B->loaderRear, r) || (!isAt(f) && !isAt(r))) { bad = "its place cannot be read"; return false; }
    if (!ReadFrame(m, B->loaderBucket, b)) { bad = "its bucket cannot be read"; return false; }
    double d[3] = {b.P[0] - f.P[0], b.P[1] - f.P[1], b.P[2] - f.P[2]}, x = Into(f, 0, d), y = Into(f, 1, d) - ARM_Y, z = Into(f, 2, d) - ARM_Z;
    if (fabs(x) > 0.1 || fabs(hypot(y, z) - ARM_L) > 0.06) { bad = "its bucket is not where a bucket sits"; return false; }
    in.org = At(f); in.y = f.P[1]; in.h = Yaw(f); in.pitch = asin(Cl(f.R[2][1], -1, 1)); in.roll = asin(Cl(f.R[0][1], -1, 1));
    in.g = Wrap(Yaw(f) - Yaw(r)); in.rearP = At(r); in.rearY = r.P[1]; in.lift = atan2(y, z);
    double fw[3] = {b.R[2][0], b.R[2][1], b.R[2][2]}; in.tilt = atan2(Into(f, 1, fw), Into(f, 2, fw));
    float v, kg;
    if (!Rd(m + B->loaderSpeed, v) || !Rd(m + B->loaderKg, kg) || !std::isfinite(v) || !std::isfinite(kg) || fabs(v) > 40 || kg < -1 || kg > 1e5) { bad = "its speed or load cannot be read"; return false; }
    in.v = v; in.kg = kg; return true;
}
// A mod's: the same, its place counted at the hinge (each body's frame is the machine's own origin, carried by that body). Its sizes are
// worked out anew when another bucket is put on: then its controls are checked again too
bool ReadModUnit(Unit& u, In& in, std::string& bad) {
    auto at = modLoaders.find(u.m); if (at == modLoaders.end() || !at->second.ok) { bad = "its parts cannot be read"; return false; }
    const ModLoader& l = at->second; uintptr_t live = 0, blive = 0; Frame f, r, c, b;
    auto body = [&](uintptr_t m, uintptr_t list, int i, Frame& q) { return ReadFrame(m, list - m + MOD_BODY_EACH * (uintptr_t)i + 0x20, q); };
    if (!Rd(u.m + MOD_BODIES, live) || !live || !body(u.m, live, l.front, f) || !body(u.m, live, l.rear, r) || !body(u.m, live, l.carrier, c)) { bad = "its place cannot be read"; return false; }
    double pin[3], d[3]; for (int i = 0; i < 3; i++) { pin[i] = c.P[i] + c.R[1][i] * l.pinAt[0] + c.R[2][i] * l.pinAt[1]; f.P[i] += f.R[2][i] * l.hinge; r.P[i] += r.R[2][i] * l.hinge; }
    auto on = pinned.find(u.m); if (on == pinned.end()) { bad = "it has no bucket on: drive it up to one and pin it on"; u.bucket = 0; return false; }
    const bool other = u.bucket != on->second || u.spec != l.spec;
    if (other) { if (u.go) Halt(u, "another bucket"); u.bucket = on->second; u.spec = l.spec; u.seat = Seat(); u.bucketWhy.clear(); u.proven = false; }
    if (!u.go) {   // (at work it is not looked at: a hard dig may give a little in the pins)
        const std::string bn = NameOf(u.bucket);
        if (!Rd(u.bucket + MOD_BODIES, blive) || !blive || !body(u.bucket, blive, 0, b)) { bad = "its bucket cannot be read"; return false; }
        if (other) { u.shape = ModBucket(); ModFiles(bn, [&](const std::string& t) { u.shape = ParseModBucket(t); return u.shape.ok; }); }
        const ModBucket& k = u.shape;
        for (int i = 0; i < 3; i++) d[i] = b.P[i] + b.R[1][i] * (k.ok ? k.lipY : 0) + b.R[2][i] * (k.ok ? k.lipZ : 0) - pin[i];   // where the lip is from the pin, as it hangs there now
        const bool sits = u.seat.Still(Into(c, 1, d), Into(c, 2, d));
        if (!u.seat.got && !sits) { bad = "its bucket is still being pinned on"; return false; }
        if (!u.seat.got || u.seat.Moved()) {
            u.seat.Take(); u.held = l.held; u.park = l.cPark; u.proven = false; u.step = u.stepT = u.way = 0; u.bucketWhy.clear(); if (u.ordered) u.core.dig.set = false;
            const int in5[5] = {l.cDrive, l.cSteer, l.cLift, l.cTilt, l.cBrake}; for (int i = 0; i < 5; i++) u.row[i] = MOD_INPUTS + 4 * (uintptr_t)in5[i];
            if (!k.ok) u.bucketWhy = "what is on its arm (" + bn + ") is not a bucket it knows how to dig with";
            else {
                LoaderParts p; p.axleF = l.axleF - l.hinge; p.axleR = l.axleR - l.hinge; p.ground = l.axleY - l.radius; p.steer = l.steer; p.wheel = l.radius; p.armY = l.armAt[0]; p.armZ = l.armAt[1] - l.hinge; p.pinY = l.pinAt[0]; p.pinZ = l.pinAt[1] - l.hinge;
                p.armMin = l.armLim[0]; p.armMax = l.armLim[1]; p.curlMin = l.curlLim[0]; p.curlMax = l.curlLim[1]; p.half = k.half; p.lipY = u.seat.gotY; p.lipZ = u.seat.gotZ; u.scoop = SCOOP_KG * k.volume; std::string why;
                if (!MakeMachine(p, u.mach, why)) u.bucketWhy = "this mod's loader cannot be worked: " + why;
                else { M = u.mach; Config(u); }
                ml->Log(MOD, "%s: %s is on it: %.1f m wide, %.1f t full, its lip %.2f m before the pin and %.2f under it", u.name.c_str(), bn.c_str(), 2 * k.half, u.scoop / 1000, p.lipZ, -p.lipY);
            }
            if (!u.bucketWhy.empty()) ml->Log(MOD, "%s: %s", u.name.c_str(), u.bucketWhy.c_str());
        }
    }
    if (!u.bucketWhy.empty()) { bad = u.bucketWhy; return false; }
    for (int i = 0; i < 3; i++) d[i] = pin[i] - f.P[i];
    const double x = Into(f, 0, d), y = Into(f, 1, d) - ARM_Y, z = Into(f, 2, d) - ARM_Z; if (fabs(x) > 0.15 || fabs(hypot(y, z) - ARM_L) > 0.08) { bad = "its bucket is not where a bucket sits"; return false; }
    in.org = At(f); in.y = f.P[1]; in.h = Yaw(f); in.pitch = asin(Cl(f.R[2][1], -1, 1)); in.roll = asin(Cl(f.R[0][1], -1, 1)); in.g = Wrap(Yaw(f) - Yaw(r)); in.rearP = At(r); in.rearY = r.P[1];
    in.lift = atan2(y, z); double fw[3] = {c.R[2][0], c.R[2][1], c.R[2][2]}; in.tilt = atan2(Into(f, 1, fw), Into(f, 2, fw));
    float kg = 0; if (!Rd(u.m + ModLoaderKg(), kg) || !std::isfinite(kg) || kg < -1 || kg > 1e5) { bad = "its load cannot be read"; return false; }
    // its speed: from where it was a step ago
    if (u.wasTick + 1 == siteTick) { const double v = Dot(in.org - u.wasAt, Dir(in.h)) / DT; if (fabs(v) < 40) u.vNow += (v - u.vNow) * 0.35; u.hingeTurn += (Cl(Wrap(in.g - u.hingeNow) / DT, -2, 2) - u.hingeTurn) * 0.5; } else u.vNow = u.hingeTurn = 0;
    u.wasAt = in.org; u.wasTick = siteTick; in.v = u.vNow; in.kg = kg; u.hingeNow = in.g; return true;
}
bool ReadLoader(Unit& u, In& in, std::string& bad) { M = u.mach; if (!u.mod) return ReadStockLoader(u.m, in, bad); return u.hingeOk = ReadModUnit(u, in, bad); }
// how long it has stood still, to 5 cm
void Stood(uintptr_t m, V2 p, Stance& st) {
    Still& s = still[m];
    if (Dist2(s.p, p) > 0.05 * 0.05) { s.p = p; s.n = 0; } else s.n = std::min(s.n + 1, 100000);
    st.stillN = s.n;
}
bool ReadHauler(uintptr_t m, Truck& k, Stance& st) {
    Frame f, r, b; if (!ReadFrame(m, B->haulerFront, f) || !ReadFrame(m, B->haulerRear, r)) return false;
    k.p = At(r); k.h = Yaw(r); k.y = r.P[1]; k.kg = 0;       // (buckets are counted; what is on it is only for the log)
    if (float kg = 0; B->haulerKg() && Rd(m + B->haulerKg(), kg) && std::isfinite(kg) && kg > -1 && kg < 1e5) k.onIt = kg;
    k.front = {At(f), Yaw(f), 1.45, 1.75}; k.rear = {k.p - Dir(k.h) * 0.45, k.h, 1.45, 2.85};
    Stood(m, k.p, st); st.bodyKnown = false; st.roll = r.R[0][1]; st.pitch = r.R[2][1];
    if (ReadFrame(m, B->haulerBody, b)) {   // that frame is the tailgate, which hangs straight whatever the bed does; its hinge, round the bed's pivot, tells the angle (hauler.toml)
        double d[3] = {b.P[0] - r.P[0], b.P[1] - r.P[1], b.P[2] - r.P[2]}, y = Into(r, 1, d) - 0.55, z = Into(r, 2, d) + 2.075;
        if (fabs(hypot(y, z) - 0.8557) < 0.08) { st.bodyKnown = true; st.bodyDeg = (atan2(y, z) - atan2(0.745, 0.421)) / DEG; }
    }
    k.ready = Judge(st, false).ready;   // standing for a second, body down, about level (ready.h; the truck being loaded is judged again, more loosely)
    return true;
}

// a dump truck that a mod brings (mod_truck.inl): its size comes from the mod's own file
struct ModSeen { ModTruck t; ModBed b; };
std::map<uintptr_t, ModSeen> modTrucks;
double cachedBuckets = 2.0; uint64_t cachedBucketsAt = 0;
double BucketsSetting() {
    uint64_t now = GetTickCount64();
    if (!cachedBucketsAt || now - cachedBucketsAt > 500 || now < cachedBucketsAt) {
        cachedBuckets = Number("buckets per truck", 2, 1, 12);
        cachedBucketsAt = now;
    }
    return cachedBuckets;
}
bool ReadModHauler(uintptr_t m, const std::string& nm, Truck& k, Stance& st) {
    uintptr_t vt = 0, spec = 0, live = 0; if (!B->dataVtable() || !exeBase || !Rd(m, vt) || vt != exeBase + B->dataVtable() || !Rd(m + MOD_SPEC, spec) || !spec) return false;
    ModSeen& q = modTrucks[m];
    if (q.t.spec != spec) { q.t = ReadModTruck(m, spec); q.b = q.t.ok ? FindModBed(nm) : ModBed();
        if (q.t.ok) ml->Log(MOD, q.b.ok ? "%s: a mod's dump truck, rails %.2f m over the ground, %.2f m wide, body %.1f m long" : "%s: a mod's dump truck, but the size of its body was not found: it is not loaded", nm.c_str(), q.b.railY - q.b.ground, 2 * q.b.railX, q.b.front - q.b.back); }
    if (!q.t.ok || !q.b.ok || !Rd(m + MOD_BODIES, live) || !live) return false;
    Frame f, r, b; auto at = [&](int i) { return live - m + MOD_BODY_EACH * (uintptr_t)i + 0x20; }; if (!ReadFrame(m, at(q.t.front), f) || !ReadFrame(m, at(q.t.rear), r) || !ReadFrame(m, at(q.t.bed), b)) return false;
    k.p = At(r); k.h = Yaw(r); k.kg = 0; k.y = r.P[1] + q.b.ground + 1.1013; k.railUp = q.b.railY - q.b.ground - 1.1013; k.railX = q.b.railX; k.Body(q.b.front, q.b.back, q.b.tail + 0.1);
    k.want = std::max(1, (int)lround(BucketsSetting() * Cl(q.b.volume / STOCK_BED, 0.3, 6)));
    double cut = q.b.front + 0.1, fl = 0.5 * (q.b.nose - cut), rl = 0.5 * (cut - q.b.tail); k.front = {At(f) + Dir(Yaw(f)) * (cut + fl), Yaw(f), q.b.half, fl}; k.rear = {k.p + Dir(k.h) * (q.b.tail + rl), k.h, q.b.half, rl};
    Stood(m, k.p, st); st.roll = r.R[0][1]; st.pitch = r.R[2][1];
    double turn = 0; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) turn += (double)r.R[i][j] * b.R[i][j];
    st.bodyKnown = true; st.bodyDeg = acos(Cl((turn - 1) / 2, -1.0, 1.0)) / DEG;
    k.ready = Judge(st, false).ready;
    return true;
}

void Halt(Unit& u, const char* why) { M = u.mach; speaking = u.name; u.core.Stop(why); u.go = false; u.waitOut = false; }

// the dig place: at the pile's foot on the ordered line, on the ground's own level (or the ordered grade)
bool SetDig(Unit& u, uintptr_t site) {
    Grid g; Site s; V2 p{u.ox, u.oz};
    if (!ReadGrid(site, g)) { u.problem = "the ground could not be read"; return false; }
    if (!FindFoot(g, p, u.oh, s)) { u.problem = "no pile with level ground before it there"; return false; }
    if (const double back = DigBack(); back > 0) { s.p = s.p - Dir(u.oh) * back; s.y -= s.slope * back; }   // a longer loader stands further back with its bucket there
    u.core.onGrade = u.onGrade;
    if (u.onGrade) {   // the grade itself, however far from the ground there: it cuts down to it a slice at a time
        if (u.hasGy) s.y = u.gy + Cl(u.gs, -0.12, 0.12) * Dot(s.p - p, Dir(u.oh));   // the grade is given at the ordered place: at the foot, along its slope
        s.slope = Cl(u.gs, -0.12, 0.12);
        ml->Log(MOD, "%s: digs on grade: %.2f m at the pile's foot, %+.1f%% along the dig line", u.name.c_str(), s.y, s.slope * 100);
    } else if (u.hasGy && u.gy - s.y > 1.5) {   // (a "cut to" of 0 at a site 31 m below 0: the owner's loaders dug 0.6 m over the ground for days)
        ml->Log(MOD, "%s: its dig's \"cut to\" height, %.1f m, is %.1f m over the ground there: left out, it digs at the ground", u.name.c_str(), u.gy, u.gy - s.y);
    } else if (u.hasGy) {
        double d = u.gy - s.y;
        if (d < -0.4 || d > 0.6) ml->Log(MOD, "%s: the grade is %+.1f m from the ground there: it keeps to %+.1f m", u.name.c_str(), d, Cl(d, -0.4, 0.6));
        s.y += Cl(d, -0.4, 0.6); s.slope = 0;
    }
    u.core.dig = s;
    u.core.ground = [site](V2 q, double& y) { static Grid g; static uintptr_t of = 0; static uint64_t when = 0; uint64_t n = GetTickCount64(); if (of != site || n - when > 250 || n < when) { g = Grid(); if (!ReadGrid(site, g)) { g = Grid(); } of = site; when = n; } return g.at && GroundAt(g, q, y); };
    ml->Log(MOD, "%s: digs at %.1f, %.1f (%+.1f m along the ordered line), level %.2f, slope %.1f%%", u.name.c_str(), s.p.x, s.p.z, Dot(s.p - p, Dir(u.oh)), s.y, s.slope * 100);
    return true;
}

void Config(Unit& u) {
    Cfg& c = u.core.cfg; c.bucketKg = Number("full bucket kg", 5200, 1500, 12000); c.speed = Number("travel speed", 2.2, 0.8, 4.0);
    c.buckets = (int)Number("buckets per truck", 2, 1, 12); if (u.mod) { const double set = c.bucketKg; c.bucketKg = set * u.scoop / STOCK_SCOOP; c.buckets = std::max(1, (int)lround(c.buckets * set / c.bucketKg)); }
    c.clearance = Number("height over the truck", 0.4, 0.2, 1.2); c.drawBack = Number("draw back over a heap", 0.5, 0, 0.8); c.nearer = Number("dump nearer", 0, -0.6, 0.6);
    u.core.log = &CoreLog; u.core.toast = &CoreToast;
}

void Levers(const Unit& u, uintptr_t at[5]) { const uintptr_t own[5] = {0, B->steer, B->lift, B->tilt, B->brake}; for (int i = 0; i < 5; i++) at[i] = u.mod ? u.row[i] : own[i]; }
// left alone from here on: a lever that turns the hinge for as long as it is held over must not stay so
void LetGo(Unit& u, uintptr_t row) { if (!u.mod || !u.row[1]) return; u.hand.push = 0; const float off = 0; WriteRaw(row + u.row[1], &off, 4); u.wrote[1] = 0; }
void Write(Unit& u, uintptr_t row, const Out& o) {
    bool good = std::isfinite(o.drive) && std::isfinite(o.steer) && std::isfinite(o.lift) && std::isfinite(o.tilt) && std::isfinite(o.brake);
    float v[5] = {0, 0, 0, 0, 1};
    if (good) { v[0] = (float)Cl(o.drive, -1, 1); v[1] = (float)Cl(o.steer, -1, 1); v[2] = (float)Cl(o.lift, -1, 1); v[3] = (float)Cl(o.tilt, -1, 1); v[4] = (float)Cl(o.brake, 0, 1); }
    if (u.mod) {   // (its levers count to the left)
        v[1] = !good || !u.hingeOk ? 0 : (float)(u.held ? u.hand.At(v[1], u.hingeNow, u.hingeTurn) : -v[1]);
        const float off = 0; if (u.park >= 0) WriteRaw(row + MOD_INPUTS + 4 * (uintptr_t)u.park, &off, 4);
    }
    uintptr_t at[5]; Levers(u, at); for (int i = 0; i < 5; i++) WriteRaw(row + at[i], &v[i], 4);
    memcpy(u.wrote, v, sizeof v); u.writing = true;
}

// Before a loader first works on a site: a short input on each control, and does the machine answer, the right way? A game update
// can turn one round, and then the Core would drive the wrong way with all it has. 1 passed, 0 still at it, -1 failed (u.problem).
int Prove(Unit& u, const In& in, Out& o) {
    static const char* what[] = {"boom", "bucket", "steering", "drive"};
    o = Out(); o.brake = 1;
    for (auto& p : in.people) if (std::min(hypot(p.x - in.org.x, p.z - in.org.z), hypot(p.x - in.rearP.x, p.z - in.rearP.z)) < 8 + (u.mod ? M.ROUND - 5.7 : 0)) { u.waitsClear = true; u.stepT = 0; return 0; }
    u.waitsClear = false;
    double now = u.step == 0 ? in.lift : u.step == 1 ? in.tilt : u.step == 2 ? in.g : Dot(in.org - u.from, Dir(in.h));
    if (u.mod && !u.held && u.step == 2 && u.stepT == 0) ml->Log(MOD, "%s: its steering is not of the kind that was tried in the game: the check says whether it answers the right way", u.name.c_str());
    if (u.stepT++ == 0) { u.tiltWas = in.tilt; u.from = in.org; now = u.step == 3 ? 0 : now; u.was = now; u.first = -1;
        u.way = u.step == 0 ? (in.lift < 25 * DEG ? 1 : -1) : u.step == 1 ? (in.tilt < 25 * DEG ? 1 : -1) : u.step == 2 ? (in.g > 0 ? -1 : 1) : u.way == 2 ? -1 : 1;
        u.aim = u.step == 2 ? Cl(in.g + u.way * 15 * DEG, -STEER_MAX, STEER_MAX) : 0; }
    if (u.stepT < 20) return 0;                        // a moment at rest between two
    const double need[] = {(u.mod ? 8 : 2.5) * DEG, 3 * DEG, 4 * DEG, 0.25}; double did = (now - u.was) * u.way;
    if (u.step == 0) o.lift = 0.5 * u.way; else if (u.step == 1) o.tilt = 0.5 * u.way; else if (u.step == 2) o.steer = -u.aim / STEER_MAX; else { o.drive = 0.35 * u.way; o.brake = 0; }
    if (u.first < 0 && did > 0.2 * need[u.step]) u.first = u.stepT;
    bool wrong = did < -0.7 * need[u.step], answered = did >= need[u.step];
    if (u.mod && u.step == 0 && fabs(in.tilt - u.tiltWas) > 4 * DEG) { u.problem = "its bucket turns along with its arm: it works only loaders that keep the bucket's slant as the arm goes up"; o = Out(); o.brake = 1; return -1; }
    if (u.step == 3 && answered && in.v * u.way < 0.03) wrong = true;       // it moves, and its speed says otherwise
    if (wrong) { u.problem = std::string("its ") + what[u.step] + " moves the wrong way on this version of the game"; o = Out(); o.brake = 1; return -1; }
    if (answered) {
        double sec = std::max(1, u.stepT - std::max(u.first, 0)) * DT, rate = 0.8 * need[u.step] / sec;
        if (u.step < 3) ml->Log(MOD, "%s: controls check: %s answers (%.1f deg/s)", u.name.c_str(), what[u.step], rate / DEG); else ml->Log(MOD, "%s: controls check: drive answers; it can work", u.name.c_str());
        u.stepT = 0; o = Out(); o.brake = 1; if (++u.step > 3) { u.proven = true; return 1; } return 0;
    }
    if (u.stepT > 60 * 5) {
        if (u.step == 3 && u.way == 1) { u.way = 2; u.stepT = 0; o = Out(); o.brake = 1; return 0; }      // up against something: the other way then
        u.problem = std::string("its ") + what[u.step] + " does not answer"; o = Out(); o.brake = 1; return -1;
    }
    return 0;
}

// what it costs the game's thread (wall-clock ms; nothing is decided by it): its whole tick, and a loader's own step (Core::Tick,
// the way search in it capped at planMs a tick). Every 3600 ticks (a minute) a "cost:" line goes to the mod's log
struct Cost { double sum = 0, max = 0; int n = 0; void Add(double ms) { sum += ms; if (ms > max) max = ms; n++; } double Avg() const { return n ? sum / n : 0; } };
Cost costTick, costCore; int costTicks = 0;
double WallMs() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
void TickUnit(Unit& u, uintptr_t site, const Scene& sc, uintptr_t row, bool mine, bool lost) {
    speaking = u.name;
    In in; std::string bad; bool ok = ReadLoader(u, in, bad), seated = u.idx == sc.seat;
    FleetLoaderOrder o{}; bool had = u.ordered; u.ordered = u.link.Order(u.name.c_str(), &o);
    double gs = 0; bool og = u.ordered && u.link.Grade(u.name.c_str(), &gs);
    if (!u.ordered && had) { Halt(u, "no job any more"); u.failed = false; u.problem.clear(); }
    bool active = u.ordered && o.active;

    // ---- the board's order
    if (u.ordered) {
        u.own = u.waitOut = false;
        if (u.link.Changed(o)) {
            bool moved = hypot(o.dig_x - u.ox, o.dig_z - u.oz) > 0.05 || fabs(Wrap(o.dig_heading - u.oh)) > 0.01 || (o.has_grade != 0) != u.hasGy || (u.hasGy && fabs(o.grade_y - u.gy) > 0.02) || og != u.onGrade || (og && fabs(gs - u.gs) > 1e-4);
            u.onGrade = og; u.gs = gs; u.ox = o.dig_x; u.oz = o.dig_z; u.oh = o.dig_heading; u.hasGy = o.has_grade != 0; u.gy = o.grade_y;
            if (moved || !had) { u.core.dig.set = false; u.go = false; u.core.Stop("a new dig place"); u.failed = false; u.problem.clear(); u.rescans = 0; }
        }
        // Stopped or given up: only a job that is started anew ends that. (The board also lets go while you sit in the
        // loader; getting out again is not starting it.)
        if (!active) u.offT = seated ? 0 : u.offT + 1;
        else {
            if (u.offT > 30 && (u.stopped || u.failed)) { ml->Log(MOD, "%s: its job was started again", u.name.c_str()); u.stopped = u.failed = false; u.problem.clear(); u.rescans = 0; }
            u.offT = 0;
        }
        u.core.cfg.buckets = std::max(1, o.buckets_per_truck);
    }
    if (u.own && seated && !u.waitOut) { Halt(u, "you took the wheel"); u.own = false; ml->Toast("Steady Loader: you took over, it has stopped"); }
    if (u.waitOut && !seated) u.waitOut = false;

    // ---- the trucks, the people, the rest
    if (ok) {
        std::string now = u.NameOfTruck(u.core.loadTruck); const FleetLoaderTruck* first = u.ordered ? BoardLink::ReadyTruck(o) : nullptr;
        if (u.ordered) for (int i = 0; i < o.truck_count && i < FLEET_MAX_TRUCKS; i++) if (o.trucks[i].ready && now == o.trucks[i].name) first = &o.trucks[i];   // the one it has begun stays the one
        const int hadB = first ? std::max(0, o.buckets_per_truck - first->buckets_wanted) : 0;
        const bool atIt = u.core.bucketsIn > 0 || u.core.state == TO_TRUCK || u.core.state == DUMP || u.core.state == LEAVE;   // (now: not one it gave up on earlier)
        std::string vetoKey, veto;
        bool anyTaken = false;
        for (auto& h : sc.haulers) {
            Truck k = h.k; k.id = u.Id(h.name);
            const bool it = first && h.name == first->name;
            // the truck it has taken (from going to it, through all its buckets): judged more loosely, as each bucket settles it on its springs (ready.h)
            const bool begun = (h.name == now && atIt) || (it && hadB > 0); Stance st = h.st;
            if (begun) { anyTaken = true; if (u.taken != h.name) { u.taken = h.name; u.takenAt = k.p; } st.drift = hypot(k.p.x - u.takenAt.x, k.p.z - u.takenAt.z);
                if (st.drift > 0.3 && h.st.stillN > 60) { u.takenAt = k.p; st.drift = 0; } }   // it moved, and stands again: from where it stands now
            Readiness rd = Judge(st, begun); k.ready = rd.ready;
            if (u.ordered) { k.ready = k.ready && it; if (it) k.had = hadB; k.want = std::max(1, o.buckets_per_truck); }
            else if (u.mod && k.want > 0) k.want = std::max(1, (int)lround(k.want * STOCK_SCOOP / u.scoop));
            double d = hypot(k.p.x - in.org.x, k.p.z - in.org.z);
            if (it && (!rd.ready || d > u.core.cfg.truckRange)) { vetoKey = h.name + (rd.ready ? "/far" : "/" + std::to_string((int)rd.why)); veto = WhyNotTaken(h.name, rd, true, d, u.core.cfg.truckRange); }
            // a mod's loader is longer: with a truck nearer to the pile's foot than this it finds no way between them, or brushes the truck
            if (u.mod && !begun && u.core.dig.set) if (const double off = hypot(k.p.x - u.core.dig.p.x, k.p.z - u.core.dig.p.z); off < 15) { k.ready = false;
                if (it) { char b[200]; snprintf(b, sizeof b, "%s stands %.0f m from the pile, too close for a loader this long: move the load place to 17 m or more from the dig place", h.name.c_str(), off); vetoKey = h.name + "/close"; veto = b; } }
            if (d < 80) in.trucks.push_back(k);
        }
        if (!anyTaken) u.taken.clear();
        if (first && vetoKey.empty()) { bool seen = false; for (auto& h : sc.haulers) seen |= h.name == first->name; if (!seen) { vetoKey = std::string(first->name) + "/unseen"; veto = WhyNotTaken(first->name, Readiness(), false, 0, 0); } }
        // full and waiting while the board has a truck standing for it: say why it is not taken, once it has lasted two seconds
        if (u.core.state != WAIT || vetoKey.empty()) { u.vetoN = 0; if (!u.veto.empty()) ml->Log(MOD, "%s: that wait is over", u.name.c_str()); u.vetoKey.clear(); u.veto.clear(); }
        else if (vetoKey != u.vetoKey) { u.vetoKey = vetoKey; u.vetoN = 0; u.veto.clear(); }
        else if (++u.vetoN == 120) { u.veto = veto; ml->Log(MOD, "%s: waits: %s", u.name.c_str(), veto.c_str()); }
        in.people = sc.people;
        auto add = [&](const Thing& t, double half) {
            if (t.m != u.m && t.on != u.m && !Begins(t.name, (u.name + "_").c_str()) && hypot(t.p.x - in.org.x, t.p.z - in.org.z) < 50) in.others.push_back({t.p, 0, half, half}); };
        for (auto& t : sc.others) add(t, 2.2);
        for (auto& t : sc.loaders) { auto w = units.find(t.name); add(t, w != units.end() && w->second->mod ? 4.0 : 3.0); }
    }
    // keep-out zones on the board's map, read again once a second: boxes along their outlines near it (core.h KeepBoxes), never driven over
    if (ok && ++u.keepT % 60 == 1) {   // (the boxes within 60 m: it drives a few metres in a second)
        u.keepPolys.clear(); u.keepNames.clear(); u.keepBoxes.clear(); const unsigned seq0 = u.keepSeq;
        u.link.KeepOuts(u.keepSeq, [&](const char* n, const float* x, const float* z, int c) { std::vector<V2> p; for (int i = 0; i < c; i++) p.push_back(V2{x[i], z[i]}); u.keepPolys.push_back(p); u.keepNames.push_back(n); });
        for (auto& p : u.keepPolys) for (auto& b : KeepBoxes(p, in.org, 60)) u.keepBoxes.push_back(b);
        // given up (no way round a zone, say) and the zones changed since (moved, switched off, deleted): it tries again
        if (!u.failed) u.coreFail = false;
        if (u.keepSeq != seq0 && u.failed && u.coreFail && !u.stopped) { ml->Log(MOD, "%s: the keep-out zones changed: tries again", u.name.c_str()); u.failed = u.coreFail = false; u.problem.clear(); }
        // standing in one (drawn over it while it works, say), or its dig place in one: it stops where it is, and says so. Once
        // the zone is moved, switched off or deleted (or it was driven out), it goes on by itself
        std::string why; const V2 tail = u.mod ? in.rearP - Dir(in.h - in.g) * M.HALF : in.rearP, nose = u.mod ? in.org + Dir(in.h) * M.HALF : in.org, body[3] = {nose, tail, (nose + tail) * 0.5};
        for (size_t i = 0; i < u.keepPolys.size() && why.empty(); i++) for (const V2& q : body) if (InPoly(u.keepPolys[i], q)) { why = "it stands in keep-out zone " + u.keepNames[i] + " on the board's map: drive it out of the zone, or move or switch off the zone"; break; }
        if (why.empty() && u.ordered) for (size_t i = 0; i < u.keepPolys.size() && why.empty(); i++) if (InPoly(u.keepPolys[i], V2{o.dig_x, o.dig_z})) why = "its dig place is in keep-out zone " + u.keepNames[i] + " on the board's map: move the dig place or the zone";
        if (!why.empty() && !seated && (u.ordered || u.own) && !u.stopped && (!u.failed || u.keepFail) && why != u.problem) {
            if (u.go) Halt(u, "a keep-out zone");
            u.failed = u.keepFail = true; u.problem = why; ml->Log(MOD, "%s: stops: %s", u.name.c_str(), why.c_str());
        } else if (why.empty() && u.keepFail) {
            if (u.failed) ml->Log(MOD, "%s: clear of keep-out zones now: goes on", u.name.c_str());
            u.failed = u.keepFail = false; u.problem.clear();
        }
    }
    if (ok) in.keep = u.keepBoxes;

    if (siteTick % 60 == 0) u.core.cfg.nearer = Number("dump nearer", 0, -0.6, 0.6);   // (while it works: to be set by eye, for the next truck)

    // ---- may it work now?
    bool want = (u.own && !u.waitOut) || active;
    if (u.stopped || u.failed || seated || lost || !mine || !ok || !canStart) want = false;
    float at[5] = {}; if (!u.mod || u.row[1]) { uintptr_t k[5]; Levers(u, k); for (int i = 0; i < 5; i++) ReadRaw(row + k[i], &at[i], 4); }                // somebody else's hand on it (the board testing or parking it)?
    bool other = !seated && (fabs(at[0]) > 0.01 || fabs(at[2]) > 0.01 || fabs(at[3]) > 0.01) && !(u.writing && !memcmp(at, u.wrote, sizeof at));
    if (other) want = false;
    bool checking = want && !u.proven; if (checking) want = false; else if (!u.proven) { u.step = u.stepT = u.way = 0; u.waitsClear = false; }
    if (want && !u.go) {
        std::string keepIn; if (u.ordered) for (size_t i = 0; i < u.keepPolys.size() && keepIn.empty(); i++) if (InPoly(u.keepPolys[i], V2{o.dig_x, o.dig_z})) keepIn = u.keepNames[i];
        if (!keepIn.empty()) { u.failed = u.keepFail = true; u.problem = "its dig place is in keep-out zone " + keepIn + " on the board's map: move the dig place or the zone"; ml->Log(MOD, "%s: %s", u.name.c_str(), u.problem.c_str()); want = false; }
        else if (u.ordered && !u.core.dig.set && !SetDig(u, site)) { u.failed = true; ml->Log(MOD, "%s: %s", u.name.c_str(), u.problem.c_str()); want = false; }
        else if (u.core.state != OFF && hypot(in.org.x - u.leftAt.x, in.org.z - u.leftAt.z) < 0.3 && fabs(Wrap(in.h - u.leftH)) < 0.05) ml->Log(MOD, "%s: goes on (%s)", u.name.c_str(), Name(u.core.state));
        else want = u.core.Start(in);
    }
    if (!want && u.go) {
        u.parked = false; u.still = 0;
        if (u.core.state != OFF) ml->Log(MOD, "%s: stands still (%s)", u.name.c_str(), seated ? "you are in it" : lost ? "it cannot tell where you are" : !ok ? bad.c_str() : other ? "something else drives it" : "told to wait");
    }
    u.go = want;

    // ---- drive
    bool wrote = false, engine = false;
    if (seated || other || !mine) u.holdRoll = false;
    if (checking) {
        Out o; u.parked = false; u.holdRoll = true; u.still = 0; int r = Prove(u, in, o); Write(u, row, o); wrote = engine = true;
        if (r < 0) { u.failed = true; u.own = false; u.step = u.stepT = u.way = 0; ml->Log(MOD, "%s: controls check failed: %s. It does not work here", u.name.c_str(), u.problem.c_str()); ml->Toast(("Steady Loader stopped: " + u.problem).c_str()); }
    } else if (want) {
        u.parked = false; u.holdRoll = true; u.still = 0; u.leftAt = in.org; u.leftH = in.h;
        if (u.ordered) u.link.TruckPlans(u.name.c_str(), [&](const FleetPlanPt* q, int n) { std::vector<V2> w; for (int i = 0; i < n; i++) if (q[i].t < 12) w.push_back(V2{q[i].x, q[i].z}); if (!w.empty()) in.passing.push_back(w); });
        // the way the trucks come in to the load place, and a truck that waits for this loader: it keeps off the one and makes way for
        // the other (a board without FleetBoardLoadWay: the truck's body on the order's load place, a little before and behind it)
        if (u.ordered) { FleetLoadWay lw;
            if (u.link.LoadWay(u.name.c_str(), &lw)) {
                for (int i = 0; i < lw.count; i++) if (std::isfinite(lw.pts[i].x) && std::isfinite(lw.pts[i].z)) in.way.push_back(V2{lw.pts[i].x, lw.pts[i].z});
                if (lw.half_width > 0.5f && lw.half_width < 4) in.wayHalf = lw.half_width;
                if (lw.waiter[0] && lw.waited > 0) { in.waiter = lw.waiter; in.waited = lw.waited; for (int i = 0; i < lw.waiter_count; i++) if (std::isfinite(lw.waiter_pts[i].x) && std::isfinite(lw.waiter_pts[i].z)) in.waiterWay.push_back(V2{lw.waiter_pts[i].x, lw.waiter_pts[i].z}); }
            } else if (o.load_x != 0 || o.load_z != 0) { V2 lp{o.load_x, o.load_z}; for (double k = 8; k >= -18; k -= 2) in.way.push_back(lp + Dir(o.load_heading) * k); }
        }
        // the face goes back as it is dug: the dig place follows it (core.h FollowFace). With a board the board moves its place and
        // says where it is now, and that is the order from then on (no new dig place: it goes on); on its own keys it simply moves
        u.core.mayAdvance = [&u](double by) {
            if (!u.ordered) return true;
            double x = 0, z = 0; if (!u.link.DigAdvance(u.name.c_str(), by, &x, &z)) return false;
            u.ox = x; u.oz = z; if (u.hasGy && u.onGrade) u.gy += u.gs * by;   // (the grade at the place goes along its slope with it: the board's next order is not read as a new dig place)
            ml->Log(MOD, "%s: its dig place moves %.1f m along its line, to %.1f, %.1f", u.name.c_str(), by, x, z); return true;
        };
        const double c0 = WallMs(); Out out = u.core.Tick(in); costCore.Add(WallMs() - c0); u.core.mayAdvance = nullptr;
        // waiting for a truck, standing still, its bucket and arm held: after 4 s its controls are left alone and its engine is let
        // stop, so the game can put it to sleep (a held machine stays awake at about 1 ms a step); anything it does next wakes it
        const bool rests = u.core.state == WAIT && fabs(in.v) < 0.05 && fabs(out.drive) < 1e-3 && fabs(out.lift) < 0.05 && fabs(out.tilt) < 0.05 && out.brake >= 0.5;
        u.restN = rests ? u.restN + 1 : 0;
        if (u.restN <= 240) { Write(u, row, out); wrote = engine = true; }
        else { wrote = true; if (u.restN == 241) LetGo(u, row); if (u.restN == 241) ml->Log(MOD, "%s: waits for a truck, standing still: let rest", u.name.c_str()); }
        if (u.ordered && ++u.planTick % 10 == 0) {   // its way, for the board's trucks to keep out of (six times a second)
            std::vector<V2> way; u.core.Planned(way); std::vector<double> xz; for (V2 q : way) { xz.push_back(q.x); xz.push_back(q.z); }
            u.link.PutPlan(u.name.c_str(), xz.data(), (int)way.size(), u.mod ? M.WIDE + 0.5 : 2.0, u.ox, u.oz, u.mod ? 9 + M.ROUND - 5.7 : 9);
        }
        if (out.honk) {                                           // loaded, and the bucket is clear of it
            std::string t = u.NameOfTruck(u.core.doneTruck); ml->Log(MOD, "%s: %s is full", u.name.c_str(), t.c_str());
            if (u.ordered) u.link.Done(t.c_str()); else ml->Toast(("Steady Loader: " + t + " is full").c_str());
        }
        if (u.core.state == OFF) {
            u.go = false;
            if (u.ordered && u.core.why == "no material found along the dig line" && u.rescans++ < 3) u.core.dig.set = false;   // the pile's foot has moved: look for it again
            else { u.failed = u.coreFail = true; u.own = false; u.problem = u.core.why; }
        } else if (u.core.state == WAIT) u.rescans = 0;
    } else if (!seated && !other && mine && !u.parked && (!u.mod || u.row[1]) && (u.core.state != OFF || u.writing)) {
        // told to wait, stopped or lost: brake until it stands with the bucket carried
        Out out; if (ok) out = u.core.Stand(in); else out.brake = 1;
        if (lost || !canStart) out.lift = out.tilt = 0;
        u.still = (ok && fabs(in.v) < 0.05 && fabs(out.lift) < 0.05 && fabs(out.tilt) < 0.05) || (u.mod && !ok) ? u.still + 1 : 0;   // (a mod's loader with no bucket on: braked, and then let go)
        Write(u, row, out); wrote = true; engine = out.lift != 0 || out.tilt != 0;
        if (u.still > 120 && (!active || (u.mod && !ok))) { u.parked = true; LetGo(u, row); }            // no job runs it: let go
    }
    if (u.parked && ok && !seated && !other && mine && fabs(in.v) > 0.1) { u.parked = false; u.still = 0; u.writing = wrote = true; }   // it rolls: hold it again
    if (!wrote) u.writing = false;
    if (engine) { run.push_back(u.idx); runSite = site; }

    // ---- what the board shows
    if (u.ordered && ++u.sayT >= 10) {
        u.sayT = 0; St s = u.core.state;
        std::string say = u.stopped ? "stopped with its own key" : u.failed ? "stopped" : seated ? "you are in it" : lost ? "waits: it cannot tell where you stand" : !canStart || !ok ? "cannot work"
                        : other ? "something else drives it" : !active ? "standing by" : checking ? (u.waitsClear ? "waits: stand 8 m clear, it checks its controls first" : "checking its controls") : u.core.held ? "waits: somebody or something is in the way" : s == OFF ? "starting" : u.core.WaitsForRoom() && (s == TO_DIG || s == TO_TRUCK) ? "waits for room: a machine stands too close" : Name(s);
        std::string pb = u.stopped ? "pause and resume its job, or press " + Key("start or stop") + ", to go on" : u.failed ? u.problem + " (pause and resume the job to try again)"
                       : !ok ? bad : !canStart ? "this game did not let the mod at its engine" : s == WAIT && !u.core.held ? u.veto : "";
        bool beside = s == TO_TRUCK || s == DUMP || s == LEAVE; std::string t = beside && u.core.loadTruck >= 0 ? u.NameOfTruck(u.core.loadTruck) : "";
        u.link.Say(say.c_str(), ok ? in.kg : 0, t.c_str(), t.empty() ? 0 : u.core.bucketsIn, pb.c_str());
    }
}

#include "digger_glue.inl"

void StopAll() {
    bool any = false;
    for (auto& k : units) { Unit& u = *k.second; any |= u.go || u.own || u.ordered; u.stopped = true; u.own = false; Halt(u, "stopped by you"); }
    any |= StopDiggers();   // excavators (digger_glue.inl): their next step lets every lever go
    if (any) ml->Toast("Steady Loader: stopped");
}

void Keys(const Scene& sc, bool lost, bool kStop, bool kGo, bool kSet) {               // stop is read first and wins
    bool working = false; for (auto& k : units) working |= k.second->go || k.second->own;
    if (kStop || (kGo && working)) { StopAll(); return; }          // at work: either key stops it, wherever you are
    if (!kGo && !kSet) return;
    Unit* u = nullptr; double best = 20;
    for (auto& t : sc.loaders) {
        double d = lost ? 99 : t.idx == sc.seat ? 0 : sc.onFoot ? hypot(t.p.x - sc.me.x, t.p.z - sc.me.z) : 99;
        if (d < best) { best = d; u = units[t.name].get(); }
    }
    if (!u) { ml->Toast("Steady Loader: sit in a wheel loader, or stand within 20 m of one"); return; }
    FleetLoaderOrder o{}; bool ordered = u->link.Order(u->name.c_str(), &o);
    if (kSet) {
        In in; std::string bad;
        if (ordered) ml->Toast("Steady Loader: Fleet Board says where this one digs");
        else if (!ReadLoader(*u, in, bad)) ml->Toast(("Steady Loader: " + bad).c_str());
        else {
            speaking = u->name; u->core.Stop("a new dig place"); u->core.dig = Core::Mark(in);
            ml->Log(MOD, "%s: dig place set at %.1f, %.1f", u->name.c_str(), u->core.dig.p.x, u->core.dig.p.z);
            ml->Toast(("Steady Loader: dig place set. " + Key("start or stop") + " starts it").c_str());
        }
        return;
    }
    u->stopped = u->failed = false; u->problem.clear(); u->rescans = 0; Config(*u);
    if (ordered) ml->Toast(o.active ? "Steady Loader: works for Fleet Board again" : "Steady Loader: start its job in Fleet Board");
    else if (!canStart) ml->Toast("Steady Loader cannot run a loader in this game (see mods\\modloader.log)");
    else if (!u->core.dig.set) ml->Toast(("Steady Loader: put the bucket at the pile's foot, facing in, and press " + Key("set the dig place")).c_str());
    else { u->own = true; u->waitOut = u->idx == sc.seat; ml->Toast(u->waitOut ? "Steady Loader: get out and stand clear, then it starts" : "Steady Loader: starts. Stand clear"); }
}

void TickSite(uintptr_t site) {
    if (!site || !B) return;
    if (site != lastSite) { lastSite = site; units.clear(); figures.clear(); still.clear(); modTrucks.clear(); modLoaders.clear(); run.clear(); runSite = 0; saidLost = false; diggers.clear(); digSeen.clear(); }
    digNow.clear(); pinned.clear(); siteTick++; M = Machine();
    uintptr_t b = 0, e = 0, cb = 0, ce = 0;
    if (!ListAt2(site + B->machines, 8, b, e) || e < b || (e - b) / 8 > 5000) return;
    ListAt2(site + B->controls, B->row, cb, ce);
    size_t n = (size_t)(e - b) / 8, nctl = ce > cb ? (size_t)(ce - cb) / B->row : 0;

    // playing with others: whose game runs each machine, from the game's own list right behind the local player's number (the game's
    // own test before it writes a machine's controls is owners[machine] == player). A loader that does not know this build cannot say
    // (it answers -2). A list that is not one entry a machine is not what we think it is: then nothing is known
    int myPlayer = 0; bool session = false; if (ml->version >= 5 && ml->Session) { int p = 0; if (ml->Session(&p)) { myPlayer = p; session = true; } }
    uintptr_t ob = 0, oe = 0; const bool ownersOk = ListAt2(site + B->player + 4, 4, ob, oe) && oe > ob && (oe - ob) == n * 4;
    // a loader that does not know this build (2.4.0 on 8bc760ee0dcf) says "no session" in one: then the game's own numbers say. This
    // game's player number not 0 (a guest), or another player's game running anything (a guest's runs at least their figure)
    const bool loaderSays = session;
    if (!session && ownersOk) {
        int p = RdOr<int>(site + B->player, 0); bool other = p > 0 && p < 256;
        for (size_t i = 0; i < n && !other; i++) { int o = RdOr<int>(ob + 4 * i, 0); other = o > 0 && o < 256; }
        if (other) { session = true; myPlayer = p > 0 && p < 256 ? p : 0; }
    }
    static bool saidSession = false;
    if (session && !saidSession) { saidSession = true; ml->Log(MOD, "multiplayer: you are %s (player %d)%s", myPlayer ? "a guest" : "the host", myPlayer, loaderSays ? "" : ", told by the game's own list of who runs each machine (the mod loader does not know this build)"); }
    if (!session) saidSession = false;
    const bool simOk = loaderSays && ml->version >= 5 && ml->Simulator;   // the loader's per-machine answer, only where it knows the build
    bool owners = session && ownersOk;
    auto ownerOf = [&](size_t i, uintptr_t m) {   // -1: not known
        int o = owners ? RdOr<int>(ob + 4 * i, -1) : -1, l = simOk ? ml->Simulator(site, m) : -1; if (o > 255) o = -1;
        return o < 0 ? (l < 0 ? -1 : l) : l >= 0 && l != o ? -1 : o;   // both known: they must agree
    };

    bool kStop = ml->KeyPressed(MOD, "stop") != 0, kGo = ml->KeyPressed(MOD, "start or stop") != 0, kSet = ml->KeyPressed(MOD, "set the dig place") != 0;
    bool needFull = kStop || kGo || kSet || DiggersBusy();
    if (!needFull) {
        FleetLoaderOrder tmp{};
        for (auto& kv : units) {
            Unit& u = *kv.second;
            if (u.own || u.ordered || u.writing || u.core.state != OFF || u.holdRoll || (u.lastMine && u.link.Order(u.name.c_str(), &tmp))) { needFull = true; break; }
        }
    }

    static Scene sc;
    sc.loaders.clear(); sc.others.clear(); sc.haulers.clear(); sc.people.clear();
    sc.seat = RdOr<int>(site + B->seat, -1);
    int64_t me = RdOr<int64_t>(site + B->figures, -1); if (me >= 0) me += RdOr<int>(site + B->player, 0);
    sc.onFoot = sc.seat < 0 || sc.seat == me; sc.placed = false; sc.me = {};
    const int64_t figs = RdOr<int64_t>(site + B->figures, -1);
    // the other players who drive a machine now (its game is theirs): each one's figure only marks where they got in
    std::set<int> driving;
    if (session && myPlayer == 0) for (size_t i = 0; i < n; i++) {
        uintptr_t m = 0; if (!Rd(b + 8 * i, m) || !m) continue;
        std::string nm = NameOf(m); if (nm.empty() || Begins(nm, "walker")) continue;
        int who = ownerOf(i, m); if (who > 0) driving.insert(who);
    }

    auto scanNonLoader = [&](size_t i, uintptr_t m, const std::string& nm) {
        alignas(32) double at[4] = {}; if (!CallPos(m, at) || !std::isfinite(at[0]) || !std::isfinite(at[2])) return;
        Thing t{nm, m, (int)i, {at[0], at[2]}};
        if (!modLoaders.empty() && B->dataVtable()) if (uintptr_t on = PinnedTo(m, exeBase + B->dataVtable())) if (auto l = modLoaders.find(on); l != modLoaders.end() && l->second.ok) { pinned[on] = m; t.on = on; sc.others.push_back(t); return; }
        HaulerSeen h; h.name = nm; if (IsStock(nm, "hauler") && ReadHauler(m, h.k, h.st)) { sc.haulers.push_back(h); return; }
        if (ReadModHauler(m, nm, h.k, h.st)) { sc.haulers.push_back(h); return; }
        sc.others.push_back(t);
    };

    for (size_t i = 0; i < n; i++) {
        uintptr_t m = 0; if (!Rd(b + 8 * i, m) || !m) continue;
        std::string nm = NameOf(m); if (nm.empty()) continue;
        if (Begins(nm, "walker")) {
            double c[3];
            if (!ReadRaw(m + B->figurePos, c, 24) || !std::isfinite(c[0]) || !std::isfinite(c[2]) || fabs(c[0]) > 1e5 || fabs(c[2]) > 1e5 || (c[0] == 0 && c[2] == 0)) continue;
            V2 p{c[0], c[2]};
            if ((int64_t)i == me) { if (sc.onFoot) { sc.people.push_back(p); sc.placed = true; sc.me = p; } continue; }
            Figure& f = figures.emplace(m, Figure{p.x, p.z, false}).first->second;
            if (Dist2(p, {f.x, f.z}) > 0.25) f.moved = true;              // a figure nobody uses never moves
            int64_t k = figs >= 0 ? (int64_t)i - figs : -1;              // its player drives a machine: nobody stands there, unless it moves
            if (k > 0 && k < 256 && driving.count((int)k)) {
                if (!f.seated) { f.seated = true; f.sx = p.x; f.sz = p.z; }
                if (Dist2(p, {f.sx, f.sz}) < 0.25) continue;
            } else f.seated = false;
            int who = session ? ownerOf(i, m) : -1;                       // (but one that another player's game runs is a person, standing still or not)
            if (f.moved || (session && who != myPlayer && who >= 0)) sc.people.push_back(p);
            continue;
        }
        if (SeeDigger(i, m, nm, !session || ownerOf(i, m) == myPlayer)) continue;   // an excavator (digger_glue.inl)
        const bool stock = IsStock(nm, "large_loader");
        if (stock || ModLoaderAt(m, nm)) {
            bool mine = !session || ownerOf(i, m) == myPlayer;
            auto& u = units[nm];
            bool isNew = !u;
            if (isNew) { u = std::make_unique<Unit>(); u->name = nm; u->mod = !stock; Config(*u); }
            bool gained = !isNew && !u->lastMine && mine;
            u->m = m; u->idx = (int)i; u->lastMine = mine;
            if (!needFull && mine && (isNew || gained)) {
                FleetLoaderOrder tmp{};
                if (u->link.Order(nm.c_str(), &tmp)) {
                    needFull = true;
                    size_t kept = 0;
                    for (size_t k = 0; k < sc.loaders.size(); k++) {
                        alignas(32) double prev[4] = {};
                        if (CallPos(sc.loaders[k].m, prev) && std::isfinite(prev[0]) && std::isfinite(prev[2])) {
                            sc.loaders[k].p = {prev[0], prev[2]};
                            sc.loaders[kept++] = std::move(sc.loaders[k]);
                        }
                    }
                    sc.loaders.resize(kept);
                    for (size_t j = 0; j < i; j++) {
                        uintptr_t mj = 0; if (!Rd(b + 8 * j, mj) || !mj) continue;
                        std::string nj = NameOf(mj); if (nj.empty() || Begins(nj, "walker") || IsStock(nj, "large_loader") || ModLoaderAt(mj, nj)) continue;
                        scanNonLoader(j, mj, nj);
                    }
                }
            }
            if (!needFull) { sc.loaders.push_back({nm, m, (int)i, {}}); continue; }
            alignas(32) double at[4] = {}; if (!CallPos(m, at) || !std::isfinite(at[0]) || !std::isfinite(at[2])) continue;
            sc.loaders.push_back({nm, m, (int)i, {at[0], at[2]}});
            continue;
        }
        if (!needFull) continue;
        scanNonLoader(i, m, nm);
    }

    for (auto it = units.begin(); it != units.end();) { bool here = false; for (auto& t : sc.loaders) here |= t.name == it->first; it = here ? std::next(it) : units.erase(it); }
    if (!needFull) return;

    if (sc.onFoot && !sc.placed) {       // (PlayerPos answers 0, 0, 0 on foot in this build: then it says nothing)
        double x[3] = {};
        if (!ownTick && ml->PlayerPos(site, x) && (x[0] != 0 || x[2] != 0)) { sc.people.push_back({x[0], x[2]}); sc.placed = true; sc.me = {x[0], x[2]}; }
    }
    bool lost = sc.onFoot && !sc.placed;
    if (lost && !saidLost) ml->Log(MOD, "cannot tell where you stand: loaders do not move");
    saidLost = lost;

    Keys(sc, lost, kStop, kGo, kSet);
    for (auto& t : sc.loaders) {
        if ((size_t)t.idx >= nctl) continue;
        bool mine = !session || ownerOf((size_t)t.idx, t.m) == myPlayer;
        TickUnit(*units[t.name], site, sc, cb + B->row * (size_t)t.idx, mine, lost);
    }
    M = Machine();
    TickDiggers(site, sc, cb, nctl, lost);
}
void OnTick(uintptr_t site) {
    const double t0 = WallMs(); TickSite(site); costTick.Add(WallMs() - t0);
    if (++costTicks < 3600) return;
    if (ml) ml->Log(MOD, "cost: %d ticks, ms avg/max: whole tick %.2f/%.2f, a working loader's step %.2f/%.2f over %d steps (its way search takes at most 1.5 ms of a tick)", costTicks, costTick.Avg(), costTick.max, costCore.Avg(), costCore.max, costCore.n);
    costTick = costCore = Cost(); costTicks = 0;
}

// ---- the step without the loader's help, as Fleet Board does it: a loader older than the game gives no events on it, but its
// HookCall works on any build and chains mods. These are the two calls the loader's own tick uses.
StepPart origTick[2] = {};
void GuardedTick(uintptr_t site) {
    if (!ownTick || broken) return;
    __try { OnTick(site); }
    __except (EXCEPTION_EXECUTE_HANDLER) { broken = true; run.clear(); ml->Log(MOD, "a fault in its step: it is off until the game is started again"); }
}
void Tick0(uintptr_t site) { GuardedTick(site); origTick[0](site); }
void Tick1(uintptr_t site) { GuardedTick(site); origTick[1](site); }
bool HookTick() {
    if (!B->tickFn || !ml->HookCall) return false;
    StepPart mine[2] = {&Tick0, &Tick1};
    for (int i = 0; i < 2; i++) if (!ml->HookCall(MOD, B->tickCall[i], B->tickFn, (void*)mine[i], (void**)&origTick[i]) || !origTick[i]) return false;
    return ownTick = true;
}
}  // namespace

BOOL WINAPI DllMain(HINSTANCE self, DWORD why, LPVOID) {
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(self);
    ml = MLBind(); if (!ml) return TRUE;             // no mod loader: do nothing
    exeBase = ml->game ? (uintptr_t)ml->game : (uintptr_t)GetModuleHandleA(nullptr);
    if (exeBase) {
        auto dos = (IMAGE_DOS_HEADER*)exeBase;
        if (dos->e_magic == IMAGE_DOS_SIGNATURE && dos->e_lfanew > 0 && dos->e_lfanew < 0x1000) {
            auto nt = (IMAGE_NT_HEADERS64*)(exeBase + dos->e_lfanew);
            if (nt->Signature == IMAGE_NT_SIGNATURE && nt->OptionalHeader.SizeOfImage > 0x1000) {
                imageLo = exeBase; imageHi = exeBase + nt->OptionalHeader.SizeOfImage;
            }
        }
    }
    B = ml->version >= 3 ? FindBuild(ml->game_id) : nullptr; if (B) SetModLayout(B->id);
    if (!B) { ml->Log(MOD, "game build %s is not one this version knows: it does nothing", ml->version >= 3 && ml->game_id ? ml->game_id : "?"); return TRUE; }
    canStart = ml->HookCall && ml->HookCall(MOD, B->resetCall, B->resetFn, (void*)&AfterReset, (void**)&origReset) && origReset;
    if (!canStart) ml->Log(MOD, "could not hook the step at exe+0x%X: an empty loader's engine stays off, so it does nothing", B->resetCall);
    if (!ml->Subscribe(MOD, ML_TICK, (void*)&OnTick)) {
        if (HookTick()) ml->Log(MOD, "the loader gives no tick event on this build of the game: it hooked the step itself");
        else ml->Log(MOD, "could not get the tick event: it does nothing");
    }
    return TRUE;
}
