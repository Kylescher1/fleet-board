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
    int nctl = 0; float ctl[16] = {};          // its raw control inputs as the game holds them (the controls lab)
    // how it steers, from the glue: Hinge = articulated (hauler, large loader), Wheels = front wheels, Tracks = turns on the spot
    enum class Steer { Hinge, Wheels, Tracks } steer = Steer::Hinge;
    double bodySize = 1;             // how much its body holds, against the game's own hauler
    double bedMax = 0;               // how far its body goes up, degrees (0: not known)
    double axleBack = 0;             // a truck that tips: its rearmost axle, metres behind its place when it stands straight (0: not known)
    bool geomKnown = false; double lf = 0, lr = 0, maxSteer = 0, len = 0;   // Wheels: lf = wheelbase, lr = 0, maxSteer rad. Else as Geometry
    std::string whyNot;              // not drivable: why, in words for the page ("" when it is)
};
struct Snapshot {
    double t = 0;                    // seconds (site ticks / 60)
    std::vector<Obs> m;
    std::string seated;              // the machine the player drives ("" on foot)
    bool host = true;                // false on a multiplayer guest's game: the board then drives nothing
};
// ---- the ground and the roads staked out in the game, for finding the way (survey.cpp fills it, off the main thread)
struct NavGrid {                     // w x h samples, row after row along x: sample (i, k) is at x0 + i * step, z0 + k * step
    int w = 0, h = 0; double step = 0, x0 = 0, z0 = 0;
    std::vector<float> y, water;     // ground height; water depth in m
    std::vector<V2> trees;           // standing trees
};
struct GameRoad { std::string key, name; std::vector<V2> pts; };   // one unbroken run of grade sticks; key keeps it apart from the others
struct NavData { std::shared_ptr<const NavGrid> grid; std::vector<GameRoad> roads; };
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
enum class PlaceKind { Dig, Load, Dump, Park };
const char* PlaceKindName(PlaceKind k);
struct Place {
    int id = 0; PlaceKind kind = PlaceKind::Dump; std::string name;
    V2 p; double h = 0;              // dig: where the bucket meets the pile, facing into it. Others: where a truck's front
                                     // stands, facing the way it drives in (it leaves the same way, forward)
    bool hasGrade = false; double grade = 0;   // dig: the grade height to cut to (else: the ground where it starts)
};
struct Road {
    int id = 0; std::string name; std::vector<V2> pts;
    bool oneLane = true;             // one lane: traffic both ways, one direction at a time (passing at its ends)
};
struct Job {
    int id = 0; std::string name;
    std::string loader;              // the machine that digs and loads ("" = the trucks are loaded by hand: press Send)
    int dig = 0, load = 0, dump = 0; // place ids (0: not set)
    int buckets = 2;                 // buckets per truck
    double truckKg = 0;              // or: send a truck on once its body holds this much (0: off; needs a known load)
    std::vector<std::string> trucks;
    bool active = false, paused = false;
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
    double tipDeg = 48;              // body angle that counts as tipped
    double laneOffset = 2.2;         // m: keep right of the road's line on two-lane roads
    bool driveWhileSeated = false;   // false: a machine you sit in is yours, the board leaves it alone
    // road works (board_works.cpp)
    double gradeSpeed = 5;           // km/h: a dozer on a grading pass
    double bladeSeconds = 2.5;       // how long the blade is driven up after a pass (and 1.6 times that down before one)
    double bladeWidth = 3.6;         // m: one pass's width (passes overlap by 15%)
    double gradeEveryTrips = 40;     // a road counts as worn out after this many haul trips over its whole length
    // rollers (roll jobs)
    int vibInput = -1;               // the roller's drum vibration: its raw input's number in the controls lab (0..56). -1: NOT KNOWN, nothing written.
                                     // Not known for the game's compactor: find it in the controls lab before setting this
    double vibValue = 1;             // what that input is set to while it rolls a pass (0 between passes)
    double rollYield = 60;           // s: the longest a roller stands aside for trucks before it takes its stretch back (they then wait one pass)
    std::vector<std::string> rollers;   // machines the user marked as rollers (besides the game's compactors), for the page's lists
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
    double Length() const { return pts.empty() ? 0 : pts.back().s; }
    V2 At(double s) const;
    double Project(V2 p, double from, double to, double* lateral = nullptr) const;   // nearest s within [from, to]
};

struct Dest { V2 p; double h = 0; bool hasH = false; std::string name; };   // a point on the map a machine was sent to
enum class Run { Idle, ToLoad, Loading, ToDump, Tipping, Lowering, ToPark, Parked, Blocked, Rolling };
const char* RunName(Run r);
bool IsRoller(const Obs& o);           // the game's compactor (a mod's or marked one: see Settings::rollers)

struct TruckRun {
    std::string name; int job = 0; Run st = Run::Idle; std::string why;   // why: the line the browser shows
    Path path; double s = 0; int goal = 0;   // the place the path ends at
    double t0 = 0, stuckT = 0, lastMoveT = 0; V2 lastMoveP; bool loaded = false, sendNow = false;
    int bucketsIn = 0, loads = 0; double kgAtLoad = 0;
    std::map<int, V2> exits;         // and where it comes off each: a section stays its own until all of it is off, whatever way it takes from there
    std::set<int> held;              // section locks it holds
    bool holdsGoal = false;          // it has the load/dump place's turn
    int leaving = 0;                 // the place it is leaving: its turn there is kept until it is clear of it
    double iv = 0;                   // speed controller's integral
    bool controlling = false, releaseOnce = false, yielding = false, noRoom = false; std::string waitingFor, blockedBy; double blockedSince = 0; double ownLoaderSince = -1; bool ownLoaderSaid = false;
    double cycleStart = -1, lastCycle = 0, upAt = -1;
    double kgTop = 0, kgLow = 0, kgFellAt = 0, jerkAt = -1; int jerks = 0; V2 jerkP; bool onEdge = false; int inTries = 0;   // emptying the body
    Dest dest;                       // where it goes when goal is -1 (machine.goto)
    Run resume = Run::Idle;          // blocked: what it was doing
    std::string giveWay;             // the truck it lets go first where their routes cross: settled once, so that the two do not change their minds in turn
    double dodgeAt = 0;              // no new way round a standing machine before this
    bool ask = false; int planId = 0; bool planning = false; std::string legWhy, lastFail;   // a route is wanted, or being worked out: it stands braked
    bool mustBack = false; V2 stuckAt; int frees = 0; double behindT = 0, noBackUntil = 0, swapT = 0;   // stuck: backs away from there and finds another way, three times at most
    int backTries = 0;               // how often it stalled backing out and looked for another way
    bool backing = false, backingIn = false; double backS = 0; V2 backP; double backH = 0;
    int roll = 0;                    // a roller on a roll job: its id
};
struct LoaderRun {
    std::string name; int job = 0;
    FleetLoaderReport rep{}; double repT = -1;   // the last report from Steady Loader (fleet_link.h)
    uint32_t orderVersion = 1;
};
struct MachineView {                 // what the board keeps about each machine between ticks
    Obs o; double seen = -1; V2 prevP; double prevT = -1; double vEst = 0; double hMotion = 0; bool hMotionKnown = false;
    std::vector<V2> trail; bool recording = false; bool recOneLane = true; std::vector<V2> rec;
};
// ---- road works: dozers grade roads in passes; the board keeps an eye on how worn each road is (board_works.cpp)
struct GradeJob {
    int id = 0; std::string name;
    std::string dozer;               // the machine that grades
    int road = 0;                    // a drawn road (id > 0) or a road staked out in the game (id < 0)
    double width = 7;                // m: how wide a strip to grade; passes side by side cover it
    bool upkeep = false;             // start again by itself when the road's condition falls below `below`
    double below = 60;
    bool active = false;
};
int PassCount(double width, double tool, double overlap);           // passes side by side that cover a strip (board_works.cpp)
double PassOffset(double width, double tool, int pass, int passes);  // pass k's offset left of the road's line, the first on the right
enum class Grade { Idle, Raise, ToStart, Lower, Pass, Lift, Done, Waiting };
const char* GradeName(Grade g);
struct GradeRun {
    int job = 0; Grade st = Grade::Idle; std::string why;
    int pass = 0, passes = 0;        // the pass under way, and how many make the job
    double t0 = 0;                   // when this step began
    TruckRun tr;                     // the pass being driven (its path), followed as a truck follows its route
    bool transit = false;            // on its way to a pass's start through the board's own routes (runs[])
    bool controlling = false, releaseOnce = false;
    double metres = 0;               // driven with the blade down
};
struct RoadWear {
    double metres = 0;               // driven by haul trucks over it since it was last graded (a loaded truck counts twice)
    double slow = 1; int slowN = 0;  // trucks' speed against what their route planned for it (1: as planned), a running mean
    double rough = -1;               // mean bumps of the ground along it from the survey, m (-1: no ground known)
    const void* roughOf = nullptr;   // the ground `rough` was read from
    double graded = -1;              // when a dozer last finished it (board time; -1 never)
    int jobs = 0;                    // grading jobs finished on it
};
struct LogLine { double t; int level; std::string text; };   // level 0 info, 1 notice, 2 problem

struct Net; struct CostGrid; class NavWorker; struct NavOut;   // nav.h
class Board {
public:
    Board(); ~Board();
    void PlanOnOwnThread(bool on);   // false (tests): routes are worked out inside Tick
    // ---- the game side (main thread)
    std::vector<Controls> Tick(const Snapshot& snap);
    void SetNav(NavData d);          // new ground or new grade-stick roads (any thread)
    // ---- the browser side (any thread)
    std::string State(bool full);                     // JSON for /api/state
    std::string Trails();                             // JSON for /api/trails
    Json Command(const Json& cmd);                    // /api/cmd: {"op": ...}; returns {"ok":true,...} or {"ok":false,"error":...}
    std::string PlanJson();                           // the plan (places, roads, jobs, settings) for saving
    bool LoadPlan(const std::string& text, std::string* err);
    bool Dirty() { std::lock_guard<std::mutex> l(mu); bool d = dirty; dirty = false; return d; }
    // ---- Steady Loader (fleet_link.h), any thread
    int LoaderOrder(const char* loader, FleetLoaderOrder* out);
    void LoaderReport(const char* loader, const FleetLoaderReport* rep);
    // the controls lab: the machine whose raw inputs the browser watches
    void SetLog(void (*fn)(const char*)) { logFn = fn; }

    // for tests
    const std::map<std::string, TruckRun>& Runs() const { return runs; }
    const Net* TheNet() const { return net.get(); } const CostGrid* Ground() const { return ground.get(); } double NavMs() const { return navMs; }
    double Now() const { return now; }

private:
    std::mutex mu;
    double now = 0; bool host = true; std::string seated;
    std::map<std::string, MachineView> mach;
    std::vector<Place> places; std::vector<Road> roads; std::vector<Job> jobs; Settings set; std::vector<RollJob> rolls;
    std::map<std::string, TruckRun> runs; std::map<std::string, LoaderRun> loaders;
    std::deque<LogLine> log; int logSeq = 0; void (*logFn)(const char*) = nullptr;
    int nextId = 1; bool dirty = false; std::string labWatch; double lastSetOff = -100;
    // a short hand test of one machine's controls (the controls lab): what it does, and what changed
    struct Test { std::string what; double t0 = 0, until = 0; Controls c; V2 p0; double h0 = 0, g0 = 0, bed0 = 0; bool bedKnown = false, hKnown = false, done = false; };
    std::map<std::string, Test> tests;
    std::string StartTest(const std::string& name, const std::string& what);
    // road graph (rebuilt when roads change)
    struct SecLock { int entry = -1; std::set<std::string> users; struct Wait { int entry; double since, asked; }; std::map<std::string, Wait> waiting; double lastEnter = -1; };
    std::shared_ptr<const Net> net; bool graphDirty = true;   // graphDirty: the roads changed, the net is out of date
    // the ground and the grade-stick roads (SetNav). With them, nets and routes are made on the worker's thread
    struct StakedRoad { std::string key, name; int id = 0; std::vector<V2> pts; };
    struct RoadPref { int id = 0; std::string name; int lanes = 0; };   // what was set for a grade-stick road; lanes 0: from the ground
    std::vector<StakedRoad> staked; std::map<std::string, RoadPref> prefs; int lastStaked = 0;
    std::shared_ptr<const NavGrid> navGrid; bool gridDirty = false, netBusy = false; int netId = 0; double navMs = 0;
    std::shared_ptr<const CostGrid> ground; std::shared_ptr<NavOut> navOut; std::unique_ptr<NavWorker> worker; bool ownThread = true;
    void PumpNav(); void InstallNet(std::shared_ptr<const Net> n, std::shared_ptr<const CostGrid> g); void AskRoute(TruckRun& r, const MachineView& m);
    bool GoalOf(const TruckRun& r, Place& out) const; Json DestJ(const TruckRun& r) const;
    bool SideStep(TruckRun& r, const MachineView& m, const MachineView& b);
    bool TipEdge(const MachineView& m, Place& gp, std::string* into) const;   // a tip at a drop: the place moved so that the body hangs over it
    std::string tipInto;             // (while one backs in to a tip: the feeder or crusher it tips into, which is meant to be right behind it)
    bool BackIn(TruckRun& r, const MachineView& m, const std::string& to, Controls& c);
    double BackAlong(TruckRun& r, const MachineView& m, const std::vector<V2>& line, Controls& c, double& lat, double& hr, double& want, std::string& what);
    double BehindLimit(const MachineView& m, std::string& what) const;
    std::string FreeRoadName() const; void RoadsChanged();
    std::map<int, SecLock> locks; std::map<int, std::string> goalLock;   // place id -> the truck whose turn it is

    void Log(int level, const char* fmt, ...);
    Place* FindPlace(int id); const Place* FindPlace(int id) const; Job* FindJob(int id); Job* JobOfTruck(const std::string& t); Job* JobOfLoader(const std::string& l);
    const MachineView* Mach(const std::string& n) const;
    int BucketsFor(const Job& j, const std::string& truck) const;
    void BuildGraph();
    Path Route(V2 from, double heading, const Place& goal);
    bool TryChain(TruckRun& r, size_t spanIdx);
    V2 EndOf(const Path& p, const Span& sp) const;           // the end of the one-lane road itself where this route comes off it (it may turn off a little before)
    double GoalHold(const TruckRun& r) const;                // where it waits for its turn at the place it goes to
    int RoomAfter(const TruckRun& r, size_t last) const;     // how many more trucks fit past a one-lane stretch (99: no limit)
    double HoldBefore(const TruckRun& r, size_t idx) const;  // where it waits before a one-lane stretch, clear of those who come out
    void ReleaseLocks(TruckRun& r, bool all);
    bool PassingWaiters(const TruckRun& r, const MachineView& m, int sec) const;   // just off a one-lane road, and not yet past those who wait to go on
    void ReleaseGoal(TruckRun& r); void ReleaseLeaving(TruckRun& r);
    void StartLeg(TruckRun& r, const MachineView& m, Run st, int goal, const char* why);
    void StepTruck(TruckRun& r, const MachineView& m, Controls& c);
    double Follow(TruckRun& r, const MachineView& m, double sStop, Controls& c, double vmax);
    double ObstacleLimit(TruckRun& r, const MachineView& m, std::string& what);
    void BackTo(TruckRun& r, double v, double want, double most, Controls& c);
    void SpeedTo(TruckRun& r, double vNow, double want, Controls& c);
    void StopRun(TruckRun& r, const char* why);
    void JobChanged(Job& j);
    struct Checked { const void* on = nullptr; V2 p, dig; double h = 0, digH = 0; Json j; };   // a place's ground, looked at once for each ground and spot
    std::map<int, Checked> checks; void CheckPlaces(); bool Better(const Place& p, V2& at, double& h) const;
    Json PlaceJ(const Place& p) const; Json RoadJ(const Road& r) const; Json JobJ(const Job& j) const; Json SettingsJ() const;
    void ReadSettings(const Json& j);
    Json CommandLocked(const Json& cmd);
    std::string LoaderStatus(const Job& j) const;

    // ---- road works (board_works.cpp)
    std::vector<GradeJob> gradeJobs; std::map<std::string, GradeRun> grades; std::map<int, RoadWear> wear;
    double worksT = -1, wearT = -1; std::map<std::string, V2> wearPrev;
    bool RoadLine(int id, std::vector<V2>& pts, std::string* name = nullptr, bool* oneLane = nullptr) const;
    GradeJob* FindGradeJob(int id);
    double Condition(int road, const RoadWear& w, double len, Json* parts = nullptr) const;   // 0 worn out .. 100 just graded
    Path PassPath(const GradeJob& j, int pass, int passes) const;
    void WorksTick(std::vector<Controls>& out);
    void WearTick();
    void StepGrade(GradeRun& g, GradeJob& j, const MachineView& m, Controls& c);
    void StopGrade(GradeRun& g, const char* why);
    void WorksStopAll();
    void WorksRelease(const std::string& machine, const char* why);   // stopped or sent elsewhere from the board
    Json WorksCommand(const Json& c);
    Json WorksJ() const; Json GradeJobsJ() const;
    void WorksLoad(const Json& plan);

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
};

// the lengths a driver needs per machine kind (from the game's machine files; hauler.toml, large_loader.toml)
struct Geometry { double lf, lr, gmax, len; };
Geometry GeometryOf(Kind k);
Geometry GeometryOf(const Obs& o);    // the glue's own numbers when it has them

}  // namespace fb
