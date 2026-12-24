// Fleet Board: finding the way. The road net (drawn roads and grade-stick roads, joined up by themselves) and the
// planner that drives on and off it over the real ground: no deep water, no cliffs, no trees, turns a machine can make.
// Everything here works on copies and is run on the board's own planning thread, never in the game's tick.
#pragma once
#include "board.h"
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <thread>

namespace fb {

enum class Load { Any, Empty, Full };   // Any: no one truck, the same both ways (what the road net is joined up with)
// ---- the ground, as a driver sees it: one entry a NavGrid sample
struct CostGrid {
    int w = 0, h = 0; double step = 1, x0 = 0, z0 = 0;
    std::vector<float> y, gx, gz, water, treeD, ledgeD;   // slope over 4 m; metres to the nearest tree and ledge (8 at most)
    std::vector<float> bog, rough;                        // 0..1: standing in water, or low ground right beside it; bumps and steps of the ground in m, over 2 m
    // keep-out zones the user drew (board_keepout.cpp): per sample 0, or 1 + the zone it is in or within KEEP_MARGIN of. Nothing
    // drives there: Mul says -1 (keep false: as if there were none, to tell "a zone is in the way" from "no way at all")
    std::vector<uint8_t> keep; std::vector<std::string> keepNames;
    std::vector<float> keepDepth;                         // per sample in a zone: m it must drive (over ground it can) to ground outside every zone; FLT_MAX: no way out
    double KeepDepth(V2 p) const { return keep.empty() || !In(p, 0) || !keep[At(p)] ? 0.0 : (double)keepDepth[At(p)]; }
    unsigned serial = 0;                                  // which survey it was made from (a copy with other zones: the same)
    int KeepAt(V2 p) const { return keep.empty() || !In(p, 0) ? 0 : keep[At(p)]; }
    std::string KeepName(int k) const { return k > 0 && (size_t)k <= keepNames.size() ? keepNames[k - 1] : std::string("a keep-out zone"); }
    bool In(V2 p, double margin) const { return p.x > x0 + margin && p.z > z0 + margin && p.x < x0 + (w - 1) * step - margin && p.z < z0 + (h - 1) * step - margin; }
    int At(V2 p) const { return (int)std::lround((p.z - z0) / step) * w + (int)std::lround((p.x - x0) / step); }
    double Y(V2 p) const { return In(p, 0) ? y[At(p)] : 0; }
    // how dear a metre is here going along `dir` (a unit vector): 1 on a good road, 3 and more off the roads, < 0: not at all
    double Mul(V2 p, V2 dir, bool road, Load load = Load::Any, bool keepOut = true) const;   // `dir` is the way it drives: up is dearer than down, and all of it dearer with a load on
    bool Line(V2 a, V2 b, bool road, double* cost = nullptr, Load load = Load::Any) const;   // the straight stretch from a to b can be driven
};
std::shared_ptr<CostGrid> MakeCostGrid(const NavGrid& g);
// keep-out zones on the ground (polygons, plan view; their names for the reasons given): each one and `margin` m round it
constexpr double KEEP_MARGIN = 4.5;   // m: half a hauler's width (1.5), a metre clear of the zone, and two for how far it strays off its line and the back half's swing on a bend (measured: up to 2.8 m nearer than its line)
constexpr double KEEP_TURN = 14;    // m: how far beyond its shortest way out a machine standing in a zone may drive in it, to turn out of it (a hauler's circle is about 9 m)
constexpr double KEEP_CLEAR = KEEP_MARGIN - 1.0;   // m: a route under way whose line comes closer than this to a zone is planned again (the same test everywhere: KeepOutOnLine)
void StampKeepOut(CostGrid& g, const std::vector<std::vector<V2>>& zones, const std::vector<std::string>& names, double margin = KEEP_MARGIN);
bool InPoly(const std::vector<V2>& poly, V2 p);            // p inside the polygon (even-odd)
double PolyDist(const std::vector<V2>& poly, V2 p);        // m from p to the polygon's outline (0 inside it)

// ---- the ride: what the ground under a wheel does to a truck going over it (potholes, ruts, bumps, sharp changes of grade)
// How sharply the ground bends under a wheel at p going along u (a unit vector), in 1/m: over a tyre's length (a pothole's
// edge, a rut, a ridge, a step) or over the wheelbase (the foot or the crest of a ramp). Taken at v m/s it jolts the body
// up or down by about Bend x v^2 m/s^2: a full body spills, a hard one stalls it.
double Bend(const CostGrid& g, V2 p, V2 u);
double RideSpeed(double bend, bool loaded);            // no faster than this (m/s) over ground that bends so; loaded: slower
double RideJolt(const CostGrid& g, V2 p, V2 u, double off = 0);   // the worse of the two wheel tracks of a truck whose middle is `off` m right of p
// a road-condition survey may know better than the heights (potholes smaller than their samples): when set, its say is added
extern double (*RoadBend)(V2 p, V2 u);                  // extra bend (1/m) at p along u; nullptr: none

// ---- the road net
struct RoadIn { std::vector<V2> pts; int lanes = 1; bool exact = false; };   // lanes 0: look at the ground (wide enough to pass, or not); exact: never merged into a road it runs along
struct Net {
    struct Node { V2 p; std::vector<int> edges; };
    struct Edge { int a, b; double len; bool oneLane; int sec = -1; int road = -1; double cost = 0; int lanes = 1; };   // road -1: an automatic join
    struct Info { std::vector<int> secs; double bad = 0; bool oneLane = true; };   // per road: section per stretch, metres nothing can drive
    std::vector<Node> nodes; std::vector<Edge> edges; int nSec = 0; std::vector<std::vector<int>> secEnds;
    std::vector<std::vector<V2>> links; std::vector<Info> info;
    std::vector<std::pair<V2, V2>> dropped;                // stretches of road nothing can drive
    std::vector<uint8_t> onRoad;                           // per CostGrid sample: 1 on a road's strip
    // a long one-lane section with no place to pass on it, and where a lay-by would do the most for the least digging: beside
    // `at` on the road, its middle at `p` (4.4 m off the line, 30 m long); it would cut `len` m of one lane into a and b
    struct BayHint { int road = -1, sec = -1; V2 at, p; double len = 0, a = 0, b = 0, work = 0; };   // work: m the ground there is off the road's level, on average
    std::vector<BayHint> hints;
};
constexpr double BAY = 26;        // m: the shortest two-lane stretch worth having between one-lane ones: a truck (10.5 m) waits in it, its tail clear of the one end and holdDist short of the other
constexpr double BAY_MARK = 18;   // m: a passing place marked by hand makes the road two lanes this far each way from the mark
constexpr double BAY_ASK = 250;   // m: a one-lane section longer than this gets a hint where to make a passing place
std::shared_ptr<Net> BuildNet(const std::vector<RoadIn>& roads, const CostGrid* g, const std::vector<V2>& bays = {});   // bays: passing places marked by hand
bool NetStillGood(const Net& n, const CostGrid& g);        // new ground: every stretch is as drivable as it was
void MakeSpans(Path& p, const Net& n);                      // the one-lane sections on a path, from its points' tags
bool Retag(Path& p, const Net& n, double fromS);            // the same path on another net; false: it needs a new one

// ---- a route
struct ManualAsk;                                      // manual.h: drawn ways in and out of places, points to pass, exact roads
struct RouteAsk {
    std::string name; int id = 0;
    V2 from; double h = 0; V2 to; double toH = 0; bool hasH = true;
    double radius = 8; double laneOffset = 2.2; bool canBack = true, noBackStraight = false; double wb = 4.9;   // wb: front axle to rear axle
    double lr = 0;                                         // an articulated machine: hinge to rear axle (0: rigid, its front wheels steer)
    bool loaded = false;                                   // with a full body: gentle climbs, little side slope, firm ground
    // machines standing about (points along their bodies): keep `second` metres from them where it can, and never nearer than `hard`
    // (-1: 3.4 m, 5 m from one kept 7-8 m from; none past 8 m). A road that runs that close goes round them over the ground beside it
    struct Avoid { V2 first; double second; double hard = -1; bool ground = false; double Hard() const { return hard >= 0 ? hard : second < 8 ? (second > 7 ? 5.0 : 3.4) : 0; } };
    std::vector<Avoid> avoid;                              // (ground: a spot a truck got stuck on, not a machine)
    bool backFirst = false;                                // a tip: back in whenever that can be done (what is tipped comes out behind)
    bool noBackOut = false;                                // somebody is behind it: forwards if that can be done at all
    bool mustBack = false;                                 // stuck: first back away from here, whatever lies ahead
    bool hard = false;                                     // and never closer than 3.4 m
    double wander = 0, wanderMax = 0;                      // this trip's line: wander (-1..1) x wanderMax m right of the usual one (left when < 0), where there is room
    std::shared_ptr<const ManualAsk> manual;               // PlanManual (manual.cpp): what the user drew for this leg (null: nothing)
    // The others' ways over one-lane roads, as they are when it asks: at p truck `who` will drive along d; it has `start` m to go
    // until it is on that one-lane stretch (0: on it) and `clear` m until it is off it. A stretch that others will be on the other
    // way when this one gets there costs what it would wait for them (x flowWeight), so that where there is another road it takes
    // that: the full ones go one way round and the empty ones the other, without anyone saying so. Only between roads: never a
    // reason to leave the roads for the open ground
    struct Flow { V2 p, d; double start = 0, clear = 0; int who = 0; std::string name; };
    std::vector<Flow> flow; double flowWeight = 1;
};
struct RouteAnswer { std::string name; int id = 0; bool ok = false; std::string why; Path path; double ms = 0; std::string note, entryNote; std::string traffic; };   // note: worth a line in the log (manual.cpp); traffic: it took another road than the cheapest for who comes the other way (for the log)
RouteAnswer PlanRoute(const RouteAsk& q, const Net& net, const CostGrid& g);   // drives in forward, or backs in when only that can be done
double WanderOf(const std::string& truck, int trip);       // -1..1: spread evenly over the trips, and each truck from another start

// what a route is like, for the log and the page
struct RouteLook { double len = 0, climb = 0, up = 0, down = 0, cross = 0, bog = 0, road = 0; };   // metres driven, climbed; steepest; metres on boggy ground, by road
RouteLook LookAt(const Path& p, const CostGrid& g);

// ---- is this a good place to dig, load, tip or park? (read from the ground; the machine's front stands at p, facing h)
struct Spot { int level = 0; double score = 0; std::vector<std::string> notes; bool better = false; V2 p; double h = 0; };   // level 0 good, 1 poor, 2 bad; better: p, h is a better one close by
Spot CheckSpot(const CostGrid& g, PlaceKind k, V2 p, double h);                 // the place as it is
Spot PlanLoad(const CostGrid& g, const Net* n, V2 dig, double h, double more = 0);   // (more: metres further back, for a loader longer than the game's own) where a truck should stand for a loader digging at `dig`, facing h
Spot FindSpot(const CostGrid& g, PlaceKind k, V2 p, double h, double reach);    // and a better one within `reach`, when it is not good

// ---- the planning thread
class NavWorker {
public:
    explicit NavWorker(bool ownThread); ~NavWorker();
    void Post(std::function<void()> job);                  // on the thread, in order (or at once, without a thread)
private:
    void Loop();
    std::mutex mu; std::condition_variable cv; std::deque<std::function<void()>> q; bool stop = false, threaded; std::thread th;
};
// what the thread hands back to the board
struct NavOut {
    std::mutex mu;
    bool fresh = false; std::shared_ptr<const CostGrid> grid; std::shared_ptr<const Net> net; int netId = 0; double ms = 0;
    std::vector<RouteAnswer> routes;
};
// ---- for the tick's hot loops (board.cpp): the same answers as Path::At and plain distances, found with less work
// Path::At for s that never go down: it walks on from where the last one stopped, so a row of samples costs one pass over
// the path, not one pass each. The very same points as At: every point it has walked past lies before this s as well.
struct PathWalk {
    const Path& P; size_t i = 1;
    explicit PathWalk(const Path& p) : P(p) {}
    V2 At(double s) {
        const auto& pts = P.pts;
        if (pts.empty()) return {};
        if (s <= 0) return pts.front().p;
        if (s >= pts.back().s) return pts.back().p;
        while (i < pts.size() && pts[i].s < s) i++;
        const PathPt &a = pts[i - 1], &b = pts[i];
        double k = b.s - a.s > 1e-9 ? (s - a.s) / (b.s - a.s) : 0;
        return a.p + (b.p - a.p) * k;
    }
};
// a box round some points: what is further than d from it on x or z is further than d from every one of them
struct Box {
    double x0 = 1e300, z0 = 1e300, x1 = -1e300, z1 = -1e300;
    void Add(V2 p) { x0 = std::min(x0, p.x); x1 = std::max(x1, p.x); z0 = std::min(z0, p.z); z1 = std::max(z1, p.z); }
    bool Far(V2 p, double d) const { return p.x < x0 - d || p.x > x1 + d || p.z < z0 - d || p.z > z1 + d; }
    bool Apart(const Box& o, double d) const { return o.x0 - x1 > d || x0 - o.x1 > d || o.z0 - z1 > d || z0 - o.z1 > d; }
};
}  // namespace fb
