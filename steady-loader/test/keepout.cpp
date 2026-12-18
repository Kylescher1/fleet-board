// Keep-out zones from the board's map (FleetBoardKeepOuts): as boxes along their outlines (KeepBoxes) the way search never
// takes the loader into one, and a big zone stays a few boxes near the loader.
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
    CHECK(far.empty() && nearB.size() > 0 && nearB.size() < 40, "a zone 300 m across: none from far off, %zu near its edge", nearB.size());
    // the way search, straight on through where the zone is: without it, it drives through it; with it, round it, every step clear
    Pose s{{0, 0}, 0, 0}; auto flat = [](V2, double& y) { y = 0; return true; }; Slip k; std::vector<Line> ls{Line{{0, 32}, 0}}; Room rm;
    auto through = [&](const Planner& p) { int n = 0; for (auto& st : p.path) { Footprint fp = Footprint::From(st.s, false); for (int i = 0; i < fp.n; i++) if (InPoly(zone, fp.pts[i])) { n++; break; } } return n; };
    Planner a; a.ground = flat; a.Start(s, ls, k, {}, rm, 2.0, 0); while (a.Busy()) a.Work(4000);
    CHECK(a.found && through(a) > 0, "without the zone the way goes through it (%d steps in it)", through(a));
    Planner b; b.ground = flat; b.Start(s, ls, k, kb, rm, 2.0, 0); while (b.Busy()) b.Work(4000);
    double side = 0; for (auto& st : b.path) side = std::max(side, std::fabs(st.s.p.x));
    CHECK(b.found, "with it a way is found (%zu steps, %.1f m to the side at most)", b.path.size(), side);
    CHECK(through(b) == 0, "no step of it puts the loader in the zone (%d did)", through(b));
    // one it stands in already: it may drive out (the boxes it stands on are let go of, as Obstacles does)
    Pose in{{0, 12.5}, PI / 2, 0}; Footprint fp = Footprint::From(in, false); int under = 0; for (auto& x : kb) if (!fp.ClearBox(BoxFast(x), 0)) under++;
    std::vector<Box> rest; for (auto& x : kb) if (fp.ClearBox(BoxFast(x), 0)) rest.push_back(x);
    Planner c; c.ground = flat; std::vector<Line> out{Line{{-25, 25}, PI / 2}}; c.Start(in, out, k, rest, rm, 2.0, 0); while (c.Busy()) c.Work(4000);
    CHECK(under > 0 && c.found, "standing in a zone (on %d of its boxes): a way out found", under);
    printf("%d failed\n", fails); return fails ? 1 : 0;
}
