// Steady Loader: every number that belongs to one build of the game, in one table, chosen by the loader's game_id.
// A build that is not here, or whose row has a gap (a 0 where a number is needed), gets nothing: no hook, no tick, no writes.
// To add a build: copy a row, fill in EVERY number from that build, and check them in that game before trusting them.
#pragma once
#include <cstdint>
#include <cstring>

// The game's lists, read as {first item, end}. Builds up to 6b14b4017d86 keep MSVC's vector, {first, end, capacity};
// 8bc760ee0dcf on keep {first, count, capacity}. A count is far below any address, so v[1] under v[0] is a count:
// ListEnds turns it into the end, and leaves an end as it is. stride: an item's size, in bytes.
inline void ListEnds(uint64_t v[2], uint64_t stride) { if (v[1] < v[0]) v[1] = v[0] + v[1] * stride; }

struct Build {
    const char* id;                                        // the 12 digits the game's main menu shows
    // the site
    uintptr_t machines, controls, seat, player, figures;   // machine list, control rows, seat index, player number, first figure
    uintptr_t runFlags;                                    // one byte a machine: "runs with nobody in it"
    uintptr_t grid, gridW, gridH, gridCell, gridOx, gridOz, gridSurface;   // the ground (the rest are inside the grid)
    uintptr_t row;                                         // bytes from one machine's control row to the next
    // inside a control row (drive is at its start, +0)
    uintptr_t steer, lift, tilt, brake;
    // a machine
    int posSlot;                                           // the virtual function that answers its place
    uintptr_t figurePos;
    uintptr_t loaderFront, loaderRear, loaderBucket, loaderKg, loaderSpeed;
    uintptr_t haulerFront, haulerRear, haulerBody;
    // the step's one call of the function that resets the run flags
    uint32_t resetCall, resetFn;
    // the two calls in that step where a mod loader gives ML_TICK, and what they call; 0: every loader that runs this mod gives the tick there
    uint32_t tickCall[2], tickFn;

    uintptr_t haulerKg() const { return !strcmp(id, "25c710534b58") ? 0x13AC : !strcmp(id, "6b14b4017d86") ? 0x13EC : !strcmp(id, "8bc760ee0dcf") ? 0x140C : 0; }   // a hauler's load, kg, as in Fleet Board's builds.h (0: not known in that build)
    bool Complete() const {
        for (uintptr_t v : {machines, controls, seat, player, figures, runFlags, grid, gridW, gridH, gridCell, gridOx, gridOz, gridSurface, row, steer, lift, tilt, brake,
                            (uintptr_t)posSlot, figurePos, loaderFront, loaderRear, loaderBucket, loaderKg, loaderSpeed, haulerFront, haulerRear, haulerBody, (uintptr_t)resetCall, (uintptr_t)resetFn})
            if (!v) return false;
        return true;
    }
    uintptr_t dataVtable() const { return !strcmp(id, "25c710534b58") ? 0x1E434E0 : !strcmp(id, "6b14b4017d86") ? 0x1F3F690 : !strcmp(id, "8bc760ee0dcf") ? 0x1F3F870 : 0; }   // the class of machines that mods bring (0: not known in that build)
};

inline const Build BUILDS[] = {
    {"5c25db8fe242",
     0x15770, 0x15978, 0x15B5C, 0x15C14, 0x156A0, 0x15E60,
     0x3990, 0x9C, 0xA0, 0xAC, 0xBC, 0xC0, 0x118, 0xE4,
     0x4, 0x8, 0xC, 0x10,
     23, 0x10A0,
     0x1100, 0x1160, 0x1040, 0x1280, 0x6AC,
     0x1280, 0x12E0, 0x11A0,
     0x10F57E9, 0xEE84C0, {0, 0}, 0},
    // Steam build 27345207, 13 December 2026. The lift, tilt and steer inputs were read from the code only: which way each moves
    // the machine is checked on the machine itself before it works (game.cpp, Prove).
    {"3c3449b46d64",
     0x15110, 0x15308, 0x154EC, 0x155B4, 0x15040, 0x15800,
     0x3990, 0xB4, 0xB8, 0xC4, 0xD4, 0xD8, 0x130, 0xE4,
     0x4, 0x8, 0xC, 0x10,
     28, 0x10C0,
     0x11E0, 0x1240, 0x1060, 0x1048, 0x6AC,
     0x12A0, 0x1300, 0x11C0,
     0x116010D, 0xF517C0, {0xF518D9, 0xF53BA0}, 0xCDD070},
    // Steam build 27366926: 31574 of 31600 functions word for word as in the build above, every number in them too; only code moved
    {"25c710534b58",
     0x15110, 0x15308, 0x154EC, 0x155B4, 0x15040, 0x15800,
     0x3990, 0xB4, 0xB8, 0xC4, 0xD4, 0xD8, 0x130, 0xE4,
     0x4, 0x8, 0xC, 0x10,
     28, 0x10C0,
     0x11E0, 0x1240, 0x1060, 0x1048, 0x6AC,
     0x12A0, 0x1300, 0x11C0,
     0x116014D, 0xF51800, {0xF51919, 0xF53BE0}, 0xCDD0B0},
    // staging, 19 December 2026: paired from 25c710534b58's code; the loader's own step pairs 100%, so its inputs are as before.
    // The ground inside its grid moved (-18, heights -10): see Fleet Board's builds.h
    {"6b14b4017d86",
     0x154A0, 0x15698, 0x1589C, 0x15954, 0x153D0, 0x15BA0,
     0x39F0, 0x9C, 0xA0, 0xAC, 0xBC, 0xC0, 0x120, 0xE4,
     0x4, 0x8, 0xC, 0x10,
     30, 0x1120,
     0x1220, 0x1280, 0x10A0, 0x1088, 0x6DC,
     0x12E0, 0x1340, 0x1200,
     0x1219590, 0xFED680, {0xFED7A4, 0xFEFDD9}, 0xD60830},
    {"8bc760ee0dcf",   // staging, 19 Dec afternoon: see Fleet Board's builds.h
     0x15760, 0x15958, 0x15B5C, 0x15C14, 0x15690, 0x15E60,
     0x3978, 0x9C, 0xA0, 0xAC, 0xBC, 0xC0, 0x120, 0xE4,
     0x4, 0x8, 0xC, 0x10,
     30, 0x1140,
     0x1240, 0x12A0, 0x10C0, 0x10A8, 0x6DC, 0x1300, 0x1360, 0x1220,
     0x11B3F88, 0xFAC0E0, {0xFAC204, 0xFAED43}, 0xD3DD70},
};

inline const Build* FindBuild(const char* id) {
    if (id) for (const Build& b : BUILDS) if (!strcmp(b.id, id)) return b.Complete() ? &b : nullptr;
    return nullptr;
}
