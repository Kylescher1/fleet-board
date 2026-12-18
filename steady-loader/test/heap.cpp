// Backing never takes the loader up onto a heap of dirt (live 18 Dec): HeapBehindFn, and the way search's reverse moves.
#include "core.h"
#include <cstdio>
using namespace sl;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("  FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } else { printf("  ok   "); printf(__VA_ARGS__); printf("\n"); } } while (0)
int main() {
    // facing +z (h = 0) at the origin: behind it is -z
    Pose s{{0, 0}, 0, 0};
    auto flat = [](V2, double& y) { y = 0; return true; };
    auto ramp = [](V2 p, double& y) { y = 0.12 * p.z; return true; };      // it stands on a 12% ramp, nose up: behind it goes down
    auto rampUp = [](V2 p, double& y) { y = -0.12 * p.z; return true; };   // nose down: behind it goes up, evenly
    V2 heapAt{0, -8.0}; auto heap = [&](V2 p, double& y) { double d = Dist(p, heapAt); y = std::max(0.0, 1.2 - 0.6 * d); return true; };   // a heap 1.2 m high, 2 m round
    CHECK(!HeapBehindFn(flat, s), "flat ground: no heap");
    CHECK(!HeapBehindFn(ramp, s) && !HeapBehindFn(rampUp, s), "on a ramp, either way: no heap");
    CHECK(!HeapBehindFn(heap, s), "a heap 8 m behind the middle: not yet under its tail");
    Pose near{{0, -2.5}, 0, 0}; CHECK(HeapBehindFn(heap, near), "backed 2.5 m toward it: the heap is under its tail");
    Pose ahead{{0, -10}, 0, 0}; CHECK(!HeapBehindFn(heap, ahead), "the heap in front of it: no heap behind");
    // the way search: to a line straight behind it, facing the way it faces (it backs all the way there), a heap on the way.
    // Every reverse move of the way it finds keeps its tail off the heap
    Planner pl; pl.ground = heap; Slip k; std::vector<Line> ls{Line{{0, -22}, 0}}; Room rm;
    pl.Start(s, ls, k, {}, rm, 2.0, 0); while (pl.Busy()) pl.Work(2000);
    int revOnHeap = 0, rev = 0; for (auto& st : pl.path) if (st.dir < 0) { rev++; if (HeapBehindFn(heap, st.s)) revOnHeap++; }
    CHECK(pl.found, "a way found (%zu steps, %d of them backing)", pl.path.size(), rev);
    CHECK(revOnHeap == 0, "none of its backing steps puts its tail on the heap (%d did)", revOnHeap);
    printf("%d failed\n", fails); return fails ? 1 : 0;
}
