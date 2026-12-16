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
#define SHUT_BOTH SD_BOTH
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
#define SHUT_BOTH SHUT_RDWR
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
    { std::ofstream f(tmp, std::ios::binary | std::ios::trunc); if (!f) return false; f << text; f.close(); if (!f) return false; }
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
void WebServer::ReapClients() {
    std::vector<std::unique_ptr<Client>> done;
    {
        std::lock_guard<std::mutex> lk(clientMu);
        for (auto it = clients.begin(); it != clients.end();) {
            if ((*it)->done.load(std::memory_order_acquire)) {
                done.push_back(std::move(*it));
                it = clients.erase(it);
            } else {
                ++it;
            }
        }
    }
    for (auto& cl : done) if (cl->th.joinable()) cl->th.join();
}
void WebServer::Stop() {
    if (!run) return;
    run = false;
    if (th.joinable()) th.join();
    bool had = ls != -1;
    if (ls != -1) { CLOSESOCK((sock_t)ls); ls = -1; }
    std::vector<std::unique_ptr<Client>> live;
    {
        std::lock_guard<std::mutex> lk(clientMu);
        for (auto& cl : clients) if (cl->sock != -1) shutdown((sock_t)cl->sock, SHUT_BOTH);
        live = std::move(clients);
    }
    for (auto& cl : live) if (cl->th.joinable()) cl->th.join();
    if (had && b && !cfg.planFile.empty() && b->Dirty()) {
        if (!WriteFileAtomic(cfg.planFile, b->PlanJson())) b->MarkDirty();
    }
}

void WebServer::Loop() {
    using clk = std::chrono::steady_clock; auto t0 = clk::now();
    saveFails = 0; lastSave = 0; nextSaveTry = 0;
    for (int k = 0; run && ls == -1; k++) {   // waiting for the port. Until it is ours the plan is not ours to write: a second game may have it
        std::this_thread::sleep_for(std::chrono::milliseconds(100)); if (k % 10 != 9 || !run || !Open()) continue;
        std::string text; if (!cfg.planFile.empty() && !b->IsDirty() && ReadFile(cfg.planFile, text)) b->LoadPlan(text, nullptr);
    }
    while (run && ls != -1) {
        ReapClients();
        fd_set rs; FD_ZERO(&rs); FD_SET((sock_t)ls, &rs);
        timeval tv{0, 250000};
        int n = select((int)ls + 1, &rs, nullptr, nullptr, &tv);
        double now = std::chrono::duration<double>(clk::now() - t0).count();
        if (now - lastSave > 1.0 && now >= nextSaveTry) {   // the plan is written here, never on the game's threads
            lastSave = now;
            if (!cfg.planFile.empty() && b->Dirty()) {
                if (WriteFileAtomic(cfg.planFile, b->PlanJson())) {
                    if (saveFails > 0) Say("web: plan saved again (%s)", cfg.planFile.c_str());
                    saveFails = 0; nextSaveTry = 0;
                } else {
                    b->MarkDirty();   // retry with backoff instead of silently losing the edit or spamming every second
                    saveFails++;
                    static const double kBackoff[] = {2.0, 5.0, 15.0, 60.0};
                    double wait = kBackoff[std::min(saveFails - 1, 3)];
                    nextSaveTry = now + wait;
                    if (saveFails <= 4 || saveFails % 5 == 0)
                        Say("web: could not write %s (retrying in %.0f s)", cfg.planFile.c_str(), wait);
                }
            }
        }
        if (n <= 0 || !run || ls == -1 || !FD_ISSET((sock_t)ls, &rs)) continue;
        sockaddr_in pa{}; socklen_t pl = sizeof pa;
        sock_t c = accept((sock_t)ls, (sockaddr*)&pa, &pl);
        if (c == INVALID_SOCKET) continue;
        unsigned ip = ntohl(pa.sin_addr.s_addr); char pt[20]; snprintf(pt, sizeof pt, "%u.%u.%u.%u", ip >> 24, (ip >> 16) & 255, (ip >> 8) & 255, ip & 255);
        std::string peer = pt;   // who is at the other end (team.h)
        int nodelay = 1;
        setsockopt(c, IPPROTO_TCP, TCP_NODELAY, (const char*)&nodelay, sizeof nodelay);
#ifdef _WIN32
        DWORD rto = 1500, sto = 2000;
        setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, (const char*)&rto, sizeof rto);
        setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, (const char*)&sto, sizeof sto);
#else
        timeval rto{1, 500000}, sto{2, 0};
        setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &rto, sizeof rto);
        setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, &sto, sizeof sto);
#endif
        ReapClients();
        size_t cur = 0;
        { std::lock_guard<std::mutex> lk(clientMu); cur = clients.size(); }
        if (cur >= 64) {
#ifdef _WIN32
            DWORD fast = 50; setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, (const char*)&fast, sizeof fast);
            int sflags = 0;
#else
            timeval fast{0, 50000}; setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, &fast, sizeof fast);
            int sflags = MSG_DONTWAIT;
#ifdef MSG_NOSIGNAL
            sflags |= MSG_NOSIGNAL;
#endif
#endif
            static const char kBusy[] = "HTTP/1.1 503 Service Unavailable\r\nContent-Length: 4\r\nRetry-After: 1\r\nConnection: close\r\n\r\nbusy";
            send(c, kBusy, (int)sizeof(kBusy) - 1, sflags);
            CLOSESOCK(c);
            continue;
        }
        auto cl = std::make_unique<Client>();
        cl->sock = (intptr_t)c;
        Client* raw = cl.get();
        cl->th = std::thread([this, raw, c, peer] {
            Handle((intptr_t)c, peer);
            {
                std::lock_guard<std::mutex> lk(clientMu);
                raw->sock = -1;
            }
            CLOSESOCK(c);
            raw->done.store(true, std::memory_order_release);
        });
        std::lock_guard<std::mutex> lk(clientMu);
        clients.push_back(std::move(cl));
    }
}

static bool SendAll(sock_t c, const char* data, size_t len) {
    size_t o = 0;
#ifdef MSG_NOSIGNAL
    int flags = MSG_NOSIGNAL;
#else
    int flags = 0;
#endif
    while (o < len) {
        int k = send(c, data + o, (int)std::min<size_t>(len - o, 1 << 16), flags);
        if (k <= 0) return false;
        o += (size_t)k;
    }
    return true;
}
static bool Reply(sock_t c, int code, const char* type, const std::string& body, const char* extra = "", bool keepAlive = false) {
    const char* msg = code == 200 ? "OK" : code == 204 ? "No Content" : code == 400 ? "Bad Request" : code == 401 ? "Unauthorized" : code == 403 ? "Forbidden" : code == 404 ? "Not Found" : code == 413 ? "Too Large" : "Error";
    char h[512];
    int hl = snprintf(h, sizeof h,
        "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nCache-Control: no-store\r\nConnection: %s\r\nX-Content-Type-Options: nosniff\r\n%s\r\n",
        code, msg, type, body.size(), keepAlive ? "keep-alive" : "close", extra);
    if (hl <= 0 || hl >= (int)sizeof h) return false;
    if (!SendAll(c, h, (size_t)hl)) return false;
    if (!body.empty() && !SendAll(c, body.data(), body.size())) return false;
    return true;
}
static std::string Lower(std::string s) { for (auto& ch : s) ch = (char)tolower((unsigned char)ch); return s; }
// the Host header names this machine: localhost, 127.x, or (on the network) a plain IPv4 address
static bool HostOk(const std::string& host, bool lan) {
    std::string h = Lower(host.substr(0, host.rfind(':') == std::string::npos ? host.size() : host.rfind(':')));
    if (h == "localhost" || h.rfind("127.", 0) == 0) return true;
    if (!lan) return false;
    if (h.empty()) return false;
    for (char ch : h) if (!(isdigit((unsigned char)ch) || ch == '.')) return false;
    return true;
}

static bool WaitReadable(sock_t c, const std::atomic<bool>& run, int totalMs) {
    int waited = 0;
    while (run.load(std::memory_order_relaxed) && waited < totalMs) {
        fd_set rs; FD_ZERO(&rs); FD_SET(c, &rs);
        int step = std::min(200, totalMs - waited);
        timeval tv{step / 1000, (step % 1000) * 1000};
        int n = select((int)c + 1, &rs, nullptr, nullptr, &tv);
        if (n > 0) return true;
        if (n < 0) return false;
        waited += step;
    }
    return false;
}

void WebServer::Handle(intptr_t sk, const std::string& peer) {
    sock_t c = (sock_t)sk;
    std::string bufIn;
    char buf[8192];
    for (int reqs = 0; reqs < 64 && run.load(std::memory_order_relaxed); reqs++) {
        size_t headEnd = bufIn.find("\r\n\r\n");
        while (headEnd == std::string::npos) {
            if (!WaitReadable(c, run, reqs == 0 ? 1500 : 3000)) return;
            int k = recv(c, buf, sizeof buf, 0); if (k <= 0) return;
            bufIn.append(buf, (size_t)k); headEnd = bufIn.find("\r\n\r\n");
            if (bufIn.size() > 64 * 1024 && headEnd == std::string::npos) { Reply(c, 413, "text/plain", "too large"); return; }
        }
        std::string head = bufIn.substr(0, headEnd);
        bufIn.erase(0, headEnd + 4);
        std::istringstream hs(head); std::string method, target, ver; hs >> method >> target >> ver;
        std::string line, host, conn, token, doing; size_t clen = 0; bool marked = false;
        std::getline(hs, line);
        while (std::getline(hs, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            size_t p = line.find(':'); if (p == std::string::npos) continue;
            std::string k = Lower(line.substr(0, p)), v = line.substr(p + 1); while (!v.empty() && v[0] == ' ') v.erase(0, 1);
            if (k == "content-length") clen = (size_t)strtoull(v.c_str(), nullptr, 10);
            else if (k == "host") host = v;
            else if (k == "connection") conn = Lower(v);
            else if (k == "x-fleet-board") marked = true;
            else if (k == "x-fleet-token") token = v;
            else if (k == "x-fleet-doing") doing = v.substr(0, 200);
        }
        std::string path = target, query; size_t q = target.find('?'); if (q != std::string::npos) { path = target.substr(0, q); query = target.substr(q + 1); }
        size_t most = path == "/api/plan" ? 2 * 1024 * 1024 : path == "/api/cmd" ? 256 * 1024 : 4096;   // no more than each kind of request needs
        if (clen > most) { Reply(c, 413, "text/plain", "too large"); return; }
        while (bufIn.size() < clen) {
            if (!WaitReadable(c, run, 2000)) { Reply(c, 400, "text/plain", "incomplete body"); return; }
            int k = recv(c, buf, sizeof buf, 0); if (k <= 0) { Reply(c, 400, "text/plain", "incomplete body"); return; }
            bufIn.append(buf, (size_t)k);
        }
        std::string body = bufIn.substr(0, clen);
        bufIn.erase(0, clen);

        bool keepAlive = (ver == "HTTP/1.1" && conn.find("close") == std::string::npos) ||
                         (ver == "HTTP/1.0" && conn.find("keep-alive") != std::string::npos);

        if (!HostOk(host, cfg.lan)) { Reply(c, 403, "text/plain", "Fleet Board answers only on this computer's own address"); return; }
        const char* J = "application/json; charset=utf-8";

        TeamReq tq{method, path, query, body, peer, token, doing, marked}; TeamOut to; Actor who;
        bool ok = false;
        if (method == "GET" && (path == "/" || path == "/index.html")) {
            std::string page;
            if (cfg.pageFile.empty() || !ReadFile(cfg.pageFile, page)) page = BuiltInPage();
            ok = Reply(c, 200, "text/html; charset=utf-8", page, "", keepAlive);
        } else if (!team.Check(tq, to, who)) {   // several people at once (team.h): who this is, and whether they may
            ok = Reply(c, to.code, to.type.c_str(), to.body, "", keepAlive);
        } else if (method == "GET" && path == "/api/state") {
            // several askers at once (two pages, the haul strip, a script) share one state: the board is asked, and locked against the
            // game's tick, at most once in STATE_KEEP_MS for each kind; a command or a new plan is seen at once all the same
            std::string resp; {
                std::lock_guard<std::mutex> lk(boardApiMu); StateKept& k = stateKept[query.find("full=1") != std::string::npos ? 1 : 0];
                const double nowMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
                if (k.at < 0 || nowMs < k.at || nowMs - k.at >= STATE_KEEP_MS) { k.text = b->State(&k == &stateKept[1]); k.at = nowMs; }
                resp = k.text;
            }
            resp = team.WithState(std::move(resp), tq, port);
            ok = Reply(c, 200, J, resp, "", keepAlive);
        } else if (method == "GET" && path == "/api/trails") {
            std::string resp; { std::lock_guard<std::mutex> lk(boardApiMu); resp = b->Trails(); }
            ok = Reply(c, 200, J, resp, "", keepAlive);
        } else if (method == "GET" && path == "/api/plan") {
            std::string resp; { std::lock_guard<std::mutex> lk(boardApiMu); resp = b->PlanJson(); }
            ok = Reply(c, 200, J, resp, "Content-Disposition: attachment; filename=\"fleet_plan.json\"\r\n", keepAlive);
        } else if (method == "GET" && path == "/api/stats.csv") {
            std::string resp; { std::lock_guard<std::mutex> lk(boardApiMu); resp = b->StatsCsv(); }
            ok = Reply(c, 200, "text/csv; charset=utf-8", resp, "Content-Disposition: attachment; filename=\"fleet_stats.csv\"\r\n", keepAlive);
        } else if (method == "POST" && (path == "/api/cmd" || path == "/api/plan")) {
            if (!marked) { Reply(c, 403, "text/plain", "missing the X-Fleet-Board header"); return; }
            if (path == "/api/plan") {
                std::string err; bool loaded = false;
                { std::lock_guard<std::mutex> lk(boardApiMu); loaded = b->LoadPlan(body, &err, who); stateKept[0].at = stateKept[1].at = -1; }
                Json o = Json::Obj(); o.Set("ok", loaded); if (!loaded) o.Set("error", err);
                ok = Reply(c, loaded ? 200 : 400, J, o.Dump(), "", keepAlive);
            } else {
                Json cmd; std::string err;
                if (!Json::Parse(body, cmd, &err)) {
                    Json o = Json::Obj(); o.Set("ok", false); o.Set("error", "bad JSON: " + err);
                    ok = Reply(c, 400, J, o.Dump(), "", keepAlive);
                } else {
                    Json r; { std::lock_guard<std::mutex> lk(boardApiMu); r = b->Command(cmd, who); stateKept[0].at = stateKept[1].at = -1; }
                    ok = Reply(c, 200, J, r.Dump(), "", keepAlive);
                }
            }
        } else if (method == "GET" && cfg.survey) {
            std::string type, out; int code = 200;
            if (cfg.survey->Handle(path, query, &type, &out, &code)) ok = Reply(c, code, type.c_str(), out, "", keepAlive);
            else ok = Reply(c, 404, "text/plain", "not here", "", keepAlive);
        } else if (method == "GET" && path == "/favicon.ico") {
            ok = Reply(c, 204, "text/plain", "", "", keepAlive);
        } else {
            ok = Reply(c, 404, "text/plain", "not here", "", keepAlive);
        }
        if (!ok || !keepAlive) return;
    }
}

}  // namespace fb
