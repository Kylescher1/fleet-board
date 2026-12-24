#include "sim.h"
#include "../steady-loader/src/ready.h"
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <ctime>

namespace sim {

SimM& World::Add(const std::string& name, V2 p, double hDeg) {
    SimM x; x.name = name; x.kind = KindFromName(name); x.p = p; x.hf = hDeg * DEG; x.walkTo = p;
    m.push_back(x); return m.back();
}

SimM& World::AddRoller(const std::string& name, V2 p, double hDeg, Obs::Steer steer) {
    SimM& x = Add(name, p, hDeg); x.kind = Kind::Roller; x.canDrive = true; x.steer = steer; x.geomKnown = true; x.vmax = 3;
    x.geom = steer == Obs::Steer::Hinge ? Geometry{1.51, 1.48, 36 * DEG, 6.0} : Geometry{3.0, 0, 35 * DEG, 6.0};   // hinge: game.cpp's compactor
    return x;
}
Snapshot World::Snap() const {
    Snapshot s; s.t = t; s.seated = seated;
    for (auto& x : m) {
        Obs o; o.name = x.name; o.kind = x.kind; o.p = x.p; o.y = x.y; o.headingKnown = true; o.h = x.hf; o.g = x.g;
        o.vKnown = true; o.v = x.v;
        o.drivable = x.kind == Kind::Hauler || x.kind == Kind::Loader || x.canDrive; if (!o.drivable) o.whyNot = "the simulator does not drive this kind"; o.digWhyNot = x.digWhyNot; o.scoop = x.scoop;
        o.steer = x.steer; o.geomKnown = x.geomKnown; if (x.geomKnown) { o.lf = x.geom.lf; o.lr = x.geom.lr; o.maxSteer = x.geom.gmax; o.len = x.geom.len; }
        o.bedKnown = x.kind == Kind::Hauler; o.bedDeg = x.bed; if (o.bedKnown) o.axleBack = x.axleBack > 0 ? x.axleBack : 5.68; o.bedMax = x.bedMax; o.bodySize = x.bodySize;
        o.kgKnown = (x.kind == Kind::Hauler && !x.kgHidden) || x.kind == Kind::Loader; o.kg = o.kgKnown ? x.kg : 0;
        o.nctl = 6; o.ctl[0] = (float)x.in.drive; o.ctl[1] = (float)x.in.steer; o.ctl[2] = (float)x.in.tip; o.ctl[3] = (float)x.in.blade; o.ctl[4] = (float)x.in.brake; o.ctl[5] = (float)x.in.park;
        if (x.remote) { o.remote = true; o.drivable = false; o.whyNot = "another player is using it"; o.p = x.newsP; o.h = x.newsH; o.g = x.newsG; o.vKnown = false; o.v = 0; }   // as the glue gives it
        if (x.kind == Kind::Dozer) {   // its place 1.1 m over its tracks; the blade part's place 0.7 m over the cutting edge (the board finds both out)
            o.bladeCtl = x.bladeCtl; o.bladeInput = x.bladeCtl ? 0x0C : -1; double base = earth ? EarthY(x.p) : x.y; o.y = base + 1.1;
            if (x.bladeSeen) { o.bladeKnown = true; o.bladeY = base + x.blade + 0.7; }
        }
        s.m.push_back(o);
    }
    return s;
}

// the body as a row of discs along its two halves (as MinClearance sees it)
static void Discs(const SimM& x, std::vector<V2>& out) {
    Geometry G = GeometryOf(x.kind); V2 hinge = x.p - Dir(x.hf) * G.lf; out.clear();
    for (double k = -0.8; k <= G.lf + 0.01; k += 1.0) out.push_back(x.p - Dir(x.hf) * k);
    for (double k = 0.8; k <= G.lr + 2.6; k += 1.0) out.push_back(hinge - Dir(x.HR()) * k);
}
static double RockDepth(const SimM& x, const std::vector<World::Rock>& rocks) {   // how far the body is into a rock (0: clear)
    if (rocks.empty()) return 0; std::vector<V2> ds; Discs(x, ds); double d = 0;
    for (auto& k : rocks) for (V2 c : ds) d = std::max(d, k.r + 1.35 - Dist(c, k.p));
    return d;
}
// the load runs out with the body past 35 deg, all but what sticks (stickKg) and what is still lumped in it (lumpKg); a shake
// (the body snapped up again after a drop, or a pull ahead with it up) breaks lumpPer kg of that loose
static void Unload(SimM& x, double dt) {
    if (x.bed > 20 && x.lumpKg > 0) {
        bool snap = x.lastTip < -0.1 && x.in.tip > 0.1, pull = std::fabs(x.lastV) < 0.3 && std::fabs(x.v) >= 0.3;
        if (snap || pull) x.lumpKg = std::max(0.0, x.lumpKg - x.lumpPer);
    }
    x.lastTip = x.in.tip; x.lastV = x.v;
    if (x.bed > 35) x.kg = std::max(std::min(x.kg, x.stickKg + x.lumpKg), x.kg - 9000 * dt);
    if (x.bed > 35 && x.backKg > 0 && x.kg <= x.stickKg + x.lumpKg + 1) { x.hungKg = x.backKg; x.backKg = 0; }   // (what ran out to the tailgate and hangs there)
    if (x.bed < 15 && x.hungKg > 0) { x.kg += x.hungKg; x.hungKg = 0; }   // slides back in as the body comes down
}
static void Move(SimM& x, double dt, double slip, const CostGrid* hills) {
    Geometry G = x.G();
    if (x.engine < x.engineDelay) { if (x.driven) x.engine += dt; x.in.drive = x.in.tip = 0; }
    if (x.glue) {
        double target = x.in.brake > 0.5 ? 0 : 7 * x.in.drive, acc = target > x.v ? 2.0 : -4.5; if (std::fabs(target - x.v) < std::fabs(acc) * dt) x.v = target; else x.v += acc * dt;
        x.g += Cl(-0.7 * x.in.steer - x.g, -0.9 * dt, 0.9 * dt); x.hf = Wrap(x.hf + x.v * std::sin(x.g) / (1.9 * std::cos(x.g) + 3.0) * dt); x.p = x.p + Dir(x.hf) * (x.v * dt);
        x.bed = Cl(x.bed + x.in.tip * 8 * dt, 0, 55); Unload(x, dt); return;
    }
    // hinge: hydraulic, towards the asked angle at 0.9 rad/s (large_loader.toml steer_rate)
    double want = -Cl(x.in.steer, -1, 1) * G.gmax;
    double dg = Cl(want - x.g, -0.9 * dt, 0.9 * dt);
    // drive: up to 2 m/s^2, brakes 4.5 m/s^2, rolling drag, top speed 9 m/s; the park brake holds it
    double a = 2.0 * Cl(x.in.drive, -1, 1) - 0.25 * x.v;
    double brake = std::max(Cl(x.in.brake, 0, 1), Cl(x.in.park, 0, 1));
    if (hills && hills->In(x.p, 2)) {
        int i = hills->At(x.p); V2 u = Dir(x.hf); double up = hills->gx[i] * u.x + hills->gz[i] * u.z; bool full = x.kg > 5000;
        double push = std::min(full ? 4.0 : 5.0, (full ? 7.0 : 12.0) / std::max(0.5, std::fabs(x.v))) * (1 - 0.5 * hills->bog[i]);
        a = push * Cl(x.in.drive, -1, 1) - 0.25 * x.v - 9.81 * up / std::sqrt(1 + up * up);
        if (brake > 0.3 && std::fabs(x.v) < 0.05) a = 0;   // the brakes hold it
        x.y = hills->y[i];
    }
    if (x.v <= 0.01 && x.in.drive < -0.01) { if (x.bank > 0) a = std::min(a + x.bank, x.v < -0.01 ? 1e9 : 0.0); if (x.p.z <= x.wallZ) { a = 0; x.v = 0; } }
    else if (x.v < -0.01 && x.p.z <= x.wallZ) { a = 0; x.v = 0; }   // (rolling back into it with no drive: it stops it all the same)
    double nv = x.v + a * dt;
    double bdv = 4.5 * brake * dt;
    if (brake > 0) { if (std::fabs(nv) <= bdv) nv = 0; else nv -= bdv * (nv > 0 ? 1 : -1); }
    if (std::fabs(nv) < 0.02 && std::fabs(x.in.drive) < 0.05) nv = 0;
    x.v = Cl(nv, -std::min(4.0, x.vmax), x.vmax);
    double ds = x.v * dt;
    if (x.kind == Kind::Dozer && !x.earthBlade) { x.blade = Cl(x.blade + Cl(x.in.blade, -1, 1) * 0.4 * dt, -0.25, 1.2); if (x.blade < 0) x.cut += std::fabs(ds); }   // the blade: 0.4 m/s up or down
    double h0 = x.hf;
    if (x.steer == Obs::Steer::Tracks) { x.hf = Wrap(x.hf - Cl(x.in.steer, -1, 1) * 0.7 * dt); x.g = 0; x.p = x.p + Dir(0.5 * (h0 + x.hf)) * ds; return; }
    if (x.steer == Obs::Steer::Wheels) {   // a rigid machine: the rear axle follows, the front wheels turn (g: their angle)
        V2 r = x.p - Dir(x.hf) * G.lf; x.g += dg; double dh = slip * ds * std::tan(x.g) / G.lf; r = r + Dir(x.hf + dh / 2) * ds; x.hf = Wrap(x.hf + dh); x.p = r + Dir(x.hf) * G.lf; return;
    }
    x.hf += (slip * ds * std::sin(x.g) + G.lr * dg) / (G.lf * std::cos(x.g) + G.lr);
    x.g += dg;
    x.p = x.p + Dir(0.5 * (h0 + x.hf)) * ds;
    x.hf = Wrap(x.hf);
    // dump body: 8 deg/s up to 56, down at 10 deg/s; the load runs out once it is past 35 deg
    if (x.kind == Kind::Hauler) {
        if (x.in.tip > 0.1) x.bed = std::min(56.0, x.bed + 8 * dt);
        else if (x.in.tip < -0.1) x.bed = std::max(0.0, x.bed - 10 * dt);
        Unload(x, dt);
    }
}

static void Physics(SimM& x, double dt, double slip, const CostGrid* hills, const World& w) {
    if (x.kind == Kind::Person) return;
    if (w.rocks.empty() && w.mud.empty()) { Move(x, dt, slip, hills); return; }
    // the hidden things: in mud the wheels are held back (standing, it does not get going at all); a move into a rock is taken back
    double drive = x.in.drive;
    for (auto& m : w.mud) if (Dist(x.p, m.p) < m.r || Dist(x.p - Dir(x.hf) * x.G().lf, m.p) < m.r) {
        double d = m.drag * (x.v < -0.01 || (std::fabs(x.v) <= 0.01 && drive < 0) ? 0.4 : 1);
        if (std::fabs(x.v) < 0.05 && 2.0 * std::fabs(Cl(drive, -1, 1)) <= d) { x.in.drive = 0; x.v = 0; } else x.v -= Cl(x.v, -d * dt, d * dt);
        break;
    }
    SimM was = x; double d0 = RockDepth(x, w.rocks);
    Move(x, dt, slip, hills); x.in.drive = drive;
    double d1 = RockDepth(x, w.rocks); if (d1 > 0 && d1 > d0 - 1e-6) { double g = x.g, bed = x.bed, kg = x.kg; x = was; x.g = g; x.bed = bed; x.kg = kg; x.v = 0; x.in.drive = drive; }
}

double World::EarthY(V2 p) const {
    const NavGrid& g = *earth; int i = (int)std::lround((p.x - g.x0) / g.step), k = (int)std::lround((p.z - g.z0) / g.step);
    if (i < 0 || k < 0 || i >= g.w || k >= g.h) return 0; return g.y[(size_t)k * g.w + i];
}
void World::Resurvey() { auto c = std::make_shared<NavGrid>(*earth); NavData d; d.grid = c; d.sticks = sticks; if (ore) d.ore = std::make_shared<OreGrid>(*ore); board.SetNav(d); lastSurvey = t; earthDirty = false; }
void World::OreSurvey() {
    if (earth) { Resurvey(); lastOreSurvey = t; oreDirty = false; return; }
    NavData d; d.sticks = sticks; d.ore = std::make_shared<OreGrid>(*ore); board.SetNav(d); lastOreSurvey = t; oreDirty = false;   // (no grid: the board keeps its own)
}
void World::Bucket(FakeLoader& L, SimM& tr, V2 dig, double h) {   // a bucket into the truck: ore or dirt, or (thin) nothing
    double f = DigBucket(dig, h);
    if (L.thin && f <= 0 && !FaceAhead(dig, h)) { L.emptyN++; L.empties++; return; }
    L.emptyN = 0; L.bucketOre = f; tr.kg += 5200; oreKg += 5200 * f; dirtKg += 5200 * (1 - f);
}
bool World::OreAhead(V2 dig, double h) const {
    if (!ore) return false; const OreGrid& g = *ore; V2 u = Dir(h), v = Left(h);
    for (int k = 0; k < g.h; k++) for (int i = 0; i < g.w; i++) {
        if (!(g.ore[(size_t)k * g.w + i] > 0)) continue;
        V2 d = V2{g.x0 + i * g.step, g.z0 + k * g.step} - dig; double a = Dot(d, u), b = Dot(d, v); if (a >= -0.5 && a <= 9 && std::fabs(b) <= 2.0) return true;
    }
    return false;
}
bool World::FaceAhead(V2 dig, double h) const {
    if (!earth) return false;
    double foot = EarthY(dig), top = -1e9; V2 u = Dir(h), v = Left(h);
    for (double a = 2; a <= 8.01; a += 1) for (double b = -1.5; b <= 1.51; b += 1.5) top = std::max(top, EarthY(dig + u * a + v * b) - foot);
    return top >= 0.8;
}
double World::DigBucket(V2 dig, double h) {
    if (!ore || ore->w < 1) return 0;
    OreGrid& g = *ore; V2 u = Dir(h), v = Left(h); std::vector<std::pair<double, size_t>> at;
    for (int k = 0; k < g.h; k++) for (int i = 0; i < g.w; i++) {
        size_t n = (size_t)k * g.w + i; if (!(g.ore[n] > 0)) continue;
        V2 d = V2{g.x0 + i * g.step, g.z0 + k * g.step} - dig; double a = Dot(d, u), b = Dot(d, v);
        if (a >= -0.5 && a <= 9 && std::fabs(b) <= 2.0) at.push_back({a, n});
    }
    std::sort(at.begin(), at.end());
    double want = bucketM3, cell = g.step * g.step, got = 0;
    for (auto& q : at) {
        if (want - got < 1e-6) break;
        double take = std::min((double)g.ore[q.second], (want - got) / cell);
        g.ore[q.second] -= (float)take; g.y[q.second] -= (float)take; got += take * cell;
        if (g.ore[q.second] < 0.01f) { g.ore[q.second] = 0; g.top[q.second] = 0; }   // dug through: the dirt under it (id 0)
    }
    if (got > 0) oreDirty = true;
    return got / want;
}

// the blade: a strip a metre deep and 3.6 m wide, 3 m ahead of the dozer's place. Moving forward it cuts what stands above its edge
// (as much as it can carry) and drops what it carries where the ground is below it. Standing, it rests on the ground
static void Blade(World& w, SimM& x, double dt) {
    if (!w.earth) return; NavGrid& g = *w.earth; x.earthBlade = true;   // (Physics leaves the blade to this from now on)
    double base = w.EarthY(x.p); V2 e = x.p + Dir(x.hf) * 3.0;
    double top = -1e9; std::vector<size_t> cells;
    for (double a = -0.5; a <= 0.5; a += 0.5) for (double c = -1.6; c <= 1.61; c += 0.4) {
        V2 q = e + Dir(x.hf) * a + Left(x.hf) * c; int i = (int)std::lround((q.x - g.x0) / g.step), k = (int)std::lround((q.z - g.z0) / g.step);
        if (i < 0 || k < 0 || i >= g.w || k >= g.h) continue; size_t n = (size_t)k * g.w + i; if (std::find(cells.begin(), cells.end(), n) == cells.end()) cells.push_back(n);
        if (std::fabs(a) < 0.3) top = std::max(top, (double)g.y[n]);
    }
    double lo = std::fabs(x.v) < 0.05 && top > -1e8 ? std::max(w.bladeMin, top - base) : w.bladeMin;
    x.blade = Cl(x.blade + Cl(x.in.blade, -1, 1) * w.bladeRate * dt, std::min(lo, x.blade), w.bladeMax);
    if (x.blade < 0) x.cut += std::fabs(x.v) * dt;
    if (x.v < 0.05) return;
    double edge = base + x.blade, area = g.step * g.step;
    for (size_t n : cells) if (g.y[n] > edge + 1e-4 && x.carried < w.bladeCap) { double d = std::min((double)g.y[n] - edge, (w.bladeCap - x.carried) / area); g.y[n] -= (float)d; x.carried += d * area; w.cutM3 += d * area; w.earthDirty = true; }
    for (size_t n : cells) if (g.y[n] < edge - 1e-4 && x.carried > 1e-6) { double d = std::min(edge - (double)g.y[n], x.carried / area); g.y[n] += (float)d; x.carried -= d * area; w.fillM3 += d * area; w.earthDirty = true; }
}

// the ground under one wheel: its bend over a tyre's length and over the wheelbase (1/m), as nav.cpp's Bend
static double YAt(const CostGrid& g, V2 p) {
    double fx = Cl((p.x - g.x0) / g.step, 0, g.w - 1.001), fz = Cl((p.z - g.z0) / g.step, 0, g.h - 1.001); int x = (int)fx, z = (int)fz; fx -= x; fz -= z;
    const float* y = &g.y[(size_t)z * g.w + x]; return (y[0] * (1 - fx) + y[1] * fx) * (1 - fz) + (y[g.w] * (1 - fx) + y[g.w + 1] * fx) * fz;
}
static void Jolts(SimM& x, double t, const CostGrid& g) {
    if (x.kind != Kind::Hauler || std::fabs(x.v) < 0.3 || !g.In(x.p, 8)) return;
    Geometry G = x.G(); V2 hinge = x.p - Dir(x.hf) * G.lf; double k = 0;
    for (auto ax : {std::make_pair(x.p, x.hf), std::make_pair(hinge - Dir(x.HR()) * G.lr, x.HR())}) for (double side : {-1.1, 1.1}) {
        V2 u = Dir(ax.second), w = ax.first + Left(ax.second) * side; double y0 = YAt(g, w);
        k = std::max({k, std::fabs(YAt(g, w + u) + YAt(g, w - u) - 2 * y0), std::fabs(YAt(g, w + u * 2.5) + YAt(g, w - u * 2.5) - 2 * y0) / 6.25});
    }
    double a = k * x.v * x.v; bool full = x.kg > 5000; x.worstJolt = std::max(x.worstJolt, a);
    if (a > (full ? 9 : 14) && t >= x.stallT) { x.stallT = t + 0.8; x.stalls++; x.v *= 0.2; x.engineDelay = 3; x.engine = 0; }
    if (t < x.joltT || a < 4) return;   // (one hole is one jolt)
    x.joltT = t + 0.8; if (getenv("FLEET_DBG")) printf("      jolt %.1f m/s2 at %.1f,%.1f, %.2f m/s, bend %.2f\n", a, x.p.x, x.p.z, x.v, k);
    if (full) { double lost = std::max(500.0, 0.1 * x.kg); x.kg -= lost; x.spiltKg += lost; x.spills++; }
}

void World::Step(double dt) {
    t += dt;
    if (earth && earthDirty && t - lastSurvey > surveyEvery) Resurvey();
    if (ore && oreDirty && t - lastOreSurvey > surveyEvery) OreSurvey();
    // people wander about where they stand
    for (auto& x : m) if (x.kind == Kind::Person) {
        if (x.pause > 0) { x.pause -= dt; continue; }
        V2 d = x.walkTo - x.p; double l = Len(d);
        if (l < 0.3) { std::uniform_real_distribution<double> u(-12, 12); x.walkTo = x.p + V2{u(rng), u(rng)}; x.pause = 5 + u(rng) + 12; continue; }
        x.p = x.p + d * (std::min(l, 1.2 * dt) / l); x.hf = HeadingOf(d);
    }
    // the stand-in loader (Steady Loader's side of fleet_link.h)
    for (auto& L : loaders) {
        SimM* lm = Find(L.name); if (!lm) continue;
        if (L.digger) {   // the excavator's setup, as digger_glue.inl runs it
            FleetDiggerSetup q{}; const bool got = board.DiggerGet(L.name.c_str(), &q) == 1;
            auto put = [&](int st, const char* note) { FleetDiggerSetup s{}; s.version = FLEET_LINK_VERSION; s.state = st; snprintf(s.kind, sizeof s.kind, "excavator/9"); snprintf(s.note, sizeof s.note, "%s", note);
                for (int k = 0; k < 4; k++) { s.input[k] = st == FLEET_DIGGER_DONE ? k + 2 : -1; s.sign[k] = k & 1 ? -1 : 1; s.rate[k] = st == FLEET_DIGGER_DONE ? 0.5 + 0.1 * k : 0; }
                if (st == FLEET_DIGGER_DONE) { s.bucket_open = 0.7; s.bucket_curl = -1.9; s.reach_min = L.reachMin; s.reach_max = L.reachMax; s.tail = 1.8; }
                board.DiggerPut(L.name.c_str(), &s); };
            bool clear = seated != L.name; for (auto& x : m) if (x.kind == Kind::Person && Dist(x.p, lm->p) <= 15) clear = false;
            if (L.setupT >= 0) {
                if (!got || (q.state != FLEET_DIGGER_ASKED && q.state != FLEET_DIGGER_RUNNING)) L.setupT = -1;   // the board no longer asks: it lets go, and says nothing
                else if (!clear) { L.setupT = -1; put(FLEET_DIGGER_FAILED, "stopped: somebody came near"); }
                else if (t - L.setupT > L.setupSeconds) { L.setupT = -1; if (L.setupFails) put(FLEET_DIGGER_FAILED, "no control moved the swing (9 tried)"); else put(FLEET_DIGGER_DONE, "reach 2.8 to 5.5 m"); }
            } else if (got && q.state == FLEET_DIGGER_ASKED) {
                if (clear) { L.setupT = t; L.setupBegun++; put(FLEET_DIGGER_RUNNING, "moving each control a little: stand clear"); }
                else if (std::fmod(t, 0.5) < 1.0 / 60) put(FLEET_DIGGER_ASKED, "waits: everybody must stand clear of its reach (15 m or more)");
            }
        }
        FleetLoaderOrder o; FleetLoaderReport r{}; r.version = FLEET_LINK_VERSION;
        int have = board.LoaderOrder(L.name.c_str(), &o);
        L.goingTo = lm->p;
        auto thinStop = [&] {   // (thin) nothing to dig here: stopped until the dig place moves
            if (!L.thin) return false;
            V2 at{o.dig_x, o.dig_z};
            if (!L.thinSet || Dist(at, L.thinAt) > 0.05) {
                L.thinSet = true; L.thinAt = at; L.emptyN = 0;
                if (L.sticky && !FaceAhead(at, o.dig_heading) && !OreAhead(at, o.dig_heading)) L.emptyN = 3;   // (the words stay as they were)
                else if (L.problem.find("move the dig place") != std::string::npos) L.problem.clear();
            }
            if (L.emptyN < 3) return false;
            L.problem = "the bucket comes up empty: move the dig place"; L.state = "stopped"; L.loading.clear(); L.bucketsIn = 0; L.pouring = false; return true;
        };
        if (!have || !o.active) { L.state = have ? "stopped" : "no job"; }
        else if (!thinStop()) {
            V2 dig{o.dig_x, o.dig_z}; L.dig_h = o.dig_heading;
            const FleetLoaderTruck* ready = nullptr;
            std::string veto, vkey;
            for (int i = 0; i < o.truck_count; i++) if (o.trucks[i].ready && !L.refuses && (L.loading.empty() || L.loading == o.trucks[i].name)) {
                if (L.judges) if (SimM* tr = Find(o.trucks[i].name)) {   // as Steady Loader (game.cpp ReadHauler, ready.h)
                    V2& sp = L.stillP[tr->name]; int& sn = L.stillN[tr->name]; if (Dist(sp, tr->p) > 0.05) { sp = tr->p; sn = 0; } else sn++;
                    sl::Stance st; st.stillN = sn; const CostGrid* gr = hills ? hills.get() : board.Ground();
                    if (gr) {   // its rear frame: behind the hinge, along its rear heading
                        const Geometry G = tr->G(); const double hr = tr->HR(); const V2 hinge = tr->p - Dir(tr->hf) * G.lf, f = Dir(hr), l = Left(hr); double sx = 0, sz = 0; int n = 0;
                        for (double a = -G.lr - 2; a <= 0.01; a += 0.5) for (double w : {-1.4, 0.0, 1.4}) { V2 q = hinge + f * a + l * w; if (!gr->In(q, 1)) continue; int k = gr->At(q); sx += gr->gx[k]; sz += gr->gz[k]; n++; }
                        if (n) { sx /= n; sz /= n; double al = sx * f.x + sz * f.z, cr = sx * l.x + sz * l.z, k = 1 / std::sqrt(1 + al * al + cr * cr); st.roll = cr * k; st.pitch = al * k; }
                    }
                    const bool begun = L.loading == tr->name && L.bucketsIn > 0; sl::Readiness rd = sl::Judge(st, begun);
                    if (!rd.ready) { if (vkey.empty()) { vkey = tr->name + "/" + std::to_string((int)rd.why); veto = sl::WhyNotTaken(tr->name, rd, true, 0, 45); }
                                     if (rd.why == sl::NotReady::Leans || rd.why == sl::NotReady::Nose) L.worstLeanDeg = std::max(L.worstLeanDeg, rd.deg); continue; }
                }
                ready = &o.trucks[i];
            }
            if (L.judges) {   // its reason, once the same one has lasted 2 s (game.cpp: u.veto)
                if (vkey != L.vetoKey) { L.vetoKey = vkey; L.vetoT = t; L.problem.clear(); }
                else if (!vkey.empty() && t - L.vetoT > 2 && L.problem.empty()) { L.problem = veto; if (veto.find("deg") != std::string::npos) L.refusedLean++; }
                else if (!vkey.empty() && !L.problem.empty() && L.problem != veto && veto.find("deg") != std::string::npos) L.problem = veto;
            }
            if (!ready && !L.loading.empty()) { if (L.pouring) L.dropped++; L.pouring = false; L.loading.clear(); L.bucketsIn = 0; }   // the truck went
            if (!ready && L.waits) {
                // as Steady Loader: to the pile, 5 s there, and full back out 7 m to wait for a truck
                V2 target = dig;
                if (!L.full) { if (Dist(lm->p, dig) < 0.3) { if (L.digT < 0) L.digT = t; if (t - L.digT > 5) { L.full = true; lm->kg = 5200; L.digT = -1; L.waitAt = dig - Dir(o.dig_heading) * 7; } } }
                if (L.full) target = L.waitAt;
                const bool there = Dist(lm->p, target) < 0.05;
                if (L.full && there && L.clears) {   // Steady Loader's MakeWay (core.h), on what the board publishes
                    FleetLoadWay lw; memset(&lw, 0, sizeof lw); lw.size = sizeof lw;
                    if (board.LoadWay(L.name.c_str(), &lw)) {
                        sl::In in; for (int i = 0; i < lw.count; i++) in.way.push_back({lw.pts[i].x, lw.pts[i].z}); in.wayHalf = lw.half_width;
                        if (lw.waiter[0]) { in.waiter = lw.waiter; in.waited = lw.waited; for (int i = 0; i < lw.waiter_count; i++) in.waiterWay.push_back({lw.waiter_pts[i].x, lw.waiter_pts[i].z}); }
                        if (L.clears == 2) { in.way.clear(); in.waiterWay.clear(); }
                        const sl::Pose me{{lm->p.x, lm->p.z}, o.dig_heading, 0}; sl::Site st; st.set = true; st.p = {dig.x, dig.z}; st.h = o.dig_heading;
                        std::string say; bool asked = false;
                        auto spots = L.keeper.Decide(t, in, me, st, [&] { return std::vector<sl::Box>{sl::Box{st.p + sl::Dir(st.h) * 5.5, st.h, 14, 5}}; }, nullptr, say, asked);
                        if (!say.empty() && getenv("CLEARDBG")) printf("      [%.0f] %s: %s\n", t, L.name.c_str(), say.c_str());
                        if (!spots.empty()) { L.waitAt = {spots[0].p.x, spots[0].p.z}; L.madeWay++; L.keeper.cool = t + 15 + Dist(lm->p, L.waitAt) / 2.0; }   // (as Steady Loader: not again for 15 s once there)
                    }
                }
                V2 d = target - lm->p; double l = Len(d); L.goingTo = L.still ? lm->p : target; if (l > 0.05 && !L.still) lm->p = lm->p + d * (std::min(l, 2.0 * dt) / l);
                lm->hf = o.dig_heading; L.state = !L.full ? "digging" : there ? "full, waiting for a truck" : "making way for a truck";
            } else if (!ready) {
                // dig: in and out at the pile, the bucket fills
                double ph = std::fmod(t, 14.0); V2 target = ph < 7 ? dig : dig - Dir(o.dig_heading) * 7;
                V2 d = target - lm->p; double l = Len(d); L.goingTo = L.still ? lm->p : target; if (l > 0.05 && !L.still) lm->p = lm->p + d * (std::min(l, 2.0 * dt) / l);
                lm->hf = o.dig_heading; lm->kg = ph > 6 ? 5200 : lm->kg;
                L.state = lm->kg > 4000 ? "full, waiting for a truck" : "digging";
            } else {
                SimM* tr = Find(ready->name);
                if (L.loading != ready->name) { L.loading = ready->name; L.bucketsIn = 0; L.t0 = t; }
                // stand beside the truck's body, facing it, and drop a bucket every bucketSeconds
                V2 bed = tr ? tr->p - Dir(tr->HR()) * 4.8 : dig;
                V2 spot = tr ? bed + Left(tr->HR()) * 5.2 : dig;
                V2 d = spot - lm->p; double l = Len(d); L.goingTo = L.still ? lm->p : spot; if (l > 0.05 && !L.still) lm->p = lm->p + d * (std::min(l, 2.5 * dt) / l);
                if (tr) lm->hf = HeadingOf(bed - lm->p);
                if (L.pours && !L.pouring && t - L.t0 > bucketSeconds - 1.5) { L.pouring = true; if (tr) Bucket(L, *tr, dig, o.dig_heading); }
                if (t - L.t0 > bucketSeconds) {
                    L.t0 = t; L.bucketsIn++; if (tr && !L.pours) Bucket(L, *tr, dig, o.dig_heading); lm->kg = 0; L.pouring = false; L.full = false;
                    if (L.bucketsIn >= o.buckets_per_truck) { snprintf(r.done_truck, sizeof r.done_truck, "%s", L.loading.c_str()); L.loading.clear(); L.bucketsIn = 0; }
                }
                L.state = L.pouring ? "dumping" : "loading";
            }
        }
        {   // its plan, as Steady Loader publishes it (FleetBoardPutPlan): the line to where it goes now, at its speed, and the ground it digs on
            FleetPlan pl; memset(&pl, 0, sizeof pl); pl.size = sizeof pl; snprintf(pl.name, sizeof pl.name, "%s", L.name.c_str()); pl.half_width = 1.6f;
            if (have && o.active) { pl.zone_x = (float)o.dig_x; pl.zone_z = (float)o.dig_z; pl.zone_r = 9; }
            V2 to = L.goingTo; double l = Dist(lm->p, to);
            if (l > 0.5) for (double d = 0; d <= l + 1e-6 && pl.count < FLEET_PLAN_PTS; d += std::max(1.0, l / 20)) { V2 q = lm->p + (to - lm->p) * (d / l); pl.pts[pl.count++] = {(float)q.x, (float)q.z, (float)(d / 2.0)}; }
            board.LoaderPlan(L.name.c_str(), &pl);
        }
        snprintf(r.state, sizeof r.state, "%s", L.state.c_str());
        snprintf(r.loading, sizeof r.loading, "%s", L.loading.c_str());
        r.buckets_in = L.bucketsIn; r.bucket_kg = lm->kg; snprintf(r.problem, sizeof r.problem, "%s", L.problem.c_str());
        board.LoaderReport(L.name.c_str(), &r);
    }
    // the board drives; anything it did not write to this tick keeps its last inputs (as the game's machines do)
    for (auto& x : m) if (x.remote && (x.newsT < 0 || (x.news && t - x.newsT >= x.newsEvery - 1e-9))) { x.newsT = t; x.newsP = x.p; x.newsH = x.hf; x.newsG = x.g; }
#ifdef _WIN32
    lastControls = board.Tick(Snap()); std::vector<Controls> cs = lastControls;   // (no thread CPU clock here: tickCpu stays 0)
#else
    Snapshot snap = Snap(); timespec t0, t1; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t0);
    std::vector<Controls> cs = board.Tick(snap);
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t1); tickCpu = (t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) * 1e-6; lastControls = cs;
#endif
    for (auto& c : cs) if (SimM* x = Find(c.name)) { x->in = c; x->driven = true; }
    auto boards = [&](const SimM& x) { auto r = board.Runs().find(x.name); return (r != board.Runs().end() && r->second.controlling) || std::fabs(x.v) > 0.01; };   // a loader the board drives somewhere (or that rolls out after it), not its stand-in
    for (auto& x : m) if (x.kind != Kind::Loader || loaders.empty() || boards(x)) { Physics(x, dt, slip, hills.get(), *this); if (jolts && hills) Jolts(x, t, *hills); }
    for (auto& x : m) if (x.kind == Kind::Dozer) Blade(*this, x, dt);
    if (!ruts.d.empty()) for (auto& x : m) if ((x.kind == Kind::Hauler || x.kind == Kind::Truck) && std::fabs(x.v) > 0.05) Wear(x, dt);
    if (onStep) onStep(*this);
}

// a hauler's tyres: 2.4 m apart, 0.6 m wide; the front axle, and the rear tandem (two tyres over the same ground)
void World::Wear(const SimM& x, double dt) {
    Geometry G = x.G(); V2 hinge = x.p - Dir(x.hf) * G.lf; double ds = std::fabs(x.v) * dt, full = x.kg > 5000 ? 2 : 1;
    struct Axle { V2 c; double h; int n; } ax[2] = {{x.p, x.hf, 1}, {G.lr > 0 ? hinge - Dir(x.HR()) * G.lr : hinge, G.lr > 0 ? x.HR() : x.hf, 2}};
    for (const Axle& a : ax) for (double side : {-1.2, 1.2}) {
        V2 c = a.c + Left(a.h) * side, f = Dir(a.h) * (x.v >= 0 ? 1.0 : -1.0), l = Left(a.h);
        int i0 = (int)std::floor((c.x - 0.7 - ruts.x0) / ruts.cell), i1 = (int)std::ceil((c.x + 0.7 - ruts.x0) / ruts.cell);
        int k0 = (int)std::floor((c.z - 0.7 - ruts.z0) / ruts.cell), k1 = (int)std::ceil((c.z + 0.7 - ruts.z0) / ruts.cell);
        for (int k = std::max(0, k0); k <= std::min(ruts.h - 1, k1); k++) for (int i = std::max(0, i0); i <= std::min(ruts.w - 1, i1); i++) {
            V2 q{ruts.x0 + (i + 0.5) * ruts.cell, ruts.z0 + (k + 0.5) * ruts.cell}; double along = Dot(q - c, f), lat = Dot(q - c, l);
            if (along <= 0 && along > -ds && std::fabs(lat) <= 0.3) ruts.d[(size_t)k * ruts.w + i] += (float)(ruts.perPass * full * a.n);   // its centre passed under the tyre this tick
        }
    }
}
void World::RutArea(V2 lo, V2 hi) {
    ruts.x0 = lo.x; ruts.z0 = lo.z; ruts.w = (int)std::ceil((hi.x - lo.x) / ruts.cell); ruts.h = (int)std::ceil((hi.z - lo.z) / ruts.cell); ruts.d.assign((size_t)ruts.w * ruts.h, 0);
}
double World::RutMax(std::function<bool(V2)> skip, V2* at) const {
    double best = 0;
    for (int k = 0; k < ruts.h; k++) for (int i = 0; i < ruts.w; i++) {
        float d = ruts.d[(size_t)k * ruts.w + i]; if (d <= best) continue;
        V2 q{ruts.x0 + (i + 0.5) * ruts.cell, ruts.z0 + (k + 0.5) * ruts.cell}; if (skip && skip(q)) continue;
        best = d; if (at) *at = q;
    }
    return best;
}

double World::MinClearance(std::string* who) const {
    // each machine as a row of discs along its two halves
    struct Disc { V2 c; double r; const SimM* o; };
    std::vector<Disc> ds;
    for (auto& x : m) {
        if (x.kind == Kind::Person) { ds.push_back({x.p, 0.4, &x}); continue; }
        Geometry G = GeometryOf(x.kind);
        V2 hinge = x.p - Dir(x.hf) * G.lf;
        for (double k = -0.8; k <= G.lf + 0.01; k += 1.0) ds.push_back({x.p - Dir(x.hf) * k, 1.35, &x});
        for (double k = 0.8; k <= G.lr + 2.6; k += 1.0) ds.push_back({hinge - Dir(x.HR()) * k, 1.35, &x});
    }
    double best = 1e9;
    for (size_t i = 0; i < ds.size(); i++) for (size_t j = i + 1; j < ds.size(); j++) {
        if (ds[i].o == ds[j].o) continue;
        // the loader works right beside the truck it loads: not counted. Nor are pairs the board drives neither of.
        if ((ds[i].o->kind == Kind::Loader) != (ds[j].o->kind == Kind::Loader)) continue;
        if (!ds[i].o->driven && !ds[j].o->driven) continue;
        // a (simulated) person who walks into a standing truck is not the board's doing
        if (ds[i].o->kind == Kind::Person && std::fabs(ds[j].o->v) < 0.2) continue;
        if (ds[j].o->kind == Kind::Person && std::fabs(ds[i].o->v) < 0.2) continue;
        double d = Dist(ds[i].c, ds[j].c) - ds[i].r - ds[j].r;
        if (d < best) { best = d; if (who) *who = ds[i].o->name + " / " + ds[j].o->name; }
    }
    return best;
}

void World::Quarry(int trucks, bool startJob) {
    Add("large_loader_2", {0, -8}, 0);
    loaders.push_back(FakeLoader{"large_loader_2"});
    // haulers parked nose to tail on the yard lane east of the pit, facing it
    for (int i = 0; i < trucks; i++) Add("hauler_" + std::to_string(i + 2), {75.0 + 16 * i, -30.0}, -90);
    Add("walker", {-140, -70}, 0);
    Add("walker_2", {-30, 10}, 0);
    { SimM& d = Add("dozer_2", {-60, 25}, 30); d.steer = Obs::Steer::Tracks; d.geom = {1.5, 1.5, 0.5, 6}; d.geomKnown = d.canDrive = true; }   // drivable: it can grade the roads
    Add("truck", {60, 40}, -90);
    auto cmd = [&](const char* j) { Json c; std::string e; Json::Parse(j, c, &e); Json r = board.Command(c); if (!r["ok"].Bool()) fprintf(stderr, "sim: %s -> %s\n", j, r.Dump().c_str()); return r; };
    cmd(R"({"op":"dig.here","loader":"large_loader_2","x":0,"z":0,"h":0})");
    // in from the west along a two-lane road; out forward round a loop; one long one-lane stretch to the dump
    cmd(R"({"op":"road.set","name":"Pit road","oneLane":false,"pts":[[-20,-15],[-60,-15],[-80,-40]]})");
    cmd(R"({"op":"road.set","name":"Pit loop","oneLane":false,"pts":[[20,-15],[40,-30],[20,-50],[-40,-45],[-80,-40]]})");
    cmd(R"({"op":"road.set","name":"Narrow cut","oneLane":true,"pts":[[-80,-40],[-120,-80],[-160,-100],[-200,-110]]})");
    cmd(R"({"op":"road.set","name":"Dump road","oneLane":false,"pts":[[-200,-110],[-230,-130],[-260,-150]]})");
    cmd(R"({"op":"place.set","kind":"dump","name":"North tip","x":-285,"z":-168,"h":-123.7})");
    cmd(R"({"op":"place.set","kind":"park","name":"Yard","x":70,"z":-70,"h":90})");
    std::string trucksJ; for (int i = 0; i < trucks; i++) trucksJ += std::string(i ? "," : "") + "\"hauler_" + std::to_string(i + 2) + "\"";
    int dumpId = 0; { Json s; Json::Parse(board.State(true), s); for (size_t i = 0; i < s["places"].Size(); i++) if (s["places"][i]["kind"].Str() == "dump") dumpId = (int)s["places"][i]["id"].Num(); }
    char b[400]; snprintf(b, sizeof b, R"({"op":"job.set","id":1,"name":"Pit to north tip","dump":%d,"buckets":2,"trucks":[%s]})", dumpId, trucksJ.c_str());
    cmd(b);
    if (startJob) cmd(R"({"op":"job.start","id":1})");
}

}  // namespace sim
