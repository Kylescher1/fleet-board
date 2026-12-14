// Fleet Board: the safety spotter. It watches every person on the site against every machine that moves, and:
//   - logs a NEAR MISS when a moving machine's body comes within `near` m of a person (each person and machine pair
//     once in 15 s). That covers machines a player drives as well as the board's own, which is the point: the
//     board's trucks already keep their distance (ObstacleLimit), people at the wheel are the ones it can't stop;
//   - warns about people standing on a road while board-driven machines are working on it;
//   - as a LAST RESORT (off by default for now: see Spotter), if a machine the board drives comes within `stop` m of someone while moving, it stops
//     everything (as STOP ALL). The trucks' own rules hold them 4 m and more away, so this only fires when those
//     rules failed: a person stepping out from behind something, a position read wrong, a bug.
// It only reads what Tick already has, ten times a second, and drives nothing itself.
#include "board.h"
#include <algorithm>
#include <cmath>

namespace fb {

static Json SErr(const std::string& e) { Json o = Json::Obj(); o.Set("ok", false); o.Set("error", e); return o; }
static Json SOk() { Json o = Json::Obj(); o.Set("ok", true); return o; }

void Board::SpotterReset() {   // site reloaded or switched: board time starts again, and nothing seen before applies
    spotT = -1; autoStoppedAt = -1e9; misses.clear(); missTotal = 0; missAt.clear(); still.clear(); onRoads.clear();
}
void Board::SpotterTick(std::vector<Controls>& out) {
    if (spotT >= 0 && now >= spotT && now - spotT < 0.1) return;   // (time gone backwards: look again at once)
    spotT = now;
    onRoads.clear();
    std::vector<const MachineView*> people, moving;
    for (auto& kv : mach) {
        const MachineView& m = kv.second;
        if (now - m.seen > 1 || IsPart(kv.first)) continue;
        if (m.o.kind == Kind::Person) {
            people.push_back(&m);
            auto st = still.find(kv.first);
            if (st == still.end() || Dist(st->second.p, m.o.p) > 0.3) still[kv.first] = Still{m.o.p, now};
        }
        else if (std::fabs(m.o.v) > 0.5 && kv.first != "walker_you") moving.push_back(&m);
    }
    auto drivenByBoard = [&](const std::string& n) {   // on a job or a goto, grading or feeding (board_works.cpp), or in a controls-lab test
        auto r = runs.find(n); if (r != runs.end() && r->second.controlling) return true;
        auto g = grades.find(n); if (g != grades.end() && g->second.controlling) return true;
        auto t = tests.find(n); return t != tests.end() && now < t->second.until;
    };
    for (const MachineView* p : people) {
        for (const MachineView* m : moving) {
            if (m->o.name == seated && p->o.name == "walker_you") continue;   // (the player is in it, not beside it)
            // its body as the trucks see it: nose, place, hinge, tail
            Geometry G = GeometryOf(m->o); double hr = m->o.h - m->o.g; V2 hinge = m->o.p - Dir(m->o.h) * G.lf;
            const V2 body[4] = {m->o.p + Dir(m->o.h) * 1.6, m->o.p, hinge, hinge - Dir(hr) * (G.lr + 2.2)};
            double d = 1e9; for (const V2& q : body) d = std::min(d, Dist(q, p->o.p));
            if (d >= spot.near && (!spot.autoStop || d >= spot.stop)) continue;
            bool driven = drivenByBoard(m->o.name);
            std::string key = p->o.name + "|" + m->o.name;
            auto it = missAt.find(key);
            if (it != missAt.end() && now - it->second <= 15) {   // the same pass: keep the closest it came
                for (auto m2 = misses.rbegin(); m2 != misses.rend(); ++m2) if (m2->person == p->o.name && m2->machine == m->o.name) { if (d < m2->dist) { m2->dist = d; m2->p = p->o.p; m2->speed = std::max(m2->speed, std::fabs(m->o.v) * 3.6); } m2->driven = m2->driven || driven; break; }
            } else {
                missAt[key] = now; missTotal++;
                NearMiss x; x.t = now; x.person = p->o.name; x.machine = m->o.name; x.p = p->o.p; x.dist = d; x.speed = std::fabs(m->o.v) * 3.6; x.driven = driven;
                misses.push_back(x); while (misses.size() > 40) misses.pop_front();
                Log(1, "near miss: %s passed %.1f m from %s at %.0f km/h%s", m->o.name.c_str(), d, p->o.name.c_str(), x.speed,
                    driven ? " (the board was driving it)" : m->o.name == seated ? " (you were driving)" : "");
            }
            // a figure that has not moved for 30 s may be a stale one (a guest who left, or got into a machine): it is
            // logged, but it never stops the site. The trucks' own rules still stop for it as for anybody.
            auto st = still.find(p->o.name); bool stale = st != still.end() && now - st->second.since > 30;
            if (driven && spot.autoStop && !stale && d < spot.stop && now - autoStoppedAt > 10) {
                autoStoppedAt = now;
                Json c = Json::Obj(); c.Set("op", "stopall"); CommandLocked(c);
                // The controls for this tick have already been computed.
                for (auto& input : out) {
                    input.drive = input.steer = input.tip = input.blade = 0;
                    input.brake = input.park = 1;
                }
                Log(2, "SPOTTER: %s came within %.1f m of %s while the board drove it: everything stopped", m->o.name.c_str(), d, p->o.name.c_str());
            }
        }
        // on a road with board traffic: a board-driven machine on the move within 60 m, on that same road
        auto onLine = [&](const std::vector<V2>& pts, V2 q, double w) { for (size_t i = 1; i < pts.size(); i++) { double t = SegT(pts[i - 1], pts[i], q); if (Dist(q, pts[i - 1] + (pts[i] - pts[i - 1]) * t) < w) return true; } return false; };
        auto check = [&](const std::string& name, const std::vector<V2>& pts) {
            if (pts.size() < 2 || !onLine(pts, p->o.p, 3.5)) return;
            for (const MachineView* m : moving) if (drivenByBoard(m->o.name) && Dist(m->o.p, p->o.p) < 60 && onLine(pts, m->o.p, 6)) { onRoads.push_back({p->o.name, name}); return; }
        };
        for (auto& r : roads) check(r.name.empty() ? "Road " + std::to_string(r.id) : r.name, r.pts);
        for (auto& r : staked) { auto pr = prefs.find(r.key); check(pr != prefs.end() && !pr->second.name.empty() ? pr->second.name : r.name, r.pts); }
    }
    for (auto it = missAt.begin(); it != missAt.end();) if (now - it->second > 60) it = missAt.erase(it); else ++it;
    for (auto it = still.begin(); it != still.end();) if (!mach.count(it->first)) it = still.erase(it); else ++it;
}

Json Board::SpotterJ() const {
    Json o = Json::Obj(), a = Json::Arr();
    for (auto it = misses.rbegin(); it != misses.rend(); ++it) {
        Json x = Json::Obj(); x.Set("ago", now - it->t); x.Set("person", it->person); x.Set("machine", it->machine);
        x.Set("x", it->p.x); x.Set("z", it->p.z); x.Set("dist", it->dist); x.Set("kmh", it->speed); x.Set("driven", it->driven); a.Push(x);
    }
    o.Set("misses", a); o.Set("total", missTotal);
    Json r = Json::Arr(); for (auto& pr : onRoads) { Json x = Json::Obj(); x.Set("person", pr.first); x.Set("road", pr.second); r.Push(x); } o.Set("onRoads", r);
    o.Set("near", spot.near); o.Set("stop", spot.stop); o.Set("autoStop", spot.autoStop);
    o.Set("stoppedAgo", autoStoppedAt > -1e8 ? Json(now - autoStoppedAt) : Json());
    return o;
}

Json Board::SpotterCommand(const Json& c) {
    std::string op = c["op"].Str();
    if (op == "spotter.clear") { misses.clear(); missTotal = 0; missAt.clear(); autoStoppedAt = -1e9; return SOk(); }
    if (op == "spotter.set") {
        if (c.Has("near")) spot.near = Cl(c["near"].Num(5), 2, 20);
        if (c.Has("stop")) spot.stop = Cl(c["stop"].Num(2.5), 1, 4);   // (never above the trucks' own 4 m: it would fire before they stop)
        if (c.Has("autoStop")) spot.autoStop = c["autoStop"].Bool(true);
        return SOk();
    }
    return SErr("unknown op '" + op + "'");
}

}  // namespace fb
