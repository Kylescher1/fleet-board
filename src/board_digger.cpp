// Fleet Board: excavators as a job's loader. Steady Loader works them (its digger.h): it digs at the job's dig place, swings to the
// truck at the load place and empties the bucket over its body. Which control works which joint is found by a setup run that the
// controls lab asks for; the board keeps what it found (fleet_link.h FleetDiggerSetup) with its plan, and starts a job whose loader is
// an excavator only once that is done.
#include "nav.h"
#include <cstring>

namespace fb {

bool Board::IsDigger(const std::string& n) const {
    if (n.empty()) return false;
    if (const MachineView* m = Mach(n)) if (m->o.kind == Kind::Excavator) return true;
    return diggerCals.count(n) > 0;
}
std::string Board::DiggerNotReady(const std::string& n) const {
    if (!IsDigger(n)) return "";
    auto it = diggerCals.find(n);
    if (it == diggerCals.end() || it->second.s.state != FLEET_DIGGER_DONE)
        return n + " is an excavator that has not been set up yet: open its Controls lab and press Set up the excavator (it moves each control a little to learn which does what), then start the job";
    return "";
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
    DiggerCal& c = diggerCals[machine]; int was = c.s.state; std::string wasNote = c.s.note;
    c.s = *in; c.s.kind[sizeof c.s.kind - 1] = 0; c.s.note[sizeof c.s.note - 1] = 0; c.putT = now;
    if (in->state == FLEET_DIGGER_DONE) { Log(1, "%s: excavator set up: %s", machine, c.s.note); dirty = true; }
    else if (in->state == FLEET_DIGGER_FAILED && was != FLEET_DIGGER_FAILED) Log(2, "%s: excavator setup failed: %s", machine, c.s.note);
    else if (in->state != was || wasNote != c.s.note) Log(0, "%s: excavator setup: %s", machine, c.s.note);
    if (const Job* j = JobOfLoader(machine)) loaders[machine].orderVersion++, (void)j;
}
Json Board::DiggerJ(const std::string& n) const {
    Json o = Json::Obj(); auto it = diggerCals.find(n);
    static const char* st[] = {"none", "asked", "running", "done", "failed"};
    if (it == diggerCals.end()) { o.Set("state", "none"); return o; }
    const FleetDiggerSetup& s = it->second.s; o.Set("state", st[s.state >= 0 && s.state <= 4 ? s.state : 0]); o.Set("note", std::string(s.note)); o.Set("kind", std::string(s.kind));
    if (s.state == FLEET_DIGGER_DONE) {
        Json j = Json::Arr(); static const char* nm[] = {"swing", "boom", "stick", "bucket"};
        for (int k = 0; k < 4; k++) { Json x = Json::Obj(); x.Set("joint", nm[k]); x.Set("input", s.input[k]); x.Set("sign", s.sign[k]); x.Set("degS", std::round(s.rate[k] / DEG)); j.Push(x); }
        o.Set("joints", j); o.Set("reachMin", s.reach_min); o.Set("reachMax", s.reach_max); o.Set("tail", s.tail);
        double lo, hi; if (DiggerBand(n, lo, hi)) { o.Set("digFrom", lo); o.Set("digTo", hi); }
    }
    // asked, and Steady Loader has not answered for a while: say so
    if (s.state == FLEET_DIGGER_ASKED && it->second.askT >= 0 && now - it->second.askT > 5 && it->second.putT < it->second.askT) o.Set("note", std::string("waiting for Steady Loader to start it: is the Steady Loader mod installed and on, and is nobody in the excavator?"));
    return o;
}
Json Board::DiggerCommand(const std::string& op, const Json& c) {
    auto Err = [](const std::string& e) { Json o = Json::Obj(); o.Set("ok", false); o.Set("error", e); return o; };
    std::string n = c["name"].Str(); if (n.empty()) return Err("which excavator?");
    if (op == "digger.setup") {   // the controls lab: run the setup (Steady Loader does it when nobody is in it or near it)
        if (!host) return Err("only the host's game can run a setup");
        if (const Job* j = JobOfLoader(n); j && j->active && !j->paused) return Err("pause or stop " + j->name + " first");
        if (!IsDigger(n)) return Err(n + " is not an excavator the board knows");
        DiggerCal& d = diggerCals[n]; d.s = FleetDiggerSetup(); d.s.version = FLEET_LINK_VERSION; d.s.state = FLEET_DIGGER_ASKED; snprintf(d.s.note, sizeof d.s.note, "asked: get out and stand 15 m clear; Steady Loader then moves each control a little"); d.askT = now;
        Log(1, "%s: excavator setup asked for", n.c_str()); Json o = Json::Obj(); o.Set("ok", true); return o;
    }
    if (op == "digger.forget") {
        if (const Job* j = JobOfLoader(n); j && j->active && !j->paused) return Err("pause or stop " + j->name + " first");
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
