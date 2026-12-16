// Fleet Board: what a mod's truck has in its body, kg, as the game itself holds it.
//
// The game's own hauler keeps its load in the machine (builds.h haulerKg). A mod's truck does not: its file's [[container]] row gets a
// number among the site's containers when it comes onto the site, and the site keeps one list of every container's load, a float of kg
// each. Read off the game's own state dump (its line "bed tip %.2f load_kg %.0f tailgate %s", which prints list[number] for a machine
// of the mods' class), in build 25c710534b58, from the game's file and not yet beside a running game: so a reading is not believed
// until it has been seen to change, as a truck's load does when it is loaded or tips. A number that stands still (a wrong place, a
// list of something else) is never believed, and the board tips that truck by time as it did before.
#pragma once
#include <algorithm>
#include <cmath>

namespace fb {
struct LoadGate {
    static constexpr double MOVED = 400, MOST = 3e5;   // kg: less of a change than this may be noise; more than this is no truck's load
    double lo = 0, hi = 0, last = 0; bool any = false, live = false, bad = false;
    static bool Sane(double kg) { return std::isfinite(kg) && kg >= 0 && kg <= MOST; }
    // one reading; true once it is believed. One reading that is no weight at all, and nothing read there is believed again
    bool See(double kg) {
        if (!Sane(kg)) { bad = true; live = false; return false; }
        if (bad) return false;
        if (!any) { lo = hi = kg; any = true; } else { lo = std::min(lo, kg); hi = std::max(hi, kg); }
        last = kg; if (hi - lo > MOVED) live = true;
        return live;
    }
};
}  // namespace fb
