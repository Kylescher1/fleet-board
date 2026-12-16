// Fleet Board: road condition. What the surface of each road is like, read from the surveyed heights: potholes, ruts,
// heaps of spilled load, ridges, washboard, side slope; a roughness score for each stretch and the bad spots on it.
//
// How: the road's ribbon (its line, its width: ~4 m one lane, ~8 m two) is sampled across and along. Each cross line
// gets a robust straight fit (what the road surface is meant to be there: its height and its side slope, the ruts and
// heaps left out of the fit), smoothed along the road; what is left over is the damage. Dips and heaps in it are found as
// patches: long and narrow along the road is a rut (or a ridge), at the ribbon's edge a drop or a berm, else a pothole
// or a heap. A regular up and down along the road is washboard.
//
// What it can see depends on the ground it gets. The game holds a height every 0.25 m; the map's survey reads every 2nd
// one (0.5 m) and the board's NavGrid has one every 1 m. For the roads the survey also reads the game's own heights at
// full resolution along each road's strip (FineGround, ReadStrips below). A feature has to be about two samples wide
// to show: at 0.25 m a wheel rut (0.6-0.8 m wide), a pothole of half a metre and washboard of 0.5 m waves and longer
// show; at 1 m (a road off the strips: no fine ground yet) only wide ruts (or a pair worn into one trough), potholes of
// 2 m and more, and no washboard shorter than 2 m a wave. RoadCondition::res and ::seesRuts say which it was.
//
// Pure functions on copies, no locks: the board runs them on its planning thread when the ground or the roads change.
#pragma once
#include "board.h"
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace fb {

enum class SpotKind { Pothole, Rut, Heap, Ridge, Washboard, CrossSlope, Edge };
const char* SpotKindName(SpotKind k);     // "pothole", "rut", "heap", "ridge", "washboard", "cross", "edge"

struct RoadSpot {
    SpotKind kind = SpotKind::Pothole;
    V2 p;                            // its middle on the map
    double s = 0, s0 = 0, s1 = 0;    // along the road, m from its first point
    double off = 0;                  // across: m left of the road's line (+), right (-)
    double depth = 0;                // m: below the road surface (< 0) or above it (> 0). Washboard: peak to peak;
                                     // cross slope: the slope itself (rise over run, signed: + left side up)
    double len = 0, wid = 0;         // m along, across
    double area = 0, vol = 0;        // m2; m3 to fill (dips) or to take away (heaps)
    double sev = 0;                  // 0..1: how bad, for sorting (1: a truck should not take it at speed)
};
struct RoadStretch {
    double s0 = 0, s1 = 0; std::vector<V2> line;   // its piece of the road's line, for drawing
    double rms = 0;                  // m: the surface against the smoothed road (the roughness itself)
    double dip = 0, bump = 0;        // m: deepest below, highest above (dip <= 0)
    double rut = 0;                  // m: deepest rut in it (0: none seen)
    double wash = 0;                 // m: washboard peak to peak (0: none)
    double cross = 0;                // steepest side slope (fraction)
    double grade = 0;                // slope along it (fraction, + up the road's way)
    double toGrade = 0; int sticks = 0;   // staked roads: the road's middle against its grade sticks in this stretch, mean m (+ above grade)
    double score = 0; int level = 0; // 0..100; level 0 good, 1 fair, 2 poor, 3 bad
};
struct RoadCondition {
    int id = 0; std::string name, key;   // the board's road id (< 0: staked in the game) and name
    std::vector<V2> pts; double len = 0, width = 4;
    double res = 0;                  // m between height samples it was read from
    bool seesRuts = false;           // fine enough for wheel ruts (res <= 0.5 m)
    bool known = false;              // false: off the surveyed ground
    double score = 0; int level = 0; // the road as a whole: its worst stretches count most
    std::vector<RoadStretch> stretches; std::vector<RoadSpot> spots;   // spots: worst first
    const RoadStretch* At(double s) const;                   // the stretch at s (nullptr: none)
    double Along(V2 p, double* lateral = nullptr) const;     // s of the nearest point of the line; lateral: m left of it
};
struct RoadConds {
    std::vector<RoadCondition> roads; double ms = 0; int ver = 0;
    const RoadCondition* Find(int id) const;
    // the stretch of road under p (within half the road's width, or tol, of its line) and its road: for routing. nullptr: on no road
    const RoadStretch* StretchAt(V2 p, double tol = 3, const RoadCondition** road = nullptr) const;
};

struct RoadCondParams {
    double minDepth = 0.05;          // m: shallower dips and lower heaps are not spots (the survey holds heights to 1 cm)
    double stretch = 10;             // m: the length of a stretch
    double maxCross = 0.06;          // side slope over this is a spot
    double washMin = 0.025;          // m peak to peak, at least 3 waves
    double smooth = 7;               // m: the window the road's own profile is smoothed over
};
struct RoadCondIn {
    int id = 0; std::string name, key; std::vector<V2> pts; double width = 4;
    std::vector<double> grade;       // staked roads: the grade sticks' heights, one for each point (NaN: none); may be empty
};

// the game's own heights at full resolution, only in square blocks of B x B cells along the roads (the rest: not read)
struct FineGround {
    double step = 0.25, x0 = 0, z0 = 0; int B = 64, w = 0, h = 0;   // cell (i, k) is at x0 + i * step, z0 + k * step; w x h cells in all
    std::unordered_map<int64_t, std::vector<float>> blocks;          // key: block row * 65536 + block column
    static int64_t Key(int bx, int bz) { return (int64_t)bz * 65536 + bx; }
    const float* Block(int bx, int bz) const { auto it = blocks.find(Key(bx, bz)); return it == blocks.end() ? nullptr : it->second.data(); }
    bool Covers(const std::vector<V2>& pts, double half) const;      // every point of the strip has been read
    size_t Cells() const { return blocks.size() * (size_t)B * B; }
};
// the blocks the strips (half wide `half`) of these lines touch, read row by row: row(k, i0, n, out) reads cells
// i0..i0+n-1 of row k into out (false: it could not; that block is left out). At most maxBlocks (nearest the lines first)
std::shared_ptr<FineGround> ReadStrips(const std::vector<std::vector<V2>>& lines, double half, int w, int h, double step, double x0, double z0,
                                       const std::function<bool(int k, int i0, int n, float* out)>& row, int B = 64, size_t maxBlocks = 2000);
bool SameGround(const FineGround& a, const FineGround& b, float tol = 0.01f);   // the same blocks, and no height moved by tol

// one road over this ground (a NavGrid: only y is read)
RoadCondition SurveyRoad(const RoadCondIn& road, const NavGrid& g, const RoadCondParams& prm = {});
RoadCondition SurveyRoad(const RoadCondIn& road, const FineGround& g, const RoadCondParams& prm = {});
// all of them; `fine` (may be null): used for each road whose whole strip it holds, else the NavGrid
std::shared_ptr<RoadConds> SurveyRoads(const std::vector<RoadCondIn>& roads, const NavGrid& g, const FineGround* fine, const RoadCondParams& prm = {});
Json RoadCondJ(const RoadCondition& c, size_t maxSpots = 40);   // for the page
Json CondJOf(const RoadConds& c, bool hooked);   // every road's, as the state has it (hooked: something does "road.fix")

// a request to put a bad stretch right (the page's "roll / regrade this"): what the maintenance jobs take
struct RoadFixAsk {
    int road = 0; std::string how;   // how: "roll" (ruts, washboard, a pothole) or "regrade" (heaps, side slope, a wrecked stretch)
    double s0 = 0, s1 = 0; V2 p;     // the stretch of the road, and the spot's middle
    int spot = -1; SpotKind kind = SpotKind::Pothole; double depth = 0, vol = 0;
};
// what the worker's thread hands back to the board
struct CondOut { std::mutex mu; bool fresh = false; std::shared_ptr<const RoadConds> cond; };
}  // namespace fb
