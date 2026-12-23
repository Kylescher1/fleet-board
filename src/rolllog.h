// Fleet Board: the mod's own log, for looking back at what happened. One file (fleet_board.log, beside the DLL), and never more
// than the last two hours in it: what the board said, each command it was given, each route it asked for, and every five seconds
// where each machine it drives was and what it was doing. Lines older than two hours are dropped: when the mod starts, and every
// few minutes while it runs (the file is written afresh then; between times lines are only added to its end).
#pragma once
#include <cstdio>
#include <ctime>
#include <deque>
#include <mutex>
#include <string>
#include <utility>

namespace fb {
class RollLog {
public:
    static constexpr double KEEP_S = 2 * 3600.0;   // how far back the file goes
    static constexpr double TRIM_S = 300;          // how often the old lines are dropped from the file
    static constexpr size_t MOST = 120000;         // lines at most, whatever their age
    ~RollLog() { if (f) fclose(f); }
    // (t: the time now, for tests)
    void Open(const std::string& file, std::time_t t = std::time(nullptr)) {
        std::lock_guard<std::mutex> l(mu); path = file; lines.clear(); if (f) { fclose(f); f = nullptr; }
        if (FILE* in = fopen(path.c_str(), "rb")) {   // what is there from before: the last two hours of it are kept
            std::string s; char b[4096]; std::time_t at = 0;
            auto take = [&] { if (s.empty()) return; std::time_t x = Stamp(s); if (x) at = x; if (at && std::difftime(t, at) <= KEEP_S && std::difftime(t, at) > -3600) lines.push_back({at, s}); s.clear(); };
            while (fgets(b, sizeof b, in)) { s += b; if (!s.empty() && s.back() == '\n') { s.pop_back(); if (!s.empty() && s.back() == '\r') s.pop_back(); take(); } }
            take(); fclose(in);
        }
        Write(); last = t;
    }
    void Line(const std::string& text, std::time_t t = std::time(nullptr)) {
        std::lock_guard<std::mutex> l(mu); if (path.empty()) return;
        char b[32]; std::tm tm{}; 
#ifdef _WIN32
        localtime_s(&tm, &t);
#else
        localtime_r(&t, &tm);
#endif
        strftime(b, sizeof b, "%Y-%m-%d %H:%M:%S", &tm);
        std::string s = std::string(b) + "  " + text; for (char& c : s) if (c == '\n' || c == '\r') c = ' ';
        lines.push_back({t, s});
        if (f) { fputs(s.c_str(), f); fputc('\n', f); fflush(f); }
        const bool old = std::difftime(t, lines.front().first) > KEEP_S;
        if ((old && std::difftime(t, last) >= TRIM_S) || lines.size() > MOST) { while (!lines.empty() && (std::difftime(t, lines.front().first) > KEEP_S || lines.size() > MOST - MOST / 10)) lines.pop_front(); Write(); last = t; }
    }
    size_t Size() { std::lock_guard<std::mutex> l(mu); return lines.size(); }
private:
    static std::time_t Stamp(const std::string& s) {   // the time a line starts with (0: none)
        std::tm tm{}; int y, mo, d, h, mi, se; if (sscanf(s.c_str(), "%d-%d-%d %d:%d:%d", &y, &mo, &d, &h, &mi, &se) != 6) return 0;
        tm.tm_year = y - 1900; tm.tm_mon = mo - 1; tm.tm_mday = d; tm.tm_hour = h; tm.tm_min = mi; tm.tm_sec = se; tm.tm_isdst = -1; std::time_t t = std::mktime(&tm); return t == (std::time_t)-1 ? 0 : t;
    }
    void Write() {   // the file afresh, from what is kept
        if (f) { fclose(f); f = nullptr; }
        if (FILE* o = fopen(path.c_str(), "wb")) { for (auto& x : lines) { fputs(x.second.c_str(), o); fputc('\n', o); } fclose(o); }
        f = fopen(path.c_str(), "ab");
    }
    std::mutex mu; std::string path; FILE* f = nullptr; std::deque<std::pair<std::time_t, std::string>> lines; std::time_t last = 0;
};
}
