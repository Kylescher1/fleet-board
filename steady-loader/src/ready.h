// Steady Loader: is a dump truck ready to be loaded, and if not, why not. Plain C++, no game: game.cpp measures the truck
// (Stance), this judges it, and the tests (test/ready.cpp) check the judging.
//
// A truck is taken when it has stood still for a second, its body is down and it stands about level. The truck already
// being loaded is judged more loosely: every bucket that lands settles it a few centimetres and tips it a little on its
// springs, and before this it then stopped being "ready" for good, with the loader full beside it "waiting for a truck".
#pragma once
#include <cmath>
#include <cstdio>
#include <string>

namespace sl {

struct Stance {
    bool bodyKnown = false; double bodyDeg = 0;   // how far the body is tipped up
    int stillN = 0;                               // ticks it has stood within 5 cm
    double drift = -1;                            // m it has moved since the loader took it (-1: not taken, or not known)
    double roll = 0, pitch = 0;                   // sin of its lean sideways and of its nose up or down
};

enum class NotReady { None, Moving, BodyUp, Leans, Nose };

struct Readiness { bool ready = true; NotReady why = NotReady::None; double deg = 0, limitDeg = 0, moved = 0; };

// begun: the loader has taken this very truck (it goes to it, pours into it, or has put buckets in it already)
inline Readiness Judge(const Stance& s, bool begun) {
    const double PI_ = 3.14159265358979323846, D = 180 / PI_;
    const double bodyMax = begun ? 10 : 7, rollMax = begun ? 0.26 : 0.17, pitchMax = begun ? 0.30 : 0.2;
    Readiness r;
    auto no = [&](NotReady w, double deg, double lim) { r.ready = false; r.why = w; r.deg = deg; r.limitDeg = lim; return r; };
    // a new truck: still for a second. The one taken: within 0.3 m of where it stood when taken (a bucket landing rocks it a few
    // centimetres; one that creeps away, on a slope say, is given up all the same once it has gone that far)
    if (begun && s.drift >= 0) { if (s.drift > 0.3) { no(NotReady::Moving, 0, 0); r.moved = s.drift; return r; } }
    else if (s.stillN <= 60) return no(NotReady::Moving, 0, 0);
    if (s.bodyKnown && s.bodyDeg >= bodyMax) return no(NotReady::BodyUp, s.bodyDeg, bodyMax);
    if (std::fabs(s.roll) >= rollMax) return no(NotReady::Leans, std::asin(std::fmin(1.0, std::fabs(s.roll))) * D, std::asin(rollMax) * D);
    if (std::fabs(s.pitch) >= pitchMax) return no(NotReady::Nose, std::asin(std::fmin(1.0, std::fabs(s.pitch))) * D, std::asin(pitchMax) * D);
    return r;
}

// Why the loader, full and waiting, does not go to the truck the board says is ready: short and plain ASCII, it goes to the
// board's job card in a 96-byte field. Whole degrees only, so the text does not change with every tick.
inline std::string WhyNotTaken(const std::string& truck, const Readiness& r, bool seen, double dist, double range) {
    char b[96];
    if (!seen) snprintf(b, sizeof b, "%s is not seen within 80 m of the loader", truck.c_str());
    else if (dist > range) snprintf(b, sizeof b, "%s stands %.0f m off, more than %.0f m from the loader", truck.c_str(), dist, range);
    else if (r.why == NotReady::Moving && r.moved > 0) snprintf(b, sizeof b, "%s has moved %.1f m since its loading began", truck.c_str(), r.moved);
    else if (r.why == NotReady::Moving) snprintf(b, sizeof b, "%s has not stood still yet", truck.c_str());
    else if (r.why == NotReady::BodyUp) snprintf(b, sizeof b, "%s has its body up %.0f deg", truck.c_str(), r.deg);
    else if (r.why == NotReady::Leans) snprintf(b, sizeof b, "%s leans %.0f deg sideways, too much to load (%.0f at most)", truck.c_str(), r.deg, std::floor(r.limitDeg));
    else if (r.why == NotReady::Nose) snprintf(b, sizeof b, "%s stands %.0f deg nose up or down, too steep to load (%.0f at most)", truck.c_str(), r.deg, std::floor(r.limitDeg));
    else return "";
    return b;
}

}  // namespace sl
