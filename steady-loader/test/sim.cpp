// Tests core.h against a made-up loader whose physics differ from what the core assumes.
#include "core.h"
#include "ready.h"
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
static inline double NowMs() { static LARGE_INTEGER f = [] { LARGE_INTEGER q; QueryPerformanceFrequency(&q); return q; }(); LARGE_INTEGER q; QueryPerformanceCounter(&q); return 1e3 * q.QuadPart / f.QuadPart; }
#else
#include <chrono>
static inline double NowMs() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
#endif
#include <random>
static double tickMax = 0; static long long tickN = 0, tickOver = 0;
#include <cstring>
using namespace sl;
// VOLVO=1: a mod's wheel loader, the Volvo L350H with its smooth bucket: its file's numbers, and how it moved in the game (24 Dec): twice the bucket,
// steered by rate. (its body's outline as in its file: nose 3.2, tail 5.05 behind the hinge)
static double KG = 1; static LoaderParts Volvo() { LoaderParts q; q.axleF = 2.15; q.axleR = -2.15; q.steer = 41 * DEG; q.wheel = 1.045; q.armY = 2.73; q.armZ = 0.91; q.pinY = 0.62; q.pinZ = 4.04; q.armMin = -4 * DEG; q.armMax = 78 * DEG; q.curlMin = -52 * DEG; q.curlMax = 40 * DEG; q.lipY = 0.032 - 0.62; q.lipZ = 2.415; q.half = 1.945; return q; }
static const bool isVolvo = [] { if (!getenv("VOLVO")) return false; std::string why; Machine m; if (!MakeMachine(Volvo(), m, why)) { printf("not a loader: %s\n", why.c_str()); exit(1); } M = m; KG = 2; return true; }();
static std::mt19937 rng; static double U(double a, double b) { return std::uniform_real_distribution<double>(a, b)(rng); }
static bool verbose; static int movedWhileDumping = 0; static void LogIt(const char* s) { if (strstr(s, "the truck moved while dumping")) movedWhileDumping++; if (verbose) printf("   %s\n", s); }
// the way search's wall-clock cap per tick: none (0) here, so a run comes out the same on a slow CI runner as on a fast PC.
// PLANMS=<ms> puts the game's cap back (1.5); a small one stands in for a slow CPU
// OLD=1: the cycle's timing as it was before (travel speed, backing out, the boom, a bucket three quarters full for a waiting truck); OLD=<letters>: only those (f fast, b backing, r another bite's back-out, w waiting truck, a boom)
static void Knobs(Cfg& c) { if (auto v = getenv("FAST")) c.fast = atof(v); if (auto v = getenv("BACKFAST")) c.backFast = atof(v); if (auto v = getenv("AGAIN")) c.again = atof(v); if (auto v = getenv("ARMEARLY")) c.armEarly = atof(v);
    const char* e = getenv("OLD"); if (!e) return; const bool all = !strcmp(e, "1"); if (all || strchr(e, 'f')) c.fast = 1; if (all || strchr(e, 'b')) c.backFast = 1.8; if (all || strchr(e, 'r')) c.again = c.backOut; if (all || strchr(e, 'w')) c.fullWaiting = 1; if (all || strchr(e, 'a')) c.armEarly = 0; }
static double PlanMs() { return getenv("PLANMS") ? atof(getenv("PLANMS")) : 0; }
struct World {
    HingeLever hand; double pushG = 0, tyre = 0, aimG = 0, turn = 0, turnSeen = 0, lever0 = 0, hingeQ = getenv("HINGEQ") ? atof(getenv("HINGEQ")) : 1, swMax = 0, swMin = 0; int swDir = 0, swings = 0;   // the Volvo's hinge
    Pose p; double v = 0, gcmd = 0, lift = -32 * DEG, tilt = 41 * DEG, kg = 0, nose = 0, slope = 0, kf, kr, lag, face[3], dv = 0; double hitT = 0, minGap = 99; Truck k; double dig_h; V2 dig_p; int removed = 0; bool person = false; V2 man; bool manHeld = false; double manMin = 99; char part[160] = "";
    // SETTLE=<sin of the truck's nose-up lean>: the truck is judged as game.cpp judges one (ready.h). Each lump of a tonne that
    // lands in its body sinks it a few centimetres (it has not "stood still" for a second after) and tips it 0.6 deg on its springs
    double bed = 0, bedLen = 1e9, cutMax = 0, cutSum = 0, cutLen = 0;   // BED: kg a metre at a skim of the surface; the deepest cut, the mean one
    Stance st; double lump = 0; double rich[3] = {1, 1, 1};   // how much of what the bucket scoops is material, per lane (THIN)
    // HEAP: on a truck that has two buckets already the last 900 kg stay in while the lip is over the heap (past 0.6 m short of the middle), and
    // a shake there throws of it over the far rail (live, 24 Dec); lipMin: the nearest to its own side that dirt left the lip
    bool heap = false; double stuck = 0, flung = 0, lipMin = 9, lastAlong = 0, had = 0;
    double Past() const { V2 l = Left(k.h), o = Org(); double from = Dot(o - k.p, l), at = Dot(o + Dir(p.h) * LipZ(lift, tilt) - k.p, l); return from > 0 ? -at : at; }
    double Y(V2 q) const { return slope * Dot(q - dig_p, Dir(dig_h)); }
    V2 Org() const { return p.p - Dir(p.h) * AXLE_Z; }
    V2 RearO() const { V2 h = p.p - Dir(p.h) * HALF; return h - Dir(p.h - p.g) * M.REAR_O; }
    // MODBED="rail over ground, rail half width, front, back, nose, tail, half width": a truck that a mod brings, in its own measures
    const double* Mod() const { static double v[7]; static int n = [] { const char* e = getenv("MODBED"); return e ? sscanf(e, "%lf,%lf,%lf,%lf,%lf,%lf,%lf", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6) : 0; }(); return n == 7 ? v : nullptr; }
    void Boxes() { V2 d = Dir(k.h); if (auto m = Mod()) { double cut = m[2] + 0.1, fl = 0.5 * (m[4] - cut), rl = 0.5 * (cut - m[5]); k.front = {k.p + d * (cut + fl), k.h, m[6], fl}; k.rear = {k.p + d * (m[5] + rl), k.h, m[6], rl}; k.railUp = m[0] - 1.1013; k.railX = m[1]; k.Body(m[2], m[3], m[5] + 0.1); return; } k.rear = {k.p + d * 0.0, k.h, 1.45, 2.6}; V2 hinge = k.p + d * 2.525; k.front = {hinge + d * 1.75, k.h, 1.45, 1.75}; }
    In See() {
        In i; i.org = Org(); i.h = p.h; i.pitch = atan(slope) * cos(p.h - dig_h) + nose; i.y = Y(p.p) - GROUND_Y * cos(i.pitch) - AXLE_Z * sin(i.pitch); i.rearP = RearO(); i.rearY = Y(i.rearP) - GROUND_Y;
        i.g = p.g; i.v = v; i.lift = lift; i.tilt = tilt; i.kg = kg; i.trucks = {k}; if (person) i.people = {man}; return i;
    }
    void Step(const Out& o) {
        double want = -o.steer * STEER_MAX; double g0 = p.g;
        if (isVolvo) {
            // its hinge, fitted to 35 s of it recorded in the game with its lever (24 Dec; to 3 deg over 2 s): the lever's push builds with a lag, and
            // the tyres spring back against it and roll out of that slowly. OLDSTEER: the lever as it was, by the angle alone: 44 swings a minute there, 45 in the game
            // HINGE=1: another that fits nearly as well: the lever moves the angle that a soft spring then draws the hinge to
            static const bool old = getenv("OLDSTEER"), other = getenv("HINGE"); const double lever = lever0, e = -o.steer * STEER_MAX - p.g;
            lever0 = old ? (fabs(e) < 0.4 * DEG ? 0 : Cl(e / (STEER_RATE * 0.3), -1, 1)) : hand.At(o.steer, p.g, turnSeen);
            double a; if (other) { aimG = Cl(aimG + lever * 20 * DEG * DT, -STEER_MAX, STEER_MAX); a = Cl(17.6 * (aimG - p.g) - 1.4 * turn, -188 * DEG, 188 * DEG) - 28 * (p.g - tyre); tyre += (p.g - tyre) * DT / 0.33; }
            else { pushG += (Cl(lever * 51.5 * DEG - turn, -557 * DEG, 557 * DEG) - pushG) * DT / 0.155; a = pushG * hingeQ - 3.8 * (p.g - tyre); tyre += (p.g - tyre) * DT / 2.0; }
            turn += a * DT; p.g += turn * DT; if (fabs(p.g) > STEER_MAX) { p.g = Cl(p.g, -STEER_MAX, STEER_MAX); turn = 0; } turnSeen += ((p.g - g0) / DT - turnSeen) * 0.5;
            if (p.g > swMax) swMax = p.g; if (p.g < swMin) swMin = p.g;   // swings: turned back by 4 deg or more
            if (swDir >= 0 && p.g < swMax - 4 * DEG) { swings++; swDir = -1; swMin = p.g; } else if (swDir <= 0 && p.g > swMin + 4 * DEG) { swings++; swDir = 1; swMax = p.g; }
        } else { gcmd += Cl(want - gcmd, -STEER_RATE * DT, STEER_RATE * DT); p.g += (gcmd - p.g) * DT / lag; }
        double dg = p.g - g0;
        lift = Cl(lift + o.lift * LIFT_RATE * DT, LIFT_MIN, LIFT_MAX); tilt = Cl(tilt + o.tilt * TILT_RATE * DT, TILT_MIN, TILT_MAX);
        dv += (Cl(o.drive, -1, 1) - dv) * DT / 0.25; double a = 4.0 * dv - 0.6 * v; 
        // the pile
        V2 lip = Org() + Dir(p.h) * LipZ(lift, tilt); double al = Dot(p.p - dig_p, Dir(dig_h)), sd = Dot(p.p - dig_p, Left(dig_h)); int ln = sd > 0.45 ? 1 : sd < -0.45 ? 2 : 0;
        In now = See(); double lipY = now.y + LipY(lift, tilt) * cos(now.pitch) + LipZ(lift, tilt) * sin(now.pitch) - Y(lip);
        double pen = cos(p.h - dig_h) > 0.8 ? al - face[ln] : -1; double res = 0;
        nose = 0;
        if (bed > 0) {
            // BED: a bed of ore on the floor (live, 16 Dec): the surface is the plane, the material goes on under it. Skimming the top
            // (the edge a few cm over it) brings ~0.6 t a metre of loose ore; every cm the edge cuts under it 50 kg a metre more. What is
            // in the bucket holds it back, more so the deeper it cuts; cut too deep, the front comes up on it. What spills off the
            // heap: a bucket near its heap takes in less and less
            if (pen > 0 && pen < bedLen && lipY < 0.25) {
                double cut = Cl(-lipY, 0, 0.6), skim = Cl((0.25 - lipY) / 0.22, 0, 1), full = kg / (5200.0 * KG);
                res = (0.35 + 9.0 * cut + 1.3 * full * full + 4.0 * cut * full) * (tilt > 25 * DEG ? 1.3 : 1) * skim;
                double perM = (bed * skim + 5000 * cut) * Cl(1.15 - 0.85 * full * full, 0, 1) * cos(std::max(0.0, tilt));
                double take = std::max(0.0, v) * DT * perM + std::max(0.0, o.tilt) * 900 * DT * skim * Cl(1.2 - full, 0, 1);
                if (kg < 5900) kg += take;
                cutMax = std::max(cutMax, cut); if (v > 0.05 && cut > 0.01) { cutSum += cut * v * DT; cutLen += v * DT; }
                if (getenv("BEDDBG") && fmod(al, 0.5) < v * DT) printf("      al %.1f cut %.2f v %.2f kg %.0f tilt %.1f lift %.1f o.tilt %.2f o.lift %.2f\n", al, cut, v, kg, tilt / DEG, lift / DEG, o.tilt, o.lift);
                if (cut > 0.22) nose = Cl((cut - 0.22) * 0.6, 0, 0.15);
            }
        } else
        if (pen > 0 && lipY < 1.2 + pen) { res = (0.8 + 2.4 * pen * pen) * (kg > 4800 * KG ? 1.4 : 1) * (tilt > 25 * DEG ? 1.3 : 1) * std::max(0.15, rich[ln]); double take = std::max(0.0, v) * 2300 * KG * DT * Cl(1.2 - lipY, 0.2, 1.2) * cos(std::max(0.0, tilt)) + std::max(0.0, o.tilt) * 500 * KG * DT * Cl(pen, 0, 1.5); if (kg < 5600 * KG) kg += take * rich[ln]; if (lipY < 0) nose = Cl(-lipY * 0.4, 0, 0.15); }
        if (lipY < -0.03 && bed <= 0) nose = std::max(nose, Cl(-lipY * 0.4, 0, 0.15));
        if (v > 0) a -= res; else if (res > 4.0 * dv && fabs(v) < 0.02) a = std::min(a, 0.0);
        double brk = o.brake * 3.5 * DT; v += a * DT; v = fabs(v) < brk ? 0 : v - (v > 0 ? brk : -brk);
        if (o.drive == 0 && o.brake == 0) v *= 0.995;
        double ds = v * DT, q = ds > 0 ? kf : kr, h0 = p.h; p.h += (q * ds * sin(p.g) + HALF * dg * 0.95) / (HALF * (1 + cos(p.g))); p.p = p.p + Dir(0.5 * (h0 + p.h)) * ds;
        if (tilt > 0) had = k.kg;
        if (heap && had > 8000 && kg > 0 && kg < 900 && tilt < -10 * DEG && Past() > -0.6) { stuck += DT; if (o.tilt > 0.5) { double f = std::min(kg, 500 * DT); kg -= f; flung += f; } }
        else if (tilt < -10 * DEG && kg > 0) { if (heap) { lipMin = std::min(lipMin, Past()); V2 q = Org() + Dir(p.h) * LipZ(lift, tilt); if (kg > 2000) lastAlong = Dot(q - k.p, Dir(k.h)); } double out = std::min(kg, 4500 * KG * DT * Cl((-10 * DEG - tilt) / (30 * DEG), 0, 1) + 1); if (lipY > 1.0) { double x = Dot(lip - k.p, Left(k.h)), z = Dot(lip - k.p, Dir(k.h)); double lo = BED_PIVOT_Z + BED_BACK, hi = BED_PIVOT_Z + BED_FRONT; double rx = 1.3; if (auto m = Mod()) lo = std::max(m[2] - 3.8, m[5] + 0.1), lo = std::min(lo, m[3]), hi = m[2], rx = m[1]; double cov = 0; for (int j = -10; j <= 10; j++) { double zz = z + j * 0.15; if (zz > lo && zz < hi && fabs(x) < rx) cov += 1 / 21.0; } k.kg += out * cov; if (getenv("SPILL") && cov < 0.9) printf("   spill x %.2f z %.2f cov %.2f tilt %.0f\n", x, z, cov, tilt / DEG); } else if (getenv("SPILL")) printf("   low %.2f tilt %.0f lift %.0f\n", lipY, tilt / DEG, lift / DEG); kg -= out; }
        // touching the truck
        bool high = lipY > (Mod() ? Mod()[0] - 0.3 : 1.9); for (const Box* b : {&k.front, &k.rear}) { V2 f = Dir(p.h), l = Left(p.h), o2 = Org(); V2 r = RearO(); for (double x : {-M.WIDE, 0.0, M.WIDE}) { bool h = Inside(*b, o2 + f * M.FRONT + l * x, 0) || Inside(*b, r - Dir(p.h - p.g) * M.TAIL + Left(p.h - p.g) * x, 0) || (!high && Inside(*b, lip + l * x, 0)); if (h) { if (hitT == 0) { snprintf(part, sizeof part, "%s%s%s x%.1f lipY %.2f lift %.0f tilt %.0f kg %.0f g %.0f v %.1f", Inside(*b, o2 + f * M.FRONT + l * x, 0) ? "front" : "", Inside(*b, r - Dir(p.h - p.g) * M.TAIL + Left(p.h - p.g) * x, 0) ? "rear" : "", !high && Inside(*b, lip + l * x, 0) ? "lip" : "", x, lipY, lift / DEG, tilt / DEG, kg, p.g / DEG, v); } hitT += DT; } } }
        if (person) { V2 f = Dir(p.h), r = Dir(p.h - p.g); Box A{Org() + f * 1.3, p.h, 1.5, 2.8}, B{RearO() - r * 0.9, p.h - p.g, 1.4, 2.0}; double d = 0; while (d < 9 && !Inside(A, man, d) && !Inside(B, man, d)) d += 0.1; if (fabs(v) > 0.2) { if (d < 0.35 && manMin >= 0.35 && getenv("MAN")) printf("   *** PERSON %.1f m, v %.2f g %.0f, beside front %d, held %d\n", d, v, p.g / DEG, (int)Inside(A, man, d), (int)manHeld); manMin = std::min(manMin, d); } }
    }
};
// MAKEWAY=1: the loader, full and waiting, stands where a truck has to come in to the load place (live, 15 Dec: the truck waited
// to back in past it, it waited for the truck, and nothing moved). 1: the way in known: it moves to a place beside the pile clear of
// it, and loads the truck when it is there. 2: no way known, but a truck has stood waiting for it for 10 s: it moves clear all the
// same, and says so once. 0: neither known: it stays where it is (as before)
static std::vector<std::string> wayLog; static void LogWay(const char* s) { wayLog.push_back(s); if (verbose) printf("   %s\n", s); }
static int MakeWayCase() {
    int bad = 0; verbose = getenv("VERBOSE") != nullptr;
    for (int which = 0; which < 3; which++) {
        rng.seed(77); wayLog.clear();
        World w; w.dig_h = 0; w.dig_p = {0, 0}; w.slope = 0; w.kf = 0.9; w.kr = 1.0; w.lag = 0.1; for (auto& f : w.face) f = 0.3;
        w.p = {w.dig_p, w.dig_h, 0}; Core k; k.log = LogWay; k.planMs = PlanMs(); Knobs(k.cfg); k.dig = Core::Mark(w.See());
        w.p.p = w.dig_p - Dir(w.dig_h) * 7; w.kg = 5200;   // backed out, full
        w.k.id = 1; w.k.ready = false; w.k.p = {16, -9}; w.k.h = PI / 2; w.k.y = 1.1; w.Boxes();   // the truck, not there yet
        std::vector<V2> way; for (double x = 30; x >= -3; x -= 1.5) way.push_back({x, -9});   // its way in: backing in from the east, its body on the mark
        if (!k.Start(w.See())) { printf("makeway %d: did not start\n", which); bad++; continue; }
        const V2 from = w.p.p; double t = 0, waited = 0, clearT = -1; int clears = 0; St was = k.state; double readyAt = -1; In wq; wq.way = way;
        while (t < 240 && k.state != OFF && k.st.dumps < 1) {
            In in = w.See(); if (which == 1) in.way = way;
            // the truck: it waits (at 24, -9) while the loader stands on its way, and is in, ready, 10 s after the loader is off it (not
            // before 60 s: before that it is on its way). The truck that waits says so (case 2): where it stands is all that is known
            const bool off = WayGap(Pose{w.p.p, w.p.h, w.p.g}, wq) > 0.5 && fabs(w.v) < 0.1; clearT = off ? (clearT < 0 ? t : clearT) : -1;
            if (which == 2 && t > 20 && !(clearT >= 0 && t - clearT > 2) && readyAt < 0) { waited += DT; in.waiter = "hauler_9"; in.waited = waited; in.waiterWay = {{24, -9}, {25.5, -9}}; } else waited = 0;
            if (k.state == CLEAR && was != CLEAR) clears++; was = k.state;
            if (readyAt < 0 && t > 60 && clearT >= 0 && t - clearT > 10) { readyAt = t; w.k.p = {2, -9}; w.Boxes(); w.k.ready = true; }
            Out o = k.Tick(in); w.Step(o); t += DT;
            if (t > 59.9 && t < 59.9 + DT) {
                double moved = Dist(w.p.p, from), gap = WayGap(Pose{w.p.p, w.p.h, w.p.g}, [&] { In q; q.way = way; return q; }());
                int said = 0; for (auto& l : wayLog) if (l.find("has stood") != std::string::npos) said++;
                printf("makeway %d (%s): after 60 s %s, moved %.1f m, %.1f m clear of the way in, made way %d time(s), said it waited for a truck %d time(s)\n", which,
                       which == 0 ? "nothing known: stays" : which == 1 ? "the way in known" : "a truck waits 10 s for it", Name(k.state), moved, gap, clears, said);
                if (which == 0 && (moved > 0.5 || clears)) { printf("   FAILED: it moved with nothing to make way for\n"); bad++; }
                if (which == 1 && (gap < 1.0 || clears != 1 || k.state != WAIT || said)) { printf("   FAILED: not clear of the way in, waiting\n"); bad++; }
                if (which == 2 && (moved < 5 || said != 1)) { printf("   FAILED: did not move clear for the truck that waits, or did not say so once\n"); bad++; }
            }
        }
        if (which > 0) { printf("makeway %d: truck ready at %.0f s, loaded a bucket into it: %s (%.0f s), touched it %.2f s\n", which, readyAt, k.st.dumps ? "yes" : "no", t, w.hitT); if (!k.st.dumps || w.hitT > 0) { printf("   FAILED\n"); bad++; } }
    }
    printf("makeway: %s\n", bad ? "FAILED" : "ok"); return bad ? 1 : 0;
}
// THIN=1: the pile at the dig place is gone, only a skin of dirt left (live, Dec: a 307 kg bucket of a 5200 kg one taken as a dig, and
// it waited for a truck with it for minutes; it is to go to the truck full). 0: nothing in any lane: it tries the other lanes, then stops and says to move the dig
// place, never waiting for a truck with next to nothing in the bucket (a skin: what it scrapes up from lane after lane may make one
// bucket, then it stops). 1: only the middle lane is bare: one light bucket, then it digs beside it and loads the truck as ever.
// 2: hard bare ground, the bucket gets nowhere: the same, by way of "gets nowhere". 3: a good pile: one bite a bucket, as ever.
// 4: a thin pile, a third of a bucket a bite: it digs on (bite after bite, what is in stays in) until the bucket is full
// 5, 6: a pile that leaves the bucket some four fifths full after a bite. 5: no truck there until it stands full and waits: it
// takes a second bite (there is time for it). 6: a truck stands ready and waits: four fifths go to it, a bite less a bucket
static std::vector<std::string> thinLog; static void LogThin(const char* s) { thinLog.push_back(s); if (verbose) printf("   %s\n", s); }
static int ThinCase() {
    const double THIN56 = getenv("THIN56") ? atof(getenv("THIN56")) : 0.78; int more5 = 0;
    int bad = 0; verbose = getenv("VERBOSE") != nullptr;
    for (int which = 0; which < 7; which++) {
        rng.seed(91); thinLog.clear();
        World w; w.dig_h = 0; w.dig_p = {0, 0}; w.slope = 0; w.kf = 0.9; w.kr = 1.0; w.lag = 0.1; for (auto& f : w.face) f = 0.3;
        if (which == 1) w.rich[0] = 0.04; else for (auto& q : w.rich) q = which == 0 ? 0.04 : which == 2 ? 0.01 : which == 3 ? 1 : which >= 5 ? THIN56 : 0.35;
        w.p = {w.dig_p, w.dig_h, 0}; Core k; k.log = LogThin; k.planMs = PlanMs(); Knobs(k.cfg); k.dig = Core::Mark(w.See());
        w.p.p = w.dig_p - Dir(w.dig_h) * 7;
        auto Park = [&] { w.k.id++; w.k.kg = 0; w.k.ready = true; w.k.p = {12, -6}; w.k.h = 0; w.k.y = 1.1; w.Boxes(); };
        w.k.id = 0; Park();
        if (!k.Start(w.See())) { printf("thin %d: did not start\n", which); bad++; continue; }
        double t = 0, leave = -1, lightWait = 0; bool lanes[3] = {false, false, false}; int dn = 0;
        while (t < 900 && k.state != OFF && k.st.dumps < 4) {
            if (k.state == PUSH) lanes[k.lane] = true;
            if (which == 5) w.k.ready = k.state == WAIT || k.state == TO_TRUCK || k.state == DUMP || k.state == LEAVE;
            if (k.state == WAIT && w.kg < 0.5 * k.cfg.bucketKg) lightWait += DT;
            Out o = k.Tick(w.See()); w.Step(o); t += DT;
            if (o.honk) leave = t + 4; if (leave > 0 && t > leave) { leave = -1; Park(); }
            if (k.st.digs > dn) { dn = k.st.digs; w.face[k.lane] += 0.25; }
        }
        int light = 0, more = 0; for (auto& l : thinLog) { if (l.find("light bite") != std::string::npos && l.find(" kg") != std::string::npos) light++; if (l.find("not full yet") != std::string::npos) more++; }
        int tried = lanes[0] + lanes[1] + lanes[2];
        printf("thin %d (%s): %.0f s, %s%s%s, %d digs, %d dumps, %d light buckets logged, %d lanes tried, waited for a truck with a light bucket %.1f s, touched the truck %.2f s\n", which,
               which == 0 ? "a skin of dirt everywhere" : which == 1 ? "the middle lane bare" : which == 2 ? "bare hard ground everywhere" : which == 3 ? "a good pile" : which == 4 ? "a thin pile, a third of a bucket a bite" : which == 5 ? "a bite makes four fifths of a bucket, no truck waits" : "a bite makes four fifths of a bucket, a truck waits", t, Name(k.state), k.state == OFF ? ": " : "", k.why.c_str(), k.st.digs, k.st.dumps, light, tried, lightWait, w.hitT);
        printf("   extra bites %d, kg a dig min %.0f mean %.0f\n", more, k.st.digs ? k.st.kgMin : 0, k.st.digs ? k.st.kgSum / k.st.digs : 0);
        if (lightWait > 0 || w.hitT > 0) { printf("   FAILED: waited for a truck with next to nothing, or touched it\n"); bad++; }
        if (which < 3 && which != 1 && (k.state != OFF || k.why.find("move the dig place") == std::string::npos || tried < 2 || k.st.dumps > 1 || t > 600)) { printf("   FAILED: did not try other lanes and then ask for another dig place\n"); bad++; }
        if (which == 1 && (k.st.dumps < 4 || light < 1 || tried < 2)) { printf("   FAILED: did not get over the bare lane and load the truck\n"); bad++; }
        // where it says the pile's face is (the foot of each dig): at the face (0.3 m on, +0.25 a dig), never metres short of it
        double footMin = 1e9; for (auto& l : thinLog) { size_t q = l.find("foot at "); if (q != std::string::npos) footMin = std::min(footMin, atof(l.c_str() + q + 8)); }
        if (footMin < 1e8) printf("   nearest foot of a dig %+.1f m (the face at +0.3 m or further)\n", footMin);
        if (footMin < -1.5) { printf("   FAILED: took the face for metres short of where it is\n"); bad++; }
        if (which == 3 && (k.st.dumps < 4 || more || light)) { printf("   FAILED: a full bucket did not go straight to the truck\n"); bad++; }
        if (which == 5 && (k.st.dumps < 4 || k.st.kgMin < Core::FULL * k.cfg.bucketKg)) { printf("   FAILED: with no truck waiting it did not dig on until the bucket was full\n"); bad++; }
        // (the owner wants full loads: fullWaiting is FULL by default, so a waiting truck changes nothing; the shortcut is checked only when set lower)
        if (which == 6 && k.cfg.fullWaiting < Core::FULL && (k.st.dumps < 4 || k.st.kgMin < 0.74 * k.cfg.bucketKg || k.st.kgMin >= Core::FULL * k.cfg.bucketKg || more >= more5)) { printf("   FAILED: with a truck waiting it did not take the bucket four fifths full to it (or took a lighter one)\n"); bad++; }
        if (which == 6 && k.cfg.fullWaiting >= Core::FULL && (k.st.dumps < 4 || k.st.kgMin < Core::FULL * k.cfg.bucketKg)) { printf("   FAILED: with a truck waiting it took a bucket short of full\n"); bad++; }
        if (which == 5) more5 = more;
        if (which == 4 && (k.st.dumps < 4 || !more || k.st.kgMin < 0.8 * k.cfg.bucketKg)) { printf("   FAILED: did not dig on until the bucket was full\n"); bad++; }
    }
    printf("thin: %s\n", bad ? "FAILED" : "ok"); return bad ? 1 : 0;
}
// BED=1: a bed of ore on a bench's floor, not a pile (live, 16 Dec: large_loader_3, a 5200 kg bucket, three a truck; 1.3 to 1.5 t a bite,
// two or three bites a bucket, about four minutes a truck). Four trucks of three buckets each, several machines; it says the bite and the
// time a truck. BED=<kg a metre> sets how much the skim of the surface brings (600). Fails on a touch, a stall-out, a rut
static int BedCase() {
    const double bedDist = getenv("BEDDIST") ? atof(getenv("BEDDIST")) : 14;   // BEDDIST=<m>: how far from the dig the trucks stand
    double thinkT = 0; int noWays = 0;
    int bad = 0; verbose = getenv("VERBOSE") != nullptr; const double perM = atof(getenv("BED")) > 1 ? atof(getenv("BED")) : 600;
    double inSt[12] = {0}; double ktot = 0, ttot = 0; double tSum = 0, kgBite = 0, rutMax = 0, cutMean = 0; int trucks = 0, bites = 0, buckets = 0, noseUp = 0, runs = 0;
    for (int r = 0; r < 6; r++) {
        rng.seed(500 + r); thinLog.clear();
        World w; w.bed = perM; if (getenv("BEDLEN")) w.bedLen = atof(getenv("BEDLEN"));   // BEDLEN=<m>: the ore ends so far past its face
        w.dig_h = U(-PI, PI); w.dig_p = {U(-30, 30), U(-30, 30)}; w.slope = U(-0.03, 0.03); w.kf = U(0.75, 1.0); w.kr = U(0.9, 1.1); w.lag = U(0.05, 0.2); for (auto& f : w.face) f = U(0.0, 0.6);
        w.p = {w.dig_p, w.dig_h, 0}; Core k; k.log = LogThin; k.planMs = PlanMs(); Knobs(k.cfg); k.dig = Core::Mark(w.See()); k.cfg.buckets = 3;
        w.p.p = w.dig_p - Dir(w.dig_h) * 7;
        auto Park = [&] { w.k.id++; w.k.kg = 0; w.k.ready = true; w.k.want = 3; w.k.p = w.dig_p + Dir(w.dig_h + PI * 0.72) * bedDist; w.k.h = w.dig_h + PI * 0.5; w.k.y = w.Y(w.k.p) + 1.1; w.Boxes(); };
        w.k.id = 0; Park();
        if (!k.Start(w.See())) { printf("bed %d: did not start\n", r); bad++; continue; }
        double t = 0, leave = -1, kgAt = 0, firstT = -1, dumped = 0, dumpedFirst = 0; int truckN = 0, dn = 0; St was = k.state;
        while (t < 1500 && k.state != OFF && truckN < 4) {
            Out o = k.Tick(w.See()); w.Step(o); t += DT; if (firstT >= 0) inSt[k.state] += DT;
            if (k.state == PUSH && was != PUSH) kgAt = w.kg;
            if (was == PUSH && k.state != PUSH) { bites++; kgBite += w.kg - kgAt; }
            was = k.state;
            if (o.honk) leave = t + 4; if (leave > 0 && t > leave) { leave = -1; dumped += w.k.kg; if (firstT < 0) { firstT = t; dumpedFirst = dumped; } truckN++; Park(); }
            if (k.st.digs > dn) { dn = k.st.digs; w.face[k.lane] += 0.25; }
        }
        // the first truck is waiting there from the start: from its leaving on, the time a truck
        int per = truckN - 1; double tt = per > 0 ? (t - firstT) / per : 0;
        printf("bed %d: %s, %d trucks, %.0f s a truck, %d digs (%d dumps) mean %.0f kg a bucket, deepest cut %.2f m, nose>10 %d, touched %.2f s\n", r, Name(k.state), truckN, tt, k.st.digs, k.st.dumps, k.st.digs ? k.st.kgSum / k.st.digs : 0, w.cutMax, k.st.noseUp, w.hitT);
        if (truckN < 4 || w.hitT > 0 || w.cutMax > 0.40) { printf("   FAILED\n"); bad++; }
        if (per > 0) { ktot += dumped - dumpedFirst; ttot += t - firstT; }   // (what the trucks after the first took, in the time they took)
        tSum += tt * per; trucks += per; buckets += k.st.digs; thinkT += k.st.thinkT; noWays += k.st.noWay; rutMax = std::max(rutMax, w.cutMax); cutMean += w.cutLen > 0 ? w.cutSum / w.cutLen : 0; noseUp += k.st.noseUp; runs++;
    }
    printf("bed: a bucket's time:"); for (int i = 1; i < 12; i++) if (inSt[i] > 0) printf(" %s %.1f s,", Name(St(i)), inSt[i] / std::max(1, buckets - runs * 3)); printf("\n");
    printf("bed: thinking about the way %.1f s a bucket, %d searches that found none\n", thinkT / std::max(1, buckets), noWays);
    printf("bed: %.1f t an hour into the trucks\n", ktot / std::max(1.0, ttot) * 3.6);
    printf("bed: %.0f s a truck, %.0f kg a bite, %.2f bites a bucket, mean cut %.2f m, deepest %.2f m, nose-ups %d\n", trucks ? tSum / trucks : 0, bites ? kgBite / bites : 0, buckets ? double(bites) / buckets : 0, runs ? cutMean / runs : 0, rutMax, noseUp);
    printf("bed: %s\n", bad ? "FAILED" : "ok"); return bad ? 1 : 0;
}
// RECEDE=<m a dig>: the face goes back as it is dug (live, Dec: the dig place moved on into the face by hand, again and again).
// Every lane's face 0.5 m further on after each dig, 40 digs. The dig place follows the face (core.h FollowFace): the push in
// before the pile and the time a dig stay as they were at the start. NOADV=1: as it was (the run-in grows, and past 9 m it stops:
// "no material found along the dig line")
static std::vector<std::string> recLog; static void LogRec(const char* s) { recLog.push_back(s); if (verbose) printf("   %s\n", s); }
static int RecedeCase() {
    int bad = 0; verbose = getenv("VERBOSE") != nullptr; const double per = atof(getenv("RECEDE")) > 0.01 && atof(getenv("RECEDE")) != 1 ? atof(getenv("RECEDE")) : 0.3; const bool adv = !getenv("NOADV");
    double early = 0, late = 0, footE = 0, footL = 0, pileE = 0, pileL = 0; int n = 0, moves = 0, fails = 0;
    const double back = getenv("TRUCKBACK") ? atof(getenv("TRUCKBACK")) : 0; const int digs = getenv("DIGS") ? atoi(getenv("DIGS")) : 30;   // TRUCKBACK: the truck so much further back (as if the place had moved on)
    for (int r = 0; r < 4; r++) {
        rng.seed(900 + r); recLog.clear();
        World w; w.dig_h = U(-PI, PI); w.dig_p = {U(-30, 30), U(-30, 30)}; w.slope = U(-0.03, 0.03); w.kf = U(0.75, 1.0); w.kr = U(0.9, 1.1); w.lag = U(0.05, 0.2); for (auto& f : w.face) f = U(0.0, 0.6);
        if (getenv("FACE0")) for (auto& f : w.face) f = atof(getenv("FACE0"));   // FACE0=<m>: the face there at first (under 0: spilled toward the loader)
        w.p = {w.dig_p, w.dig_h, 0}; Core k; k.log = LogRec; k.planMs = PlanMs(); k.dig = Core::Mark(w.See()); k.follow = adv;
        w.p.p = w.dig_p - Dir(w.dig_h) * 7;
        auto Park = [&] { w.k.id++; w.k.kg = 0; w.k.ready = true; w.k.want = 2; w.k.p = w.dig_p - Dir(w.dig_h) * back + Dir(w.dig_h + PI * 0.72) * 14; w.k.h = w.dig_h + PI * 0.5; w.k.y = w.Y(w.k.p) + 1.1; w.Boxes(); };
        w.k.id = 0; Park();
        if (!k.Start(w.See())) { printf("recede %d: did not start\n", r); bad++; continue; }
        // a dig's time: from leaving the truck (or the last dig) to the bucket full and backed out, the trips to the truck left out
        double t = 0, leave = -1, digT = 0, pileT = 0; int dn = 0; std::vector<double> cyc, foot, pile;
        const V2 put = k.dig.p; double on = 0, cameBack = 0;   // the dig place along its line from where it was put: never less (forward only)
        while (t < 6000 && k.state != OFF && dn < digs) {
            double hit0 = w.hitT; Out o = k.Tick(w.See()); w.Step(o); t += DT;
            { double a = Dot(k.dig.p - put, Dir(w.dig_h)); cameBack = std::max(cameBack, on - a); on = std::max(on, a); }
            if (hit0 == 0 && w.hitT > 0 && verbose) printf("   *** TOUCH in %s at %.0f s, dig %d\n", Name(k.state), t, dn);
            if (k.state == TO_DIG || k.state == LOWER || k.state == PUSH || k.state == FILL || k.state == CURL || k.state == BACK) digT += DT;
            if (k.state == LOWER || k.state == PUSH || k.state == FILL || k.state == CURL || k.state == BACK) pileT += DT;   // (on the dig line: not the trip from the truck)
            if (o.honk) leave = t + 4; if (leave > 0 && t > leave) { leave = -1; Park(); }
            if (k.st.digs > dn) { dn = k.st.digs; for (auto& f : w.face) f += per; cyc.push_back(digT); digT = 0; pile.push_back(pileT); pileT = 0;
                for (auto it = recLog.rbegin(); it != recLog.rend(); ++it) { size_t q = it->find("foot at "); if (q != std::string::npos) { foot.push_back(atof(it->c_str() + q + 8)); break; } } }
        }
        int mv = 0; for (auto& l : recLog) if (l.find("moves the dig place") != std::string::npos) mv++; moves += mv;
        if (cameBack > 0.01) { printf("   FAILED: the dig place came back %.2f m toward the loader: forward only\n", cameBack); bad++; }
        auto mean = [](const std::vector<double>& v, size_t a, size_t b) { double s = 0; int c = 0; for (size_t i = a; i < b && i < v.size(); i++) { s += v[i]; c++; } return c ? s / c : 0.0; };
        size_t m = cyc.size(); double e = mean(cyc, 1, 6), l = mean(cyc, m > 6 ? m - 5 : 0, m), pe = mean(pile, 1, 6), pl = mean(pile, m > 6 ? m - 5 : 0, m), fe = mean(foot, 1, 6), fl = mean(foot, m > 6 ? m - 5 : 0, m);
        printf("recede %d: %s%s%s, %d digs, the face %.1f m on; a dig %.0f s at first, %.0f s the last 5 (on the dig line %.0f s, %.0f s); the pile's foot %+.1f m at first, %+.1f m the last 5; the dig place moved %d times, %.1f m on; touched the truck %.2f s\n",
               r, Name(k.state), k.state == OFF ? ": " : "", k.why.c_str(), k.st.digs, w.face[0], e, l, pe, pl, fe, fl, mv, k.advanced, w.hitT);
        if (w.hitT > 0) printf("   touched: %s\n", w.part);
        pileE += pe; pileL += pl;
        early += e; late += l; footE += fe; footL += fl; n++; if (k.state == OFF) fails++;
        // spilled toward the loader at first (FACE0 under 0): it digs on from where it was put (it no longer comes back), so its digs
        // grow until the face has gone back past the place: that bound is not asked, the rest is (and it never comes back)
        const bool spilled = getenv("FACE0") && atof(getenv("FACE0")) < 0;
        if (adv && (k.state == OFF || dn < digs || w.hitT > 0 || mv < (spilled ? 1 : 2) || (!spilled && pl > pe + 3) || fl > Core::ADV_AT + 0.5)) { printf("   FAILED\n"); bad++; }
    }
    printf("recede (%s, the face %.1f m further on each dig): a dig %.0f s at first, %.0f s at the end (on the dig line %.0f s, then %.0f s); the pile's foot %+.1f m, then %+.1f m; %d moves; %d of 4 stopped\n", adv ? "the place follows the face" : "NOADV: as it was", per, early / std::max(1, n), late / std::max(1, n), pileE / std::max(1, n), pileL / std::max(1, n), footE / std::max(1, n), footL / std::max(1, n), moves, fails);
    printf("recede: %s\n", bad ? "FAILED" : "ok"); return bad ? 1 : 0;
}
// HEAP=1: three buckets a truck. The last goes in the middle of the body, and what stays in over the heap is drawn back and let out, not shaken off
static int HeapCase() {
    int bad = 0; verbose = getenv("VERBOSE") != nullptr;
    if (Core::Place(0, 1) != 0 || Core::Place(0, 2) != 1 || Core::Place(1, 2) != -1 || Core::Place(0, 3) != 1 || Core::Place(1, 3) != -1 || Core::Place(2, 3) != 0 || Core::Place(1, 4) != 0 || Core::Place(3, 4) != 0 || Core::Place(5, 3) != 0) { printf("the buckets' places along the body: FAILED\n"); bad++; }
    for (int r = 0; r < 12; r++) {
        rng.seed(500 + r); World w; w.heap = true; w.dig_h = U(-PI, PI); w.dig_p = {0, 0}; w.slope = U(-0.03, 0.03); w.kf = U(0.72, 1.02); w.kr = U(0.85, 1.12); w.lag = U(0.05, 0.25); for (auto& f : w.face) f = 0.3;
        w.p = {w.dig_p, w.dig_h, 0}; Core k; k.log = LogIt; k.planMs = PlanMs(); k.cfg.buckets = 3; if (auto v = getenv("DRAWBACK")) k.cfg.drawBack = atof(v); k.dig = Core::Mark(w.See()); w.p.p = w.p.p - Dir(w.dig_h) * 7;
        w.k.id = 1; w.k.ready = true; w.k.p = w.dig_p + Dir(w.dig_h + PI * (r & 1 ? 0.72 : -0.72)) * 18; w.k.h = w.dig_h + PI * (r & 2 ? 0.5 : -0.5); w.k.y = w.Y(w.k.p) + 1.1; w.Boxes();
        if (!k.Start(w.See())) { printf("heap %d: did not start\n", r); bad++; continue; }
        double t = 0, dumpT = 0; int dn = 0; while (t < 700 && k.state != OFF && k.st.dumps < 3) { Out o = k.Tick(w.See()); if (k.state == DUMP) dumpT += DT; w.Step(o); t += DT; if (k.st.digs > dn) { dn = k.st.digs; w.face[k.lane] += 0.25; } }
        const double off = w.lastAlong - w.k.mid; const bool ok = k.st.dumps == 3 && w.flung < 1 && fabs(off) < 0.25 && w.lipMin > -(w.k.railX - 0.3) && w.hitT == 0 && w.kg < 0.12 * k.cfg.bucketKg;
        printf("heap %d: %d dumps, %.0f kg thrown over the far rail, the last bucket %+.2f m from the body's middle, dirt let out at %.2f m at the nearest, %.1f s over the truck a bucket, touched %.2f s%s\n", r, k.st.dumps, w.flung, off, w.lipMin, dumpT / 3, w.hitT, ok ? "" : "   FAILED"); bad += !ok;
    }
    printf("heap: %s\n", bad ? "FAILED" : "ok"); return bad ? 1 : 0;
}
int main(int c, char** a) {
    if (getenv("HEAP")) return HeapCase();
    if (getenv("RECEDE")) return RecedeCase();
    if (getenv("BED")) return BedCase();
    if (getenv("MAKEWAY")) return MakeWayCase();
    if (getenv("THIN")) return ThinCase();
    const double settle = getenv("SETTLE") ? atof(getenv("SETTLE")) : 0;
    int runs = c > 1 ? atoi(a[1]) : 300; int one = c > 2 ? atoi(a[2]) : -1; bool crowd = c > 3 && !strcmp(a[3], "people");
    int done = 0, fails = 0, touches = 0, dumps = 0, digs = 0, gate = 0, rep = 0, light = 0; double sm = 0, hm = 0, sp = 0, kmin = 1e9, kmax = 0, ksum = 0, tt = 0, man = 99, worst = 0; std::vector<double> cyc, sides;
    // TRUCKNEAR, TRUCKFAR=<m>: how far from the dig place the trucks stand (15 to 28)
    const double nearM = getenv("TRUCKNEAR") ? atof(getenv("TRUCKNEAR")) : 15, farM = getenv("TRUCKFAR") ? atof(getenv("TRUCKFAR")) : 28;
    double inSt[12] = {0}, thinkT = 0, simT = 0; int swings = 0; int noWays = 0, offWay = 0;
    int from = getenv("SIMFROM") ? atoi(getenv("SIMFROM")) : 0; for (int r = from; r < from + runs; r++) {
        if (one >= 0 && r != one) continue; rng.seed(1000 + r); verbose = one >= 0;
        World w; w.dig_h = U(-PI, PI); w.dig_p = {U(-50, 50), U(-50, 50)}; w.slope = U(-0.05, 0.05); w.kf = U(0.72, 1.02); w.kr = U(0.85, 1.12); w.lag = U(0.05, 0.25); for (auto& f : w.face) f = U(-0.4, 0.8);
        w.p = {w.dig_p, w.dig_h, 0}; w.gcmd = 0;
        auto Park = [&]() { w.k.kg = 0; w.k.ready = true; w.k.id++; w.st = Stance(); w.st.stillN = 100; w.st.pitch = settle; w.lump = 0; for (int n = 0; n < 500; n++) { double ang = U(-75, 75) * DEG + PI, dist = U(nearM, farM); w.k.p = w.dig_p + Dir(w.dig_h + ang) * dist; w.k.h = U(-PI, PI); w.k.y = w.Y(w.k.p) + 1.1; w.Boxes();
            bool ok = std::hypot(w.k.p.x - w.p.p.x, w.k.p.z - w.p.p.z) > (isVolvo ? 16 : 13); for (double q = -12; q < 3; q += 1) { V2 c = w.dig_p + Dir(w.dig_h) * q; if (Inside(w.k.rear, c, 3) || Inside(w.k.front, c, 3)) ok = false; } if (ok) break; } };
        w.k.id = 0; Core k; k.log = LogIt; k.planMs = PlanMs(); Knobs(k.cfg); if (isVolvo) { k.cfg.bucketKg *= KG; k.cfg.buckets = 1; w.tilt = M.CARRY_TILT; } k.dig = Core::Mark(w.See()); if (getenv("ONGRADE")) { k.onGrade = true; k.dig.slope = 0; k.dig.y -= atof(getenv("ONGRADE")); } w.p.p = w.p.p - Dir(w.dig_h) * 7; w.p.p = w.p.p + Left(w.dig_h) * U(-1.5, 1.5); w.p.h += U(-0.3, 0.3); Park();
        if (!k.Start(w.See())) continue; double t = 0, leave = -1, last = 0; St firstHit = OFF; double hitAt = 0, hitS = 0, hitZ = 0; int dn = 0; w.person = crowd;
        while (t < 1200 && k.state != OFF && k.st.dumps < 8) {
            if (settle > 0) {
                w.st.stillN++; w.st.drift = 0; if (w.k.kg - w.lump > 1000) { w.lump = w.k.kg; w.st.stillN = 0; w.st.pitch += 0.01; }
                bool begun = !getenv("NOBEGUN") && k.loadTruck == w.k.id && (k.bucketsIn > 0 || k.state == TO_TRUCK || k.state == DUMP || k.state == LEAVE);   // as game.cpp has it (NOBEGUN: as it was before)
                w.k.ready = Judge(w.st, begun).ready;
            }
            if (crowd) { double ph = t * 0.05; V2 to = (w.dig_p + w.k.p) * 0.5 + V2{6 * sin(ph), 6 * cos(ph * 1.3)}; V2 d = to - w.man; double l = std::hypot(d.x, d.z), st = 1.4 * DT; w.man = t == 0 || l < st ? to : w.man + d * (st / l); }   // walks there (a new truck far off must not make him jump)
            double t0 = NowMs(); Out o = k.Tick(w.See()); double ms = NowMs() - t0; tickN++; if (ms > 1) tickOver++; tickMax = std::max(tickMax, ms); double ht = w.hitT; w.manHeld = k.held; inSt[k.state] += DT; w.Step(o); t += DT; if (w.hitT > ht && ht == 0) { firstHit = k.state; hitAt = Along(k.line, w.p.p); V2 d = w.Org() - w.k.p; hitS = Dot(d, Left(w.k.h)); hitZ = Dot(d, Dir(w.k.h)); } if (o.honk) leave = t + 4; if (leave > 0 && t > leave) { leave = -1; Park(); }
            if (one >= 0 && (int)(t * 60) % 60 == 0 && c > 4) printf("%.0f %s v %.2f along %.2f side %.2f g %.0f kg %.0f lift %.0f tilt %.0f\n", t, Name(k.state), w.v, Along(k.DigLine(0), w.p.p), Side(k.DigLine(0), w.p.p), w.p.g / DEG, w.kg, w.lift / DEG, w.tilt / DEG);
            if (k.st.digs > dn) { dn = k.st.digs; w.face[k.lane] += 0.25; }
            if (k.st.dumps > (int)(last)) { last = k.st.dumps; cyc.push_back(t); }
        }
        bool ok = k.st.dumps >= 8; done += ok; fails += !ok; if (w.hitT > 0) touches++; if ((!ok || w.hitT > 0) && one < 0) printf("run %d: %s, %d dumps, %s, touch %.2f s (%s; first in %s, %.1f along, at %.1f %.1f), t %.0f, in %s\n", r, ok ? "ok" : "FAILED", k.st.dumps, k.why.c_str(), w.hitT, w.part, Name(firstHit), hitAt, hitS, hitZ, t, Name(k.state));
        swings += w.swings; simT += t; dumps += k.st.dumps; digs += k.st.digs; gate += k.st.gateBack; rep += k.st.replans; sm = std::max(sm, k.st.sideMax); hm = std::max(hm, k.st.headMax); sp += k.st.spill; kmin = std::min(kmin, k.st.kgMin); kmax = std::max(kmax, k.st.kgMax); ksum += k.st.kgSum; thinkT += k.st.thinkT; noWays += k.st.noWay; offWay += k.st.offWay; if (ok) tt += t; man = std::min(man, w.manMin); light += k.st.noseUp;
    }
    printf("runs %d  finished 8 dumps %d  failed %d  touched the truck %d\n", one >= 0 ? 1 : runs, done, fails, touches);
    printf("digs %d  kg min %.0f mean %.0f max %.0f  nose>10deg %d\n", digs, kmin, digs ? ksum / digs : 0, kmax, light);
    printf("dumps %d  re-plans before the truck %d (of them given up on the run-in %d)  worst side %.2f m  worst angle %.1f deg  spilled %.0f kg per dump\n", dumps, rep, gate, sm, hm / DEG, dumps ? sp / dumps : 0);
    if (from) printf("from run %d\n", from); if (done) printf("mean time per cycle %.0f s\n", tt / done / 8); if (crowd) printf("person nearest to the machine's outline while it rolls %.2f m\n", man);
    if (dumps) { printf("a bucket's time:"); for (int i = 1; i < 12; i++) if (inSt[i] > 0) printf(" %s %.1f s,", Name(St(i)), inSt[i] / dumps); printf("\n");
        printf("thinking about the way %.1f s a bucket, %d searches that found none, %d times off the way\n", thinkT / dumps, noWays, offWay); }
    if (isVolvo) printf("the hinge swung to the other side by 4 deg or more %.1f times a minute\n", swings / simT * 60);
    if (settle > 0) printf("buckets given up (the truck moved while dumping) %d\n", movedWhileDumping);
    printf("longest tick %.2f ms, over 1 ms %lld of %lld\n", tickMax, tickOver, tickN); return fails || touches || (settle > 0 && movedWhileDumping > 0);
}
