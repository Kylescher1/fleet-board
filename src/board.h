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

enum class Kind { Loader, Hauler, Truck, Dozer, Excavator, Person, Other };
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
};

// ---- routes
struct PathPt { V2 p; double s = 0; int sec = -1; };   // sec: the one-lane section of the stretch from here to the next point
struct Span { int sec; int entry; double s0, s1; };    // a one-lane section on a path: entered through node `entry`
struct Path {
    std::vector<PathPt> pts; std::vector<Span> spans; bool direct = false; double sOffRoad = -1;   // where it leaves the roads for the place
    double Length() const { return pts.empty() ? 0 : pts.back().s; }
    V2 At(double s) const;
    double Project(V2 p, double from, double to, double* lateral = nullptr) const;   // nearest s within [from, to]
};

enum class Run { Idle, ToLoad, Loading, ToDump, Tipping, Lowering, ToPark, Parked, Blocked };
const char* RunName(Run r);

struct TruckRun {
    std::string name; int job = 0; Run st = Run::Idle; std::string why;   // why: the line the browser shows
    Path path; double s = 0; int goal = 0;   // the place the path ends at
    double t0 = 0, stuckT = 0, lastMoveT = 0; V2 lastMoveP; bool loaded = false, sendNow = false;
    int bucketsIn = 0, loads = 0; double kgAtLoad = 0;
    std::set<int> held;              // section locks it holds
    bool holdsGoal = false;          // it has the load/dump place's turn
    int leaving = 0;                 // the place it is leaving: its turn there is kept until it is clear of it
    double iv = 0;                   // speed controller's integral
    bool controlling = false, releaseOnce = false, yielding = false; std::string waitingFor, blockedBy; double blockedSince = 0; double ownLoaderSince = -1; bool ownLoaderSaid = false;
    double cycleStart = -1, lastCycle = 0, upAt = -1;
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
struct LogLine { double t; int level; std::string text; };   // level 0 info, 1 notice, 2 problem

class Board {
public:
    Board();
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
    double Now() const { return now; }

private:
    std::mutex mu;
    double now = 0; bool host = true; std::string seated;
    std::map<std::string, MachineView> mach;
    std::vector<Place> places; std::vector<Road> roads; std::vector<Job> jobs; Settings set;
    std::map<std::string, TruckRun> runs; std::map<std::string, LoaderRun> loaders;
    std::deque<LogLine> log; int logSeq = 0; void (*logFn)(const char*) = nullptr;
    int nextId = 1; bool dirty = false; std::string labWatch; double lastSetOff = -100;
    // a short hand test of one machine's controls (the controls lab): what it does, and what changed
    struct Test { std::string what; double t0 = 0, until = 0; Controls c; V2 p0; double h0 = 0, g0 = 0, bed0 = 0; bool bedKnown = false, hKnown = false, done = false; };
    std::map<std::string, Test> tests;
    std::string StartTest(const std::string& name, const std::string& what);
    // road graph (rebuilt when roads change)
    struct Node { V2 p; std::vector<int> edges; };
    struct Edge { int a, b; double len; bool oneLane; int sec = -1; };
    struct SecLock { int entry = -1; std::set<std::string> users; std::map<std::string, std::pair<int, double>> waiting; double lastEnter = -1; };
    std::vector<Node> nodes; std::vector<Edge> edges; int nSec = 0; std::vector<std::vector<int>> secEnds; bool graphDirty = true;
    std::map<int, SecLock> locks; std::map<int, std::string> goalLock;   // place id -> the truck whose turn it is

    void Log(int level, const char* fmt, ...);
    Place* FindPlace(int id); Job* FindJob(int id); Job* JobOfTruck(const std::string& t); Job* JobOfLoader(const std::string& l);
    const MachineView* Mach(const std::string& n) const;
    void BuildGraph();
    Path Route(V2 from, double heading, const Place& goal);
    bool TryChain(TruckRun& r, size_t spanIdx);
    void ReleaseLocks(TruckRun& r, bool all);
    void ReleaseGoal(TruckRun& r); void ReleaseLeaving(TruckRun& r);
    void StartLeg(TruckRun& r, const MachineView& m, Run st, int goal, const char* why);
    void StepTruck(TruckRun& r, const MachineView& m, Controls& c);
    double Follow(TruckRun& r, const MachineView& m, double sStop, Controls& c, double vmax);
    double ObstacleLimit(TruckRun& r, const MachineView& m, std::string& what);
    void SpeedTo(TruckRun& r, double vNow, double want, Controls& c);
    void StopRun(TruckRun& r, const char* why);
    void JobChanged(Job& j);
    Json PlaceJ(const Place& p) const; Json RoadJ(const Road& r) const; Json JobJ(const Job& j) const; Json SettingsJ() const;
    void ReadSettings(const Json& j);
    Json CommandLocked(const Json& cmd);
    std::string LoaderStatus(const Job& j) const;
};

// the lengths a driver needs per machine kind (from the game's machine files; hauler.toml, large_loader.toml)
struct Geometry { double lf, lr, gmax, len; };
Geometry GeometryOf(Kind k);

}  // namespace fb
