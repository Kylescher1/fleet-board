// Fleet Board: the small web server that serves the board's page and its API, on its own thread.
//
//   GET  /                the page (web\index.html beside the DLL when there is one, else the copy built in)
//   GET  /api/state       the live state (JSON); ?full=1 adds places, roads and settings
//   GET  /api/trails      where each machine has been (JSON)
//   GET  /api/terrain, /api/trees, /api/features   what the map is drawn from (survey.h)
//   GET  /api/plan        the plan as a file (places, roads, jobs, settings)
//   POST /api/cmd         a command: {"op": "...", ...} (see Board::Command)
//   POST /api/plan        load a plan file
//
// It listens on 127.0.0.1 only, unless "allow other devices" is on. Requests that change something must carry the
// header X-Fleet-Board (a web page on another site cannot send that without asking first) and a Host that is this
// machine or a plain IP address, so a stray web page cannot drive the fleet.
#pragma once
#include "board.h"
#include "survey.h"
#include "team.h"
#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace fb {
struct WebConfig {
    int port = 8787;
    bool lan = false;                 // listen on every network card (a phone or tablet on the same network)
    std::string pageFile;             // the page on disk (read on every request, so it can be edited live); "" = built in
    std::string planFile;             // where the plan is kept ("" = not kept)
    void (*log)(const char*) = nullptr;
    bool wait = false;                // the port is in use: keep trying (Windows holds it a minute or two after a game that just closed)
    Survey* survey = nullptr;         // the ground, trees and staked roads for the map (nullptr: none)
    std::string teamFile;             // who may do what, as the host set it on the page (team.h; "" = not kept)
};
class WebServer {
public:
    bool Start(Board* board, const WebConfig& cfg);   // false: the port could not be opened (the log says why), and it is not waiting for it
    void Stop();
    ~WebServer() { Stop(); }
    int Port() const { return port; }                 // 0: still waiting for it
private:
    struct Client {
        std::thread th;
        intptr_t sock = -1;
        std::atomic<bool> done{false};
    };
    void Loop();
    bool Open();
    void Handle(intptr_t sock, const std::string& peer);
    void ReapClients();
    void Say(const char* fmt, ...);
    Board* b = nullptr; WebConfig cfg; std::thread th; std::atomic<bool> run{false};
    std::mutex clientMu;
    std::mutex boardApiMu;            // serializes HTTP threads entering Board so 60 Hz Tick() never queues behind multiple API calls
    // the last state the board gave, short and full, and when (ms; under boardApiMu): given again to whoever asks within STATE_KEEP_MS
    struct StateKept { std::string text; double at = -1; } stateKept[2];
    static constexpr double STATE_KEEP_MS = 120;
    std::vector<std::unique_ptr<Client>> clients;
    intptr_t ls = -1; std::atomic<int> port{0};
    double lastSave = 0, nextSaveTry = 0;
    int saveFails = 0;
    Team team;                        // several people on one board (team.h)
};
const char* BuiltInPage();            // web_page.cpp (made from web/index.html by tools/embed.py)
}  // namespace fb
