// Steady Loader <-> Fleet Board: the loader mod's side of the link (fleet_link.h has the shared structs).
//
// Drop this file and fleet_link.h into steady_loader's source folder and #include "board_link.h". Nothing else is
// needed at build time: the board is found when the game runs (GetModuleHandleA), and when it is not installed every
// call here answers "no order" and Steady Loader runs from its own keys as before.
//
// Each tick (ML_TICK), for the loader Steady Loader drives:
//     static BoardLink link;
//     FleetLoaderOrder o;
//     if (link.Order("large_loader_2", &o)) {
//         if (link.Changed(o)) { ...take o.dig_x/z/heading (and grade) as the dig place, o.load_x/z/heading as where
//                                trucks stand; o.buckets_per_truck... }
//         if (!o.active)      { ...stand still, bucket carried... }
//         const FleetLoaderTruck* t = link.ReadyTruck(o);   // the truck to load now (standing, parked), or null
//         ...dig, and load t when there is one...
//         link.Say("loading", bucket_kg, t ? t->name : "", buckets_in_that_truck);   // whenever it changes, or every tick
//         when that truck has had o.buckets_per_truck buckets: link.Done(t->name);  (the board sends it to the dump)
//     }
// All calls come from the game's main thread.
#pragma once
#include "fleet_link.h"
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <algorithm>

class BoardLink {
public:
    // what the board wants of `loader`; false when the board is not there or has no job for it
    bool Order(const char* loader, FleetLoaderOrder* out) {
        if (!loader || !out) return false;
        std::snprintf(name_, sizeof name_, "%s", loader);
        if (!Find()) return false;
        std::memset(out, 0, sizeof *out);
        return order_(loader, out) == 1 && out->version == FLEET_LINK_VERSION;
    }
    // on grade (and the slope, m per m) for `loader`; false: dig as the ground lies (also with a board too old to say)
    bool Grade(const char* loader, double* slope) { *slope = 0; return grade_ && grade_(loader, slope) == 1 && std::isfinite(*slope); }
    // its plan for the board's trucks: the line its front will drive (at `speed` m/s), and the ground it digs on. A board too old
    // to take it: nothing happens
    void PutPlan(const char* loader, const double* xz, int n, double speed, double zx, double zz, double zr) {
        if (!put_ || !loader) return;
        FleetPlan p; std::memset(&p, 0, sizeof p); p.size = sizeof p; std::snprintf(p.name, sizeof p.name, "%s", loader); p.half_width = 1.6f;
        p.zone_x = (float)zx; p.zone_z = (float)zz; p.zone_r = (float)zr; double t = 0;
        for (int i = 0; i < n && p.count < FLEET_PLAN_PTS; i++) { if (i) t += std::hypot(xz[2 * i] - xz[2 * i - 2], xz[2 * i + 1] - xz[2 * i - 1]) / std::max(0.5, speed); p.pts[p.count++] = {(float)xz[2 * i], (float)xz[2 * i + 1], (float)t}; }
        put_(loader, &p);
    }
    // the board's trucks near it, the lines they will drive (x, z pairs); none from a board too old to tell
    template <class F> void TruckPlans(const char* loader, F each) {
        if (!get_ || !loader) return;
        for (int i = 0; i < 16; i++) {
            FleetPlan p; std::memset(&p, 0, sizeof p); p.size = sizeof p; if (get_(loader, i, &p) != 1) break;
            const int n = p.count < 0 ? 0 : p.count > FLEET_PLAN_PTS ? FLEET_PLAN_PTS : p.count; each(p.pts, n);
        }
    }
    // the way trucks drive in to its load place, and a truck that stands waiting for this loader (fleet_link.h FleetLoadWay); false
    // with a board too old to say
    bool LoadWay(const char* loader, FleetLoadWay* out) {
        if (!way_ || !loader || !out) return false; std::memset(out, 0, sizeof *out); out->size = sizeof *out;
        if (way_(loader, out) != 1 || out->version < 1) return false;
        out->count = std::max(0, std::min(out->count, FLEET_WAY_PTS)); out->waiter_count = std::max(0, std::min(out->waiter_count, FLEET_WAY_PTS)); out->waiter[sizeof out->waiter - 1] = 0; return true;
    }
    // keep-out zones drawn on the board's map (fleet_link.h FleetKeepOut): each(name, x, z, count) for every zone that is on.
    // Read again about once a second (and at once when asked with fresh); `seq` changes when they do. False with a board too old
    // to have them (or none there): then there are none
    template <class F> bool KeepOuts(unsigned& seq, F each) {
        seq = 0; if (!Find() || !ko_) return false;
        for (int i = 0; i < FLEET_KEEPOUT_MAX; i++) {
            FleetKeepOut k; std::memset(&k, 0, sizeof k); k.size = sizeof k; if (ko_(i, &k) != 1 || k.version < 1) break;
            const int n = k.count < 0 ? 0 : k.count > FLEET_KEEPOUT_PTS ? FLEET_KEEPOUT_PTS : k.count; k.name[sizeof k.name - 1] = 0; seq = k.seq;
            bool fine = n >= 3; for (int j = 0; j < n; j++) fine = fine && std::isfinite(k.x[j]) && std::isfinite(k.z[j]);
            if (fine) each(k.name, k.x, k.z, n);
        }
        return true;
    }
    // true once each time the job changed (a new dig place, other trucks...): re-read the order then
    bool Changed(const FleetLoaderOrder& o) {
        Slot* s = SlotFor(name_);
        bool c = !s->seen || o.order_version != s->lastVersion;
        s->seen = true; s->lastVersion = o.order_version;
        return c;
    }
    // the truck standing ready at the load place (the first, when there are several), or null
    static const FleetLoaderTruck* ReadyTruck(const FleetLoaderOrder& o) {
        for (int i = 0; i < o.truck_count && i < FLEET_MAX_TRUCKS; i++) if (o.trucks[i].ready) return &o.trucks[i];
        return nullptr;
    }
    // what the loader is doing, for the board's page ("digging", "turning to the truck", "full, waiting for a truck")
    void Say(const char* state, double bucketKg, const char* loading, int bucketsIn, const char* problem = "") {
        if (!Find() || !name_[0]) return;
        FleetLoaderReport r; std::memset(&r, 0, sizeof r); r.version = FLEET_LINK_VERSION;
        std::snprintf(r.state, sizeof r.state, "%s", state ? state : "");
        r.bucket_kg = bucketKg; r.buckets_in = bucketsIn;
        std::snprintf(r.loading, sizeof r.loading, "%s", loading ? loading : "");
        std::snprintf(r.problem, sizeof r.problem, "%s", problem ? problem : "");
        report_(name_, &r);
    }
    // that truck has had its last bucket: the board sends it on (once)
    void Done(const char* truck) {
        if (!Find() || !name_[0] || !truck) return;
        FleetLoaderReport r; std::memset(&r, 0, sizeof r); r.version = FLEET_LINK_VERSION;
        std::snprintf(r.state, sizeof r.state, "%s", "truck full");
        std::snprintf(r.done_truck, sizeof r.done_truck, "%s", truck);
        report_(name_, &r);
    }
    // the face has gone back: move the job's dig place `by` m along its heading. True: the board moved it, to x, z; false: it stays
    // (also with a board too old to move it: then the loader keeps the board's place too, so the two never part)
    bool DigAdvance(const char* loader, double by, double* x, double* z) { return Find() && adv_ && loader && adv_(loader, by, x, z) == 1 && std::isfinite(*x) && std::isfinite(*z); }
    // an excavator's setup as the board keeps it (fleet_link.h); false with a board too old to keep one
    bool DiggerGet(const char* machine, FleetDiggerSetup* out) {
        if (!Find() || !dget_ || !machine || !out) return false; std::memset(out, 0, sizeof *out);
        return dget_(machine, out) == 1 && out->version == FLEET_LINK_VERSION;
    }
    void DiggerPut(const char* machine, const FleetDiggerSetup& s) { if (Find() && dput_ && machine) dput_(machine, &s); }
private:
    bool Find() {
        if (order_ && report_) return true;
        if (++tries_ % 120 != 1) return false;   // look again about every two seconds, not every tick
        HMODULE h = GetModuleHandleA("fleet_board.dll");
        if (!h) return false;
        order_ = (FleetBoardLoaderOrderFn)(void*)GetProcAddress(h, "FleetBoardLoaderOrder");
        report_ = (FleetBoardLoaderReportFn)(void*)GetProcAddress(h, "FleetBoardLoaderReport");
        grade_ = (FleetBoardDigGradeFn)(void*)GetProcAddress(h, "FleetBoardDigGrade");   // newer boards only
        dget_ = (FleetBoardDiggerGetFn)(void*)GetProcAddress(h, "FleetBoardDiggerGet");    // (and these)
        dput_ = (FleetBoardDiggerPutFn)(void*)GetProcAddress(h, "FleetBoardDiggerPut");
        put_ = (FleetBoardPutPlanFn)(void*)GetProcAddress(h, "FleetBoardPutPlan");        // newer still: plans both ways
        get_ = (FleetBoardGetPlanFn)(void*)GetProcAddress(h, "FleetBoardGetPlan");
        way_ = (FleetBoardLoadWayFn)(void*)GetProcAddress(h, "FleetBoardLoadWay");       // newer still: the way in, and who waits
        adv_ = (FleetBoardDigAdvanceFn)(void*)GetProcAddress(h, "FleetBoardDigAdvance"); // newer still: the dig place follows the face
        ko_ = (FleetBoardKeepOutsFn)(void*)GetProcAddress(h, "FleetBoardKeepOuts");       // newer still: keep-out zones
        return order_ && report_;
    }
    struct Slot { char name[48] = {}; unsigned lastVersion = 0; bool seen = false; };
    Slot* SlotFor(const char* loader) {
        for (int i = 0; i < 4; i++) if (slots_[i].seen && std::strcmp(slots_[i].name, loader) == 0) return &slots_[i];
        for (int i = 0; i < 4; i++) if (!slots_[i].seen) { std::snprintf(slots_[i].name, sizeof slots_[i].name, "%s", loader); return &slots_[i]; }
        std::snprintf(slots_[0].name, sizeof slots_[0].name, "%s", loader); slots_[0].seen = false; return &slots_[0];
    }
    FleetBoardLoaderOrderFn order_ = nullptr; FleetBoardLoaderReportFn report_ = nullptr; FleetBoardDigGradeFn grade_ = nullptr; FleetBoardDiggerGetFn dget_ = nullptr; FleetBoardDiggerPutFn dput_ = nullptr;
    FleetBoardPutPlanFn put_ = nullptr; FleetBoardGetPlanFn get_ = nullptr; FleetBoardLoadWayFn way_ = nullptr; FleetBoardDigAdvanceFn adv_ = nullptr; FleetBoardKeepOutsFn ko_ = nullptr;
    char name_[48] = {}; unsigned tries_ = 0; Slot slots_[4];
};
