// Fleet Board: several people on one board. The web server (web.cpp) asks it about every request.
//
// Every open page is a person: a name, and a token the board gave it (POST /api/hello) that goes with every request after
// (header X-Fleet-Token). The browser on this computer (127.0.0.1) is the host and always manages. Others watch or
// manage, as the host sets it on the page (POST /api/team); with a PIN they see nothing until they give it. What someone
// may do is decided here from the connection's own address, never from a header a page could make up. Viewers' commands
// are refused here, STOP ALL aside (unless the host says otherwise). Only the host's game drives machines: a guest in a
// multiplayer game manages by opening the host's board in a browser; nothing goes over the game's network.
//
//   POST /api/hello   {"name", "pin"?, "token"?} -> {"token", "team"}
//   POST /api/team    {"op":"access", "others":"watch"|"manage", "pin", "stopAll":"everyone"|"managers"}   the host only
//                     {"op":"role", "id", "role":"watch"|"manage"|""}                                      the host only
//                     {"op":"bye"}                                                                          the page closes
#pragma once
#include "board.h"
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace fb {
struct Access {                       // what others may do (the host's browser always manages)
    bool othersManage = false;        // false: other devices watch
    std::string pin;                  // "": none. Else other devices see nothing until they give it
    bool stopAllEveryone = true;      // STOP ALL works for everyone who sees the board, watchers too (safety first)
};
struct TeamReq { std::string method, path, query, body, peer, token, doing; bool marked = false; };   // peer: the connection's own IP
struct TeamOut { int code = 200; std::string type = "application/json; charset=utf-8", body; };
class Team {
public:
    void Use(Board* board, bool lan, const std::string& file);   // file: where the host's choice is kept ("": not kept)
    bool Check(const TeamReq& q, TeamOut& out, Actor& who);       // false: answered here (out); true: go on, as `who`
    std::string WithState(std::string state, const TeamReq& q, int port);   // /api/state with "team" (who is here) added
    Access GetAccess() { std::lock_guard<std::mutex> l(tm); return acc; }
    void Later(double s) { skew += s; }                           // (tests: time goes on)
private:
    struct Person { std::string token, id, name, ip, doing; bool local = false, pinOk = false; int role = 0; double since = 0, seen = 0; };   // role: 0 as Access says, 1 watches, 2 manages
    Board* b = nullptr; bool lan = false; std::string file;
    std::mutex tm; std::map<std::string, Person> people; Access acc; std::map<std::string, std::pair<int, double>> pinFails; double skew = 0;
    std::vector<std::string> addrs; double addrsAt = -100; int port = 0;
    double Clock() const;
    Person* Me(const TeamReq& q, bool local);
    bool Manages(const Person* p, bool local) const;
    void Hello(const TeamReq& q, bool local, TeamOut& r); void Op(const TeamReq& q, bool local, Person* me, TeamOut& r);
    Json TeamJ(const Person* me, bool local); void Save(); void Load();
};
std::vector<std::string> LanAddresses();   // this computer's addresses on its networks (not 127.x), for others to open the board at
}  // namespace fb
