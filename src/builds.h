// Fleet Board: where each build of Dirt Town keeps what the board reads. One row for each build, chosen by the loader's
// game_id. A build that is not here gets no row: the board then reads and hooks nothing and shows no machines.
// How every number was found and checked: NEWBUILD.md. Never add a row by guessing: a wrong one moves the wrong thing.
#pragma once
#include <cstdint>
#include <cstring>

namespace fb {
struct Frames { uint32_t front, rear; };   // of a machine: a pose is 3 rows of float4 with the place, 3 doubles, 0x40 further on
struct Build {
    const char* id;
    // in the site
    uint32_t machines, ctl, seat, player, figures, tick, run, asleep;
    // in a machine
    int posSlot;                                                    // its vtable's "where are you"
    uint32_t rpm, engineState, engineWanted, parkReleased;          // only read, for the log
    uint32_t loaderKg, haulerBody, figurePos;
    uint32_t dataVtable() const { return !strcmp(id, "25c710534b58") ? 0x1E434E0 : 0; }   // the class of machines that mods bring (0: not known in that build)
    uint32_t haulerKg() const { return tick == 0x16D44 ? 0x13AC : 0; }   // a hauler's load, kg (0: not known in that build)
    // a mod's truck (mod_load.h): in the machine its container's number (an int, -1: none) and, right behind it, what the game says it
    // carries, kg (a float: the same figure the game puts in its own hauler at haulerKg, written by the same code); in its record
    // whether its file has a [[container]] (a byte). kg 0: not known in that build
    struct ModLoad { uint32_t number, kg, has; };
    ModLoad modLoad() const { return !strcmp(id, "25c710534b58") ? ModLoad{0x1458, 0x145C, 0x6F0} : ModLoad{0, 0, 0}; }
    Frames largeLoader, hauler, compactor, truck, hooklift, dozer;
    // in the game's code: the step's one call of the function that resets `run`, and that function
    uint32_t resetCall, resetFn;
    // the two calls in that step where a mod loader gives ML_TICK, and the function they call. 0: not needed, every loader
    // that runs this mod gives the tick on that build.
    uint32_t tickCall[2], tickFn;
    // the ground (survey.cpp): the grid in the site; the rest of these within the grid
    uint32_t grid, gW, gH, gCell, gOX, gOZ, gCells, gSurface, gWater;
    uint32_t materials, sticks, trees;                              // in the site
};
inline constexpr Build BUILDS[] = {
    {   // game 0.2.0, staging 10 December 2026
        "5c25db8fe242",
        0x15770, 0x15978, 0x15B5C, 0x15C14, 0x156A0, 0x173A4, 0x15E60, 0x24D80,
        23, 0xC8C, 0xC90, 0xC91, 0x5B9, 0x1280, 0x11A0, 0x10A0,
        {0x1100, 0x1160}, {0x1280, 0x12E0}, {0x1020, 0x1080}, {0x1040, 0}, {0x1000, 0}, {0x1380, 0},
        0x10F57E9, 0xEE84C0,
        {0, 0}, 0,
        0x3990, 0x9C, 0xA0, 0xAC, 0xBC, 0xC0, 0xE8, 0x118, 0x1A0, 0x31D8, 0x1610, 0x10AE8,
    },
    {   // game 0.2.0, Steam build 27345207, 13 December 2026
        "3c3449b46d64",
        0x15110, 0x15308, 0x154EC, 0x155B4, 0x15040, 0x16D44, 0x15800, 0x240A0,
        28, 0xCA0, 0xCA4, 0xCA5, 0x5B9, 0x1048, 0x11C0, 0x10C0,
        {0x11E0, 0x1240}, {0x12A0, 0x1300}, {0x1040, 0x10A0}, {0x1040, 0}, {0x1020, 0}, {0x1400, 0},
        0x116010D, 0xF517C0,
        {0xF518D9, 0xF53BA0}, 0xCDD070,
        0x3990, 0xB4, 0xB8, 0xC4, 0xD4, 0xD8, 0x100, 0x130, 0x1B8, 0x31D8, 0x1610, 0x10488,
    },
    {   // game 0.2.0, Steam build 27366926, 13 December 2026
        "25c710534b58",
        0x15110, 0x15308, 0x154EC, 0x155B4, 0x15040, 0x16D44, 0x15800, 0x240A0,
        28, 0xCA0, 0xCA4, 0xCA5, 0x5B9, 0x1048, 0x11C0, 0x10C0,
        {0x11E0, 0x1240}, {0x12A0, 0x1300}, {0x1040, 0x10A0}, {0x1040, 0}, {0x1020, 0}, {0x1400, 0},
        0x116014D, 0xF51800,
        {0xF51919, 0xF53BE0}, 0xCDD0B0,
        0x3990, 0xB4, 0xB8, 0xC4, 0xD4, 0xD8, 0x100, 0x130, 0x1B8, 0x31D8, 0x1610, 0x10488,
    },
};
inline const Build* FindBuild(const char* id) {
    if (id) for (const Build& b : BUILDS) if (!strcmp(b.id, id)) return &b;
    return nullptr;
}
// Which player's game runs each machine: a list of int32, one a machine, right behind the local player's number on both builds.
// The game's own test before it writes a machine's controls (3c3449b46d64, exe+0x9159A0): owners[machine] == player.
inline constexpr uint32_t OWNERS_AFTER_PLAYER = 4;
inline const Build* build = nullptr;   // the running game's; set once, before anything reads the game
}  // namespace fb
