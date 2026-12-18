// Keep-out zones from the board's map (FleetBoardKeepOuts): as boxes filling them (KeepBoxes) the way search never takes the
// loader into one, not even from right by it (KeepFor), and a big zone stays a few boxes near the loader.
#include "core.h"
#include <cstdio>
using namespace sl;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("  FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } else { printf("  ok   "); printf(__VA_ARGS__); printf("\n"); } } while (0)
static bool Covered(const std::vector<Box>& bs, V2 p) { for (auto& b : bs) if (Inside(b, p, 0)) return true; return false; }
int main() {
    // the boxes: every point of the outline is under one, they reach at most a cell and a half from it, a big zone far off is left out
    const std::vector<V2> zone{{-7, 10}, {7, 10}, {7, 15}, {-7, 15}};
    std::vector<Box> kb = KeepBoxes(zone, {0, 0}, 100);
    int bare = 0; for (size_t i = 0; i < zone.size(); i++) for (double t = 0; t <= 1; t += 0.02) { V2 a = zone[i], b = zone[(i + 1) % zone.size()]; if (!Covered(kb, a + (b - a) * t)) bare++; }
    CHECK(!kb.empty() && bare == 0, "the outline is covered (%zu boxes, %d points bare)", kb.size(), bare);
    CHECK(InPoly(zone, {0, 12}) && !InPoly(zone, {0, 5}) && !InPoly(zone, {8, 12}), "inside and outside");
    std::vector<V2> big; for (int i = 0; i < 32; i++) big.push_back({300 + 150 * cos(i * 2 * PI / 32), 150 * sin(i * 2 * PI / 32)});
    std::vector<Box> far = KeepBoxes(big, {0, 0}, 45), nearB = KeepBoxes(big, {150, 0}, 45);
    CHECK(far.empty() && nearB.size() > 0 && nearB.size() < 90, "a zone 300 m across: none from far off, %zu near its edge", nearB.size());
    // the way search, straight on through where the zone is: without it, it drives through it; with it, round it, every step clear
    Pose s{{0, 0}, 0, 0}; auto flat = [](V2, double& y) { y = 0; return true; }; Slip k; std::vector<Line> ls{Line{{0, 32}, 0}}; Room rm;
    auto through = [&](const Planner& p) { int n = 0; for (auto& st : p.path) { Footprint fp = Footprint::From(st.s, false); for (int i = 0; i < fp.n; i++) if (InPoly(zone, fp.pts[i])) { n++; break; } } return n; };
    Planner a; a.ground = flat; a.Start(s, ls, k, {}, rm, 2.0, 0); while (a.Busy()) a.Work(4000);
    CHECK(a.found && through(a) > 0, "without the zone the way goes through it (%d steps in it)", through(a));
    Planner b; b.ground = flat; b.Start(s, ls, k, kb, rm, 2.0, 0); while (b.Busy()) b.Work(4000);
    double side = 0; for (auto& st : b.path) side = std::max(side, std::fabs(st.s.p.x));
    CHECK(b.found, "with it a way is found (%zu steps, %.1f m to the side at most)", b.path.size(), side);
    CHECK(through(b) == 0, "no step of it puts the loader in the zone (%d did)", through(b));
    // the inside is filled: every point of a 40 x 40 zone is under a box, and still a few dozen boxes
    const std::vector<V2> sq{{-20, 10}, {20, 10}, {20, 50}, {-20, 50}}; std::vector<Box> sb = KeepBoxes(sq, {0, 0}, 60);
    int holes = 0; for (double x = -19.5; x < 20; x += 1) for (double z = 10.5; z < 50; z += 1) if (!Covered(sb, {x, z})) holes++;
    CHECK(holes == 0 && sb.size() < 60, "a 40 m square zone is filled (%zu boxes, %d points bare)", sb.size(), holes);
    // right by it, nose a metre or two from it, and sent to a line deep inside it: no way in is found (boxes it stands by get smaller, not dropped)
    for (double z0 : {0.0, 4.0, 6.0}) for (double x0 : {0.0, 2.0}) {
        Pose st{{x0, z0}, 0, 0}; std::vector<Box> obs; KeepFor(sb, st, 35, 0.45, obs);
        double nose = -1e9; Footprint f0 = Footprint::From(st, false); for (int i = 0; i < f0.n; i++) nose = std::max(nose, f0.pts[i].z);
        Planner p; p.ground = flat; std::vector<Line> deep{Line{{x0, 30}, 0}}; p.Start(st, deep, k, obs, rm, 2.0, 0); while (p.Busy()) p.Work(4000);
        int in = 0; for (auto& q : p.path) { Footprint f = Footprint::From(q.s, false); for (int i = 0; i < f.n; i++) if (InPoly(sq, f.pts[i])) { in++; break; } }
        CHECK(!p.found && in == 0, "nose %.1f m from the zone: no way 20 m into it (%s, %d steps in it)", 10 - nose, p.found ? "found one" : "none", in);
        Planner q2; q2.ground = flat; std::vector<Line> away{Line{{x0 - 25, -20}, PI}}; q2.Start(st, away, k, obs, rm, 2.0, 0); while (q2.Busy()) q2.Work(4000);
        CHECK(q2.found, "and it can still get away from it");
    }
    // standing in it already, 3 to 6 m in (game.cpp stops it there and says so): a way search from there finds no way deeper in
    for (double z0 : {14.0, 16.0}) {
        Pose st{{0, z0}, 0, 0}; std::vector<Box> obs; KeepFor(sb, st, 35, 0.45, obs);
        Planner p; p.ground = flat; std::vector<Line> deep{Line{{0, 38}, 0}}; p.Start(st, deep, k, obs, rm, 2.0, 0); while (p.Busy()) p.Work(4000);
        double far = 0; for (auto& q : p.path) far = std::max(far, q.s.p.z);
        CHECK(!p.found, "standing %.0f m into it: no way 20 m deeper (%s, %.1f m in at most)", z0 - 10, p.found ? "found one" : "none", far - 10);
        Planner q; q.ground = flat; std::vector<Line> along{Line{{14, z0}, PI / 2}}; q.Start(st, along, k, obs, rm, 2.0, 0); while (q.Busy()) q.Work(4000);
        CHECK(!q.found, "nor 14 m along inside it (%s)", q.found ? "found one" : "none");
    }
    // a diamond (edges at 45 degrees): filled, and nothing sticks out of it (boxes on a grid made a staircase reaching metres out)
    const std::vector<V2> dia{{0, 10}, {28, 38}, {0, 66}, {-28, 38}}; std::vector<Box> db = KeepBoxes(dia, {0, 0}, 100);
    int dh = 0, outC = 0; for (double x = -28; x <= 28; x += 0.5) for (double z = 10; z <= 66; z += 0.5) { const V2 q{x, z}; double e = 1e9; for (size_t i = 0; i < dia.size(); i++) { V2 a = dia[i], b = dia[(i + 1) % dia.size()]; double t = std::clamp(Dot(q - a, b - a) / Dot(b - a, b - a), 0.0, 1.0); e = std::min(e, Dist(q, a + (b - a) * t)); }
        if (InPoly(dia, q) && !Covered(db, q)) dh++; if (!InPoly(dia, q) && e > 0.2 && Covered(db, q)) outC++; }
    CHECK(dh == 0 && outC == 0, "a diamond zone is filled, nothing more than 0.2 m outside it (%zu boxes, %d bare, %d outside)", db.size(), dh, outC);
    // turned 0.6 rad, beside its edge (nose up to a metre from it), by the box or the diamond: a way to a place outside is found,
    // and none takes it further in than it stands
    for (int d = 0; d < 2; d++) for (double z0 : {4.0, 6.0}) for (double hd : {0.0, 0.6, -0.6}) {
        const std::vector<V2>& zz = d ? dia : sq; Pose st{{d ? 6.0 : 0.0, z0 + (d ? 6 : 0)}, hd, 0}; std::vector<Box> obs; KeepFor(KeepBoxes(zz, st.p, 60), st, 35, 0.45, obs);
        auto cornersIn = [&](const Pose& q) { Footprint f = Footprint::From(q, false); int n = 0; for (int i = 0; i < f.n; i++) if (InPoly(zz, f.pts[i])) n++; return n; };
        for (double gh : {hd, hd + PI}) {
            Planner p; p.ground = flat; std::vector<Line> out{Line{{st.p.x - 30, st.p.z - 25}, gh}}; p.Start(st, out, k, obs, rm, 2.0, 0); while (p.Busy()) p.Work(4000);
            Planner free; free.ground = flat; free.Start(st, out, k, {}, rm, 2.0, 0); while (free.Busy()) free.Work(4000);   // (some it finds no way to with no zone either)
            int worse = 0; for (auto& q : p.path) if (cornersIn(q.s) > cornersIn(st)) worse++;
            CHECK((p.found || !free.found) && worse == 0, "%s, %.1f rad, nose by its edge: a way out found (%s; with no zone %s), never further in (%d)", d ? "diamond" : "square", hd, p.found ? "yes" : "no", free.found ? "yes" : "no", worse);
        }
    }
    printf("%d failed\n", fails); return fails ? 1 : 0;
}
