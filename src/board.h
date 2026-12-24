// Fleet Board: the brain. Knows nothing about the game's memory: the game glue (game_5c25.cpp) or the simulator
// (sim/) hands it a Snapshot every tick and writes back the Controls it returns. Everything the browser sees and
// does goes through State() and Command(), which take the board's lock, so the web server thread may call them.
//
// Plan view as in geom.h: x left, z forward at heading 0, headings positive to the left.
#pragma once
#include "geom.h"
#include "json.h"
#include "fleet_link.h"
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

namespace fb {

enum class Kind { Loader, Hauler, Truck, Dozer, Excavator, Person, Other, Roller };   // Roller: the game's "compactor"
const char* KindName(Kind k);
Kind KindFromName(const std::string& machineName);         // "large_loader_2" -> Loader, "walker_3" -> Person ...
bool IsPart(const std::string& machineName);                // "large_loader_2_bucket", "delivered_pipe": not shown as machines

// ---- what the game gives, per machine, per tick
struct Obs {
    std::string name;
    Kind kind = Kind::Other;
    V2 p; double y = 0;              // the machine's place (the game's own position: the front frame's origin)
    bool headingKnown = false; double h = 0;   // front heading
    double g = 0;                    // articulation (front minus rear heading), left +
    bool vKnown = false; double v = 0;         // speed along the front heading (m/s, reversing < 0)
    bool bedKnown = false; double bedDeg = 0;  // a dump body's tip angle
    bool kgKnown = false; double kg = 0;       // load: a loader's bucket, a truck's body
    bool drivable = false;           // the glue can write this machine's controls and knows its pose well enough
    int nctl = 0; float ctl[57] = {};          // its raw control inputs as the game holds them (the controls lab): the whole row, 0xE4 bytes
    bool bladeCtl = false; int bladeInput = -1;   // a dozer: the glue writes its blade to this input ("dozer blade input"; -1: none)
    bool bladeKnown = false; double bladeY = 0;   // the height of its blade (the "<name>_blade" part's place; its offset from the cutting edge is found by resting it on the ground)
    // how it steers, from the glue: Hinge = articulated (hauler, large loader), Wheels = front wheels, Tracks = turns on the spot
    enum class Steer { Hinge, Wheels, Tracks } steer = Steer::Hinge;
    double bodySize = 1;             // how much its body holds, against the game's own hauler
    double scoop = 1;                // a loader: how much its bucket holds, against the game's own large loader's
    double bedMax = 0;               // how far its body goes up, degrees (0: not known)
    double axleBack = 0;             // a truck that tips: its rearmost axle, metres behind its place when it stands straight (0: not known)
    bool geomKnown = false; double lf = 0, lr = 0, maxSteer = 0, len = 0;   // Wheels: lf = wheelbase, lr = 0, maxSteer rad. Else as Geometry
    std::string whyNot;              // not drivable: why, in words for the page ("" when it is)
    std::string digWhyNot;           // an excavator Steady Loader cannot work as a job's loader: why ("" when it can, or is not known not to)
    bool remote = false;             // multiplayer: another player's game runs it, so its place comes over the network (late, in steps, or not at all)
};
struct Snapshot {
    double t = 0;                    // seconds (site ticks / 60)
    std::vector<Obs> m;
    std::string seated;              // the machine the player drives ("" on foot)
    bool host = true;                // false on a multiplayer guest's game: the board then drives nothing
    bool reset = false;              // true when the site pointer changed (save reloaded / new site)
};
// ---- the ground and the roads staked out in the game, for finding the way (survey.cpp fills it, off the main thread)
struct NavGrid {                     // w x h samples, row after row along x: sample (i, k) is at x0 + i * step, z0 + k * step
    int w = 0, h = 0; double step = 0, x0 = 0, z0 = 0;
    std::vector<float> y, water;     // ground height; water depth in m
    std::vector<V2> trees;           // standing trees
};
struct GameRoad { std::string key, name; std::vector<V2> pts; std::vector<double> grade; };   // one unbroken run of grade sticks; key keeps it apart from the others. grade: each stick's height (may be empty)
struct FineGround;                   // roadcond.h: the game's heights at full resolution along the roads
struct GradeStick { int group = 0; V2 p; double y = 0; };   // one grade stick: its group (the colour it was set with in the game, 0..7) and grade height
// the ground's top material, for digging ore rather than dirt (survey.cpp reads it; board_site.cpp uses it). Its own samples
// (as NavGrid's, but kept apart so ore being dug out does not make the route planner start over)
struct OreGrid {
    int w = 0, h = 0; double step = 0, x0 = 0, z0 = 0;
    std::vector<uint8_t> top;        // the top layer's material: its id, an index into mats
    std::vector<float> ore;          // m of ore from the surface down (layers of ore one under the other); 0: the top layer is not ore.
                                     // From the game it is read in 5 cm up to CAP: CAP means "that much or more", not a depth
    std::vector<uint8_t> gap, under; // in STEP m (255: that much or more): what is not ore under that ore (where the top is not ore: the
                                     // cover over the ore), and the ore under that. Empty: not known (taken as no ore under the cover)
    static constexpr double STEP = 0.05, CAP = 12.7;
    std::vector<float> y;            // the ground's height
    std::vector<std::string> mats;   // the site's materials by id ("dirt", "rusty_ore", ...)
};
bool IsOre(const std::string& material);   // the ONE test of what counts as ore: "rusty_ore", "blue_ore_2", "quartz", "quartz_gravel"...
struct NavData { std::shared_ptr<const NavGrid> grid; std::vector<GameRoad> roads; std::shared_ptr<const FineGround> fine; std::vector<GradeStick> sticks; std::shared_ptr<const OreGrid> ore; };
// ---- what the board asks of a machine this tick. Values as the game's inputs take them.
struct Controls {
    std::string name;
    double drive = 0;                // -1..1 (throttle; negative: reverse)
    double steer = 0;                // -1..1, POSITIVE = RIGHT (the game's way round)
    double brake = 0, park = 0;      // 0..1
    double tip = 0;                  // dump body: +1 up, -1 down, 0 hold
    double blade = 0;                // a dozer's blade: +1 up, -1 down, 0 hold (board_works.cpp)
    int aux = -1; double auxV = 0;   // one more raw input, by its number in the machine's row (the controls lab's), set to auxV. -1: none.
                                     // Only ever one the user found in the controls lab (a roller's drum vibration: Settings::vibInput)
};

// ---- the plan: what Kyle sets up in the browser
enum class PlaceKind { Dig, Load, Dump, Park, FillSite };
const char* PlaceKindName(PlaceKind k);
struct FillSpot { V2 p; int tips = 0; int gen = -1; int fails = 0; };   // a fill site's tip spot: p where the load lands; tips: loads tipped there; gen: the ground then; fails: no way there
struct WaitSpot { V2 p; double h = 0; };   // where a truck waits its turn for a place (board_wait.cpp): its front, and the way it faces
struct Place {
    int id = 0; PlaceKind kind = PlaceKind::Dump; std::string name;
    V2 p; double h = 0;              // dig: where the bucket meets the pile, facing into it. Others: where a truck's front
                                     // stands, facing the way it drives in (it leaves the same way, forward)
    bool hasGrade = false; double grade = 0;   // dig: the grade height to cut to (else: the ground where it starts)
    bool onGrade = false; double gradeSlope = 0;   // dig: the bucket holds that grade (rising gradeSlope %), not the ground's bumps
    int gradeGroup = -1;                          // dig: the grade from this group's grade sticks (height and slope; implies on grade); -1: none
    // fill site (board_fill.cpp): an area the loads are spread over. p: its middle; h: the way trucks face at its spots, towards
    // where they come from (they back up to a spot, the load goes out behind). autoH: h follows the job's load spot until it is set
    std::vector<V2> area; double spacing = 10; bool hasTarget = false; double target = 0; bool autoH = true;
    std::vector<FillSpot> spots;
    // drawn by hand (manual.cpp): the last of the way in, ending on the mark, and the first of the way out, from it. Forwards, or
    // backing (…Rev: the line is the one the back of the truck goes along). Empty: the planner finds its own way
    std::vector<V2> entry, exit; bool entryRev = false, exitRev = false;
    std::vector<WaitSpot> waits;     // load, dump: the waiting spots the user set, the first used first (board_wait.cpp). Empty: on the road, or the board's own stand
};
struct Road {
    int id = 0; std::string name; std::vector<V2> pts;
    bool oneLane = true;             // one lane: traffic both ways, one direction at a time (passing at its ends)
    bool exact = false;              // an exact line (manual.cpp): driven as drawn, no keeping right or wandering; always one lane
    std::string from;                // "" or the key of the road built in the game this one was copied from (adopted, to be edited on the board)
};
// a point a job's legs pass through (manual.cpp), facing h when hasH
struct Waypoint { int id = 0; std::string name; V2 p; bool hasH = false; double h = 0; bool bay = false; };   // bay: a passing place, the road by it is two lanes for 36 m
struct OreLook { bool known = false; int n = 0; double frac = 0, thick = 0, floor = NAN, y = NAN; std::string top; bool deep = false; double cutVol = 0, onTop = 0; };   // deep: the ore goes deeper than is read (thick is then "or more"); cutVol > 0: frac is the ore's share BY VOLUME of what the loader cuts first there (m3 looked at), and onTop the share of the samples with ore on top   // frac: of the samples, those with ore on top; thick: their mean ore; floor: the ore's bottom, mean; y: the ground, mean; top: the most common top (ore, when frac >= 0.2)
struct KeepOut { int id = 0; std::string name; std::vector<V2> pts; bool on = true; };   // a keep-out zone (board_keepout.cpp): no machine drives there
struct DigSpot { V2 p; double h = 0; OreLook ore; int level = 0; bool face = false, isOre = false; };   // a dig place found for a job (Board::FindDigSpot)
struct Job {
    int id = 0; std::string name;
    std::string loader;              // the machine that digs and loads ("" = the trucks are loaded by hand: press Send)
    int dig = 0, load = 0, dump = 0; // place ids (0: not set)
    int group = 0;                   // several load points for one dump: jobs with the same group (not 0) share their trucks. Each is a job of its own
                                     // (its loader, dig and load place, waiting spots, way in), and an empty truck goes to the least busy one (Board::LoadPoint)
    int buckets = 2;                 // buckets per truck
    double truckKg = 0;              // or: send a truck on once its body holds this much (0: off; needs a known load)
    std::vector<std::string> trucks;
    bool active = false, paused = false, draining = false;
    double activeS = 0;              // total seconds the job has been actively running (not paused)
    int site = 0;                    // an ore site the loader works through (DigSite): the board moves the dig place from point to point
    std::vector<int> viaLoad, viaDump;   // waypoints the way to the load place, and to the dump, passes through, in order (manual.cpp)
    // a route drawn for the job's legs (manual.cpp): driven as drawn from the load place's side to the dump's (toDump) and back
    // (toLoad; both: toDump backwards). One lane (a one-lane exact road of the job's own in the net, so its sections and turns hold)
    // unless twoLane: each way then keeps right of the line. Empty: the planner's own way (the waypoints, when the leg has none)
    struct Route { std::vector<V2> toDump, toLoad; bool both = false, twoLane = false;
                   bool Any() const { return toDump.size() >= 2 || toLoad.size() >= 2; }
                   const std::vector<V2>& Back() const { return both ? toDump : toLoad; } } route;
    mutable int routeWarnGen = -1; mutable std::vector<std::string> routeWarn;   // (not saved) what the ground under it is like, for the card (by groundGen)
    // (not saved) ore first (board_site.cpp, OreTick): what its dig place digs, for the card; the ore's bottom there (a grade is not
    // cut below it); and when the board moved the dig place onto ore, where it was set (home) and where it was put (setTo)
    double oreLookAt = -1e9; bool oreFound = false, oreInWay = false; DigSpot oreFoundSpot;   // (OreTick: the last search)
    std::string advNo; V2 advFrom, advAt{NAN, NAN};   // (not saved) why the board last kept the dig place where it was when the loader asked to follow the face (said once); where it began following the face, and where the last such move left it (DigAdvance)
    // what the last bites took out of the ground at this dig place (OreBites): m3 in all and of ore, the last 15 m3 or so
    double biteVol = 0, biteOre = 0; V2 biteAt; double biteH = 0; uint32_t biteSeq = 0; bool bitePoorSaid = false;
    std::vector<V2> digFailed; std::string digMoved; double digMovedAt = -1e9;   // (not saved) dig points the loader found nothing at; the last time the board moved the dig place for it, and why (DigFailTick)
    std::string oreNote; double oreFloor = NAN, oreFloorSeen = NAN, oreAt = -1e9; V2 oreHome, oreSetTo, oreFloorAt; bool oreMoved = false;   // oreFloor: as told (to 10 cm); oreFloorSeen: as found at oreFloorAt
    // (not saved) the board moved the load place to level ground (board_level.cpp MoveLoadLevel): spots it found trucks could not
    // be loaded at (never moved back to), how often and when it moved it, and why (for the card)
    std::vector<V2> loadFailed; int loadMoves = 0; double loadMovedAt = -1e9, loadCheckAt = -1e9; std::string loadMoved;
    bool startAfterSetup = false;    // (not saved) Start was pressed with an excavator not set up: its setup runs, then the job starts (board_digger.cpp)
    // (not saved) operator KPIs (Board::KpiTick): every dump since the job started (activeS when it tipped, kg out, weighed or from the
    // loader's buckets), the last hour of them kept; the loader's seconds by what it did (KpiLo); and what the card shows, worked out
    // once a second (rates per hour over 15 min, 60 min and since start; null: not long enough yet; the bottleneck hint)
    struct KpiDump { double at = 0, kg = 0; bool weighed = false; };
    std::deque<KpiDump> kpiDumps; int kpiN = 0; double kpiKg = 0; int kpiKgN = 0; bool kpiEst = false;
    double kpiLo[5] = {}; double kpiAt = -1e9; std::string kpiHint; double kpiR[3] = {-1, -1, -1}, kpiT[3] = {-1, -1, -1};
};
// the parts of a truck's cycle (KPIs): loading, waiting near the load place, hauling loaded, at the dump (tipping or waiting its
// turn), coming back empty, waiting anywhere else
enum KpiPh { KP_LOAD, KP_WAITLOAD, KP_HAUL, KP_DUMP, KP_RETURN, KP_WAIT };
// why a truck stood: its turn at the load place, at the dump, a one-lane road, giving way to another's plan, behind a machine,
// working out its way, stuck or blocked, anything else
enum KpiWhy { KW_LOADTURN, KW_DUMPTURN, KW_LANE, KW_GIVEWAY, KW_BEHIND, KW_ROUTE, KW_BLOCKED, KW_OTHER };
// the loader's time: digging, at a truck (going to it, dumping its bucket), full and waiting for a truck, stopped or held up, other
enum KpiLo { KL_DIG, KL_TRUCK, KL_WAIT, KL_BLOCKED, KL_OTHER };
// an ore site: an area the loader digs out one dig point after another (board_site.cpp). The points are made from the outline:
// rows across the way it digs, the row at the edge it comes from first, each row walked from one end to the other and back
struct DigSite {
    int id = 0; std::string name; std::vector<V2> pts;   // the outline, plan view
    double h = 0;                    // the way the loader faces as it digs into it
    double step = 6;                 // m between dig points
    double depth = 1.5;              // a point is dug out when the ground over it has come down this much since it was started,
    bool hasGrade = false; double grade = 0;   // or down to this height when one is set (the dig place cuts to it too)
    int loads = 8;                   // or, whatever the ground says, after this many truckloads from it (where the ground is not known)
    std::vector<V2> cells;           // the dig points in the order they are dug (where the bucket meets the face: each one's cell is ahead of it)
    std::vector<char> done; int cur = -1;   // progress: cur is the point being dug (-1: none yet; cells.size(): all dug)
    double y0 = NAN; int loadsAt = 0;       // the ground over the current point when it was started; truckloads taken from it
    V2 loadFor; double loadForH = 0; bool loadForSet = false;   // the dig point the load spot was last put for: it keeps its place against that
    int lastSum = -1;                // (not saved) the job's truckloads counted so far
    int hasOre = -1; double oreAt = -1e9;   // (not saved) whether any of its points has ore on top (-1: not known), as last looked at
    double oldH = 0, oldStep = 6;    // (not saved) the heading and spacing the cells were made with
};
// a roll job: a roller drives a stretch of road slowly, back and forth, in overlapping strips across its width, N passes each.
// The stretch is done a piece (a bay) at a time; between passes it pulls aside for trucks that wait to get by.
struct RollJob {
    int id = 0; std::string name, roller;
    int road = 0;                    // the road (below 0: staked in the game)
    double from = 0, to = -1;        // the stretch, metres along the road from its first point (to -1: to its end)
    int passes = 4;                  // passes over every strip
    double speed = 4;                // km/h while rolling
    double width = 0;                // m of road to roll across (0: from its lanes: 4.5 one lane, 8 two)
    double drum = 2.0;               // m: the drum's width. NOT KNOWN for the game's compactor: a cautious guess, so strips overlap more rather than leave gaps
    double overlap = 0.3;            // m strips overlap
    double bayLen = 40;              // m rolled at a time: trucks wait one pass at most
    bool vibrate = false;            // drum vibration during passes (only with Settings::vibInput set)
    bool active = false, paused = false;
    // the work, worked out at Start (not saved)
    struct Work {
        std::vector<V2> pts; double s0 = 0, len = 0; int dir = 1;   // the road, and the stretch on it: u = 0..len from s0, along dir
        double W = 0; std::vector<double> strips; std::vector<double> bayU; int bays = 0;   // strip offsets (left +), bay starts (u)
        std::vector<std::vector<int>> cnt;   // passes done, per bay and strip
        int bay = 0, k = 0;          // the bay, and the pass in it (strip k / passes; forward when k is even)
        int phase = 0;               // 0 to the start, 1 wants the bay, 2 a pass, 3 aside, 4 stands aside, 5 back from aside, 6 on to the next bay
        bool atEnd = false;          // its front is at the bay's far end (else at its start)
        double off = 0;              // how far left of the road's line it is now
        double asideOff = 0, asideLen = 0; bool asideSide = false;   // where it stands aside: how far left, how far into the bay, from its far end
        std::vector<V2> line; bool back = false;   // what it drives now (the front's line forwards, the rear axle's backwards)
        bool zone = false; std::set<int> secs; const void* secsOn = nullptr;   // it has the bay; the one-lane sections in it
        std::map<std::string, double> waiting;   // trucks that wait for it, when they last did
        double since = -1, lastMoveT = 0; V2 lastMoveP; bool noRoom = false, done = false, finish = false; int traversals = 0;
        std::string why;
    } w;
};
struct Settings {
    double maxSpeed = 20;            // km/h on the board's routes
    double laneSpeed = 14;           // km/h on one-lane sections
    double keepDist = 8;             // m: gap kept to whatever is ahead
    double holdDist = 12;            // m: where a truck waits before a one-lane section that is taken the other way
    double waitDist = 28;            // m: where a truck waits for a busy load or dump place
    double tipSeconds = 9;           // when the body angle is unknown: how long to tip and to lower
    double tipLeftKg = 100;          // a weighed body with less than this left is empty
    double tipRoll = 4;              // shaking with the body up: how far it rolls forward at most (m); into a hopper or over an edge 1 m at most
    double tipDeg = 48;              // body angle that counts as tipped
    double laneOffset = 2.2;         // m: keep right of the road's line on two-lane roads
    double lineSide = 0.2;           // m: a truck backed in to a feeder or crusher with its tail further than this off the mark's line pulls forward and backs in again (a dump spot: 2.5 times)
    double lineDeg = 3;              // deg: and so with its back half more crooked than this against the mark
    double meetWeight = 1;           // how much a truck's way keeps off a one-lane road that another will be on the other way, when there is another road: 1 what it would wait for it, 0 never
    double wander = 0.6;             // m: each trip's line up to this much to the side of the last, where there is room, so wheels do not all run in the same ruts (0: off)
    bool driveWhileSeated = false;   // false: a machine you sit in is yours, the board leaves it alone
    bool honkSend = true;            // you sit in a machine that is not a hauler and honk (its horn, or the mod's "honk key"): the job truck waiting at the load place nearest you goes to tip
    bool oreFirst = true;            // dig ore rather than dirt where the ground's material is known (board_site.cpp): ore sites pass over
                                     // points with no ore on top, a job's dig place moves onto ore close by, a grade is not cut below the ore
    // road works (board_works.cpp)
    double gradeSpeed = 5;           // km/h: a dozer on a grading pass
    double bladeSeconds = 2.5;       // how long the blade is driven up after a pass (and 1.6 times that down before one)
    double bladeWidth = 3.6;         // m: one pass's width (passes overlap by 15%)
    double gradeEveryTrips = 40;     // a road counts as worn out after this many haul trips over its whole length
    double feedBelow = 1.5;          // m: a dozer feeds a dig face while the pile there stands lower than this (ground known)
    // rollers (roll jobs)
    int vibInput = -1;               // the roller's drum vibration: its raw input's number in the controls lab (0..56). -1: NOT KNOWN, nothing written.
                                     // Not known for the game's compactor: find it in the controls lab before setting this
    double vibValue = 1;             // what that input is set to while it rolls a pass (0 between passes)
    double rollYield = 60;           // s: the longest a roller stands aside for trucks before it takes its stretch back (they then wait one pass)
    std::vector<std::string> rollers;   // machines the user marked as rollers (besides the game's compactors), for the page's lists
    double bladeRate = 0.3;          // m/s: how fast a dozer's blade moves at full input (regrading, where its height cannot be read)
    int bladeOk = -1;                // the dozer blade input that was checked in the controls lab (-1: none; regrading will not start before)
};
// ---- regrading a road: a dozer smooths a stretch of it in passes (regrade.cpp)
struct Regrade {
    int id = 0; std::string name, machine;
    int road = 0; double s0 = 0, s1 = -1;      // the road (its id; below 0: staked out in the game) and the stretch along it, m (s1 < 0: to its end)
    double width = 0;                          // m across (0: 4.5 on a one-lane road, 8 on two lanes)
    bool crown = false; double crownPct = 2;   // crowned: falls this many % from the middle to each edge; else flat across
    double tol = 0.08; int maxRounds = 5;      // done when every point is within tol of the target; gives up after this many rounds
    int gradeGroup = -1;                       // what grade is: -1 the road's own smoothed line; 0..7 the grade sticks of that colour (Board::GradeOf)
    double depth = 0;                          // m: the finished road this far below that grade (cut); below 0: above it (fill)
    bool active = false;
    // the run (not saved)
    enum class Ph { Off, ToStart, Homing, Pass, Survey, Done, Failed } ph = Ph::Off;
    std::string why; int round = 0, pass = 0, passes = 0; double t0 = 0, worstHi = 0, worstLo = 0, firstHi = 0, firstLo = 0, delta = 0, shortM3 = 0;
    std::vector<V2> line; double L = 0;        // the road's centre line over the stretch and a little beyond; station 0 = the stretch's start
    double lead = 0, over = 0;                 // metres of line before the stretch and after it
    double spareM3 = 0;                        // m3 the cuts give over what the fills take (spoil; shortM3: the other way)
    std::vector<double> prof;                  // the target on the centre line, a value a metre from -lead to L + over
    std::vector<double> lanes;                 // the lanes' offsets, left +
    struct PassPlan { int lane = 0; int dir = 1; }; std::vector<PassPlan> plan;
    double W = 0;                              // the width worked to (from width, or the road)
    double rel = 0, calY = 0, calB = 0; bool homed = false, calFlat = false; double asideT = -1;   // asideT: when it stepped off the road for a truck it was in the way of   // calFlat: the read blade height was set from flat ground (it then holds)
    const void* gridSeen = nullptr; bool passOn = false;
};


// ---- routes
struct PathPt {                      // sec: the one-lane section of the stretch from here to the next point
    V2 p; double s = 0; int sec = -1;
    V2 q; int node = -1; bool road = false, two = false; double v = 99;   // planned paths: v: no faster here (a bend, a tight spot); the road's own line here, its net node, if the stretch is on a road, on two lanes
    bool bad = false;                // it could not be driven by the map when the route was made (a rut, say): no news later on
};
struct Span { int sec; int entry; double s0, s1; };    // a one-lane section on a path: entered through node `entry`
struct Path {
    std::vector<PathPt> pts; std::vector<Span> spans; bool direct = false; double sOffRoad = -1;   // where it leaves the roads for the place
    bool planned = false; double back = 0;   // found over the real ground (nav.cpp); back: first reverse this many metres, straight
    std::vector<V2> backOut;                 // when set, that first reverse goes along this line (the rear axle's), bends and all
    std::vector<V2> backIn;                  // and from its end it reverses along this line to the place (a tip on an edge, say)
    // a turn in several goes where there is no room for a loop (forward, back, forward...): driven first, before all of the above.
    // Each leg is the front axle's line with its heading and the curve it is steered on (1/m, + left) at each point
    struct Leg { std::vector<V2> p; std::vector<float> h, k; bool rev = false; };
    std::vector<Leg> turn;
    std::vector<double> viaS; int viaFrom = 0;   // manual.cpp: where it passes each of the leg's waypoints (numbered from viaFrom on)
    double manualS = -1;                     // and where a drawn way into the place begins (-1: none): no queueing nor going round from there on
    double routeS0 = -1, routeS1 = -1;       // the stretch on its job's drawn route (manual.cpp; -1: none): no going round on it
    std::vector<std::pair<double, double>> ride;   // planned paths: (s, v): no faster than v from 6 m before s to 6 m past it, for the ground under the wheels (potholes, ruts, bumps)
    double Length() const { return pts.empty() ? 0 : pts.back().s; }
    V2 At(double s) const;
    double Project(V2 p, double from, double to, double* lateral = nullptr) const;   // nearest s within [from, to]
};

struct Dest { V2 p; double h = 0; bool hasH = false; std::string name; };   // a point on the map a machine was sent to
enum class Run { Idle, ToLoad, Loading, ToDump, Tipping, Lowering, ToPark, Parked, Blocked, Rolling };
const char* RunName(Run r);
bool IsRoller(const Obs& o);           // the game's compactor (a mod's or marked one: see Settings::rollers)

void ReadRegrade(Regrade& g, const Json& j);   // the settable fields, from a regrade.set command or a saved plan
struct TruckRun {
    std::string name; int job = 0; Run st = Run::Idle; std::string why;   // why: the line the browser shows
    Path path; double s = 0; int goal = 0;   // the place the path ends at
    double t0 = 0, stuckT = 0, lastMoveT = 0; V2 lastMoveP; bool loaded = false, sendNow = false;
    int bucketsIn = 0, loads = 0; double kgAtLoad = 0;
    int trips = 0;                   // legs to a new place: each one's line wanders to another side (WanderOf)
    int viaDone = 0;                 // the leg's waypoints passed so far (manual.cpp): a new way on this leg starts at the next one
    int viaGoal = 0; Run viaSt = Run::Idle;   // the leg they were counted on (a spell blocked in between is the same leg)
    bool routeOff = false;           // this leg leaves its job's drawn route to the planner (it could not keep to it: stuck, a way round)
    std::map<int, V2> exits;         // and where it comes off each: a section stays its own until all of it is off, whatever way it takes from there
    std::set<int> held;              // section locks it holds
    bool holdsGoal = false;          // it has the load/dump place's turn
    int queueFor = 0;                // its route ends at a stand by this load place, off the way in and out, where it waits its turn (QueueStand)
    int queueSlot = -1; V2 queueP; double queueH = 0;   // >= 0: that stand is this waiting spot of the place, set by the user (board_wait.cpp), as it was when it set off for it
    double queueToGo = 0, waitAgainAt = -1e9;   // on its way to a waiting spot: how far from the place it was when it turned off for it; not to a spot again before then
    double spotNear = 1e18;          // the nearest it has been to a waiting spot of the place it goes to, on this leg
    // how far it had to go to its place when that was last known (with a way to it), for which place, and when: while a new way is
    // worked out it still counts as that far off. Without it one that asked for a new way counted as "nowhere near", and the next
    // one took its turn from it, asked for a way of its own, and lost it to a third in the same way (live 22 Dec: three trucks left
    // their waiting spots at once for one turn at Load 1)
    double goalLeft = -1, goalLeftAt = -1e9; int goalLeftFor = 0;
    // it could not make the last metres to its waiting spot or stand (a bank, a rut, a heap): it waits where it stands, which is as
    // good; the length of the way it was on, so a new way ends it
    double queueShortL = -1;
    double noSwapTill = -1e9;        // it gave its waiting spot up to a truck that gets there first: it takes none from another till then (board_wait.cpp)
    int movesUpTries = 0; bool movesUp = false;            // from its waiting spot to the one ahead in its row that came free: it keeps its place in the line (spotAt)
    double spotAt = -1;              // since when it has stood at its waiting spot: the one that has stood longest is next at the place
    double turnWaitT = -1;           // since when it has been about to stop, or stood, for its turn at a place with waiting spots: the longest first to a free one
    int standFor = 0;                // it set off from its waiting spot for this place, its turn come: the turn stays its own till it is there (one nearer on its way took it each time, and it went back to the spot for ever)
    int leaving = 0; int clearing = 0; double clearT = -1; V2 clearP;                 // the place it is leaving: its turn there is kept until it is clear of it
    double iv = 0;                   // speed controller's integral
    bool controlling = false, releaseOnce = false, yielding = false, noRoom = false; std::string waitingFor, blockedBy; double blockedSince = 0; double ownLoaderSince = -1; bool ownLoaderSaid = false;
    std::string heldBy; double heldSince = -1, heldAt = -1;   // the machine it stands still for (ahead, or behind while it backs), since when; heldAt: last seen so
    double cycleStart = -1, lastCycle = 0, upAt = -1;
    // fleet analytics counters (seconds spent in each phase while job is active and unpaused)
    double tDriving = 0, tWaitLoad = 0, tWaitDump = 0, tWaitLane = 0, tBlocked = 0;
    // operator KPIs (the job card's Performance): seconds in each phase of the cycle, every active tick in exactly one (KpiPh), and
    // what the waits were for (KpiWhy). Counted while its job runs and is not paused; zeroed with the counters above
    double kpiPh[6] = {}, kpiWhy[8] = {}; int kpiN = 0;   // (kpiN: its dumps since then)
    double riseS = 0, kgTop = 0, kgLow = 0, kgFellAt = 0, jerkAt = -1, jerkT = -1; int jerks = 0, jerkPh = 0; V2 jerkP; bool onEdge = false; int inTries = 0;   // emptying the body
    Dest dest;                       // where it goes when goal is -1 (machine.goto)
    Run resume = Run::Idle;          // blocked: what it was doing
    double personT = -100;           // when it last stood for a person: it waits until they are clear, it does not creep at them
    // coordination (board_route.cpp, Coordinate): every truck's plan ahead is seen by the others, and where two plans meet one goes first
    double ticket = 0;               // when this leg began (a loaded truck: a minute earlier): all else equal, the older goes first
    double sPlan = -1;               // where it means to stop on its route this tick, before it gives way to another's plan (-1: to its end)
    double resvHold = 1e18; std::string resvFor;   // where it stops to let resvFor through first (1e18: nowhere)
    double dodgeAt = 0;              // no new way round a standing machine before this
    // looking ahead while it drives: something that stands on its route further on. A way round it from a little ahead is asked for,
    // and taken only if it is clear and not much longer; meanwhile it drives on along the old one
    bool peeking = false, peekWay = false; int peekId = 0; double peekAt = 0, peekS = 0, wayBadS = -1; int peekLate = 0; std::string peekFor, noRound; std::map<std::string, double> peekNo;
    double vCap = 0;                 // no faster than this, m/s (0: the settings' speeds): a dozer grading
    bool ask = false; int planId = 0; bool planning = false; std::string legWhy, lastFail;   // a route is wanted, or being worked out: it stands braked
    bool mustBack = false; V2 stuckAt; double behindT = 0, noBackUntil = 0, swapT = 0, nearT = -1, noRoomT = -1, turnStandT = -1, turnFirstT = -1, swingD = 1e9, swingT = -1; bool swingHold = false;   // swing: how close its body came to another's while turning round, last look   // stuck: backs away from there and finds another way
    // stuck at run time (Unstick): how often on this leg, since when it pushes without moving, how long it has tried without headway; backing up its own track (freeLine, for
    // the rear axle); a stricter way asked for (as if loaded: gentle climbs, firm ground; a wider berth); blocked by it, and how often;
    // headway: where it was headT ago, and the last machine that held it up (blocker, blockerT): no headway behind one for long, it goes round
    int unstuck = 0; double standT = -1; double pushT = -1, tryT = 0, tryAt = 0, headT = -1, blockerT = -1; V2 headP; std::string blocker; bool freeing = false; std::vector<V2> freeLine; double freeT = 0; bool strict = false, stuckBlocked = false; int blockedN = 0; double retryIn = 30;
    std::vector<std::pair<V2, double>> stuckSpots;   // where it got stuck on this trip: its own next ways keep clear of it (only its own, and only till it gets there; live 18 Dec the board-wide "bad ground" was taken away)
    int backTries = 0;               // how often it stalled backing out and looked for another way
    // making way (MakeWay): it waits (its turn, a one-lane road) where another, going elsewhere, has to pass. It keeps its wait clear of that
    // one's way (clearOf, while clearUntil), and if it already stands in it, backs up its own route (wayLine, for the rear axle) to wayS
    bool makingWay = false; std::vector<V2> wayLine; double wayS = 0, wayS0 = 0, wayT = 0, wayNext = 0, clearUntil = 0; std::string clearOf; bool waySaid = false; V2 clearAt; double clearR = 0;   // (only that one's way within clearR of clearAt: the place it leaves, or where this one stood)
    bool backing = false, backingIn = false; double backS = 0; V2 backP; double backH = 0;
    int turnGoes = 0; double turnSince = -1, turnT = 0, turnG = 0;   // a turn in several goes: how often it was planned again, since when it has been at it (-1: not turning)
    int roll = 0;                    // a roller on a roll job: its id
    int bring = 0, bringTry = 0; V2 bringDig;   // a job's loader that starts far from its dig: the board drives it there for this job, then Steady Loader takes over (BringLoaders)
    // a tip, closed loop (TipStep): first its pose is checked (and put right by a creep, twice at most), then the body goes up and stays
    // up until the load is out; a load that will not come out gets two more raises at most, then the truck goes on and says so
    int tipPh = 0;                   // 0: checking where it stands, 1: body up and emptying
    double tipT0 = -1;               // when this tip began (one clock over all its raises)
    int tipCreeps = 0, tipRaises = 0, tipMisses = 0, creepDir = 0, tipStale = 0; double tipKgRaise = -1, kgDown = -1, downAt = -1, jerkKg0 = -1, lowerP0x = 0, lowerP0z = 0; int downRaises = 0, shakesAll = 0; bool rollDown = false; double creepAt = -1, creepPushT = -1, kgFirst = -1; V2 tipP0;
    bool intoPlant = false;          // it tips into a feeder or crusher: no forward shakes, the tail stays over the hopper
    double tipCarried = 0; bool tipKgKnown = false;   // what it came with (weight, or the loader's buckets) and whether that was weighed
    double estKg = 0;                // what the loader put in: its buckets' weights (the body's weight is often not known)
    double stuckKg = 0;              // what stayed in the body after the last tip gave up: only weight above this counts as a load
    bool kgLive = false;             // the body's weight read has been seen to go up: a read that stays 0 is not believed
    std::string tipFlag;             // "tipped, but 1.2 t stayed in the body": shown on its card until a tip goes right
    struct TipStat { double carried = -1, left = -1, lip = 0; bool weighed = false; int retries = 0, creeps = 0, misses = 0; bool flagged = false; double t = -1;
                     bool posed = false; double side = 0, turn = 0; int lineups = 0; } lastTip;   // lip: m short of the mark it stood, for the hopper; posed: how it stood (side: its tail to the left of the mark's line, m; turn: its back half against the mark's heading, rad); line-ups before it
    int tips = 0, tipsFlagged = 0, tipRetries = 0, tipMissesAll = 0; double tipLeftKg = 0;   // over the job
    int tipsPosed = 0, lineUpsAll = 0; double tipSideSum = 0, tipTurnSum = 0, tipSideMax = 0, tipTurnMax = 0;   // over the job: how far off the mark its tips were (abs)
    // lining up on the mark of a tip (LineUp): its tail off the mark's line, or its back half crooked, once it has backed in: forwards
    // along the mark's line to a staging point (steering back onto the line on the way) and straight back in again, three times at most
    int lineTries = 0; double lineErr = 0; bool posed = false;   // (lineTries over 10: it gave up, a try did not get it closer; lineErr: how far off before the last try, in tolerances)
    double poseSide = 0, poseTurn = 0;
    int inPulls = 0, inFails = 0; double inPushT = -1, pourSince = -1; bool tipTouched = false;
    // re-levelling at the load place (board_level.cpp): Steady Loader will not load a truck that leans too far, so it moves on to
    // flatter ground close by and stands again, twice at most per visit. leanSince: since when the loader has said so
    int relevels = 0; double leanSince = -1; std::vector<V2> levelTried;   // backing in: pulled forward to back in again (twice at most); how often it could not; since when it pushes and does not move
};
// ground a truck got stuck on that the map did not show (a stump, a bank, mud): kept for a while, and every route keeps clear of it
struct LoaderRun {
    std::string name; int job = 0;
    FleetLoaderReport rep{}; double repT = -1;   // the last report from Steady Loader (fleet_link.h)
    uint32_t orderVersion = 1;
    // its plan (FleetBoardPutPlan): the line it will drive, with when it gets to each point, and the ground it works on
    std::vector<V2> planP; std::vector<float> planT; V2 zoneP; double zoneR = 0, planAt = -1;
    double bucketPeak = 0;           // the most its bucket held on its way to the truck it loads (bucket_kg is 0 again once it is in)
    double waitSince = -1;           // since when it has said "full, waiting for a truck" (-1: it says something else)
    bool failNow = false; double failSeenT = -1e9;   // it says so now; when the board last acted on it
    double failAt = -1, failSeen = -1;   // when it last said its dig place has nothing to dig ("no material found along the dig line"...), and the last such the board acted on (DigFailTick)
};
struct MachineView {                 // what the board keeps about each machine between ticks
    Obs o; double seen = -1; V2 prevP; double prevT = -1; double vEst = 0; double hMotion = 0; bool hMotionKnown = false;
    double prevH = 0, hRate = 0;     // how fast it turns (rad/s, left +): a loader or digger that swings round
    V2 vel;                          // which way and how fast it goes (m/s), from where it went: people walking, say
    double movedT = -100;            // when it last moved or turned
    V2 restP; double restSince = -1;   // a person: where they have stood, not a centimetre off, and since when
    std::vector<V2> trail; bool recording = false; bool recOneLane = true; std::vector<V2> rec;
    V2 stillP; double stillSince = -1;   // where it has stood (within a metre) since when
    V2 workP; double workSince = -1, workR = 0;   // and the ground it has kept to (within 7 m) since when, as far out as it went
    // another player's machine (Obs::remote): the last news of it, i.e. when its place last changed, and how it went then
    struct Remote { V2 p; double h = 0, t = -1; V2 vel; bool moving = false, aged = false, gone = false, said = false; double jumpT = -100; } rem;
};
// ---- road works: dozers grade roads in passes; the board keeps an eye on how worn each road is (board_works.cpp)
struct GradeJob {
    int id = 0; std::string name;
    std::string dozer;               // the machine that grades
    bool feed = false;               // false: grade a road. true: push material up to a loader's dig face (`dig`)
    bool clear = false;              // clear the trees standing on the road (`road`) and `side` m beyond each edge, the blade through each stand of them
    double side = 3;                 // clearing: m beyond each edge of the `width` strip that is cleared too (0..15)
    int road = 0;                    // a drawn road (id > 0) or a road staked out in the game (id < 0)
    int dig = 0;                     // feed: the dig place the loader works at
    double reach = 25;               // feed: how far beyond the face the pushes start, m
    double width = 7;                // m: how wide a strip to grade; passes side by side cover it
    bool upkeep = false;             // start again by itself when the road's condition falls below `below`
    double below = 60;
    bool active = false;
};
int PassCount(double width, double tool, double overlap);           // passes side by side that cover a strip (board_works.cpp)
double PassOffset(double width, double tool, int pass, int passes);  // pass k's offset left of the road's line, the first on the right
enum class Grade { Idle, Raise, ToStart, Lower, Pass, Lift, Done, Waiting, Back, Full };   // Back, Full: feeding only
const char* GradeName(Grade g);
struct GradeRun {
    int job = 0; Grade st = Grade::Idle; std::string why;
    int pass = 0, passes = 0;        // the pass under way, and how many make the job
    double t0 = 0;                   // when this step began
    TruckRun tr;                     // the pass being driven (its path), followed as a truck follows its route
    bool transit = false;            // on its way to a pass's start through the board's own routes (runs[])
    bool controlling = false, releaseOnce = false;
    double metres = 0;               // driven with the blade down
    int pushes = 0;                  // feeding: pushes made
    std::vector<Path> plan;          // clearing: one pass through each stand of trees, worked out when it starts
    int rounds = 0;                  // clearing: how often it went over the road again for trees still standing
};
// another player's machine whose news stops while it moves is kept clear of where it may have gone for REMOTE_AGE s.
// After that (and for one that stands) it counts as standing where it was last seen, so trucks go round it and on.
constexpr double REMOTE_FROZEN = 1.5, REMOTE_AGE = 8, REMOTE_LEAD = 1.5, REMOTE_JUMP = 12;   // s, s, s, m/s (no machine goes faster)
// a person whose place has not changed at all for this long may be a figure left behind (a player who got into a machine,
// or left): the page says so, and the host may have the trucks pass it by for IGNORE_FOR, only while it stays put
constexpr double STALE_AFTER = 60, IGNORE_FOR = 120;
struct RoadWear {
    double metres = 0;               // driven by haul trucks over it since it was last graded (a loaded truck counts twice)
    double slow = 1; int slowN = 0;  // trucks' speed against what their route planned for it (1: as planned), a running mean
    double rough = -1;               // mean bumps of the ground along it from the survey, m (-1: no ground known)
    const void* roughOf = nullptr;   // the ground `rough` was read from
    double surface = -1; int spots = 0;   // the road condition's own score from the heights (roadcond.h; 0 smooth .. 100 wrecked; -1: not known), and its bad spots
    double graded = -1;              // when a dozer last finished it (board time; -1 never)
    int jobs = 0;                    // grading jobs finished on it
    int trees = 0; double wet = 0;   // trees standing on it; metres of it in water or soft wet ground (from the survey)
    std::vector<std::pair<V2, V2>> wetAt;   // where: each wet stretch, from one end to the other along the road
    const void* treesOf = nullptr;   // the survey those were read from
    double shape = 0;                // the road's line when bumps, wet and trees were read (moved or redrawn: read again)
};
struct LogLine { double t; int level; std::string text; std::string who; };   // level 0 info, 1 notice, 2 problem; who: the person whose command it came from
struct Actor { std::string id, name; };   // who sent a command: the web server knows them (web.h, Team); "" = this computer's own tools

struct Net; struct CostGrid; class NavWorker; struct NavOut; struct RouteAnswer; struct RouteAsk; struct ManualAsk; struct RoadIn;   // nav.h, manual.h
struct RoadConds; struct RoadFixAsk; struct CondOut;           // roadcond.h
class Board {
public:
    Board(); ~Board();
    void PlanOnOwnThread(bool on);   // false (tests): routes are worked out inside Tick
    // (tests) routes worked out inside Tick reach the truck this many seconds later, as from the game's thread; and the time spent planning in Tick
    void PlanDelay(double s) { std::lock_guard<std::mutex> l(mu); planDelay = s; }
    double PlanCpuMs() const { return planCpu; }
    int Flips() const { return flips; }   // (tests) how often two trucks' word on who goes first changed (a pair settled afresh the other way counts within 60 s, as in #33)
    int MeetFlips() const { return meetFlips; }   // (tests) the same, a pair settled afresh counted only within 10 s: in one meeting, not the next time round
    // ---- the game side (main thread)
    std::vector<Controls> Tick(const Snapshot& snap);
    void SetNav(NavData d);          // new ground or new grade-stick roads (any thread)
    // ---- the browser side (any thread)
    std::string State(bool full);                     // JSON for /api/state
    std::string Trails();                             // JSON for /api/trails
    std::string StatsCsv();                           // CSV export for /api/stats.csv
    Json Command(const Json& cmd, const Actor& who = Actor());   // /api/cmd: {"op": ...}; returns {"ok":true,...} or {"ok":false,"error":...}
                                                      // with "ver" (as State gave it) an edit of a place, road or job someone else changed since is refused: {"stale":true}
    std::string PlanJson();                           // the plan (places, roads, jobs, settings) for saving
    bool LoadPlan(const std::string& text, std::string* err, const Actor& who = Actor());
    void Note(int level, const std::string& text, const std::string& who = "");   // a line in the log from outside the board (someone joined)
    bool Dirty() { std::lock_guard<std::mutex> l(mu); bool d = dirty; dirty = false; return d; }
    bool DriveWhileSeated() { std::lock_guard<std::mutex> l(mu); return set.driveWhileSeated; }
    // the player honked, seated in `seated` at `pos`: the job truck waiting at a load place nearest (40 m) goes to tip, as "Loaded, go tip".
    // Returns the truck sent ("" none). One a honk; honks within 3 s of the last are ignored. Off when honkSend is off or seated in a hauler
    std::string HonkSend(const std::string& seated, V2 pos);
    bool HonkOn() { std::lock_guard<std::mutex> l(mu); return set.honkSend; }
    bool IsDirty() { std::lock_guard<std::mutex> l(mu); return dirty; }
    void MarkDirty() { std::lock_guard<std::mutex> l(mu); dirty = true; }
    // ---- Steady Loader (fleet_link.h), any thread
    int LoaderOrder(const char* loader, FleetLoaderOrder* out);
    int DigGrade(const char* loader, double* slope);
    int DigAdvance(const char* loader, double by, double* x, double* z);   // the face went back: the dig place follows it along its line (board_site.cpp)
    // a dig place's grade: from its stick group (a plane through the nearest sticks), else the height set; n: sticks it used
    bool GradeOf(const Place& d, double& y, double& slope, int* n = nullptr) const;
    std::vector<GradeStick> gradeSticks;
    void LoaderReport(const char* loader, const FleetLoaderReport* rep);
    // ---- excavators as a job's loader (board_digger.cpp, fleet_link.h FleetDiggerSetup), any thread
    int DiggerGet(const char* machine, FleetDiggerSetup* out);
    void DiggerPut(const char* machine, const FleetDiggerSetup* in);
    void LoaderPlan(const char* loader, const FleetPlan* plan);   // the loader's plan, and the trucks' near it (fleet_link.h)
    int TruckPlan(const char* loader, int i, FleetPlan* out);
    int LoadWay(const char* loader, FleetLoadWay* out);           // the way into its load place, and a truck that waits for it (fleet_link.h)
    int KeepOuts(int i, FleetKeepOut* out);                       // the i-th keep-out zone that is on (fleet_link.h; board_keepout.cpp)
    std::vector<KeepOut> KeepOutList() { std::lock_guard<std::mutex> l(mu); return keepOuts; }
    // ---- road condition (roadcond.h), any thread
    std::shared_ptr<const RoadConds> RoadCond();      // the latest, worked out off the tick when the ground or the roads change (null: not yet)
    std::vector<std::vector<V2>> RoadLines();          // every road's line (staked and drawn): where the survey reads the fine ground
    // what "road.fix" (the page's roll / regrade button) does: called under the board's lock, so it must not call back into
    // the board's public methods. Returns the command's answer ({"ok":true,...}). Not set: the answer says nothing does it yet
    void SetRoadFixHook(std::function<Json(const RoadFixAsk&)> fn) { std::lock_guard<std::mutex> l(mu); fixHook = std::move(fn); }
    // the controls lab: the machine whose raw inputs the browser watches
    void SetLog(void (*fn)(const char*)) { logFn = fn; }
    void SetTrace(void (*fn)(const char*)) { traceFn = fn; }   // lines for the mod's own log file only (rolllog.h): not the page, not the game's log

    // for tests
    const std::map<std::string, TruckRun>& Runs() const { return runs; }
    const std::vector<Place>& Places() const { return places; }
    static constexpr double TURN_AGE = 20;   // s standing before one that waits by the place, or at a spot, counts by how long it has stood
    double TurnToGo(const TruckRun& t, const Place& gp) const; double TurnToGo1(const TruckRun& t, const Place& gp) const;        // how far it counts as being from the place, for whose turn is next (board_wait.cpp)
    void TurnState(const Place& p, Json& o) const;                    // whose turn at a load or dump place, and who is next (for the state)
    bool StandsShort(const TruckRun& t) const;                        // it waits a little short of its waiting spot or stand, having tried (board_wait.cpp)
    bool AtWaitSpot(const TruckRun& t) const;                         // it stands at its waiting spot (board_wait.cpp)
    const Net* TheNet() const { return net.get(); } const CostGrid* Ground() const { return ground.get(); } double NavMs() const { return navMs; }
    double Now() const { return now; }
    double StateLockedMs() const { return stateLockedMs; }   // the CPU time the last State() held the lock
    // ---- what the board costs the game's thread (wall-clock ms; never used to decide anything). Every 3600 ticks (a minute) a
    // "cost:" line goes to the mod's log (not the page's), and the last minute's numbers are "perf" in the state
    struct PerfStat { double sum = 0, max = 0; int n = 0; void Add(double ms) { sum += ms; if (ms > max) max = ms; n++; } double Avg() const { return n ? sum / n : 0; } };
    void PerfGlue(double ms);        // the game's glue: its whole tick (reading the site, Tick, writing the inputs), each tick

private:
    std::mutex mu; double stateLockedMs = 0;
    // (perf) this minute's: Tick, its wait for the lock (a state being made holds it), Coordinate, one truck's step; under mu
    struct PerfWin { PerfStat tick, lockWait, coord, truck; int ticks = 0; double wall0 = 0; } perf;
    // the glue's whole tick, and the states made: whole, and with the lock held; under perfMu (State counts after it let go of mu)
    std::mutex perfMu; PerfStat perfGlue, perfState, perfStateLock; int perfStateFull = 0;
    Json perfLast;                   // the last whole minute, for the state (under mu)
    void PerfRoll();
    // the state's big parts that seldom change, as text: made outside the lock from what they were made of, kept until that changes
    std::mutex partsMu; std::shared_ptr<const RoadConds> condTextOf; bool condTextHooked = false; std::string condText;
    std::shared_ptr<const Net> linksTextOf; std::string linksText;
    double now = 0; bool host = true; std::string seated;
    double honkT = -100; int honkN = 0; bool honkNone = false; std::string honkText;   // the last honk that was taken: when, how many so far, what it did (the page shows it)
    std::map<std::string, MachineView> mach;
    std::vector<Place> places; std::vector<Road> roads; std::vector<Job> jobs; Settings set; std::vector<RollJob> rolls;
    std::map<std::string, TruckRun> runs; std::map<std::string, LoaderRun> loaders;
    std::deque<LogLine> log; int logSeq = 0; void (*logFn)(const char*) = nullptr; void (*traceFn)(const char*) = nullptr; double traceAt = -1e9; void Trace(const char* fmt, ...); void TraceMachines();
    int nextId = 1; bool dirty = false; std::string labWatch; double lastSetOff = -100;
    // a short hand test of one machine's controls (the controls lab): what it does, and what changed
    struct Test { std::string what; double t0 = 0, until = 0; Controls c; V2 p0; double h0 = 0, g0 = 0, bed0 = 0, blade0 = 0; bool bedKnown = false, hKnown = false, bladeKnown = false, done = false; int nctl0 = 0; float ctl0[57] = {}; };
    std::map<std::string, Test> tests;
    std::string StartTest(const std::string& name, const std::string& what);
    // road graph (rebuilt when roads change)
    struct SecLock { int entry = -1; std::set<std::string> users; struct Wait { int entry; double since, asked; }; std::map<std::string, Wait> waiting; double lastEnter = -1; };
    std::set<std::string> hintSaid;   // passing places proposed in the log already
    std::set<std::string> tightSaid;  // a drawn way in or out too tight for a truck, said in the log already (truck, place, the numbers)
    std::shared_ptr<const Net> net; bool graphDirty = true;   // graphDirty: the roads changed, the net is out of date
    // the ground and the grade-stick roads (SetNav). With them, nets and routes are made on the worker's thread
    struct StakedRoad { std::string key, name; int id = 0; std::vector<V2> pts; std::vector<double> grade; };
    struct RoadPref { int id = 0; std::string name; int lanes = 0; bool removed = false; };   // what was set for a grade-stick road; lanes 0: from the ground
    std::vector<StakedRoad> staked; std::map<std::string, RoadPref> prefs; int lastStaked = 0;
    std::shared_ptr<const NavGrid> navGrid; bool gridDirty = false, netBusy = false; int netId = 0; double navMs = 0;
    std::shared_ptr<const CostGrid> ground; std::shared_ptr<NavOut> navOut; std::unique_ptr<NavWorker> worker; bool ownThread = true;
    double planDelay = 0, planCpu = 0; std::vector<std::pair<double, RouteAnswer>> lateAnswers;
    // road condition: worked out on the worker's thread, at most every 2 s, when the ground, the fine ground or the roads changed
    std::shared_ptr<const OreGrid> oreGrid, orePrev;   // the ground's material (null: not known), and as it was one survey before (for what was dug: OreBites)
    uint32_t oreSeq = 0;                      // goes up with every new oreGrid
    std::shared_ptr<const FineGround> fineGround; std::shared_ptr<const RoadConds> conds; std::shared_ptr<CondOut> condOut;
    bool condDirty = false, condBusy = false; double condAt = -1e9; int condVer = 0; std::function<Json(const RoadFixAsk&)> fixHook;
    void PumpCond(); Json CondJ() const; Json RoadFix(const Json& c);
    void PumpNav(); void InstallNet(std::shared_ptr<const Net> n, std::shared_ptr<const CostGrid> g); void AskRoute(TruckRun& r, const MachineView& m, const V2* from = nullptr, double fromH = 0);
    // what stands about that a route should keep clear of: points along each body, how far to keep from them where it can and at least
    // (ahead: only what has stood a few seconds, for looking ahead along a route)
    struct Stand { std::string name; std::vector<V2> pts; double soft = 0, hard = 0; };
    std::vector<Stand> Standing(const TruckRun& r, bool ahead) const;
    void LookAhead(TruckRun& r, const MachineView& m); bool TakePeek(TruckRun& r, RouteAnswer& a); bool WayAhead(TruckRun& r, double badS); bool TakeWay(TruckRun& r, RouteAnswer& a); void Splice(TruckRun& r, const RouteAnswer& a);
    bool GoalOf(const TruckRun& r, Place& out) const; Json DestJ(const TruckRun& r) const;
    bool SideStep(TruckRun& r, const MachineView& m, const MachineView& b);
    bool TipEdge(const MachineView& m, Place& gp, std::string* into) const;   // a tip at a drop: the place moved so that the body hangs over it
    bool PlantDump(const std::string& plant, const double* hint, double axleBack, Place& out, std::string& why, bool& wall) const;   // a dump at a feeder or crusher, from the ground round it (board_route.cpp)
    std::string tipInto;             // (while one backs in to a tip: the feeder or crusher it tips into, which is meant to be right behind it)
    bool BackIn(TruckRun& r, const MachineView& m, const std::string& to, Controls& c);
    // tipping (TipStep): the place the body should hang over, and how far off it the truck stands (+: ahead of it, it must go back)
    bool TipTarget(const TruckRun& r, const MachineView& m, Place& gp, bool& plant) const;
    void TipStep(TruckRun& r, const MachineView& m, const Job* j, Controls& c);
    void KeepTurn(TruckRun& r);
    void TipDone(TruckRun& r, const MachineView& m, const Job* j);
    void KpiTruck(TruckRun& r, const MachineView& m, double dt); void KpiTick(Job& j, double dt); Json KpiJ(const Job& j) const; void KpiReset(Job& j);   // operator KPIs (board.cpp)
    bool PullForward(TruckRun& r, const MachineView& m, const std::string& to, bool lineup = false, bool* blocked = nullptr);
    // lining up at a tip: how its tail and back half stand to the mark's line, how close is close enough, and putting it right
    void PoseAt(const MachineView& m, const Place& gp, double& side, double& turn) const;
    void LineTol(bool plant, double& side, double& turn) const;
    bool LineUp(TruckRun& r, const MachineView& m, const std::string& to, bool plant, double side, double turn, bool& blocked);   // false: it stays and tips where it stands (blocked: no room ahead)   // a back-in that failed near its mark: forward along the mark's line and in again
    // load places on a slope: where trucks stand instead (the flatter stand a few metres on that a truck had to move on to, to be
    // loaded), for the place's pose `at`/`atH`; gaveUp: none was level enough, the card says to move the place
    // leanDeg: the most a truck was refused for there (nose: nose up or down); mapOn/mapRatio: the ground the stand was last judged
    // on, and its lean there as a share of what the loader takes (the ground changing under it: the place moves before a truck comes)
    struct LevelStand { V2 at; double atH = 0; bool has = false, gaveUp = false; V2 p; double h = 0; double leanDeg = 0; bool leanNose = false; const void* mapOn = nullptr; double mapRatio = -1; };
    int levelVer = 0;   // (bumped when a stand or a lean found there changes: the place's ground check looks again)
    std::map<int, LevelStand> levelAt;
    LevelStand& LevelOf(const Place& p);
    bool StandFor(const Place& lp, V2& p, double& h);                          // the flatter stand to plan to at load place lp (false: the place itself)
    bool LoadRefused(const Job& j, const TruckRun& r, double& deg, double& lim, bool& nose) const;   // its loader says it leans too far to load
    bool Relevel(TruckRun& r, const MachineView& m, const Job& j, double deg, double lim, bool nose);  // on to flatter ground (false: nowhere)
    bool LevelStep(TruckRun& r, const MachineView& m, Job& j);                  // Loading: refused for its lean a while, it moves on (true)
    bool FindLevelLoad(const Job& j, const Place& lp, double k, V2& at, double& h, double& lean) const;   // the nearest level stand for a job's load place
    bool MoveLoadLevel(Job& j, Place& lp, double k, const std::string& why);    // moves the load place there, the trucks on their way told (false: nowhere)
    void LoadLevelTick();                                                       // the ground under a load place's stand changed for the worse: moved before a truck comes
    void StandNotes(const Place& p, int& level, std::vector<std::string>& notes);                                   // the place's ground check: where the trucks stand, and the lean found there
    std::map<int, double> lipShort;  // tips into a plant: how far short of the mark the tail met its hopper (learned at the first touch)
    struct Carry { bool loaded = false; int buckets = 0; double est = 0; };
    std::map<std::string, Carry> carry;
    bool Pouring(const std::string& loader, const std::string& truck) const;   // the loader is emptying a bucket into it right now   // a truck taken off a job: what it had in its body, for when it is put back on (not when it left the site)
    void HingeRate(TruckRun& r, const MachineView& m, Controls& c);   // brings the hinge round only as fast as it rolls
    bool Manoeuvre(TruckRun& r, const MachineView& m, const std::string& to, Controls& c);   // the next leg of path.turn; false: wait for a new route
    double BackAlong(TruckRun& r, const MachineView& m, const std::vector<V2>& line, Controls& c, double& lat, double& hr, double& want, std::string& what);
    double BehindLimit(const MachineView& m, std::string& what) const;
    void Held(TruckRun& r, const std::string& by);   // it stands still for `by` (a machine's name) this tick (LoadWay: the loader learns it)
    std::map<int, std::vector<V2>> loadWays;          // the way the last truck planned into each load place (LoadWay, when no truck plans one now)
    std::string FreeRoadName() const; void RoadsChanged();
    // editing the board's roads (board.cpp): a road cut in two at a point ("road.split"), two that meet made one ("road.join"),
    // and a name as asked for (trimmed, 40 at most, another road's gets " (2)"). What refers to a road by its id goes with it
    Json RoadEdit(const std::string& op, const Json& c);
    bool RoadName(const std::string& want, int self, std::string& out, std::string& err, const std::string& adopting = "") const;   // adopting: the key of a game road the road is copied from (its name is not taken)
    // a road built in the game that a board road was copied from ("from"): the copy stands for it. It is left out of the net (an empty
    // line in its place: net->info stays one per road, in order), the road condition, wear and the fill sites' roads
    bool Adopted(const std::string& key) const;
    // taken off the board by hand (its sticks still stand in the game). It stays in "staked", as an adopted one does, so that ids and order hold
    bool Removed(const std::string& key) const;
    bool LeftOut(const std::string& key) const { return Adopted(key) || Removed(key); }
    void RoadWorksStop(int id, const char* why);   // a roll, a regrade or a grading job under way on the road: stopped (they hold its old line)
    void ForgetConds(int a, int b);                // the roads' condition as last read, without these two (read again soon)
    int condSkip = 0;                              // a reading of the roads' condition with ver up to this was begun before roads were cut or joined: not taken
    std::map<int, SecLock> locks; std::map<int, std::string> goalLock;   // place id -> the truck whose turn it is
    // Coordination: each truck's claim is the way it will sweep in the next minute or so (a turn in several goes, backing out, its
    // route up to where it means to stop, backing in), every 2 m with when its nose gets there and when its tail has gone. Where two
    // claims meet at about the same time, one goes first: settled once for the pair (`firstOf`) and kept while they still meet, so the
    // two never change their minds in turn. The other stops short of where they meet, clear of the first's way, until it has gone by
    struct Claim { std::vector<V2> p, d; std::vector<float> s, tIn, tOut; std::vector<int> sec; double x0 = 1e300, z0 = 1e300, x1 = -1e300, z1 = -1e300; bool committed = false; };
    std::map<int, V2> exitAt;          // where each place was when its way out was seen
    std::map<int, Claim> exitWays;   // each place's last way out (the one leaving it: its back-out and first 100 m off the road): those who wait their turn there wait clear of it
    std::map<std::string, Claim> claims; double claimsAt = -1; std::map<std::string, std::pair<double, std::string>> holdsNow;
    struct First { std::string who, why; double seen = 0, since = 0; };
    std::map<std::pair<std::string, std::string>, First> firstOf;
    std::map<std::pair<std::string, std::string>, std::pair<std::string, double>> lastFirst; int flips = 0, meetFlips = 0; std::map<std::pair<std::string, std::string>, double> saidNeither;   // the last word for each pair, and how often a pair's word changed (the benchmark)
    void Coordinate();
    bool ClaimOf(const TruckRun& r, const MachineView& m, Claim& c) const;
    bool GoesFirst(const std::string& a, const std::string& b) const;   // a and b meet, and a goes first
    // people the trucks pass by for a while, at the host's word: only one that has not moved at all for a long time (a figure
    // the game left behind, it may be), and only while it stays exactly where it was (it moves: it counts again at once)
    struct Ignore { double until = 0; V2 at; };
    std::map<std::string, Ignore> ignored;
    double StillFor(const MachineView& o) const { return o.o.kind == Kind::Person && o.restSince >= 0 ? now - o.restSince : 0; }
    bool Ignored(const std::string& name, const MachineView& o) const;
    std::string PersonWhat(const std::string& name, const MachineView& o, const char* where) const;   // "a person (walker_2) 6 m ahead"

    void Log(int level, const char* fmt, ...);
    Place* FindPlace(int id); const Place* FindPlace(int id) const; int NearestPark(V2 p) const; Job* FindJob(int id); Job* JobOfTruck(const std::string& t); Job* JobOfLoader(const std::string& l);
    const MachineView* Mach(const std::string& n) const;
    int BucketsFor(const Job& j, const std::string& truck) const;
    double LoadBack(const std::string& loader) const;     // how much further from its dig a truck is put for it than for the game's own loader, m
    void FitBuckets(Job& j, const std::string& before);   // another loader was put on it: as much a truck as before, in that one's buckets
    void BuildGraph();
    Path Route(V2 from, double heading, const Place& goal);
    void LaneSpans(Path& p) const;                            // (without the ground) the one-lane sections on a route, from its points' tags and where it runs along one
    bool TryChain(TruckRun& r, size_t spanIdx);
    V2 EndOf(const Path& p, const Span& sp) const;           // the end of the one-lane road itself where this route comes off it (it may turn off a little before)
    double GoalHold(const TruckRun& r) const;                // where it waits for its turn at the place it goes to
    int RoomAfter(const TruckRun& r, size_t last) const;     // how many more trucks fit past a one-lane stretch (99: no limit)
    double PlaceHold(const TruckRun& r, double end) const;
    const Claim* ExitWay(int goal) const;   // GoalHold, kept clear of the place's way out (no further back than end)
    // a stand by a load place at the end of a one-lane road, clear of the way in and out, the loader's ground and the lane, where
    // the next truck waits its turn while one is loaded (found again every few seconds; ok false: none)
    struct QStand { V2 p; double h = 0; bool ok = false; double at = -1e9; V2 gp; double gh = 0; };
    mutable std::map<int, QStand> qStands;
    bool QueueStand(const TruckRun& r, V2* p = nullptr, double* h = nullptr) const;
    // waiting spots the user set on a load or dump place (board_wait.cpp)
    static constexpr size_t MAX_WAITS = 12;
    std::map<int, std::pair<double, std::string>> waitOff;           // place -> its spots are not tried until then (no way to one), and why
    static void WaitFromJ(Place& x, const Json& q); void WaitJ(const Place& p, Json& o) const; void WaitState(const Place& p, Json& o) const;
    std::string WaitRead(Place& pl, const Json& c, std::vector<std::string>& warn);   // place.set's waits ("": fine)
    static std::string WaitName(const Place& pl, size_t i);
    bool WaitSpotBad(const Place& pl, size_t i, std::string* why = nullptr) const;   // on another place's mark, in a keep-out zone, ...: never used
    int WaitSlotFree(const TruckRun& r, int from = 0) const; bool WaitBehind(const Place& gp, int k, const std::string& but) const; int WaitSlots(int goal) const;
    bool PlaceCleared(const TruckRun& r, const Place& gp, std::string* by);   // the truck that was at the place before (its "clearing") is well away: one at a waiting spot may set off
    bool WaitStep(TruckRun& r, const MachineView& m, double sStop);   // to a free spot when it is about to stop for its turn; off again when the spot goes
    void WaitFailed(TruckRun& r, const std::string& why);
    bool QueueFree(const TruckRun& r) const;                 // there is such a stand, and no other truck goes to it
    double HoldBefore(const TruckRun& r, size_t idx) const;  // where it waits before a one-lane stretch, clear of those who come out
    void ReleaseLocks(TruckRun& r, bool all);
    void JoinLock(TruckRun& r, const Span& sp);   // it is on that section already (a new route, a new net): it holds it
    void RefreshLocks();                          // a section's direction from those still on it
    bool PassingWaiters(const TruckRun& r, const MachineView& m, int sec) const;   // just off a one-lane road, and not yet past those who wait to go on
    void ReleaseGoal(TruckRun& r); void ReleaseLeaving(TruckRun& r);
    void StartLeg(TruckRun& r, const MachineView& m, Run st, int goal, const char* why);
    Job* LoadPoint(TruckRun& r, Job* j, V2 from); void GroupsTidy();
    void StepTruck(TruckRun& r, const MachineView& m, Controls& c);
    double Follow(TruckRun& r, const MachineView& m, double sStop, Controls& c, double vmax);
    double ObstacleLimit(TruckRun& r, const MachineView& m, std::string& what);
    void Unstick(TruckRun& r, const MachineView& m, Controls& c, const char* how); bool Freeing(TruckRun& r, const MachineView& m, Controls& c);
    bool KeepClear(TruckRun& r, const MachineView& m, double L, double& sStop); void MakingWay(TruckRun& r, const MachineView& m, Controls& c);
    double ClearOfClaim(const TruckRun& r, const Claim& B, double upTo, double down) const;
    void LearnBad(TruckRun& r, V2 at, const char* what); void ForgetChanged(const CostGrid& was, const CostGrid& now);
    bool Predict(const std::string& name, const MachineView& o, double t, V2& p, double& h, double& g) const;   // where it will be in t s
    bool PlanFor(const std::string& loader, double& horizon) const;   // its plan is fresh (FleetBoardPutPlan)
    struct ParkState { bool on = false; double stillSince = -1, seen = -1; int ons = 0, offs = 0; }; std::map<std::string, ParkState> parkHold;
    void ParkHold(Controls& c);   // the parking brake with a hold: set once, released once
    void RemoteNews(MachineView& mv, const Obs& o);                          // another player's machine: lag, freezes, jumps
    double RemoteSwept(const MachineView& o, std::vector<V2>& body) const;   // adds where it may be by now; returns the extra room to keep
    std::string RemoteNote(const TruckRun& r) const;                         // what the card says about one it waits for
    void BackTo(TruckRun& r, double v, double want, double most, Controls& c);
    void SpeedTo(TruckRun& r, double vNow, double want, Controls& c);
    void StopRun(TruckRun& r, const char* why);
    void JobChanged(Job& j);
    // what is in its body says whether it goes to load or to tip (when the game says how much): loaded or not, and a note for the log
    bool LoadedNow(TruckRun& r, const MachineView& m, const Job* j);
    struct Checked { const void* on = nullptr; V2 p, dig; double h = 0, digH = 0; int lv = -1; Json j; };   // a place's ground, looked at once for each ground and spot
    std::map<int, Checked> checks; void CheckPlaces(); bool Better(const Place& p, V2& at, double& h) const;
    Json PlaceJ(const Place& p) const; Json RoadJ(const Road& r) const; Json JobJ(const Job& j) const; Json SettingsJ() const;
    void ReadSettings(const Json& j);
    Json CommandLocked(const Json& cmd);
    // several people at once: every place, road and job has a version, so that an edit made on an old view of it is refused
    struct Ver { int v = 0; std::string sig, name; bool gone = false; std::deque<std::pair<int, Actor>> by; };   // by: the latest changes, version and who
    std::map<std::string, Ver> vers; int planSeq = 0; Actor actor;   // actor: whose command runs now
    void Revise(); Json Stale(const Json& c); void Tell(const Json& c, const Json& r, const std::string& oldName);
    const Ver* VerOf(const std::string& key) const { auto it = vers.find(key); return it == vers.end() ? nullptr : &it->second; }
    std::string LoaderStatus(const Job& j) const; std::string WaitsFor(const Job& j) const;
    bool LoaderFar(const Job& j) const; Dest BringTo(const Job& j, const Place& dig, int tryN) const; void BringLoaders();   // a job's loader that starts far from its dig

    // ---- road works (board_works.cpp)
    std::vector<GradeJob> gradeJobs; std::map<std::string, GradeRun> grades; std::map<int, RoadWear> wear;
    double worksT = -1, wearT = -1; std::map<std::string, V2> wearPrev;
    bool RoadLine(int id, std::vector<V2>& pts, std::string* name = nullptr, bool* oneLane = nullptr) const;
    GradeJob* FindGradeJob(int id);
    double Condition(int road, const RoadWear& w, double len, Json* parts = nullptr) const;   // 0 worn out .. 100 just graded
    Path PassPath(const GradeJob& j, int pass, int passes) const;
    double PileAt(const GradeJob& j) const;
    std::vector<Path> TreePasses(int road, double width, int* trees = nullptr, double side = 0, int* away = nullptr) const;   // clearing: a pass through each stand of trees on the road's strip and `side` m beyond its edges (away: trees beside it where the dozer cannot go)   // feed: how high the pile stands at the face, m over the loader's ground (-1: not known)
    void WorksTick(std::vector<Controls>& out);
    void WearTick();
    void StepGrade(GradeRun& g, GradeJob& j, const MachineView& m, Controls& c);
    void StopGrade(GradeRun& g, const char* why);
    void WorksStopAll();
    void WorksRelease(const std::string& machine, const char* why);   // stopped or sent elsewhere from the board
    Json WorksCommand(const Json& c);
    Json WorksJ() const; Json GradeJobsJ() const;
    void WorksLoad(const Json& plan);

    // ore sites (board_site.cpp)
    std::vector<DigSite> sites;
    DigSite* FindSite(int id); Job* JobOfSite(int id);
    void SiteCells(DigSite& s, const V2* from);                   // the dig points, from the outline, heading and step (from: the loader)
    double SiteGround(const DigSite& s, int i) const;             // the mean ground height over a point's cell (NAN: not known)
    void SiteGo(Job& j, DigSite& s, const char* why);             // the job's dig place (and when it has gone far, its load spot) to the current point
    void SiteTick();                                              // dug down, or enough loads: on to the next point
    // ore first (board_site.cpp): the ground's material over a strip ahead of a dig point, facing u: along it from a0 to a1, half wide
    using OreLook = fb::OreLook; using DigSpot = fb::DigSpot;
    OreLook OreIn(V2 p, double h, double a0, double a1, double half) const;
    OreLook CutOre(V2 p, double h, bool graded, double gy, double gs) const;   // what a loader digging there cuts first (see board_site.cpp)
    OreLook DigOre(const Place& dig) const { double gy = 0, gs = 0; bool graded = GradeOf(dig, gy, gs) && (dig.hasGrade || dig.gradeGroup >= 0); return CutOre(dig.p, dig.h, graded, gy, gs); }
    void OreBites(Job& j, const Place* dig);                      // what came out of the ground at the dig place since the last survey: ore or not
    OreLook SiteOre(const DigSite& s, int i) const;               // over a point's cell
    int SiteNext(Job& j, DigSite& s, int from);                   // the next point to dig from `from` on (passing over those down to grade or with no ore); size(): none
    bool SiteOreKnown(DigSite& s);                                // the site has ore on top somewhere (so points without it are passed over)
    void OreTick();                                               // plain jobs: the card's note (where ore lies close by: advice, it is not moved there), the ore floor
    double FaceAt(V2 p, double h) const;                          // how far the ground ahead of a dig point (2 to 8 m along its line) stands over its foot (NAN: not known)
    bool DigTried(const Job& j, V2 p) const;                      // the loader found nothing to dig near there before
    V2 DigHome(Job& j, const Place& dig);                         // where the user last put the job's dig place (the board's moves are measured from there)
    bool FindDigSpot(const Job& j, const Place& dig, V2 home, double near, double reachLoad, double minOre, bool preferOre, DigSpot& out, bool* inWay) const;
    bool Diggable(V2 p, double h, bool graded) const;             // a loader gets something there: a grade to cut to, or a face
    void DigFailTick();                                           // the loader says there is nothing to dig at its dig place: an ore site goes on to its next point; a plain job's card asks the user to move it
    std::string SetJobSite(Job& j, int id);
    Json SiteJ(const DigSite& s, bool progress) const;
    Json SiteCommand(const std::string& op, const Json& c);       // site.set, site.del, site.skip, site.reset
    void SitesToPlan(Json& plan) const; void SitesFromPlan(const Json& plan);
    // excavators (board_digger.cpp): each one's setup, kept with the plan
    struct DiggerCal { FleetDiggerSetup s{}; double askT = -1, putT = -1, runT = -1; bool fresh = false; };   // runT: it began; fresh: a setup just done, not yet acted on (DiggerTick)
    std::map<std::string, DiggerCal> diggerCals;
    bool IsDigger(const std::string& n) const;
    std::string DiggerNotReady(const std::string& n) const;           // "" or why a job may not start with it as its loader
    std::string DiggerWaits(const std::string& n) const;              // asked and not begun: what the board sees holding it ("" when nothing)
    std::string DiggerCannot(const std::string& n) const;             // "" or why it can never be a job's loader (not an excavator Steady Loader can read)
    std::string DiggerAsk(const std::string& n);                      // ask for its setup run: "" or why not now (seated, a slope, no host...)
    void DiggerWithdraw(Job& j, const char* why);                     // a job that waited for its excavator's setup no longer does: the ask is taken back
    void DiggerTick();                                                // each tick: a setup that finished starts the job that waited for it
    Json DiggerJ(const std::string& n) const; Json DiggerCommand(const std::string& op, const Json& c);   // digger.setup, digger.forget
    void DiggersToPlan(Json& plan) const; void DiggersFromPlan(const Json& plan);
    bool DiggerLoadSpot(const std::string& n, V2 dig, Place& lp) const;   // where a truck stands to be loaded by it
    double DiggerKeep(const std::string& n) const;                    // m a truck coming to it keeps from its middle
    bool DiggerBand(const std::string& n, double& lo, double& hi) const;   // how far from it it digs (set up: as digger.h's Start takes it)
    void DiggerSnapDig(const std::string& n, V2& dig);                // a dig place too near or too far: moved into that
    std::string DiggerDigOff(const std::string& n, V2 dig) const;     // "" or why it cannot dig there
    // keep-out zones (board_keepout.cpp): polygons no machine drives into. Stamped on the ground the planner uses (CostGrid::keep);
    // a change re-plans every route that crosses one, and stops road works that run through one
    std::vector<KeepOut> keepOuts; unsigned keepSeq = 1; bool keepDirty = false; double keepWorksAt = 0;
    KeepOut* FindKeepOut(int id);
    Json KeepOutCommand(const std::string& op, const Json& c);       // keepout.set, keepout.del
    Json KeepOutsJ(bool state) const;                                // for the plan, or the state (with what each one covers)
    void KeepOutsToPlan(Json& plan) const; void KeepOutsFromPlan(const Json& plan);
    void KeepOutsChanged();                                          // new ground for the planner, routes through them asked again, works stopped
    const KeepOut* KeepOutAt(V2 p, double margin) const;             // the zone that is on at p (or within margin of it), or null
    const KeepOut* KeepOutOnLine(const std::vector<V2>& line, double half) const;   // the first zone that is on that a line (a strip half m wide) crosses
    void KeepOutWorks();                                             // road works (roller, grader, regrade) that run into a zone: stopped, saying why
    // ---- ways drawn by hand (manual.cpp): entry and exit paths of places, waypoints, exact roads
    std::vector<Waypoint> ways;
    Json ManualCommand(const std::string& op, const Json& c);     // way.set, way.del, path.check
    std::string ManualPlaceRead(Place& pl, const Json& c, V2 oldP, double oldH, std::vector<std::string>& warn);   // place.set's entry, exit, entryRev, exitRev ("": fine)
    std::string ManualJobRead(Job& j, const Json& c);             // job.set's viaLoad, viaDump, route
    void ManualJobState(const Job& j, Json& o) const;             // the state's extra: its drawn route's ground warnings
    void ManualRoads(std::vector<RoadIn>& in) const;              // the jobs' drawn routes, as exact roads of the net
    void ManualPlaceJ(const Place& p, Json& o) const; void ManualPlaceState(const Place& p, Json& o) const;
    void ManualJobJ(const Job& j, Json& o) const; void ManualJobFrom(Job& j, const Json& q) const;
    void ManualToPlan(Json& plan) const; void ManualFromPlan(const Json& plan); Json WaysJ() const;
    std::shared_ptr<const ManualAsk> ManualFor(const TruckRun& r, const MachineView& m, RouteAsk& q);   // what AskRoute hands the planner for this leg
    void ViaPassed(TruckRun& r) const;                            // the leg's waypoints it has driven past
    static void PlacePathsMoved(Place& pl, V2 oldP, double oldH); // a place moved and turned some other way than place.set: its drawn ways go with it
    // fill sites (board_fill.cpp). A truck bound for one goes to one of its spots: the goal SPOT0 + site * 1024 + spot
    static constexpr int SPOT0 = 1 << 24;
    static bool IsSpot(int goal) { return goal >= SPOT0; }
    static int SiteOf(int goal) { return goal >= SPOT0 ? (goal - SPOT0) / 1024 : 0; }
    int groundGen = 0;
    mutable std::map<std::string, double> fillStand;   // since when a truck that has just tipped stands waiting for something else               // counts new ground: a spot tipped on older ground may be looked at again (filling to a height)
    bool LaySpots(Place& site, const std::vector<FillSpot>& old);   // its spots over the area (false: too many); tips kept where spots stay
    void AimSite(Place& site, const Job* j);   // h towards where the trucks come from, while it is not set by hand
    void FillForJob(const Job& j);   // a job has just been given it: it faces that job's load spot
    FillSpot* SpotOf(int goal); const FillSpot* SpotOf(int goal) const;
    bool SpotPlace(int goal, Place& out) const;          // where a truck stands to tip there, and the way it faces
    const Place* PlaceOrSpot(int id, Place& tmp) const;   // a place, or the stand of a fill spot
    bool SpotOpen(const Place& site, const FillSpot& s) const;   // it wants a load
    int PickSpot(const TruckRun& r, const Place& site) const;    // the next spot for this truck (a goal), 0: the site is full
    bool FillWait(const TruckRun& r, std::string* who) const;    // another tips too close to its spot: it waits its turn
    void SpotTipped(int goal); void SpotFailed(int goal);
    void FillRelaid(int site, const std::vector<FillSpot>& old);   // its spots were laid again: trucks on their way pick again
    std::string FillFull(const Place& site) const;
    Json FillState(const Place& site) const; void FillPlaceJ(const Place& p, Json& o) const; void FillFromJ(Place& x, const Json& q);
    Json FillCommand(const std::string& op, const Json& c);

    // ---- roll jobs (board_roll.cpp), on the road works' hooks
    RollJob* FindRoll(int id); RollJob* RollOf(const std::string& roller);
    std::string RollPlan(RollJob& rj, const MachineView& m);   // works out the strips and bays; "" or why not
    void StepRoll(TruckRun& r, const MachineView& m, Controls& c);
    void EndRoll(RollJob& rj, const char* why);
    void RollSecs(RollJob& rj); bool RollTake(RollJob& rj, bool force); void RollRelease(RollJob& rj);
    bool RollClear(const RollJob& rj) const; bool RollWanted(RollJob& rj);
    double RollHold(TruckRun& r, std::string& why);            // a truck: where it waits short of a bay being rolled (1e9: nowhere)
    std::vector<V2> RollLine(const RollJob& rj, double ua, double ub, double offA, double offB, double shiftBack) const;
    std::vector<V2> RollZone(const RollJob& rj) const; double RollHalf(const RollJob& rj) const;
    Json RollJ(const RollJob& rj, bool full) const;
    Json RollCommand(const std::string& op, const Json& c);

    // regrading (regrade.cpp)
    std::vector<Regrade> regrades;
    Regrade* FindRegrade(int id); Regrade* RegradeOf(const std::string& machine);
    bool RegradeSetup(Regrade& g, std::string& err);
    void RegradeEval(Regrade& g, bool plan);
    double RegradeTarget(const Regrade& g, double s, double lat) const;
    double GroundAt(V2 p) const;
    void StepRegrade(Regrade& g, TruckRun& r, const MachineView& m, Controls& c, double dt);
    void StopRegrade(Regrade& g, const char* why);
    bool RegradeLeg(Regrade& g, TruckRun& r, const MachineView& m);
    Json RegradeJ(const Regrade& g, bool run) const;
    bool RegradeCommand(const std::string& op, const Json& c, Json& out);
    std::map<std::string, double> bladeParts;   // "<dozer>_blade" parts seen this tick: their height
    double lastTick = 0;
};

// the lengths a driver needs per machine kind (from the game's machine files; hauler.toml, large_loader.toml)
struct Geometry { double lf, lr, gmax, len; };
Geometry GeometryOf(Kind k);
Geometry GeometryOf(const Obs& o);
double PlanRadius(const Obs& o);   // the turn the planner plans a machine's routes with, m (15% over the tightest it makes; board_route.cpp)
bool OwnWayIn(const Place& p, const Obs& o);   // its drawn way in too tight for this machine: it comes the planner's way (manual.cpp)
// how a truck whose front stands at p, facing h, leans by the map (its rear frame, where Steady Loader measures it): sin of its lean
// sideways and of its nose up; and against what Steady Loader takes (ready.h: 0.17 and 0.2), the worse of the two (1: at the limit)
void StandLean(const CostGrid& g, V2 p, double h, double& roll, double& pitch);
double LeanRatio(const CostGrid& g, V2 p, double h);    // the glue's own numbers when it has them

}  // namespace fb
