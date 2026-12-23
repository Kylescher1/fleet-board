// Fleet Board: ways the user draws by hand (manual.cpp). A thin layer over the planner (nav.cpp): it cuts a route at the points
// it must pass, has each piece planned as any route is, and joins the pieces and the drawn lines into one Path, so everything that
// reads a Path (the follower, the claims of the coordination, the one-lane sections) sees them as it sees any route.
//   entry: the last of the way into a place, drawn. The truck is routed to its first point, then drives along it as drawn:
//          forwards, or backing (entryRev: the line is the one the back of the truck goes along) until its front stands on the mark.
//   exit:  the first of the way out of a place, from its mark; forwards, or backing (exitRev, the back of the truck's line again).
//   via:   points a job's leg passes through, in order, each with the way it faces there or not.
//   exact: roads drawn as "exact line": driven on their line as drawn, no keeping right, no wandering, no moving over for ruts.
//   route: a job's leg drawn whole (from by the place it leaves to by the one it goes to). The truck joins it (at its start, or
//          where it is when it is on it already), drives it as drawn, and the planner takes it from its end into the place as ever
//          (to the start of the place's entry path, backing in to a tip...). The ends are cut back near the places (routeFrom: the
//          place it leaves; the place it goes to: the end of the leg) so those pieces have room. routeTwo: keep right of it.
#pragma once
#include "nav.h"

namespace fb {

struct ManualAsk {
    struct Via { V2 p; double h = 0; bool hasH = false; std::string name; };
    std::vector<Via> via; int viaFrom = 0;                 // still to pass, in order; viaFrom: the first one's number on the leg
    std::vector<V2> entry; bool entryRev = false; std::string place;
    std::vector<V2> exit; bool exitRev = false; std::string exitPlace;
    std::vector<std::vector<V2>> exact;                    // the lines of the exact roads
    // the place's own way in, as it was before the drawn one took its place: when the start of the drawn one cannot be got to from
    // where the truck stands, it comes that way this time (ownOk: a load place; a tip lines up on its drawn mark, and stays refused)
    bool ownOk = false; V2 ownTo; double ownToH = 0; bool ownHasH = true, ownBackFirst = false;
    std::string badEntry;                                  // the entry path cannot be used: why (the route is refused)
    std::string tight;                                     // a drawn way in or out too tight for this truck, left to the planner: why (said when the planner's way fails too)
    std::vector<V2> route; bool routeTwo = false; std::string routeName; V2 routeFrom{NAN, NAN};
    bool Any() const { return !via.empty() || entry.size() >= 2 || exit.size() >= 2 || !exact.empty() || !badEntry.empty() || !tight.empty() || route.size() >= 2; }
};

// can a drawn line be driven? A corner of a polyline is rounded with an arc; that arc must fit between the corner's neighbours
// (half of each stretch, all of the first and the last) with the machine's tightest turn. The ground under it: no water, cliffs,
// trees or slopes nothing drives (groundBad, with where), and room for the body beside it (warnings only).
// back: it turns back on itself somewhere (no truck can drive it); tightPt, tightFit: the first bend too tight for `radius` (its point
// number, from 1, and the turn there is room for)
struct LineCheck { bool ok = true, groundBad = false, back = false; std::string why; std::vector<std::string> warn; double minR = 1e9; int tightPt = 0; double tightFit = 0; };
LineCheck CheckLine(const std::vector<V2>& pts, double radius, const CostGrid* g, bool rev, bool loaded);
std::vector<V2> SmoothLine(const std::vector<V2>& pts, double radius);   // corners rounded (as tight as `radius` at most where there is room for that), a point every metre
double TurnRadius(const Geometry& G, Obs::Steer s);       // the tightest a machine turns, m (the planner asks for 15% more)

RouteAnswer PlanManual(const RouteAsk& q, const Net& n, const CostGrid& g);   // q.manual: as above; without it, PlanRoute
void SnapExact(Path& p, const std::vector<std::vector<V2>>& exact);         // the stretches on exact roads back onto their line
void ReadPlacePaths(Place& x, const Json& q);                                // a saved place's entry and exit paths (as they were saved)
std::vector<V2> RouteLine(const std::vector<V2>& drawn, double radius);       // a job's drawn route as the net has it: rounded, a point every 3 m or so
}  // namespace fb
