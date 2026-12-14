// The loader on a copy of a real pit (pit.bin): bumps, ruts, slopes. The bucket lands on the ground and stops there, soil leaves
// the ground when the edge goes through it, the machine tilts with what its tyres stand on. pit.exe <pit.bin> [only this run]
#include "core.h"
#include "ground.h"
#include <cstring>
#include <cstdlib>
#include <random>
#include <map>
using namespace sl;
static std::mt19937 rng; static double U(double a, double b) { return std::uniform_real_distribution<double>(a, b)(rng); }
static bool verbose; static double now; static void LogIt(const char* s) { if (verbose) printf("   %6.1f %s\n", now, s); }
struct Pit { int w = 0, h = 0; float st = .5f, x0 = 0, z0 = 0; std::vector<float> y;
    bool Load(const char* f) { FILE* q = fopen(f, "rb"); if (!q) return false; int n[2]; float v[3]; fread(n, 4, 2, q); fread(v, 4, 3, q); w = n[0]; h = n[1]; st = v[0]; x0 = v[1]; z0 = v[2]; y.resize(w * h); fread(y.data(), 4, y.size(), q); fclose(q); return true; }
    bool At(V2 p, double& o) const { double i = (p.x - x0) / st - .5, j = (p.z - z0) / st - .5; int a = (int)floor(i), b = (int)floor(j); if (a < 0 || b < 0 || a + 1 >= w || b + 1 >= h) return false; i -= a; j -= b; auto g = [&](int x, int z) { return (double)y[z * w + x]; }; o = (g(a, b) * (1 - i) + g(a + 1, b) * i) * (1 - j) + (g(a, b + 1) * (1 - i) + g(a + 1, b + 1) * i) * j; return true; }
    double Y(V2 p) const { double o = -30; At(p, o); return o; }
    double Cut(V2 p, double to) { int a = (int)floor((p.x - x0) / st), b = (int)floor((p.z - z0) / st); if (a < 0 || b < 0 || a >= w || b >= h) return 0; float& c = y[b * w + a]; if (c <= to) return 0; double t = std::min(c - to, 1.2); c -= (float)t; return t * st * st; }
    void Slump(V2 c) { int a = (int)floor((c.x - x0) / st), b = (int)floor((c.z - z0) / st); for (int n = 0; n < 2; n++) for (int j = std::max(1, b - 8); j < std::min(h - 1, b + 8); j++) for (int i = std::max(1, a - 8); i < std::min(w - 1, a + 8); i++) for (int k : {1, -1, w, -w}) { float& p = y[j * w + i]; float& q = y[j * w + i + k]; float d = p - q - 0.55f; if (d > 0) { p -= d * .25f; q += d * .25f; } } }
};
struct World {
    Pit g; Pose p; double v = 0, gcmd = 0, lift = -32 * DEG, tilt = 41 * DEG, kg = 0, kf = .9, kr = 1, lag = .12, dv = 0, up = 0, y = 0, pitch = 0, roll = 0, ry = 0, hitT = 0; Truck k; double liftWas = 0;
    V2 Org() const { return p.p - Dir(p.h) * AXLE_Z; } V2 RearO() const { V2 h = p.p - Dir(p.h) * HALF; return h - Dir(p.h - p.g) * 0.88; }
    void Boxes() { V2 d = Dir(k.h); k.rear = {k.p, k.h, 1.45, 2.6}; V2 hinge = k.p + d * 2.525; k.front = {hinge + d * 1.75, k.h, 1.45, 1.75}; }
    double Tyre(V2 c, double h) const { double s = 0; for (double a : {-.5, 0., .5}) s += g.Y(c + Dir(h) * a); return s / 3; }
    void Settle(bool now) {
        V2 l = Left(p.h), rl = Left(p.h - p.g), r = RearO(); double fl = Tyre(p.p + l * 1.1, p.h), fr = Tyre(p.p - l * 1.1, p.h), rr = .5 * (Tyre(r + rl * 1.1, p.h - p.g) + Tyre(r - rl * 1.1, p.h - p.g));
        double f = .5 * (fl + fr), P = atan((f - rr) / 3.08) + up, R = atan((fl - fr) / 2.2), k1 = now ? 1 : .15; pitch += (P - pitch) * k1; roll += (R - roll) * k1; double Y = f - GROUND_Y * cos(pitch) - AXLE_Z * sin(pitch) + up * .6; y += (Y - y) * (now ? 1 : .3); ry += (rr - GROUND_Y - ry) * (now ? 1 : .3); }
    In See() { In i; i.org = Org(); i.h = p.h; i.pitch = pitch; i.roll = roll; i.y = y; i.rearP = RearO(); i.rearY = ry; i.g = p.g; i.v = v; i.lift = lift; i.tilt = tilt; i.kg = kg; i.trucks = {k}; return i; }
    double LipH(double l, double t) const { return y + LipY(l, t) * cos(pitch) + LipZ(l, t) * sin(pitch); }
    void Step(const Out& o) {
        double want = -o.steer * STEER_MAX; gcmd += Cl(want - gcmd, -STEER_RATE * DT, STEER_RATE * DT); double g0 = p.g; p.g += (gcmd - p.g) * DT / lag; double dg = p.g - g0;
        auto deep = [&](double l, double t) { V2 q = Org() + Dir(p.h) * LipZ(l, t); double d = -9; for (double x : {-1.2, -.6, 0., .6, 1.2}) d = std::max(d, g.Y(q + Left(p.h) * x) - LipH(l, t)); return d; };
        double l1 = Cl(lift + o.lift * LIFT_RATE * DT, LIFT_MIN, LIFT_MAX), t1 = Cl(tilt + o.tilt * TILT_RATE * DT, TILT_MIN, TILT_MAX), d0 = deep(lift, tilt);
        // standing on the ground, pushing down lifts the front a little and then the arm stops
        if (deep(l1, tilt) > .04 && l1 < lift) { up = std::min(up + .02 * DT * 6, 3.5 * DEG); if (up >= 3 * DEG || true) l1 = lift; } else up = std::max(0., up - .1 * DT);
        if (deep(l1, t1) > .06 && t1 < tilt) t1 = tilt; lift = l1; tilt = t1;
        dv += (Cl(o.drive, -1, 1) - dv) * DT / .25; double a = 4 * dv - .6 * v - 9.8 * .35 * sin(pitch), res = 0, d = deep(lift, tilt);
        if (d > .02 && v >= 0 && (o.drive > 0 || v > 0)) res = .5 + 5 * Cl(d, 0, 1) * Cl(d, 0, 1) + 1.2 * kg / 5200;
        if (o.drive > 0 || v > 0) { if (v > 0) a -= res; else if (res > 4 * dv) a = std::min(a, 0.); }
        double brk = o.brake * 3.5 * DT; v += a * DT; v = fabs(v) < brk ? 0 : v - (v > 0 ? brk : -brk);
        double ds = v * DT, q = ds > 0 ? kf : kr, h0 = p.h; p.h += (q * ds * sin(p.g) + HALF * dg * .95) / (HALF * (1 + cos(p.g))); p.p = p.p + Dir(.5 * (h0 + p.h)) * ds;
        if (((v > .01 && o.drive > .3) || (o.tilt > 0 && o.drive > 0)) && tilt > -30 * DEG) { V2 c = Org() + Dir(p.h) * LipZ(lift, tilt); double lh = LipH(lift, tilt); for (double x = -1.45; x <= 1.46; x += .25) for (double b : {0., -.3}) { double m = g.Cut(c + Left(p.h) * x + Dir(p.h) * b, lh) * 1500; if (kg < 5600) kg += m * (tilt > -15 * DEG ? .9 : .5); } kg = std::min(kg, 5700.); g.Slump(c); }
        if (tilt < -12 * DEG && kg > 0 && LipH(lift, tilt) - g.Y(Org() + Dir(p.h) * LipZ(lift, tilt)) > .5) { double out = std::min(kg, 4500 * DT * Cl((-10 * DEG - tilt) / (30 * DEG), 0, 1)); V2 lip = Org() + Dir(p.h) * LipZ(lift, tilt); double x = Dot(lip - k.p, Left(k.h)), z = Dot(lip - k.p, Dir(k.h)), lo = BED_PIVOT_Z + BED_BACK, hi = BED_PIVOT_Z + BED_FRONT, cov = 0; for (int j = -10; j <= 10; j++) { double zz = z + j * .15; if (zz > lo && zz < hi && fabs(x) < 1.3) cov += 1 / 21.; } k.kg += out * cov; kg -= out; }
        Settle(false); V2 lip = Org() + Dir(p.h) * LipZ(lift, tilt); bool high = LipH(lift, tilt) > k.y + BED_PIVOT_Y + RAIL_Y; V2 f = Dir(p.h), l = Left(p.h), r = RearO(); for (const Box* b : {&k.front, &k.rear}) for (double x : {-1.46, 0., 1.46}) if (Inside(*b, Org() + f * 1.36 + l * x, 0) || Inside(*b, r - Dir(p.h - p.g) * 2.7 + Left(p.h - p.g) * x, 0) || (!high && Inside(*b, lip + l * x, 0))) { if (verbose && hitT == 0) { V2 d = lip - k.p; printf("   *** %.1f TOUCH front %d rear %d lip %d x %.1f, lift %.0f tilt %.0f pitch %.1f roll %.1f lipY %.2f rail %.2f v %.2f g %.0f, lip at %.2f across %.2f along the truck\n", now, (int)Inside(*b, Org() + f * 1.36 + l * x, 0), (int)Inside(*b, r - Dir(p.h - p.g) * 2.7 + Left(p.h - p.g) * x, 0), (int)(!high && Inside(*b, lip + l * x, 0)), x, lift / DEG, tilt / DEG, pitch / DEG, roll / DEG, LipH(lift, tilt), k.y + BED_PIVOT_Y + RAIL_Y, v, p.g / DEG, Dot(d, Left(k.h)), Dot(d, Dir(k.h))); } hitT += DT; return; }
    }
};
#ifdef NEWCORE
#define FIND FindDig
#else
#define FIND FindFoot
#endif
int main(int c, char** a) {
    Pit pit; if (!pit.Load(c > 1 ? a[1] : "pit.bin")) { puts("no pit"); return 2; } setvbuf(stdout, nullptr, _IONBF, 0); int one = c > 2 ? atoi(a[2]) : -1, N = 120, part = c > 3 ? atoi(a[3]) : 0, parts = c > 4 ? atoi(a[4]) : 1; verbose = one >= 0;
    struct D { double x, z, h; }; const D real[] = {{377.3, -549.5, 149.86}, {374.7, -555.7, 149.86}, {390.02, -539.0, 149.86}, {372.9, -558.7, 149.86}};
    int ok = 0, all = 0, touch = 0, none = 0; double digs = 0, dumps = 0, kg = 0, T = 0, steepest = 0; std::map<std::string, int> whys;
    for (int r = 0; r < N; r++) { if ((one >= 0 && r != one) || r % parts != part) continue; rng.seed(500 + r); World w; w.g = pit; Site s; V2 p; double h = 0; bool got = false;
        auto G = [&](V2 q, double& y) { return w.g.At(q, y); };
        for (int n = 0; n < 400 && !got; n++) { if (n < 1) { const D& d = real[r % 4]; p = {d.x + (r < 4 ? 0 : U(-4, 4)), d.z + (r < 4 ? 0 : U(-4, 4))}; h = d.h * DEG + (r < 4 ? 0 : U(-.4, .4)); } else { p = {pit.x0 + U(35, 105), pit.z0 + U(35, 105)}; h = U(-PI, PI); } got = FindFoot(G, p, h, s) && FIND(G, p, h, s); }
        if (!got) { none++; continue; }
        w.kf = U(.75, 1.0); w.kr = U(.88, 1.1); w.lag = U(.05, .2); w.p = {s.p - Dir(s.h) * 9 + Left(s.h) * U(-1.5, 1.5), s.h + U(-.3, .3), 0}; w.Settle(true);
        auto Park = [&]() { w.k.kg = 0; w.k.ready = true; w.k.id++; double bs = 1e9; V2 bp; double bh = 0; for (int n = 0; n < 3000; n++) { V2 q = s.p + Dir(s.h + PI + U(-75, 75) * DEG) * U(15, 26); double kh = U(-PI, PI); if (std::hypot(q.x - w.p.p.x, q.z - w.p.p.z) < 13) continue; { Box B{q + Dir(kh) * 1.5, kh, 1.6, 5}; bool in = false; for (double z = -13; z < 3; z++) in = in || Inside(B, s.p + Dir(s.h) * z, 3.2); if (in) continue; } double lo = 1e9, hi = -1e9; for (double x : {-9., -5., -1.4, 1.4, 5., 9.}) for (double z : {-2., 1., 4.5}) { double y; if (!w.g.At(q + Left(kh) * x + Dir(kh) * z, y)) { hi = 1e9; break; } lo = std::min(lo, y); hi = std::max(hi, y); } if (hi - lo < bs) { bs = hi - lo; bp = q; bh = kh; } } w.k.p = bp; w.k.h = bh; w.k.y = w.g.Y(bp) + 1.1; w.Boxes(); };
        w.k.id = 0; Core k; k.log = LogIt; k.dig = s;
#ifdef NEWCORE
        k.ground = G;
#endif
        Park(); all++; double leave = -1; k.Start(w.See()); std::string last, lastSt;
        for (now = 0; now < 1200 && k.st.dumps < 6; now += DT) {
            if (k.state == OFF) { last = k.why; if (k.why == "no material found along the dig line" && FIND(G, p, h, s)) { k.dig = s; k.Start(w.See()); if (verbose) puts("   rescan"); } else break; }
            { double q = std::max(fabs(w.pitch), fabs(w.roll)); (void)q; } St before = k.state; Out o = k.Tick(w.See()); if (k.state == OFF) { char b[99]; snprintf(b, 99, "%s, along %.1f, pitch %.0f roll %.0f, ground %.0f", Name(before), Along(k.DigLine(0), w.p.p), w.pitch / DEG, w.roll / DEG, Steep(G, w.p) / DEG); lastSt = b; } w.Step(o); steepest = std::max({steepest, fabs(w.pitch), fabs(w.roll)});
            if (o.honk) leave = now + 4; if (leave > 0 && now > leave) { leave = -1; Park(); }
            if (verbose && (int)(now * 60 + .5) % 60 == 0) { V2 lip = w.Org() + Dir(w.p.h) * LipZ(w.lift, w.tilt); printf("%.0f %s v %.2f along %.2f kg %.0f lift %.0f tilt %.0f pitch %.1f roll %.1f lip %.2f over ground %.2f over grade %.2f\n", now, Name(k.state), w.v, Along(k.DigLine(0), w.p.p), w.kg, w.lift / DEG, w.tilt / DEG, w.pitch / DEG, w.roll / DEG, w.LipH(w.lift, w.tilt), w.LipH(w.lift, w.tilt) - w.g.Y(lip), w.LipH(w.lift, w.tilt) - (k.dig.y + k.dig.slope * Along(k.DigLine(0), lip))); }
        }
        bool good = k.st.dumps >= 6; ok += good; touch += w.hitT > 0; digs += k.st.digs; dumps += k.st.dumps; kg += k.st.kgSum; if (good) T += now; std::string y = good ? "ok" : k.state == OFF ? k.why : std::string("timed out in: ") + Name(k.state); whys[y]++; if (!good) y += std::string(" (after ") + lastSt + ")"; if (verbose || r < 4 || !good || w.hitT > 0) printf("run %d at %.1f %.1f: %s, %d dumps, %.0f s, touched %.1f s\n", r, s.p.x, s.p.z, y.c_str(), k.st.dumps, now, w.hitT);
    }
    printf("finished %d of %d (no pile found %d), touched the truck %d, digs %.0f at %.0f kg, dumps %.0f, %.0f s a bucket\n", ok, all, none, touch, digs, digs ? kg / digs : 0, dumps, ok ? T / ok / 6 : 0); for (auto& q : whys) printf("  %4d  %s\n", q.second, q.first.c_str()); return ok != all;
}
