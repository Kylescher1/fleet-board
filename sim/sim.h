// Fleet Board simulator: a small site that stands in for the game, so the board's driving, traffic rules and web
// page can be run and tested away from the game. Machines here move with the same articulated-steering kinematics
// Steady Loader's core uses (and a little tyre slip the board does not know about); the loader is a stand-in for
// Steady Loader that speaks only through fleet_link.h, exactly as the real one would.
#pragma once
#include "../src/board.h"
#include "../src/nav.h"
#include "../steady-loader/src/core.h"   // Steady Loader's rule for where it waits (sl::WayKeeper): the stand-in loader uses it too
#include <functional>
#include <random>

namespace sim {
using namespace fb;

struct SimM {
    std::string name; Kind kind = Kind::Other;
    V2 p; double y = 0, hf = 0, g = 0, v = 0;   // front axle, front heading, articulation, speed
    Controls in; double bed = 0, kg = 0;
    Obs::Steer steer = Obs::Steer::Hinge; bool canDrive = false, geomKnown = false; Geometry geom{};   // canDrive: also kinds the board had no pose for before
    double engineDelay = 0, engine = 0;           // the engine starts this long after it is first driven (the game: up to 1.4 s)
    double bank = 0, wallZ = -1e9;                // a steady push forwards while it backs (m/s^2); no further back than this z
    bool glue = false;                            // moves as in tools/glue_test's fake game: speed follows the pedal, and it brakes at once
    bool driven = false;                          // the board wrote to it this tick
    double blade = 0.5, cut = 0;                  // a dozer's blade over the ground (m, < 0: cutting), and the metres it cut
    // another player's machine (multiplayer): the board hears where it is every newsEvery s, as long as news is on
    bool remote = false, news = true; double newsEvery = 0.1, newsT = -1, newsH = 0, newsG = 0; V2 newsP;
    double vmax = 9;                              // top speed, m/s (a roller: slow)
    double scoop = 1;                             // a loader's bucket, against the game's own (a mod's loader)
    std::string digWhyNot;                        // an excavator Steady Loader cannot read (as the glue says of the game's own one)
    bool bladeCtl = true, bladeSeen = true;       // the glue has its blade input set; its blade's height is read (as the "_blade" part's)
    double carried = 0; bool earthBlade = false;  // what the blade carries (m3); its blade moves the earth (World::earth), which then also moves it
    // over rough ground (World::jolts): what it spilt and how often it stalled hitting a hole or a bump too fast
    int spills = 0, stalls = 0; double spiltKg = 0, worstJolt = 0, joltT = -1, stallT = -1;
    // tipping: the game does not say what is in its body (kgHidden); what stays stuck in it whatever is done (stickKg)
    bool kgHidden = false; double stickKg = 0;
    // ...and what comes out only a piece at a time, as the body is shaken (dropped and snapped up again, or pulled ahead) or raised again: lumpPer kg a shake
    double lumpKg = 0, lumpPer = 0; double lastTip = 0, lastV = 0;
    // ...and what hangs at the tailgate while the body is up, not weighed then, and slides back in as it comes down (live 18 Dec): once
    double backKg = 0, hungKg = 0;
    double bedMax = 0, axleBack = 0, bodySize = 1;   // as the glue gives a mod truck (0: not known / the stock hauler's 5.68 m)
    // walkers
    V2 walkTo; double pause = 0;
    Geometry G() const { return geomKnown ? geom : GeometryOf(kind); }
    double HR() const { return hf - g; }
};

// the stand-in for Steady Loader
struct FakeLoader {
    std::string name; std::string state = "idle"; std::string loading; int bucketsIn = 0; double t0 = 0; double kg = 0;
    std::string done; bool still = false; int phase = 0; V2 home, spot, goingTo; double dig_h = 0;
    // pours: each bucket goes into the body over its last 1.5 s ("dumping", as Steady Loader says), not all at once; a truck that
    // stops being ready meanwhile makes it give the bucket up (dropped: as Steady Loader's "the truck moved while dumping")
    bool pours = false, pouring = false; int dropped = 0;
    // thin: as Steady Loader at a dig place with nothing to dig, its buckets come up empty where there is neither ore (World::ore)
    // nor a face in the earth (World::earth) along the dig line; 3 in a row and it stops, saying so, until its dig place moves
    bool thin = false; int emptyN = 0, empties = 0; V2 thinAt; bool thinSet = false;
    bool sticky = false;   // thin, and as Steady Loader's SetDig: told a new dig place with nothing there, it says so at once (the words never clear)
    double bucketOre = 0;   // of the last bucket, the share that was ore (World::ore: taken as it goes into the truck, a stand-in's simplification)
    // refuses: it does not take a truck the board calls ready, and says why in its report's problem ("" as an older Steady Loader)
    bool refuses = false; std::string problem;
    // judges: as Steady Loader does (ready.h), it takes a truck only when it has stood still a second and stands about level: its lean
    // read off the ground under the truck's rear frame (World::hills, else the board's ground); refused for 2 s, it says why (problem)
    bool judges = false; std::map<std::string, V2> stillP; std::map<std::string, int> stillN; std::string vetoKey; double vetoT = -1; int refusedLean = 0; double worstLeanDeg = 0;
    // waits: as Steady Loader does, full it backs out 7 m from the pile and waits there for a truck (not to and fro as above).
    // clears: and, as Steady Loader does now (core.h MakeWay, from the board's FleetBoardLoadWay), it does not wait on the trucks'
    // way in, and moves clear for a truck that has stood waiting for it for 10 s. madeWay: how often it did (2: only that, as if neither the way in nor the truck's way were known)
    bool waits = false; int clears = 0; int madeWay = 0; V2 waitAt; bool full = false; double digT = -1; sl::WayKeeper keeper;
    // an excavator: answers the board's setup ask as Steady Loader does (digger_glue.inl): not with anyone in it or within 15 m; it then
    // runs setupSeconds and puts what it "found" (setupFails: a reason instead). setupBegun: how often it began; setupNotes: its notes
    bool digger = false, setupFails = false; double setupSeconds = 40, setupT = -1; int setupBegun = 0; double reachMin = 2.8, reachMax = 5.5;
};

class World {
public:
    Board board;
    std::vector<SimM> m;
    std::vector<FakeLoader> loaders;
    double t = 0; std::string seated;
    double slip = 0.88;          // the tyres give this much of the ideal curve (the board is not told)
    double bucketSeconds = 6;    // stand-in loader: a bucket every this many seconds once a truck is ready
    // hills: with this set, slopes pull, and the engine has only so much power (a guess at the game's: about 7 kW a tonne
    // with a full body, 12 empty); soft ground takes half the grip
    std::shared_ptr<const CostGrid> hills;
    // what the map does not show (the board is not told): a stump or boulder a body cannot pass through, and soft mud
    // that holds a wheel back with `drag` m/s^2 (going back out in its own tracks, less than half as much)
    struct Rock { V2 p; double r; }; std::vector<Rock> rocks;
    struct Mud { V2 p; double r, drag; }; std::vector<Mud> mud;
    // with hills set and this on, the ground jolts a hauler as it goes over it: the bend of the ground under each wheel
    // (a pothole, a rut, a bump, the foot of a ramp) times its speed squared. Full, a jolt over 4 m/s^2 spills a tenth of
    // the load; over 9 (full) or 14 (empty) it stalls for 3 s
    bool jolts = false;
    std::mt19937 rng{7};
    // the earth a dozer's blade moves (sim only): cut where the ground is above its edge, up to what it can carry, and dropped
    // where the ground is below it. The board sees it in a survey (Resurvey) every `surveyEvery` seconds after it changed, as in the game
    std::shared_ptr<NavGrid> earth; double surveyEvery = 10, lastSurvey = -1e9; bool earthDirty = false;
    double bladeRate = 0.35, bladeCap = 3.0, bladeMin = -0.4, bladeMax = 1.2;   // m/s, m3, m below and above the tracks
    double cutM3 = 0, fillM3 = 0;
    std::vector<GradeStick> sticks;   // grade sticks set in the game: in every survey
    // the ground's material (sim only, off unless set): the top layer's material and how much ore lies on top. The stand-in
    // loader's bucket takes ore from the strip ahead of its dig place (along the dig line, as Steady Loader digs), the nearest
    // first, else dirt; what goes into the trucks is counted (as the game's sell point weighs ore and dirt). The board sees it in
    // a survey every `surveyEvery` seconds after it changed
    std::shared_ptr<OreGrid> ore; bool oreDirty = false; double lastOreSurvey = -1e9, oreKg = 0, dirtKg = 0, bucketM3 = 2.9;
    double DigBucket(V2 dig, double h);
    bool FaceAhead(V2 dig, double h) const;
    bool OreAhead(V2 dig, double h) const;    // any ore along the dig line (World::ore)
    void Bucket(FakeLoader& L, SimM& tr, V2 dig, double h);   // the earth 2 to 8 m along the dig line stands 0.8 m or more over its foot   // takes a bucket at the dig place: the share of it that is ore
    void OreSurvey();
    void Resurvey();
    double EarthY(V2 p) const;
    // wheel wear (off unless RutArea is called): every tyre that rolls over the ground presses it down perPass m (a full
    // body: twice that), across its width. Only for showing what lines that wander do: the board is never told of it
    struct Ruts { double cell = 0.25, x0 = 0, z0 = 0, perPass = 0.002; int w = 0, h = 0; std::vector<float> d; } ruts;
    void RutArea(V2 lo, V2 hi);
    void Wear(const SimM& x, double dt);
    double RutMax(std::function<bool(V2)> skip = nullptr, V2* at = nullptr) const;   // the deepest rut (m), outside what skip() leaves out
    double tickCpu = 0;          // the CPU time (ms) the board's last Tick took (the benchmark)
    std::vector<Controls> lastControls;   // what the board asked for in the last tick (the benchmark's trace)
    std::function<void(World&)> onStep;   // (tests) called at the end of every Step: watchers that time what the trucks do

    SimM& Add(const std::string& name, V2 p, double hDeg);
    SimM& AddRoller(const std::string& name, V2 p, double hDeg, Obs::Steer steer = Obs::Steer::Hinge);   // the game's compactor (hinge), or a front-wheel steered one
    SimM* Find(const std::string& n) { for (auto& x : m) if (x.name == n) return &x; return nullptr; }
    void Step(double dt);        // one tick: snapshot -> board -> controls -> physics
    Snapshot Snap() const;
    // a ready-made site: a pit with a loader, three haulers, a dump 300 m away, roads with a one-lane stretch
    void Quarry(int trucks = 3, bool startJob = true);
    // checks for tests
    double MinClearance(std::string* who = nullptr) const;   // the closest two machines' bodies come (m)
};
}  // namespace sim
