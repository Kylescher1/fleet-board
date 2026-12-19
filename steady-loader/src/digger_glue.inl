// Steady Loader: the game glue for excavators (digger.h), included by game.cpp inside its namespace after everything the loaders use.
// An excavator works only for a Fleet Board job, and only once its setup has been run (the board asks for it: see "setup" below):
//   seen:  a machine of the mods' class (builds.h dataVtable) whose bodies are an excavator's (mod_digger.inl). Its controls are its own
//          list, written at row + MOD_INPUTS + 4 k, as Fleet Board writes a mod's dump truck's (seen working in the game).
//   setup: asked by the board (FleetBoardDiggerGet says ASKED: a job with it was started before it was set up, or its Set up button)
//          while nobody sits in it and nobody stands near: each control that may be a joint's is moved a little each way and the joints
//          watched (digger.h Setup). How far it has got, and at the end what it found, goes back to the board, which keeps it with its
//          plan (FleetBoardDiggerPut). Once the board no longer asks (the job stopped, STOP, Cancel), it lets go of the levers at once.
//   job:   the board's order (dig place, trucks, buckets per truck), as for a loader; the cycle is digger.h's Digger.
// NOT seen in the game yet: any of it on a real excavator. The game's own excavator is used only if it turns out to be of the mods'
// class; otherwise a line in the log says what it is, and the board is told it cannot be worked.
#include "mod_digger.inl"
// (digger.h is included at the top of game.cpp, outside its namespace)

struct DigUnit {
    std::string name, kind; uintptr_t m = 0; int idx = -1; bool mine = true;
    ModDigger md; dig::Setup setup; dig::Digger core; BoardLink link;
    bool ordered = false, active = false, go = false, failed = false, setupOn = false, calOk = false, writing = false;
    bool keepFail = false; int keepT = 0;   // keepFail: stopped because its dig place is in a keep-out zone (over once it is not)
    std::vector<int> used;                         // the controls it writes
    int sayT = 0, pollT = 0, brake = -1; unsigned ver = 0; std::string problem, calKind, setupSaid;
    std::map<std::string, int> ids;
    int Id(const std::string& n) { return ids.emplace(n, (int)ids.size() + 1).first->second; }
    std::string NameOf(int id) const { for (auto& k : ids) if (k.second == id) return k.first; return ""; }
};
std::map<std::string, std::unique_ptr<DigUnit>> diggers;
struct DigSeen { uintptr_t spec = 0; ModDigger md; bool probed = false; unsigned askT = 0; };
std::map<uintptr_t, DigSeen> digSeen;
std::vector<std::pair<DigUnit*, int>> digNow;      // this step's excavators and their place in the machine list

// "delivered_drm_ex55_2" is a "drm_ex55": what a setup is kept for, with the number of its controls
std::string DigKind(const std::string& nm, size_t nCtl) {
    std::string k = nm; if (k.compare(0, 10, "delivered_") == 0) k = k.substr(10);
    size_t u = k.find_last_of('_'); if (u != std::string::npos && u + 1 < k.size() && k.find_first_not_of("0123456789", u + 1) == std::string::npos) k.resize(u);
    return k + "/" + std::to_string(nCtl);
}
// the controls worth trying for each joint, by name, and those it may try for any (not travel, brakes, locks, the engine...)
void DigCandidates(const std::vector<std::string>& c, std::array<std::vector<int>, dig::NJ>& cand, std::vector<int>& rest, int& brake) {
    auto has = [](const std::string& s, const char* w) { return s.find(w) != std::string::npos; };
    static const char* names[dig::NJ][6] = {{"swing", "slew", "swing_ctl", "slew_ctl", "rotate", "house"}, {"boom", "boom_ctl", "lift", "boom_lift", "raise", ""},
                                            {"stick", "arm", "arm_ctl", "stick_ctl", "dipper", "crowd"}, {"curl", "bucket", "bucket_ctl", "curl_ctl", "tilt", ""}};
    brake = -1;
    for (int k = 0; k < (int)c.size(); k++) {
        const std::string& s = c[k];
        if (s == "brake" || s == "track_brake" || s == "brakes") { brake = k; continue; }
        bool deny = false; for (const char* w : {"track", "drive", "travel", "throttle", "brake", "park", "range", "horn", "lock", "detach", "attach", "second", "hold", "engine", "start", "light", "lamp", "gear", "blade", "rotator", "gripper", "thumb", "boom_swing", "offset"}) deny = deny || has(s, w);
        if (deny) continue;
        bool named = false; for (int j = 0; j < dig::NJ; j++) for (const char* w : names[j]) if (w[0] && s == w) { cand[j].push_back(k); named = true; }
        if (!named) rest.push_back(k);
    }
}

// what the core sees: the house, the arm's three pins, the four angles
bool ReadDigger(DigUnit& u, dig::DIn& in, std::string& bad) {
    uintptr_t live = 0; if (!Rd(u.m + MOD_BODIES, live) || !live) { bad = "its parts cannot be read"; return false; }
    auto at = [&](int i) { return live - u.m + MOD_BODY_EACH * (uintptr_t)i + 0x20; };
    Frame base, house, boom, stick, bucket;
    if (!ReadFrame(u.m, at(u.md.base), base) || !ReadFrame(u.m, at(u.md.house), house) || !ReadFrame(u.m, at(u.md.boom), boom) || !ReadFrame(u.m, at(u.md.stick), stick) || !ReadFrame(u.m, at(u.md.bucket), bucket)) { bad = "its parts cannot be read"; return false; }
    // the angle of a part against the one it hangs on: how far its forward is turned up, seen in that one's frame (0 as in its file)
    auto rel = [](const Frame& p, const Frame& c) { double up = 0, fw = 0; for (int i = 0; i < 3; i++) { up += (double)c.R[2][i] * p.R[1][i]; fw += (double)c.R[2][i] * p.R[2][i]; } return atan2(up, fw); };
    auto world = [](const Frame& f, const float* q) { dig::V3 v; double o[3]; for (int i = 0; i < 3; i++) o[i] = f.P[i] + q[0] * f.R[0][i] + q[1] * f.R[1][i] + q[2] * f.R[2][i]; v.x = o[0]; v.y = o[1]; v.z = o[2]; return v; };
    in.c = At(house); in.cy = house.P[1]; in.yaw = Yaw(house);
    in.ang[dig::SWING] = Wrap(Yaw(house) - Yaw(base)); in.ang[dig::BOOM] = rel(house, boom); in.ang[dig::STICK] = rel(boom, stick); in.ang[dig::BUCKET] = rel(stick, bucket);
    in.B = world(boom, u.md.pin[0]); in.S = world(stick, u.md.pin[1]); in.K = world(bucket, u.md.pin[2]);
    if (fabs(house.R[1][1]) < 0.85) { bad = "it stands too steep to work (more than 30 degrees)"; return false; }
    return true;
}
// only the controls it works (every one the setup may try, or the four it found) and the brake: tracks and the rest are left alone
void DigWrite(DigUnit& u, uintptr_t row, const std::vector<double>& v, bool brakeOn) {
    auto put = [&](int k, double x) { if (k < 0 || k >= 32) return; float f = (float)Cl(std::isfinite(x) ? x : 0, -1, 1); WriteRaw(row + MOD_INPUTS + 4 * (uintptr_t)k, &f, 4); };
    for (int k : u.used) put(k, k < (int)v.size() ? v[k] : 0);
    put(u.brake, brakeOn ? 1 : 0); u.writing = true;
}
FleetDiggerSetup DigPut(const DigUnit& u, int state, const dig::Cal* c, const std::string& note) {
    FleetDiggerSetup s; memset(&s, 0, sizeof s); s.version = FLEET_LINK_VERSION; s.state = state; snprintf(s.kind, sizeof s.kind, "%s", u.kind.c_str());
    for (int j = 0; j < 4; j++) { s.input[j] = c ? c->input[j] : -1; s.sign[j] = c ? c->sign[j] : 0; s.rate[j] = c ? c->rate[j] : 0; }
    if (c) { s.bucket_open = c->open; s.bucket_curl = c->curl; s.reach_min = c->reachMin; s.reach_max = c->reachMax; s.tail = c->tail; }
    snprintf(s.note, sizeof s.note, "%s", note.c_str()); return s;
}

// in the machine list: is this one an excavator? (then it is kept for TickDiggers, and true)
bool SeeDigger(size_t i, uintptr_t m, const std::string& nm, bool mine) {
    uintptr_t vt = 0, spec = 0; bool data = B->dataVtable() && exeBase && Rd(m, vt) && vt == exeBase + B->dataVtable() && Rd(m + MOD_SPEC, spec) && spec;
    DigSeen& s = digSeen[m];
    if (!data) {
        if (IsStock(nm, "excavator") && !s.probed) { s.probed = true; ml->Log(MOD, "%s: the game's own excavator is not of the class of machines that mods bring on this build (vtable exe+0x%llX): its joints cannot be read, so it cannot be worked", nm.c_str(), (unsigned long long)(vt - exeBase)); }
        if (IsStock(nm, "excavator") && ++s.askT % 60 == 1) {   // a setup asked for one: it fails, and the board says why
            static BoardLink link; FleetDiggerSetup q{};
            if (link.DiggerGet(nm.c_str(), &q) && (q.state == FLEET_DIGGER_ASKED || q.state == FLEET_DIGGER_RUNNING)) {
                FleetDiggerSetup f{}; f.version = FLEET_LINK_VERSION; f.state = FLEET_DIGGER_FAILED; for (int j = 0; j < 4; j++) f.input[j] = -1;
                snprintf(f.note, sizeof f.note, "Steady Loader cannot read this excavator's arm (the game's own excavator is not built like the mods' machines): use a mod excavator");
                link.DiggerPut(nm.c_str(), f);
            }
        }
        return false;
    }
    if (s.spec != spec) {
        s.spec = spec; s.md = ReadModDigger(m, spec);
        if (s.md.ok) { std::string c; for (auto& n : s.md.ctl) c += (c.empty() ? "" : ", ") + n; ml->Log(MOD, "%s: an excavator; its controls: %s", nm.c_str(), c.c_str()); }
        else if (IsStock(nm, "excavator") || nm.find("excav") != std::string::npos) ml->Log(MOD, "%s: %s", nm.c_str(), s.md.why.c_str());
    }
    if (!s.md.ok) return false;
    auto& u = diggers[nm]; if (!u) { u = std::make_unique<DigUnit>(); u->name = nm; }
    if (u->md.spec != s.md.spec) { u->md = s.md; u->kind = DigKind(nm, s.md.ctl.size()); u->calOk = false; std::array<std::vector<int>, dig::NJ> c; std::vector<int> r; DigCandidates(u->md.ctl, c, r, u->brake); }
    u->m = m; u->idx = (int)i; u->mine = mine; digNow.push_back({u.get(), (int)i});
    return true;
}
// Alt+End: every excavator stops (a setup fails, a job's cycle waits until its job is paused and resumed); the next TickDigger
// writes its levers back to 0 once, since a mod's control holds the last value written
bool StopDiggers() {
    bool any = false;
    for (auto& kv : diggers) { DigUnit& u = *kv.second;
        if (u.setupOn) { u.setupOn = false; any = true; ml->Log(MOD, "%s: setup stopped by you", u.name.c_str()); u.link.DiggerPut(u.name.c_str(), DigPut(u, FLEET_DIGGER_FAILED, nullptr, "stopped by you (Alt+End)")); }
        if (u.go) { u.core.Stop("stopped by you"); u.go = false; u.failed = true; u.problem = "stopped by you"; any = true; }
    }
    return any;
}
// before the step's scan: does an excavator need the whole site seen (trucks, people)?
bool DiggersBusy() {
    bool any = false;
    for (auto& kv : diggers) { DigUnit& u = *kv.second; FleetLoaderOrder o{}; FleetDiggerSetup s{};
        if (u.go || u.setupOn || u.writing || u.ordered) { any = true; continue; }
        if (++u.pollT % 30 == 0 && (u.link.Order(u.name.c_str(), &o) || (u.link.DiggerGet(u.name.c_str(), &s) && s.state == FLEET_DIGGER_ASKED))) any = true; }
    return any;
}

void TickDigger(DigUnit& u, uintptr_t site, const Scene& sc, uintptr_t row, bool lost) {
    speaking = u.name;
    dig::DIn in; std::string bad; bool ok = ReadDigger(u, in, bad), seated = u.idx == sc.seat;
    FleetLoaderOrder o{}; u.ordered = u.link.Order(u.name.c_str(), &o); bool active = u.ordered && o.active;
    // the setup the board keeps, or asks for
    FleetDiggerSetup have{}; bool got = u.link.DiggerGet(u.name.c_str(), &have);
    if (got && have.state == FLEET_DIGGER_DONE && !u.calOk) {
        if (u.kind != have.kind) { if (!u.failed) ml->Log(MOD, "%s: its setup was made on a %s, and this is a %s: run the setup again", u.name.c_str(), have.kind, u.kind.c_str()); u.problem = "its setup was made on another kind of machine: stop its job and press Set up this excavator on the job card"; }
        else { dig::Cal c; c.ok = true; for (int j = 0; j < 4; j++) { c.input[j] = have.input[j]; c.sign[j] = have.sign[j] < 0 ? -1 : 1; c.rate[j] = have.rate[j]; } c.open = have.bucket_open; c.curl = have.bucket_curl; c.reachMin = have.reach_min; c.reachMax = have.reach_max; c.tail = have.tail;
            bool sane = true; for (int j = 0; j < 4; j++) sane = sane && c.input[j] >= 0 && c.input[j] < (int)u.md.ctl.size() && c.rate[j] > 0.01; if (sane) { u.core.cal = c; u.calOk = true; u.problem.clear(); } else u.problem = "its setup does not fit this machine: stop its job and press Set up this excavator on the job card"; }
    }
    if (got && have.state != FLEET_DIGGER_DONE) u.calOk = false;
    bool clear = true; if (ok) for (const V2& p : sc.people) clear = clear && Dist(p, in.c) > (u.calOk ? u.core.cal.reachMax : 12) + 3;
    if (got && have.state == FLEET_DIGGER_ASKED && !u.setupOn && ok && !seated && u.mine && !lost && canStart) {
        if (!clear) { if (++u.sayT >= 30) { u.sayT = 0; u.link.DiggerPut(u.name.c_str(), DigPut(u, FLEET_DIGGER_ASKED, nullptr, "waits: everybody must stand clear of its reach (15 m or more)")); } }
        else { std::array<std::vector<int>, dig::NJ> c; std::vector<int> r; DigCandidates(u.md.ctl, c, r, u.brake); u.setup.Start((int)u.md.ctl.size(), c, r); u.used = r; for (auto& l : c) u.used.insert(u.used.end(), l.begin(), l.end()); u.setupOn = true; u.go = false; u.calOk = false; u.setupSaid.clear();
            ml->Log(MOD, "%s: setup: moving each control a little to see what it does (stand clear)", u.name.c_str()); u.link.DiggerPut(u.name.c_str(), DigPut(u, FLEET_DIGGER_RUNNING, nullptr, "moving each control a little: stand clear")); }
    }
    // ---- the setup run
    if (u.setupOn && (!got || (have.state != FLEET_DIGGER_ASKED && have.state != FLEET_DIGGER_RUNNING))) {   // the board took its ask back
        u.setupOn = false; DigWrite(u, row, std::vector<double>(u.md.ctl.size(), 0.0), true); u.writing = false; ml->Log(MOD, "%s: setup stopped: the board no longer asks for it", u.name.c_str()); return;
    }
    if (u.setupOn) {
        std::string why = !ok ? bad : seated ? "you got in" : !clear ? "somebody came near" : lost ? "it cannot tell where you are" : !u.mine ? "another player's game runs it" : "";
        if (!why.empty()) { u.setupOn = false; DigWrite(u, row, std::vector<double>(u.md.ctl.size(), 0.0), true); u.writing = false; ml->Log(MOD, "%s: setup stopped: %s", u.name.c_str(), why.c_str()); u.link.DiggerPut(u.name.c_str(), DigPut(u, FLEET_DIGGER_FAILED, nullptr, "stopped: " + why)); return; }
        std::vector<double> v = u.setup.Tick(in); DigWrite(u, row, v, true); run.push_back(u.idx); runSite = site;
        if (std::string d = u.setup.Doing(); !d.empty() && d != u.setupSaid) { u.setupSaid = d; u.link.DiggerPut(u.name.c_str(), DigPut(u, FLEET_DIGGER_RUNNING, nullptr, d + " (stand clear)")); }   // how far it has got, for the job card
        if (u.setup.Done() || u.setup.Failed()) {
            u.setupOn = false; DigWrite(u, row, std::vector<double>(v.size(), 0.0), true);
            for (auto& s : u.setup.tried) ml->Log(MOD, "%s: setup: %s", u.name.c_str(), s.c_str());
            if (u.setup.Done()) { u.core.cal = u.setup.Result(); u.calOk = true; ml->Log(MOD, "%s: setup done: %s", u.name.c_str(), u.core.cal.note.c_str()); u.link.DiggerPut(u.name.c_str(), DigPut(u, FLEET_DIGGER_DONE, &u.core.cal, u.core.cal.note)); }
            else { ml->Log(MOD, "%s: setup failed: %s", u.name.c_str(), u.setup.Why().c_str()); u.link.DiggerPut(u.name.c_str(), DigPut(u, FLEET_DIGGER_FAILED, nullptr, u.setup.Why())); }
        }
        return;
    }
    // ---- the job
    if (u.ordered && u.link.Changed(o)) { if (u.go) u.core.Stop("the job changed"); u.go = false; u.failed = false; u.problem.clear(); }
    if (!active) { if (u.failed && !u.ordered) u.failed = false; }
    if (ok) {   // the trucks, as Steady Loader's loaders see them; the board's says which is ready
        const FleetLoaderTruck* first = u.ordered ? BoardLink::ReadyTruck(o) : nullptr; std::string now = u.NameOf(u.core.loadTruck);
        if (u.ordered) for (int i = 0; i < o.truck_count && i < FLEET_MAX_TRUCKS; i++) if (o.trucks[i].ready && now == o.trucks[i].name) first = &o.trucks[i];
        for (auto& h : sc.haulers) { Truck k = h.k; k.id = u.Id(h.name); bool it = first && h.name == first->name; k.ready = k.ready && it; if (it) k.had = std::max(0, o.buckets_per_truck - first->buckets_wanted); k.want = std::max(1, o.buckets_per_truck);
            if (Dist(k.p, in.c) < 40) in.trucks.push_back(k); }
        in.people = sc.people;
        Grid g; double y; if (u.ordered && ReadGrid(site, g) && GroundAt(g, {o.dig_x, o.dig_z}, y)) { in.groundOk = true; in.groundY = y; }
    }
    // it never drives, so a keep-out zone matters only where it digs: looked at once a second, working or not. A zone drawn over
    // its dig place stops it where it is; moved, switched off or deleted again, it goes on by itself
    if (u.ordered && ++u.keepT % 60 == 1) {
        std::string keepIn; unsigned seq = 0; u.link.KeepOuts(seq, [&](const char* n, const float* x, const float* z, int c) { std::vector<V2> p; for (int i = 0; i < c; i++) p.push_back(V2{x[i], z[i]}); if (keepIn.empty() && InPoly(p, V2{o.dig_x, o.dig_z})) keepIn = n; });
        const std::string why = keepIn.empty() ? "" : "its dig place is in keep-out zone " + keepIn + " on the board's map: move the dig place or the zone";
        if (!why.empty() && (!u.failed || u.keepFail) && why != u.problem) { if (u.go) { u.core.Stop("a keep-out zone"); u.go = false; } u.failed = u.keepFail = true; u.problem = why; ml->Log(MOD, "%s: stops: %s", u.name.c_str(), why.c_str()); }
        else if (why.empty() && u.keepFail) { if (u.failed) ml->Log(MOD, "%s: its dig place is clear of keep-out zones now: goes on", u.name.c_str()); u.failed = u.keepFail = false; u.problem.clear(); }
    }
    bool want = active && u.calOk && ok && !seated && !lost && u.mine && canStart && !u.failed;
    if (want && !u.go) {
        u.core.digP = {o.dig_x, o.dig_z}; u.core.digSet = true; u.core.log = &CoreLog; u.core.cfg.clearance = Number("height over the truck", 0.4, 0.2, 1.2) + 0.1;
        if (!u.core.Start(in)) { u.failed = true; u.problem = u.core.why; ml->Log(MOD, "%s: %s", u.name.c_str(), u.problem.c_str()); want = false; }
        else for (auto& k : in.trucks) if (k.ready) { std::string w = u.core.Reachable(in, k); if (!w.empty()) ml->Log(MOD, "%s: %s", u.name.c_str(), w.c_str()); }
    }
    if (!want && u.go) { u.core.Stop(seated ? "you are in it" : !active ? "told to wait" : !ok ? bad.c_str() : "it may not work now"); }
    u.go = want;
    if (u.go) {
        u.used.assign(u.core.cal.input, u.core.cal.input + dig::NJ);
        std::vector<double> v = u.core.Tick(in, (int)u.md.ctl.size()); DigWrite(u, row, v, true); run.push_back(u.idx); runSite = site;
        if (u.core.TakeHonk()) { std::string t = u.NameOf(u.core.doneTruck); ml->Log(MOD, "%s: %s is full", u.name.c_str(), t.c_str()); u.link.Done(t.c_str()); }
        if (u.core.state == dig::D_OFF) { u.go = false; u.failed = true; u.problem = u.core.why; }
    } else if (u.writing && u.mine) { DigWrite(u, row, std::vector<double>(u.md.ctl.size(), 0.0), !seated); u.writing = false; }   // let go once: everything held still (seated: the brake left off for you)
    // ---- what the board shows
    if (u.ordered && ++u.sayT >= 10) {
        u.sayT = 0;
        std::string say = seated ? "you are in it" : lost ? "waits: it cannot tell where you stand" : !ok ? "cannot work" : !u.calOk ? "not set up" : u.failed ? "stopped" : !active ? "standing by" : u.core.held ? "waits: somebody is within its reach" : u.core.Doing();
        std::string pb = !ok ? bad : !u.calOk ? (u.problem.empty() ? "not set up yet: Start its job (it sets itself up first) or press Set up this excavator on the job card" : u.problem) : u.failed ? u.problem + " (pause and resume the job to try again)" : "";
        bool beside = u.core.state == dig::D_TO_TRUCK || u.core.state == dig::D_DUMP; std::string t = beside ? u.NameOf(u.core.loadTruck) : "";
        u.link.Say(say.c_str(), 0, t.c_str(), t.empty() ? 0 : u.core.bucketsIn, pb.c_str());
    }
}
void TickDiggers(uintptr_t site, const Scene& sc, uintptr_t cb, size_t nctl, bool lost) {
    for (auto it = diggers.begin(); it != diggers.end();) { bool here = false; for (auto& d : digNow) here |= d.first == it->second.get(); it = here ? std::next(it) : diggers.erase(it); }
    for (auto& d : digNow) if ((size_t)d.second < nctl) TickDigger(*d.first, site, sc, cb + B->row * (size_t)d.second, lost);
}
