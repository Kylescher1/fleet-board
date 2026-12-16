// Fleet Board: what a mod's truck has in its body, kg, as the game itself holds it.
//
// The game's own hauler keeps its load in the machine (builds.h haulerKg). So does a mod's truck, elsewhere: each step the game works
// out what is in every container (its loose grains, what lies heaped in it by material and weight, what is on its way in) and hands
// the sum to the container's machine. Its own hauler puts it at haulerKg; a machine of the mods' class puts it right behind its
// container's number. Read off the game's code in build 25c710534b58 (the one routine that writes both, and the game's own state
// dump), from the game's file and not yet beside a running game: so a reading is not believed until it has been seen to change, as a
// truck's load does when it is loaded or tips. A number that stands still (a wrong place) is never believed, and the board tips that
// truck by time as it did before.
#pragma once
#include <algorithm>
#include <cmath>

namespace fb {
struct LoadGate {
    static constexpr double MOVED = 400, MOST = 3e5;   // kg: less of a change than this may be noise; more than this is no truck's load
    double lo = 0, hi = 0, last = 0; bool any = false, live = false, bad = false;
    static bool Sane(double kg) { return std::isfinite(kg) && kg > -50 && kg <= MOST; }   // (a sum of floats: an empty body may read a hair under 0)
    // one reading; true once it is believed. One reading that is no weight at all, and nothing read there is believed again
    bool See(double kg) {
        if (!Sane(kg)) { bad = true; live = false; return false; }
        if (bad) return false;
        kg = std::max(0.0, kg);
        if (!any) { lo = hi = kg; any = true; } else { lo = std::min(lo, kg); hi = std::max(hi, kg); }
        last = kg; if (hi - lo > MOVED) live = true;
        return live;
    }
};
}  // namespace fb
