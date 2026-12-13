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

class BoardLink {
public:
    // what the board wants of `loader`; false when the board is not there or has no job for it
    bool Order(const char* loader, FleetLoaderOrder* out) {
        if (!loader) return false;
        std::snprintf(name_, sizeof name_, "%s", loader);
        if (!Find()) return false;
        std::memset(out, 0, sizeof *out);
        return order_(loader, out) == 1 && out->version == FLEET_LINK_VERSION;
    }
    // true once each time the job changed (a new dig place, other trucks...): re-read the order then
    bool Changed(const FleetLoaderOrder& o) { bool c = !seen_ || o.order_version != lastVersion_; seen_ = true; lastVersion_ = o.order_version; return c; }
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
private:
    bool Find() {
        if (order_ && report_) return true;
        if (++tries_ % 120 != 1) return false;   // look again about every two seconds, not every tick
        HMODULE h = GetModuleHandleA("fleet_board.dll");
        if (!h) return false;
        order_ = (FleetBoardLoaderOrderFn)(void*)GetProcAddress(h, "FleetBoardLoaderOrder");
        report_ = (FleetBoardLoaderReportFn)(void*)GetProcAddress(h, "FleetBoardLoaderReport");
        return order_ && report_;
    }
    FleetBoardLoaderOrderFn order_ = nullptr; FleetBoardLoaderReportFn report_ = nullptr;
    char name_[48] = {}; unsigned tries_ = 0, lastVersion_ = 0; bool seen_ = false;
};
