#include "sim.h"
#include <cstdio>
#include <cstring>

namespace sim {

SimM& World::Add(const std::string& name, V2 p, double hDeg) {
    SimM x; x.name = name; x.kind = KindFromName(name); x.p = p; x.hf = hDeg * DEG; x.walkTo = p;
    m.push_back(x); return m.back();
}

Snapshot World::Snap() const {
    Snapshot s; s.t = t; s.seated = seated;
    for (auto& x : m) {
        Obs o; o.name = x.name; o.kind = x.kind; o.p = x.p; o.y = x.y; o.headingKnown = true; o.h = x.hf; o.g = x.g;
        o.vKnown = true; o.v = x.v;
        o.drivable = x.kind == Kind::Hauler || x.kind == Kind::Loader;
        o.bedKnown = x.kind == Kind::Hauler; o.bedDeg = x.bed;
        o.kgKnown = x.kind == Kind::Hauler || x.kind == Kind::Loader; o.kg = x.kg;
        o.nctl = 6; o.ctl[0] = (float)x.in.drive; o.ctl[1] = (float)x.in.steer; o.ctl[2] = (float)x.in.tip; o.ctl[4] = (float)x.in.brake; o.ctl[5] = (float)x.in.park;
        s.m.push_back(o);
    }
    return s;
}

static void Physics(SimM& x, double dt, double slip) {
    if (x.kind == Kind::Person) return;
    Geometry G = GeometryOf(x.kind);
    // hinge: hydraulic, towards the asked angle at 0.9 rad/s (large_loader.toml steer_rate)
    double want = -Cl(x.in.steer, -1, 1) * G.gmax;
    double dg = Cl(want - x.g, -0.9 * dt, 0.9 * dt);
    // drive: up to 2 m/s^2, brakes 4.5 m/s^2, rolling drag, top speed 9 m/s; the park brake holds it
    double a = 2.0 * Cl(x.in.drive, -1, 1) - 0.25 * x.v;
    double brake = std::max(Cl(x.in.brake, 0, 1), Cl(x.in.park, 0, 1));
    double nv = x.v + a * dt;
    double bdv = 4.5 * brake * dt;
    if (brake > 0) { if (std::fabs(nv) <= bdv) nv = 0; else nv -= bdv * (nv > 0 ? 1 : -1); }
    if (std::fabs(nv) < 0.02 && std::fabs(x.in.drive) < 0.05) nv = 0;
    x.v = Cl(nv, -4, 9);
    double ds = x.v * dt;
    double h0 = x.hf;
    x.hf += (slip * ds * std::sin(x.g) + G.lr * dg) / (G.lf * std::cos(x.g) + G.lr);
    x.g += dg;
    x.p = x.p + Dir(0.5 * (h0 + x.hf)) * ds;
    x.hf = Wrap(x.hf);
    // dump body: 8 deg/s up to 56, down at 10 deg/s; the load runs out once it is past 35 deg
    if (x.kind == Kind::Hauler) {
        if (x.in.tip > 0.1) x.bed = std::min(56.0, x.bed + 8 * dt);
        else if (x.in.tip < -0.1) x.bed = std::max(0.0, x.bed - 10 * dt);
        if (x.bed > 35) x.kg = std::max(0.0, x.kg - 9000 * dt);
    }
}

void World::Step(double dt) {
    t += dt;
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
        FleetLoaderOrder o; FleetLoaderReport r{}; r.version = FLEET_LINK_VERSION;
        int have = board.LoaderOrder(L.name.c_str(), &o);
        if (!have || !o.active) { L.state = have ? "stopped" : "no job"; }
        else {
            V2 dig{o.dig_x, o.dig_z}; L.dig_h = o.dig_heading;
            const FleetLoaderTruck* ready = nullptr;
            for (int i = 0; i < o.truck_count; i++) if (o.trucks[i].ready && (L.loading.empty() || L.loading == o.trucks[i].name)) ready = &o.trucks[i];
            if (!ready && !L.loading.empty()) { L.loading.clear(); L.bucketsIn = 0; }   // the truck went
            if (!ready) {
                // dig: in and out at the pile, the bucket fills
                double ph = std::fmod(t, 14.0); V2 target = ph < 7 ? dig : dig - Dir(o.dig_heading) * 7;
                V2 d = target - lm->p; double l = Len(d); if (l > 0.05) lm->p = lm->p + d * (std::min(l, 2.0 * dt) / l);
                lm->hf = o.dig_heading; lm->kg = ph > 6 ? 5200 : lm->kg;
                L.state = lm->kg > 4000 ? "full, waiting for a truck" : "digging";
            } else {
                SimM* tr = Find(ready->name);
                if (L.loading != ready->name) { L.loading = ready->name; L.bucketsIn = 0; L.t0 = t; }
                // stand beside the truck's body, facing it, and drop a bucket every bucketSeconds
                V2 bed = tr ? tr->p - Dir(tr->HR()) * 4.8 : dig;
                V2 spot = tr ? bed + Left(tr->HR()) * 5.2 : dig;
                V2 d = spot - lm->p; double l = Len(d); if (l > 0.05) lm->p = lm->p + d * (std::min(l, 2.5 * dt) / l);
                if (tr) lm->hf = HeadingOf(bed - lm->p);
                if (t - L.t0 > bucketSeconds) {
                    L.t0 = t; L.bucketsIn++; if (tr) tr->kg += 5200; lm->kg = 0;
                    if (L.bucketsIn >= o.buckets_per_truck) { snprintf(r.done_truck, sizeof r.done_truck, "%s", L.loading.c_str()); L.loading.clear(); L.bucketsIn = 0; }
                }
                L.state = "loading";
            }
        }
        snprintf(r.state, sizeof r.state, "%s", L.state.c_str());
        snprintf(r.loading, sizeof r.loading, "%s", L.loading.c_str());
        r.buckets_in = L.bucketsIn; r.bucket_kg = lm->kg;
        board.LoaderReport(L.name.c_str(), &r);
    }
    // the board drives; anything it did not write to this tick keeps its last inputs (as the game's machines do)
    std::vector<Controls> cs = board.Tick(Snap());
    for (auto& c : cs) if (SimM* x = Find(c.name)) { x->in = c; x->driven = true; }
    for (auto& x : m) if (x.kind != Kind::Loader || loaders.empty()) Physics(x, dt, slip);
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
    Add("dozer_2", {-60, 25}, 30);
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
