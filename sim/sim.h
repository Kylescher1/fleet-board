// Fleet Board simulator: a small site that stands in for the game, so the board's driving, traffic rules and web
// page can be run and tested away from the game. Machines here move with the same articulated-steering kinematics
// Steady Loader's core uses (and a little tyre slip the board does not know about); the loader is a stand-in for
// Steady Loader that speaks only through fleet_link.h, exactly as the real one would.
#pragma once
#include "../src/board.h"
#include "../src/nav.h"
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
    // walkers
    V2 walkTo; double pause = 0;
    Geometry G() const { return geomKnown ? geom : GeometryOf(kind); }
    double HR() const { return hf - g; }
};

// the stand-in for Steady Loader
struct FakeLoader {
    std::string name; std::string state = "idle"; std::string loading; int bucketsIn = 0; double t0 = 0; double kg = 0;
    std::string done; bool still = false; int phase = 0; V2 home, spot; double dig_h = 0;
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
    std::mt19937 rng{7};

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
