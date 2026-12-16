// Steady Loader: the excavator's control core. Like core.h it knows nothing of the game's memory, so test/digger_sim.cpp runs
// exactly the code the game runs. An excavator stands where it is (it never drives its tracks): it digs at the job's dig place,
// lifts, swings to the truck at the load place, empties the bucket over the middle of its body and swings back.
//
// What it is given each tick (DIn): the house's heading and the swing's centre, the three pins of the arm (boom foot, stick pin,
// bucket pin) in the world, and four joint angles, each measured the same way: how far the part is turned from where it rests in
// the machine's own file, about its pin. Which control moves which joint, which way and how fast is NOT assumed: Setup finds it by
// moving each control a little and watching the joints (the "excavator setup"), and the cycle uses only what it found.
//
// Plan view as in core.h: x left, z forward at heading 0, headings positive to the left. Heights are the game's y.
#pragma once
#include "core.h"
#include <array>
#include <string>
#include <vector>
namespace sl {
namespace dig {
enum Joint { SWING, BOOM, STICK, BUCKET, NJ };
inline const char* JointName(int j) { static const char* n[] = {"swing", "boom", "stick", "bucket"}; return j >= 0 && j < NJ ? n[j] : "?"; }
struct V3 { double x = 0, y = 0, z = 0; };
inline V2 Plan(const V3& p) { return {p.x, p.z}; }
inline double Len(V2 d) { return sqrt(Dot(d, d)); }
inline double HeadingOf(V2 d) { return atan2(d.x, d.z); }

struct DIn {
    V2 c; double cy = 0;               // the swing's centre (plan) and the height of the house's origin
    double yaw = 0;                    // the house's heading
    double ang[NJ] = {};               // swing (house against the tracks), boom (against the house), stick (against the boom), bucket (against the stick)
    V3 B, S, K;                        // boom foot, stick pin, bucket pin: world
    bool groundOk = false; double groundY = 0;   // the ground at the dig place
    std::vector<Truck> trucks;         // trucks near it; ready: the board says it stands to be loaded
    std::vector<V2> people;
};

// what the setup found (the board keeps it: fleet_link.h FleetDiggerSetup)
struct Cal {
    bool ok = false;
    int input[NJ] = {-1, -1, -1, -1};  // the control that moves each joint
    double sign[NJ] = {1, 1, 1, 1};    // +1: a positive input makes the angle grow
    double rate[NJ] = {0, 0, 0, 0};    // rad/s at a full input
    double open = 0, curl = 0;         // the bucket's angle at its two stops: emptied (the input's negative end), curled (positive end)
    double reachMin = 0, reachMax = 0, tail = 0;   // m from the swing's centre where it can empty the bucket; the house's tail swing
    std::string note;
};

// the arm's geometry seen from the swing's centre: r forward of the centre along the house, y up
struct ArmPlane {
    V2 f, l; V2 c;
    explicit ArmPlane(const DIn& in) : f(Dir(in.yaw)), l(Left(in.yaw)), c(in.c) {}
    double R(const V3& p) const { return Dot(Plan(p) - c, f); }
    double Lat(const V3& p) const { return Dot(Plan(p) - c, l); }
};
// the house heading that brings the bucket pin (lat m to the side of the boom's line, as now) over the point t at radius r
inline double YawFor(V2 c, V2 t, double lat, double& r) {
    V2 d = t - c; double D = Len(d); r = sqrt(std::max(0.0, D * D - lat * lat));
    return Wrap(HeadingOf(d) - atan2(lat, std::max(0.01, r)));
}

// ---- the setup: each joint, each control that may be it, a short push one way and back the other
class Setup {
public:
    // cand[j]: the controls worth trying for joint j, best first (by name); `others`: the rest that may be tried for any joint
    void Start(int nControls, const std::array<std::vector<int>, NJ>& cand, const std::vector<int>& others) {
        n = nControls; c = cand; rest = others; cal = Cal(); j = BOOM; k = 0; ph = 0; t = 0; done = failed = false; taken.assign(n, false); order = {BOOM, STICK, BUCKET, SWING}; oi = 0; why.clear();
        tried.clear();
    }
    bool Done() const { return done; } bool Failed() const { return failed; } const Cal& Result() const { return cal; } const std::string& Why() const { return why; }
    std::string Doing() const { if (done || failed) return ""; return std::string("setup: finding the ") + JointName(order[oi]) + (ph >= 6 ? " stops" : ""); }
    // one tick: the controls' values (all n)
    std::vector<double> Tick(const DIn& in) {
        std::vector<double> u(n, 0.0); if (done || failed) return u;
        t += DT; const int jj = order[oi];
        auto list = [&]() { std::vector<int> l; for (int q : c[jj]) if (q >= 0 && q < n && !taken[q]) l.push_back(q); for (int q : rest) if (q >= 0 && q < n && !taken[q] && std::find(l.begin(), l.end(), q) == l.end()) l.push_back(q); return l; };
        std::vector<int> l = list();
        if (ph < 6 && k >= (int)l.size()) { failed = true; why = std::string("no control moved the ") + JointName(jj) + " (" + std::to_string(l.size()) + " tried)"; return u; }
        const int q = ph < 6 ? l[k] : cal.input[jj];
        switch (ph) {
        case 0: if (t > 0.35) { for (int i = 0; i < NJ; i++) a0[i] = in.ang[i]; ph = 1; t = 0; moveT = -1; pk1 = pk2 = 0; prev = in.ang[jj]; } break;   // at rest a moment
        case 1: {   // push one way: until it has moved enough, or long enough
            u[q] = PUSH; double m = Moved(in, jj); Peak(in, jj);
            if (moveT < 0 && m > 0.3 * DEG) moveT = t;
            if (m > 7 * DEG || t > 1.2) { for (int i = 0; i < NJ; i++) a1[i] = in.ang[i]; t1 = moveT < 0 ? t : t - moveT; ph = 2; t = 0; moveT = -1; }
            break; }
        case 2: {   // and back: as long, so it ends about where it began
            u[q] = -PUSH; double back = fabs(in.ang[jj] - a1[jj]); Peak(in, jj, true);
            if (moveT < 0 && back > 0.3 * DEG) moveT = t;
            if (back > fabs(a1[jj] - a0[jj]) + 7 * DEG * (fabs(a1[jj] - a0[jj]) < 0.5 * DEG) || t > 1.2) { for (int i = 0; i < NJ; i++) a2[i] = in.ang[i]; t2 = moveT < 0 ? t : t - moveT; ph = 3; t = 0; }
            break; }
        case 3: {   // judge it
            double d1 = a1[jj] - a0[jj], d2 = a2[jj] - a1[jj], o1 = 0, o2 = 0;
            for (int i = 0; i < NJ; i++) if (i != jj) { o1 = std::max(o1, fabs(a1[i] - a0[i])); o2 = std::max(o2, fabs(a2[i] - a1[i])); }
            double use = 0, tt = 0, sg = 0;   // the push that moved it: forward, or (at a stop that way) back
            if (fabs(d1) > MIN && fabs(d1) > 2.5 * o1 && d1 * d2 <= 0) { use = pk1 > 0 ? pk1 : fabs(d1) / std::max(0.05, t1); tt = 1; sg = d1 > 0 ? 1 : -1; }
            else if (fabs(d2) > MIN && fabs(d2) > 2.5 * o2 && fabs(d1) < 0.5 * MIN + 2.5 * o1) { use = pk2 > 0 ? pk2 : fabs(d2) / std::max(0.05, t2); tt = 1; sg = d2 > 0 ? -1 : 1; }
            char b[160];
            if (use > 0) {
                cal.input[jj] = q; cal.sign[jj] = sg; cal.rate[jj] = Cl(use / std::max(0.05, tt) / PUSH, 0.02, 4.0); taken[q] = true;
                snprintf(b, sizeof b, "%s: control %d, %s, %.0f deg/s", JointName(jj), q, sg > 0 ? "+" : "-", cal.rate[jj] / DEG); tried.push_back(b);
                if (jj == BUCKET) { ph = 6; t = 0; break; }
                Next(); break;
            }
            snprintf(b, sizeof b, "%s: control %d moved it %.1f deg (others %.1f)", JointName(jj), q, fabs(d1) / DEG, o1 / DEG); tried.push_back(b);
            k++; ph = 0; t = 0; break; }
        case 6: case 7: {   // the bucket's two stops: emptied (input -1), then curled (+1)
            double s = ph == 6 ? -1 : 1; u[q] = s;   // (the raw input's own ends: -1 empties, +1 curls, as the game's machines have them)
            if (fabs(in.ang[jj] - last) < 0.15 * DEG) still += DT; else still = 0; last = in.ang[jj];
            if (still > 0.4 || t > 6) { if (ph == 6) cal.open = in.ang[jj]; else cal.curl = in.ang[jj]; ph++; t = 0; still = 0;
                if (ph == 8) { if (fabs(cal.curl - cal.open) < 20 * DEG) { failed = true; why = "the bucket turns only " + std::to_string((int)(fabs(cal.curl - cal.open) / DEG)) + " degrees between its stops"; return u; } Next(); } }
            break; }
        }
        if (oi >= NJ && !failed) Finish(in);
        return u;
    }
    std::vector<std::string> tried;
private:
    static constexpr double PUSH = 0.6, MIN = 1.2 * DEG;
    void Next() { oi++; k = 0; ph = 0; t = 0; }
    // the fastest it went during a push: its rate (the valves take a moment to open, so not the mean)
    void Peak(const DIn& in, int jj, bool second = false) { double v = fabs(in.ang[jj] - prev) / DT; prev = in.ang[jj]; if (v < 6.0) (second ? pk2 : pk1) = std::max(second ? pk2 : pk1, v); }
    double Moved(const DIn& in, int jj) const { return fabs(in.ang[jj] - a0[jj]); }
    void Finish(const DIn& in) {
        ArmPlane a(in); double bs = hypot(a.R(in.S) - a.R(in.B), in.S.y - in.B.y), sk = hypot(a.R(in.K) - a.R(in.S), in.K.y - in.S.y);
        cal.reachMax = a.R(in.B) + 0.92 * (bs + sk); cal.tail = Cl(0.55 * bs, 1.2, 4.5); cal.reachMin = std::max(cal.tail + 1.0, 0.42 * cal.reachMax);
        cal.ok = true; done = true;
        char b[160]; snprintf(b, sizeof b, "reach %.1f to %.1f m, tail %.1f m; bucket stops %.0f and %.0f deg", cal.reachMin, cal.reachMax, cal.tail, cal.open / DEG, cal.curl / DEG); cal.note = b;
    }
    int n = 0, j = 0, k = 0, ph = 0, oi = 0; double t = 0, moveT = -1, t1 = 0, t2 = 0, last = 0, still = 0, prev = 0, pk1 = 0, pk2 = 0; double a0[NJ] = {}, a1[NJ] = {}, a2[NJ] = {};
    std::array<std::vector<int>, NJ> c; std::vector<int> rest; std::vector<bool> taken; std::array<int, NJ> order{}; Cal cal; bool done = false, failed = false; std::string why;
};

// ---- the loading cycle
enum DSt { D_OFF, D_UP, D_TO_DIG, D_LOWER, D_DRAG, D_CURL, D_LIFT, D_WAIT, D_TO_TRUCK, D_DUMP, D_BACK };
inline const char* DName(DSt s) {
    static const char* n[] = {"off", "raising the bucket", "swinging to the dig", "lowering the bucket", "digging", "curling", "lifting", "full, waiting for a truck", "swinging to the truck", "dumping", "swinging back"};
    return n[s];
}
struct DCfg { double clearance = 0.5; double pen = 0.18; double speed = 0.9; };   // m over the rails; m the bucket goes under the ground; m/s at most for the pin
class Digger {
public:
    Cal cal; DCfg cfg; V2 digP; bool digSet = false;
    DSt state = D_OFF; std::string why;          // why it stopped (state OFF)
    int loadTruck = -1, bucketsIn = 0, doneTruck = -1, buckets = 0; bool held = false;
    double hang = 1.0;                           // m the bucket reaches below its pin (a guess from the arm: see Start)
    void (*log)(const char*) = nullptr;

    // false (why says it) when it cannot dig from where it stands
    bool Start(const DIn& in) {
        if (!cal.ok) { why = "it has not been set up: Start its job on the board (it sets itself up first)"; return false; }
        if (!digSet) { why = "no dig place"; return false; }
        ArmPlane a(in); double sk = hypot(a.R(in.K) - a.R(in.S), in.K.y - in.S.y); hang = Cl(0.45 * sk, 0.5, 2.0); drag = Cl(0.3 * cal.reachMax, 0.8, 4.0);
        double lat = a.Lat(in.K), r; YawFor(in.c, digP, lat, r);
        double lo = cal.reachMin + 0.5 * drag, hi = cal.reachMax - 0.3 - 0.5 * drag;
        if (r < lo || r > hi) { char b[160]; snprintf(b, sizeof b, "the dig place is %.1f m from its swing's centre: it digs from %.1f to %.1f m. Put the dig place within its reach", r, lo, hi); why = b; return false; }
        digR = r; state = D_UP; t = 0; Say(); return true;
    }
    void Stop(const char* w) { if (state != D_OFF && log) { char b[200]; snprintf(b, sizeof b, "stops: %s", w); log(b); } state = D_OFF; why = w; }
    bool WaitsForTruck() const { return state == D_WAIT; }

    // one tick: the controls (all n of them; the setup's inputs only)
    std::vector<double> Tick(const DIn& in, int n) {
        std::vector<double> u(n, 0.0);
        w[0] = w[1] = w[2] = w[3] = 0;
        if (state == D_OFF) return u;
        t += DT; held = false;
        ArmPlane a(in); const double r = a.R(in.K), y = in.K.y, lat = a.Lat(in.K);
        // somebody within its reach: everything holds still
        for (const V2& p : in.people) if (Dist(p, in.c) < cal.reachMax + 2.5) { held = true; return Out(u); }
        if (t > 40 && state != D_WAIT && state != D_DRAG) { char b[120]; snprintf(b, sizeof b, "the bucket did not get where it was going in 40 s (%s)", DName(state)); Stop(b); return Out(u); }
        const Truck* tk = Find(in);
        if (tk) { lastRail = tk->y + tk->railUp; }
        const double safe = std::max(lastRail, in.cy) + cfg.clearance + hang;   // the bucket's lowest point clear of the rails
        auto ready = [&]() -> const Truck* { if (const Truck* k = Find(in); k && k->ready) return k; for (const Truck& k : in.trucks) if (k.ready && Reach(in, k)) return &k; return nullptr; };
        switch (state) {
        case D_UP:   // up to where it may swing, the bucket as it is
            Pin(in, r, std::max(y, safe)); if (y > safe - 0.15) Go(D_TO_DIG);
            break;
        case D_TO_DIG: {
            double rr, yw = YawFor(in.c, digP, lat, rr); double r0 = std::min(digR + 0.5 * drag, cal.reachMax - 0.3), e0 = Wrap(yw - in.yaw);
            if (t < DT * 1.5) WayRound(in, r, e0);
            double e = Round(e0);
            Bucket(in, cal.open + 0.3 * (cal.curl - cal.open));
            if (!Around(in, e, r, r0, y, safe)) break;
            if (fabs(e) < 3 * DEG && fabs(r - r0) < 0.4) { Go(D_LOWER); stall = 0; contact = false; }
            break; }
        case D_LOWER: {   // down until it meets the ground (it stops going down), or as deep as the ground says
            double rr, yw = YawFor(in.c, digP, lat, rr); Swing(in, yw); double r0 = std::min(digR + 0.5 * drag, cal.reachMax - 0.3);
            double floor = in.groundOk ? in.groundY + hang - cfg.pen : -1e9;
            Pin(in, r0, y - 0.6); Bucket(in, cal.open + 0.3 * (cal.curl - cal.open));
            stall = fabs(y - lastY) < 0.004 ? stall + DT : 0;
            if (y <= floor || (stall > 0.35 && t > 0.6) || t > 12) { digY = y <= floor ? floor : y - 0.5 * cfg.pen; Go(D_DRAG); stall = 0; }   // (stopped short: the ground is higher there)
            break; }
        case D_DRAG: {   // pull the bucket in toward the machine, along the ground at the depth it found
            double r1 = std::max(digR - 0.5 * drag, cal.reachMin); double rr, yw = YawFor(in.c, digP, lat, rr); Swing(in, yw);
            Pin(in, std::max(r1, r - 0.5), digY, 0.55); w[BUCKET] = 0.22 * cal.rate[BUCKET] * Sgn(cal.curl - cal.open);   // curling a little as it goes
            stall = fabs(r - lastR) < 0.002 ? stall + DT : 0; if (stall > 0.8) { digY += 0.08; stall = 0; }   // too deep: it cannot pull: a little higher
            if (r <= r1 + 0.12 || t > 14) Go(D_CURL);
            break; }
        case D_CURL:   // curl it full and lift it off the ground
            Pin(in, r, digY + 0.8); Bucket(in, cal.curl);
            if (fabs(in.ang[BUCKET] - cal.curl) < 4 * DEG || t > 4) Go(D_LIFT);
            break;
        case D_LIFT: case D_WAIT: {
            Pin(in, std::max(r, cal.reachMin + 0.3), std::max(safe, digY + hang + 0.8)); Bucket(in, cal.curl);
            if (y < safe - 0.15) break;
            if (const Truck* k = ready()) { loadTruck = k->id; if (k->had >= 0) bucketsIn = k->had; Go(D_TO_TRUCK); }
            else if (state != D_WAIT) Go(D_WAIT);
            break; }
        case D_TO_TRUCK: case D_DUMP: {
            const Truck* k = Find(in);
            if (!k || !k->ready) { if (state == D_DUMP && log) log("the truck moved while it was dumping"); Go(D_LIFT); loadTruck = -1; break; }
            V2 bed = k->p + Dir(k->h) * (k->mid + ((bucketsIn & 1) ? -k->shift : k->shift));
            double rt, yw = YawFor(in.c, bed, lat, rt), e0 = Wrap(yw - in.yaw);
            rt -= 0.35 * hang;   // an opened bucket's mouth is out beyond its pin: the pin a little short of the body's middle
            if (state == D_TO_TRUCK && t < DT * 1.5) WayRound(in, r, e0);
            double e = Round(e0);
            if (state == D_TO_TRUCK) { Bucket(in, cal.curl); if (!Around(in, e, r, rt, y, safe)) break; if (fabs(e) < 2.5 * DEG && fabs(r - rt) < 0.35 && y > safe - 0.2) Go(D_DUMP); break; }
            SwingBy(e); Pin(in, rt, std::max(y, safe));
            w[BUCKET] = -cal.rate[BUCKET] * Sgn(cal.curl - cal.open);   // empty it: on to its stop
            if (fabs(in.ang[BUCKET] - lastB) < 0.15 * DEG) stall += DT; else stall = 0;
            if ((stall > 0.5 && fabs(in.ang[BUCKET] - cal.open) < 15 * DEG) || t > 5) {
                bucketsIn++; buckets++; char b[96]; snprintf(b, sizeof b, "bucket %d into the truck", bucketsIn); if (log) log(b);
                if (bucketsIn >= std::max(1, k->want)) { doneTruck = k->id; honk = true; bucketsIn = 0; loadTruck = -1; }
                Go(D_BACK);
            }
            break; }
        case D_BACK: {   // up clear, the bucket opened for the next, round to the dig
            Pin(in, r, std::max(y, safe)); Bucket(in, cal.open + 0.3 * (cal.curl - cal.open));
            if (t > 0.6) Go(D_TO_DIG);
            break; }
        default: break;
        }
        lastY = y; lastR = r; lastB = in.ang[BUCKET];
        return Out(u);
    }
    double Want(int j) const { return w[j]; }
    bool TakeHonk() { bool h = honk; honk = false; return h; }
    const char* Doing() const { return DName(state); }
    std::string Reachable(const DIn& in, const Truck& k) const {   // "" or why that truck cannot be loaded from here
        ArmPlane a(in); V2 bed = k.p + Dir(k.h) * k.mid; double r; YawFor(in.c, bed, a.Lat(in.K), r);
        if (r > cal.reachMax - 0.2 || r < cal.reachMin) { char b[160]; snprintf(b, sizeof b, "the truck's body is %.1f m from its swing's centre: it reaches %.1f to %.1f m. Move the load place", r, cal.reachMin, cal.reachMax - 0.2); return b; }
        return "";
    }
private:
    double t = 0, digR = 0, drag = 2, digY = 0, stall = 0, lastY = 0, lastR = 0, lastB = 0, lastRail = 0, way = 0, blockedT = 0; bool contact = false, honk = false, cab = false;
        double w[NJ] = {};   // each joint's wanted rate, rad/s (its measure's own way)
    void Go(DSt s) { if (s != state) { state = s; t = 0; Say(); } }
    void Say() { if (log) { char b[96]; snprintf(b, sizeof b, "%s", DName(state)); log(b); } }
    bool Reach(const DIn& in, const Truck& k) const { return Reachable(in, k).empty(); }
    const Truck* Find(const DIn& in) const { for (const Truck& k : in.trucks) if (k.id == loadTruck && loadTruck >= 0) return &k; return nullptr; }
    // does the bucket's way round to the truck pass over its front (the cab, higher than the rails)?
    static constexpr double CAB = 1.5;   // m a truck's cab stands over its rails (a guess: the game's hauler)
    // which way round to swing by e: not over a truck's cab when the other way is free of them; cab: both ways pass over one
    void WayRound(const DIn& in, double r, double e) {
        auto cost = [&](double ee) { return !OverAny(in, r, ee) ? 0 : FreeR(in, r, ee) > 0 ? 1 : 2; };
        double e2 = e - 2 * PI * Sgn(e); int a = cost(e), b = cost(e2); way = b < a ? -Sgn(e) : Sgn(e); cab = std::min(a, b) == 2; blockedT = 0;
    }
    // the radius nearest r at which the bucket's way round by e misses every cab (0: none)
    double FreeR(const DIn& in, double r, double e) const {
        double best = 0; for (double q = cal.reachMin; q <= cal.reachMax - 0.2; q += 0.25) if (!OverAny(in, q, e) && (best == 0 || fabs(q - r) < fabs(best - r))) best = q; return best;
    }
    // swing by e to bring the pin round to radius rT, clear of the trucks' cabs: at a radius whose way round misses them, or else over
    // them. False while it is not yet swinging (getting to that radius or height first)
    bool Around(const DIn& in, double e, double r, double rT, double y, double safe) {
        double rc = rT, need = safe; bool freeR = !OverAny(in, r, e);
        if (freeR && OverAny(in, rT, e)) rc = r;            // round as it is, out to the truck once that is clear
        else if (!freeR) { double f = FreeR(in, r, e); if (f > 0) rc = f; else { rc = r; need = safe + CAB; } }
        bool turn = y > need - 0.2 && (freeR || fabs(r - rc) < 0.3);
        if (turn) SwingBy(e); Pin(in, rc, std::max(need, turn ? std::min(std::max(y, need), need + 0.3) : need + 0.1));
        blockedT = turn ? 0 : blockedT + DT;
        if (blockedT > 10) Stop("it cannot swing round clear of the truck's cab: put the load place so the truck's front points away from the excavator");
        return turn;
    }
    bool OverAny(const DIn& in, double r, double e) const { for (const Truck& k : in.trucks) if (OverCab(in, k, r, e)) return true; return false; }
    double Round(double e) const { if (way != 0 && Sgn(e) != way && fabs(e) > 10 * DEG) e -= 2 * PI * Sgn(e); return e; }
    bool OverCab(const DIn& in, const Truck& k, double r, double e) const {
        for (int i = 0; i <= 36; i++) { double h = in.yaw + e * i / 36.0; V2 p = in.c + Dir(h) * r; if (Inside(k.front, p, 0.8)) return true; } return false;
    }
    double Swing(const DIn& in, double yw) { return SwingBy(Wrap(yw - in.yaw)); }
    double SwingBy(double e) {
        double most = cal.rate[SWING];
        w[SWING] = Cl(1.6 * e, -most, most) * (fabs(e) < 0.3 * DEG ? 0 : 1);
        if (Sgn(w[SWING]) != 0 && fabs(e) < 0.03) w[SWING] = Sgn(e) * std::min(fabs(w[SWING]), 0.04 + 1.2 * fabs(e));
        return e;   // (the swing measure turns with the house: the same rate)
    }
    static double Sgn(double v) { return v > 0 ? 1 : v < 0 ? -1 : 0; }
    void Bucket(const DIn& in, double want) { w[BUCKET] = Cl(3.0 * (want - in.ang[BUCKET]), -cal.rate[BUCKET], cal.rate[BUCKET]); }
    // the bucket pin toward (rr, yy) in the arm's plane, at up to vmax m/s. Each tick: a point a little way along the line there, the
    // boom's and the stick's angles that put the pin on it (the stick pin above the line from the boom's foot to the bucket pin, as an
    // excavator works: so it never folds the stick in under itself, where it could not reach out again), and the rates to get there.
    void Pin(const DIn& in, double rr, double yy, double vmax = -1) {
        ArmPlane a(in); double Br = a.R(in.B), By = in.B.y, Sr = a.R(in.S), Sy = in.S.y, Kr = a.R(in.K), Ky = in.K.y;
        double L1 = hypot(Sr - Br, Sy - By), L2 = hypot(Kr - Sr, Ky - Sy), er = rr - Kr, ey = yy - Ky, e = hypot(er, ey);
        if (L1 < 0.2 || L2 < 0.1 || e < 0.015) return;
        double v = std::min(vmax > 0 ? vmax : cfg.speed, 1.6 * e), step = std::min(e, 0.6), Pr = Kr + er / e * step, Py = Ky + ey / e * step;
        double d = Cl(hypot(Pr - Br, Py - By), fabs(L1 - L2) + 0.05, L1 + L2 - 0.02), beta = atan2(Py - By, Pr - Br);
        double alpha = acos(Cl((L1 * L1 + d * d - L2 * L2) / (2 * L1 * d), -1, 1));
        double f1 = beta + alpha, S2r = Br + L1 * cos(f1), S2y = By + L1 * sin(f1), f2 = atan2(Py - S2y, Pr - S2r);
        double g1 = atan2(Sy - By, Sr - Br), g2 = atan2(Ky - Sy, Kr - Sr);
        double db = Wrap(f1 - g1), ds = Wrap((f2 - f1) - (g2 - g1)), T = std::max(0.08, step / std::max(0.05, v));
        double wb = db / T, ws = ds / T, k = std::max({1.0, fabs(wb) / std::max(1e-3, cal.rate[BOOM]), fabs(ws) / std::max(1e-3, cal.rate[STICK])});
        w[BOOM] = wb / k; w[STICK] = ws / k;
    }
    std::vector<double>& Out(std::vector<double>& u) const {
        for (int j = 0; j < NJ; j++) { int q = cal.input[j]; if (q < 0 || q >= (int)u.size() || cal.rate[j] <= 0) continue; u[q] = Cl(w[j] / cal.rate[j] * cal.sign[j], -1, 1); }
        return u;
    }
};
}  // namespace dig
}  // namespace sl
