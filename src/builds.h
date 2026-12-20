// Fleet Board: where each build of Dirt Town keeps what the board reads. One row for each build, chosen by the loader's
// game_id. A build that is not here gets no row: the board then reads and hooks nothing and shows no machines.
// How every number was found and checked: NEWBUILD.md. Never add a row by guessing: a wrong one moves the wrong thing.
#pragma once
#include <cstdint>
#include <cstring>

// The game's lists, read as {first item, end}. Builds up to 6b14b4017d86 keep MSVC's vector, {first, end, capacity};
// 8bc760ee0dcf on keep {first, count, capacity}. A count is far below any address, so v[1] under v[0] is a count:
// ListEnds turns it into the end, and leaves an end as it is. stride: an item's size, in bytes.
inline void ListEnds(uint64_t v[2], uint64_t stride) { if (v[1] < v[0]) v[1] = v[0] + v[1] * stride; }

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
    uint32_t dataVtable() const { return !strcmp(id, "25c710534b58") ? 0x1E434E0 : !strcmp(id, "6b14b4017d86") ? 0x1F3F690 : !strcmp(id, "8bc760ee0dcf") ? 0x1F3F870 : 0; }   // the class of machines that mods bring (0: not known in that build)
    uint32_t haulerKg() const { return tick == 0x16D44 ? 0x13AC : tick == 0x171E4 ? 0x13EC : tick == 0x174BC ? 0x140C : 0; }   // a hauler's load, kg (0: not known in that build)
    // a mod's truck (mod_load.h): in the machine its container's number (an int, -1: none) and, right behind it, what the game says it
    // carries, kg (a float: the same figure the game puts in its own hauler at haulerKg, written by the same code); in its record
    // whether its file has a [[container]] (a byte). kg 0: not known in that build
    struct ModLoad { uint32_t number, kg, has; };
    ModLoad modLoad() const { return !strcmp(id, "25c710534b58") ? ModLoad{0x1458, 0x145C, 0x6F0} : !strcmp(id, "6b14b4017d86") ? ModLoad{0x1CC0, 0x1CC4, 0xA00} : !strcmp(id, "8bc760ee0dcf") ? ModLoad{0x1F00, 0x1F04, 0xBE0} : ModLoad{0, 0, 0}; }
    Frames largeLoader, hauler, compactor, truck, hooklift, dozer;
    // in the game's code: the step's one call of the function that resets `run`, and that function
    uint32_t resetCall, resetFn;
    // the two calls in that step where a mod loader gives ML_TICK, and the function they call. 0: not needed, every loader
    // that runs this mod gives the tick on that build.
    uint32_t tickCall[2], tickFn;
    // the ground (survey.cpp): the grid in the site; the rest of these within the grid
    uint32_t grid, gW, gH, gCell, gOX, gOZ, gCells, gSurface, gWater;
    uint32_t materials, sticks, trees;                              // in the site
    // a material's record in the site's list (survey.cpp): its size. The name ({char*, length}) at +0 and the price (float) at +C4
    // on every build; 6b14b4017d86 on made the record 8 bytes longer (the game's code steps it by 0x178 where 25c710534b58 used 0x170).
    uint32_t material;
};
inline constexpr Build BUILDS[] = {
    {   // game 0.2.0, staging 10 December 2026
        "5c25db8fe242",
        0x15770, 0x15978, 0x15B5C, 0x15C14, 0x156A0, 0x173A4, 0x15E60, 0x24D80,
        23, 0xC8C, 0xC90, 0xC91, 0x5B9, 0x1280, 0x11A0, 0x10A0,
        {0x1100, 0x1160}, {0x1280, 0x12E0}, {0x1020, 0x1080}, {0x1040, 0}, {0x1000, 0}, {0x1380, 0},
        0x10F57E9, 0xEE84C0,
        {0, 0}, 0,
        0x3990, 0x9C, 0xA0, 0xAC, 0xBC, 0xC0, 0xE8, 0x118, 0x1A0, 0x31D8, 0x1610, 0x10AE8, 0x170,
    },
    {   // game 0.2.0, Steam build 27345207, 13 December 2026
        "3c3449b46d64",
        0x15110, 0x15308, 0x154EC, 0x155B4, 0x15040, 0x16D44, 0x15800, 0x240A0,
        28, 0xCA0, 0xCA4, 0xCA5, 0x5B9, 0x1048, 0x11C0, 0x10C0,
        {0x11E0, 0x1240}, {0x12A0, 0x1300}, {0x1040, 0x10A0}, {0x1040, 0}, {0x1020, 0}, {0x1400, 0},
        0x116010D, 0xF517C0,
        {0xF518D9, 0xF53BA0}, 0xCDD070,
        0x3990, 0xB4, 0xB8, 0xC4, 0xD4, 0xD8, 0x100, 0x130, 0x1B8, 0x31D8, 0x1610, 0x10488, 0x170,
    },
    {   // game 0.2.0, Steam build 27366926, 13 December 2026
        "25c710534b58",
        0x15110, 0x15308, 0x154EC, 0x155B4, 0x15040, 0x16D44, 0x15800, 0x240A0,
        28, 0xCA0, 0xCA4, 0xCA5, 0x5B9, 0x1048, 0x11C0, 0x10C0,
        {0x11E0, 0x1240}, {0x12A0, 0x1300}, {0x1040, 0x10A0}, {0x1040, 0}, {0x1020, 0}, {0x1400, 0},
        0x116014D, 0xF51800,
        {0xF51919, 0xF53BE0}, 0xCDD0B0,
        0x3990, 0xB4, 0xB8, 0xC4, 0xD4, 0xD8, 0x100, 0x130, 0x1B8, 0x31D8, 0x1610, 0x10488, 0x170,
    },
    {   // game staging, Steam build of 19 December 2026 (exe 34386712 bytes). Every number paired from 25c710534b58's code (89% of it
        // pairs): the site moved +390..+750, machines' shared part +30, each type's frames +40 (+60 truck, compactor, people; dozer +760);
        // trees, control rows unchanged inside; a material 0x178 long, not 0x170 (found 19 Dec). Each type's slot 28 reads the frame given here. Not yet seen live.
        // The grid inside changed (found 19 Dec, the same as on 8bc760ee0dcf): W, H, cell, origin -18 (the game's height at a point,
        // exe+0xD40AD0, reads site+3A8C..3AB0 and the heights at site+3B10), cells -10 (exe+0x9045B0 falls back to grid+F0 + 32 a cell),
        // water +28 (4 reads of it at grid+1E0 behind a test of grid+210, as 25c710534b58 reads grid+1B8 behind grid+1E8).
        "6b14b4017d86",
        0x154A0, 0x15698, 0x1589C, 0x15954, 0x153D0, 0x171E4, 0x15BA0, 0x247F0,
        30, 0xCD0, 0xCD4, 0xCD5, 0x5E9, 0x1088, 0x1200, 0x1120,
        {0x1220, 0x1280}, {0x12E0, 0x1340}, {0x10A0, 0x1100}, {0x10A0, 0}, {0x1060, 0}, {0x1B60, 0},
        0x1219590, 0xFED680,
        {0xFED7A4, 0xFEFDD9}, 0xD60830,
        0x39F0, 0x9C, 0xA0, 0xAC, 0xBC, 0xC0, 0xF0, 0x120, 0x1E0, 0x3238, 0x1650, 0x106A0, 0x178,
    },
    {   // game staging, Steam build 27535554 of 19 December 2026 afternoon (exe 34397464 bytes). Paired from 6b14b4017d86's code (51% pairs:
        // much was rebuilt); each number checked where its code pairs: the site +2C0 (tick +2D8, ground -78, materials -80); every
        // machine type's frames +20 (each type's slot 30 reads the frame given here, +40); the step's calls as on 6b14 (same offsets
        // in the step, same calls after them). Control rows (E4) unchanged. The grid inside as on 6b14b4017d86 (not as on 25c710534b58):
        // the game's height at a point (exe+0xD17430) reads cell size site+3A24, origin +3A34/+3A38, W +3A14, H +3A18 and the heights
        // at +3A98, z*W+x; a cell is 32 bytes at grid+F0 (exe+0x8F9FB0's fallback; thicknesses at +10, ids at +C, read so at
        // exe+0xF2401E); the water at grid+1E0 (exe+0xD3DEF2, behind a test of grid+210). Not yet seen live.
        "8bc760ee0dcf",
        0x15760, 0x15958, 0x15B5C, 0x15C14, 0x15690, 0x174BC, 0x15E60, 0x24E30,
        30, 0xCD0, 0xCD4, 0xCD5, 0x5E9, 0x10A8, 0x1220, 0x1140,
        {0x1240, 0x12A0}, {0x1300, 0x1360}, {0x10C0, 0x1120}, {0x10C0, 0}, {0x1080, 0}, {0x1B80, 0},
        0x11B3F88, 0xFAC0E0,
        {0xFAC204, 0xFAED43}, 0xD3DD70,
        0x3978, 0x9C, 0xA0, 0xAC, 0xBC, 0xC0, 0xF0, 0x120, 0x1E0, 0x31B8, 0x1650, 0x10960, 0x178,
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
