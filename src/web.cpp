#include "web.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <chrono>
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
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
typedef int sock_t;
#define CLOSESOCK close
#define INVALID_SOCKET (-1)
#endif

namespace fb {

void WebServer::Say(const char* fmt, ...) {
    if (!cfg.log) return;
    char t[400]; va_list a; va_start(a, fmt); vsnprintf(t, sizeof t, fmt, a); va_end(a); cfg.log(t);
}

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

bool WebServer::Start(Board* board, const WebConfig& c) {
    Stop();
    b = board; cfg = c; team.Use(b, cfg.lan, cfg.teamFile);
#ifdef _WIN32
    WSADATA wd; if (WSAStartup(MAKEWORD(2, 2), &wd)) { Say("web: no network (WSAStartup failed)"); return false; }
#endif
    if (!cfg.planFile.empty()) {
        std::string text, err;
        if (ReadFile(cfg.planFile, text)) {
            if (b->LoadPlan(text, &err)) Say("web: plan read from %s", cfg.planFile.c_str());
            else Say("web: the plan file %s could not be read (%s): starting empty, the file is kept as .bad", cfg.planFile.c_str(), err.c_str()), WriteFileAtomic(cfg.planFile + ".bad", text);
        }
    }
    port = 0;
    if (!Open()) {
        if (!cfg.wait) { Say("web: port %d is taken (another program, or a second game?): set another \"port\" in mod_configs\\fleet_board.ini", cfg.port); return false; }
        Say("web: port %d is in use: trying again until it is free (a game that just closed keeps it a minute or two; if it stays so, set another \"port\" in mod_configs\\fleet_board.ini)", cfg.port);
    }
    run = true; th = std::thread([this] { Loop(); });
    return true;
}
bool WebServer::Open() {
    sock_t s = socket(AF_INET, SOCK_STREAM, 0);
    if (s == INVALID_SOCKET) return false;
    int yes = 1;
#ifdef _WIN32
    // on Windows SO_REUSEADDR would let a second game take the same port without an error: ask for it alone
    setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char*)&yes, sizeof yes);
#else
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char*)&yes, sizeof yes);
#endif
    sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons((unsigned short)cfg.port);
    a.sin_addr.s_addr = htonl(cfg.lan ? INADDR_ANY : INADDR_LOOPBACK);
    if (bind(s, (sockaddr*)&a, sizeof a) || listen(s, 16)) { CLOSESOCK(s); return false; }
    socklen_t al = sizeof a; getsockname(s, (sockaddr*)&a, &al); port = ntohs(a.sin_port);
    ls = (intptr_t)s;
    Say("web: the board is at http://127.0.0.1:%d/%s", port.load(), cfg.lan ? " (and on this computer's network address)" : "");
    return true;
}
void WebServer::Stop() {
    if (!run) return;
    run = false;
    if (th.joinable()) th.join();
    if (ls != -1) CLOSESOCK((sock_t)ls);
    bool had = ls != -1; ls = -1;
    if (had && b && !cfg.planFile.empty() && b->Dirty()) WriteFileAtomic(cfg.planFile, b->PlanJson());
}

void WebServer::Loop() {
    using clk = std::chrono::steady_clock; auto t0 = clk::now();
    for (int k = 0; run && ls == -1; k++) {   // waiting for the port. Until it is ours the plan is not ours to write: a second game may have it
        std::this_thread::sleep_for(std::chrono::milliseconds(100)); if (k % 10 != 9 || !run || !Open()) continue;
        std::string text; if (!cfg.planFile.empty() && !b->Dirty() && ReadFile(cfg.planFile, text)) b->LoadPlan(text, nullptr);
    }
    while (run) {
        fd_set rs; FD_ZERO(&rs); FD_SET((sock_t)ls, &rs);
        timeval tv{0, 250000};
        int n = select((int)ls + 1, &rs, nullptr, nullptr, &tv);
        double now = std::chrono::duration<double>(clk::now() - t0).count();
        if (now - lastSave > 1.0) {   // the plan is written here, never on the game's threads
            lastSave = now;
            if (!cfg.planFile.empty() && b->Dirty() && !WriteFileAtomic(cfg.planFile, b->PlanJson())) Say("web: could not write %s", cfg.planFile.c_str());
        }
        if (n <= 0 || !FD_ISSET((sock_t)ls, &rs)) continue;
        sockaddr_in pa{}; socklen_t pl = sizeof pa;
        sock_t c = accept((sock_t)ls, (sockaddr*)&pa, &pl);
        if (c == INVALID_SOCKET) continue;
        unsigned ip = ntohl(pa.sin_addr.s_addr); char peer[20]; snprintf(peer, sizeof peer, "%u.%u.%u.%u", ip >> 24, (ip >> 16) & 255, (ip >> 8) & 255, ip & 255);   // who is at the other end (team.h)
#ifdef _WIN32
        DWORD to = 3000; setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, (const char*)&to, sizeof to);
#else
        timeval to{3, 0}; setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &to, sizeof to);
#endif
        Handle((intptr_t)c, peer);
        CLOSESOCK(c);
    }
}

static void SendAll(sock_t c, const std::string& s) {
    size_t o = 0;
    while (o < s.size()) { int k = send(c, s.data() + o, (int)std::min<size_t>(s.size() - o, 1 << 16), 0); if (k <= 0) return; o += (size_t)k; }
}
static void Reply(sock_t c, int code, const char* type, const std::string& body, const char* extra = "") {
    const char* msg = code == 200 ? "OK" : code == 204 ? "No Content" : code == 400 ? "Bad Request" : code == 401 ? "Unauthorized" : code == 403 ? "Forbidden" : code == 404 ? "Not Found" : code == 413 ? "Too Large" : "Error";
    char h[512];
    snprintf(h, sizeof h, "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nCache-Control: no-store\r\nConnection: close\r\nX-Content-Type-Options: nosniff\r\n%s\r\n",
             code, msg, type, body.size(), extra);
    SendAll(c, std::string(h) + body);
}
static std::string Lower(std::string s) { for (auto& ch : s) ch = (char)tolower((unsigned char)ch); return s; }
// the Host header names this machine: localhost, 127.x, or (on the network) a plain IPv4 address
static bool HostOk(const std::string& host, bool lan) {
    std::string h = host.substr(0, host.rfind(':') == std::string::npos ? host.size() : host.rfind(':'));
    if (h == "localhost" || h.rfind("127.", 0) == 0) return true;
    if (!lan) return false;
    if (h.empty()) return false;
    for (char ch : h) if (!(isdigit((unsigned char)ch) || ch == '.')) return false;
    return true;
}

void WebServer::Handle(intptr_t sk, const std::string& peer) {
    sock_t c = (sock_t)sk;
    std::string req; char buf[8192]; size_t headEnd = std::string::npos;
    while (headEnd == std::string::npos) {
        int k = recv(c, buf, sizeof buf, 0); if (k <= 0) return;
        req.append(buf, (size_t)k); headEnd = req.find("\r\n\r\n");
        if (req.size() > 64 * 1024 && headEnd == std::string::npos) { Reply(c, 413, "text/plain", "too large"); return; }
    }
    std::string head = req.substr(0, headEnd), body = req.substr(headEnd + 4);
    std::istringstream hs(head); std::string method, target, ver; hs >> method >> target >> ver;
    std::string line, host, token, doing; size_t clen = 0; bool marked = false;
    std::getline(hs, line);
    while (std::getline(hs, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t p = line.find(':'); if (p == std::string::npos) continue;
        std::string k = Lower(line.substr(0, p)), v = line.substr(p + 1); while (!v.empty() && v[0] == ' ') v.erase(0, 1);
        if (k == "content-length") clen = (size_t)strtoul(v.c_str(), nullptr, 10);
        else if (k == "host") host = v;
        else if (k == "x-fleet-board") marked = true;
        else if (k == "x-fleet-token") token = v; else if (k == "x-fleet-doing") doing = v.substr(0, 200);
    }
    std::string path = target, query; size_t q = target.find('?'); if (q != std::string::npos) { path = target.substr(0, q); query = target.substr(q + 1); }
    size_t most = path == "/api/plan" ? 2 * 1024 * 1024 : path == "/api/cmd" ? 256 * 1024 : 4096;   // no more than each kind of request needs
    if (clen > most || body.size() > most) { Reply(c, 413, "text/plain", "too large"); return; }
    while (body.size() < clen) { int k = recv(c, buf, sizeof buf, 0); if (k <= 0) break; body.append(buf, (size_t)k); }
    if (!HostOk(host, cfg.lan)) { Reply(c, 403, "text/plain", "Fleet Board answers only on this computer's own address"); return; }
    const char* J = "application/json; charset=utf-8";

    if (method == "GET" && (path == "/" || path == "/index.html")) {
        std::string page;
        if (cfg.pageFile.empty() || !ReadFile(cfg.pageFile, page)) page = BuiltInPage();
        Reply(c, 200, "text/html; charset=utf-8", page); return;
    }
    // several people at once (team.h): who this is, and whether they may
    TeamReq tq{method, path, query, body, peer, token, doing, marked}; TeamOut to; Actor who;
    if (!team.Check(tq, to, who)) { Reply(c, to.code, to.type.c_str(), to.body); return; }
    if (method == "GET" && path == "/api/state") { Reply(c, 200, J, team.WithState(b->State(query.find("full=1") != std::string::npos), tq, port)); return; }
    if (method == "GET" && path == "/api/trails") { Reply(c, 200, J, b->Trails()); return; }
    if (method == "GET" && path == "/api/plan") { Reply(c, 200, J, b->PlanJson(), "Content-Disposition: attachment; filename=\"fleet_plan.json\"\r\n"); return; }
    if (method == "POST" && (path == "/api/cmd" || path == "/api/plan")) {
        if (!marked) { Reply(c, 403, "text/plain", "missing the X-Fleet-Board header"); return; }
        if (path == "/api/plan") {
            std::string err; bool ok = b->LoadPlan(body, &err, who);
            Json o = Json::Obj(); o.Set("ok", ok); if (!ok) o.Set("error", err);
            Reply(c, ok ? 200 : 400, J, o.Dump()); return;
        }
        Json cmd; std::string err;
        if (!Json::Parse(body, cmd, &err)) { Json o = Json::Obj(); o.Set("ok", false); o.Set("error", "bad JSON: " + err); Reply(c, 400, J, o.Dump()); return; }
        Json r = b->Command(cmd, who);
        Reply(c, 200, J, r.Dump()); return;
    }
    if (method == "GET" && cfg.survey) {
        std::string type, out; int code = 200;
        if (cfg.survey->Handle(path, query, &type, &out, &code)) { Reply(c, code, type.c_str(), out); return; }
    }
    if (method == "GET" && path == "/favicon.ico") { Reply(c, 204, "text/plain", ""); return; }
    Reply(c, 404, "text/plain", "not here");
}

}  // namespace fb
