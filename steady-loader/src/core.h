// Steady Loader: the control core. Written from scratch; knows nothing about the game's memory, so sim.cpp can test
// exactly the code the game runs. Plan view: x is left, z is forward at heading 0. Heading and hinge angle are
// positive to the LEFT (the game's steer input is positive to the right, the caller gets it that way round).
#pragma once
#include <cmath>
#include <cstdio>
#include <cstdarg>
#include <string>
#include <vector>
#include <algorithm>
#include <cstdint>
#include <functional>
#include <type_traits>
#include <chrono>
namespace sl {
constexpr double PI = 3.14159265358979323846, DEG = PI / 180, DT = 1.0 / 60;
inline double Cl(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
inline double Wrap(double a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }
struct V2 { double x = 0, z = 0; };
inline V2 Dir(double h) { return {sin(h), cos(h)}; }
inline V2 Left(double h) { return {cos(h), -sin(h)}; }
inline V2 operator+(V2 a, V2 b) { return {a.x + b.x, a.z + b.z}; }
inline V2 operator-(V2 a, V2 b) { return {a.x - b.x, a.z - b.z}; }
inline V2 operator*(V2 a, double k) { return {a.x * k, a.z * k}; }
inline double Dot(V2 a, V2 b) { return a.x * b.x + a.z * b.z; }
inline double Dist2(V2 a, V2 b) { double dx = a.x - b.x, dz = a.z - b.z; return dx * dx + dz * dz; }
inline double Dist(V2 a, V2 b) { return sqrt(Dist2(a, b)); }

// ---- the machines, from the game's own large_loader.toml and hauler.toml
// The loader's own measures. The numbers here are the game's large_loader; a mod's wheel loader brings its own (mod_loader.inl), and
// the glue puts them in M before it runs that loader's Core. One loader is worked at a time, so there is one M.
// Arm and bucket: the arm turns at (ARM_Y, ARM_Z) and is ARM_L long to the bucket's pin; `lift` is the angle of the line between the
// two over the level, `tilt` the bucket's own, both seen from the front frame; the lip lies at (LIP_Y, LIP_Z) from that pin.
struct Machine {
    double HALF = 1.76;                                // axle to hinge, the same for both halves (0.44+1.32, 0.88+0.88)
    double AXLE_Z = 0.44, STEER_MAX = 40 * DEG, STEER_RATE = 0.9;
    double GROUND_Y = -0.2981 - 0.9229;                // the tyre's foot, from the frame's origin
    double ARM_Y = 0.9989, ARM_Z = -0.4099, ARM_L = 3.140561, LIP_Z = 1.3633, LIP_Y = -0.0144;
    double LIFT_MIN = -41 * DEG, LIFT_MAX = 43.5 * DEG, LIFT_RATE = 0.395, TILT_MIN = -55 * DEG, TILT_MAX = 45 * DEG, TILT_RATE = 0.94;
    double EDGE_LIFT = -40 * DEG, FULL_TILT = 40 * DEG, CARRY_TILT = 41 * DEG;   // the arm's lowest when it cuts; a bucket rolled in; carried
    double REAR_O = 0.88;                              // the rear frame's origin behind the hinge
    double FRONT = 1.36, REACH = 3.35, TAIL = 2.7;     // the front frame's origin to its own front and to the carried bucket's; the rear one's to the tail
    double WIDE = 1.46, BUCKET = 1.04, TREAD = 1.1;    // half its width, the bucket's share of that, half the track
    double ROUND = 5.7;                                // everything of it lies this near its front axle
    double RUN = 0;                                    // further than the game's loader it stands off the truck while its arm goes up and down
    double THERE = 0.12;                               // its frame's height over a truck's `y` on the same ground
    double BOX_F = 1.3, BOX_FX = 1.6, BOX_FZ = 2.8, BOX_R = 0.9, BOX_RX = 1.5, BOX_RZ = 2.2;   // round its two halves, for people
    double AHEAD = 3.5, BEHIND = 2.7;                  // what lies straight before and behind it counts from here
    bool mod = false;
};
inline Machine M;
inline double &HALF = M.HALF, &AXLE_Z = M.AXLE_Z, &STEER_MAX = M.STEER_MAX, &STEER_RATE = M.STEER_RATE, &GROUND_Y = M.GROUND_Y, &ARM_Y = M.ARM_Y, &ARM_Z = M.ARM_Z, &ARM_L = M.ARM_L, &LIP_Z = M.LIP_Z, &LIP_Y = M.LIP_Y,
    &LIFT_MIN = M.LIFT_MIN, &LIFT_MAX = M.LIFT_MAX, &LIFT_RATE = M.LIFT_RATE, &TILT_MIN = M.TILT_MIN, &TILT_MAX = M.TILT_MAX, &TILT_RATE = M.TILT_RATE;
constexpr double BED_BACK = -0.45, BED_FRONT = 3.58, BED_PIVOT_Z = -2.075, BED_PIVOT_Y = 0.55, RAIL_X = 1.30, RAIL_Y = 1.01;
inline double LipY(double l, double t) { return ARM_Y + ARM_L * sin(l) + LIP_Z * sin(t) + LIP_Y * cos(t); }
inline double LipZ(double l, double t) { return ARM_Z + ARM_L * cos(l) + LIP_Z * cos(t) - LIP_Y * sin(t); }

// Where a mod's bucket sits on the arm (its lip from the pin). The game says "pinned" at once, while the bucket is still being drawn onto
// the pins: measured then it was refused for good (the Volvo in the owner's game, 24 December 2026). So it is measured once it sits still
// there for half a second, and again should it sit elsewhere later
struct Seat {
    double y = 0, z = 0; int n = 0; bool got = false; double gotY = 0, gotZ = 0;
    bool Still(double ny, double nz) { if (!(hypot(ny - y, nz - z) < 0.01)) { y = ny; z = nz; n = 0; } else if (n < 1000) n++; return n >= 30; }
    bool Moved() const { return got && n >= 30 && hypot(y - gotY, z - gotZ) > 0.03; }
    void Take() { got = true; gotY = y; gotZ = z; }
};

// A mod's wheel loader, hinged in the middle, whose bucket keeps its slant while the arm goes up (a parallel linkage: the game's own
// loader is driven so too). All in the front frame, metres and radians, from the machine as it is in the game: the axles, the hinge and
// the ground; where the arm turns and where the bucket's pin is with the arm at 0; how far both turn; the bucket's lip from its pin.
struct LoaderParts { double axleF = 0, axleR = 0, hinge = 0, ground = 0, steer = 0, wheel = 0, armY = 0, armZ = 0, pinY = 0, pinZ = 0, armMin = 0, armMax = 0, curlMin = 0, curlMax = 0, lipY = 0, lipZ = 0, half = 0; };
inline bool MakeMachine(const LoaderParts& p, Machine& m, std::string& why) {
    m = Machine(); m.mod = true; const double hf = p.axleF - p.hinge, hr = p.hinge - p.axleR;
    if (!(hf > 0.8 && hf < 4 && hr > 0.8 && hr < 4) || fabs(hf - hr) > 0.25 * hf) { why = "its hinge is not midway between its axles"; return false; }
    if (!(p.steer > 20 * DEG && p.steer < 60 * DEG)) { why = "its hinge does not turn as a loader's does"; return false; }
    m.HALF = 0.5 * (hf + hr); m.AXLE_Z = p.axleF; m.REAR_O = 0; m.STEER_MAX = p.steer; m.STEER_RATE = 0.3; m.GROUND_Y = p.ground; m.THERE = -1.1013 - p.ground;
    const double dy = p.pinY - p.armY, dz = p.pinZ - p.armZ, a0 = atan2(dy, dz); m.ARM_Y = p.armY; m.ARM_Z = p.armZ; m.ARM_L = hypot(dy, dz); m.LIP_Y = p.lipY; m.LIP_Z = p.lipZ;
    m.LIFT_MIN = a0 + p.armMin; m.LIFT_MAX = a0 + p.armMax; m.LIFT_RATE = 0.28; m.TILT_MIN = std::max(p.curlMin, -60 * DEG); m.TILT_MAX = p.curlMax; m.TILT_RATE = 0.78;
    if (m.ARM_L < 1.5 || m.ARM_L > 6 || p.lipZ < 0.6 || p.lipZ > 4 || fabs(p.lipY) > 1.5 || p.half < 0.8 || p.half > 3.5) { why = "its arm or bucket is not of a size it can work with"; return false; }
    if (m.LIFT_MIN > -25 * DEG || m.LIFT_MAX < 25 * DEG || m.TILT_MIN > -38 * DEG || m.TILT_MAX < 30 * DEG) { why = "its arm or bucket does not turn far enough"; return false; }
    m.EDGE_LIFT = m.LIFT_MIN + 1 * DEG; m.CARRY_TILT = std::min(41 * DEG, m.TILT_MAX - 1.5 * DEG); m.FULL_TILT = m.CARRY_TILT - 1 * DEG;
    const Machine was = M; M = m; const double low = LipY(m.EDGE_LIFT, 0), up = LipY(m.LIFT_MAX, m.TILT_MIN), carried = LipZ(std::max(-32 * DEG, m.LIFT_MIN), m.CARRY_TILT); double most = 0; for (double l = m.LIFT_MIN; l < 30 * DEG; l += 2 * DEG) most = std::max(most, LipZ(l, m.CARRY_TILT)); M = was;
    if (low > p.ground + 0.1) { why = "its bucket does not reach the ground lying flat"; return false; }
    if (up < p.ground + 2.2) { why = "it does not lift high enough to load a truck"; return false; }
    m.FRONT = p.axleF + p.wheel; m.REACH = carried + 0.1; m.WIDE = 0.94 * p.half; m.BUCKET = (p.half + 0.05) / m.WIDE; m.TREAD = 0.7 * p.half; m.TAIL = m.HALF + 1.4 * m.HALF;
    m.ROUND = hypot(m.HALF + m.TAIL, p.half) + 0.1;
    // the arm swings its bucket out as it goes up: how much more room before the truck that takes than the game's loader needs (which has 1.2 m to spare at 3.2 m)
    m.RUN = std::max(0.0, most - (m.FRONT + 0.3 + 3.2) + 0.4);
    m.BOX_F = 0.5 * (m.REACH + 0.75 - 0.5); m.BOX_FZ = 0.5 * (m.REACH + 0.75 + 0.5); m.BOX_FX = m.WIDE + 0.14; m.BOX_R = 0.5 * (m.TAIL + 0.4 - 0.5); m.BOX_RZ = 0.5 * (m.TAIL + 0.4 + 0.5); m.BOX_RX = m.WIDE + 0.04;
    m.AHEAD = m.REACH + 0.15; m.BEHIND = m.TAIL; return true;
}
// Some of them steer by rate: the lever says how fast the hinge turns (positive: to the left), and let go of it stays as it is. The
// Core asks for a hinge angle (Out::steer, -1 to 1 of the full lock): the lever that brings the hinge there.
// The hinge answers late (its push builds over some 0.15 s, and the tyres spring back against it): by the angle alone it swung to and fro
// by 5 to 10 deg, 45 times a minute (the Volvo, recorded 24 December 2026). So the lever eases off by how fast the hinge turns, and
// what push it takes to hold against the tyres is found as it goes
struct HingeLever {
    double push = 0;
    double At(double steer, double g, double turning) {   // turning: rad/s; once a step
        constexpr double BAND = 8 * DEG, EASE = 0.45, FIND = 0.7;
        const double e = Cl(-steer, -1, 1) * STEER_MAX - g, raw = (e - EASE * turning) / BAND + push;
        if (fabs(raw) < 1 && fabs(e) < 8 * DEG) push = Cl(push + e / BAND / FIND * DT, -0.6, 0.6);
        if (fabs(e) > 12 * DEG) push *= 0.97;
        return fabs(raw) < 0.03 ? 0 : Cl(raw, -1, 1); }
};
// the dig place is where the front axle stands with the bucket in the pile's foot: a longer loader's is so much further back
inline double DigBack() { return M.mod ? std::max(0.0, LipZ(M.EDGE_LIFT, -7 * DEG) - AXLE_Z - 2.9) : 0; }

struct Line { V2 p; double h = 0; };               // run-in line: the front axle ends at p, facing h
struct Pose { V2 p; double h = 0, g = 0; };        // the front axle, the front half's heading, the hinge
struct Box { V2 c; double h = 0, hx = 0, hz = 0; };
struct Slip { double fwd = 0.85, rev = 1.0; };     // how much of the ideal curve the tyres give
inline double Along(const Line& l, V2 p) { return Dot(p - l.p, Dir(l.h)); }
inline double Side(const Line& l, V2 p) { return Dot(p - l.p, Left(l.h)); }
inline bool Inside(const Box& b, V2 p, double m) { V2 d = p - b.c; return fabs(Dot(d, Left(b.h))) < b.hx + m && fabs(Dot(d, Dir(b.h))) < b.hz + m; }

// one step of ds metres (negative: reverse) at speed |v| with the hinge heading for g
inline void Move(Pose& s, double ds, double v, double want, const Slip& k) {
    double dt = fabs(ds) / std::max(0.3, fabs(v)), dg = Cl(Cl(want, -STEER_MAX, STEER_MAX) - s.g, -STEER_RATE * dt, STEER_RATE * dt);
    double q = ds > 0 ? k.fwd : k.rev;
    double h0 = s.h;
    s.h += (q * ds * sin(s.g) + HALF * dg) / (HALF * (1 + cos(s.g)));
    s.g += dg;
    V2 d = Dir(0.5 * (h0 + s.h)); s.p = s.p + d * ds;
}
// the end that leads: the front axle going forward, the REAR axle in reverse. Reversing with the front axle held on
// a line folds the machine up (it is a trailer then); held by the leading end it steers the same both ways.
inline Pose Lead(const Pose& s, int dir) { if (dir > 0) return s; V2 hinge = s.p - Dir(s.h) * HALF; double r = s.h - s.g; return {hinge - Dir(r) * HALF, r, s.g}; }
// the hinge angle that backs the rear axle along a line facing l.h
inline double BackAlong(const Pose& s, const Line& l, double q, double most) {
    Pose r = Lead(s, -1); double e = Side(l, r.p), h = Wrap(r.h - l.h), wantH = Cl(atan(e / 3.0), -45 * DEG, 45 * DEG);
    return Cl(2 * atan(HALF * Cl((h - wantH) * 0.8, -0.5, 0.5) / q), -most, most);
}
// the hinge angle that brings the front axle onto the line, driving forward
inline double Follow(const Pose& s, const Line& l, double q) {
    double e = Side(l, s.p), h = Wrap(s.h - l.h);
    double wantH = -Cl(atan(e / 2.4), -55 * DEG, 55 * DEG), curve = Cl((wantH - h) * 0.85, -0.5, 0.5);
    return Cl(2 * atan(HALF * curve / q), -39 * DEG, 39 * DEG);
}
struct End { double side = 0, head = 0, straight = 0; bool hit = false, ok = false; };
constexpr double TOL_SIDE = 0.15, TOL_HEAD = 2.5 * DEG;
struct BoxFast {
    V2 c; double sh, ch, hx, hz, r;
    BoxFast() = default;
    explicit BoxFast(const Box& b) : c(b.c), sh(sin(b.h)), ch(cos(b.h)), hx(b.hx), hz(b.hz), r(b.hx + b.hz) {}
    bool InsidePt(V2 p, double m) const {
        double dx = p.x - c.x, dz = p.z - c.z;
        return fabs(dx * ch - dz * sh) < hx + m && fabs(dx * sh + dz * ch) < hz + m;
    }
};
struct Footprint {
    V2 p; V2 pts[21]; int n = 0;
    static Footprint From(const Pose& s, bool bucketOver) {
        Footprint fp; fp.p = s.p;
        V2 f = Dir(s.h), lf = Left(s.h), o = s.p - f * AXLE_Z;
        double rh = s.h - s.g; V2 rf = Dir(rh), rl = Left(rh), hinge = s.p - f * HALF, ro = hinge - rf * M.REAR_O;
        V2 f1 = o + f * M.FRONT, f2 = o + f * M.REACH, r1 = ro - rf * M.TAIL;
        for (double x : {-M.WIDE, 0.0, M.WIDE}) {
            if (M.mod) {   // a longer one: points between, nothing slips in between two of them
                fp.pts[fp.n++] = o + f * (0.5 * M.FRONT) + lf * x; fp.pts[fp.n++] = ro - rf * (0.5 * M.TAIL) + rl * x;
                if (!bucketOver) fp.pts[fp.n++] = o + f * (0.5 * (M.FRONT + M.REACH)) + lf * x;
            }
            fp.pts[fp.n++] = f1 + lf * x;
            if (!bucketOver) fp.pts[fp.n++] = f2 + lf * (x * M.BUCKET);
            fp.pts[fp.n++] = r1 + rl * x;
            fp.pts[fp.n++] = ro + rl * x;
        }
        return fp;
    }
    bool ClearBox(const BoxFast& b, double m = 0) const {
        double hx = b.hx + m, hz = b.hz + m;
        if (hx <= 0 || hz <= 0) return true;
        double R = M.ROUND + hx + hz;
        if (Dist2(p, b.c) >= R * R) return true;
        for (int i = 0; i < n; i++) {
            double dx = pts[i].x - b.c.x, dz = pts[i].z - b.c.z;
            if (fabs(dx * b.ch - dz * b.sh) < hx && fabs(dx * b.sh + dz * b.ch) < hz) return false;
        }
        return true;
    }
};
inline bool ClearBox(const Pose& s, const Box& b, bool bucketOver, double m = 0) {
    double hx = b.hx + m, hz = b.hz + m;
    if (hx <= 0 || hz <= 0) return true;
    double R = M.ROUND + hx + hz;
    if (Dist2(s.p, b.c) >= R * R) return true;
    return Footprint::From(s, bucketOver).ClearBox(BoxFast(b), m);
}
inline bool ClearFast(const Pose& s, const std::vector<BoxFast>& obs, bool bucketOver, double m = 0) {
    if (obs.empty()) return true;
    Footprint fp = Footprint::From(s, bucketOver);
    for (const BoxFast& b : obs) if (!fp.ClearBox(b, m)) return false;
    return true;
}
inline bool Clear(const Pose& s, const std::vector<Box>& obs, bool bucketOver, double m = 0) {
    if (obs.empty()) return true;
    Footprint fp = Footprint::From(s, bucketOver);
    for (const Box& b : obs) {
        double hx = b.hx + m, hz = b.hz + m;
        if (hx <= 0 || hz <= 0) continue;
        double R = M.ROUND + hx + hz;
        if (Dist2(s.p, b.c) >= R * R) continue;
        if (!fp.ClearBox(BoxFast(b), m)) return false;
    }
    return true;
}
// drive it forward in the mind: where does it end up at the line's end? This is what decides when to leave the turn.
template <class Obs>
inline End PredictImpl(Pose s, const Line& l, const Slip& k, const Obs& obs, double needStraight, double ds, double m) {
    End r; V2 lf = Dir(l.h), ll = Left(l.h);
    double a = Dot(s.p - l.p, lf), good = 0; int n = 0;
    auto isClear = [&](const Pose& q, bool over, double mg) {
        if constexpr (std::is_same_v<Obs, std::vector<BoxFast>>) return ClearFast(q, obs, over, mg);
        else return Clear(q, obs, over, mg);
    };
    while (a < 0 && n++ < 400) {
        double e0 = Dot(s.p - l.p, ll), h0 = Wrap(s.h - l.h);
        double wantH = -Cl(atan(e0 / 2.4), -55 * DEG, 55 * DEG), curve = Cl((wantH - h0) * 0.85, -0.5, 0.5);
        double steer = Cl(2 * atan(HALF * curve / k.fwd), -39 * DEG, 39 * DEG);
        Move(s, ds, 1.6, steer, k); a = Dot(s.p - l.p, lf);
        double e = Dot(s.p - l.p, ll), h = Wrap(s.h - l.h);
        good = (fabs(e) < TOL_SIDE && fabs(h) < TOL_HEAD) ? good + ds : 0;
        if (!obs.empty() && (n & 1) && !isClear(s, a > -3.2 && fabs(e) < 0.6, a > -3.2 ? 0 : m)) { r.hit = true; break; }
        if (fabs(h) > 150 * DEG) break;
    }
    r.side = Dot(s.p - l.p, ll); r.head = Wrap(s.h - l.h); r.straight = good;
    r.ok = !r.hit && a >= 0 && fabs(r.side) < TOL_SIDE && fabs(r.head) < TOL_HEAD && good >= needStraight;
    return r;
}
inline End Predict(Pose s, const Line& l, const Slip& k, const std::vector<Box>& obs, double needStraight, double ds = 0.15, double m = 0) {
    return PredictImpl(s, l, k, obs, needStraight, ds, m);
}
inline End Predict(Pose s, const Line& l, const Slip& k, const std::vector<BoxFast>& obs, double needStraight, double ds = 0.15, double m = 0) {
    return PredictImpl(s, l, k, obs, needStraight, ds, m);
}
// ---- keep-out zones (the board's map): a polygon as boxes, none of them outside it. Along its outline boxes lined up with each
// edge, just inside it; the inside filled with one long box per band, so a zone is a filled area (a machine that gets past the
// outline, or stands at it, finds no room inside). A big zone stays a few dozen boxes. near/far: only those within far m of near
inline bool InPoly(const std::vector<V2>& poly, V2 p) {
    bool in = false; for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) { const V2 &a = poly[i], &b = poly[j]; if ((a.z > p.z) != (b.z > p.z) && p.x < (b.x - a.x) * (p.z - a.z) / (b.z - a.z) + a.x) in = !in; }
    return poly.size() >= 3 && in;
}
inline std::vector<Box> KeepBoxes(const std::vector<V2>& poly, V2 near, double far, double cell = 4) {
    std::vector<Box> out; if (poly.size() < 3) return out; const double thick = cell + 0.5;
    // along each edge: boxes up to `cell` m long lying just inside it, `thick` m deep, lined up with it (none of it outside)
    for (size_t i = 0; i < poly.size(); i++) {
        const V2 a = poly[i], b = poly[(i + 1) % poly.size()]; const double L = Dist(a, b); if (L < 0.05) continue;
        const V2 u = (b - a) * (1 / L); V2 nrm{-u.z, u.x}; if (!InPoly(poly, (a + b) * 0.5 + nrm * 0.05)) nrm = nrm * -1.0;
        const int n = std::max(1, (int)ceil(L / cell)); const double h = atan2(u.x, u.z);
        for (int k = 0; k < n; k++) {
            const V2 c = a + u * (L * (k + 0.5) / n) + nrm * (thick / 2 - 0.1);   // (0.1 m over the line: the line itself is covered)
            if (Dist(c, near) - thick <= far) out.push_back({c, h, thick / 2, L / n / 2 + 0.3});
        }
    }
    // the inside: per band `cell` m deep, one box for each run along x that is inside at both its top and its bottom (what lies
    // between such a run and a slanting edge is under that edge's boxes)
    auto runs = [&](double z) { std::vector<double> xs;
        for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) { const V2 &p = poly[i], &q = poly[j]; if ((p.z > z) != (q.z > z)) xs.push_back(p.x + (q.x - p.x) * (z - p.z) / (q.z - p.z)); }
        std::sort(xs.begin(), xs.end()); return xs; };
    double z0 = poly[0].z, z1 = z0; for (auto& p : poly) { z0 = std::min(z0, p.z); z1 = std::max(z1, p.z); }
    for (double zl = z0; zl < z1; zl += cell) {
        const double zh = std::min(z1, zl + cell); const std::vector<double> lo = runs(zl + 1e-6), hi = runs(zh - 1e-6);
        for (size_t i = 0; i + 1 < lo.size(); i += 2) for (size_t j = 0; j + 1 < hi.size(); j += 2) {
            const double x0 = std::max(lo[i], hi[j]), x1 = std::min(lo[i + 1], hi[j + 1]); if (x1 - x0 < 0.5) continue;
            const V2 c{(x0 + x1) / 2, (zl + zh) / 2}; const double hx = (x1 - x0) / 2;
            if (Dist(c, near) - hx <= far) out.push_back({c, 0, hx, (zh - zl) / 2 + 0.05});
        }
    }
    return out;
}
// a keep box the machine stands on, or right by, made smaller until it is clear of it: it may stay or back away, never get further
// in. False: it stands well inside it (in the zone: game.cpp stops it before that)
constexpr double KEEP_TURN_ROOM = 1.5;   // m: a keep box it stands by is made this much smaller still, so it can steer away (the halves swing)
inline bool KeepShrunk(const Footprint& fp, Box& b, double m = 0.45, double turn = 0) {
    if (fp.ClearBox(BoxFast(b), m)) return true;
    for (double q = 0.25; q < std::max(b.hx, b.hz); q += 0.25) {   // (turn: room more, for the halves' swing as it steers away)
        Box t = b; t.hx = b.hx - q; t.hz = b.hz - q; if (t.hx < 0.3 || t.hz < 0.3) return false;
        if (fp.ClearBox(BoxFast(t), m + turn)) { b = t; return true; }
    }
    return false;
}
// the keep boxes a way search from s is to keep out of: those within far m, the ones it stands by made smaller (KeepShrunk). A long
// row of the inside it stands on is cut into cells first, so only the few under it are let go of (game.cpp stops a loader that
// stands in a zone; this keeps a way search from such a place from finding a way deeper in)
template <class B> void KeepFor(const std::vector<Box>& keep, const Pose& s, double far, double m, std::vector<B>& out, double turn = KEEP_TURN_ROOM) {
    const Footprint fp = Footprint::From(s, false);
    for (Box b : keep) {
        if (Dist(b.c, s.p) - std::max(b.hx, b.hz) >= far) continue;
        Box t = b; if (KeepShrunk(fp, t, m, turn)) { out.push_back(B(t)); continue; }
        if (b.hx <= b.hz + 0.01) continue;
        const double len = 2 * b.hx - 1; const int n = (int)ceil(len / 4); const double w = len / n;
        for (int i = 0; i < n; i++) { Box c = b; c.c = b.c + Left(b.h) * (-len / 2 + w * (i + 0.5)); c.hx = w / 2 + 0.5; if (KeepShrunk(fp, c, m, turn)) out.push_back(B(c)); }
    }
}
// ---- the real ground. y at a place, or false where it is not known
using Ground = std::function<bool(V2, double&)>;
// how the machine would stand there: its pitch and roll, from the ground under its tyres
template <class G>
inline bool StandAtFn(const G& g, const Pose& s, double& pitch, double& roll) {
    V2 f = Dir(s.h), l = Left(s.h); double rh = s.h - s.g; V2 r = s.p - f * HALF - Dir(rh) * HALF, rl = Left(rh); double y[4];
    if (!g(s.p + l * M.TREAD, y[0]) || !g(s.p - l * M.TREAD, y[1]) || !g(r + rl * M.TREAD, y[2]) || !g(r - rl * M.TREAD, y[3])) return false;
    pitch = atan((y[0] + y[1] - y[2] - y[3]) / (4 * HALF)); roll = std::max(fabs(atan((y[0] - y[1]) / (2 * M.TREAD))), fabs(atan((y[2] - y[3]) / (2 * M.TREAD)))); return true;
}
template <class G> inline double SteepFn(const G& g, const Pose& s) { double p, r; return StandAtFn(g, s, p, r) ? std::max(fabs(p), 1.4 * r) : 0; }
// a heap behind it: backing, would its tail go up onto a pile of dirt? The ground 1.6 m behind its rear axle against the plane it stands
// on now (so a ramp is no heap): more than HEAP_RISE m above it on any of three lines across. (live 18 Dec: it backed up onto spilt dirt)
constexpr double HEAP_RISE = 0.4, HEAP_BACK = 1.6;
// ref: where the backing (or the way search) began. Its plane too, carried on along its heading: once the rear axle is up on the
// heap the machine's own plane tilts with it and would hide the heap (Fable's review)
template <class G> inline bool HeapBehindFn(const G& g, const Pose& s, const Pose* ref = nullptr) {
    double pitch, roll; if (!StandAtFn(g, s, pitch, roll)) return false;
    double rh = s.h - s.g; V2 rf = Dir(rh), rl = Left(rh), r = s.p - Dir(s.h) * HALF - rf * HALF;
    for (double x : {-M.TREAD, 0.0, M.TREAD}) { double ya, yt; if (!g(r + rl * x, ya) || !g(r - rf * HEAP_BACK + rl * x, yt)) continue; if (yt - (ya - tan(pitch) * HEAP_BACK) > HEAP_RISE) return true; }
    if (ref) {
        double p0, r0; if (!StandAtFn(g, *ref, p0, r0)) return false;
        V2 f0 = Dir(ref->h), a0 = ref->p - f0 * (2 * HALF); double y0; if (!g(a0, y0)) return false;   // its rear axle, near enough
        for (double x : {-M.TREAD, 0.0, M.TREAD}) { V2 q = r - rf * HEAP_BACK + rl * x; double yt; if (!g(q, yt)) continue; if (yt - (y0 + tan(p0) * Dot(q - a0, f0)) > HEAP_RISE + 0.1) return true; }
    }
    return false;
}
inline bool HeapBehind(const Ground& g, const Pose& s, const Pose* ref = nullptr) { return g && HeapBehindFn(g, s, ref); }
inline bool StandAt(const Ground& g, const Pose& s, double& pitch, double& roll) { return g && StandAtFn(g, s, pitch, roll); }
inline double Steep(const Ground& g, const Pose& s) { double p, r; return StandAt(g, s, p, r) ? std::max(fabs(p), 1.4 * r) : 0; }   // leaning sideways is worse
// ---- the way there: a search (hybrid A*) over short forward and reverse moves the loader can really make, until a
// place is found from which the run-in predicted by Predict() ends lined up. Either line (side of the truck) will do.
// It works a slice per tick, so the game never waits for it.
struct Step { Pose s; int dir = 1; double g = 0; };
struct Room { V2 a, b; double r = 1e9; bool In(V2 p) const { V2 d = b - a; double l = Dot(d, d), t = l > 1e-6 ? Cl(Dot(p - a, d) / l, 0, 1) : 0; V2 q = p - (a + d * t); return Dot(q, q) < r * r; } };
class Planner {
    struct Node { Pose s; int up, dir; double g, cost; };
    struct Q { double f; int n; bool operator<(const Q& o) const { return f > o.f; } };
    struct Goal { V2 q, lf, ll; };
    std::vector<Node> nodes; std::vector<Q> open; std::vector<uint32_t> seen; std::vector<Line> ln; std::vector<Goal> goals; Slip k; std::vector<BoxFast> obs; Room room; double need = 2, minRun = 2.6, steepMax = 0, leanLeast = 0; std::vector<double> lean; int left = 0; bool busy = false;
    static constexpr double PLAN_G = 33 * DEG, HEAP_COST = 40;   // tighter than this it could not correct any more
    static constexpr int HB = 1 << 17; static constexpr double SEG = 1.0, MARGIN = 0.35;
    uint32_t Key(const Node& n) const { int x = (int)floor((n.s.p.x - nodes[0].s.p.x) / 0.8) + 256, z = (int)floor((n.s.p.z - nodes[0].s.p.z) / 0.8) + 256, h = (int)floor(Wrap(n.s.h) / (15 * DEG)) + 12, g = n.s.g > 12 * DEG ? 2 : n.s.g < -12 * DEG ? 0 : 1; return 1u + ((uint32_t)(x & 511) << 17 | (uint32_t)(z & 511) << 8 | (uint32_t)(h & 31) << 3 | (uint32_t)(n.dir > 0) << 2 | g); }
    bool Put(uint32_t key) { uint32_t i = key * 2654435761u >> 15; for (int c = 0; c < 64; c++, i = (i + 1) & (HB - 1)) { if (seen[i] == key) return false; if (!seen[i]) { seen[i] = key; return true; } } return false; }
    double Guess(const Pose& s) const { double b = 1e9; for (size_t i = 0; i < ln.size(); i++) { double d = Dist(goals[i].q, s.p), h = fabs(Wrap(s.h - ln[i].h)); b = std::min(b, std::max(d, 4.5 * h) + 0.3 * std::min(d, 4.5 * h)); } return 2.0 * b; }
public:
    Ground ground; bool anyLine = false; double steepLim = 17 * DEG;         // where it may go, how steep it may stand there
    bool found = false; int line = 0, looked = 0; End end; std::vector<Step> path; double length = 0;
    bool Busy() const { return busy; } int Left() const { return left; }
    void Start(const Pose& s, const std::vector<Line>& l, const Slip& sl, const std::vector<Box>& o, const Room& rm, double needStraight, double runIn) {
        minRun = std::max(needStraight + 0.6, runIn);
        ln = l; k = sl; room = rm; need = needStraight;
        goals.clear(); goals.reserve(ln.size());
        for (const auto& q : ln) { V2 lf = Dir(q.h), ll = sl::Left(q.h); goals.push_back({q.p - lf * (need + 1.5), lf, ll}); }
        obs.clear(); obs.reserve(o.size());
        Footprint fp = Footprint::From(s, false);
        for (auto& b : o) {
            BoxFast bf(b);
            if (fp.ClearBox(bf, MARGIN + 0.05)) obs.push_back(bf);
            else for (double q : {0.1, 0.2, 0.3, 0.4, 0.6, 0.8}) { BoxFast t = bf; t.hx = std::max(0.1, b.hx - q); t.hz = std::max(0.1, b.hz - q); t.r = t.hx + t.hz; if (fp.ClearBox(t, MARGIN + 0.02)) { obs.push_back(t); break; } }
        }
        steepMax = std::max(steepLim, Steep(ground, s) + 2 * DEG);   // (standing steeper than that already: it may come off there)
        lean.clear(); leanLeast = 1e9; for (size_t i = 0; i < ln.size(); i++) { double m = 0; for (double a = -6; a < 0.1; a += 1) m = std::max(m, Steep(ground, Pose{ln[i].p + goals[i].lf * a, ln[i].h, 0})); lean.push_back(m); leanLeast = std::min(leanLeast, m); }
        nodes.clear(); nodes.reserve(90000); open.clear(); seen.assign(HB, 0); nodes.push_back({s, -1, 0, 0, 0}); open.push_back({Guess(s), 0}); found = false; busy = true; bool picky = false; for (double q : lean) picky = picky || (!anyLine && q > std::max(steepLim + 2 * DEG, leanLeast + 2 * DEG)); left = picky ? 16000 : 30000; looked = 0; path.clear(); length = 0;
    }
    void Work(int n) {
        static const double G[5] = {-PLAN_G, -PLAN_G / 2, 0, PLAN_G / 2, PLAN_G};
        while (busy && n-- > 0) {
            if (open.empty() || left-- <= 0) { busy = false; return; }
            std::pop_heap(open.begin(), open.end()); int at = open.back().n; open.pop_back(); Node c = nodes[at]; looked++;
            for (size_t i = 0; i < ln.size(); i++) {
                V2 dp = c.s.p - ln[i].p;
                double a = Dot(dp, goals[i].lf); if (a > -minRun || a < -16 || fabs(Wrap(c.s.h - ln[i].h)) > 110 * DEG || fabs(Dot(dp, goals[i].ll)) > 9) continue;
                if (!anyLine && lean[i] > std::max(steepLim + 2 * DEG, leanLeast + 2 * DEG)) continue;   // (the other side of the truck is the flatter one)
                End e = Predict(c.s, ln[i], k, obs, need + 0.4, 0.3, MARGIN * 0.8); if (!e.ok) continue;
                found = true; busy = false; line = (int)i; end = e; length = c.cost;
                for (int q = at; q > 0; q = nodes[q].up) path.push_back({nodes[q].s, nodes[q].dir, nodes[q].g}); path.push_back({nodes[0].s, path.empty() ? 1 : path.back().dir, 0}); std::reverse(path.begin(), path.end()); return;
            }
            for (int dir = -1; dir <= 1; dir += 2) for (double g : G) {
                Node m = c; m.up = at; m.dir = dir; m.g = g; bool ok = true;
                for (int q = 0; q < 4 && ok; q++) { Move(m.s, dir * SEG / 4, 1.6, g, k); if ((q & 1) && (!room.In(m.s.p) || !ClearFast(m.s, obs, false, MARGIN))) ok = false; }
                if (!ok) continue;
                double st = Steep(ground, m.s); if (st > steepMax) continue;
                const bool heap = dir < 0 && HeapBehind(ground, m.s, &nodes[0].s);   // backing up onto a pile of dirt: only when there is no other way
                m.cost = c.cost + SEG * (dir < 0 ? 1.1 : 1) + SEG * 3 * Cl((st - 6 * DEG) / (10 * DEG), 0, 1.5) + (c.dir && c.dir != dir ? 5 : 0) + 0.5 * fabs(g - c.g) + (heap ? HEAP_COST : 0);
                if (nodes.size() >= 90000 || !Put(Key(m))) continue;
                nodes.push_back(m); open.push_back({m.cost + Guess(m.s), (int)nodes.size() - 1}); std::push_heap(open.begin(), open.end());
            }
        }
    }
};
// ---- tyre slip: measured only in steady turns, kept within what is physically possible, and used only from the next
// manoeuvre on. So the steering never changes under a running manoeuvre and cannot hunt.
class SlipMeter {
    std::vector<double> f, r; bool df = false, dr = false;
    static void Take(std::vector<double>& v, double& out, double lo, double hi, bool& done) {
        bool first = !done; if (v.size() < (first ? 6u : 20u)) return;
        std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
        double lim = first ? 0.15 : 0.03; out += Cl(Cl(v[v.size() / 2], lo, hi) - out, -lim, lim); v.clear(); done = true;
    }
    double h0 = 0, run = 0, ideal = 0, g0 = 0; bool on = false;
public:
    void Sample(double v, double h, double g) {
        bool steady = fabs(g) > 8 * DEG && fabs(v) > 0.6 && fabs(g - g0) < 1.5 * DEG;
        if (!on || !steady || (run != 0 && run * v < 0)) { on = fabs(g) > 8 * DEG && fabs(v) > 0.6; h0 = h; run = ideal = 0; g0 = g; return; }
        run += v * DT; ideal += v * DT * tan(g / 2) / HALF;
        if (fabs(run) < 0.5) return;
        double q = Wrap(h - h0) / ideal; if (q > 0.3 && q < 1.6) (run > 0 ? f : r).push_back(q);
        on = false;
    }
    void Commit(Slip& s) { Take(f, s.fwd, 0.70, 1.10, df); Take(r, s.rev, 0.80, 1.15, dr); }
};

// ---- what the core sees and gives, once per tick
struct Truck { int id = -1; V2 p; double h = 0, y = 0, kg = 0, onIt = -1; bool ready = false; Box front, rear; int had = -1; double railUp = BED_PIVOT_Y + RAIL_Y, railX = RAIL_X, mid = BED_PIVOT_Z + 0.5 * (BED_BACK + BED_FRONT), shift = 0.35; int want = 0;
    // where over the body the buckets go: in its middle, the first and the last a little apart when it is long enough (the bucket is 3.1 m wide)
    void Body(double front, double back, double lip) { if (front - back < 3.6) back = std::max(front - 3.6, lip + 0.2); mid = 0.5 * (front + back); shift = Cl(0.5 * (front - back - 3.1), 0, 0.35); } };   // had: buckets it has had already, -1 not known; onIt: the kg on it as the game has it, -1 not known (for the log)

struct In {
    V2 org; double y = 0, h = 0, pitch = 0, roll = 0; // the front frame
    double g = 0, v = 0, lift = 0, tilt = 0, kg = 0;  // hinge (left +), speed, arm, bucket load
    double rearY = 0; V2 rearP;                       // the rear frame's origin
    std::vector<Truck> trucks; std::vector<V2> people; std::vector<Box> others;
    std::vector<std::vector<V2>> passing;             // the board's trucks: the lines they will drive in the next seconds (FleetBoardGetPlan)
    // the way the trucks drive in to the load place, their body on it included (FleetBoardLoadWay; without it, from the order's
    // load place): it does not stand on that while it waits. And a truck that stands still because the loader is in its way: how
    // long it has, and where it is to go from there. All empty: it waits where it backed out to, as it always did
    std::vector<V2> way; double wayHalf = 1.5; std::string waiter; double waited = 0; std::vector<V2> waiterWay;
    // keep-out zones drawn on the board's map (FleetBoardKeepOuts): filled with boxes (KeepBoxes), never driven into.
    // Kept apart from `others` (machines: those may move on, and a box it already stands on is let go of the same way)
    std::vector<Box> keep;
};
struct Out { double drive = 0, steer = 0, lift = 0, tilt = 0, brake = 0; bool honk = false; };
struct Site { bool set = false; V2 p; double h = 0, y = 0, slope = 0; double slopeA() const { return atan(slope); } };
struct Cfg { double bucketKg = 5200, truckKg = 0, backOut = 5.5, speed = 2.2, clearance = 0.4, drawBack = 0.5, nearer = 0, side = 0.9, room = 14, truckRange = 45; int buckets = 2;
    // the cycle's time (live, 16 Dec: 100 s a bucket, five minutes a truck of three):
    // fast: on a straight, clear stretch of its way, well before the way's end, it drives this much faster than `speed` (1: never)
    // backFast: backing out of the pile along the lane it came in by, till a few metres before where it stops (m/s; the last metres at 1.8)
    // again: how far before the pile's foot it backs for another bite into the same bucket (room to lower the bucket; backOut for a full one)
    // fullWaiting: with a truck standing ready a bucket this full goes to it; 0.85 (= Core::FULL, full loads, the owner's choice): set lower to trade load for the truck's wait
    // armEarly: the boom starts up this far before the bed on the last straight of the way (it used to stand 2 s before the truck for it)
    double fast = 1.36, backFast = 2.5, again = 3.2, fullWaiting = 0.85, armEarly = 10.5; };
enum St { OFF, TO_DIG, LOWER, PUSH, FILL, CURL, BACK, WAIT, TO_TRUCK, DUMP, LEAVE, CLEAR };
inline const char* Name(St s) { static const char* n[] = {"off", "going to the pile", "lowering the bucket", "pushing in", "filling", "curling", "backing out", "full, waiting for a truck", "going to the truck", "dumping", "leaving the truck", "making way for a truck"}; return n[s]; }
struct Stats { int digs = 0, dumps = 0, replans = 0, gateBack = 0, noseUp = 0, cleared = 0, noWay = 0, offWay = 0; double thinkT = 0;   // noWay: way searches that found none; offWay: left the way it planned; thinkT: s standing still planning
    double kgMin = 1e9, kgMax = 0, kgSum = 0, sideMax = 0, headMax = 0, spill = 0; };

// ---- the trucks' ways (In::way, waiterWay, passing): where the loader must not wait. Free, so the board's simulator can use them too
inline double SegDist(V2 p, V2 a, V2 b) { V2 d = b - a; double l = Dot(d, d), u = l > 1e-9 ? Cl(Dot(p - a, d) / l, 0, 1) : 0; return Dist(p, a + d * u); }
// how far its body (bucket carried) stands from the trucks' ways, their half width taken off: < 0 it stands on one
inline double WayGap(const Pose& s, const In& in) {
    Footprint fp = Footprint::From(s, false); double g = 1e9;
    auto line = [&](const std::vector<V2>& w, double half) {
        for (size_t i = 0; i < w.size(); i++) { if (i + 1 == w.size() && w.size() > 1) break; V2 a = w[i], b = i + 1 < w.size() ? w[i + 1] : w[i];
            if (SegDist(s.p, a, b) > 14) continue; for (int k = 0; k < fp.n; k++) g = std::min(g, SegDist(fp.pts[k], a, b) - half); } };
    line(in.way, in.wayHalf); line(in.waiterWay, in.wayHalf); for (auto& w : in.passing) line(w, 1.5);
    return g;
}
// places beside the pile to wait at, facing it, well clear of every way (2.5 m: it is off them by 1 m before it moves, so it does
// not go to and fro), clear of what stands about, not steep; the nearest first. far: at least 5 m from where it stands and from
// each place in `left` (where it stood when a truck still waited for it)
inline std::vector<Line> ClearSpots(const Site& dig, const Pose& s, const In& in, const std::vector<Box>& obs, const Ground& ground, bool far, const std::vector<V2>& left = {}) {
    std::vector<std::pair<double, Line>> c;
    for (double back : {-5.0, -8.0, -11.0}) for (double off : {0.0, 5.0, -5.0, 8.0, -8.0, 11.0, -11.0, 14.0, -14.0}) {
        Line l{dig.p + Left(dig.h) * off + Dir(dig.h) * back, dig.h}; Pose q{l.p, l.h, 0};
        if (WayGap(q, in) < 2.5 || !Clear(q, obs, false, 0.6) || Steep(ground, q) > 14 * DEG) continue;
        const double d = Dist(q.p, s.p); if (d < 2.0 || (far && d < 5.0)) continue;
        bool again = false; for (V2 p : left) if (far && Dist(q.p, p) < 5.0) again = true; if (again) continue;
        // (moving for a truck that waits: away from it too, it comes from there)
        c.push_back({d + 0.3 * fabs(off) - 0.2 * back - (far && !in.waiterWay.empty() ? Dist(q.p, in.waiterWay[0]) : 0), l});
    }
    std::sort(c.begin(), c.end(), [](const std::pair<double, Line>& a, const std::pair<double, Line>& b) { return a.first < b.first; });
    std::vector<Line> out; for (size_t i = 0; i < c.size() && i < 3; i++) out.push_back(c[i].second); return out;
}

// whether to move off the trucks' way now, and where to (MakeWay in Core; the board's simulator's stand-in loader too)
struct WayKeeper {
    double cool = 0, look = 0, yieldAt = 0; std::string yieldSaid; std::vector<V2> left;   // cool: not again before then
    // full, no truck to load: it stands on a truck's way (the way in to the load place, a truck's plan through here), or a truck has
    // stood waiting for it for 10 s: off to a place beside the pile clear of all of them (up to three to choose from; none: it stays).
    // say: a line for the log, or ""
    template <class ObsFn> std::vector<Line> Decide(double t, const In& in, const Pose& s, const Site& dig, ObsFn obs, const Ground& ground, std::string& say, bool& asked) {
        say.clear(); asked = false;
        if (t < cool || t < look || (in.way.empty() && in.waiterWay.empty() && in.passing.empty() && in.waited <= 0)) return {};
        look = t + 0.5;
        // a truck has stood 10 s for it: it moves, and once more each time that truck still waits 10 s after it moved (somewhere else
        // again: off what it knows of the truck's way, and away from where it stood before); said once
        const bool fresh = in.waiter != yieldSaid || fabs(t - in.waited - yieldAt) > 3;   // (a new wait, not the one it moved for)
        if (fresh && in.waited > 0) left.clear();
        asked = in.waited > 10 && !in.waiter.empty() && (fresh || t > cool + 10);
        const double gap = WayGap(s, in);
        if (gap >= 1.0 && !asked) return {};
        if (asked) left.push_back(s.p);
        std::vector<Line> to = ClearSpots(dig, s, in, obs(), ground, asked, left);   // (asked: it moves for sure, even where it thinks it is clear)
        char b[200];
        if (asked) { yieldSaid = in.waiter; yieldAt = t - in.waited; }
        if (to.empty()) { cool = t + 20; if (gap < 1.0) snprintf(b, sizeof b, "stands on the trucks' way (%.1f m), but finds no place beside the pile clear of it", -gap); else snprintf(b, sizeof b, "%s waits for it, but it finds no other place beside the pile to wait at", in.waiter.c_str()); say = b; return to; }
        if (asked && fresh) snprintf(b, sizeof b, "%s has stood %.0f s waiting for it, and it waits for a truck: it moves clear", in.waiter.c_str(), in.waited);
        else if (asked) snprintf(b, sizeof b, "%s still waits for it: it moves clear again", in.waiter.c_str());
        else snprintf(b, sizeof b, "stands %s the trucks' way in: moves %.0f m clear of it", gap < 0 ? "on" : "close to", Dist(to[0].p, s.p));
        say = b; return to;
    }
};

class Core {
public:
    bool onGrade = false;   // the edge holds the dig place's plane (cutting a slice at most SLICE under the ground a pass), never follows a dip
    static constexpr double SLICE = 0.15;
    Cfg cfg; Site dig; Slip slip; Stats st; void (*log)(const char*) = nullptr; void (*toast)(const char*) = nullptr;
    St state = OFF; std::string why; bool held = false; Ground ground;   // ground: the surface as it is now; without it the dig place's plane has to do
    double curlFrac = 0.55;
    double planMs = 1.5;   // wall-clock cap on the way search per tick (the game's frame); 0: none, by places looked at only (tests)
    int lane = 0, doneTruck = -1, loadTruck = -1, bucketsIn = 0;
    // The face goes back as it is dug (live, Dec: the dig place moved on into the face by hand, again and again, the loader
    // driving further each bucket). Once the pile's foot has stood more than ADV_AT m on along the line at each of the last three
    // digs, the dig place follows it along its own line, to KEEP m short of the nearest face it knows (its run-in, ENTRY m
    // before the place, stays straight on level ground). Forward only: spilled back toward the loader it stays where it is (the
    // owner's rule: the only move the dig place makes by itself is on along its own line, into the face). No more than ADV_ALL m
    // on from where it was set: past that the foot goes on receding, and in the end it says there is nothing along the line (the
    // board asks the user to move the dig place). mayAdvance: asked first (the board, which owns the place, moves it there too and
    // answers true; false: it stays). follow false: never (tests: as it was). advanced: m it has moved on since Start
    bool follow = true; std::function<bool(double)> mayAdvance; double advanced = 0;
    static constexpr double ADV_AT = 3.0, KEEP = 1.0, ADV_MAX = 8.0, ADV_ALL = 8.0;   // ADV_ALL: m on in all from where it was set (the load spot stays: further on, the trips to the truck grow and the way back from it gets tight)

    // the bucket is over a truck (or close to it): it may not come down here
    bool OverTruck(const In& in) const {
        if (in.lift < -20 * DEG) return false; V2 lip = in.org + Dir(in.h) * LipZ(in.lift, in.tilt);
        for (auto& k : in.trucks) if (Inside(k.front, lip, 2.2) || Inside(k.rear, lip, 2.2)) return true; return false;
    }
    // standing still: bucket carried, or kept where it is over a truck. Used while it is told to wait.
    Out Stand(const In& in) { Out o; Brake(in, o); if (!OverTruck(in)) Carry(in, o); St was = state; if (state == OFF) state = WAIT; Pose s{in.org + Dir(in.h) * AXLE_Z, in.h, in.g}; Safety(in, s, o); state = was; o.drive = 0; return o; }
    static bool Carried(const In& in) { return in.lift < -28 * DEG && in.tilt > 36 * DEG; }
    bool WaitsForRoom() const { return boxed > 0 && leg == THINK; }
    bool Start(const In& in) {
        if (!dig.set) { Say("Set the dig place first"); return false; }
        st = Stats(); why.clear(); heapSaid = false; contactKnown = false; footN = 0; advanced = 0; for (auto& l : lanes) l = Lane(); doneTruck = loadTruck = -1; bucketsIn = 0; emptyN = 0; nB = 0; tryN = 0; held = false; holdT = 0; stuck = 0; iv = 0; honkT = 0; more = 0; noWay = 0;
        leg = THINK; thinking = false; boxed = 0; rest0 = 0; freed = 0; tried.clear(); loose[0] = loose[1] = 0; escN = 0; failedAt.clear(); keeper = WayKeeper();
        if (OverTruck(in)) { Pose s{in.org + Dir(in.h) * AXLE_Z, in.h, in.g}; line = {s.p, in.h}; dumpLift = in.lift; Go(LEAVE, "starting with the bucket over a truck"); } else
        if (in.kg > 0.5 * cfg.bucketKg) Go(BACKED(in) ? WAIT : BACK, "starting with a full bucket"); else { PickLane(); Go(TO_DIG, "start"); NewDrive(); }
        return true;
    }
    // FULL: a bucket this full goes to the truck; short of that, another bite, MAXB bites at most (then half full will do). LOW: a bite
    // that brings less than this share (or half the room there was) is a light one; EMPTY_MAX of them in a row: no material here
    static constexpr double FULL = 0.85, LOW = 0.15; static constexpr int MAXB = 4, EMPTY_MAX = 5;
    int emptyN = 0, nB = 0;                               // light bites in a row, whatever lane; bites into this bucket
    void Stop(const char* w) { if (state != OFF) { why = w; Go(OFF, w); } }
    // the place, from where the loader stands: bucket at the pile's foot, facing in
    static Site Mark(const In& in) {
        Site s; s.set = true; s.p = in.org + Dir(in.h) * AXLE_Z; s.h = in.h;
        double yf = in.y + GROUND_Y * cos(in.pitch) + AXLE_Z * sin(in.pitch), yr = in.rearY + GROUND_Y;
        double d = Dot(s.p - in.rearP, Dir(in.h)); s.y = yf; s.slope = d > 1 ? Cl((yf - yr) / d, -0.12, 0.12) : 0; return s;
    }
    Line DigLine(double end) const { double off = LaneOff(lane); return {dig.p + Left(dig.h) * off + Dir(dig.h) * end, dig.h}; }

    Out Tick(const In& in) {
        Out o; if (state == OFF) return o;
        t += DT; Pose s{in.org + Dir(in.h) * AXLE_Z, in.h, in.g}; here = s; meter.Sample(in.v, in.h, in.g);
        bool lean = fabs(in.roll) > 22 * DEG || fabs(in.pitch) > 29 * DEG; steepT = lean ? steepT + DT : 0;   // a bump is over in a moment
        if (fabs(in.roll) > 30 * DEG || fabs(in.pitch) > 38 * DEG || steepT > (leg == ESC && (state == TO_DIG || state == TO_TRUCK) ? 4.0 : 0.6)) {
            steepT = 0; bool far = fabs(in.roll) > 30 * DEG || fabs(in.pitch) > 38 * DEG;
            bool atPile = state == LOWER || state == PUSH || state == FILL, rolls = state == TO_DIG || state == TO_TRUCK;
            if (!far && state == CLEAR) { Log("leans %.0f deg forward, %.0f sideways making way: waits here", in.pitch / DEG, in.roll / DEG); keeper.cool = t + 30; Go(WAIT, "too steep there"); }
            else if (!far && !atPile && !rolls) {}             // backing out, or standing: that is the way off it
            else if (!far && atPile && ++steepN <= 6) {
                Log("leans %.0f deg forward, %.0f sideways at the pile: out again, and beside there", in.pitch / DEG, in.roll / DEG); lanes[lane].lean = true;
                if (in.kg > 0.5 * cfg.bucketKg) { Go(CURL, "takes what it has"); bite = 3; } else { PickLane(); bite = 2; more = 1; Go(BACK, "tries it beside there"); }
            } else {
            if (far || leg == ESC || ++steepN > 6) { Fail("too steep here"); o.brake = 1; return o; }
            Log("leans %.0f deg forward, %.0f sideways: goes back the way it came and looks for another way", in.pitch / DEG, in.roll / DEG);
            escDir = lastDir > 0 ? -1 : 1; escG = 0; escTo = 3; escFrom = s.p; escT = t; escId = 99; leg = ESC; } }
        if (fabs(in.v) > 0.15) lastDir = in.v > 0 ? 1 : -1;
        switch (state) {
        case TO_DIG: {
            Carry(in, o); Line l = DigLine(-ENTRY);
            std::vector<Line> both{l}; int r = Drive(in, s, both, Obstacles(in, s), 1.0, o, false); if (r == 1) { Go(LOWER, "on the dig line"); noWay = 0; freed = 0; kgIn = in.kg; }
            else if (r < 0) { if (++noWay > 3) Fail("cannot get lined up with the pile"); else NewDrive(); } break; }
        case LOWER: {                                     // roll on slowly while the edge comes down, touching nothing yet
            // Down is where the ground is, not where a plane on paper is: a pit floor has ruts and humps half a metre high. So the
            // edge goes to the real surface under it, and when it lies on something and goes no lower, that is down too.
            double a = Along(DigLine(0), s.p), over = LevelUnder(in, s) - Grade(s, LipZ(in.lift, in.tilt) - AXLE_Z); shift = onGrade ? Cl(over - SLICE, 0, 3.0) : Cl(over, -0.6, 1.2);
            Edge(in, s, o, shift + 0.04, -7 * DEG); double e = EdgeErr(in, s, shift + 0.04);
            bool asked = o.lift < -0.3 || o.tilt < -0.3, moves = fabs(in.lift - armL) > 0.05 * DEG || fabs(in.tilt - armT) > 0.1 * DEG;
            if (tick2++ % 6 == 0) { rests = asked && !moves && in.tilt < 8 * DEG ? rests + 1 : 0; armL = in.lift; armT = in.tilt; }
            bool flat = in.tilt < 6 * DEG, lies = rests >= 4 && flat, down = fabs(e) < 0.10 && flat && fabs(in.tilt - edgeTilt) < 5 * DEG;
            Track(in, s, o); Speed(in, down ? 1.0 : a < -1.5 ? 0.6 : 0, o);
            if (down || lies || (T() > 6 && flat && e > -0.35)) {
                if (!down) { shift = onGrade ? Cl(shift - e, 0, 3.0) : Cl(shift - e, -0.6, 1.2); Log("the bucket lies on the ground %+.2f m from the grade: digs from there", shift); }
                Go(PUSH, "bucket on the ground"); touch = 0; touched = false; rise = 0; best = in.kg; grow = t; noseMax = 0; lowN = 0; cutAt = a; kgIn = in.kg; vTop = 0; pushFar = 0; pushStall = false; pushKgEnd = in.kg; }
            else if (T() > 9) {                           // it hangs: off again and at it from a little further back, then beside there
                Log("the bucket stays %.2f m over the ground (boom %.0f, bucket %.0f, nose %.0f deg)", -e, in.lift / DEG, in.tilt / DEG, in.pitch / DEG);
                if (++lowN > 4) Fail("the bucket does not get down to the ground"); else { if (lowN == 2 || lowN == 4) lane = (lane + 1) % 3; bite = 2; more = 1.0 * lowN; Go(BACK, "tries it again"); } } break; }
        case PUSH: {
            double a = Along(DigLine(0), s.p); double nose = in.pitch - Lie(s);
            // from the height it came down at to the grade: gently, as a blade goes in, never with a jump. Over a dip it stays at the grade.
            // (on grade it holds the slice it came down at: level with the grade, or one slice under the ground over it)
            if (!onGrade) { double ds = std::max(0.0, a - cutAt); cutAt = std::max(cutAt, a); shift += Cl(-shift, -0.16 * ds, 0.16 * ds); }
            Nose(nose); if (nose > 2.2 * DEG) rise = std::min(0.45, rise + 0.35 * DT); else rise = std::max(0.0, rise - 0.08 * DT);
            Edge(in, s, o, 0.03 + rise + shift - (onGrade ? 0 : lanes[lane].deep), -7 * DEG); Track(in, s, o);
            // the face: where material starts to come in, or where it slows against something having been well under way. (Not merely
            // slow: it starts the push nearly standing, and with what an earlier bite left in the bucket that once read as the face, 9 m
            // short of it.) Where the face is, only a bite that brought something says (in CURL)
            vTop = std::max(vTop, in.v);
            if (!touched && (in.kg - kgIn > 250 || (T() > 0.8 && vTop > 0.8 && in.v < 0.4))) { touched = true; touch = a; }
            bool known = contactKnown && a < contact - 2.0; Speed(in, known ? 1.8 : 1.4, o); if (touched) { o.drive = 0.75; o.brake = 0; }
            if (nose > 5 * DEG) o.drive = std::min(o.drive, 0.35);
            stall = touched && in.v < 0.15 ? stall + DT : 0;
            // how far past the face: 2.2 m, and on while the bucket still fills as it goes (a thin bed of ore on a bench, live 16 Dec: 1.3 to
            // 1.5 t a bite of a 5.2 t bucket, three bites a bucket; every bite is a back-out and a lowering more). On at most to 6 m
            if (touched && a - pushA >= 0.6) { pushGain = in.kg - pushKg; pushA = a; pushKg = in.kg; }
            if (!touched) { pushA = a; pushKg = in.kg; pushGain = 1e9; }
            const double reach = 2.2 + (lanes[lane].poor ? 1.2 : 0), far = touched ? a - touch : 0;
            const bool fills = pushGain >= 150 && nose < 4 * DEG && far < PUSH_MAX;
            // a pile's face slows it as the bucket fills, and the curl does the rest there (curlFrac). On a bed it goes on at speed with
            // the bucket filling as it goes: there it pushes on till the bucket is nearly full (the curl adds little to a bed)
            const bool bedFills = fills && touched && in.v > 0.5 && in.kg < BED_FILL * cfg.bucketKg;
            const bool half = in.kg > kgIn + curlFrac * (cfg.bucketKg - kgIn) && !bedFills;
            if (half || stall > 0.35 || (touched && far > reach && !fills)) { if (far > reach + 0.3) Log("pushed %.1f m into it, %.0f kg in", far, in.kg);
                pushFar = far; pushStall = stall > 0.35; pushKgEnd = in.kg; Go(FILL, "material in"); best = in.kg; grow = t; }
            else if (a > 9 && (!touched || far > PUSH_MAX + 0.5)) Fail("no material found along the dig line");
            else if (T() > 25) { char b[160]; snprintf(b, sizeof b, "gets nowhere into the pile in lane %d (%.0f kg in the bucket)", lane, in.kg);
                if (Poor(b, "it does not get into the pile: move the dig place")) { o.brake = 1; return o; } Go(BACK, "gets nowhere, tries it again"); } break; }
        case FILL: {                                      // boom up and bucket in together, the pile's answer decides how fast
            double nose = in.pitch - Lie(s); Nose(nose); Track(in, s, o);
            if (in.kg > best + 40) { best = in.kg; grow = t; }
            double full = in.kg / cfg.bucketKg; bool st0 = in.v < 0.15;
            o.drive = full > 0.95 ? 0.25 : 0.7; o.tilt = st0 ? 0.7 : 0.30 + 0.3 * Cl(full, 0, 1); o.lift = st0 ? 0.55 : 0.25;
            if (nose > 2.5 * DEG) { o.drive = std::min(o.drive, 0.3); o.lift = 0.5; }
            if (nose < -6 * DEG) o.lift = 0;              // it pries the rear off the ground: let the curl do it
            if (in.tilt > 34 * DEG || full > 1.03 || t - grow > 1.6 || T() > 9) Go(CURL, "rolled in"); break; }
        case CURL:
            Track(in, s, o); o.drive = 0; o.brake = fabs(in.v) > 0.1 ? 0.5 : 0; o.tilt = 1; o.lift = LipLow(in) ? 0.6 : 0;
            if (in.tilt > M.FULL_TILT && T() > 0.4 || T() > 4) {
                // it goes to the truck full: a bucket short of that gets another bite (what is in it stays in), up to MAXB bites.
                // A bite that brought next to nothing for the room there was: not that lane again soon, another one, pushed further
                // in; and when it keeps coming up empty whatever lane it takes, it asks for another dig place
                const double frac = in.kg / cfg.bucketKg, gain = (in.kg - kgIn) / cfg.bucketKg, room = 1 - kgIn / cfg.bucketKg;
                const bool poor = gain < std::min(LOW, 0.5 * room); nB++;
                // a bite that came in thin but did come in (a bed of ore on the floor: the edge rode over it, 10 cm of it a bite): the next one
                // there cuts deeper, 10 cm at a time to 30 cm; one that fills well eases off again
                // (by the first bite of a bucket: a long push, the front staying down, and the bucket still short: deeper; a stall, the front
                // coming up, or a bucket full in well under the whole way: shallower again)
                if (touched && !onGrade && kgIn < 0.2 * cfg.bucketKg) { Lane& L = lanes[lane]; const double was = L.deep, perM = (pushKgEnd - kgIn) / std::max(0.5, pushFar);
                    if (pushStall || noseMax > 6 * DEG || (frac >= FULL && pushFar < 0.6 * PUSH_MAX)) L.deep = std::max(0.0, L.deep - DEEP_STEP);
                    else if (pushFar > 4.0 && frac < FULL && gain > 0.05 && noseMax < 4 * DEG) L.deep = std::min(DEEP_MAX, L.deep + DEEP_STEP);
                    if (L.deep != was) Log("lane %d: %.0f kg that bite, %.0f kg a metre over %.1f m: cuts %.0f cm under the ground next", lane, in.kg - kgIn, perM, pushFar, L.deep * 100); }
                if (!poor && touched) { contact = touch; contactKnown = true; lanes[lane].at = touch; lanes[lane].known = true; }   // a bite that brought something: the face is there
                // (a truck stands ready and waits: a bucket three quarters full goes to it; with none there is time for another bite)
                const double full = Waiting(in, s) ? std::min(FULL, cfg.fullWaiting) : FULL;
                const bool take = bite == 3 || frac >= full || (nB >= MAXB && frac >= 0.5);   // (bite 3: too steep there, it takes what it has)
                if (!take && poor) {
                    char b[160]; snprintf(b, sizeof b, "light bite: %.0f kg from lane %d (%.0f in the bucket, of %.0f)", in.kg - kgIn, lane, in.kg, cfg.bucketKg);
                    if (Poor(b, "the bucket comes up empty: move the dig place")) { o.brake = 1; return o; }
                    Go(BACK, "next to nothing in the bucket, tries another lane"); break;
                } else if (!take) {
                    emptyN = 0; Log("not full yet: %.0f of %.0f kg after bite %d (this one %.0f kg), lane %d: once more", in.kg, cfg.bucketKg, nB, in.kg - kgIn, lane);
                    bite = 1; Go(BACK, "not full yet, once more"); break;
                }
                {
                    if (!poor) emptyN = 0;   // (a bucket made up of scrapings from lane after lane does not say the pile is good)
                    steepN = 0; st.digs++; st.kgMin = std::min(st.kgMin, in.kg); st.kgMax = std::max(st.kgMax, in.kg); st.kgSum += in.kg; if (noseMax > 10 * DEG) st.noseUp++;
                    lanes[lane].kg = in.kg; lanes[lane].n = ++digN; bite = 0; if (nB > 1) Log("full after %d bites", nB); nB = 0;
                    double f = in.kg / cfg.bucketKg; if (f < 0.92) curlFrac = std::min(0.80, curlFrac + 0.04); else if (f > 1.08) curlFrac = std::max(0.35, curlFrac - 0.04);
                    Log("dig %d: %.0f kg, lane %d, foot at %+.1f m, nose %.1f deg, curls at %.0f%% next", st.digs, in.kg, lane, contact, noseMax / DEG, curlFrac * 100);
                    FollowFace();
                    Go(BACK, "full");
                }
            }
            break;
        case BACK: {
            Line l = DigLine(0); double a = Along(l, s.p);
            double bg = BackAlong(s, l, slip.rev, 0.5); o.steer = Steer(bg);   // reversing: same line
            // for another bite into the same bucket: only as far as it takes to get the bucket down again before the foot
            double stop = std::min(contactKnown ? contact : 0.0, 0.0) - (bite == 1 ? std::min(cfg.again, cfg.backOut) : cfg.backOut) - more;
            // faster on the lane it has just come in by, straight on it and with metres to go; the first and the last of it as ever
            const bool quick = T() > 1.0 && a - stop > 3.5 && fabs(bg) < 6 * DEG && fabs(in.g) < 6 * DEG && fabs(Side(l, s.p)) < 0.4;
            Speed(in, quick ? -std::max(1.8, cfg.backFast) : -1.8, o); if (T() > 0.7) Carry(in, o); else { o.tilt = 1; o.lift = 0.5; }
            bool blocked = !BackClear(in, s, bg) || Hits(s, in.v, -1, bg, Obstacles(in, s)); if (blocked) { Brake(in, o); o.steer = Steer(in.g); }
            if (a < stop || T() > 25 || (blocked && fabs(in.v) < 0.05 && T() > 2 && (a < -2 || T() > 12 || heapStop))) { if (bite == 1) { Go(LOWER, "another bite"); kgIn = in.kg; } else if (bite == 2) { bite = 0; Go(TO_DIG, "lines up again"); NewDrive(); } else Go(WAIT, "clear of the pile"); more = 0; } break; }
        case WAIT: {
            Carry(in, o); Brake(in, o); const Truck* k = Pick(in, s);
            if (k && T() > 0.3) { if (k->id != loadTruck) { loadTruck = k->id; bucketsIn = 0; } if (k->had >= 0) bucketsIn = k->had; if (Aim(*k, s, in)) { Go(TO_TRUCK, "a truck is ready"); NewDrive(); } }
            else if (!k && T() > 0.5 && fabs(in.v) < 0.1) MakeWay(in, s);   // no truck to load: is it standing where one has to come?
            break; }
        case CLEAR: {                                     // out of the trucks' way, to a place beside the pile that none of them needs
            Carry(in, o); const Truck* k = Pick(in, s);
            if (k) { Brake(in, o); if (fabs(in.v) < 0.1) Go(WAIT, "a truck is ready"); break; }
            int r = T() > 60 ? -1 : Drive(in, s, clears, Obstacles(in, s), 1.0, o, false);
            if (r == 1) { st.cleared++; keeper.cool = t + 15; Go(WAIT, "out of the trucks' way"); }
            else if (r < 0) { Log("finds no way to a place clear of the trucks: waits where it is"); Brake(in, o); keeper.cool = t + 30; Go(WAIT, "no way clear"); }
            break; }
        case TO_TRUCK: {
            const Truck* k = Find(in, loadTruck); if (!k || !k->ready) { if (++gone > 60) { gone = 0; Go(Along(line, s.p) > -3.5 ? LEAVE : WAIT, "the truck moved"); } Brake(in, o); break; } gone = 0;
            double a = Along(line, s.p); std::vector<Box> obs = Obstacles(in, s);
            bool run = leg == FWD, beside = Dist2(s.p, line.p) < 3.4 * 3.4; Pose3(a > -6 && a < 1 && fabs(Side(line, s.p)) < 1.5 ? in.y : ThereY(*k), *k);
            // (and on the last straight of the way before the run-in, in line with the bed already: up as it comes, not standing before the truck for it)
            const bool coming = leg == WAY && lastFwd && a < 0 && a > -cfg.armEarly && fabs(Side(line, s.p)) < 1.5 && fabs(Wrap(s.h - line.h)) < 12 * DEG && fabs(in.g) < 12 * DEG;
            if ((run && a > -std::max(7.5, cfg.armEarly) - M.RUN) || coming || (beside && in.lift > 0)) ArmTo(in, dumpLift, M.FULL_TILT, o); else Carry(in, o);
            bool up = in.lift > dumpLift - 2.5 * DEG;
            hold = leg == FWD && !up ? -3.2 - M.RUN : 0;          // not past here before the bucket is over the rail's height
            int r = Drive(in, s, sides, obs, 2.0, o, true);
            if (r == 1) { double e = Side(line, s.p), h = Wrap(s.h - line.h); st.sideMax = std::max(st.sideMax, fabs(e)); st.headMax = std::max(st.headMax, fabs(h));
                Log("at the bed: %.2f m along it, %.1f deg off square, %d re-plans", e, h / DEG, legs); kg0 = in.kg; bed0 = k->kg; on0 = k->onIt; shake = 0; drawn = 0; drawV = false; dumpG = in.g; noWay = 0; Go(DUMP, "over the bed"); low = in.kg; grow = t; }
            else if (r < 0) { if (++noWay > 3) Fail("no clear way to the truck: give it more room"); else { more = 3.0 * noWay; Go(BACK, "no way from here: backs off and looks again"); } } break; }
        case DUMP: {
            Brake(in, o); ArmHold(in, dumpLift, o); const Truck* k = Find(in, loadTruck);
            // the hinge stays as it came: let go it straightens where it stands, and the front half with the bucket swings along the body
            // (live, 24 Dec: 0.1 deg off square when it stopped, 5.8 while it tipped; the bucket 0.8 m behind the body's middle, not 0.45)
            o.steer = Steer(dumpG);
            // not ready: hold the bucket back. Given up only when that lasts two seconds (a bucket landing settles the truck,
            // and it is "still" again a second later), not at the first such tick once three seconds have gone
            if (!k || !k->ready) { o.tilt = 1; if (!k || ++gone > 120) { gone = 0; Go(LEAVE, "the truck moved while dumping"); } break; } gone = 0;
            if (in.kg < low - 25) { low = in.kg; grow = t; }
            bool out = in.tilt < dumpTilt + 3 * DEG;
            // leaning, the bucket's lower end comes down on the rail before it is tipped out: hold it just over that and let it run
            if (LipWorld(in) - 1.5 * fabs(sin(in.roll)) < RailWorld(*k) + 0.12 && in.tilt < -25 * DEG && T() < 6) out = true;
            if (shakeT > 0) { shakeT -= DT; o.tilt = 1; } else o.tilt = out ? 0 : -0.8;
            if (!out && shakeT <= 0) grow = t;
            // On a heaped truck the last of this one stays in: the lip has come down into the heap. A shake there digs
            // into the heap and throws it over the far rail (live, 24 Dec: 35 kg lost of the first 4.4 t of a third bucket, 450 kg by its
            // three shakes, all of it on the far side; it piled up there under the wheels of the next trucks). So it lifts
            // and draws back over the near half, which is still low, and the rest runs out there; the lip stays well inside the near rail
            const double in0 = k->railX - DRAW_IN + Across(in, *k), back = Dist(here.p, drawAt);   // how much nearer the lip may come
            if (drawV) {
                ArmHold(in, std::min(dumpLift + 5 * DEG, LIFT_MAX), o); o.tilt = out ? 0 : -0.8; drawn = back;
                if (in.kg < 80 || back >= cfg.drawBack || in0 < 0.03 || t - drawT > 4 || !BackClear(in, s, dumpG)) { drawV = false; grow = t; } else Speed(in, -0.35, o);
                break; }
            if (Heaped(*k) && drawn == 0 && shake == 0 && out && in.kg >= 150 && t - grow > 0.5 && std::min(in0, cfg.drawBack) > 0.15 && BackClear(in, s, dumpG)) { Log("%.0f kg left in the bucket over the heap: draws back a little", in.kg); drawV = true; drawT = t; drawAt = here.p; break; }
            if (drawn > 0) ArmHold(in, std::min(dumpLift + 5 * DEG, LIFT_MAX), o);
            if (in.kg < 80 || (out && t - grow > 0.8)) {
                if (in.kg >= (drawn > 0.1 ? 0.1 * cfg.bucketKg : 150) && shake < (M.mod && Heaped(*k) ? 0 : 3)) { shake++; shakeT = 0.3; grow = t; }   // (drawn back, a little left goes back to the pile with it)
                else { double put = kg0 - in.kg, got = k->kg - bed0; st.dumps++; bucketsIn++; st.spill += std::max(0.0, put - got);
                    if (on0 >= 0 && k->onIt >= 0) Log("dump %d: %.0f kg out, %.0f kg of it on the truck, %.0f kg beside it, bucket %d of this truck, %d shakes, drew back %.2f m", st.dumps, put, k->onIt - on0, put - (k->onIt - on0), bucketsIn, shake, drawn);
                    else Log("dump %d: %.0f kg out, bucket %d of this truck, %d shakes, drew back %.2f m", st.dumps, put, bucketsIn, shake, drawn);
                    if (bucketsIn >= Wants(*k) || (cfg.truckKg > 0 && k->kg > cfg.truckKg)) { doneTruck = k->id; loadTruck = -1; honkT = 0.01; }
                    Go(LEAVE, "empty"); }
            }
            break; }
        case LEAVE: {
            double a = Along(line, s.p);
            double bg = BackAlong(s, line, slip.rev, 0.35);
            // The hinge responds before reverse drive picks up. If the initial
            // swing would clip the truck, hold the hinge until the nose clears.
            if (a > -0.6 && !holdHinge) {
                Pose swing = s;
                Swing(swing, Cl(bg - s.g, -4 * DEG, 4 * DEG));
                for (const auto& truck : in.trucks) {
                    if (!ClearBox(swing, truck.front, true, 0.01) || !ClearBox(swing, truck.rear, true, 0.01)) {
                        holdHinge = true;
                        break;
                    }
                }
            }
            if (holdHinge && a > -0.6) bg = s.g;
            o.steer = Steer(bg); Speed(in, -1.6, o);
            bool blocked = !BackClear(in, s, bg); if (blocked) Brake(in, o);
            if (a < -3.4 - M.RUN) Carry(in, o); else ArmTo(in, dumpLift, 30 * DEG, o);
            if (honkT > 0 && a < -2.6 - M.RUN) { o.honk = true; honkT = 0; }
            if (a < -5.8 - M.RUN || T() > 18 || (blocked && fabs(in.v) < 0.05 && T() > 2 && (a < -3.6 - M.RUN || (heapStop && a < -1.5)))) { if (honkT > 0) { o.honk = true; honkT = 0; } bool full = in.kg > 0.5 * cfg.bucketKg; if (full) Go(WAIT, "still loaded"); else { PickLane(); Go(TO_DIG, "back to the pile"); NewDrive(); } } break; }
        default: break;
        }
        Safety(in, s, o); return o;
    }
    // where along the body bucket i of n goes, 1 its front, -1 its back. The last of three or more, the one on top of the heap, goes in the
    // middle: at the back the bucket's edge is only 0.15 m from the body's end
    static double Place(int i, int n) { if (n < 2 || (n > 2 && i >= n - 1)) return 0; const int m = n > 2 ? n - 1 : n; return 1 - 2.0 * Cl(double(i) / (m - 1), 0, 1); }
    Line line; std::vector<Line> sides; double standoff = 3; int legs = 0; bool aligned = false;
    // the way it drives now, its front axle's points from here on (none while it digs, turns to the pile or stands): for the board
    void Planned(std::vector<V2>& out) const { out.clear(); if (leg != WAY) return; for (size_t i = at; i < pl.path.size() && out.size() < 48; i++) out.push_back(pl.path[i].s.p); }
private:
    static constexpr double ENTRY = 4.2;                  // the dig line's straight part starts this far before the place
    static constexpr double RUNIN = 3.7;                  // where the bucket must be up by, before the truck
    enum Leg { THINK, WAY, FWD, ESC };
    struct Lane { bool known = false, lean = false; double at = 0, kg = 0, deep = 0; int n = 0, poor = 0; } lanes[3];   // deep: how far under the ground the edge cuts there (light bites: deeper)   // poor: buckets it came up (nearly) empty from there
    SlipMeter meter; Planner pl; Leg leg = THINK; size_t at = 0; double hold = 0, t = 0, t0 = 0, iv = 0, holdT = 0, stuck = 0, dumpLift = 0.7, dumpTilt = TILT_MIN, low = 0;
    double steepT = 0, shift = 0, armL = 0, armT = 0, cutAt = 0; int steepN = 0, lastDir = 1, rests = 0, lowN = 0; unsigned tick2 = 0;
    // a bed of ore on the floor (not a pile): pushes on up to PUSH_MAX m past where it came in while the bucket fills, till BED_FILL of
    // it. One that went far (over 4 m) and still left the bucket short: the next bite there cuts DEEP_STEP deeper, to DEEP_MAX under the
    // ground (with a load in, the bucket tipped no further than -8 deg, it reaches some 4 cm under it whatever is asked)
    static constexpr double PUSH_MAX = 9.0, BED_FILL = 0.92, DEEP_STEP = 0.05, DEEP_MAX = 0.10;
    double pushA = 0, pushKg = 0, pushGain = 1e9, pushFar = 0, pushKgEnd = 0; bool pushStall = false; double edgeTilt = 0, edgeLift = 0, rise = 0, best = 0, grow = 0, noseMax = 0, touch = 0, contact = 0, stall = 0, kg0 = 0, bed0 = 0, on0 = -1, dumpG = 0, drawn = 0, drawT = 0, shakeT = 0, honkT = 0; bool touched = false, contactKnown = false, holdHinge = false, drawV = false; V2 drawAt;
    double more = 0, kgIn = 0, vTop = 0; int noWay = 0;   // kgIn: in the bucket already as this bite went in
    // a lane that gave (next to) nothing: not that one again soon, and the next one pushed further in. So many in a row whatever the
    // lane: there is nothing to dig here, it stops and says so (on the board). True: it has stopped
    bool Poor(const char* what, const char* stop) {
        lanes[lane].poor++; emptyN++; Log("%s, %d in a row: %s", what, emptyN, emptyN >= EMPTY_MAX ? "gives up here" : "tries another lane");
        if (emptyN >= EMPTY_MAX) { Fail(stop); return true; }
        PickLane(); bite = 2; more = 1; return false;
    }
    int tryN = 0, gone = 0, bite = 0, digN = 0, shake = 0, tick = 0, bad = 0;
    double feet[3] = {0, 0, 0}; int footN = 0;   // the pile's foot at the last digs
    // after a dig that filled the bucket: does the dig place follow the face (see ADV_AT)?
    void FollowFace() {
        if (!follow || !contactKnown) return;
        feet[footN % 3] = contact; if (++footN < 3) return;
        double lo = std::min({feet[0], feet[1], feet[2]}), near = lo;
        for (auto& L : lanes) if (L.known && !L.poor) near = std::min(near, L.at);   // (no lane may end up with its face behind the place)
        double by = 0;
        if (near > ADV_AT) { by = std::min({ADV_MAX, near - KEEP, ADV_ALL - advanced}); if (by < 0.5) by = 0; }
        if (by == 0) return;
        footN = 0;   // (asked again only after three more digs)
        if (!RunInLevel(by)) { Log("the pile's foot is %+.1f m along the line, but the ground %.1f m on is not level enough to line up on: the dig place stays", lo, by); return; }
        if (mayAdvance && !mayAdvance(by)) return;
        dig.p = dig.p + Dir(dig.h) * by; dig.y += dig.slope * by; contact -= by; for (auto& L : lanes) if (L.known) L.at -= by;
        advanced += by;
        Log("moves the dig place %.1f m along its line to the face (the pile's foot at %+.1f m or more the last 3 digs)", by, lo);
    }
    // the run-in at the place `by` m along the line: as level as where it lines up now (or under 14 deg), and not up on the pile
    bool RunInLevel(double by) const {
        if (!ground) return true;
        V2 np = dig.p + Dir(dig.h) * by; double was = LaneSteep(0), m = 0;
        for (double a = -ENTRY; a < 0.1; a += 0.7) m = std::max(m, Steep(ground, Pose{np + Dir(dig.h) * a, dig.h, 0}));
        if (m > std::max(14 * DEG, was + 2 * DEG)) return false;
        double y; if (!onGrade && ground(np - Dir(dig.h) * 1.0, y) && y > dig.y + dig.slope * (by - 1.0) + 0.5) return false;   // (on grade: cut down to it a slice at a time)
        return true;
    }
    double T() const { return t - t0; }
    bool BACKED(const In& in) const { return Along(DigLine(0), in.org) < -cfg.backOut; }
    double LaneOff(int i) const { return i == 0 ? 0 : i == 1 ? cfg.side : -cfg.side; }
    mutable bool heapSaid = false, heapStop = false; Pose backRef, here;   // heapStop: BackClear stopped it for a heap (not a machine)
    void Log(const char* f, ...) const { if (!log) return; char b[400]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); log(b); }
    void Say(const char* m) { if (toast) toast(m); Log("%s", m); }
    void Go(St s, const char* w) { Log("%s -> %s (%s)", Name(state), Name(s), w); if (s == BACK || s == LEAVE) backRef = here; state = s; t0 = t; holdHinge = false; shakeT = 0; stuck = 0; }
    void Fail(const char* w) { Stop(w); char b[120]; snprintf(b, sizeof b, "Steady Loader stopped: %s", w); Say(b); }
    void Nose(double n) { noseMax = std::max(noseMax, n); }
    static double Steer(double g) { return -Cl(g, -STEER_MAX, STEER_MAX) / STEER_MAX; }
    // dig where the face stands nearest, so it stays straight; look at every lane once first
    // how it would lean along that lane: from the end of its way in to the pile's foot
    double LaneSteep(int i) const { double off = LaneOff(i), m = 0; for (double a = -ENTRY; a < 0.1; a += 0.7) m = std::max(m, Steep(ground, Pose{dig.p + Left(dig.h) * off + Dir(dig.h) * a, dig.h, 0})); return m; }
    void PickLane() { bite = 0; int b = -1; double least = 1e9; int flat = 0; for (int i = 0; i < 3; i++) { double q = LaneSteep(i) + (lanes[i].lean ? 0.3 : 0); if (q < least) { least = q; flat = i; } }
        for (int i = 0; i < 3; i++) { if (i != flat && LaneSteep(i) + (lanes[i].lean ? 0.3 : 0) > std::max(16 * DEG, least + 2 * DEG)) continue; if (b < 0) b = i; if (!lanes[i].known && !lanes[i].poor) { lane = i; return; }
            if (lanes[i].poor != lanes[b].poor) { if (lanes[i].poor < lanes[b].poor) b = i; continue; }   // (the one it came up empty from the fewest times)
            if (lanes[i].at < lanes[b].at - 0.05 || (fabs(lanes[i].at - lanes[b].at) <= 0.05 && lanes[i].n < lanes[b].n)) b = i; } lane = b; }
    void Brake(const In& in, Out& o) { o.drive = 0; o.brake = fabs(in.v) > 0.05 ? 1 : 0.6; iv = 0; }
    void Speed(const In& in, double want, Out& o) {
        if (want == 0) { Brake(in, o); return; }
        for (auto& p : in.people) if (std::min(Dist2(p, in.org), Dist2(p, in.rearP)) < 100.0) { want = Cl(want, -1.5, 1.5); break; }   // somebody about: slowly
        if (want * in.v < 0 && fabs(in.v) > 0.25) { o.drive = 0; o.brake = 0.8; iv = 0; return; }
        double e = want - in.v; iv = Cl(iv + e * 0.25 * DT, -0.35, 0.35); double u = 0.13 * want + 0.35 * e + iv;
        if (u * want < 0) { o.drive = 0; o.brake = Cl(fabs(u) * 1.2, 0, 1); iv *= 0.95; } else { o.drive = Cl(u, -0.8, 0.8); o.brake = 0; }
    }
    void Track(const In&, const Pose& s, Out& o) { o.steer = Steer(Cl(Follow(s, DigLine(0), slip.fwd), -12 * DEG, 12 * DEG)); }
    static double Rate(double e, double rate) { return fabs(e) < 0.2 * DEG ? 0 : Cl(e / (rate * 0.2), -1, 1); }
    void ArmTo(const In& in, double l, double ti, Out& o) { o.lift = Rate(l - in.lift, LIFT_RATE); o.tilt = Rate(ti - in.tilt, TILT_RATE); }
    void ArmHold(const In& in, double l, Out& o) { o.lift = Rate(l - in.lift, LIFT_RATE); }
    void Carry(const In& in, Out& o) { o.tilt = in.tilt < M.FULL_TILT ? Rate(M.CARRY_TILT - in.tilt, TILT_RATE) : 0; o.lift = in.tilt > 20 * DEG || in.lift < -30 * DEG ? Rate(-32 * DEG - in.lift, LIFT_RATE) : 0; }
    static bool LipLow(const In& in) { return LipY(in.lift, in.tilt) < GROUND_Y + 0.35; }
    double Grade(const Pose& s, double ahead) const { return dig.y + dig.slope * (Along(Line{dig.p, dig.h}, s.p) + ahead); }
    // the highest ground under the bucket's edge and just before it: that is what it comes down on
    double LevelUnder(const In& in, const Pose& s) const {
        double z = LipZ(in.lift, in.tilt), top = -1e9; V2 f = Dir(in.h), l = Left(in.h);
        if (ground) for (double d : {-0.25, 0.1}) { double y[5]; int n = 0; for (double x : {-1.3, -0.65, 0.0, 0.65, 1.3}) if (ground(in.org + f * (z + d) + l * x, y[n])) n++; if (n < 3) continue; std::sort(y, y + n); top = std::max(top, y[n - 2]); }   // (one single clod does not hold it up)
        return top > -1e8 ? top : Grade(s, z - AXLE_Z);
    }
    // the slant the ground gives the machine where it stands; what it leans beyond that, the bucket does
    double Lie(const Pose& s) const { double p, r; return StandAt(ground, s, p, r) ? p : dig.slopeA(); }
    double LipWorld(const In& in) const { return in.y + LipY(in.lift, in.tilt) * cos(in.pitch) + LipZ(in.lift, in.tilt) * sin(in.pitch); }
    double EdgeErr(const In& in, const Pose& s, double over) const { return Grade(s, LipZ(in.lift, in.tilt) - AXLE_Z) + over - LipWorld(in); }
    // the edge at the grade, whatever the chassis does. A flat bucket does not reach the ground with the boom right
    // down (it stops some 14 cm over it), so past the boom's end the bucket tips further instead.
    void Edge(const In& in, const Pose& s, Out& o, double over, double angle) {
        double want = LipY(in.lift, in.tilt) + EdgeErr(in, s, over) / std::max(0.8, cos(in.pitch));   // in the frame's own heights
        edgeTilt = Cl(angle + dig.slopeA() - in.pitch, -20 * DEG, 10 * DEG);
        double sl = (want - ARM_Y - LIP_Z * sin(edgeTilt) - LIP_Y * (M.mod ? cos(edgeTilt) : 1)) / ARM_L; edgeLift = asin(Cl(sl, -0.99, 0.6));
        if (edgeLift < M.EDGE_LIFT) { edgeLift = M.EDGE_LIFT; edgeTilt = Cl(asin(Cl((want - ARM_Y - ARM_L * sin(edgeLift) - LIP_Y) / LIP_Z, -0.6, 0.2)), -32 * DEG, 10 * DEG); }
        if (kgIn > 300) edgeTilt = std::max(edgeTilt, -8 * DEG);   // another bite with a load in: tipped further down it would pour it out
        o.tilt = Rate(edgeTilt - in.tilt, TILT_RATE); o.lift = in.tilt > 25 * DEG ? 0 : Rate(edgeLift - in.lift, LIFT_RATE);
    }
    // a truck stands ready to be loaded (Pick's, without its book-keeping)
    bool Waiting(const In& in, const Pose& s) const {
        for (auto& k : in.trucks) if (k.ready && k.id != doneTruck && Dist2(k.p, s.p) < cfg.truckRange * cfg.truckRange && (cfg.truckKg <= 0 || k.kg < cfg.truckKg)) return true;
        return false;
    }
    const Truck* Find(const In& in, int id) const { for (auto& k : in.trucks) if (k.id == id) return &k; return nullptr; }
    const Truck* Pick(const In& in, const Pose& s) {
        const Truck* b = nullptr; double bd2 = cfg.truckRange * cfg.truckRange; bool seen = false;
        for (auto& k : in.trucks) {
            double d2 = Dist2(k.p, s.p);
            if (k.id == doneTruck && k.ready) { seen = true; continue; }   // full, and still standing there
            if (k.ready && d2 < bd2 && (cfg.truckKg <= 0 || k.kg < cfg.truckKg)) { bd2 = d2; b = &k; }
        }
        if (!seen) doneTruck = -1; return b;
    }
    double RailWorld(const Truck& k) const { return k.y + k.railUp; }   // (k.y: 1.10 m over the ground the truck stands on)
    int Wants(const Truck& k) const { return k.want > 0 ? k.want : cfg.buckets; }
    // heaped: 9 t on it before this bucket (the game's own hauler); where that is not known, two buckets
    bool Heaped(const Truck& k) const { return on0 >= 0 ? on0 > 9000 : bucketsIn >= 2; }
    static constexpr double DRAW_IN = 0.45;            // the lip stays this far inside the near rail
    // where the lip is across the truck, from its middle: + past it, - on the loader's side
    static double Across(const In& in, const Truck& k) { V2 l = Left(k.h), lip = in.org + Dir(in.h) * LipZ(in.lift, in.tilt); double from = Dot(in.org - k.p, l), at = Dot(lip - k.p, l); return from > 0 ? -at : at; }
    static double ThereY(const Truck& k) { return k.y + M.THERE; }   // how high this loader's frame will stand beside that truck: tyre 0.9229 + 0.2981 against 0.84 + 0.2613
    void Pose3(double y, const Truck& k) {            // how high: the tipped edge clears the rail, measured on this ground
        // a high body: the arm all the way up, and the bucket tipped only as far as its lip still clears the rail
        double top = RailWorld(k) + 0.12 - y; dumpTilt = LipY(LIFT_MAX, TILT_MIN) >= top ? TILT_MIN : -asin(Cl((ARM_Y + ARM_L * sin(LIFT_MAX) - top) / LIP_Z, 0.0, 0.819));
        if (M.mod) { dumpTilt = TILT_MIN; while (dumpTilt < 0 && LipY(LIFT_MAX, dumpTilt) < top) dumpTilt += 0.5 * DEG; }   // (its lip may lie well under its pin)
        double need = RailWorld(k) + cfg.clearance - y; double s = (need - ARM_Y - LIP_Z * sin(dumpTilt) - LIP_Y * cos(dumpTilt)) / ARM_L; dumpLift = Cl(asin(Cl(s, -0.9, 0.95)), 15 * DEG, LIFT_MAX);
    }
    bool Aim(const Truck& k, const Pose& s, const In& in) {
        Pose3(ThereY(k), k); double lipTop = ThereY(k) + LipY(LIFT_MAX, dumpTilt); if (lipTop < RailWorld(k) + 0.05 || dumpTilt > -35 * DEG) { if (T() < 0.5) Say("The truck stands too high to load from here"); return false; }
        int n = Wants(k); double mid = k.mid, spot = mid + std::max(0.0, k.shift - std::max(0.0, M.WIDE * M.BUCKET - 1.55)) * Place(bucketsIn, n);
        V2 c = k.p + Dir(k.h) * spot; double side = Dot(s.p - c, Left(k.h)) > 0 ? 1 : -1; sides.clear();
        const double end = LipZ(dumpLift, dumpTilt); double reach = end + 0.30;
        // A long bucket's lip comes back a long way as it tips: the Volvo's is 1.1 m past the body's middle when it begins and 0.3 m short of it at
        // the end, and its owner saw it throw over the far side (24 Dec). A mod's is over the middle while it runs out (30 deg down), so ends nearer
        if (M.mod) reach = std::max(reach, LipZ(dumpLift, std::max(dumpTilt, -30 * DEG)));
        reach = Cl(reach + cfg.nearer, end - 0.3, end + std::max(0.3, k.railX - 0.35));   // (it ends inside the near rail)
        standoff = std::max(reach, M.FRONT + std::max(k.railX + 0.45, k.rear.hx + 0.30));
        for (double sd : {side, -side}) { Line l; l.h = Wrap(k.h + (sd > 0 ? -PI / 2 : PI / 2)); l.p = c - Dir(l.h) * (standoff - AXLE_Z); sides.push_back(l); }
        line = sides[0]; return true;
    }
    mutable std::vector<BoxFast> scratchFast;
    std::vector<Box> Obstacles(const In& in, const Pose& s) const {
        std::vector<Box> v; v.reserve(1 + in.trucks.size() * 2 + in.others.size());
        v.push_back({dig.p + Dir(dig.h) * 5.5, dig.h, 14, 5});   // the pile: nothing past its foot, to either side either
        auto add = [&](const Box& b) { if (Dist2(b.c, s.p) < 35.0 * 35.0) v.push_back(b); };
        for (auto& k : in.trucks) { add(k.front); add(k.rear); }
        Footprint fp = Footprint::From(s, false);
        for (auto& b : in.others) if (Dist2(b.c, s.p) < 35.0 * 35.0 && fp.ClearBox(BoxFast(b), 0)) v.push_back(b);
        KeepFor(in.keep, s, 35, 0.45, v);   // keep-out zones (one it stands by: smaller, so it gets no further in)
        return v;
    }
    void NewDrive() { turnT = 0; turned = false; lastFwd = false; leg = THINK; legs = 0; aligned = false; thinking = false; bad = 0; escN = 0; failedAt.clear(); }
    // the hinge angle that keeps it on the way for the next few metres: each angle is tried in the mind with the same
    // Move() the way was planned with, so the front half's swing while the hinge turns is expected, not "corrected"
    double Ahead(const Pose& s, const std::vector<Step>& p, double u, double v, const std::vector<Box>& obs) const {
        int dir = p[at + 1].dir; double best = 1e18, bg = s.g; const double ds = 0.2;
        scratchFast.clear(); scratchFast.reserve(obs.size()); for (const Box& b : obs) scratchFast.emplace_back(b);
        auto cost = [&](double g) {
            Pose q = s; double c = 0, go = u; size_t i = at; double sp = std::max(0.7, v);
            for (int n = 1; n <= 14; n++) {
                Move(q, dir * ds, sp, g, slip); go += ds;
                while (go >= 1 && i + 2 < p.size() && p[i + 2].dir == dir) { go -= 1; i++; }
                double k = std::min(go, 1.0); const Pose a = Lead(p[i].s, dir), b = Lead(p[i + 1].s, dir), z = Lead(q, dir); V2 r = a.p + (b.p - a.p) * k;
                double hr = a.h + Wrap(b.h - a.h) * k, e = Dot(z.p - r, Left(hr)), h = Wrap(z.h - hr), w = n / 14.0;
                if ((n & 1) && !ClearFast(q, scratchFast, false, 0.15)) c += 4;
                c += w * (e * e + 1.2 * h * h); if (go >= 1) { c += 6 * (e * e + 1.2 * h * h); break; }
            }
            return c + 0.01 * (g - s.g) * (g - s.g);
        };
        for (int i = -8; i <= 8; i++) { double g = i * 4.8 * DEG, c = cost(g); if (c < best) { best = c; bg = g; } }
        for (double d : {2.4, 1.2, 0.6}) for (double x : {-d, d}) { double g = Cl(bg + x * DEG, -39 * DEG, 39 * DEG), c = cost(g); if (c < best) { best = c; bg = g; } }
        return bg;
    }
    // would it touch something before it could stop, steering like this? The last word before it rolls.
    // turn: the hinge turns where it stands first. far: look this far instead of its stopping distance.
    bool Hits(const Pose& s, double v, int dir, double want, const std::vector<Box>& obs, double far = 0, bool pile = false) const {
        double go = far > 0 ? far : 0.35 + 0.15 * fabs(v) + v * v / 5; want = Cl(want, -STEER_MAX, STEER_MAX);
        double lim2 = (12.0 + far) * (12.0 + far);
        Footprint fp0 = Footprint::From(s, false);
        for (size_t i = pile ? 0 : 1; i < obs.size(); i++) {                          // [0] is the pile: the plan keeps off it, touching it does no harm
            if (i && Dist2(obs[i].c, s.p) > lim2) continue;
            BoxFast bf(obs[i]);
            double m = 0.12; while (m > -0.8 && !fp0.ClearBox(bf, m)) m -= 0.04;      // closer than that already: it may not get closer still
            if (m <= -0.8) continue;                                                   // it stands well inside: the box is wrong there
            double least = m > -0.005 ? std::max(0.015, m - 0.05) : m - 0.04; if (least > m) least = m;
            Pose q = s; for (int n = 0, most = fabs(v) < 0.3 ? 20 : 5; n < most && fabs(want - q.g) > 2 * DEG; n++) { Swing(q, Cl(want - q.g, -4 * DEG, 4 * DEG)); if (!Footprint::From(q, false).ClearBox(bf, least)) return true; }
            q = s; for (double d = 0; d < go; d += 0.1) { Move(q, dir * 0.1, std::max(0.6, fabs(v)), want, slip); if (!Footprint::From(q, false).ClearBox(bf, least)) return true; }
        }
        return false;
    }
    static void Swing(Pose& s, double dg) { s.h += dg / (1 + cos(s.g)); s.g += dg; }   // the hinge turning where it stands
    static double Gap(const Pose& s, const std::vector<BoxFast>& obs) {
        Footprint fp = Footprint::From(s, false);
        double m = 0;
        while (m < 2.5) {
            bool ok = true; for (const BoxFast& b : obs) if (!fp.ClearBox(b, m)) { ok = false; break; }
            if (!ok) break;
            m += 0.1;
        }
        return m;
    }
    // boxed in, or the plan cannot be driven from here: a few metres the way that gives the most room, then look again
    bool Escape(const Pose& s, const std::vector<Box>& obs) {
        std::vector<BoxFast> obsF; obsF.reserve(obs.size()); for (const Box& b : obs) obsF.emplace_back(b);
        double best = -1; for (int dir : {-1, 1}) for (int n = -3; n <= 3; n++) { double g = n * 11 * DEG; for (double far : {1.0, 2.0, 3.5, 5.0}) {
            if (far == 1.0 && !tried.empty() && std::find(tried.begin(), tried.end(), dir * 10 + n) != tried.end()) break;
            if (Hits(s, 0, dir, g, obs, far, true)) break; Pose q = s; for (double d = 0; d < far; d += 0.1) Move(q, dir * 0.1, 1.0, g, slip);
            double w = Gap(q, obsF) + 0.15 * far - 0.004 * fabs(n); for (V2 f : failedAt) if (Dist2(q.p, f) < 2.5 * 2.5) w -= 1.0; if (w > best) { best = w; escG = g; escTo = far; bestDir = dir; escId = dir * 10 + n; } } }
        if (best < 0) { if (tried.empty()) return false; tried.clear(); return Escape(s, obs); } escDir = bestDir; escFrom = s.p; escT = t; leg = ESC; Log("moves %.1f m %s to get more room", escTo, escDir > 0 ? "forward" : "back"); return true;
    }
    int loose[2] = {0, 0}, escN = 0; std::vector<V2> failedAt;   // loose: the looser search first (the strict one found nothing last time), to the pile / the truck
    int boxed = 0; double rest0 = 0; std::vector<int> tried; int escId = 0, freed = 0; double escG = 0, escTo = 0, escT = 0; V2 escFrom; int escDir = 0, bestDir = 0;
    bool BackClear(const In& in, const Pose& s, double want) const {
        scratchFast.clear(); scratchFast.reserve(in.trucks.size() * 2 + in.others.size());
        for (auto& k : in.trucks) { scratchFast.emplace_back(k.front); scratchFast.emplace_back(k.rear); }
        Footprint fp = Footprint::From(s, false);
        for (auto& b : in.others) { BoxFast bf(b); if (fp.ClearBox(bf, 0)) scratchFast.push_back(bf); }
        KeepFor(in.keep, s, 20, 0.15, scratchFast, 0);
        auto tail = [&](const Pose& q, double m) { Pose r = Lead(q, -1); V2 f = Dir(r.h), l = Left(r.h), c = r.p - f * (M.mod ? M.TAIL + M.REAR_O - HALF : 1.82); for (auto& b : scratchFast) for (double x : {-M.WIDE, 0.0, M.WIDE}) if (b.InsidePt(c + l * x, m)) return false; return true; };
        heapStop = false; if (!tail(s, 0.1)) return false; Pose q = s; double v = fabs(in.v), go = 0.5 + 0.15 * v + v * v / 5; for (double d = 0; d < go; d += 0.1) { Move(q, -0.1, std::max(0.6, v), want, slip); if (!tail(q, 0.1)) return false; }
        if (HeapBehind(ground, q, &backRef)) { heapStop = true; if (!heapSaid) { heapSaid = true; Log("a heap of dirt behind it: stops backing there"); } return false; }
        return true;
    }
    // 1 = standing at the line's end, lined up. -1 = gives up. Every look ahead is the same Predict() the plan used.
    int Drive(const In& in, const Pose& s, const std::vector<Line>& ls, const std::vector<Box>& obs, double need, Out& o, bool strict) {
        tick++;
        if (leg == THINK) {
            Brake(in, o); st.thinkT += DT; if (fabs(in.v) > 0.08 || t < rest0) return 0;
            if (!thinking) { if (++legs > 8) return -1; meter.Commit(slip); pl.ground = ground; pl.steepLim = 17 * DEG; pl.anyLine = noWay > 0; aligned = false; thinking = true; relaxed = false;
                Room rm{dig.p - Dir(dig.h) * 3, ls[0].p, cfg.room}; V2 d = s.p; if (!rm.In(d)) rm.r = 1e9; way = rm;
                // the strict search found nothing the last time this way and the looser one did (live, 16 Dec: before nearly every trip
                // to the truck, 16000 places for nothing first): the looser one straight away. The strict one again every 4th time
                int& lz = loose[strict]; if (lz > 0 && lz++ % 4 != 0) { relaxed = true; way.r += 10; pl.steepLim = 24 * DEG; pl.anyLine = true; pl.Start(s, ls, slip, obs, way, std::max(0.8, need - 1), strict ? RUNIN + M.RUN : 0); }
                else pl.Start(s, ls, slip, obs, rm, need, strict ? RUNIN + M.RUN : 0); }
            // as much of the search as fits in a millisecond and a half of the game's frame (it used to be 30 places a tick: a search
            // that came to nothing stood the loader still for 9 s, with a full bucket and the truck waiting)
            // (2400 places a tick at most; in the game also no more than planMs of the frame, a cap for a slow PC. The tests set planMs 0:
            // the search then goes by places alone and comes out the same on any CPU, where a slow one used to find no way in time)
            { using C = std::chrono::steady_clock; auto t0 = C::now(); const auto cap = std::chrono::microseconds((long long)(planMs * 1000)); int done = 0; do { pl.Work(40); done += 40; } while (pl.Busy() && done < 2400 && (planMs <= 0 || C::now() - t0 < cap)); }
            if (pl.Busy()) return 0;
            if (!pl.found) st.noWay++;
            if (!pl.found) Log("no way found%s: %d places looked at, %s, %.1f m from the line's end", relaxed ? " (looser too)" : "", pl.looked, pl.Left() > 0 ? "nowhere left to go" : "gave up looking", std::hypot(s.p.x - ls[0].p.x, s.p.z - ls[0].p.z));
            if (pl.found) { if (!relaxed) loose[strict] = 0; escN = 0; failedAt.clear(); }
            if (!pl.found && !relaxed) { loose[strict] = 1; relaxed = true; way.r += 10; pl.steepLim = 24 * DEG; pl.anyLine = true; pl.Start(s, ls, slip, obs, way, std::max(0.8, need - 1), strict ? RUNIN + M.RUN : 0); return 0; }
            thinking = false; if (!pl.found) {
                // a few metres for more room till a way is found, never back to where it found none (three times at most; live: it rocked
                // 5 m forward and back for minutes with trucks crowding the pit); then it waits for room, or gives up
                failedAt.push_back(s.p); if (escN < 3 && Escape(s, obs)) { escN++; return 0; }
                // boxed in by things that may move on (a truck queueing behind it): wait for that, two minutes at most
                bool others = false; for (size_t i = 1; i < obs.size(); i++) if (Dist2(obs[i].c, s.p) < 144.0) others = true;
                if (others && boxed < 24) {
                    if (!boxed++) { Log("boxed in: waits for room, at %.1f %.1f facing %.0f, hinge %.0f", s.p.x, s.p.z, s.h / DEG, s.g / DEG); for (size_t i = 1; i < obs.size(); i++) Log("  in the way: %.1f %.1f facing %.0f, %.1f x %.1f m", obs[i].c.x, obs[i].c.z, obs[i].h / DEG, obs[i].hx * 2, obs[i].hz * 2); }
                    legs--; rest0 = t + 5; return 0; }
                return -1; }
            line = ls[pl.line]; at = 0; bad = 0; turned = false; turnT = 0; boxed = 0; leg = pl.path.size() > 1 ? WAY : FWD; aligned = leg == FWD; if (legs > 1) st.replans++;
            int turns = 0; for (size_t i = 2; i < pl.path.size(); i++) turns += pl.path[i].dir != pl.path[i - 1].dir;
            Log("way %d: %.0f m with %d changes of direction, then the run-in: %.2f m and %.1f deg off at the end, straight for the last %.1f m (%d places looked at)", legs, (double)pl.path.size() - 1, turns, pl.end.side, pl.end.head / DEG, pl.end.straight, pl.looked);
            return 0;
        }
        Line l = line; double a = Along(l, s.p);
        if (leg == ESC) {
            o.steer = Steer(escG); bool there = Dist2(s.p, escFrom) > escTo * escTo || t - escT > 12;
            if (there || Hits(s, in.v, escDir, escG, obs)) { Brake(in, o); o.steer = Steer(in.g); if (fabs(in.v) < 0.05) { if (Dist2(s.p, escFrom) < 0.25) tried.push_back(escId); else tried.clear(); leg = THINK; } return 0; }
            if (fabs(in.g - escG) > 10 * DEG && fabs(in.v) < 0.25) { hinge = true; double st0 = o.steer; Brake(in, o); o.steer = st0; return 0; }
            Speed(in, escDir * 1.0, o); return 0;
        }
        if (leg == WAY) {
            const auto& p = pl.path;                      // p[i] -> p[i+1] is the piece being driven
            while (at + 1 < p.size()) { int dr = p[at + 1].dir; Pose q0 = Lead(p[at].s, dr), q1 = Lead(p[at + 1].s, dr); V2 d = q1.p - q0.p; double len = std::max(0.01, Dot(d, d)), u = Dot(Lead(s, dr).p - q0.p, d) / len; bool turn = at + 2 < p.size() ? p[at + 2].dir != p[at + 1].dir : p[at + 1].dir < 0; if (turn ? (u < 0.88 || fabs(in.v) > 0.12) : u < 1) break; at++; }
            if (at + 1 >= p.size()) { End e = Predict(s, l, slip, obs, strict ? need * 0.6 : 0.5, 0.1); bool near = !e.hit && a < 0 && fabs(e.side) < (strict ? 0.20 : 0.30) && fabs(e.head) < (strict ? 3 : 4) * DEG; if ((e.ok || near) && (!strict || a < -RUNIN - M.RUN + 0.8)) { leg = FWD; aligned = true; bad = 0; } else { Log("the way ended %.2f m, %.1f deg out: plans again", e.side, e.head / DEG); leg = THINK; } return 0; }
            if (tick % 10 == 0) {                         // has something come to stand on the way? (the pile and what it stands beside already are the guard's business)
                scratchFast.clear(); Footprint fp = Footprint::From(s, false);
                for (size_t i = 1; i < obs.size(); i++) { BoxFast bf(obs[i]); if (fp.ClearBox(bf, 0.5)) scratchFast.push_back(bf); }
                bool hit = false; for (size_t i = at + 2; i < p.size() && i < at + 9; i++) if (!ClearFast(p[i].s, scratchFast, false, 0)) hit = true;
                // a truck going by: it waits a few seconds for it before it plans the whole way again; longer (up to 15 s) while the
                // board says one of its trucks is on its way through here (it will be gone: a new way round it would be the worse)
                bool going = false; for (auto& w : in.passing) for (V2 q : w) for (size_t i = at + 1; i < p.size() && i < at + 9 && !going; i++) if (Dist2(q, p[i].s.p) < 4.0 * 4.0) going = true;
                if (hit) { if (wayHit < 0) wayHit = t; if (t - wayHit > (going ? 15 : 4)) { wayHit = -1; Log("something stands on the way now: plans again"); leg = THINK; } } else wayHit = -1;
            }
            if (wayHit >= 0) { Brake(in, o); return 0; }
            {
            }
            const Step &u0 = p[at], &u1 = p[at + 1]; int dir = u1.dir; Pose l0 = Lead(u0.s, dir), l1 = Lead(u1.s, dir), ls0 = Lead(s, dir); V2 d = l1.p - l0.p; double u = Cl(Dot(ls0.p - l0.p, d) / std::max(0.01, Dot(d, d)), 0, 1);
            double hr = l0.h + Wrap(l1.h - l0.h) * u; V2 pr = l0.p + d * u; double e = Dot(ls0.p - pr, Left(hr)), h = Wrap(ls0.h - hr);
            if (fabs(e) > 1.0 || fabs(h) > 40 * DEG) { Log("%.1f m, %.0f deg off the way: plans again", e, h / DEG); st.offWay++; leg = THINK; Brake(in, o); return 0; }
            double want = Ahead(s, p, u, fabs(in.v), obs);
            // (a mod's hinge turns at half the rate: standing, with two angles about as good, one far to either side, it was sent to and fro
            // between them and got to neither. Once it turns the hinge where it stands it finishes that first, 5 s at most)
            if (M.mod) { if (turnT > 0 && fabs(in.v) < 0.25 && fabs(in.g - turnTo) > 3 * DEG) { turnT -= DT; want = turnTo; }
                else { if (turnT > 0 && fabs(in.g - turnTo) < 5 * DEG) { turned = true; turnAt = s.p; } turnT = 0; }
                // turned: it rolls half a metre with that before it looks again (else the other angle was the better one by then, and it stood turning to and fro for good)
                if (turned && Dist2(s.p, turnAt) < 0.5 * 0.5) want = turnTo; else turned = false; }
            o.steer = Steer(want);
            double rest = (1 - u); for (size_t i = at + 1; i + 1 < p.size() && p[i + 1].dir == dir; i++) rest += 1; bool last = true; for (size_t i = at + 1; i + 1 < p.size(); i++) if (p[i + 1].dir != dir) last = false;
            double vmax = fabs(want) > 20 * DEG ? std::min(1.7, cfg.speed) : cfg.speed;
            // a straight, clear stretch (the hinge near straight and to stay so, nothing within what it takes to stop twice over), forward: faster.
            // Not on the last metres before the way's end (the pile's lane, the truck's bed: those as ever), not backing, not on a slope's lean
            lastFwd = last && dir > 0;
            if (cfg.fast > 1 && dir > 0 && fabs(want) < 8 * DEG && fabs(in.g) < 8 * DEG && fabs(in.roll) < 8 * DEG && fabs(in.pitch) < 10 * DEG && Dist2(s.p, l.p) > 9.0 * 9.0) {
                const double vf = cfg.speed * cfg.fast; if (!Hits(s, vf, dir, want, obs, 2 * (0.35 + 0.15 * vf + vf * vf / 5))) vmax = vf; }
            double v = last && dir > 0 ? vmax : Cl(sqrt(2 * 0.6 * rest), 0.3, vmax);
            if (!(last && dir > 0) && rest < 0.03 + 0.12 * fabs(in.v) + in.v * in.v / 5) { double st0 = o.steer; Brake(in, o); o.steer = st0; return 0; }   // onto the turning point, not past it
            if (Hits(s, in.v, dir, want, obs)) { if (fabs(in.v) < 0.05) { Log("too close to go on this way"); if (!Escape(s, obs)) leg = THINK; } Brake(in, o); o.steer = Steer(in.g); return 0; }   // (the hinge stays as it is: its swing is what would touch)
            if (fabs(in.g - want) > (turnT > 0 ? 4 : 14) * DEG && fabs(in.v) < 0.25) { if (M.mod && turnT <= 0) { turnT = 5; turnTo = want; } hinge = true; double st0 = o.steer; Brake(in, o); o.steer = st0; return 0; }   // hinge first, then roll
            if (tick % 8 == 0 && last && (!strict || a < -RUNIN - M.RUN + 0.3)) { End n = Predict(s, l, slip, obs, need + 0.4, 0.15, 0.2); if (n.ok) { leg = FWD; aligned = true; bad = 0; return 0; } }   // good already: leave the turn
            Speed(in, dir * v, o); return 0;
        }
        if (tick % 5 == 0) { End e = Predict(s, l, slip, obs, 0, 0.1); bool lost = e.hit || fabs(e.side) > (strict ? 0.28 : 0.45) || fabs(e.head) > 5 * DEG; bad = lost ? bad + 1 : 0; aligned = !lost;
            if (bad >= 3 && a < -0.8) { Log("the run-in would end %.2f m, %.1f deg off%s: plans again %.1f m before the end", e.side, e.head / DEG, e.hit ? ", too close to something" : "", -a); st.gateBack++; leg = THINK; bad = 0; aligned = false; Brake(in, o); return 0; } }
        double end = hold < 0 && strict ? hold : 0, rest = end - a; double g = Follow(s, l, slip.fwd); o.steer = Steer(g);
        if (!strict && Hits(s, in.v, 1, g, obs)) { if (fabs(in.v) < 0.05) { Log("too close to go on this way"); if (!Escape(s, obs)) leg = THINK; } Brake(in, o); o.steer = Steer(in.g); return 0; }
        if (fabs(in.g - g) > 14 * DEG && fabs(in.v) < 0.3) { hinge = true; double st0 = o.steer; Brake(in, o); o.steer = st0; return 0; }
        if (rest < 0.04 + 0.12 * fabs(in.v) + in.v * in.v / 5) { Brake(in, o); if (end == 0 && fabs(in.v) < 0.08) {
                double es = Side(l, s.p), eh = Wrap(s.h - l.h); if (strict && (fabs(es) > 0.35 || fabs(eh) > 6 * DEG)) { leg = THINK; bad = 0; return 0; } return 1; }
            if (!strict && end == 0) return 1; return 0; }
        double curveV = fabs(g) > 15 * DEG ? 1.5 : cfg.speed; Speed(in, std::min(curveV, Cl(sqrt(2 * 0.45 * rest), 0.18, cfg.speed)), o); return 0;
    }
    bool thinking = false, relaxed = false, lastFwd = false; Room way; double wayHit = -1;   // lastFwd: on the way's last piece, forward
    // ---- making way for the trucks (a truck that stood waiting to back in past the loader, the loader full and waiting for it)
    std::vector<Line> clears; WayKeeper keeper;
    // full, no truck to load: it stands on a truck's way (the way in to the load place, a truck's plan through here), or a truck has
    // stood waiting for it for 10 s: off to a place beside the pile clear of all of them, from where it goes to the truck as ever
    void MakeWay(const In& in, const Pose& s) {
        std::string say; bool asked = false;
        clears = keeper.Decide(t, in, s, dig, [&] { return Obstacles(in, s); }, ground, say, asked);
        if (!say.empty()) Log("%s", say.c_str());
        if (!clears.empty()) { Go(CLEAR, asked ? "a truck waits for it" : "on the trucks' way"); NewDrive(); }
    }
    void Safety(const In& in, const Pose& s, Out& o) {
        if (hinge && !held) { hingeT += DT; hingeLo = std::min(hingeLo, in.g); hingeHi = std::max(hingeHi, in.g); if (hingeT > 6) { hingeT = 0; if (hingeHi - hingeLo > 3 * DEG) { Log("cannot settle the hinge here: plans again"); leg = THINK; } else Fail("it does not answer: is its engine running?"); o.drive = 0; o.brake = 1; } } else if (!hinge) hingeT = 0; if (hingeT == 0) hingeLo = hingeHi = in.g; hinge = false;
        bool close = false; { V2 f = Dir(s.h), r = Dir(s.h - s.g); Box a{in.org + f * M.BOX_F, s.h, M.BOX_FX, M.BOX_FZ}, b{in.rearP - r * M.BOX_R, s.h - s.g, M.BOX_RX, M.BOX_RZ}; for (auto& p : in.people) if (Inside(a, p, 1.2) || Inside(b, p, 1.2)) close = true; }
        if (state == OFF || (o.drive == 0 && !close)) { stuck = 0; if (!held) return; }
        int dir = o.drive > 0 ? 1 : o.drive < 0 ? -1 : heldDir; bool in_way = close; double room = 2.0 + 1.1 * fabs(in.v);
        V2 f = Dir(s.h), org = in.org; double rh = in.h - in.g;
        auto near = [&](V2 p, double grow) {
            if (dir > 0) { V2 d = p - org; double z = Dot(d, f), x = fabs(Dot(d, Left(s.h))); return z > -0.5 && z < M.AHEAD + room && x < M.BOX_FX + 0.1 + grow; }
            V2 d = p - in.rearP; double z = Dot(d, Dir(rh)), x = fabs(Dot(d, Left(rh))); return z < 0.5 && z > -(M.BEHIND + room) && x < M.BOX_RX + 0.1 + grow; };
        for (auto& p : in.people) if (near(p, 0.8)) in_way = true;
        // and all it will sweep while it turns, from its outline as it will lie, not only what is straight before or behind it
        if (!in.people.empty() && (o.drive != 0 || held)) {
            auto touches = [&](const Pose& q, double m) { V2 f2 = Dir(q.h), o2 = q.p - f2 * AXLE_Z, hg = q.p - f2 * HALF; double r2 = q.h - q.g; V2 rd = Dir(r2), ro = hg - rd * M.REAR_O; Box a{o2 + f2 * M.BOX_F, q.h, M.BOX_FX, M.BOX_FZ}, b{ro - rd * M.BOX_R, r2, M.BOX_RX, M.BOX_RZ}; for (auto& p : in.people) if (Inside(a, p, m) || Inside(b, p, m)) return true; return false; };
            if (fabs(in.v) < 0.15 && touches(s, held ? 2.0 : 1.8)) in_way = true;      // it does not set off with somebody beside it
            Pose q = s; double want = -o.steer * STEER_MAX; for (double d = 0; d < room && !in_way; d += 0.3) { Move(q, dir * 0.3, std::max(0.6, fabs(in.v)), want, slip); if (touches(q, 1.1)) in_way = true; }
        }
        if (state != PUSH && state != FILL) for (auto& b : in.others) if (near(b.c, std::min(b.hx, b.hz)) && ClearBox(s, b, false)) in_way = true;
        if (in_way) { if (!held) { held = true; Log("waits: somebody or something is in the way"); } heldDir = dir; holdT = 1.0; }
        else if (held && (holdT -= DT) <= 0) { held = false; Log("the way is clear again"); }
        if (held) { o.drive = 0; o.brake = 1; iv = 0; o.lift = 0; o.tilt = 0; o.steer = Steer(in.g); t0 += DT; grow += DT; stuck = 0; return; }
        if (state != PUSH && state != FILL && fabs(o.drive) > 0.3 && fabs(in.v) < 0.08) { stuck += DT; if (stuck > 5 && state == CLEAR) { stuck = 0; Log("it does not move making way: waits where it is"); keeper.cool = t + 30; Go(WAIT, "stuck making way"); o.drive = 0; o.brake = 1; } else if (stuck > 5) { std::vector<Box> obs = Obstacles(in, s); stuck = 0; if ((state == TO_DIG || state == TO_TRUCK) && leg != THINK && freed < 4) { freed++; escDir = dir; Log("it does not move"); tried.clear(); if (leg == ESC) tried.push_back(escId); if (!Escape(s, obs)) Fail("stuck, it does not move"); } else Fail("stuck, it does not move"); } } else stuck = 0;
    }
    double turnT = 0, turnTo = 0; bool turned = false; V2 turnAt; int heldDir = 1; bool hinge = false; double hingeT = 0, hingeLo = 0, hingeHi = 0;   // it waits for the hinge to turn
};
}  // namespace sl
