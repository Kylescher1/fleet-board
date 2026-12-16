// Tests digger.h against a made-up excavator: an arm of three joints on a house that swings, each worked by one of a list of
// controls the core is not told about (shuffled, either way round), with lagging valves, a swing that has to speed up and slow
// down, stops at the ends of each joint, ground the bucket cuts into and a truck it must not hit.
//   digger-sim            every case;  digger-sim -v   saying what it does
#include "digger.h"
#include <cstring>
#include <random>
using namespace sl;
using namespace sl::dig;
static bool verbose = false;
static void LogIt(const char* s) { if (verbose) printf("   %s\n", s); }
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

struct Arm {   // the machine, in its own frame: x left, y up, z forward, from the swing's centre on the ground
    double lat = -0.17; V3 B0{0, 1.27, 1.04}, S0{0, 3.03, 3.94}, K0{0, 1.54, 3.89}, T0{0, -0.72, 0.19};   // T0: the teeth from the bucket pin
    double lo[NJ] = {-1e9, -72 * DEG, -38 * DEG, -110 * DEG}, hi[NJ] = {1e9, 40 * DEG, 85 * DEG, 40 * DEG};   // (the EX-55's: the stick reaches out 85 degrees)
    double rate[NJ] = {52 * DEG, 26 * DEG, 38 * DEG, 68 * DEG}, swingAcc = 60 * DEG, lag = 0.3;
};
static void Rot(double a, double& z, double& y) { double z2 = z * cos(a) - y * sin(a), y2 = z * sin(a) + y * cos(a); z = z2; y = y2; }
struct Truck2 { Truck k; double kg = 0; };
struct World {
    Arm A; double base = 0; V2 at{0, 0}; double th[NJ] = {}, v[NJ] = {}, valve[NJ] = {};
    int n = 9, ctl[NJ] = {}; double sgn[NJ] = {}; std::vector<std::string> names;   // which control works each joint, and which way
    double load = 0, cap = 300, spilt = 0; int hits = 0; std::string hitWhat; bool dumping = false;
    std::vector<Truck2> trucks; std::vector<V2> people;
    // where a point of the arm is, in the world
    V3 W(double x, double y, double z) const { double yaw = base + th[SWING]; V2 p = at + Dir(yaw) * z + Left(yaw) * x; return {p.x, y, p.z}; }
    void Pins(V3& B, V3& S, V3& K, V3& T) const {
        double sz = A.S0.z - A.B0.z, sy = A.S0.y - A.B0.y; Rot(th[BOOM], sz, sy);
        double kz = A.K0.z - A.S0.z, ky = A.K0.y - A.S0.y; Rot(th[BOOM] + th[STICK], kz, ky);
        double tz = A.T0.z, ty = A.T0.y; Rot(th[BOOM] + th[STICK] + th[BUCKET], tz, ty);
        double Sz = A.B0.z + sz, Sy = A.B0.y + sy, Kz = Sz + kz, Ky = Sy + ky;
        B = W(A.lat, A.B0.y, A.B0.z); S = W(A.lat, Sy, Sz); K = W(A.lat, Ky, Kz); T = W(A.lat, Ky + ty, Kz + tz);
    }
    DIn See() const {
        DIn in; in.c = at; in.cy = 0; in.yaw = base + th[SWING]; for (int j = 0; j < NJ; j++) in.ang[j] = th[j];
        V3 T; Pins(in.B, in.S, in.K, T); in.groundOk = true; in.groundY = 0; for (auto& t : trucks) in.trucks.push_back(t.k); in.people = people; return in;
    }
    bool Carrying() const { return th[BUCKET] < A.lo[BUCKET] + 0.45 * (A.hi[BUCKET] - A.lo[BUCKET]); }   // curled more than about half way
    void Step(const std::vector<double>& u) {
        V3 B, S, K, T; Pins(B, S, K, T); double depth0 = -T.y;
        double save[NJ]; memcpy(save, th, sizeof th);
        for (int j = 0; j < NJ; j++) {
            double in = Cl(u[ctl[j]], -1, 1) * sgn[j]; valve[j] += (in - valve[j]) * DT / A.lag;
            double want = valve[j] * A.rate[j];
            if (j == SWING) v[j] += Cl(want - v[j], -A.swingAcc * DT, A.swingAcc * DT); else v[j] = want;
            th[j] = Cl(th[j] + v[j] * DT, A.lo[j], A.hi[j]); if (th[j] == A.lo[j] || th[j] == A.hi[j]) v[j] = 0;
        }
        V3 B2, S2, K2, T2; Pins(B2, S2, K2, T2);
        // the ground: the teeth cut it up to 0.35 m deep; deeper, the arm stalls
        double depth = -T2.y, dr = Dist(Plan(T2), at) - Dist(Plan(T), at);
        if (depth > 0.35 && depth > depth0) { memcpy(th, save, sizeof th); for (int j = 1; j < NJ; j++) v[j] = 0; Pins(B2, S2, K2, T2); depth = -T2.y; }
        if (depth > 0.02 && dr < 0 && !Carrying()) load = std::min(cap, load + depth * -dr * 0.68 * 1600 * 1.6);
        else if (depth > 0.02 && Carrying()) load = std::min(cap, load + depth * fabs(dr) * 200);
        // the truck: the bucket must not come down on its rails or its cab
        for (auto& t : trucks) {
            double rail = t.k.y + t.k.railUp;
            for (V3 p : {K2, T2}) {
                if (Inside(t.k.rear, Plan(p), 0.1) && p.y < rail + 0.05) { hits++; hitWhat = "the body"; }
                if (Inside(t.k.front, Plan(p), 0.1) && p.y < 3.4) { hits++; hitWhat = "the cab"; }
            }
        }
        // emptied: near its open stop, what is in it falls from between the pin and the teeth
        if (th[BUCKET] > A.hi[BUCKET] - 0.15 * (A.hi[BUCKET] - A.lo[BUCKET]) && load > 0) {
            bool in = false; for (auto& t : trucks) { V2 bed = t.k.p + Dir(t.k.h) * t.k.mid; V3 m{0.5 * (K2.x + T2.x), 0.5 * (K2.y + T2.y), 0.5 * (K2.z + T2.z)}; V2 d = Plan(m) - bed; if (fabs(Dot(d, Left(t.k.h))) < t.k.railX - 0.2 && fabs(Dot(d, Dir(t.k.h))) < 1.8 && T2.y > t.k.y + t.k.railUp) { t.kg += load; in = true; } }
            if (!in) spilt += load; load = 0;
        }
    }
};
static Truck2 Hauler(V2 bed, double h, int id) {   // as the loader's sim lays a hauler out: the body's middle at `bed`
    Truck2 t; Truck& k = t.k; k.id = id; k.h = h; k.y = 0.5; k.p = bed - Dir(h) * k.mid; V2 d = Dir(h);
    k.rear = {k.p, h, 1.45, 2.6}; V2 hinge = k.p + d * 2.525; k.front = {hinge + d * 1.75, h, 1.45, 1.75}; k.ready = true; k.want = 4; return t;
}

struct Case { const char* what; bool named; unsigned seed; double digR, bedAz, bedR, truckH; bool person = false; double scale = 1; bool late = false; bool board = false; };
static void Run(const Case& c) {
    std::mt19937 rng(c.seed); World w; w.base = std::uniform_real_distribution<double>(-PI, PI)(rng); w.at = {std::uniform_real_distribution<double>(-50, 50)(rng), 20};
    std::vector<int> perm(w.n); for (int i = 0; i < w.n; i++) perm[i] = i; std::shuffle(perm.begin(), perm.end(), rng);
    const char* real[NJ] = {"swing", "boom", "stick", "curl"}; w.names.assign(w.n, "");
    for (int j = 0; j < NJ; j++) { w.ctl[j] = perm[j]; w.sgn[j] = j == BUCKET ? -1 : rng() & 1 ? 1 : -1;   /* (a bucket's control curls it at +1, as on every machine seen) */ w.names[perm[j]] = c.named ? real[j] : "lever_" + std::to_string(j); }
    for (int i = NJ; i < w.n; i++) w.names[perm[i]] = i == NJ ? "track_left" : i == NJ + 1 ? "track_right" : i == NJ + 2 ? "brake" : "thumb";
    if (c.scale != 1) { for (V3* q : {&w.A.B0, &w.A.S0, &w.A.K0, &w.A.T0}) { q->y *= c.scale; q->z *= c.scale; } w.A.lat *= c.scale; for (int j = 0; j < NJ; j++) w.A.rate[j] /= 1.8; w.A.swingAcc /= 2; w.cap *= 8; }
    w.th[BOOM] = 10 * DEG; w.th[STICK] = -20 * DEG; w.th[BUCKET] = -30 * DEG;
    // the controls the glue would offer: by name for each joint, and the rest that are not travel or brakes
    std::array<std::vector<int>, NJ> cand; std::vector<int> others;
    for (int i = 0; i < w.n; i++) { const std::string& s = w.names[i];
        if (s == "swing") cand[SWING].push_back(i); else if (s == "boom") cand[BOOM].push_back(i); else if (s == "stick") cand[STICK].push_back(i); else if (s == "curl") cand[BUCKET].push_back(i);
        else if (s.rfind("track", 0) != 0 && s != "brake") others.push_back(i); }
    Setup su; su.Start(w.n, cand, others);
    double t = 0; while (!su.Done() && !su.Failed() && t < 120) { w.Step(su.Tick(w.See())); t += DT; }
    if (verbose) for (auto& s : su.tried) printf("   %s\n", s.c_str());
    CHECK(su.Done(), "%s: setup did not finish: %s", c.what, su.Why().c_str());
    if (!su.Done()) return;
    Cal cal = su.Result(); bool right = true;
    for (int j = 0; j < NJ; j++) { right = right && cal.input[j] == w.ctl[j] && cal.sign[j] == w.sgn[j] && fabs(cal.rate[j] / w.A.rate[j] - 1) < 0.35;
        if (verbose) printf("   %s: control %d (is %d) sign %+.0f (is %+.0f) %.0f deg/s (is %.0f)\n", JointName(j), cal.input[j], w.ctl[j], cal.sign[j], w.sgn[j], cal.rate[j] / DEG, w.A.rate[j] / DEG); }
    CHECK(right, "%s: setup found the controls wrong", c.what);
    if (verbose) printf("   %s; took %.0f s\n", cal.note.c_str(), t);
    CHECK(t < 40, "%s: setup took %.0f s", c.what, t);
    // the job: dig ahead of it, the truck to one side
    double yaw0 = w.base + w.th[SWING];
    Case c2 = c;
    if (c.board) {   // where Fleet Board puts them (src/board_digger.cpp DiggerBand, DiggerLoadSpot): the dig place in the middle of the band
        double drag = Cl(0.3 * cal.reachMax, 0.8, 4.0), lo = cal.reachMin + 0.5 * drag + 0.1, hi = cal.reachMax - 0.3 - 0.5 * drag - 0.1;   // it digs in, and the body's
        c2.digR = 0.5 * (lo + hi); c2.bedR = std::max(cal.reachMin + 0.3, 0.5 * (cal.reachMin + cal.reachMax - 0.3)); c2.truckH = PI;   // middle beside it, front away
        if (verbose) printf("   board: dig %.1f m out (band %.1f to %.1f), the body's middle %.1f m to the side\n", c2.digR, lo, hi, c2.bedR);
    }
    Digger d; d.cal = cal; d.log = &LogIt; d.digP = w.at + Dir(yaw0) * c2.digR; d.digSet = true;
    w.trucks.push_back(Hauler(w.at + Dir(yaw0 + c2.bedAz) * c2.bedR, yaw0 + c2.truckH, 7));
    DIn in = w.See(); std::string why = d.Reachable(in, w.trucks[0].k); CHECK(why.empty(), "%s: %s", c.what, why.c_str());
    CHECK(d.Start(in), "%s: would not start: %s", c.what, d.why.c_str()); if (d.state == D_OFF) return;
    int done = 0; double tDone = -1, held = 0; t = 0;
    while (t < 400 && !done) {
        if (c.late) w.trucks[0].k.ready = t > 60;   // the truck comes later: it waits, full
        if (c.person) { w.people.clear(); if (t > 30 && t < 45) w.people.push_back(w.at + V2{3, 3}); }
        DIn i2 = w.See(); auto u = d.Tick(i2, w.n);
        if (getenv("DBG") && fmod(t, 1.0) < DT) { ArmPlane a(i2); V2 bed = w.trucks[0].k.p + Dir(w.trucks[0].k.h) * w.trucks[0].k.mid; double rt, yw = YawFor(i2.c, bed, a.Lat(i2.K), rt);
            printf("   %.0f %s r %.2f y %.2f rt %.2f e %.0f boom %.0f stick %.0f bucket %.0f w %.2f %.2f \n", t, d.Doing(), a.R(i2.K), i2.K.y, rt, Wrap(yw - i2.yaw) / DEG, w.th[BOOM] / DEG, w.th[STICK] / DEG, w.th[BUCKET] / DEG, d.Want(BOOM), d.Want(STICK)); } if (d.held) held += DT; w.Step(u); t += DT;
        if (d.TakeHonk()) { done = 1; tDone = t; }
        if (d.state == D_OFF) break;
    }
    double kg = w.trucks[0].kg;
    printf("%-34s setup ok; %d buckets in %.0f s, %.0f kg in the truck, %.0f kg spilt, %d hits%s%s\n", c.what, d.buckets, tDone, kg, w.spilt, w.hits, w.hits ? " on " : "", w.hitWhat.c_str());
    CHECK(done, "%s: the truck was not filled (state %s: %s)", c.what, d.Doing(), d.why.c_str());
    CHECK(w.hits == 0, "%s: the bucket hit %s", c.what, w.hitWhat.c_str());
    CHECK(kg > 0.5 * 4 * w.cap && (!c.late || tDone > 60), "%s: only %.0f kg went into the truck", c.what, kg);
    CHECK(w.spilt < 0.25 * kg + 1, "%s: %.0f kg spilt", c.what, w.spilt);
    if (c.person) CHECK(held > 10, "%s: did not wait for the person (%.1f s)", c.what, held);
}
static void Refuse() {   // a dig place out of reach, a truck out of reach, no setup: it says so and does nothing
    World w; Digger d; DIn in = w.See(); d.digP = {0, 20}; d.digSet = true;
    CHECK(!d.Start(in) && d.why.find("set up") != std::string::npos, "starts with no setup");
    d.cal.ok = true; d.cal.reachMin = 2.8; d.cal.reachMax = 5.2; d.cal.rate[SWING] = d.cal.rate[BOOM] = d.cal.rate[STICK] = d.cal.rate[BUCKET] = 1;
    CHECK(!d.Start(in) && d.why.find("within its reach") != std::string::npos, "starts with the dig place 20 m off: %s", d.why.c_str());
    Truck2 t = Hauler({0, 9}, 0, 1); CHECK(!d.Reachable(in, t.k).empty(), "a truck 9 m off counts as in reach");
}

int main(int argc, char** argv) {
    verbose = argc > 1 && !strcmp(argv[1], "-v");
    Refuse();
    Run({"named controls, truck to the left", true, 1, 3.8, 90 * DEG, 4.2, 0});
    Run({"unnamed controls, truck to the right", false, 2, 3.9, -90 * DEG, 4.3, PI});
    Run({"named, truck behind to the left", true, 3, 3.7, 150 * DEG, 4.4, 60 * DEG});
    Run({"unnamed, another shuffle", false, 4, 4.0, 100 * DEG, 4.0, 10 * DEG});
    Run({"a person walks into its reach", true, 5, 3.8, 90 * DEG, 4.2, 0, true});
    Run({"the truck comes a minute late", false, 6, 3.8, -90 * DEG, 4.2, PI, false, 1, true});
    Run({"a long reach machine, twice the size", false, 7, 8.6, 95 * DEG, 8.8, 180 * DEG, false, 2.2});
    Run({"as the board lays it out, truck left", true, 8, 0, 90 * DEG, 0, 0, false, 1, false, true});
    Run({"as the board lays it out, truck right", false, 9, 0, -90 * DEG, 0, 0, false, 1, false, true});
    Run({"as the board lays it out, long reach", false, 10, 0, 90 * DEG, 0, 0, false, 2.2, false, true});
    printf(fails ? "%d FAILED\n" : "all good\n", fails);
    return fails ? 1 : 0;
}
