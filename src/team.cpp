// Fleet Board: several people on one board (team.h).
#include "team.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <random>
#include <sstream>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
typedef SOCKET sock_t;
#define CLOSESOCK closesocket
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int sock_t;
#define CLOSESOCK close
#define INVALID_SOCKET (-1)
#endif

namespace fb {

static bool ReadFile(const std::string& path, std::string& out) {
    std::ifstream f(path, std::ios::binary); if (!f) return false;
    std::stringstream ss; ss << f.rdbuf(); out = ss.str(); return true;
}
static bool WriteFileAtomic(const std::string& path, const std::string& text) {
    std::string tmp = path + ".tmp";
    { std::ofstream f(tmp, std::ios::binary | std::ios::trunc); if (!f) return false; f << text; if (!f) return false; }
#ifdef _WIN32
    return MoveFileExA(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
#else
    return rename(tmp.c_str(), path.c_str()) == 0;
#endif
}
static std::string Ip4(const in_addr& a) {   // (by hand: inet_ntop is missing from older Windows headers)
    unsigned v = ntohl(a.s_addr); char t[20]; snprintf(t, sizeof t, "%u.%u.%u.%u", v >> 24, (v >> 16) & 255, (v >> 8) & 255, v & 255); return t;
}
double Team::Clock() const { using namespace std::chrono; return duration<double>(steady_clock::now().time_since_epoch()).count() + skew; }
static bool IsLocal(const std::string& ip) { return ip.rfind("127.", 0) == 0; }   // (the connection's own end, not a header: that cannot be made up)
static std::string RandomHex(int bytes) {
    static std::mt19937_64 g([] { std::random_device rd; std::seed_seq s{rd(), rd(), rd(), rd(), (unsigned)std::chrono::steady_clock::now().time_since_epoch().count()}; std::mt19937_64 m(s); return m(); }());
    static const char* hx = "0123456789abcdef"; std::string o;
    for (int i = 0; i < bytes; i++) { unsigned v = (unsigned)(g() & 255); o += hx[v >> 4]; o += hx[v & 15]; }
    return o;
}
static bool SameText(const std::string& a, const std::string& b) {   // compared in full whatever the first difference, so timing says nothing about the PIN
    unsigned d = (unsigned)(a.size() ^ b.size()); for (size_t i = 0; i < a.size(); i++) d |= (unsigned char)a[i] ^ (unsigned char)(i < b.size() ? b[i] : 0); return d == 0;
}
static std::string CleanName(const std::string& in) {   // a short name, one line, whole UTF-8 characters
    std::string o; for (unsigned char ch : in) if (ch >= 32 && ch != 127) o += (char)ch;
    while (!o.empty() && o[0] == ' ') o.erase(0, 1);
    if (o.size() > 24) { size_t n = 24; while (n > 0 && ((unsigned char)o[n] & 0xC0) == 0x80) n--; o.resize(n); }
    while (!o.empty() && o.back() == ' ') o.pop_back();
    return o;
}
static std::string UrlDecode(const std::string& s) {
    std::string o; for (size_t i = 0; i < s.size(); i++) { if (s[i] == '%' && i + 2 < s.size() && isxdigit((unsigned char)s[i + 1]) && isxdigit((unsigned char)s[i + 2])) { o += (char)strtol(s.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; } else o += s[i] == '+' ? ' ' : s[i]; }
    return o;
}
static std::string QueryArg(const std::string& q, const std::string& k) {
    for (size_t p = 0; p <= q.size();) { size_t e = q.find('&', p); if (e == std::string::npos) e = q.size(); std::string kv = q.substr(p, e - p); if (kv.rfind(k + "=", 0) == 0) return UrlDecode(kv.substr(k.size() + 1)); p = e + 1; }
    return "";
}
std::vector<std::string> LanAddresses() {
    std::vector<std::string> out;
    auto add = [&](const std::string& ip) { if (!ip.empty() && !IsLocal(ip) && ip.rfind("169.254.", 0) && ip != "0.0.0.0" && std::find(out.begin(), out.end(), ip) == out.end()) out.push_back(ip); };
    // the address the way out goes from (a UDP socket that is only pointed somewhere sends nothing)
    sock_t s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s != INVALID_SOCKET) {
        sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(9); a.sin_addr.s_addr = htonl(0x0AFFFFFF);   // 10.255.255.255
        if (!connect(s, (sockaddr*)&a, sizeof a)) { sockaddr_in me{}; socklen_t ml = sizeof me; if (!getsockname(s, (sockaddr*)&me, &ml)) add(Ip4(me.sin_addr)); }
        CLOSESOCK(s);
    }
    char hn[256] = ""; addrinfo hint{}, *res = nullptr; hint.ai_family = AF_INET;   // and every other address of this computer's name
    if (!gethostname(hn, sizeof hn - 1) && !getaddrinfo(hn, nullptr, &hint, &res)) {
        for (addrinfo* p = res; p; p = p->ai_next) add(Ip4(((sockaddr_in*)p->ai_addr)->sin_addr));
        freeaddrinfo(res);
    }
    return out;
}
bool Team::Manages(const Person* p, bool local) const {
    if (local) return true;
    if (!p || (!acc.pin.empty() && !p->pinOk)) return false;
    return p->role ? p->role == 2 : acc.othersManage;
}
void Team::Save() {
    if (file.empty()) return;
    Json o = Json::Obj(); o.Set("others", acc.othersManage ? "manage" : "watch"); o.Set("pin", acc.pin); o.Set("stopAll", acc.stopAllEveryone ? "everyone" : "managers");
    if (!WriteFileAtomic(file, o.Dump())) b->Note(2, "could not write " + file);
}
void Team::Load() {
    std::string t; Json j; if (file.empty() || !ReadFile(file, t) || !Json::Parse(t, j)) return;
    acc.othersManage = j["others"].Str() == "manage"; acc.pin = j["pin"].Str().substr(0, 32); acc.stopAllEveryone = j["stopAll"].Str() != "managers";
}
Json Team::TeamJ(const Person* me, bool local) {
    double now = Clock();
    if (now - addrsAt > 60) { addrsAt = now; addrs = LanAddresses(); }
    Json o = Json::Obj();
    Json m = Json::Obj(); m.Set("id", me ? me->id : ""); m.Set("name", me ? me->name : ""); m.Set("host", local); m.Set("manager", Manages(me, local)); o.Set("me", m);
    Json ps = Json::Arr();
    for (auto& kv : people) {
        const Person& p = kv.second; if (now - p.seen > 600) continue;   // gone ten minutes: not listed (its token still works when the page comes back)
        Json x = Json::Obj(); x.Set("id", p.id); x.Set("name", p.name); x.Set("host", p.local); x.Set("manager", Manages(&p, p.local)); x.Set("away", now - p.seen > 20);
        if (!p.local && p.role) x.Set("role", p.role == 2 ? "manage" : "watch");
        if (!p.doing.empty() && now - p.seen < 5) x.Set("doing", p.doing);
        x.Set("me", &p == me); ps.Push(x);
    }
    o.Set("people", ps);
    o.Set("others", acc.othersManage ? "manage" : "watch"); o.Set("pinSet", !acc.pin.empty()); o.Set("stopAll", acc.stopAllEveryone ? "everyone" : "managers");
    if (local) o.Set("pin", acc.pin);   // the host sees it, to tell it to the others
    o.Set("lan", lan); o.Set("port", port);
    Json a = Json::Arr(); for (auto& ip : addrs) a.Push(ip); o.Set("addrs", a);
    return o;
}
static void JsonRes(TeamOut& r, int code, const Json& o) { r.code = code; r.type = "application/json; charset=utf-8"; r.body = o.Dump(); }
static Json Refuse(const std::string& e) { Json o = Json::Obj(); o.Set("ok", false); o.Set("error", e); return o; }
void Team::Hello(const TeamReq& q, bool local, TeamOut& r) {
    Json j; if (!Json::Parse(q.body, j)) { JsonRes(r, 400, Refuse("bad JSON")); return; }
    double now = Clock(); std::string name = CleanName(j["name"].Str()), tok = j["token"].Str();
    auto it = people.find(tok); Person* p = it != people.end() && it->second.local == local ? &it->second : nullptr;
    if (!local && !acc.pin.empty() && !(p && p->pinOk)) {
        auto& f = pinFails[q.peer];
        if (f.first >= 5 && now - f.second < 30) { Json o = Refuse("Too many wrong PINs: wait half a minute"); o.Set("needPin", true); JsonRes(r, 403, o); return; }
        if (!SameText(j["pin"].Str(), acc.pin)) {
            if (j.Has("pin") && !j["pin"].Str().empty()) { if (now - f.second > 300) f.first = 0; f.first++; f.second = now; }
            Json o = Refuse(j["pin"].Str().empty() ? "This board needs a PIN: ask the host for it" : "That PIN is not right"); o.Set("needPin", true); JsonRes(r, 403, o); return;
        }
        pinFails.erase(q.peer);
    }
    if (!p) {
        if (people.size() >= 64) {   // a page that went away long ago makes room
            auto old = people.begin(); for (auto i = people.begin(); i != people.end(); ++i) if (i->second.seen < old->second.seen) old = i;
            people.erase(old);
        }
        Person n; n.token = RandomHex(16); n.id = RandomHex(4); n.local = local; n.since = now; n.ip = q.peer;
        p = &(people[n.token] = n);
    }
    if (!acc.pin.empty() && !local) p->pinOk = true;
    if (name.empty()) name = p->name.empty() ? (local ? "Host" : "Guest") : p->name;
    // two people of the same name: the later one is told apart by a number
    std::string want = name;
    for (int k = 2; k < 100; k++) { bool taken = false; for (auto& kv : people) if (&kv.second != p && kv.second.name == want && now - kv.second.seen < 600) taken = true; if (!taken) break; want = name + " " + std::to_string(k); }
    bool fresh = p->name.empty(); std::string was = p->name; p->name = want; p->seen = now; p->ip = q.peer;
    if (fresh) b->Note(0, want + " opened the board" + (local ? " on the host's computer" : Manages(p, local) ? ", and can manage" : ", to watch") + (local ? "" : " (from " + q.peer + ")"));
    else if (was != want) b->Note(0, was + " is now called " + want);
    Json o = Json::Obj(); o.Set("ok", true); o.Set("token", p->token); o.Set("team", TeamJ(p, local)); JsonRes(r, 200, o);
}
void Team::Op(const TeamReq& q, bool local, Person* me, TeamOut& r) {
    Json j; if (!Json::Parse(q.body, j)) { JsonRes(r, 400, Refuse("bad JSON")); return; }
    std::string op = j["op"].Str();
    if (op == "bye") { if (me) me->seen = Clock() - 21; Json o = Json::Obj(); o.Set("ok", true); JsonRes(r, 200, o); return; }
    if (!local) { JsonRes(r, 403, Refuse("only the host, at the game's own computer, sets who may do what")); return; }
    if (op == "access") {
        std::string was = acc.pin;
        if (j.Has("others")) acc.othersManage = j["others"].Str() == "manage";
        if (j.Has("stopAll")) acc.stopAllEveryone = j["stopAll"].Str() != "managers";
        if (j.Has("pin")) {
            std::string pin = j["pin"].Str(); for (char ch : pin) if (ch < 33 || ch > 126) { JsonRes(r, 400, Refuse("a PIN is letters and digits, no spaces")); return; }
            if (!pin.empty() && pin.size() < 4) { JsonRes(r, 400, Refuse("a PIN needs 4 characters or more")); return; }
            acc.pin = pin.substr(0, 32);
            if (acc.pin != was) for (auto& kv : people) kv.second.pinOk = false;   // a new PIN: those who knew the old one ask again
        }
        Save();
        b->Note(1, std::string("the host set: others ") + (acc.othersManage ? "can manage" : "can watch") + (acc.pin.empty() ? "" : ", with a PIN") + (acc.stopAllEveryone ? "; STOP ALL works for everyone" : "; STOP ALL for managers only"));
        Json o = Json::Obj(); o.Set("ok", true); JsonRes(r, 200, o); return;
    }
    if (op == "role") {
        Person* p = nullptr; for (auto& kv : people) if (kv.second.id == j["id"].Str()) p = &kv.second;
        if (!p) { JsonRes(r, 404, Refuse("no one of that id")); return; }
        if (p->local) { JsonRes(r, 400, Refuse("the host's own computer always manages")); return; }
        std::string role = j["role"].Str(); p->role = role == "manage" ? 2 : role == "watch" ? 1 : 0;
        b->Note(1, p->name + (Manages(p, false) ? " can manage now" : " can only watch now"));
        Json o = Json::Obj(); o.Set("ok", true); JsonRes(r, 200, o); return;
    }
    JsonRes(r, 400, Refuse("unknown op '" + op + "'"));
}


void Team::Use(Board* board, bool onLan, const std::string& f) { std::lock_guard<std::mutex> l(tm); b = board; lan = onLan; file = f; Load(); }
Team::Person* Team::Me(const TeamReq& q, bool local) {
    auto it = people.find(q.token);   // a token from this computer is no use from another, nor the other way round
    Person* me = it != people.end() && it->second.local == local ? &it->second : nullptr;
    if (me) { me->seen = Clock(); me->ip = q.peer; me->doing = CleanName(UrlDecode(q.doing)); }
    return me;
}
bool Team::Check(const TeamReq& q, TeamOut& r, Actor& who) {
    if (q.path.rfind("/api/", 0) != 0) return true;   // the page itself, to ask for the PIN
    std::lock_guard<std::mutex> l(tm);
    bool local = IsLocal(q.peer); std::string tok = q.token;
    TeamReq qq = q; if (tok.empty() && q.method == "GET") qq.token = QueryArg(q.query, "t");   // (a plain link: Save a copy)
    Person* me = Me(qq, local);
    if (me) { who.id = me->id; who.name = me->name; }
    bool ours = q.method == "POST" && (q.path == "/api/hello" || q.path == "/api/team");
    if (ours && !q.marked) { r.code = 403; r.type = "text/plain"; r.body = "missing the X-Fleet-Board header"; return false; }
    if (ours && q.path == "/api/hello") { Hello(q, local, r); return false; }
    // with a PIN, another device sees nothing but the page itself until it has given it
    if (!local && !acc.pin.empty() && !(me && me->pinOk)) { Json o = Refuse("This board needs a PIN: ask the host for it"); o.Set("needPin", true); JsonRes(r, 401, o); return false; }
    if (ours) { Op(q, local, me, r); return false; }
    if (q.method == "POST" && (q.path == "/api/cmd" || q.path == "/api/plan")) {
        if (!local && !me) { JsonRes(r, 403, Refuse("This page has not said who it is: reload it")); return false; }
        Json cmd; bool stop = q.path == "/api/cmd" && Json::Parse(q.body, cmd) && cmd["op"].Str() == "stopall";
        if (!Manages(me, local) && !(stop && acc.stopAllEveryone)) {   // refused here, whatever the page shows
            Json o = Refuse(stop ? "Only managers can press STOP ALL on this board: ask the host" : "You are watching: only managers can change things. The host can let you manage"); o.Set("viewer", true); JsonRes(r, 403, o); return false;
        }
    }
    return true;
}
std::string Team::WithState(std::string s, const TeamReq& q, int p) {
    std::lock_guard<std::mutex> l(tm); port = p;
    bool local = IsLocal(q.peer); TeamReq qq = q; Person* me = Me(qq, local);
    if (!s.empty() && s.back() == '}') { s.pop_back(); s += ",\"team\":" + TeamJ(me, local).Dump() + "}"; }
    return s;
}

}  // namespace fb
