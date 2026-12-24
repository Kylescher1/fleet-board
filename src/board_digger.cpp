// Fleet Board: excavators as a job's loader. Steady Loader works them (its digger.h): it digs at the job's dig place, swings to the
// truck at the load place and empties the bucket over its body. Which control works which joint is found by a setup run (about a
// minute: it moves each control a little). The board asks for that run itself when a job with a new excavator is started (and starts
// the job once it is done), or when the job card's Set up button is pressed; the controls lab can still ask for it. It keeps what was
// found (fleet_link.h FleetDiggerSetup) with its plan, per machine, and starts a job whose loader is an excavator only once that is done.
#include "nav.h"
#include <cstring>

namespace fb {

static const char* const SETUP_CLEAR = "get out of it and stand 15 m clear";
constexpr double SETUP_SLOPE = 0.21;     // its setup measures the arm's reach as it stands: on more of a slope than this (12 degrees) it is not asked for
constexpr double SETUP_PATIENCE = 600;   // s an asked-for setup may wait to begin (somebody near, Steady Loader not there) before it is given up

bool Board::IsDigger(const std::string& n) const {
    if (n.empty()) return false;
    if (const MachineView* m = Mach(n)) if (m->o.kind == Kind::Excavator) return true;
    return diggerCals.count(n) > 0;
}
std::string Board::DiggerCannot(const std::string& n) const {
    const MachineView* m = Mach(n); if (m && m->o.kind == Kind::Loader) return m->o.digWhyNot;   // a mod's wheel loader that cannot be read
    if (!m || !IsDigger(n)) return "";
    if (!m->o.digWhyNot.empty()) return m->o.digWhyNot;
    if (m->o.remote) return "another player's game runs it, and only that game could work it";
    return "";
}
// asked, and not begun: what the board itself sees holding it (Steady Loader says only that somebody is near); "" when nothing
std::string Board::DiggerWaits(const std::string& n) const {
    auto it = diggerCals.find(n); if (it == diggerCals.end() || it->second.s.state != FLEET_DIGGER_ASKED) return "";
    const MachineView* m = Mach(n); std::string who; double nearest = 1e9;
    if (m) for (auto& kv : mach) if (kv.second.o.kind == Kind::Person && now - kv.second.seen < 2) if (double r = Dist(kv.second.o.p, m->o.p); r < 15 && r < nearest) { nearest = r; who = kv.first; }
    if (seated == n) return "waits: you are in it. Get out and walk 15 m away";
    char b[200]; if (!who.empty()) { snprintf(b, sizeof b, "waits: %s is %.0f m from it; everybody must stand 15 m clear", who.c_str(), nearest); return b; }
    if (it->second.askT >= 0 && now - it->second.askT > 5 && it->second.putT < it->second.askT) return "waiting for Steady Loader to begin: is the Steady Loader mod installed and on?";
    return "";
}
std::string Board::DiggerNotReady(const std::string& n) const {
    if (!IsDigger(n)) return "";
    if (std::string w = DiggerCannot(n); !w.empty()) return n + " cannot be a loader: " + w;
    auto it = diggerCals.find(n); const int st = it == diggerCals.end() ? FLEET_DIGGER_NONE : it->second.s.state;
    std::string note = it == diggerCals.end() ? std::string() : std::string(it->second.s.note);
    if (std::string w = DiggerWaits(n); !w.empty()) note = w;
    if (st == FLEET_DIGGER_DONE) return "";
    if (st == FLEET_DIGGER_ASKED) return "setting up " + n + ": " + (note.empty() ? std::string(SETUP_CLEAR) : note);
    if (st == FLEET_DIGGER_RUNNING) return "setting up " + n + ": " + (note.empty() ? std::string("stand clear") : note);
    if (st == FLEET_DIGGER_FAILED) return n + "'s setup failed: " + (note.empty() ? std::string("no reason given") : note) + ". Press Start (or Set up) to try again";
    return n + " is an excavator that is not set up yet: Start sets it up first (about a minute: " + SETUP_CLEAR + ")";
}
// ask for its setup run (the job card's Set up, Start with it not set up, the controls lab). Steady Loader begins it only with nobody in
// it and nobody within 15 m; the board refuses at once what it can see itself
std::string Board::DiggerAsk(const std::string& n) {
    if (!host) return "only the host's game can run a setup";
    if (!IsDigger(n)) return n + " is not an excavator the board knows";
    if (std::string w = DiggerCannot(n); !w.empty()) return n + " cannot be set up: " + w;
    const MachineView* m = Mach(n); if (!m) return n + " is not on this site";
    if (seated == n) return "get out of " + n + " first: its setup moves the arm, and never with anyone in it";
    if (ground && ground->In(m->o.p, 2)) {
        const int i = ground->At(m->o.p); const double s = std::hypot(ground->gx[i], ground->gz[i]);
        if (s > SETUP_SLOPE) { char b[220]; snprintf(b, sizeof b, "%s stands on a slope of about %.0f degrees: drive it onto flat ground (under 12 degrees) first, since its setup measures the arm's reach as it stands", n.c_str(), std::atan(s) / DEG); return b; }
    }
    DiggerCal& d = diggerCals[n];
    if (d.s.state == FLEET_DIGGER_ASKED || d.s.state == FLEET_DIGGER_RUNNING) return "";   // (asked already)
    d.s = FleetDiggerSetup(); d.s.version = FLEET_LINK_VERSION; d.s.state = FLEET_DIGGER_ASKED; snprintf(d.s.note, sizeof d.s.note, "%s; it then moves each control a little", SETUP_CLEAR); d.askT = now; d.runT = -1; d.fresh = false;
    Log(1, "%s: excavator setup asked for (%s)", n.c_str(), SETUP_CLEAR);
    return "";
}
// a job that waited for its excavator's setup no longer does (stopped, deleted, another loader): the ask is taken back. A setup
// already running stops (Steady Loader lets go of the levers once the board no longer asks for it)
void Board::DiggerWithdraw(Job& j, const char* why) {
    if (!j.startAfterSetup) return;
    j.startAfterSetup = false;
    auto it = diggerCals.find(j.loader); if (it == diggerCals.end()) return;
    FleetDiggerSetup& s = it->second.s;
    if (s.state == FLEET_DIGGER_ASKED || s.state == FLEET_DIGGER_RUNNING) {
        Log(1, "%s: excavator setup %s: %s", j.loader.c_str(), s.state == FLEET_DIGGER_RUNNING ? "stopped part way" : "no longer asked for", why);
        s.state = FLEET_DIGGER_NONE; snprintf(s.note, sizeof s.note, "not set up (%s)", why);
    }
}
// each tick: an excavator's setup that has just been done fits its job's dig and load places to the reach it found, and a job that
// waited for it starts; one that failed, or waited too long to begin, is given up with the reason on the job card
void Board::DiggerTick() {
    for (auto& kv : diggerCals) {
        DiggerCal& d = kv.second;
        if (d.s.state == FLEET_DIGGER_ASKED && d.askT >= 0 && now - d.askT > SETUP_PATIENCE) {
            d.s.state = FLEET_DIGGER_FAILED; snprintf(d.s.note, sizeof d.s.note, "it did not begin within %.0f minutes: was somebody within 15 m, or in it, or is Steady Loader not on?", SETUP_PATIENCE / 60);
            Log(2, "%s: excavator setup given up: %s", kv.first.c_str(), d.s.note);
        }
        if (!d.fresh) continue;
        d.fresh = false; Job* j = JobOfLoader(kv.first); if (!j || j->site) continue;   // (an ore site's dig place moves by itself)
        const MachineView* m = Mach(kv.first); Place* dig = FindPlace(j->dig); Place* lp = FindPlace(j->load); if (!m || !dig) continue;
        V2 p = dig->p; DiggerSnapDig(kv.first, p); dig->p = p;
        double lo = d.s.reach_min, hi = d.s.reach_max - 0.3;
        if (lp) { V2 bed = lp->p - Dir(lp->h) * 4.8; double r = Len(bed - m->o.p);
            if (r < lo || r > hi) { V2 o = lp->p; double oh = lp->h; DiggerLoadSpot(kv.first, dig->p, *lp); PlacePathsMoved(*lp, o, oh); dirty = true;
                Log(1, "%s moved beside %s: a truck's body there was %.1f m from it, and it reaches %.1f to %.1f m", lp->name.c_str(), kv.first.c_str(), r, lo, hi); } }
        dirty = true;
    }
    for (auto& j : jobs) {
        if (!j.startAfterSetup) continue;
        auto it = diggerCals.find(j.loader); const int st = j.loader.empty() || it == diggerCals.end() ? FLEET_DIGGER_NONE : it->second.s.state;
        if (st == FLEET_DIGGER_ASKED || st == FLEET_DIGGER_RUNNING) continue;
        j.startAfterSetup = false;
        if (st == FLEET_DIGGER_DONE) {
            Json c = Json::Obj(); c.Set("op", "job.start"); c.Set("id", j.id); const std::string name = j.name, l = j.loader;
            Json r = CommandLocked(c);   // (may add to jobs: j is not used after this)
            if (r["ok"].Bool()) { Log(1, "%s is set up: %s starts", l.c_str(), name.c_str()); dirty = true; }
            else Log(2, "%s is set up, but %s did not start: %s", l.c_str(), name.c_str(), r["error"].Str().c_str());
            break;   // (the next one next tick)
        }
        if (st == FLEET_DIGGER_FAILED) Log(2, "%s did not start: %s's setup failed: %s", j.name.c_str(), j.loader.c_str(), it->second.s.note);
    }
}
int Board::DiggerGet(const char* machine, FleetDiggerSetup* out) {
    if (!machine || !out) return 0;
    std::lock_guard<std::mutex> l(mu);
    auto it = diggerCals.find(machine); if (it == diggerCals.end()) return 0;
    *out = it->second.s; out->version = FLEET_LINK_VERSION; return 1;
}
void Board::DiggerPut(const char* machine, const FleetDiggerSetup* in) {
    if (!machine || !in || in->version != FLEET_LINK_VERSION) return;
    std::lock_guard<std::mutex> l(mu);
    auto at = diggerCals.find(machine); const int was = at == diggerCals.end() ? FLEET_DIGGER_NONE : at->second.s.state;
    const bool asked = was == FLEET_DIGGER_ASKED || was == FLEET_DIGGER_RUNNING;
    if (!asked && in->state != FLEET_DIGGER_DONE) return;   // the ask was taken back meanwhile (job stopped, STOP): its news is old
    DiggerCal& c = diggerCals[machine]; std::string wasNote = c.s.note;
    if (in->state == FLEET_DIGGER_RUNNING && was != FLEET_DIGGER_RUNNING) c.runT = now;
    c.s = *in; c.s.kind[sizeof c.s.kind - 1] = 0; c.s.note[sizeof c.s.note - 1] = 0; c.putT = now;
    if (in->state == FLEET_DIGGER_DONE) { Log(1, "%s: excavator set up: %s", machine, c.s.note); dirty = true; c.fresh = true; }
    else if (in->state == FLEET_DIGGER_FAILED && was != FLEET_DIGGER_FAILED) Log(2, "%s: excavator setup failed: %s", machine, c.s.note);
    else if (in->state != was || wasNote != c.s.note) Log(0, "%s: excavator setup: %s", machine, c.s.note);
    if (const Job* j = JobOfLoader(machine)) loaders[machine].orderVersion++, (void)j;
}
Json Board::DiggerJ(const std::string& n) const {
    Json o = Json::Obj(); auto it = diggerCals.find(n);
    static const char* st[] = {"none", "asked", "running", "done", "failed"};
    if (std::string w = DiggerCannot(n); !w.empty()) o.Set("cannot", w);   // never a loader: the page says why
    for (const Job& j : jobs) if (j.loader == n && j.startAfterSetup) o.Set("thenStart", j.name);   // Start was pressed: its job starts once it is set up
    if (it == diggerCals.end()) { o.Set("state", "none"); return o; }
    const FleetDiggerSetup& s = it->second.s; o.Set("state", st[s.state >= 0 && s.state <= 4 ? s.state : 0]); o.Set("note", std::string(s.note)); o.Set("kind", std::string(s.kind));
    if (s.state == FLEET_DIGGER_RUNNING && it->second.runT >= 0) o.Set("for", std::floor(now - it->second.runT));
    if (s.state == FLEET_DIGGER_ASKED && it->second.askT >= 0) o.Set("for", std::floor(now - it->second.askT));
    if (s.state == FLEET_DIGGER_DONE) {
        Json j = Json::Arr(); static const char* nm[] = {"swing", "boom", "stick", "bucket"};
        for (int k = 0; k < 4; k++) { Json x = Json::Obj(); x.Set("joint", nm[k]); x.Set("input", s.input[k]); x.Set("sign", s.sign[k]); x.Set("degS", std::round(s.rate[k] / DEG)); j.Push(x); }
        o.Set("joints", j); o.Set("reachMin", s.reach_min); o.Set("reachMax", s.reach_max); o.Set("tail", s.tail);
        double lo, hi; if (DiggerBand(n, lo, hi)) { o.Set("digFrom", lo); o.Set("digTo", hi); }
    }
    if (s.state == FLEET_DIGGER_ASKED) if (std::string w = DiggerWaits(n); !w.empty()) o.Set("note", w);
    return o;
}
Json Board::DiggerCommand(const std::string& op, const Json& c) {
    auto Err = [](const std::string& e) { Json o = Json::Obj(); o.Set("ok", false); o.Set("error", e); return o; };
    std::string n = c["name"].Str(); if (n.empty()) return Err("which excavator?");
    if (op == "digger.setup") {   // the job card's Set up, the controls lab: run the setup (Steady Loader does it when nobody is in it or near it)
        if (const Job* j = JobOfLoader(n); j && j->active && !j->paused) return Err("pause or stop " + j->name + " first");
        if (std::string w = DiggerAsk(n); !w.empty()) return Err(w);
        Json o = Json::Obj(); o.Set("ok", true); return o;
    }
    if (op == "digger.cancel") {   // the setup asked for (or running) is not wanted after all; a job waiting for it does not start
        auto it = diggerCals.find(n); bool live = it != diggerCals.end() && (it->second.s.state == FLEET_DIGGER_ASKED || it->second.s.state == FLEET_DIGGER_RUNNING);
        if (Job* j = JobOfLoader(n); j && j->startAfterSetup) DiggerWithdraw(*j, "cancelled");
        else if (live) { Log(1, "%s: excavator setup cancelled", n.c_str()); it->second.s.state = FLEET_DIGGER_NONE; snprintf(it->second.s.note, sizeof it->second.s.note, "not set up (cancelled)"); }
        Json o = Json::Obj(); o.Set("ok", true); return o;
    }
    if (op == "digger.forget") {
        if (const Job* j = JobOfLoader(n); j && j->active && !j->paused) return Err("pause or stop " + j->name + " first");
        if (Job* j = JobOfLoader(n)) DiggerWithdraw(*j, "its setup was forgotten");
        diggerCals.erase(n); Log(1, "%s: excavator setup forgotten", n.c_str()); Json o = Json::Obj(); o.Set("ok", true); return o;
    }
    return Err("unknown op '" + op + "'");
}
void Board::DiggersToPlan(Json& plan) const {
    Json a = Json::Arr();
    for (auto& kv : diggerCals) {
        const FleetDiggerSetup& s = kv.second.s; if (s.state != FLEET_DIGGER_DONE) continue;
        Json x = Json::Obj(); x.Set("name", kv.first); x.Set("kind", std::string(s.kind)); x.Set("note", std::string(s.note));
        Json in = Json::Arr(), sg = Json::Arr(), rt = Json::Arr(); for (int k = 0; k < 4; k++) { in.Push(s.input[k]); sg.Push(s.sign[k]); rt.Push(s.rate[k]); }
        x.Set("input", in); x.Set("sign", sg); x.Set("rate", rt); x.Set("open", s.bucket_open); x.Set("curl", s.bucket_curl); x.Set("reachMin", s.reach_min); x.Set("reachMax", s.reach_max); x.Set("tail", s.tail);
        a.Push(x);
    }
    plan.Set("excavators", a);
}
// (a setup belongs to the machine, not to the plan: a plan without any, or the plan cleared, keeps those the board has)
void Board::DiggersFromPlan(const Json& plan) {
    if (!plan.Has("excavators")) return;
    diggerCals.clear();
    for (size_t i = 0; i < plan["excavators"].Size(); i++) {
        const Json& x = plan["excavators"][i]; std::string n = x["name"].Str(); if (n.empty() || x["input"].Size() != 4) continue;
        FleetDiggerSetup s{}; s.version = FLEET_LINK_VERSION; s.state = FLEET_DIGGER_DONE; snprintf(s.kind, sizeof s.kind, "%s", x["kind"].Str().c_str()); snprintf(s.note, sizeof s.note, "%s", x["note"].Str().c_str());
        bool ok = true;
        for (int k = 0; k < 4; k++) { s.input[k] = (int)x["input"][k].Num(-1); s.sign[k] = x["sign"][k].Num(1) < 0 ? -1 : 1; s.rate[k] = x["rate"][k].Num(0); ok = ok && s.input[k] >= 0 && s.input[k] < 32 && std::isfinite(s.rate[k]) && s.rate[k] > 0.01 && s.rate[k] < 10; }
        s.bucket_open = x["open"].Num(); s.bucket_curl = x["curl"].Num(); s.reach_min = x["reachMin"].Num(); s.reach_max = x["reachMax"].Num(); s.tail = x["tail"].Num();
        ok = ok && std::isfinite(s.bucket_open) && std::isfinite(s.bucket_curl) && s.reach_max > s.reach_min && s.reach_min > 0 && s.reach_max < 40;
        if (ok) diggerCals[n].s = s;
    }
}
// where a truck stands to be loaded by this excavator digging at `dig`: beside it, its body's middle within the bucket's reach, its
// front pointing away from the dig (so the bucket's way round from the dig to the body does not pass over its cab). The side with the
// better ground; with no setup yet, as for a mini excavator (its reach is not known).
bool Board::DiggerLoadSpot(const std::string& n, V2 dig, Place& lp) const {
    const MachineView* m = Mach(n); if (!m || !IsDigger(n)) return false;
    double lo = 2.8, hi = 5.2; auto it = diggerCals.find(n); if (it != diggerCals.end() && it->second.s.state == FLEET_DIGGER_DONE) { lo = it->second.s.reach_min; hi = it->second.s.reach_max - 0.3; }
    const double rb = std::max(lo + 0.3, 0.5 * (lo + hi)), toDig = Len(dig - m->o.p) > 0.5 ? HeadingOf(dig - m->o.p) : m->o.h, away = Wrap(toDig + PI);
    constexpr double BED_BACK_OF_FRONT = 4.8;   // a hauler's body's middle, behind its front axle (as the sim's stand-in loader has it)
    double best = 1e9;
    for (int side : {1, -1}) {
        V2 bed = m->o.p + Left(toDig) * (side * rb); Place q; q.kind = PlaceKind::Load; q.h = away; q.p = bed + Dir(away) * BED_BACK_OF_FRONT;
        double score = 0; if (ground) { Spot s = CheckSpot(*ground, PlaceKind::Load, q.p, q.h); score = s.level * 10 + s.score; }
        if (score < best) { best = score; lp.p = q.p; lp.h = q.h; }
    }
    return true;
}
// a truck coming to be loaded keeps this far from its own excavator's middle (Standing): its tail swing and a little more
double Board::DiggerKeep(const std::string& n) const {
    auto it = diggerCals.find(n); double tail = it != diggerCals.end() && it->second.s.state == FLEET_DIGGER_DONE && it->second.s.tail > 0.5 ? it->second.s.tail : 2.0;
    return tail + 0.6;
}

// (as steady-loader/src/digger.h Digger::Start: the bucket drags `drag` m in from the dig place, and must stay within its reach)
bool Board::DiggerBand(const std::string& n, double& lo, double& hi) const {
    auto it = diggerCals.find(n); if (it == diggerCals.end() || it->second.s.state != FLEET_DIGGER_DONE) return false;
    const FleetDiggerSetup& s = it->second.s; double drag = Cl(0.3 * s.reach_max, 0.8, 4.0);
    lo = s.reach_min + 0.5 * drag + 0.1; hi = s.reach_max - 0.3 - 0.5 * drag - 0.1; return hi > lo;
}
void Board::DiggerSnapDig(const std::string& n, V2& dig) {
    double lo, hi; const MachineView* m = Mach(n); if (!m || !DiggerBand(n, lo, hi)) return;
    V2 d = dig - m->o.p; double r = Len(d); if (r >= lo && r <= hi) return;
    V2 u = r > 0.3 ? d * (1 / r) : Dir(m->o.h); dig = m->o.p + u * Cl(r, lo, hi);
    Log(0, "%s: the dig place moved to %.1f m from it: it digs from %.1f to %.1f m out", n.c_str(), Cl(r, lo, hi), lo, hi);
}
std::string Board::DiggerDigOff(const std::string& n, V2 dig) const {
    double lo, hi; const MachineView* m = Mach(n); if (!m || !DiggerBand(n, lo, hi)) return "";
    double r = Len(dig - m->o.p); if (r >= lo - 0.3 && r <= hi + 0.3) return "";
    char b[200]; snprintf(b, sizeof b, "the dig place is %.1f m from %s, which digs from %.1f to %.1f m out: move the dig place (or the excavator)", r, n.c_str(), lo, hi); return b;
}

}  // namespace fb
