// Fleet Board: the road graph, routes and one-lane sections.
//
// Roads are polylines. Their points become graph nodes (points within 2.5 m of each other are one node, which is how
// two roads join: the browser snaps a new road's point onto an existing one). A ONE-LANE stretch carries traffic both
// ways but one way at a time. One-lane stretches that follow each other through plain bends (nodes with two edges)
// form a SECTION; a section ends at a junction, at a two-lane stretch, or at the road's end, which is where trucks
// can wait and pass each other. A truck must hold a section before it enters it: the section is free, or held by
// trucks going the same way (they follow each other). Sections that follow each other on a route with no room to
// wait between them (under 30 m) are taken together or not at all, so two trucks can never meet nose to nose.
#include "nav.h"
#include "manual.h"
#include <algorithm>
#include <cfloat>
#include <chrono>
#include <queue>
#include <cstddef>
#include <cstring>

namespace fb {

V2 Path::At(double s) const {
    if (pts.empty()) return {};
    if (s <= 0) return pts.front().p;
    if (s >= pts.back().s) return pts.back().p;
    auto it = std::lower_bound(pts.begin() + 1, pts.end(), s, [](const PathPt& p, double at) { return p.s < at; });
    size_t i = it - pts.begin();
    const PathPt &a = pts[i - 1], &b = pts[i];
    double k = b.s - a.s > 1e-9 ? (s - a.s) / (b.s - a.s) : 0;
    return a.p + (b.p - a.p) * k;
}
double Path::Project(V2 p, double from, double to, double* lateral) const {
    double best = DBL_MAX, bs = from, blat = 0;
    // Include the segment ending exactly at 'from' to preserve tie breaking at bends.
    auto start = std::lower_bound(pts.begin(), pts.end(), from, [](const PathPt& pt, double at) { return pt.s < at; });
    if (start != pts.begin()) --start;
    for (size_t i = start - pts.begin(); i + 1 < pts.size() && pts[i].s <= to; i++) {
        const PathPt &a = pts[i], &b = pts[i + 1];
        double t = SegT(a.p, b.p, p); V2 q = a.p + (b.p - a.p) * t; double d = Dist(p, q);
        double s = a.s + (b.s - a.s) * t;
        if (s < from || s > to) { s = Cl(s, from, to); q = At(s); d = Dist(p, q); }
        if (d < best) {
            best = d; bs = s;
            V2 dir = b.p - a.p; double l = Len(dir);
            blat = l > 1e-9 ? ((p - q).x * dir.z - (p - q).z * dir.x) / l : 0;   // + = left of the path
        }
    }
    if (lateral) *lateral = best == DBL_MAX ? 0 : blat;
    return bs;
}

// ---------------------------------------------------------------------------------------------------------------
// the ground and the roads staked out in the game
void Board::SetNav(NavData d) {
    std::lock_guard<std::mutex> l(mu);
    {   // grade sticks moved or set higher or lower: a loader digging to their group's grade is told
        bool moved = d.sticks.size() != gradeSticks.size();
        for (size_t i = 0; !moved && i < d.sticks.size(); i++) moved = d.sticks[i].group != gradeSticks[i].group || Dist(d.sticks[i].p, gradeSticks[i].p) > 0.05 || std::fabs(d.sticks[i].y - gradeSticks[i].y) > 0.01;
        gradeSticks = d.sticks;
        if (moved) for (auto& j : jobs) if (const Place* g = FindPlace(j.dig); g && g->gradeGroup >= 0) JobChanged(j);
    }
    bool same = d.roads.size() == staked.size();
    for (size_t i = 0; same && i < staked.size(); i++) {
        const GameRoad& a = d.roads[i]; const StakedRoad& b = staked[i]; same = a.key == b.key && a.pts.size() == b.pts.size() && a.name == b.name && a.grade.size() == b.grade.size();
        for (size_t k = 0; same && k < a.pts.size(); k++) same = Dist(a.pts[k], b.pts[k]) < 0.05;
        for (size_t k = 0; same && k < a.grade.size(); k++) same = std::fabs(a.grade[k] - b.grade[k]) < 0.02 || (std::isnan(a.grade[k]) && std::isnan(b.grade[k]));
    }
    if (!same) {
        staked.clear();
        for (auto& r : d.roads) {
            if (r.pts.size() < 2) continue;
            RoadPref& p = prefs[r.key]; if (!p.id) p.id = -(++lastStaked);   // the number stays with the sticks
            staked.push_back(StakedRoad{r.key, r.name, p.id, r.pts, r.grade});
        }
        RoadsChanged();
    }
    if (d.grid && d.grid != navGrid) { navGrid = d.grid; gridDirty = true; condDirty = true; }
    if (d.fine != fineGround) { fineGround = d.fine; condDirty = true; }
    if (d.ore != oreGrid) { orePrev = oreGrid; oreGrid = d.ore; oreSeq++; }
}
void Board::RoadsChanged() {
    graphDirty = true; condDirty = true;
    if (ground) return;   // (with the ground known, routes that the change touches are found again when the new net is there)
    for (auto& kv : runs) { TruckRun& r = kv.second; if (r.st == Run::ToLoad || r.st == Run::ToDump || r.st == Run::ToPark) { ReleaseLocks(r, true); r.resume = r.st; r.st = Run::Blocked; r.t0 = now - 29.5; r.why = "roads changed: a new route"; } }
}
void Board::PlanOnOwnThread(bool on) { std::lock_guard<std::mutex> l(mu); ownThread = on; worker.reset(); condBusy = false; condOut.reset(); }

void Board::PumpNav() {
    std::vector<RouteAnswer> got; std::shared_ptr<const Net> n; std::shared_ptr<const CostGrid> g; bool fresh = false;
    if (navOut) {
        std::lock_guard<std::mutex> l(navOut->mu); got.swap(navOut->routes);
        if (planDelay > 0) {   // (tests: as late as the game's thread would be)
            for (auto& a : got) lateAnswers.push_back({now + planDelay, std::move(a)});
            got.clear(); for (auto it = lateAnswers.begin(); it != lateAnswers.end();) if (it->first <= now) { got.push_back(std::move(it->second)); it = lateAnswers.erase(it); } else ++it;
        }
        if (navOut->fresh) { fresh = true; navOut->fresh = false; n = navOut->net; g = navOut->grid; if (navOut->netId == netId) netBusy = false; navMs = navOut->ms; if (!ownThread) planCpu += navMs; }
    }
    if (fresh) InstallNet(n, g);
    for (RouteAnswer& a : got) {
        auto it = runs.find(a.name); if (it == runs.end()) continue;
        TruckRun& r = it->second; if (r.peeking && r.peekId == a.id) { r.peeking = false; if (r.planId == a.id) { if (r.peekWay) TakeWay(r, a); else TakePeek(r, a); } continue; }   // a way round something ahead
        if (!r.planning || r.planId != a.id) continue;   // an answer to a question that has gone
        r.planning = false; Place gp; std::string to = GoalOf(r, gp) ? gp.name : "there";
        if (a.ok && !a.traffic.empty()) Log(0, "%s: %s", r.name.c_str(), a.traffic.c_str());
        if (!a.note.empty()) { if (!r.routeOff) Log(1, "%s: %s", r.name.c_str(), a.note.c_str()); r.routeOff = true; }   // (its job's drawn route could not be driven: not again this leg)
        if (!a.entryNote.empty() && tightSaid.insert(r.name + "|" + a.entryNote).second) Log(1, "%s: %s", r.name.c_str(), a.entryNote.c_str());
        // (a waiting spot is stood on nose first: a way that ends backing onto it was never backed, the truck stood at the end of the
        // forward part, 19 m from its spot, and was counted as at it)
        // (this truck, from where it is now: the spot is as good as ever for the others, and for it next time)
        // (moving up the line it asks again, a few times: the one ahead is still pulling off. It stands where it was meanwhile, in the line)
        if (a.ok && r.queueFor && r.queueSlot >= 0 && !a.path.backIn.empty() && r.movesUp && r.movesUpTries++ < 6) { r.ask = true; r.path = Path(); r.s = 0; continue; }
        if (a.ok && r.queueFor && r.queueSlot >= 0 && !a.path.backIn.empty()) {
            const Place* qp = FindPlace(r.queueFor); Log(0, "%s: could only back onto %s of %s from where it is: waits on the way in", r.name.c_str(), qp ? WaitName(*qp, r.queueSlot).c_str() : "the waiting spot", to.c_str());
            r.waitAgainAt = now + 60; r.queueFor = 0; r.queueSlot = -1; r.ask = true; r.path = Path(); r.s = 0; r.legWhy = "no way onto its waiting spot nose first, on to"; ReleaseLocks(r, true); continue;
        }
        // (and the way it has is not kept for the way to the place: it may be the way to the spot, and a truck that came to its end
        // with the turn its own took that for the place, and tipped 200 m from the dump. A way "round" another is kept when too long)
        if (!a.ok && r.queueFor && r.queueSlot >= 0) { WaitFailed(r, a.why); r.queueFor = 0; r.queueSlot = -1; r.ask = true; r.path = Path(); r.s = 0; r.legWhy = "no way to its waiting spot, on to"; ReleaseLocks(r, true); continue; }   // no way to its waiting spot (board_wait.cpp)
        if (!a.ok && r.queueFor) {   // no way to the stand: not again for a while, and on to the place as before
            Log(1, "%s: cannot get to the stand by %s to wait its turn (%s): waits on the way in", r.name.c_str(), to.c_str(), a.why.c_str());
            QStand& Q = qStands[r.queueFor]; Q.ok = false; Q.at = now + 120; r.queueFor = 0; r.queueSlot = -1; r.ask = true; continue;
        }
        if (!a.ok) {
            if (IsSpot(r.goal)) SpotFailed(r.goal);   // a fill spot it cannot get to: after twice, another
            if (r.st == Run::ToLoad) if (Job* j = FindJob(r.job); j && j->load == r.goal && now - j->loadMovedAt < 60 && now >= j->loadMovedAt && a.why.rfind("no way to back out", 0) != 0 && a.why.rfind("no room to", 0) != 0 && a.why.rfind("it stands", 0) != 0)   // (not for where the truck itself stands: boxed in, no room to turn)   // the board just moved the load place there (board_level.cpp): somewhere else
                if (Place* lp = FindPlace(r.goal); lp && MoveLoadLevel(*j, *lp, 1.0, std::string("the trucks could not get to where it was: ") + a.why)) continue;
            if (a.why != r.lastFail) Log(2, "%s: cannot get to %s: %s", r.name.c_str(), to.c_str(), a.why.c_str());
            r.lastFail = a.why; r.resume = r.st; r.st = Run::Blocked; r.t0 = now; r.why = "cannot get to " + to + ": " + a.why; continue;
        }
        // a way round something that holds it up is not taken when it is far longer than the way it has, nor than twice the straight
        // way there: it waits instead, and looks again later (a jam once sent a truck 372 m round to a place 43 m off)
        if (r.legWhy.rfind("round ", 0) == 0 && r.path.pts.size() >= 2 && !a.path.pts.empty()) {
            const double left = r.path.Length() - r.s, straight = Dist(a.path.pts.front().p, a.path.pts.back().p), len = a.path.Length();
            if (len > std::max(60.0, std::min(left + 80, 2 * straight + 40))) { Log(1, "%s: keeps to its way and waits: the way %s is %.0f m, too long", r.name.c_str(), r.legWhy.substr(0, r.legWhy.size() - 4).c_str(), len); r.dodgeAt = now + 30; r.legWhy = "again to"; continue; }
        }
        for (auto& sp : a.path.spans) if ((sp.s0 < 3 || (sp.s0 < 40 && [&] { double side = 99, at = a.path.Project(a.path.pts.front().p, sp.s0, sp.s1, &side); return at > sp.s0 + 1 && std::fabs(side) < 5; }())) && !r.held.count(sp.sec)) { JoinLock(r, sp); r.exits[sp.sec] = EndOf(a.path, sp); }   // it stands in this one
        r.lastFail.clear(); r.path = std::move(a.path); r.s = 0; r.lastMoveT = now; r.iv = 0; r.backing = r.path.back > 0; r.backingIn = false; r.backS = 0; if (r.path.turn.empty()) r.turnSince = -1;
        if (ground) for (size_t i = 0; i + 1 < r.path.pts.size(); i++) { V2 d = r.path.pts[i + 1].p - r.path.pts[i].p; if (Len(d) > 0.3) r.path.pts[i].bad = ground->Mul(r.path.pts[i].p, d * (1 / Len(d)), true) < 0; }
        double on = 0; for (size_t i = 0; i + 1 < r.path.pts.size(); i++) if (r.path.pts[i].road) on += r.path.pts[i + 1].s - r.path.pts[i].s;
        RouteLook lk; if (ground) lk = LookAt(r.path, *ground);
        char hills[80] = ""; if (lk.climb > 3 || lk.up > 0.15) snprintf(hills, sizeof hills, ", climbs %.0f m, steepest %.0f%%", lk.climb, 100 * lk.up);
        Log(0, "%s: %s %s (%.0f m, %.0f%% by road%s%s)", r.name.c_str(), r.legWhy.c_str(), to.c_str(), r.path.Length(), 100 * on / std::max(1.0, r.path.Length()), hills, r.path.turn.size() ? (", turns round in " + std::to_string(r.path.turn.size() + 1) + " goes").c_str() : r.path.back > 0 ? ", backs out first" : r.path.backIn.size() ? ", backs in" : "");
    }
    if (!graphDirty && !gridDirty) return;
    std::vector<RoadIn> in;
    for (auto& r : staked) { auto p = prefs.find(r.key); in.push_back(RoadIn{LeftOut(r.key) ? std::vector<V2>() : r.pts, p == prefs.end() ? 0 : p->second.lanes}); }
    for (auto& r : roads) in.push_back(RoadIn{r.pts, r.oneLane || r.exact ? 1 : 2, r.exact});
    ManualRoads(in);   // the jobs' drawn routes (manual.cpp), after the roads: net->info stays one per road, in order
    std::vector<V2> marks; for (auto& w : ways) if (w.bay) marks.push_back(w.p);
    if (!navGrid) { for (auto& r : in) if (!r.lanes) r.lanes = 1; graphDirty = false; InstallNet(BuildNet(in, nullptr, marks), nullptr); return; }
    if (netBusy) return;
    if (!worker) worker = std::make_unique<NavWorker>(ownThread);
    if (!navOut) navOut = std::make_shared<NavOut>();
    auto out = navOut; auto grid = navGrid; auto oldNet = ground ? net : nullptr; auto old = ground; bool newGrid = gridDirty || !ground, newRoads = graphDirty; int id = ++netId;
    graphDirty = gridDirty = false; netBusy = true;
    const bool newKeep = keepDirty; keepDirty = false; std::vector<std::vector<V2>> kz; std::vector<std::string> kn;   // keep-out zones (board_keepout.cpp): stamped on the ground
    for (auto& k : keepOuts) if (k.on && k.pts.size() >= 3) { kz.push_back(k.pts); kn.push_back(k.name); }
    worker->Post([=]() mutable {
        auto t0 = std::chrono::steady_clock::now(); std::shared_ptr<const CostGrid> g = old;
        if (newGrid || (newKeep && old)) { auto c = newGrid ? MakeCostGrid(*grid) : std::make_shared<CostGrid>(*old); if (c) StampKeepOut(*c, kz, kn); g = c; }
        std::shared_ptr<const Net> n = oldNet; if (newRoads || !n || !g || !NetStillGood(*n, *g)) n = BuildNet(in, g.get(), marks);
        std::lock_guard<std::mutex> l(out->mu); out->fresh = true; out->grid = g; out->net = n; out->netId = id; out->ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    });
    if (!ownThread) PumpNav();
}

// a new net, or new ground under the same one. Trucks on their way keep going where their route is still good
void Board::InstallNet(std::shared_ptr<const Net> n, std::shared_ptr<const CostGrid> g) {
    if (g && ground && g != ground) ForgetChanged(*ground, *g);
    if (g != ground && !(g && ground && g->serial == ground->serial)) groundGen++;   // (only the keep-out zones changed: the same ground)
    bool changed = n != net; net = n; ground = g;
    if (changed) condDirty = true;   // (roads of "auto" lanes may have been found one or two lanes)
    if (changed) { for (auto& kv : runs) kv.second.held.clear(), kv.second.exits.clear(); locks.clear(); }   // sections have other numbers now
    if (changed && net) for (auto& h : net->hints) {   // a long one-lane stretch with nowhere to pass: said once
        const size_t k = (size_t)h.road; std::string name = "a road";
        if (k < staked.size()) { auto p = prefs.find(staked[k].key); name = p != prefs.end() && !p->second.name.empty() ? p->second.name : staked[k].name; } else if (k - staked.size() < roads.size()) name = roads[k - staked.size()].name;
        char b[300]; snprintf(b, sizeof b, "%s: %.0f m of one lane with nowhere to pass. A passing place beside %.0f, %.0f (30 m long, 4.5 m of level ground to the side) would cut it into %.0f m and %.0f m", name.c_str(), h.len, h.at.x, h.at.z, h.a, h.b);
        if (hintSaid.insert(b).second) Log(0, "%s", b);
    }
    if (!ground) return;
    for (auto& kv : runs) {
        TruckRun& r = kv.second; if (r.planning) { if (changed) { r.planning = false; r.ask = true; } continue; }
        if (r.ask || !(r.st == Run::ToLoad || r.st == Run::ToDump || r.st == Run::ToPark)) continue;
        // backing off where it stuck: it has no route to look at, and asks for one itself when it has backed (Freeing). Taken for
        // "the way changed", it was stopped half way back and sent a new way, with the spot it stuck on still under its nose: live
        // 22 Dec, nearly every "stuck" at Load 1 was followed within a second by one to three "the way changed, again to"
        if (r.freeing) continue;
        if (const Regrade* rg = RegradeOf(r.name); rg && rg->ph == Regrade::Ph::Pass) {   // a pass keeps its lane, whatever its blade does to the ground
            if (changed) { MakeSpans(r.path, *net); for (auto& sp : r.path.spans) if (r.s > sp.s0 - 1 && r.s < sp.s1 + 11) JoinLock(r, sp); }
            continue;
        }
        bool good = r.path.planned && (!changed || Retag(r.path, *net, r.s)), tagged = good; double badS = -1;
        double L = r.path.Length();   // and the ground ahead: dug away, flooded, a tree put there?
        for (size_t i = 0; good && i + 1 < r.path.pts.size(); i++) {
            const PathPt &a = r.path.pts[i], &b = r.path.pts[i + 1]; if (a.s < r.s + 3 || a.s > L - 8 || Dist(a.p, b.p) < 0.3) continue;
            V2 d = (b.p - a.p) * (1 / Dist(a.p, b.p)); if (a.s > r.s + 70) break;   // (further on it is looked at again when it gets there)
            // a wheel rut is no reason to look for another way: only when there is no getting by on either side of it as well
            V2 l{-d.z, d.x}; if (!a.bad && g->Mul(a.p, d, true) < 0 && g->Mul(a.p + l * 1.2, d, true) < 0 && g->Mul(a.p - l * 1.2, d, true) < 0) { good = false; badS = a.s; }
        }
        if (good && !keepOuts.empty() && !KeepOutAt(r.path.At(r.s), KEEP_MARGIN)) {   // a keep-out zone anywhere on the rest of it (the same test as when a zone is drawn; not while it drives out of one)
            std::vector<V2> ahead; for (double s = r.s + 3; s < L; s += 1) ahead.push_back(r.path.At(s));
            if (KeepOutOnLine(ahead, KEEP_CLEAR)) { good = false; badS = -1; }
        }
        // the ground changed well ahead of one that is on its way: the new way is worked out from a point ahead of it while it drives on,
        // and joined on there (each "the way changed" used to stop it dead, a full one on a climb too, and set off again once the answer
        // came). Too close, or by a one-lane road it holds or comes to (its turn there goes by the route): it stops and asks, as before
        if (!good && tagged && !changed && badS > 0 && WayAhead(r, badS)) continue;
        if (!good) {
            if (traceFn) { V2 bp = badS > 0 ? r.path.At(badS) : V2{0, 0}; Trace("  ! t %.0f %s: its way changed: %s", now, r.name.c_str(), !r.path.planned ? "it had none planned" : !tagged ? "the roads under it are not as they were" : badS > 0 ? ("the ground " + std::to_string((int)std::lround(badS - r.s)) + " m ahead, at " + std::to_string((int)std::lround(bp.x)) + ", " + std::to_string((int)std::lround(bp.z)) + ", cannot be driven now").c_str() : "it comes too close to a keep-out zone"); }
            r.ask = true; r.path = Path(); r.s = 0; r.backing = r.backingIn = false; r.legWhy = "the way changed, again to"; ReleaseLocks(r, true); continue;
        }
        if (changed) for (auto& sp : r.path.spans) if (r.s > sp.s0 - 1 && r.s < sp.s1 + 11) JoinLock(r, sp);
    }
}

static bool Plant(const std::string& n) { for (const char* s : {"feeder", "crusher", "screener", "conveyor", "station"}) if (n.find(s) != std::string::npos) return true; return false; }

// A tip at a drop: the place as it was put down often has the back wheels metres short of the edge, and the load then lands on the
// pad and heaps up against the tailgate. At a built wall (the ground goes down a metre or more within one) with a feeder or crusher
// below, the place is moved along its own line until the last axle stands just before the edge. A loose bank is left as it was put.
bool Board::TipEdge(const MachineView& m, Place& gp, std::string* into) const {
    if (m.o.axleBack <= 0) return false;
    V2 d = Dir(gp.h), axle = gp.p - d * m.o.axleBack; const MachineView* pl = nullptr; std::string name;
    for (auto& kv : mach) if (Plant(kv.first) && now - kv.second.seen < 1) { V2 e = kv.second.o.p - axle; double back = -Dot(e, d), side = std::fabs(Dot(e, Left(gp.h))); if (back > -2 && back < 18 && side < 8) { pl = &kv.second; name = kv.first; } }
    if (!pl) return false;
    if (into) *into = name;
    if (!navGrid) return false;
    const NavGrid& g = *navGrid; auto Y = [&](V2 p, double& y) { int i = (int)std::lround((p.x - g.x0) / g.step), k = (int)std::lround((p.z - g.z0) / g.step); if (i < 0 || k < 0 || i >= g.w || k >= g.h) return false; y = g.y[(size_t)k * g.w + i]; return true; };
    double edge = 1e9;
    for (double w : {-1.4, 0.0, 1.4}) {   // the last level ground behind it, along both wheels and the middle
        double y0, y; if (!Y(axle + d * 3 + Left(gp.h) * w, y0)) return false; double last = -3, at = 1e9;
        for (double s = -3; s <= 8; s += 0.25) { if (!Y(axle - d * s + Left(gp.h) * w, y)) return false; if (std::fabs(y - y0) < 0.5) last = s; else if (y0 - y > 1.0) { if (s - last < 1.6) at = last; break; } }
        edge = std::min(edge, at);
    }
    if (edge > 8) return false;
    double by = edge - 1.1; if (by > 6.5) return false;   // how much further back it can stand
    gp.p = gp.p - d * by; return true;
}

// ---- a dump at a plant (a feeder, the sell site, a crusher): where a truck stands to tip into it, found from the ground round it,
// so the user only says which plant (live 18 Dec: "I shouldn't have to adjust it by hand"). The game gives the plant's place but
// not which way it lies, so every heading is tried: the truck's line runs through the plant's middle, and from the plant outwards
// along it there must be a level pad the truck stands on, its rear axle at the pad's end, and a way in to the pad that a loaded
// truck drives. A pad that ends at a built drop (the ground a metre or more lower within 2.5 m: the hopper below) is what a feeder
// is set into, and wins; with none (a plant on the flat) the tail stands 4 m out. Among the rest: the levellest pad, the nearest,
// and the side the trucks come from (hint: the way from the plant to the load spot, or the dump's own heading).
bool Board::PlantDump(const std::string& plant, const double* hint, double axleBack, Place& out, std::string& why, bool& wall) const {
    auto it = mach.find(plant); if (it == mach.end() || now - it->second.seen > 5) { why = "no " + plant + " on the site"; return false; }
    if (!ground) { why = "the ground is not known yet: try again in a moment"; return false; }
    const CostGrid& g = *ground; const V2 P = it->second.o.p; const double ab = axleBack > 1 ? axleBack : 5.68, padLen = ab + 3.0;
    struct Best { double score = -1e18, h = 0, k = 0; bool wall = false; } best;
    for (int deg = 0; deg < 360; deg += 2) {
        const double h = deg * DEG; const V2 d = Dir(h), l = Left(h);
        const int N = 160; double y[N], yl[N], yr[N];        // the ground along the line, every 0.25 m from the plant's middle out to 40 m (and under each wheel)
        bool inside = true;
        for (int i = 0; i < N && inside; i++) { double a[3]; int n = 0; for (double w : {-1.4, 0.0, 1.4}) { V2 q = P + d * (i * 0.25) + l * w; if (!g.In(q, 1)) { inside = false; break; } a[n++] = g.Y(q); } if (!inside) break; yr[i] = a[0]; yl[i] = a[2]; std::sort(a, a + 3); y[i] = a[1]; }
        if (!inside) continue;
        auto level = [&](int i0, int i1, double& dev, double& slope) {   // a straight fit over [i0, i1]: how far off it, how steep
            double sx = 0, sy = 0, sxx = 0, sxy = 0; int n = 0; for (int i = i0; i <= i1; i++) { double x = i * 0.25; sx += x; sy += y[i]; sxx += x * x; sxy += x * y[i]; n++; }
            slope = (n * sxy - sx * sy) / (n * sxx - sx * sx); double c = (sy - slope * sx) / n; dev = 0; for (int i = i0; i <= i1; i++) dev = std::max(dev, std::fabs(y[i] - c - slope * i * 0.25)); };
        const int padN = (int)std::ceil(padLen / 0.25);
        for (int e = 4; e <= 56 && e + padN + 72 < N; e++) {   // the pad's near end: 1 m to 14 m out from the plant's middle
            double dev, k; level(e, e + padN, dev, k); if (dev > 0.3 || std::fabs(k) > 0.08) continue;
            double low = 1e9; for (int i = std::max(0, e - 10); i < e; i++) low = std::min(low, y[i]);
            const bool drop = low < y[e] - 1.0;
            const double axle = drop ? e * 0.25 + 1.1 : std::max(e * 0.25, 4.0);
            if (!drop && axle > 5.0) continue;   // on the flat: right by the plant or not at all (a pad far out is no tip into it)
            if (!drop && axle - e * 0.25 > 0.01 && (e * 0.25 < 4.0)) { int ea = (int)std::lround(axle / 0.25); double d2, k2; level(ea, std::min(N - 1, ea + padN), d2, k2); if (d2 > 0.3 || std::fabs(k2) > 0.08) continue; }
            // the way in: 15 m on from the truck's nose, no steeper than 15% anywhere, no water
            const int i0 = (int)std::lround((axle + ab) / 0.25); bool ok = true;
            for (int i = i0; i + 4 < std::min(N, i0 + 60); i += 4) if (std::fabs(y[i + 4] - y[i]) > 0.15) { ok = false; break; }
            for (int i = i0; ok && i < std::min(N, i0 + 60); i += 4) { V2 q = P + d * (i * 0.25); if (g.water[g.At(q)] > 0.3) ok = false; }
            if (!ok) break;   // (further out along this line the way in is the same: no use)
            // the pad: not tipped to one side (at a drop that is all; CheckSpot would call the drop right behind it a ledge to keep off)
            { const int ia = (int)std::lround(axle / 0.25); double roll = 0; for (int i = ia; i <= std::min(N - 1, ia + padN); i++) roll = std::max(roll, std::fabs(yl[i] - yr[i])); if (roll > 0.35) continue;
              bool tree = false; for (int i = std::max(0, ia - 8); i <= std::min(N - 1, ia + padN); i += 2) if (g.treeD[g.At(P + d * (i * 0.25))] < 2.0) tree = true; if (tree) continue; }   // (no tree in the way of the truck or its tail)
            if (!drop && CheckSpot(g, PlaceKind::Dump, P + d * (axle + ab), h).level >= 2) continue;
            // backed up square to the drop: the edge as far out under one wheel as under the other (crossed at a slant, one wheel is
            // at the edge while the other still has metres to go)
            double skew = 0;
            if (drop) { auto edgeOf = [&](const double* q) { int at = e; for (int i = e; i >= std::max(0, e - 16); i--) if (q[i] < y[e] - 0.5) { at = i; break; } return at * 0.25; }; skew = std::fabs(edgeOf(yl) - edgeOf(yr)); }
            double score = (drop ? 100 : 0) - 40 * dev - 150 * std::fabs(k) - 0.5 * axle - 30 * skew;
            if (hint) score -= 25 * std::min(1.0, std::fabs(Wrap(h - *hint)) / PI);
            if (score > best.score) best = {score, h, axle, drop};
            break;   // the nearest pad on this line
        }
    }
    if (best.score < -1e17) { why = "no level place to back up to " + plant + " from any side (the ground round it is too steep, wet or off the map)"; return false; }
    out.kind = PlaceKind::Dump; out.h = Wrap(best.h); out.p = P + Dir(best.h) * (best.k + ab); wall = best.wall; return true;
}

// What stands about, as points along each body (every metre and a half from nose to tail) and how far a route keeps from them: a
// body's half width, the truck's own and a metre between. Machines the board drives move off by themselves and are left out (but
// not the one that holds this truck up, nor those that are parked or stuck); so are people and machines on the move, unless they
// keep to one patch of ground (a loader at work): then the whole patch. Ahead: only what has stood still for a few seconds.
std::vector<Board::Stand> Board::Standing(const TruckRun& r, bool ahead) const {
    std::vector<Stand> out; const MachineView* m0 = Mach(r.name); const Job* j = nullptr; for (auto& x : jobs) if (x.id == r.job) j = &x;
    for (auto& kv : mach) {
        const MachineView& o = kv.second; if (kv.first == r.name || now - o.seen > 1) continue;
        // (but one that stays where it is a while: it loads or tips at another place, or stands at its own stop with no plan on from
        // there (Coordinate's claims) waiting for something else than this truck's own place. Routes through those met them nose to nose)
        auto it = runs.find(kv.first);
        const bool dwells = it != runs.end() && it->second.controlling && it->second.goal != r.goal && (it->second.st == Run::Loading || it->second.st == Run::Tipping || it->second.st == Run::Lowering
            || ((it->second.st == Run::ToLoad || it->second.st == Run::ToDump || it->second.st == Run::ToPark) && std::fabs(o.o.v) < 0.3 && o.stillSince >= 0 && now - o.stillSince >= 3 && !claims.count(kv.first)))
            || (it != runs.end() && !ahead && m0 && std::fabs(o.o.v) < 0.3 && o.stillSince >= 0 && now - o.stillSince >= 3 && Dist(o.o.p, m0->o.p) < 40
                // (not one that stands there to let this very truck by: it has stopped clear of this one's way, and goes when this one
                // has passed. Live 23 Dec: a truck doing 18 km/h was stopped for a way that had changed, twice; each time one that
                // was giving way to it stood within 20 m, was taken for something to steer round, and the way on began with a turn in
                // 2 goes that left it facing as before. The second was stopped and worked out again four times in a minute)
                && !(it->second.controlling && it->second.resvFor == r.name && it->second.resvHold < 1e17 && r.blockedBy != kv.first));   // (looking ahead, not one that has just been given a new leg: it sets off. But one that has stood a while right by where this one sets off, waiting with a plan of its own, is gone round all the same: backing out of a load place in a bend, a hauler swung its body past one waiting beside it, 2 cm off)
        if (it != runs.end() && it->second.controlling && !dwells && it->second.st != Run::Parked && it->second.st != Run::Blocked && r.blockedBy != kv.first
            && !(!ahead && IsSpot(r.goal) && SiteOf(it->second.goal) == SiteOf(r.goal) && (it->second.st == Run::Tipping || it->second.st == Run::Lowering))) continue;   // it moves off by itself (not one that tips at the same fill site: round it)
        // one at the place this one goes to, or held up on its way into it: its turn comes first, and this one's only when it has gone
        if (!ahead && it != runs.end() && it->second.controlling && it->second.goal == r.goal && r.goal > 0 && it->second.st != Run::Parked && r.blockedBy != kv.first)
            if (Place gp; GoalOf(r, gp) && Dist(o.o.p, gp.p) < 20 && Dist(m0 ? m0->o.p : gp.p, gp.p) > 40) continue;
        bool own = j && j->loader == kv.first, person = o.o.kind == Kind::Person; if (ahead && own) continue;   // (its own loader: the job's rules)
        double still = o.stillSince < 0 ? 0 : now - o.stillSince; bool stands = still >= 3 && (person || std::fabs(o.o.v) < 0.3);
        if (!ahead && !person && std::fabs(o.o.v) <= 0.3) stands = true;   // (planning: as it is now)
        bool works = !stands && !own && !person && o.workSince >= 0 && now - o.workSince >= 10;
        if (!stands && !works && !(own && !ahead)) continue;
        Stand st; st.name = kv.first;
        if (person) { st.name = "a person"; st.pts = {o.o.p}; st.soft = 9; st.hard = 5; }   // (a truck stops for someone within 3 m of its way: more than that)
        else if (Plant(kv.first)) { st.pts = {o.o.p}; st.soft = 7.5; st.hard = 5; }   // long, and which way it lies is not known
        else if (own && o.o.kind == Kind::Excavator) { st.pts = {o.o.p}; st.hard = DiggerKeep(kv.first); st.soft = st.hard + 0.8; }   // its own excavator: the truck stands right beside it (board_digger.cpp)
        else if (!o.o.headingKnown || o.o.kind == Kind::Other) { st.pts = {o.o.p}; st.soft = 7; st.hard = 5; }
        else {
            Geometry og = GeometryOf(o.o); V2 nose = o.o.p + Dir(o.o.h) * 1.6, hinge = o.o.p - Dir(o.o.h) * og.lf, tail = hinge - Dir(o.o.h - o.o.g) * (og.lr + 2.2);
            for (auto seg : {std::make_pair(nose, hinge), std::make_pair(hinge, tail)}) { int k = std::max(1, (int)std::ceil(Dist(seg.first, seg.second) / 1.5)); for (int i = 0; i <= k; i++) st.pts.push_back(seg.first + (seg.second - seg.first) * ((double)i / k)); }
            st.soft = own ? 5 : 6.5; st.hard = own ? 3.4 : 4.0;   // (its own loader works right beside the place it goes to)
        }
        if (works) { Stand w; w.name = kv.first; w.pts = {o.workP}; w.soft = o.workR + 7; w.hard = o.workR + 4; out.push_back(w); }
        out.push_back(st);
    }
    return out;
}

double PlanRadius(const Obs& o) {
    const Geometry G = GeometryOf(o); double r;
    if (o.steer == Obs::Steer::Tracks) r = 3.5;
    else if (o.steer == Obs::Steer::Wheels) r = 1.15 * G.lf / std::sin(G.gmax);
    else r = 1.15 * (G.lf * std::cos(G.gmax) + G.lr) / std::sin(G.gmax);
    return Cl(r, 3.5, 20);
}

void Board::AskRoute(TruckRun& r, const MachineView& m, const V2* from, double fromH) {
    Place gp; if (!GoalOf(r, gp) || !ground || !net) return;
    Geometry G = GeometryOf(m.o); RouteAsk q; q.name = r.name; q.id = ++r.planId; q.from = from ? *from : m.o.p; q.h = from ? fromH : m.o.h; q.to = gp.p; q.toH = gp.h; q.hasH = r.goal != -1 || r.dest.hasH;
    q.radius = PlanRadius(m.o); if (m.o.steer == Obs::Steer::Tracks) q.canBack = false;
    q.wb = m.o.steer == Obs::Steer::Wheels ? G.lf : G.lf + G.lr; q.laneOffset = set.laneOffset; q.wander = WanderOf(r.name, r.trips); q.wanderMax = set.wander; q.loaded = m.o.kind == Kind::Hauler && (r.loaded || r.st == Run::ToDump || (m.o.kgKnown && m.o.kg > 4000)); const Job* j = FindJob(r.job);
    if (m.o.steer == Obs::Steer::Hinge) q.lr = std::min(G.lr, q.wb - 0.5);   // (for turning in tight places: how its back half swings in)
    if (r.st == Run::ToLoad && gp.kind == PlaceKind::Load) { V2 sp; double sh; if (StandFor(gp, sp, sh)) { q.to = sp; q.toH = sh; } }   // a load place on a slope: to a flatter stand by it (board_level.cpp)
    if (r.queueFor && r.queueFor == r.goal) {   // to wait its turn off the way: at the waiting spot the user set (board_wait.cpp), or the board's own stand
        V2 qp; double qh;
        if (r.queueSlot >= 0) { q.to = r.queueP; q.toH = r.queueH; q.hasH = true; }
        else if (QueueStand(r, &qp, &qh)) { q.to = qp; q.toH = qh; } else r.queueFor = 0;
    }
    if (r.st == Run::ToDump && gp.kind == PlaceKind::Dump && !(r.queueFor && r.queueFor == r.goal)) { r.onEdge = TipEdge(m, gp, nullptr); q.to = gp.p; q.backFirst = true; }
    { std::string about; for (const Stand& st : Standing(r, false)) { for (V2 p : st.pts) q.avoid.push_back({p, st.soft, st.hard}); if (!st.pts.empty() && Dist(st.pts[0], q.from) < 60) { char b[80]; snprintf(b, sizeof b, "%s%s %.0f m off", about.empty() ? "" : ", ", st.name.c_str(), Dist(st.pts[0], q.from)); about += b; } }
      if (!about.empty()) Trace("  ? t %.0f %s: to steer round, standing by: %s", now, r.name.c_str(), about.c_str()); }
    // the loaders' working ground, at every job that runs: not through it while there is any other way (a full truck turned round right
    // in front of the bucket, and loader and truck planned round each other until both stood)
    for (auto& x : jobs) if (const Place* dig = &x == j || (x.active && !x.loader.empty()) ? FindPlace(x.dig) : nullptr) { V2 c = dig->p - Dir(dig->h) * 5; double d = std::min(Dist(c, q.from), Dist(c, q.to)); q.avoid.push_back({c, 11, x.loader.empty() ? -1 : Cl(d - 4, 0, 8)}); }
    if (from) q.noBackOut = true;   // (on its way: from a point ahead of it, forwards)
    else { std::string what; const bool behind = BehindLimit(m, what) < 1.0; q.noBackOut = now < r.noBackUntil || behind; if (behind && now < r.noBackUntil) q.noBackStraight = true; }   // (something right behind it that held it before: not even straight back)
    if (r.mustBack && !from) { q.mustBack = q.canBack; r.mustBack = false; }
    for (auto& b : r.stuckSpots) q.avoid.push_back({b.first, r.strict ? 7.5 : b.second, -1, true});   // ground it got stuck on this trip, that the map does not show (the careful way: a wider berth)
    if (r.strict) q.loaded = true;                              // stuck more than once on this leg: the careful way, as if loaded
    // the others' ways over one-lane roads: where there is another road, not onto one that somebody will be on the other way (nav.cpp)
    q.flowWeight = set.meetWeight;
    if (set.meetWeight > 0) { int who = 0; for (auto& kv : runs) {
        const TruckRun& t = kv.second; who++;
        if (kv.first == r.name || !t.controlling || t.ask || t.planning || t.path.pts.size() < 2 || !(t.st == Run::ToLoad || t.st == Run::ToDump || t.st == Run::ToPark)) continue;
        for (auto& sp : t.path.spans) {
            if (sp.s1 <= t.s + 1 || sp.s0 > t.s + 400) continue;
            for (double x = std::max(t.s, sp.s0); x <= sp.s1; x += 6) { const V2 a = t.path.At(std::max(0.0, x - 1)), b = t.path.At(x + 1); if (Dist(a, b) < 0.2) continue; q.flow.push_back({t.path.At(x), (b - a) * (1 / Dist(a, b)), std::max(0.0, sp.s0 - t.s), sp.s1 - t.s, who, kv.first}); }
        }
    } }
    if (from) { r.peeking = true; r.peekId = q.id; }
    else { r.ask = false; r.planning = true; r.peeking = false; r.peekWay = false; r.wayBadS = -1; }
    if (!worker) worker = std::make_unique<NavWorker>(ownThread);
    if (!navOut) navOut = std::make_shared<NavOut>();
    auto out = navOut; auto n = net; auto g = ground;
    if (!from && !r.routeOff && j && j->route.Any() && (q.mustBack || r.strict || r.legWhy.rfind("round ", 0) == 0)) {   // stuck, or held up for long: off its job's drawn route for the rest of this leg
        r.routeOff = true; Log(1, "%s: leaves the drawn route of %s to the planner for the rest of this leg (%s)", r.name.c_str(), j->name.c_str(), r.legWhy.rfind("round ", 0) == 0 ? "held up on it" : "stuck on its way");
    }
    q.manual = ManualFor(r, m, q);   // what the user drew for this leg (manual.cpp): it goes that way
    Trace("  ? t %.0f %s asks a way (%s): from %.1f, %.1f h %.0f v %.1f to %.1f, %.1f%s", now, r.name.c_str(), r.legWhy.c_str(), q.from.x, q.from.z, q.h / DEG, m.o.v, q.to.x, q.to.z, q.manual && q.manual->entry.size() >= 2 ? " (a drawn way in)" : "");
    worker->Post([=] { RouteAnswer a = PlanManual(q, *n, *g); std::lock_guard<std::mutex> l(out->mu); out->routes.push_back(std::move(a)); });
    if (!ownThread) { std::lock_guard<std::mutex> l(out->mu); if (!out->routes.empty()) planCpu += out->routes.back().ms; }
}

// Looking ahead along the route, twice a second: something that has stood a while within its way (closer than the route should keep
// to it), between some metres ahead and 80 m: a way round it is asked for from a point a little ahead, and it drives on meanwhile.
// Not near the route's end (it goes there whatever stands about), and not by a one-lane road (that has rules of its own)
void Board::LookAhead(TruckRun& r, const MachineView& m) {
    if (!ground || !net || graphDirty || gridDirty || netBusy || !r.path.planned || r.backing || r.backingIn || r.ask || r.planning || r.peeking || now < r.peekAt || !r.held.empty()) return;
    r.peekAt = now + 0.5; const double L = r.path.Length(); if (L - r.s < 30) return;
    if (r.path.manualS >= 0 && r.s + 100 > r.path.manualS) return;   // nor round anything on or near a drawn way, nor past a waypoint (manual.cpp)
    for (double v : r.path.viaS) if (v > r.s - 5 && v < r.s + 100) return;
    if (r.path.routeS1 >= 0 && r.s + 100 > r.path.routeS0 && r.s < r.path.routeS1) return;   // nor on its job's drawn route
    for (auto& sp : r.path.spans) if (sp.s1 > r.s - 15 && sp.s0 < r.s + 95) return;
    double hit = 1e9; std::string who;
    for (const Stand& st : Standing(r, true))
        for (double s = r.s + 6; s < std::min(L - 15, r.s + 80) && s < hit; s += 1) { V2 p = r.path.At(s); for (V2 b : st.pts) if (Dist(p, b) < st.hard - 0.4) { hit = s; who = st.name; break; } }
    if (who.empty()) { r.noRound.clear(); return; }
    if (auto it = r.peekNo.find(who); it != r.peekNo.end() && now < it->second) return;
    double lead = std::max(4.0, std::fabs(m.o.v) * 3 + 2) * (1 + 0.6 * std::min(r.peekLate, 3)), from = r.s + lead;
    if (from > hit - 8) {   // too close to turn out on the way: once it stands (held up by it), a new route from where it stands
        if (std::fabs(m.o.v) < 0.1 && m.stillSince >= 0 && now - m.stillSince > 2 && now > r.dodgeAt) { r.dodgeAt = now + 30; r.peekNo[who] = now + 30; r.ask = true; r.legWhy = "round " + who + ", to"; }
        return;
    }
    V2 p = r.path.At(from), d = r.path.At(from + 1) - r.path.At(from - 1); r.peekS = from; r.peekFor = who;
    AskRoute(r, m, &p, HeadingOf(d));
}

// a way from a point ahead, while it drives on, for ground that changed at badS on its route (InstallNet). False: it stops and asks
bool Board::WayAhead(TruckRun& r, double badS) {
    const MachineView* m = Mach(r.name);
    if (!m || graphDirty || gridDirty || netBusy || r.peeking || r.backing || r.backingIn || !r.path.turn.empty() || !r.held.empty() || std::fabs(m->o.v) < 0.5) return false;
    const double from = r.s + std::max(8.0, std::fabs(m->o.v) * 4 + 4);
    if (from > badS - 15) return false;
    for (auto& sp : r.path.spans) if (sp.s1 > r.s - 15 && sp.s0 < badS + 10) return false;
    V2 p = r.path.At(from), d = r.path.At(from + 1) - r.path.At(from - 1);
    r.peekS = from; r.peekFor.clear(); r.wayBadS = badS;
    AskRoute(r, *m, &p, HeadingOf(d)); r.peekWay = true;
    return true;
}
// the answer to it: joined on at the point it was asked from, if the truck is still short of it. If not, or there is no way from
// there forwards, it stops and asks from where it stands
bool Board::TakeWay(TruckRun& r, RouteAnswer& a) {
    r.peekWay = false; r.wayBadS = -1;
    if (r.ask || r.planning || r.backing || r.backingIn || !(r.st == Run::ToLoad || r.st == Run::ToDump || r.st == Run::ToPark) || r.path.pts.size() < 2) return false;
    if (r.s > r.peekS - 1 || !a.ok || a.path.back > 0 || !a.path.backOut.empty() || !a.path.turn.empty()) {
        r.ask = true; r.path = Path(); r.s = 0; r.legWhy = "the way changed, again to"; ReleaseLocks(r, true); return false;
    }
    Splice(r, a);
    Log(0, "%s: the way changed ahead: a new way on from %.0f m ahead, without stopping (%.0f m)", r.name.c_str(), std::max(0.0, r.peekS - r.s), r.path.Length() - r.s);
    return true;
}
// a route worked out from the point r.peekS of its route, joined on there
void Board::Splice(TruckRun& r, const RouteAnswer& a) {
    const Path& O = r.path;
    size_t i0 = 0; while (i0 + 1 < O.pts.size() && O.pts[i0 + 1].s <= r.s - 4) i0++;
    Path P; P.planned = true; P.direct = a.path.direct; P.backIn = a.path.backIn;
    auto add = [&](PathPt t) { double s = P.pts.empty() ? 0 : P.pts.back().s + Dist(P.pts.back().p, t.p); if (!P.pts.empty() && s - P.pts.back().s < 0.3) return; t.s = s; P.pts.push_back(t); };
    size_t i = i0; for (; i < O.pts.size() && O.pts[i].s < r.peekS - 0.3; i++) add(O.pts[i]);
    PathPt jn = O.pts[i ? i - 1 : 0]; jn.p = jn.q = O.At(r.peekS); jn.node = -1; add(jn);
    double off = P.pts.back().s; size_t n0 = P.pts.size();
    for (const PathPt& t : a.path.pts) add(t);
    if (ground) for (size_t k = n0 ? n0 - 1 : 0; k + 1 < P.pts.size(); k++) { V2 d = P.pts[k + 1].p - P.pts[k].p; if (Len(d) > 0.3) P.pts[k].bad = ground->Mul(P.pts[k].p, d * (1 / Len(d)), true) < 0; }
    P.sOffRoad = a.path.sOffRoad >= 0 ? a.path.sOffRoad + off : -1; MakeSpans(P, *net);
    for (double v : a.path.viaS) P.viaS.push_back(v + off);
    P.viaFrom = a.path.viaFrom; P.manualS = a.path.manualS >= 0 ? a.path.manualS + off : -1;
    if (a.path.routeS1 >= 0) { P.routeS0 = a.path.routeS0 + off; P.routeS1 = a.path.routeS1 + off; }
    r.s -= O.pts[i0].s; r.path = std::move(P);
}

// the answer: taken when the truck is still short of where it starts, it keeps clear of what stands about, and it is not much longer.
// It is joined on to the route it drives, at that point
bool Board::TakePeek(TruckRun& r, RouteAnswer& a) {
    auto no = [&](const char* why) {
        r.peekNo[r.peekFor] = now + 15; if (!why) return false;
        if (r.noRound != r.peekFor) Log(1, "%s: %s stands in its way ahead and it cannot go round it (%s): it keeps to its route", r.name.c_str(), r.peekFor.c_str(), why);
        r.noRound = r.peekFor; return false;
    };
    if (r.ask || r.planning || r.backing || r.backingIn || !(r.st == Run::ToLoad || r.st == Run::ToDump || r.st == Run::ToPark) || r.path.pts.size() < 2) return false;
    if (r.s > r.peekS - 1) { r.peekLate++; return no(nullptr); }   // the answer came too late: next time from further ahead
    if (!a.ok || a.path.back > 0 || !a.path.backOut.empty()) return no(a.ok ? "only by backing" : a.why.c_str());
    for (const Stand& st : Standing(r, true)) for (auto& t : a.path.pts) { if (t.s > 200) break; for (V2 b : st.pts) if (Dist(t.p, b) < st.hard - 0.8) return no("no room beside it"); }
    const Path& O = r.path; double left = O.Length() - r.s, now2 = r.peekS - r.s + a.path.Length();
    // (round a truck that is about to set off from where it stands: only when that is no longer; it will have gone)
    auto st = runs.find(r.peekFor); const bool soon = st != runs.end() && st->second.controlling && (st->second.ask || st->second.planning || ((st->second.st == Run::ToLoad || st->second.st == Run::ToDump || st->second.st == Run::ToPark) && now - st->second.t0 < 10));
    if (now2 > left + (soon ? 5.0 : std::max(50.0, std::min(150.0, 0.4 * left)))) return no("the way round is too long");
    Log(0, "%s: goes round %s, which stands in its way ahead (%+.0f m)", r.name.c_str(), r.peekFor.c_str(), now2 - left);
    Splice(r, a); r.peekLate = 0; r.noRound.clear(); r.peekNo.erase(r.peekFor);
    return true;
}

bool Board::GoalOf(const TruckRun& r, Place& out) const {
    if (r.goal == -1) { out = Place(); out.kind = PlaceKind::Park; out.id = -1; out.name = r.dest.name; out.p = r.dest.p; out.h = r.dest.h; return true; }
    if (IsSpot(r.goal)) return SpotPlace(r.goal, out);   // a fill site's spot
    const Place* p = FindPlace(r.goal); if (!p) return false;
    out = *p; return true;
}
Json Board::DestJ(const TruckRun& r) const {
    Place p; if (!GoalOf(r, p)) return Json();
    Json o = Json::Obj(); o.Set("x", p.p.x); o.Set("z", p.p.z); o.Set("h", r.goal == -1 && !r.dest.hasH ? Json() : Json(Wrap(p.h) / DEG)); o.Set("name", p.name); return o;
}

// ---------------------------------------------------------------------------------------------------------------
// (without the ground: the simulator, or a game build the survey does not know)
// A route from where the truck stands to the place: onto the nearest road, along the roads, off the road onto a
// straight run-in to the place (so it arrives facing the place's heading). With no road near either end: straight; but
// a road that joins both ends and is not much the longer way is taken all the same (a one-lane road is drawn where there
// is no other way through: straight across it would run along that road without its turn, into a truck coming on it).
Path Board::Route(V2 from, double heading, const Place& goal) {
    if (graphDirty || !net) { graphDirty = true; PumpNav(); }
    const auto& nodes = net->nodes; const auto& edges = net->edges;
    constexpr double RUNIN = 14, NEAR = 80, FAR = 250;
    V2 A = goal.p - Dir(goal.h) * RUNIN;
    struct Raw { V2 p; int sec; bool road2; int node; bool fixed = false; bool offRoad = false; bool road = false; };   // sec / road2 / road: of the stretch from here on; fixed: never moved to the right
    std::vector<Raw> raw;
    Path path;

    auto project = [&](V2 p, int& e, double& t, V2& q) {
        double best = DBL_MAX; e = -1;
        for (size_t i = 0; i < edges.size(); i++) {
            V2 a = nodes[edges[i].a].p, b = nodes[edges[i].b].p; double tt = SegT(a, b, p); V2 qq = a + (b - a) * tt;
            double d = Dist(p, qq); if (d < best) { best = d; e = (int)i; t = tt; q = qq; }
        }
        return best;
    };
    int eS = -1, eA = -1; double tS = 0, tA = 0; V2 PS, PA;
    double dS = edges.empty() ? DBL_MAX : project(from, eS, tS, PS);
    double dA = edges.empty() ? DBL_MAX : project(A, eA, tA, PA);
    bool direct = edges.empty() || dS > FAR || dA > FAR, far = dS > NEAR || dA > NEAR;
    std::vector<int> nodeSeq;
    bool sameEdge = false;
    if (!direct) {
        // Dijkstra from the projection of `from` to the projection of A, over the nodes. Leaving towards a node
        // behind the truck costs a turn round: 30 m more, so it keeps going the way it faces when it can.
        auto turnCost = [&](V2 p0, V2 p1) {
            if (Dist(p0, p1) < 1) return 0.0;
            return std::fabs(Wrap(HeadingOf(p1 - p0) - heading)) > 100 * DEG ? 30.0 : 0.0;
        };
        const Net::Edge& es = edges[eS]; const Net::Edge& ea = edges[eA];
        std::vector<double> dist(nodes.size(), DBL_MAX); std::vector<int> prev(nodes.size(), -1);
        using QE = std::pair<double, int>;
        std::priority_queue<QE, std::vector<QE>, std::greater<QE>> q;
        dist[es.a] = tS * es.len + turnCost(PS, nodes[es.a].p); q.push({dist[es.a], es.a});
        double cb = (1 - tS) * es.len + turnCost(PS, nodes[es.b].p);
        if (cb < dist[es.b]) { dist[es.b] = cb; q.push({cb, es.b}); }
        while (!q.empty()) {
            auto [d, n] = q.top(); q.pop();
            if (d > dist[n]) continue;
            for (int e : nodes[n].edges) {
                int m = edges[e].a == n ? edges[e].b : edges[e].a; double nd = d + edges[e].len;
                if (nd < dist[m]) { dist[m] = nd; prev[m] = n; q.push({nd, m}); }
            }
        }
        double viaA = dist[ea.a] + tA * ea.len, viaB = dist[ea.b] + (1 - tA) * ea.len;
        double same = eS == eA ? std::fabs(tS - tA) * es.len + turnCost(PS, PA) : DBL_MAX;
        double byRoad = dS + std::min(same, std::min(viaA, viaB)) + dA, straight = Dist(from, A);
        if (far && byRoad > 1.3 * straight + 40) direct = true;   // the road is a long way round: straight across
        else if (same <= viaA && same <= viaB) sameEdge = true;
        else {
            int last = viaA <= viaB ? ea.a : ea.b;
            if (dist[last] == DBL_MAX) direct = true;   // not connected
            else for (int n = last; n >= 0; n = prev[n]) nodeSeq.insert(nodeSeq.begin(), n);
        }
    }
    // the run-in: it must reach A going the place's way. Coming from the place's far side or from across it, it
    // first goes round: out to the side and back, then a turn onto a longer run-in line.
    auto runIn = [&](V2 prev) {
        V2 fwd = Dir(goal.h);
        if (Dist(prev, goal.p) < 3) { raw.push_back({goal.p, -1, false, -1, true}); return; }
        bool behind = Dot(A - prev, fwd) > 6 && std::fabs(Dot(A - prev, Left(goal.h))) < 1.5 * Dot(A - prev, fwd) + 4;
        if (!behind) {
            double side = Dot(prev - goal.p, Left(goal.h)) >= 0 ? 1 : -1;
            V2 B = A - fwd * 16, C = B + Left(goal.h) * (side * 16);
            if (Dot(prev - goal.p, fwd) > -RUNIN) raw.push_back({goal.p + Left(goal.h) * (side * 18), -1, false, -1});   // beside the place
            raw.push_back({C, -1, false, -1});
            raw.push_back({B, -1, false, -1});
        }
        raw.push_back({A, -1, false, -1, true});
        raw.push_back({goal.p, -1, false, -1, true});
    };
    if (direct) {
        raw.push_back({from, -1, false, -1});
        runIn(from);
        path.direct = true;
    } else {
        auto edgeBetween = [&](int a, int b) { for (int e : nodes[a].edges) if (edges[e].a == b || edges[e].b == b) return e; return -1; };
        auto tag = [&](int e) { return std::make_pair(edges[e].oneLane ? edges[e].sec : -1, !edges[e].oneLane); };
        raw.push_back({from, -1, false, -1});
        if (sameEdge) {
            auto [sec, r2] = tag(eS);
            raw.push_back({PS, sec, r2, -1, false, false, true});
        } else {
            auto [sec, r2] = tag(eS);
            raw.push_back({PS, sec, r2, -1, false, false, true});
            for (size_t i = 0; i < nodeSeq.size(); i++) {
                int e = i + 1 < nodeSeq.size() ? edgeBetween(nodeSeq[i], nodeSeq[i + 1]) : eA;
                auto [s2, rr] = tag(e);
                raw.push_back({nodes[nodeSeq[i]].p, s2, rr, nodeSeq[i], false, false, true});
            }
        }
        raw.push_back({PA, -1, false, -1, false, true});
        runIn(PA);
    }
    // keep right everywhere but on one-lane roads and the run-in (two trucks meeting off the roads pass each other),
    // then drop points that fall on each other
    raw.front().fixed = true;
    for (size_t i = 0; i + 1 < raw.size(); i++) {   // a long stretch between two fixed points: its middle keeps right too, or trucks that go and come meet head-on
        double l = Dist(raw[i].p, raw[i + 1].p); if (raw[i].sec >= 0 || !raw[i].fixed || !raw[i + 1].fixed || l < 36) continue;
        V2 d = (raw[i + 1].p - raw[i].p) * (1 / l); double k = std::min(16.0, l / 3); Raw a{raw[i].p + d * k, -1, false, -1}, b{raw[i + 1].p - d * k, -1, false, -1};
        raw.insert(raw.begin() + i + 1, {a, b}); i += 2;
    }
    for (size_t i = 0; i + 1 < raw.size(); i++) if (raw[i].sec < 0 && !(raw[i].fixed && raw[i + 1].fixed)) raw[i].road2 = true;
    std::vector<Raw> out;
    for (size_t i = 0; i < raw.size(); i++) {
        V2 off{0, 0}; int k = 0;
        auto right = [&](size_t a) { V2 d = raw[a + 1].p - raw[a].p; double l = Len(d); if (l < 0.5) return V2{0, 0}; d = d * (1 / l); return V2{-d.z, d.x}; };
        // Left(h) for d=(sin h, cos h) is (cos h, -sin h) = (d.z, -d.x); right is its negative
        if (i + 1 < raw.size() && raw[i].road2) { off = off + right(i); k++; }
        if (i > 0 && raw[i - 1].road2) { off = off + right(i - 1); k++; }
        Raw r = raw[i];
        if (k && !r.fixed) r.p = r.p + off * (set.laneOffset / k);
        if (!out.empty() && Dist(out.back().p, r.p) < 0.5 && i + 1 < raw.size()) { if (r.node >= 0) out.back().node = r.node; out.back().sec = r.sec; out.back().road2 = r.road2; out.back().road = r.road; out.back().offRoad |= r.offRoad; continue; }
        if (!out.empty() && Dist(out.back().p, r.p) < 0.5) { out.back().p = r.p; continue; }
        out.push_back(r);
    }
    // Off the road it may still run along a one-lane road, or over it (straight across, or onto a road part way along it):
    // those stretches are cut into short pieces, which MakeSpans gives that road's section, as it does on planned routes
    auto cross = [](V2 u, V2 v) { return u.x * v.z - u.z * v.x; };
    auto nearLane = [&](V2 a, V2 b) {
        for (auto& E : edges) {
            if (!E.oneLane || E.sec < 0) continue;
            V2 x = nodes[E.a].p, y = nodes[E.b].p;
            if (Dist(a, x + (y - x) * SegT(x, y, a)) < 6 || Dist(b, x + (y - x) * SegT(x, y, b)) < 6 || Dist(x, a + (b - a) * SegT(a, b, x)) < 6 || Dist(y, a + (b - a) * SegT(a, b, y)) < 6) return true;
            if (cross(b - a, x - a) * cross(b - a, y - a) < 0 && cross(y - x, a - x) * cross(y - x, b - x) < 0) return true;   // across it
        }
        return false;
    };
    double s = 0;
    for (size_t i = 0; i < out.size(); i++) {
        if (i) s += Dist(out[i - 1].p, out[i].p);
        PathPt q; q.p = out[i].p; q.s = s; q.sec = i + 1 < out.size() ? out[i].sec : -1; q.node = out[i].node; q.road = i + 1 < out.size() && out[i].road; path.pts.push_back(q);
        if (out[i].offRoad) path.sOffRoad = s;
        if (i + 1 < out.size() && !out[i].road && out[i].sec < 0) {
            double l = Dist(out[i].p, out[i + 1].p); int k = (int)std::ceil(l / 4);
            if (k > 1 && nearLane(out[i].p, out[i + 1].p)) for (int t = 1; t < k; t++) { PathPt c; c.p = out[i].p + (out[i + 1].p - out[i].p) * ((double)t / k); c.s = s + l * t / k; path.pts.push_back(c); }
        }
    }
    LaneSpans(path);
    return path;
}

// spans: stretches of one section; the entry is the section's end it comes in by. Stretches over the ground that run along
// a one-lane road get its section as well (MakeSpans), as on planned routes.
// Where it gets onto the road or off it, it keeps right of the road's line, so its points are not the end's own node: a stretch
// that begins (or ends) by an end of the section comes in by that end, and others may follow it in. Only one that comes on and
// goes off in the middle, over the ground, takes the whole section for itself
void Board::LaneSpans(Path& path) const {
    path.spans.clear(); if (!net) return;
    const auto& nodes = net->nodes; const auto& secEnds = net->secEnds;
    MakeSpans(path, *net);
    for (Span& sp : path.spans) {
        const auto& ends = secEnds[sp.sec]; if (sp.entry != -2 || ends.size() != 2) continue;
        auto nearest = [&](V2 p, double& dd) { int e = -1; dd = 1e9; for (int x : ends) if (double q = Dist(nodes[x].p, p); q < dd) { dd = q; e = x; } return e; };
        double d0, d1; int e0 = nearest(path.At(sp.s0), d0), e1 = nearest(path.At(sp.s1), d1);
        if (d0 < 12 && !(e1 == e0 && d1 < d0)) sp.entry = e0;
        else if (d1 < 12) sp.entry = ends[0] == e1 ? ends[1] : ends[0];
    }
}

V2 Board::EndOf(const Path& p, const Span& sp) const {
    V2 at = p.At(sp.s1), best = at; double bd = 45;
    if (!net) return best;
    const auto& nodes = net->nodes; const auto& secEnds = net->secEnds;
    if (sp.sec >= 0 && sp.sec < (int)secEnds.size()) for (int n : secEnds[sp.sec]) if (n >= 0 && n < (int)nodes.size() && n != sp.entry) if (double d = Dist(nodes[n].p, at); d < bd) { bd = d; best = nodes[n].p; }
    return best;
}
double Board::GoalHold(const TruckRun& r) const {
    double L = r.path.Length(), hold = L - set.waitDist;
    if (r.path.manualS >= 0) hold = std::min(hold, r.path.manualS - 4);   // not on a drawn way in: before it
    // where it backs in, the whole ground it turns on is left free, or the one coming out meets the one waiting
    if (!r.path.backIn.empty()) for (const PathPt& q : r.path.pts) {
        bool in = false; for (V2 b : r.path.backIn) if (Dist(b, q.p) < 24) { in = true; break; }
        if (in) { hold = std::min(hold, q.s - 4); break; }
    }
    double end = r.path.spans.empty() ? -1 : r.path.spans.back().s1;
    // on the road, in its lane, short of where it leaves the road for the place; but off a one-lane road that leads right up to it
    if (r.path.sOffRoad > 0 && L - r.path.sOffRoad < (r.path.planned ? 200 : 80) && !(end > r.path.sOffRoad - 25 && hold > end + GeometryOf(Kind::Hauler).len + 4)) hold = std::min(hold, r.path.sOffRoad - 10);
    return hold;
}
// the place's last way out, unless the place has been moved since (its old way out is no guide then)
const Board::Claim* Board::ExitWay(int goal) const {
    auto ew = exitWays.find(goal); auto at = exitAt.find(goal); Place pt; const Place* p = PlaceOrSpot(goal, pt);
    if (ew == exitWays.end() || !p || ew->second.p.empty()) return nullptr;
    return at == exitAt.end() || Dist(at->second, p->p) < 2 ? &ew->second : nullptr;
}
// where it waits its turn on its way in, kept clear of the place's way out (the one leaving backs out and drives off along the way
// the next comes in by): no further back than `end` (-> no room on its way in past that point)
double Board::PlaceHold(const TruckRun& r, double end) const {
    double h = GoalHold(r); const Claim* X = ExitWay(r.goal);
    if (X && h > end) { const double c = ClearOfClaim(r, *X, h, end); h = c >= 0 ? c : end; }
    // (how trucks leave it not known yet, or the place has been moved since: the one leaving may well go out the way this one comes
    // in, and finds it standing in that way at the road's end. No room there till that is known: the next waits before the road)
    else if (!X && h > end && h - end < 80 && r.path.backIn.empty()) h = end;
    return h;
}
// A one-lane road up to a load place: while one truck is loaded the next can only wait at the far end of the road if it gets off it
// there, and in a pit with one way in and out the whole way in from the road's end is the way the loaded one leaves by (NE-ORE,
// 16 Dec: the next truck waited its turn 500 m back, at the start of the road, for the whole of each load, and one truck worked).
// So a stand off that way: clear of the way in and the last way out (back-out and all, with room for the body to swing), of the
// loader's working ground and the load place, of the one-lane road and of anything that stands, on ground it can stand on, as near
// the place as that allows. The next truck drives up the road to it while one is loaded, and swaps in when that one has gone.
bool Board::QueueStand(const TruckRun& r, V2* outP, double* outH) const {
    if (r.st != Run::ToLoad || !ground || !net || r.path.spans.empty() || !r.path.planned || r.path.manualS >= 0) return false;
    const Place* gp = FindPlace(r.goal); if (!gp || gp->kind != PlaceKind::Load || !gp->entry.empty() || !gp->exit.empty()) return false;
    if (!gp->waits.empty()) return false;   // the user said where trucks wait there (board_wait.cpp)
    const Claim* XW = ExitWay(r.goal); if (!XW) return false;   // (none till one has left: how it leaves is not known)
    QStand& Q = qStands[r.goal];
    const bool fresh = now < Q.at + 3 && Q.at <= now + 600 && Dist(Q.gp, gp->p) < 0.5 && std::fabs(Wrap(Q.gh - gp->h)) < 0.05;
    if (!fresh && r.queueFor != r.goal) {
        const double L = r.path.Length(), end = r.path.spans.back().s1;
        Q = QStand(); Q.at = now; Q.gp = gp->p; Q.gh = gp->h;
        if (L - end < 150 && L - end > 0) {   // (only where the last one-lane road leads up to the place)
            const V2 E = r.path.At(end), lp = gp->p;
            std::vector<V2> way; for (double s = end; s <= L; s += 2) way.push_back(r.path.At(s)); for (V2 b : r.path.backIn) way.push_back(b);
            const Claim& X = *XW;
            std::vector<std::pair<V2, double>> keep;   // points and how far to keep from them
            for (auto& x : jobs) if (x.active || x.id == r.job) if (const Place* dig = FindPlace(x.dig)) keep.push_back({dig->p - Dir(dig->h) * 5, 17});   // the loader's working ground
            for (auto& kv : mach) { const MachineView& o = kv.second; if (kv.first == r.name || now - o.seen > 1 || Dist(o.o.p, lp) < 14) continue; if (o.o.kind != Kind::Hauler || std::fabs(o.o.v) < 0.3) keep.push_back({o.o.p, o.o.kind == Kind::Hauler ? 10.0 : 14.0}); }
            std::vector<std::pair<V2, V2>> lanes; for (auto& e : net->edges) if (e.oneLane) lanes.push_back({net->nodes[e.a].p, net->nodes[e.b].p});
            const double len = GeometryOf(Kind::Hauler).len; double best = 1e18;
            for (double dx = -70; dx <= 70; dx += 2) for (double dz = -70; dz <= 70; dz += 2) {
                const V2 p = lp + V2{dx, dz}; const double dl = Dist(p, lp); if (dl < len + 6 || dl > 70 || Dist(p, E) > 80) continue;
                for (int k = 0; k < 8; k++) {
                    const double h = k * PI / 4; const V2 f = Dir(h), side{f.z, -f.x};
                    const double score = dl + 0.5 * Dist(p, E) + 6 * (1 - Dot(f, (lp - p) * (1 / std::max(1e-6, dl)))) + 10 * (1 - Dot(f, Dir(gp->h)));   // (near the place and the road's end, facing the place and the way it stands there: in forwards)
                    if (score >= best) continue;
                    bool ok = true;
                    for (double a : {4.5, 0.0, -3.0, -6.5}) {
                        const V2 b = p + f * a;
                        for (double w : {-2.5, 0.0, 2.5}) { const V2 e = b + side * w; if (!ground->In(e, 3) || ground->Mul(e, f, false) < 0 || ground->Mul(e, side, false) < 0 || ground->Mul(e, side * -1.0, false) < 0) { ok = false; break; } }
                        if (!ok) break;
                        { const int j = ground->At(b); if (ground->treeD[j] < 2.5 || ground->ledgeD[j] < 3) { ok = false; break; } }
                        for (V2 q : way) if (Dist(b, q) < 6.5) { ok = false; break; }
                        if (ok) for (V2 q : X.p) if (Dist(b, q) < 9) { ok = false; break; }   // (the back-out is the rear axle's line: the body swings wide of it)
                        if (ok) for (auto& kq : keep) if (Dist(b, kq.first) < kq.second) { ok = false; break; }
                        if (ok) for (auto& ln : lanes) if (Dist(b, ln.first + (ln.second - ln.first) * SegT(ln.first, ln.second, b)) < 7) { ok = false; break; }
                        if (!ok) break;
                    }
                    // (and it can get there: straight over drivable ground from the way in, and not up on some bank above the pit)
                    if (ok) ok = std::fabs(ground->Y(p) - ground->Y(lp)) < 4;
                    if (ok) { ok = false; for (size_t i = 0; i < way.size() && !ok; i += 2) if (Dist(way[i], p) < 45 && ground->Line(way[i], p, false) && ground->Line(p, p - f * 6.5, false)) ok = true; }
                    if (ok) { best = score; Q.ok = true; Q.p = p; Q.h = h; }
                }
            }
        }
    }
    if (outP) *outP = Q.p; if (outH) *outH = Q.h;
    return Q.ok;
}
bool Board::QueueFree(const TruckRun& r) const {
    if (!QueueStand(r)) return false;
    for (auto& kv : runs) if (kv.first != r.name && kv.second.controlling && kv.second.queueFor == r.goal && kv.second.st == Run::ToLoad) return false;
    return true;
}
// A truck may only start down a one-lane stretch when it can get off it at the other end. Those already on the way there
// and the one at the place itself take up the room; without this, a truck that wants to come back waits for trucks that wait for it.
int Board::RoomAfter(const TruckRun& r, size_t last) const {
    const auto& sp = r.path.spans; const double len = GeometryOf(Kind::Hauler).len, slot = len + set.keepDist, end = sp[last].s1;
    const bool goal = last + 1 >= sp.size(); if (goal && r.st == Run::ToPark) return 99;
    // (between two one-lane stretches the first one waits where HoldBefore puts it, which is often further back than holdDist)
    // (at the place: where it would wait on its way in, clear of the way out, as it does: one that waited deep in the way out, back
    // on the road, stood on the very road the loaded one had to leave by)
    const double h = goal ? PlaceHold(r, end) : std::min(sp[last + 1].s0 - set.holdDist, HoldBefore(r, last + 1)); int room = h - end >= len + 3 ? 1 + (int)((h - end - len - 3) / slot) : 0;
    if (goal) room++;   // the one whose turn it is
    if (goal && r.st == Run::ToLoad && QueueStand(r)) room++;   // and one at the stand by the place, off the way (QueueStand)
    if (goal && r.queueSlot >= 0 && r.queueFor == r.goal) room += 99;   // its own waiting spot is past this road, and nobody else's (board_wait.cpp)
    const double L = r.path.Length();
    for (auto& kv : runs) {
        const TruckRun& t = kv.second; if (t.name == r.name || !t.controlling) continue;
        const bool on = t.st == Run::ToLoad || t.st == Run::ToDump || t.st == Run::ToPark;
        if (goal) {
            if (t.queueFor == r.goal && t.queueSlot >= 0) continue;                                              // at its own waiting spot: no room of anybody's
            if (t.queueFor == r.goal && t.st == Run::ToLoad) { room--; continue; }                               // at the stand, or on its way there
            // one that has just left the place and goes down this road soon, the other way: it goes first. Let in now, this one would
            // meet it on the road, or hold it at the top for the whole way up (a loaded truck waited 2 minutes for an empty one)
            if (r.st == Run::ToLoad && t.st == Run::ToDump && !t.path.pts.empty()) {
                bool first = false; for (auto& q : t.path.spans) if (q.sec == sp[last].sec) { first = q.entry != sp[last].entry && t.s < q.s0 && q.s0 - t.s < 80 && !t.held.count(q.sec); break; }
                // (only one on its way, or waiting for this road itself: one that stands waiting its turn somewhere else is no reason, and
                // may itself be waiting for this one: the loaded truck waited its turn at the dump, the one at the dump stood in line behind
                // this one, and this one waited for the loaded one)
                const MachineView* tm = Mach(t.name);
                // (nor one that has no room past this road for as long as this one has not left the place it goes to: it cannot go
                // first. Each waited for the other, the one leaving the dump 11 m from its mark, the next before the road)
                const bool waitsForMe = t.noRoom && r.leaving && r.leaving == t.goal;
                if (first && !waitsForMe && tm && (std::fabs(tm->o.v) > 0.3 || t.yielding || t.noRoom || t.waitingFor.empty())) return 0;
            }
            if (t.goal == r.goal && !on && t.st != Run::Idle && t.st != Run::Parked) { room--; continue; }   // at the place
            if (t.leaving == r.goal) { room--; continue; }                                                    // just leaving it
            if (t.goal != r.goal || t.st != r.st) continue;
            bool in = false; for (auto& q : t.path.spans) if (q.sec == sp[last].sec && t.held.count(q.sec)) in = true;
            if (in || (!t.path.pts.empty() && t.path.Length() - t.s < L - end)) room--;
        } else if (on) {
            const int next = sp[last + 1].sec; if (t.held.count(next)) continue;   // it goes on
            for (size_t i = 0; i < t.path.spans.size(); i++) if (t.path.spans[i].sec == next && t.path.spans[i].entry == sp[last + 1].entry && t.s < t.path.spans[i].s0 + 2) {
                bool in = t.path.spans[i].s0 - t.s < sp[last + 1].s0 - end; if (i && t.path.spans[i - 1].sec == sp[last].sec && t.held.count(sp[last].sec)) in = true;
                if (in) { room--; break; }
            }
        }
    }
    return room;
}
double Board::HoldBefore(const TruckRun& r, size_t idx) const {
    const Span& sp = r.path.spans[idx]; const double at = sp.s0 - set.holdDist, len = GeometryOf(Kind::Hauler).len; double best = std::max(r.s, at);
    if (r.s > at) return best;
    const bool bay = idx && sp.s0 - r.path.spans[idx - 1].s1 >= set.holdDist + len + 3;   // (a passing place it can wait in; a shorter one is driven through with both its roads taken, as before)
    const double from = std::max(r.s, idx ? r.path.spans[idx - 1].s1 + len + (bay ? 4.5 : 2) : 0.0);   // (its tail well off the stretch it came by: that road is given up 3 m past its end, ReleaseLocks, and it stops a little short)
    std::vector<V2> theirs;   // where those who come out of it go
    Box box;   // (speed only: a point further than 4.2 m from the box round theirs is further from every one of them)
    for (auto& kv : runs) if (kv.first != r.name) for (auto& q : kv.second.path.spans) if (q.sec == sp.sec && q.entry != sp.entry && kv.second.s < q.s1 + 60) {
        PathWalk w(kv.second.path);
        for (double s = q.s1; s < std::min(q.s1 + 70, kv.second.path.Length()); s += 2) { theirs.push_back(w.At(s)); box.Add(theirs.back()); }
    }
    if (theirs.empty()) return std::max(from, at - 14);   // nobody comes yet: well back all the same, for when somebody does
    for (double s = at - 14; s >= std::max(from, at - 60); s -= 2) {   // (out of the way of the first metres they come out by, too)
        // clear when every one of the five points is more than 4.2 m from every one of theirs (the nearest of all, as it was, over 4.2)
        bool clear = true;
        for (double k : {-2.0, 1.0, 4.0, 7.0, 10.0}) { V2 p = r.path.At(s - k); if (box.Far(p, 4.2 + 0.01)) continue; for (auto& q : theirs) if (!(Dist(p, q) > 4.2)) { clear = false; break; } if (!clear) break; }
        if (clear) return s;
    }
    return std::max(from, at - 14);
}

// take the section at spans[idx] and every section that follows it too closely to wait between: all or none
bool Board::TryChain(TruckRun& r, size_t idx) {
    const auto& sp = r.path.spans;
    // (too close: one waiting between them would not be clear of both. It stands holdDist short of the next, in its own lane, and
    // RoomAfter wants its tail 3 m off the first: a shorter passing place has no room, and nobody went on. A lay-by of 26 m is
    // enough: there the two lanes lie side by side from end to end, and the one waiting is clear of the one that comes out)
    size_t k = idx; const double gap = set.holdDist + GeometryOf(Kind::Hauler).len + 3;
    // (how far apart they are is the road's own, end to end, where it can be told: by its own line one truck made it a metre or
    // two more than another, one took two sections together, the other went on to wait between them, and neither could pass)
    auto apart = [&](size_t i) {
        double d = sp[i + 1].s0 - sp[i].s1; const int e = sp[i + 1].entry;
        if (net && e >= 0 && e < (int)net->nodes.size()) { V2 x = EndOf(r.path, sp[i]); if (Dist(x, r.path.At(sp[i].s1)) < 12 && Dist(net->nodes[e].p, r.path.At(sp[i + 1].s0)) < 12) d = Dist(x, net->nodes[e].p); }
        return d;
    };
    while (k + 1 < sp.size() && apart(k) < gap) k++;
    auto drop = [&] { for (size_t i = idx; i <= k; i++) locks[sp[i].sec].waiting.erase(r.name); };
    // one queue, in the order they stand: nobody takes the road from behind another that has yet to go in, and one that did gives it back
    const double mineLeft = sp[idx].s0 - r.s;
    for (auto& kv : runs) {
        TruckRun& t = kv.second; if (t.name == r.name || !t.controlling || (t.st != Run::ToLoad && t.st != Run::ToDump && t.st != Run::ToPark)) continue;
        for (auto& q : t.path.spans) if (q.sec == sp[idx].sec && q.entry == sp[idx].entry && t.s < q.s0 - 2) {
            const double left = q.s0 - t.s;
            if (left < mineLeft - 3 && !t.held.count(q.sec) && left < set.holdDist + 60) { drop(); r.noRoom = false; return false; }
            if (left > mineLeft + 3 && t.held.count(q.sec)) for (size_t i = idx; i <= k; i++) if (t.held.erase(sp[i].sec)) { SecLock& L = locks[sp[i].sec]; L.users.erase(t.name); if (L.users.empty()) L.entry = -1; }
            break;
        }
    }
    if (RoomAfter(r, k) <= 0) { drop(); r.noRoom = true; return false; }   // it does not ask for the road either: those who can go, go
    r.noRoom = false;
    // One that waits for a road this truck stands on cannot go before this one is off it: it has no say in where this one goes next,
    // however long it has waited. (It was kept the road ahead, empty, while this one stood at the end of the road it wanted too.)
    // Nor one whose wait is for this truck some other way: its turn at a place this one has, or is leaving (loaded there and sent
    // on), or it stands because this one is in its way. Given the road first, it would wait for this one, and this one for it
    // (NE-ORE, 16 Dec 19:40: the truck loaded by hand at Load 2 and sent on gave way on the long stretch to one that had waited
    // longer, its turn at Load 2, and nothing moved till one was stopped by hand)
    auto waitsForUs = [&](const std::string& w) {
        for (int s : r.held) if (auto k = locks.find(s); k != locks.end() && k->second.waiting.count(w)) return true;
        auto it = runs.find(w); if (it == runs.end()) return false; const TruckRun& t = it->second;
        if (t.goal && !t.holdsGoal && (t.goal == r.leaving || (r.holdsGoal && t.goal == r.goal))) return true;
        if (auto g = goalLock.find(t.goal); t.goal && !t.holdsGoal && g != goalLock.end() && g->second == r.name) return true;
        return t.blockedBy == r.name || (t.heldBy == r.name && now - t.heldAt < 5);
    };
    // Those on the road who will not come near the stretch of it this one drives: gone past it, away from it (a truck that set off
    // beside the road, behind one that went by, and first drove a few metres back to turn round, waited for it to leave the whole
    // section, 450 m). This one may go on with them; and then nobody more comes in till all are off (entry -3: mixed)
    auto clearOf = [&](const Span& s, const std::string& u) {
        auto it = runs.find(u); const MachineView* m = Mach(u); if (it == runs.end() || !m) return false; const TruckRun& t = it->second;
        std::vector<V2> mine; for (double x = std::max(r.s, s.s0); x <= s.s1 + 0.01; x += 2) mine.push_back(r.path.At(x)); if (mine.empty()) return false;
        auto near = [&](V2 p) { for (V2 q : mine) if (Dist(p, q) < 14) return true; return false; };
        if (near(m->o.p)) return false;
        for (auto& q : t.path.spans) if (q.sec == s.sec) for (double x = std::max(t.s, q.s0); x <= q.s1; x += 2) if (near(t.path.At(x))) return false;
        return true;
    };
    std::vector<char> mixed(k + 1, 0);
    bool ok = true;
    for (size_t i = idx; i <= k; i++) {
        SecLock& L = locks[sp[i].sec]; auto mine = L.waiting.find(r.name); const double since = mine == L.waiting.end() ? now : mine->second.since;
        if (L.users.count(r.name) && (L.users.size() == 1 || L.entry == sp[i].entry)) continue;
        bool same = L.users.empty() || (sp[i].entry >= 0 && L.entry == sp[i].entry);
        if (!same && L.entry != -3 && L.waiting.size() <= 1) { bool all = true; for (auto& u : L.users) all = all && clearOf(sp[i], u); if (all) same = true, mixed[i] = 1; }
        // fairness: an empty road goes to whoever has waited longest; and once a truck has waited 45 s at the other end, no more
        // trucks follow in this direction
        // (the same order as where ways cross, Coordinate: the one that got there first by more than 2.5 s, else the older ticket)
        bool otherWaits = false;
        auto before = [&](const std::string& o, double oSince) {
            if (std::fabs(oSince - since) > 2.5) return oSince < since;
            auto t = runs.find(o); return t != runs.end() && t->second.ticket < r.ticket - 0.01;
        };
        for (auto& w : L.waiting) if (w.first != r.name && w.second.entry != sp[i].entry && now - w.second.asked < 1 && !waitsForUs(w.first) && (L.users.empty() ? before(w.first, w.second.since) : now - w.second.since > 45)) otherWaits = true;
        if (!same || otherWaits) { ok = false; break; }
    }
    if (!ok) {
        for (size_t i = idx; i <= k; i++) { auto& W = locks[sp[i].sec].waiting; if (!W.count(r.name)) W[r.name] = {sp[i].entry, now, now}; W[r.name].asked = now; }
        return false;
    }
    for (size_t i = idx; i <= k; i++) {
        SecLock& L = locks[sp[i].sec];
        if (L.users.empty()) L.entry = sp[i].entry; else if (mixed[i]) L.entry = -3;
        L.users.insert(r.name); L.waiting.erase(r.name); L.lastEnter = now; r.held.insert(sp[i].sec); r.exits[sp[i].sec] = EndOf(r.path, sp[i]);
    }
    return true;
}

// It has come off a one-lane road, and those who wait to go on at that end stand on or by its way out: the road stays its
// own until it is past them. Were it given up, the first of them would set off into it, nose to nose, and neither could move.
bool Board::PassingWaiters(const TruckRun& r, const MachineView& m, int sec) const {
    auto x = r.exits.find(sec); auto k = locks.find(sec); if (x == r.exits.end() || k == locks.end() || Dist(m.o.p, x->second) > 60) return false;
    for (auto& w : k->second.waiting) {
        if (w.first == r.name || now - w.second.asked > 2) continue;
        if (std::fabs(m.o.v) < 0.3 && r.blockedBy != w.first) continue;   // it stands, and not for them: it waits for something else, not on its way past them
        const MachineView* o = Mach(w.first); if (!o || Dist(o->o.p, m.o.p) > 60) continue;
        if (Dist(o->o.p, m.o.p) < 14) return true;
        for (double s = r.s; s < std::min(r.s + 50, r.path.Length()); s += 2) if (Dist(r.path.At(s), o->o.p) < 9) return true;
    }
    return false;
}

// One that finds itself on a section already (its new route starts on it; a road made one lane under it) holds it. One going the
// other way from those on it makes it mixed (-3): nobody more comes in till RefreshLocks sees which way those left on it go
void Board::JoinLock(TruckRun& r, const Span& sp) {
    SecLock& k = locks[sp.sec];
    if (k.users.empty() || (k.users.size() == 1 && k.users.count(r.name))) k.entry = sp.entry;
    else if (!k.users.count(r.name) && k.entry != sp.entry && k.entry != -2) k.entry = -3;
    k.users.insert(r.name); r.held.insert(sp.sec);
}
// A section's direction is that of the trucks still on it. When the first in leaves, those after it may all go the other way (a road
// made one lane while trucks were on it both ways: it kept the direction of the one that got it first, and one going the way of
// those left on it waited for them to get all the way off, 3 minutes). Not a section a roller or a mid-section entry holds (-2)
void Board::RefreshLocks() {
    const double len = GeometryOf(Kind::Hauler).len;
    for (auto& kv : locks) {
        SecLock& L = kv.second; if (L.users.empty() || L.entry == -2) continue;
        int e = -9; bool ok = true;
        for (auto& u : L.users) {
            auto it = runs.find(u); if (it == runs.end()) { ok = false; break; }
            const TruckRun& t = it->second; int mine = -9;
            for (auto& sp : t.path.spans) if (sp.sec == kv.first && t.s < sp.s1 + len) { mine = sp.entry; break; }
            if (mine < 0 || (e != -9 && mine != e)) { ok = false; break; }
            e = mine;
        }
        if (ok && e >= 0 && e != L.entry) L.entry = e;
    }
}

void Board::ReleaseLocks(TruckRun& r, bool all) {
    Geometry G = GeometryOf(Kind::Hauler); const MachineView* m0 = Mach(r.name);
    for (auto it = r.held.begin(); it != r.held.end();) {
        int sec = *it; bool keep = false;
        for (auto& sp : r.path.spans) if (sp.sec == sec && r.s < sp.s1 + G.len && (!all || (r.s > sp.s0 - 2 && r.st != Run::Idle && r.st != Run::Parked))) keep = true;   // its tail is still in; and while it stands on one and looks for another way, that road stays its own
        if (const MachineView* m = Mach(r.name); !keep && m && r.st != Run::Idle && r.st != Run::Parked) {
            bool before = false; for (auto& sp : r.path.spans) before = before || (sp.sec == sec && r.s < sp.s0 - 2);
            auto x = r.exits.find(sec); if (!before && x != r.exits.end() && Dist(m->o.p, x->second) < G.len + 3) keep = true;
        }
        if (!keep && m0 && r.st != Run::Idle && r.st != Run::Parked && PassingWaiters(r, *m0, sec)) keep = true;
        if (keep) { ++it; continue; }
        SecLock& L = locks[sec]; L.users.erase(r.name); if (L.users.empty()) L.entry = -1;
        it = r.held.erase(it);
    }
    if (all) for (auto& kv : locks) kv.second.waiting.erase(r.name);
}

// ---------------------------------------------------------------------------------------------------------------
// Coordination: the trucks see each other's plans, not only where each one is.
// A truck's claim is the ground it will sweep from now on, in the order it drives it: the rest of a turn in several goes, backing
// out, its route up to where it means to stop (sPlan: a turn it waits for at a place, a one-lane road, a queue), and backing in when
// it goes all the way. Each point has the time its nose gets there and the time its tail has gone, from the speeds it drives.
// A truck that stands at its own stop has no claim: it is in the way, not on its way (what stands is ObstacleLimit's and the
// planner's). Two claims meet where their points come within a body's width of each other at overlapping times, going across
// each other or head on (one behind the other the same way is following, which ObstacleLimit keeps apart; and on a one-lane
// road its lock decides). Then one goes first, settled once for the two and kept while they meet:
//   1. one that cannot stop short (it is turning or backing, or too close at its speed) goes first;
//   2. one on a one-lane road it holds goes first, to get off it;
//   3. one that gets there clearly sooner (2.5 s) goes first;
//   4. else the one whose leg began first (a loaded one counts as a minute older): the queue is first come, first served, and
//      a truck that has waited does not wait for every newcomer.
// The other stops where its body is clear of the first's way, before where they meet, and goes once that has gone by. One that
// is already in the other's way when they first meet, and cannot stop clear, goes first instead. Each truck's stop is worked
// out against the others' plans before they give way to anyone, so waits can form a ring (A for B, B for C, C for A): then the
// oldest in the ring goes first.
static V2 UnitOf(V2 d) { double l = Len(d); return l > 1e-9 ? d * (1 / l) : V2{0, 1}; }
bool Board::ClaimOf(const TruckRun& r, const MachineView& m, Claim& c) const {
    c = Claim();
    if (!r.controlling || !(r.st == Run::ToLoad || r.st == Run::ToDump || r.st == Run::ToPark) || r.ask || r.planning || r.freeing) return false;
    const Path& P = r.path; if (P.pts.size() < 2 && P.turn.empty()) return false;
    if (r.makingWay) {   // backing up its own route, out of another's way: that is all it will do (it stops there)
        double t = 0; V2 last = m.o.p;
        for (size_t i = 0; i < r.wayLine.size(); i++) {
            V2 q = r.wayLine[i], d = UnitOf(i + 1 < r.wayLine.size() ? r.wayLine[i + 1] - q : i ? q - r.wayLine[i - 1] : V2{0, 1}); t += Dist(q, last) / 1.0; last = q;
            c.p.push_back(q); c.d.push_back(d); c.s.push_back(-1); c.tIn.push_back((float)t); c.tOut.push_back((float)(t + 10)); c.sec.push_back(-1);
            c.x0 = std::min(c.x0, q.x); c.x1 = std::max(c.x1, q.x); c.z0 = std::min(c.z0, q.z); c.z1 = std::max(c.z1, q.z);
        }
        c.committed = true; return c.p.size() >= 2;
    }
    const Geometry G = GeometryOf(m.o); const double tail = G.len + 2, L = P.Length(), v0 = std::fabs(m.o.v);
    const bool moves = !P.turn.empty() || r.backing || r.backingIn;
    const double sEnd = std::min({L, r.sPlan >= 0 ? r.sPlan : L, (moves ? 0 : r.s) + 160});
    if (!moves && v0 < 0.3 && sEnd - r.s < 1.5) return false;   // it stands at its own stop
    c.committed = moves;
    double t = 0; V2 last = m.o.p; bool first = true;
    auto add = [&](V2 p, V2 d, double s, double v, int sec) {
        double l = Dist(p, last); if (!first && l < 1.0) return;
        t += first ? 0 : l / std::max(0.8, v); first = false; last = p;
        c.p.push_back(p); c.d.push_back(d); c.s.push_back((float)s); c.tIn.push_back((float)t); c.tOut.push_back((float)(t + tail / std::max(0.8, v) + 0.5)); c.sec.push_back(sec);
        c.x0 = std::min(c.x0, p.x); c.x1 = std::max(c.x1, p.x); c.z0 = std::min(c.z0, p.z); c.z1 = std::max(c.z1, p.z);
    };
    auto line = [&](const std::vector<V2>& q, double v, double ext) {   // a line driven slowly (forwards or back), and `ext` m on past its end
        for (size_t i = 0; i < q.size(); i++) { V2 d = i + 1 < q.size() ? UnitOf(q[i + 1] - q[i]) : i ? UnitOf(q[i] - q[i - 1]) : V2{0, 1}; add(q[i], d, -1, v, -1); }
        if (q.size() >= 2 && ext > 0) { V2 d = UnitOf(q.back() - q[q.size() - 2]); for (double e = 2; e <= ext; e += 2) add(q.back() + d * e, d, -1, v, -1); }
    };
    for (auto& leg : P.turn) line(leg.p, 0.8, leg.rev ? G.len - 2 : 0);   // (backwards the tail goes first: a body's length further)
    if (r.backing) {
        if (!P.backOut.empty()) line(P.backOut, 1.0, 3);
        else { double gone = r.s > 0 ? -Dot(m.o.p - r.backP, Dir(r.backH)) : 0, left = std::max(0.0, P.back - gone); std::vector<V2> q; V2 b = Dir(r.backH == 0 && r.s == 0 ? m.o.h : r.backH) * -1; for (double e = 0; e <= left + G.len; e += 2) q.push_back(m.o.p + b * e); line(q, 1.0, 0); }
    }
    if (!r.backingIn) {
        const double vRoad = set.maxSpeed / 3.6, vLane = set.laneSpeed / 3.6, s0 = moves ? 0 : r.s;
        size_t k = 0, sp = 0;
        for (double s = s0; s <= sEnd + 1e-6; s += 2) {
            while (k + 1 < P.pts.size() && P.pts[k + 1].s <= s) k++;
            while (sp < P.spans.size() && P.spans[sp].s1 < s) sp++;
            const bool lane = sp < P.spans.size() && P.spans[sp].s0 <= s + 5; int sec = sp < P.spans.size() && P.spans[sp].s0 <= s ? P.spans[sp].sec : -1;
            double v = std::min(lane ? vLane : vRoad, P.planned ? std::max(1.0, P.pts[k].v) : 99.0); if (r.vCap > 0) v = std::min(v, r.vCap);
            if (s - s0 < 12) v = std::max(0.8, std::min(v, v0 + 0.6 * (s - s0)));   // getting going
            V2 p = P.At(s); add(p, UnitOf(P.At(s + 1) - P.At(s - 1)), s, v, sec);
        }
    }
    if ((r.backingIn || sEnd >= L - 1) && !P.backIn.empty()) line(P.backIn, 0.8, G.len - 2);
    return c.p.size() >= 2;
}

// where `r` can stand, at `upTo` on its route or back from there to `down`, with its body clear of B's way (-1: nowhere). One that
// passes it the other way, 4 m off or more, in its own lane, is no matter
double Board::ClearOfClaim(const TruckRun& r, const Claim& B, double upTo, double down) const {
    auto clear = [&](V2 p, V2 d) {
        if (p.x < B.x0 - 5 || p.x > B.x1 + 5 || p.z < B.z0 - 5 || p.z > B.z1 + 5) return true;
        for (size_t j = 0; j < B.p.size(); j++) { double e = Dist(p, B.p[j]); if (e < 4.6 && !(e > 4.0 && Dot(d, B.d[j]) < -0.85)) return false; }
        return true; };
    for (double s = upTo; s >= down; s -= 1) {
        V2 a = r.path.At(s), b = r.path.At(s - 4), c = r.path.At(s - 8), d = UnitOf(r.path.At(s + 1) - r.path.At(s - 1)), e = UnitOf(b - c);
        if (clear(a, d) && clear(b, e) && clear(c, e)) return s;
    }
    return -1;
}

// A truck that waits (its turn at a place, a one-lane road, in line) never waits where another truck going elsewhere has to pass:
// the one leaving the place it waits for (it backs out, then drives off along the way the waiting ones come in by), or one that
// stands because this one is in its way, or gives way to it. It keeps its wait clear of that one's way; and one that stands in it
// already makes way: it backs up its own route until its body is clear, at once (NE-ORE, 16 Dec: hauler_2 waited its turn at Load 1
// in the pit's only way out, the loaded truck leaving waited for it, it for its turn, and nothing moved for 5 minutes).
// Returns true when it has begun to make way.
bool Board::KeepClear(TruckRun& r, const MachineView& m, double L, double& sStop) {
    // (one that goes all the way, its turn at the place, is Coordinate's: it gives way where their ways cross, clear of the other's way)
    const bool going = sStop > L - 1; if (going || r.backingIn) { r.clearOf.clear(); return false; }
    Place gpt; const Place* gp = PlaceOrSpot(r.goal, gpt);
    for (auto& kv : runs) {
        const TruckRun& t = kv.second; if (kv.first == r.name || !t.controlling || !claims.count(kv.first)) continue;
        const MachineView* tm = Mach(kv.first); if (!tm) continue;
        const bool leaver = !going && t.leaving && t.leaving == r.goal && !r.holdsGoal && t.goal != r.goal;
        bool stopped = t.goal != r.goal && std::fabs(tm->o.v) < 0.3 && std::fabs(Wrap(tm->o.h - m.o.h)) > 60 * DEG /* (not one behind it in line) */ &&
                       ((t.blockedBy == r.name && now - t.blockedSince > 2) || t.resvFor == r.name);
        const bool chain = t.makingWay && t.heldBy == r.name && now - t.heldAt < 1;   // one making way backs into this one: it goes back too
        if (!leaver && !stopped && !chain) continue;
        if (r.clearOf != kv.first) {
            r.clearOf = kv.first; r.waySaid = false; const Place* lp = leaver ? gp : nullptr;
            r.clearAt = lp ? lp->p : m.o.p; r.clearR = lp ? 70 : 50;   // (the pit round the place it leaves; or round where this one stands)
        }
        r.clearUntil = now + 15; break;
    }
    if (r.clearOf.empty()) return false;
    auto it = runs.find(r.clearOf); auto c = claims.find(r.clearOf);
    if (now > r.clearUntil || it == runs.end() || c == claims.end() || !it->second.controlling || it->second.goal == r.goal) { r.clearOf.clear(); return false; }
    Claim C; for (size_t i = 0; i < c->second.p.size(); i++) if (Dist(c->second.p[i], r.clearAt) < r.clearR) {
        V2 q = c->second.p[i]; C.p.push_back(q); C.d.push_back(c->second.d[i]); C.x0 = std::min(C.x0, q.x); C.x1 = std::max(C.x1, q.x); C.z0 = std::min(C.z0, q.z); C.z1 = std::max(C.z1, q.z); }
    if (C.p.empty()) return false;
    const double h = ClearOfClaim(r, C, sStop, r.s - 0.01);
    if (h >= 0) { if (h < sStop - 0.5) { sStop = h; r.clearUntil = std::max(r.clearUntil, now + 3); if (h - r.s < 25) r.waitingFor = "keeping clear of " + r.clearOf + "'s way"; } return false; }
    r.clearUntil = std::max(r.clearUntil, now + 3);
    // nowhere clear short of where it means to wait: a little further on, if it waits for something there (never onto a one-lane road,
    // nor up to its end: those who come off it). The loaded truck that had just left the place stood before the one-lane road to the dump,
    // in the way in of the next one, and could not back up: it had come only a few metres
    if (r.yielding || r.noRoom) {   // (only one waiting for a one-lane road: the place's turn and queue rules chose its stop)
        double lim = std::min(L - 1, r.s + 40);
        for (auto& sp : r.path.spans) if (sp.s1 > r.s) { lim = std::min(lim, sp.s0 - set.holdDist); break; }
        for (double x = sStop + 1; x <= lim; x += 1) if (ClearOfClaim(r, C, x, x) >= 0) { sStop = x; r.waitingFor = "moving up, clear of " + r.clearOf + "'s way"; return false; }
    }
    sStop = r.s; r.waitingFor = "in " + r.clearOf + "'s way: making way";
    if (std::fabs(m.o.v) > 0.3 || now < r.wayNext) return false;
    // back up its own track (the trail of its front: its route may have been made afresh where it stands), the rear axle leading,
    // until its body is clear; never onto or along a one-lane road (the one leaving may need it), nor from one
    const Geometry G = GeometryOf(m.o); const bool hinge = m.o.steer == Obs::Steer::Hinge; const double len = hinge ? G.lf + G.lr : G.lf;
    for (auto& sp : r.path.spans) if (sp.s0 - 2 < r.s && sp.s1 + len + 2 > r.s) { r.wayNext = now + 5; return false; }
    auto nearLane = [&](V2 p) {
        if (!net) return false;
        for (auto& E : net->edges) { if (!E.oneLane || E.sec < 0) continue; V2 x = net->nodes[E.a].p, y = net->nodes[E.b].p; if (Dist(p, x + (y - x) * SegT(x, y, p)) < 7) return true; }
        return false; };
    Path T; { PathPt q; q.p = m.o.p; T.pts.push_back(q); }
    size_t from = m.trail.size(); while (from > 0 && Dot(m.trail[from - 1] - m.o.p, Dir(m.o.h)) > -0.5) from--;
    V2 way = Dir(hinge ? m.o.h - m.o.g : m.o.h) * -1.0;
    for (size_t i = from; i-- > 0 && T.pts.back().s < 130 + len;) {
        V2 q = m.trail[i], d = q - T.pts.back().p; double l = Len(d); if (l < 0.5 || Dot(d * (1 / l), way) < 0.3) continue; if (l > 6.5 || nearLane(q)) break;
        way = d * (1 / l); PathPt t; t.p = q; t.s = T.pts.back().s + l; T.pts.push_back(t);
    }
    // the body at x back along it: its front there, the rest of it behind (further along the track)
    auto clearAt = [&](double x) {
        auto ok = [&](V2 p, V2 d) {
            if (p.x < C.x0 - 5 || p.x > C.x1 + 5 || p.z < C.z0 - 5 || p.z > C.z1 + 5) return true;
            for (size_t j = 0; j < C.p.size(); j++) { double e = Dist(p, C.p[j]); if (e < 4.6 && !(e > 4.0 && Dot(d, C.d[j]) < -0.85)) return false; }
            return true; };
        V2 d = UnitOf(T.At(x) - T.At(x + 1));
        return ok(T.At(x), d) && ok(T.At(x + 4), d) && ok(T.At(x + 8), d); };
    double to = -1; for (double x = 3; x + len + 1 <= T.Length(); x += 1) if (clearAt(x)) { to = x; break; }
    if (to < 0) { if (!r.waySaid) { r.waySaid = true; Log(1, "%s: stands in %s's way and has no room to back out of it along its track", r.name.c_str(), r.clearOf.c_str()); } r.wayNext = now + 10; return false; }
    const double hr = hinge ? m.o.h - m.o.g : m.o.h;
    std::vector<V2> line{hinge ? m.o.p - Dir(m.o.h) * G.lf - Dir(hr) * G.lr : m.o.p - Dir(m.o.h) * G.lf};
    for (double x = len + 1.5; x <= to + len + 0.01; x += 1.5) line.push_back(T.At(x));
    if (line.size() < 2) { r.wayNext = now + 10; return false; }
    r.makingWay = true; r.wayLine = line; r.wayS = std::max(0.0, r.s - to); r.wayS0 = r.s; r.wayT = now; r.backS = 0; r.behindT = 0; r.pushT = -1; r.iv = 0; r.lastMoveT = now; r.lastMoveP = m.o.p;
    Log(0, "%s: makes way for %s: backs %.0f m up its track", r.name.c_str(), r.clearOf.c_str(), to);
    return true;
}
// backing up its route out of another's way, until its body is clear (or it cannot go on: someone behind it, a while)
void Board::MakingWay(TruckRun& r, const MachineView& m, Controls& c) {
    double lat = 0, hr = 0, want = 0, v = m.o.v; std::string what; const double left = BackAlong(r, m, r.wayLine, c, lat, hr, want, what);
    bool done = left < 0.3 || std::fabs(lat) > 3 || now - r.wayT > 40;
    r.why = "making way for " + r.clearOf;
    if (!done && want < 0.15) {
        c.drive = 0; c.brake = 1; r.pushT = -1; r.why = "making way for " + r.clearOf + ": waiting, " + what + " behind it"; Held(r, what);
        if (r.behindT <= 0) r.behindT = now;
        done = now - r.behindT > 10;
    } else if (!done) {
        r.behindT = 0; BackTo(r, v, want, 0.85, c);
        if (c.drive < -0.6 && std::fabs(v) < 0.15) { if (r.pushT < 0) r.pushT = now; } else r.pushT = -1;
        if (r.pushT >= 0 && now - r.pushT > 3) done = true;
    }
    if (!done) return;
    c.drive = 0; c.brake = 1; r.pushT = -1; if (std::fabs(v) > 0.1) return;   // stops first
    r.makingWay = false; r.behindT = 0; r.iv = 0; r.wayNext = now + 8; r.lastMoveT = now; r.lastMoveP = m.o.p; r.headT = -1;
    r.s = r.path.Project(m.o.p, std::max(0.0, r.wayS - 8), r.wayS0 + 1);   // (off its route, its route begun where it stood: a new one from here)
}

bool Board::GoesFirst(const std::string& a, const std::string& b) const {
    auto it = firstOf.find(a < b ? std::make_pair(a, b) : std::make_pair(b, a));
    return it != firstOf.end() && now - it->second.seen < 3 && it->second.who == a;
}

void Board::Coordinate() {
    for (auto& kv : runs) { kv.second.resvHold = 1e18; }
    if (now - claimsAt < 0.1 && claimsAt <= now) {   // (ten times a second: the holds found then stand till the next time)
        for (auto& kv : runs) if (auto it = holdsNow.find(kv.first); it != holdsNow.end()) { kv.second.resvHold = it->second.first; kv.second.resvFor = it->second.second; }
        return;
    }
    claimsAt = now; holdsNow.clear(); claims.clear(); RefreshLocks();
    for (auto& kv : runs) {   // the way out of a place, as the last one to leave it went (kept: the next one leaves the same way, much as not)
        const TruckRun& t = kv.second; if (!t.leaving || !t.controlling || t.path.pts.size() < 2 || t.s > 5 || t.ask || t.planning) continue;
        Claim E; auto add = [&](V2 p, V2 d) { E.p.push_back(p); E.d.push_back(d); E.x0 = std::min(E.x0, p.x); E.x1 = std::max(E.x1, p.x); E.z0 = std::min(E.z0, p.z); E.z1 = std::max(E.z1, p.z); };
        const auto& B = t.path.backOut; for (size_t i = 0; i < B.size(); i++) add(B[i], UnitOf(i + 1 < B.size() ? B[i + 1] - B[i] : i ? B[i] - B[i - 1] : V2{0, 1}) * -1.0);
        double end = std::min(100.0, t.path.Length()); for (auto& sp : t.path.spans) { end = std::min(end, sp.s0); break; }
        size_t k = 0; for (double x = 0; x <= end; x += 2) { while (k + 1 < t.path.pts.size() && t.path.pts[k + 1].s <= x) k++; if (t.path.pts[k].road) break; add(t.path.At(x), UnitOf(t.path.At(x + 1) - t.path.At(x - 1))); }
        if (E.p.size() >= 2) { exitWays[t.leaving] = std::move(E); Place pt; if (const Place* lp = PlaceOrSpot(t.leaving, pt)) exitAt[t.leaving] = lp->p; }
    }
    std::vector<std::string> who;
    for (auto& kv : runs) { const MachineView* m = Mach(kv.first); Claim c; if (m && now - m->seen <= 1 && ClaimOf(kv.second, *m, c)) { claims[kv.first] = std::move(c); who.push_back(kv.first); } }
    // (a pair's word is kept while they still meet; and while one of the two looks for a new way close to the other, so that it is
    // not settled afresh, and otherwise, the moment it has one)
    for (auto it = firstOf.begin(); it != firstOf.end();) {
        auto a = runs.find(it->first.first), b = runs.find(it->first.second); const MachineView *ma = Mach(it->first.first), *mb = Mach(it->first.second);
        const bool replans = a != runs.end() && b != runs.end() && ma && mb && (a->second.ask || a->second.planning || b->second.ask || b->second.planning) && Dist(ma->o.p, mb->o.p) < 40 && now - it->second.seen < 20;
        if (replans) it->second.seen = std::max(it->second.seen, now - 2.5);
        if (now - it->second.seen > 3 || it->second.seen > now + 1) it = firstOf.erase(it); else ++it;
    }
    struct Meet { size_t i0 = SIZE_MAX, j0 = SIZE_MAX, j1 = 0; };
    // where A's claim first meets B's, and the stretch of B's that it meets
    auto meet = [&](const Claim& A, const Claim& B) {
        Meet M; const double pad = 2.0;
        if (A.x0 > B.x1 + 4.5 || B.x0 > A.x1 + 4.5 || A.z0 > B.z1 + 4.5 || B.z0 > A.z1 + 4.5) return M;
        for (size_t i = 0; i < A.p.size(); i++) for (size_t j = 0; j < B.p.size(); j++) {
            if (std::fabs(A.p[i].x - B.p[j].x) > 4.5 || std::fabs(A.p[i].z - B.p[j].z) > 4.5) continue;
            const double cs = Dot(A.d[i], B.d[j]); if (cs > 0.85) continue;                    // the same way: following
            if (A.sec[i] >= 0 && A.sec[i] == B.sec[j]) continue;                                 // the one-lane road's lock decides
            if (Dist(A.p[i], B.p[j]) > (cs < -0.85 ? 3.4 : 4.2)) continue;
            if (A.tIn[i] - pad > B.tOut[j] + pad || B.tIn[j] - pad > A.tOut[i] + pad) continue;  // not there at the same time
            if (M.i0 == SIZE_MAX) M.i0 = i; M.j0 = std::min(M.j0, j); M.j1 = std::max(M.j1, j);
        }
        return M;
    };
    // where `r` can stand, before index i0 of its claim, with its body clear of B's points j0..j1 (and a little either side)
    auto holdAt = [&](const TruckRun& r, const Claim& A, size_t i0, const Claim& B, const Meet& M) {
        if (A.s[i0] < 0) return -1.0;   // it meets them turning or backing: it cannot stop for them there
        // (clear of all of the first's way, not only where they meet: it must not stand in it anywhere)
        // (one that passes it the other way in its own lane, 4 m off or more, is no matter)
        (void)M; auto clear = [&](V2 p, V2 d) {
            if (p.x < B.x0 - 5 || p.x > B.x1 + 5 || p.z < B.z0 - 5 || p.z > B.z1 + 5) return true;
            for (size_t j = 0; j < B.p.size(); j++) { double e = Dist(p, B.p[j]); if (e < 4.6 && !(e > 4.0 && Dot(d, B.d[j]) < -0.85)) return false; }
            return true; };
        for (double s = A.s[i0] - 1; s >= r.s - 0.01; s -= 1) {
            V2 a = r.path.At(s), b = r.path.At(s - 4), c = r.path.At(s - 8), d = UnitOf(r.path.At(s + 1) - r.path.At(s - 1)), e = UnitOf(b - c);
            if (clear(a, d) && clear(b, e) && clear(c, e)) return s;
        }
        return -1.0;
    };
    std::map<std::string, std::string> edge;   // who waits for whom (the one it stops first for)
    for (size_t x = 0; x < who.size(); x++) for (size_t y = x + 1; y < who.size(); y++) {
        const std::string &a = who[x], &b = who[y]; Claim &A = claims[a], &B = claims[b];
        Meet ab = meet(A, B); if (ab.i0 == SIZE_MAX) continue;
        Meet ba = meet(B, A); if (ba.i0 == SIZE_MAX) continue;
        TruckRun &ra = runs[a], &rb = runs[b]; const MachineView *ma = Mach(a), *mb = Mach(b);
        auto key = std::make_pair(a, b); First& f = firstOf[key]; const bool fresh = f.who.empty();
        // (one that stands, and is not turning or backing, can stop short: it has. A truck standing in line by where their ways cross
        // went first for being close to it, and the loaded one leaving the place waited for it, which waited for its turn, 5 minutes)
        auto cannotStop = [&](const TruckRun& r, const MachineView* m, const Claim& C, size_t i0) { if (C.committed || C.s[i0] < 0) return true; double v = m ? std::fabs(m->o.v) : 0; if (v < 0.3) return false; return C.s[i0] - r.s < v * v / 1.8 + 3; };
        if (fresh) {
            const bool ca = cannotStop(ra, ma, A, ab.i0), cb = cannotStop(rb, mb, B, ba.i0);
            const bool la = !ra.held.empty(), lb = !rb.held.empty();
            const double ta = A.tIn[ab.i0], tb = B.tIn[ba.i0];
            if (ca != cb) { f.who = ca ? a : b; f.why = "it cannot stop short"; }
            else if (la != lb) { f.who = la ? a : b; f.why = "it is on a one-lane road"; }
            else if (std::fabs(ta - tb) > 2.5) { f.who = ta < tb ? a : b; f.why = "it gets there first"; }
            else if (std::fabs(ra.ticket - rb.ticket) > 0.01) { f.who = ra.ticket < rb.ticket ? a : b; f.why = "it set off first"; }
            else { f.who = a < b ? a : b; f.why = "by name"; }
            auto& last = lastFirst[key]; const bool was = !last.first.empty() && last.first != "-" && last.first != f.who;
            if (was && now - last.second < 60) flips++;
            if (was && now - last.second < 10) { meetFlips++; Log(0, "flip: %s now goes before %s (%s), %.0f s after the other way", f.who.c_str(), (f.who == a ? b : a).c_str(), f.why.c_str(), now - last.second); }
        }
        f.seen = now;
        // the first is held up by the other's body all the same (its nose right at it, say): then the other goes first, once; and if
        // the first cannot then stand clear either, neither gives way to the other's plan while they meet (who = "-": the rules for
        // two nose to nose settle it, StepTruck's). Kept, so that it is not settled the same way again in a moment
        if (f.who == "-") continue;
        bool heldUp = false;
        if (!fresh && f.why.rfind("held up", 0) != 0) {
            const std::string lo = f.who == a ? b : a; const TruckRun& W = f.who == a ? ra : rb;
            if (W.blockedBy == lo && now - W.blockedSince > 4) { Log(0, "%s goes first after all: %s is held up by it", lo.c_str(), f.who.c_str()); f.who = lo; f.why = "held up by the other"; heldUp = true; flips++; meetFlips++; }
        }
        // the other stops clear of the first's way; if it cannot (it is in its way already), it goes first instead
        bool held = false;
        for (int pass = 0; pass < 2; pass++) {
            const bool aFirst = f.who == a; TruckRun& lo = aFirst ? rb : ra; const Claim& LC = aFirst ? B : A; const Claim& HC = aFirst ? A : B; const Meet& LM = aFirst ? ba : ab;
            const double h = holdAt(lo, LC, LM.i0, HC, LM);
            if (h >= 0) {
                if (fresh) Log(0, "%s lets %s go first where their ways cross (%s)", lo.name.c_str(), f.who.c_str(), f.why.c_str());
                auto& H = holdsNow[lo.name]; if (H.second.empty() || h < H.first) { H = {h, f.who}; edge[lo.name] = f.who; }
                held = true; break;
            }
            if (pass == 0 && (heldUp || f.why.rfind("held up", 0) == 0)) { f.who = "-"; f.why = "neither can stand clear"; held = true; break; }   // (kept while they meet)
            if (pass == 0) { f.who = aFirst ? b : a; f.why = "the other is in its way already"; if (!fresh) { flips++; meetFlips++; Log(0, "flip: %s now goes first, before %s: it cannot stand clear of %s's way", lo.name.c_str(), (lo.name == a ? b : a).c_str(), (lo.name == a ? b : a).c_str()); } }
        }
        // Neither can stand clear of the other's way (head on in a cutting, say): no say here, the rules for two nose to nose settle it
        // (StepTruck's), and it is looked at afresh at the next look. Not counted as the word changing (two trucks in an 8 m corridor
        // turned it over ten times a second), and said once a minute
        if (!held) { firstOf.erase(key); lastFirst[key] = {"-", now}; if (double& said = saidNeither[key]; said <= 0 || now - said > 60) { said = now; Log(0, "%s and %s meet where neither can stand clear of the other's way", a.c_str(), b.c_str()); } }
        else if (f.who != "-") lastFirst[key] = {f.who, now};   // neither can stand clear of the other's way: no say here (they are nose to nose: StepTruck's rules)
    }
    // the loaders' plans (Steady Loader, FleetBoardPutPlan): a truck whose way meets one at about the same time gives way to it, always
    // (the loader reads the trucks' plans as they stand after that, and keeps out of their way where it can)
    for (auto& lk : loaders) {
        const LoaderRun& lr = lk.second; if (lr.planAt < 0 || now - lr.planAt > 1.0 || lr.planP.size() < 2) continue;
        Claim C; const double age = now - lr.planAt;
        for (size_t i = 0; i < lr.planP.size(); i++) {
            V2 d = UnitOf(i + 1 < lr.planP.size() ? lr.planP[i + 1] - lr.planP[i] : lr.planP[i] - lr.planP[i - 1]); double t = std::max(0.0, lr.planT[i] - age);
            C.p.push_back(lr.planP[i]); C.d.push_back(d); C.s.push_back(-1); C.tIn.push_back((float)t); C.tOut.push_back((float)(t + 5)); C.sec.push_back(-1);
            C.x0 = std::min(C.x0, lr.planP[i].x); C.x1 = std::max(C.x1, lr.planP[i].x); C.z0 = std::min(C.z0, lr.planP[i].z); C.z1 = std::max(C.z1, lr.planP[i].z);
        }
        for (auto& n : who) {
            Claim& A = claims[n]; Meet M = meet(A, C); if (M.i0 == SIZE_MAX) continue;
            TruckRun& r = runs[n]; const double h = holdAt(r, A, M.i0, C, M); if (h < 0) continue;
            auto& H = holdsNow[n]; if (H.second.empty() || h < H.first) H = {h, lk.first};
        }
    }
    // a ring of waits: the oldest leg in it goes first
    for (auto& kv : edge) {
        std::vector<std::string> path{kv.first}; std::string at = kv.second;
        while (edge.count(at) && std::find(path.begin(), path.end(), at) == path.end() && path.size() < 20) { path.push_back(at); at = edge[at]; }
        auto loop = std::find(path.begin(), path.end(), at); if (loop == path.end()) continue;
        std::string best = *loop; for (auto it = loop; it != path.end(); ++it) if (runs[*it].ticket < runs[best].ticket) best = *it;
        const std::string& over = edge[best]; First& f = firstOf[best < over ? std::make_pair(best, over) : std::make_pair(over, best)];
        Log(1, "%s and %s wait for each other in a ring: %s goes first", best.c_str(), over.c_str(), best.c_str());
        f.who = best; f.why = "a ring of waits"; f.seen = now; holdsNow.erase(best); edge.erase(best); break;
    }
    for (auto& kv : runs) if (auto it = holdsNow.find(kv.first); it != holdsNow.end()) { kv.second.resvHold = it->second.first; kv.second.resvFor = it->second.second; } else kv.second.resvFor.clear();
}

// ---- the link with Steady Loader (fleet_link.h): plans both ways
void Board::LoaderPlan(const char* loader, const FleetPlan* plan) {
    if (!loader || !plan || plan->size < (int)offsetof(FleetPlan, pts)) return;
    FleetPlan p; std::memset(&p, 0, sizeof p); std::memcpy(&p, plan, std::min<size_t>(sizeof p, (size_t)plan->size));
    std::lock_guard<std::mutex> l(mu);
    LoaderRun& lr = loaders[loader]; lr.name = loader; lr.planP.clear(); lr.planT.clear();
    const int n = std::max(0, std::min(p.count, FLEET_PLAN_PTS));
    for (int i = 0; i < n; i++) if (std::isfinite(p.pts[i].x) && std::isfinite(p.pts[i].z) && std::isfinite(p.pts[i].t)) { lr.planP.push_back({p.pts[i].x, p.pts[i].z}); lr.planT.push_back(p.pts[i].t); }
    lr.zoneP = {p.zone_x, p.zone_z}; lr.zoneR = std::isfinite(p.zone_r) ? Cl(p.zone_r, 0, 40) : 0; lr.planAt = now;
}
// the i-th truck near the loader that has a plan: its claim up to where it next stops (giving way included)
int Board::TruckPlan(const char* loader, int i, FleetPlan* out) {
    if (!loader || !out || i < 0) return 0;
    std::lock_guard<std::mutex> l(mu);
    const MachineView* lm = Mach(loader); if (!lm) return 0;
    int k = 0;
    for (auto& kv : claims) {
        const Claim& c = kv.second; auto r = runs.find(kv.first); if (r == runs.end() || c.p.empty() || r->second.blockedBy == loader) continue;   // (not one that waits for the loader itself)
        bool near = false; for (V2 q : c.p) if (Dist(q, lm->o.p) < 60) { near = true; break; } if (!near) continue;
        if (k++ != i) continue;
        // (the caller says how big its FleetPlan is in out->size: no more than that is written)
        const size_t cap = out->size > 0 ? std::min(sizeof(FleetPlan), (size_t)out->size) : offsetof(FleetPlan, pts);
        FleetPlan pl; std::memset(&pl, 0, sizeof pl); pl.size = sizeof pl; snprintf(pl.name, sizeof pl.name, "%s", kv.first.c_str()); pl.half_width = 1.5f;
        const double hold = r->second.resvHold; int n = 0; const int most = (int)std::min<size_t>(FLEET_PLAN_PTS, cap > offsetof(FleetPlan, pts) ? (cap - offsetof(FleetPlan, pts)) / sizeof(FleetPlanPt) : 0);
        for (size_t j = 0; j < c.p.size() && n < most; j++) { if (c.s[j] >= 0 && c.s[j] > hold + 0.5) break; pl.pts[n++] = {(float)c.p[j].x, (float)c.p[j].z, c.tIn[j]}; }
        pl.count = n; std::memcpy(out, &pl, cap); return 1;
    }
    return 0;
}

// the way into the loader's load place, and the truck, if any, that stands still because the loader is in its way (Steady Loader
// keeps off the one while it waits, and moves clear for the other: a truck waiting to back in past a loader that waits for it,
// full, was a stand-off nothing ended)
int Board::LoadWay(const char* loader, FleetLoadWay* out) {
    if (!loader || !out) return 0;
    const size_t cap = out->size > 0 ? std::min(sizeof(FleetLoadWay), (size_t)out->size) : 0; if (cap < offsetof(FleetLoadWay, pts)) return 0;
    std::lock_guard<std::mutex> l(mu);
    Job* j = JobOfLoader(loader); const Place* lp = j ? FindPlace(j->load) : nullptr; if (!lp) return 0;
    // every 1.5 m or more; `n` at most (the first n, or the last n: the end of a way in counts most, the start of a truck's next move)
    auto thin = [](const std::vector<V2>& q, size_t n, bool last) { std::vector<V2> o; for (V2 p : q) if (std::isfinite(p.x) && std::isfinite(p.z) && (o.empty() || Dist(o.back(), p) >= 1.5)) o.push_back(p);
        if (o.size() > n) { if (last) o.erase(o.begin(), o.end() - n); else o.resize(n); } return o; };
    std::vector<V2> way; const V2 d = Dir(lp->h);
    if (lp->entry.size() >= 2) way = lp->entry;   // drawn by hand
    else {
        for (auto& kv : runs) {                   // a truck on its way there now: the last 30 m of its way, and its back-in
            const TruckRun& r = kv.second; if (r.st != Run::ToLoad || r.goal != lp->id || r.path.pts.size() < 2) continue;
            const Path& P = r.path; const double L = P.Length(); std::vector<V2> q;
            for (double s = std::max(0.0, L - 30); s < L; s += 1.5) q.push_back(P.At(s)); q.push_back(P.pts.back().p);
            q.insert(q.end(), P.backIn.begin(), P.backIn.end());
            bool near = false; for (V2 p : q) if (Dist(p, lp->p) < 12) near = true;
            if (near) { loadWays[lp->id] = q; break; }
        }
        auto it = loadWays.find(lp->id);   // (the last one planned, while it still ends at the place)
        if (it != loadWays.end()) { bool near = false; for (V2 p : it->second) if (Dist(p, lp->p) < 12) near = true; if (near) way = it->second; else loadWays.erase(it); }
    }
    std::vector<V2> body; for (double k = 0; k <= 9.01; k += 1.5) body.push_back(lp->p - d * k);   // the truck on the mark, nose to tail
    if (way.empty()) for (double k = 8; k >= -18; k -= 2) way.push_back(lp->p + d * k);   // nothing known: a little before and behind it
    way = thin(way, FLEET_WAY_PTS - body.size(), true); way.insert(way.end(), body.begin(), body.end());
    FleetLoadWay w; std::memset(&w, 0, sizeof w); w.size = sizeof w; w.version = FLEET_WAY_VERSION; w.half_width = 1.5f;
    for (V2 p : way) if (w.count < FLEET_WAY_PTS) w.pts[w.count++] = {(float)p.x, (float)p.z, 0.f};
    double most = 0;
    for (auto& kv : runs) {
        // (one that gave up for it, Blocked, waits for it all the same: it tries again only once the loader has moved)
        const TruckRun& r = kv.second; if (r.heldBy != loader || !r.controlling || (now - r.heldAt > 0.5 && !(r.st == Run::Blocked && now - r.heldAt < 120))) continue;
        const double waited = now - r.heldSince; if (waited <= most) continue; most = waited;
        const MachineView* tm = Mach(kv.first); std::vector<V2> q; if (tm) q.push_back(tm->o.p);
        if (r.backingIn) q.insert(q.end(), r.path.backIn.begin(), r.path.backIn.end());
        else if (auto c = claims.find(kv.first); c != claims.end() && c->second.p.size() >= 2) q.insert(q.end(), c->second.p.begin(), c->second.p.end());
        else { for (double s = r.s; s < r.path.Length(); s += 1.5) q.push_back(r.path.At(s)); q.insert(q.end(), r.path.backIn.begin(), r.path.backIn.end()); }
        q = thin(q, FLEET_WAY_PTS, false);
        snprintf(w.waiter, sizeof w.waiter, "%s", kv.first.c_str()); w.waited = (float)waited; w.waiter_count = 0;
        for (V2 p : q) w.waiter_pts[w.waiter_count++] = {(float)p.x, (float)p.z, 0.f};
    }
    std::memcpy(out, &w, cap); return 1;
}

}  // namespace fb
