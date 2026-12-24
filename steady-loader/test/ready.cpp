// Tests ready.h: when a truck is taken for loading, and the words the board shows when it is not.
//   g++ -std=c++17 -Isteady-loader/src steady-loader/test/ready.cpp -o build/loader-ready && ./build/loader-ready
#include "ready.h"
#include "core.h"
#include <cstdio>
#include <cstring>
using namespace sl;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

int main() {
    Stance s; s.stillN = 100; s.drift = 0; s.bodyKnown = true; s.bodyDeg = 0.5; s.roll = 0.02; s.pitch = 0.05;
    CHECK(Judge(s, false).ready); CHECK(Judge(s, true).ready);

    // a truck that has just stopped is not taken; one already taken stays so while it settles under a bucket
    Stance m = s; m.stillN = 10; m.drift = 0.08;
    CHECK(!Judge(m, false).ready && Judge(m, false).why == NotReady::Moving); CHECK(Judge(m, true).ready);
    // one that creeps away (a loaded truck on a slope): given up once it is 0.3 m from where it stood when taken (game.cpp
    // takes where it stands as the new mark only once it has stood still for a second again)
    Stance c = s; c.drift = 0.45; c.stillN = 0; CHECK(!Judge(c, true).ready && Judge(c, true).moved > 0.4);
    c.stillN = 50; CHECK(!Judge(c, true).ready);
    Stance u = s; u.drift = -1; u.stillN = 10; CHECK(!Judge(u, true).ready);   // where it was taken not known: as a new one

    // the owner's case: taken just under the limit, nose up; each bucket tips it a little more on its springs
    Stance n = s; n.pitch = 0.19; CHECK(Judge(n, false).ready);
    n.pitch = 0.21; CHECK(!Judge(n, false).ready && Judge(n, false).why == NotReady::Nose); CHECK(Judge(n, true).ready);
    n.pitch = 0.35; CHECK(!Judge(n, true).ready);   // loosened, not gone
    Stance r = s; r.roll = -0.2; CHECK(!Judge(r, false).ready && Judge(r, false).why == NotReady::Leans); CHECK(Judge(r, true).ready);
    Stance b = s; b.bodyDeg = 8; CHECK(!Judge(b, false).ready && Judge(b, false).why == NotReady::BodyUp); CHECK(Judge(b, true).ready);
    b.bodyDeg = 30; CHECK(!Judge(b, true).ready);
    b.bodyKnown = false; CHECK(Judge(b, false).ready);   // not known: not held against it

    // the words: plain ASCII, short enough for the report's 96 bytes with a long truck name, whole degrees
    const char* name = "delivered_hauler_l40d";
    Stance nose = s; nose.pitch = 0.21; Stance up = s; up.bodyDeg = 30;
    std::string w = WhyNotTaken(name, Judge(nose, false), true, 12, 45);
    printf("%s\n", w.c_str());
    CHECK(w.find(name) == 0 && w.find("12 deg nose") != std::string::npos && w.find("at most") != std::string::npos);
    Stance lean = s; lean.roll = 0.2;
    std::string all[] = {WhyNotTaken(name, Judge(m, false), true, 12, 45), WhyNotTaken(name, Judge(c, true), true, 12, 45), WhyNotTaken(name, Judge(lean, false), true, 12, 45), WhyNotTaken(name, Judge(up, true), true, 12, 45), w,
                         WhyNotTaken(name, Readiness(), true, 52, 45), WhyNotTaken(name, Readiness(), false, 0, 0)};
    for (auto& x : all) { printf("%s\n", x.c_str()); CHECK(!x.empty() && x.size() < 96); for (char c : x) CHECK((unsigned char)c < 128); }
    CHECK(all[5].find("52 m") != std::string::npos && all[1].find("moved 0.5 m") != std::string::npos);
    CHECK(WhyNotTaken(name, Judge(s, false), true, 12, 45).empty());   // ready and near: nothing to say

    // the owner's Volvo with its smooth bucket: measured while the bucket was still being drawn onto the pins it was refused; where it sits it is not
    LoaderParts q; q.axleF = 2.15; q.axleR = -2.15; q.steer = 41 * DEG; q.wheel = 1.045; q.armY = 2.73; q.armZ = 0.91; q.pinY = 0.62; q.pinZ = 4.04; q.armMin = -4 * DEG; q.armMax = 78 * DEG; q.curlMin = -52 * DEG; q.curlMax = 41.5 * DEG; q.half = 1.945;
    Seat seat; Machine mach; std::string why; bool still = false; int t = 0;
    for (; t < 300 && !still; t++) { const double off = t < 90 ? 0.4 * (1 - t / 90.0) : 0; still = seat.Still(0.025 - 0.62 + off, 2.34); if (t == 0) { q.lipY = seat.y; q.lipZ = seat.z; CHECK(!MakeMachine(q, mach, why)); CHECK(why.find("does not reach the ground") != std::string::npos); } }
    CHECK(still && t > 100 && t < 130); seat.Take(); q.lipY = seat.gotY; q.lipZ = seat.gotZ; CHECK(MakeMachine(q, mach, why)); CHECK(!seat.Moved());
    seat.Still(-0.50, 2.34); CHECK(!seat.Moved()); for (int i = 0; i < 40; i++) seat.Still(-0.50, 2.34); CHECK(seat.Moved());   // it sits elsewhere now: measured again
    printf(fails ? "%d FAILED\n" : "ready: all passed\n", fails);
    return fails != 0;
}
