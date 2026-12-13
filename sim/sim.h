// Fleet Board simulator: a small site that stands in for the game, so the board's driving, traffic rules and web
// page can be run and tested away from the game. Machines here move with the same articulated-steering kinematics
// Steady Loader's core uses (and a little tyre slip the board does not know about); the loader is a stand-in for
// Steady Loader that speaks only through fleet_link.h, exactly as the real one would.
#pragma once
#include "../src/board.h"
#include <random>

namespace sim {
using namespace fb;

struct SimM {
    std::string name; Kind kind = Kind::Other;
    V2 p; double y = 0, hf = 0, g = 0, v = 0;   // front axle, front heading, articulation, speed
    Controls in; double bed = 0, kg = 0;
    bool driven = false;                          // the board wrote to it this tick
    // walkers
    V2 walkTo; double pause = 0;
    double HR() const { return hf - g; }
};

// the stand-in for Steady Loader
struct FakeLoader {
    std::string name; std::string state = "idle"; std::string loading; int bucketsIn = 0; double t0 = 0; double kg = 0;
    std::string done; int phase = 0; V2 home, spot; double dig_h = 0;
};

class World {
public:
    Board board;
    std::vector<SimM> m;
    std::vector<FakeLoader> loaders;
    double t = 0; std::string seated;
    double slip = 0.88;          // the tyres give this much of the ideal curve (the board is not told)
    double bucketSeconds = 6;    // stand-in loader: a bucket every this many seconds once a truck is ready
    std::mt19937 rng{7};

    SimM& Add(const std::string& name, V2 p, double hDeg);
    SimM* Find(const std::string& n) { for (auto& x : m) if (x.name == n) return &x; return nullptr; }
    void Step(double dt);        // one tick: snapshot -> board -> controls -> physics
    Snapshot Snap() const;
    // a ready-made site: a pit with a loader, three haulers, a dump 300 m away, roads with a one-lane stretch
    void Quarry(int trucks = 3, bool startJob = true);
    // checks for tests
    double MinClearance(std::string* who = nullptr) const;   // the closest two machines' bodies come (m)
};
}  // namespace sim
