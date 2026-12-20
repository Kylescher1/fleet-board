// Fleet Board: the survey. It reads the site's ground, water, trees and grade sticks out of the game, for the map.
//
// It works on a thread of its own and copies the game's memory with ReadProcessMemory, which answers "no" for memory
// that has gone (a site being closed) instead of crashing, so the game's own threads never wait for it. It only READS,
// and only while a page or the route planner needs it. The map is sent in tiles, and a page gets only those that changed.
//
//   GET /api/terrain?since=V&gen=G   heights, top material and water depth (binary, see survey.cpp)
//   GET /api/trees?since=V     where the trees stand (binary)
//   GET /api/features          the site's materials and the roads Kyle has staked out with grade sticks (JSON)
//   GET /api/layers?x=&z=&h=&n=   the game's four soil layers as stored, at n points along a line (JSON; for checking the ore model)
//
// For the board it also reads the game's heights at full resolution (0.25 m) in a strip along each road, for the road
// condition (roadcond.h): NavData::fine.
#pragma once
#include "board.h"
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace fb {
struct StickRoad { int area = 0, mode = 0; std::vector<std::vector<float>> runs; };   // runs of x, z, grade height
// grade sticks in the order they were NOT stored in: joined shortest gap first into lines, broken at gaps over maxGap
std::vector<std::vector<int>> ChainSticks(const std::vector<std::pair<double, double>>& p, double maxGap);

class Survey {
public:
    ~Survey() { Stop(); }
    void Start(void* process = nullptr, void (*log)(const char*) = nullptr);   // nullptr: this process (the game)
    void Stop();
    void SetSite(uintptr_t s) { site = s; ++epoch; }   // once per load, even if the address is reused
    bool TakeNav(uint32_t* seen, NavData* out);   // what Board::SetNav needs, when it changed since *seen. Quick: called every tick
    bool Wanted() const;                          // true while a browser page has recently asked for map/terrain data
    void SetRoadLines(std::vector<std::vector<V2>> l) { std::lock_guard<std::mutex> g(mu); boardLines.swap(l); }   // the board's drawn roads too (Board::RoadLines)
    bool Handle(const std::string& path, const std::string& query, std::string* type, std::string* body, int* code);
private:
    bool Read(uint64_t a, void* out, size_t n) const;
    template <class T> bool Rd(uint64_t a, T& v) const { return Read(a, &v, sizeof v); }
    void Loop(); void MakeNav(uint32_t load); bool Strips(uint64_t s);
    bool Ground(uint64_t s); bool Trees(uint64_t s); bool Features(uint64_t s); std::string Layers(const std::string& query) const;
    void* proc = nullptr; void (*say)(const char*) = nullptr; bool told = false;
    bool cellsKnown = false, waterKnown = false;   // what the last ground read found besides the heights (only the survey thread)
    std::thread th; std::atomic<bool> run{false}; std::atomic<uintptr_t> site{0}; std::atomic<long long> askedAt{-1000000};
    std::mutex mu;                   // what follows is shared with the web server's thread
    uint32_t gen = 0, ver = 0, treeVer = 0;
    int sw = 0, sh = 0, tw = 0, th_ = 0; float step = 0, x0 = 0, z0 = 0;
    std::vector<uint8_t> tiles; std::vector<uint32_t> tileVer;
    std::vector<float> trees; std::string features = "{\"ready\":false}";
    // reusable scratch buffers owned exclusively by Survey::Loop thread (avoids multi-MB reallocations every 3-10 s)
    std::vector<uint8_t> rowBuf, bandBuf, treeBuf; std::vector<float> srBuf, wrBuf;
    uint32_t navGroundVer = 0, navTreeVer = 0, navGen = 0;
    // ore first (the survey thread's own): which material ids are ore (from their names, IsOre), and per sample three values in
    // 5 cm (255: that much or more): the ore from the surface down (0: the top layer is not ore), what is not ore under that (the
    // cover, where there is no ore on top), and the ore under that. oreVer goes up when any changes
    uint32_t oreMask = 0, oreVer = 0, navOreVer = 0; std::vector<std::string> matNames; std::vector<uint8_t> oreT, oreRow; std::vector<std::string> layerNames;   // (layerNames: under mu, for /api/layers)
    // for the board's way-finding (TakeNav)
    std::atomic<uint32_t> epoch{0};
    std::mutex navMu; uint32_t navEpoch = 0;   // separate from potentially large HTTP tile copies
    std::atomic<long long> navAskedAt{-1000000}; std::atomic<uint32_t> navVer{0}; NavData nav; std::vector<GameRoad> staked; std::vector<GradeStick> stickPts;   // staked: the survey thread's own
    std::vector<std::vector<V2>> boardLines; std::shared_ptr<const FineGround> fine;   // fine: the survey thread's own
};
}  // namespace fb
