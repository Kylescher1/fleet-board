// Fleet Board: waiting spots. "Here is where trucks wait their turn for this load or dump place."
//
// One truck at a time stands at a load or dump place (goalLock, holdsGoal: board.cpp). The others wait their turn: on the road
// behind (GoalHold), or, at some load places, at a stand the board finds itself (QueueStand). Neither is always where the user
// wants them: the road's end may be another place's mark (a truck waited for the load place standing on the dump spot, where
// its one-lane road starts). So the user can set up to MAX_WAITS waiting spots on a load or dump place: where a truck's front
// stands and the way it faces, the first one first.
//
//  - A truck on its way to the place that is about to stop for its turn (or for want of room past a one-lane road, the place
//    being taken) goes to the first free spot instead: forwards, by the planner, like any drive (queueFor + queueSlot). It
//    stands there braked, and when the turn is its own it drives from the spot to the place: a new plan, the back-in at a dump
//    and the place's drawn way in included.
//  - One truck to a spot. With every spot taken the next ones wait on the road, as they always did.
//  - The user's spots replace the board's own stand (QueueStand) at that place. A place without spots is as it was.
//  - Never on another place's mark, in a loader's working ground, on a fill site or in a keep-out zone: such a spot is not
//    used, and the place's card says why (WaitSpotBad, looked at each time, since places and zones move).
#include "board.h"
#include "nav.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace fb {

static const double BODY[] = {0.0, 3.5, 7.0, 10.5};   // m behind its front: the truck's length, sampled
static double SegDist(V2 a, V2 b, V2 p) { return Dist(p, a + (b - a) * SegT(a, b, p)); }

void Board::WaitFromJ(Place& x, const Json& q) {
    x.waits.clear(); if (x.kind != PlaceKind::Load && x.kind != PlaceKind::Dump) return;
    const Json& a = q["waits"];
    for (size_t i = 0; i < a.Size() && x.waits.size() < MAX_WAITS; i++) {
        const double px = a[i][(size_t)0].Num(), pz = a[i][(size_t)1].Num(), h = a[i][(size_t)2].Num();
        if (a[i].Size() >= 3 && std::isfinite(px) && std::isfinite(pz) && std::isfinite(h)) x.waits.push_back({{px, pz}, Wrap(h * DEG)});
    }
}
void Board::WaitJ(const Place& p, Json& o) const {
    if (p.waits.empty()) return;
    Json a = Json::Arr();
    for (auto& w : p.waits) { Json q = Json::Arr(); q.Push(std::round(w.p.x * 100) / 100); q.Push(std::round(w.p.z * 100) / 100); q.Push(std::round(Wrap(w.h) / DEG * 10) / 10); a.Push(q); }
    o.Set("waits", a);
}
// place.set's "waits": [[x, z, h deg], ...] (the first is used first), or null for none. "": fine
std::string Board::WaitRead(Place& pl, const Json& c, std::vector<std::string>& warn) {
    if (!c.Has("waits")) return "";
    const Json& a = c["waits"];
    if (a.t != Json::ARR || !a.Size()) { pl.waits.clear(); waitOff.erase(pl.id); return ""; }
    if (pl.kind != PlaceKind::Load && pl.kind != PlaceKind::Dump) return "waiting spots are for load and dump places";
    if (a.Size() > MAX_WAITS) return "a place has " + std::to_string(MAX_WAITS) + " waiting spots at most";
    std::vector<WaitSpot> l; char b[200];
    for (size_t i = 0; i < a.Size(); i++) {
        const double px = a[i][(size_t)0].Num(), pz = a[i][(size_t)1].Num(), h = a[i][(size_t)2].Num();
        if (a[i].Size() < 3 || !std::isfinite(px) || !std::isfinite(pz) || !std::isfinite(h)) return "a waiting spot is [x, z, h]: where the truck's front stands and the way it faces";
        if (Dist({px, pz}, pl.p) > 1000) { snprintf(b, sizeof b, "a waiting spot %.0f m from its place: it must be within 1000 m", Dist({px, pz}, pl.p)); return b; }
        l.push_back({{px, pz}, Wrap(h * DEG)});
    }
    pl.waits = l; waitOff.erase(pl.id);
    for (size_t i = 0; i < pl.waits.size(); i++) { std::string why; if (WaitSpotBad(pl, i, &why)) warn.push_back(WaitName(pl, i) + " is not used: " + why); }
    return "";
}
std::string Board::WaitName(const Place& pl, size_t i) { return pl.waits.size() > 1 ? "waiting spot " + std::to_string(i + 1) : "the waiting spot"; }

// A spot no truck may stand at (why: for the card). The whole truck is looked at, not only where its front is.
bool Board::WaitSpotBad(const Place& pl, size_t i, std::string* why) const {
    if (i >= pl.waits.size()) return true;
    const WaitSpot& w = pl.waits[i]; const V2 f = Dir(w.h);
    auto say = [&](const std::string& s) { if (why) *why = s; return true; };
    for (double a : BODY) {
        const V2 b = w.p - f * a;
        for (auto& q : places) {
            if (q.kind == PlaceKind::Dig) { if (Dist(b, q.p - Dir(q.h) * 5) < 13) return say("it is in the loader's working ground at " + q.name); continue; }
            if (q.kind == PlaceKind::FillSite) { if (q.area.size() >= 3 && PolyDist(q.area, b) < 2) return say("it is on fill site " + q.name); continue; }
            if (SegDist(q.p, q.p - Dir(q.h) * 10.5, b) < 5) return say(q.id == pl.id ? "it is on the mark of " + q.name + " itself" : "it is on the mark of " + q.name + ": a truck must not wait where another one stands");
            for (size_t k = 0; k < q.waits.size(); k++) {
                if (q.id == pl.id && k >= i) break;   // (of two that overlap, the first is used)
                if (q.id > pl.id) continue;                // (and of two places', the older place's)
                if (SegDist(q.waits[k].p, q.waits[k].p - Dir(q.waits[k].h) * 10.5, b) < 4) return say(q.id == pl.id ? "it overlaps waiting spot " + std::to_string(k + 1) : "it overlaps a waiting spot of " + q.name);
            }
        }
        if (const KeepOut* z = KeepOutAt(b, KEEP_MARGIN)) { char t[160]; snprintf(t, sizeof t, "it is in keep-out zone %s (or within %.1f m of it)", z->name.c_str(), KEEP_MARGIN); return say(t); }
    }
    return false;
}
// the first spot of the place it goes to that it could wait at now: fit to stand at, nobody else's, nothing standing on it (-1: none)
// Spots in a row are a line: spot `to` lies ahead of spot `from`, on its line and facing as it does (a truck on `from` drives
// straight on to it; one sent to it from behind has to get past whoever stands on `from`)
static bool RowAhead(const WaitSpot& from, const WaitSpot& to) {
    const V2 d = to.p - from.p, u = Dir(from.h); const double f = d.x * u.x + d.z * u.z, lat = std::fabs(d.x * u.z - d.z * u.x);
    return f >= 5 && f <= 60 && lat < std::max(3.0, 0.5 * f) && std::fabs(Wrap(to.h - from.h)) < 50 * DEG;
}
// The same along a line of more than 60 m, or one that bends: from spot to spot. The user's first spot is the front one, so a spot further
// on in the list never lies ahead of one before it
static bool InRow(const Place& gp, int from, int to) {
    if (from <= to || to < 0 || (size_t)from >= gp.waits.size()) return from != to && from >= 0 && to >= 0 && (size_t)std::max(from, to) < gp.waits.size() && RowAhead(gp.waits[from], gp.waits[to]);
    if (RowAhead(gp.waits[from], gp.waits[to])) return true;
    for (int i = from - 1; i > to; i--) if (RowAhead(gp.waits[from], gp.waits[i]) && InRow(gp, i, to)) return true;
    return false;
}
// spot k has a truck (not `but`) waiting behind it in its row, at a spot or promised one: a truck that comes later does not go in before it
bool Board::WaitBehind(const Place& gp, int k, const std::string& but) const {
    if (k < 0 || (size_t)k >= gp.waits.size()) return false;
    for (auto& kv : runs) { const TruckRun& t = kv.second; if (kv.first == but || !t.controlling || t.queueFor != gp.id || t.goal != gp.id || t.holdsGoal || t.queueSlot <= k || (size_t)t.queueSlot >= gp.waits.size()) continue;
        if (InRow(gp, t.queueSlot, k)) return true; }
    return false;
}
int Board::WaitSlotFree(const TruckRun& r, int from) const {
    const Place* gp = r.goal > 0 ? FindPlace(r.goal) : nullptr;
    if (!gp || gp->waits.empty() || (gp->kind != PlaceKind::Load && gp->kind != PlaceKind::Dump)) return -1;
    if (auto it = waitOff.find(gp->id); it != waitOff.end() && now < it->second.first) return -1;
    for (size_t i = std::max(0, from); i < gp->waits.size(); i++) {
        bool taken = false;
        for (auto& kv : runs) if (kv.first != r.name && kv.second.controlling && kv.second.queueFor == r.goal && kv.second.queueSlot == (int)i) { taken = true; break; }
        if (taken || WaitSpotBad(*gp, i)) continue;
        const V2 a = gp->waits[i].p, b = a - Dir(gp->waits[i].h) * 10.5;
        for (auto& kv : mach) {
            // (standing on it, or only just setting off from it: one called from the spot that rolled a metre and stopped again, for a
            // one-lane road with no room yet, had the next truck sent to the spot it still stood on)
            const MachineView& o = kv.second; if (kv.first == r.name || now - o.seen > 1 || std::fabs(o.o.v) > 2.0) continue;
            if (SegDist(a, b, o.o.p) < 5 || SegDist(a, b, o.o.p - Dir(o.o.h) * 5) < 5) { taken = true; break; }
        }
        if (!taken) return (int)i;
    }
    return -1;
}
// One at a waiting spot, or on its way to one, does not set off for the place until the truck that was there before is out of the
// way: CLEAR_M from the place, and its way on no longer near the line from the spot to the place, or the spot itself. The turn alone
// did not say so: it is given up at 30 m, and at once when the one leaving is held up by another. Live 24 Dec, Load 1, spots 35 m
// off: called up with the one before 22, 30 and 35 m from the mark, and once 7 m, that one held up by a third; the three then stood
// nose to nose for over a minute.
// Not waited for: one the board does not drive any more; one held up by this very truck; one that has stood over 15 s more than 30 m
// off (it waits for a road); and not by a truck that has a one-lane road, which the one leaving may need.
static const double CLEAR_M = 40;
bool Board::PlaceCleared(const TruckRun& r, const Place& gp, std::string* by) {
    if (!r.queueFor || r.queueFor != r.goal || r.queueSlot < 0 || !r.held.empty()) return true;
    const MachineView* m = Mach(r.name); if (!m) return true;
    for (auto& kv : runs) {
        TruckRun& t = kv.second; if (kv.first == r.name || t.clearing != gp.id || t.goal == gp.id || !t.controlling) continue;
        const MachineView* o = Mach(kv.first); if (!o) continue;
        if (t.clearT < 0 || Dist(t.clearP, o->o.p) > 0.5) { t.clearT = now; t.clearP = o->o.p; }   // (where it last moved, and when)
        const double still = now - t.clearT;
        const bool forMe = t.blockedBy == r.name || t.heldBy == r.name || t.clearOf == r.name || (t.resvFor == r.name && t.yielding);
        if (forMe && still > 5) continue;
        const double d = Dist(o->o.p, gp.p); bool clear = d > CLEAR_M;
        if (d > 30 && still > 15) continue;
        const V2 a = m->o.p, tail = o->o.p - Dir(o->o.h) * 8;
        auto near = [&](V2 p) { return SegDist(a, gp.p, p) < 8 || SegDist(a, a - Dir(m->o.h) * 10.5, p) < 6; };
        if (clear && (near(o->o.p) || near(tail))) clear = false;
        if (clear) for (double s = t.s; s < std::min(t.path.pts.empty() ? 0.0 : t.path.Length(), t.s + 60); s += 3) if (near(t.path.At(s))) { clear = false; break; }
        if (!clear) { if (by) *by = kv.first; return false; }
    }
    return true;
}
int Board::WaitSlots(int goal) const { const Place* gp = goal > 0 ? FindPlace(goal) : nullptr; return gp && (gp->kind == PlaceKind::Load || gp->kind == PlaceKind::Dump) ? (int)gp->waits.size() : 0; }
// it stands a little short of where it waits, having tried: as good as there (until it has another way)
bool Board::StandsShort(const TruckRun& t) const { return t.queueShortL >= 0 && t.queueFor && t.queueFor == t.goal && !t.ask && !t.planning && !t.path.pts.empty() && std::fabs(t.path.Length() - t.queueShortL) < 1e-6 && t.path.Length() - t.s < 8; }
bool Board::AtWaitSpot(const TruckRun& t) const { return t.queueSlot >= 0 && t.queueFor && t.queueFor == t.goal && !t.ask && !t.planning && !t.path.pts.empty() && (t.path.Length() - t.s < 2 || StandsShort(t)); }

// How far a truck going to gp counts as being from it, for whose turn is next there: the least first. One that stands at a waiting
// spot is before all that are on their way, and of those at spots the one that has stood longest
double Board::TurnToGo(const TruckRun& t, const Place& gp) const {
    // in a row of spots the one in front goes first: one that stands behind another in its row is never before it, however long it
    // has stood (it would have to drive round the one ahead)
    double v = TurnToGo1(t, gp);
    if (t.queueSlot >= 0 && t.queueFor == t.goal && t.goal == gp.id && (size_t)t.queueSlot < gp.waits.size() && !t.holdsGoal)
        for (auto& kv : runs) { const TruckRun& u = kv.second; if (kv.first == t.name || !u.controlling || u.goal != t.goal || u.st != t.st || u.queueFor != t.goal || u.queueSlot < 0 || u.queueSlot >= t.queueSlot || u.holdsGoal || !(AtWaitSpot(u) || u.movesUp)) continue;
            if (InRow(gp, t.queueSlot, u.queueSlot)) v = std::max(v, TurnToGo1(u, gp) + 15.0 * (t.queueSlot - u.queueSlot)); }   // (15: the turn goes to one that is 12 nearer than the rest)
    return v;
}
double Board::TurnToGo1(const TruckRun& t, const Place& gp) const {
    if (t.turnStandT >= 0 && now - t.turnStandT > TURN_AGE) return -4000.0 - (now - t.turnStandT);   // stood and waited, at a spot or by the place: the longest first, before all others
    if (AtWaitSpot(t)) return t.spotAt >= 0 ? -100.0 - std::min(3000.0, now - t.spotAt) : -100.0 + 13 * t.queueSlot;
    if (t.movesUp && t.spotAt >= 0 && t.queueSlot >= 0 && t.queueFor == t.goal) return -100.0 - std::min(3000.0, now - t.spotAt);   // moving up the line: its place in it is kept
    if (t.queueSlot >= 0 && t.queueFor == t.goal) return t.queueToGo;
    if (t.standFor && t.standFor == t.goal && t.holdsGoal) return 0.0;
    if (t.ask || t.planning || t.path.pts.empty()) return t.goalLeftFor == t.goal && t.goalLeft >= 0 && now - t.goalLeftAt < 30 ? t.goalLeft : 1e9;
    return t.path.Length() - t.s + (t.queueFor && t.queueFor == t.goal ? Dist(t.path.pts.back().p, gp.p) : 0.0);
}
// for the state: whose turn it is at a load or dump place and who comes next, in the order the board gives the turn
void Board::TurnState(const Place& p, Json& o) const {
    if (p.kind != PlaceKind::Load && p.kind != PlaceKind::Dump) return;
    struct E { double k; const TruckRun* t; const char* at; }; std::vector<E> l;
    auto lk = goalLock.find(p.id);
    for (auto& kv : runs) {
        const TruckRun& t = kv.second; if (!t.controlling) continue;
        const bool here = (t.st == Run::Loading || t.st == Run::Tipping || t.st == Run::Lowering) && (t.goal == p.id || t.leaving == p.id);
        if (here) { l.push_back({-1e9, &t, "here"}); continue; }
        if (t.goal != p.id || !(t.st == Run::ToLoad || t.st == Run::ToDump)) continue;
        const bool turn = t.holdsGoal && lk != goalLock.end() && lk->second == kv.first;
        l.push_back({turn ? -1e8 : TurnToGo(t, p), &t, turn ? "turn" : AtWaitSpot(t) ? "spot" : t.queueSlot >= 0 && t.queueFor == t.goal ? "tospot" : "way"});
    }
    if (l.empty()) return;
    std::stable_sort(l.begin(), l.end(), [](const E& a, const E& b) { return a.k < b.k; });
    Json a = Json::Arr();
    for (auto& e : l) {
        Json q = Json::Obj(); q.Set("m", e.t->name); q.Set("at", e.at);
        if (e.t->queueSlot >= 0 && e.t->queueFor == e.t->goal) q.Set("slot", e.t->queueSlot);
        if (StandsShort(*e.t)) q.Set("short", true);
        const double since = e.t->spotAt >= 0 ? e.t->spotAt : e.t->turnStandT >= 0 ? e.t->turnStandT : e.t->turnWaitT;   // at a spot; standing by the place; in the queue for a spot   // (a time on the site's clock: it does not change while they wait, so the state stays the same)
        if (since >= 0 && e.at[0] != 'h' && e.at[0] != 't') q.Set("since", std::floor(since));
        a.Push(q);
    }
    o.Set("queue", a);
}

// Each tick of a truck on its way to a load or dump place, where it would stop at sStop along its way. True: a new way is asked
// for (it stands still for it).
bool Board::WaitStep(TruckRun& r, const MachineView& m, double sStop) {
    if (r.st != Run::ToLoad && r.st != Run::ToDump) return false;
    if (r.backing || r.backingIn || r.ask || r.planning || r.path.pts.empty()) { r.turnWaitT = -1; return false; }
    const Place* gp = r.goal > 0 ? FindPlace(r.goal) : nullptr; if (!gp) return false;
    const double L = r.path.Length();
    if (r.queueFor == r.goal && r.queueSlot >= 0) {   // on its way to its spot, or at it
        const bool there = (size_t)r.queueSlot < gp->waits.size() && Dist(gp->waits[r.queueSlot].p, r.queueP) < 0.3 && std::fabs(Wrap(gp->waits[r.queueSlot].h - r.queueH)) < 0.02;
        std::string why;
        if (!there || WaitSpotBad(*gp, r.queueSlot, &why)) {   // moved, taken away, or no place to stand any more
            Log(0, "%s: its waiting spot at %s %s: on to the place", r.name.c_str(), gp->name.c_str(), there ? ("cannot be used (" + why + ")").c_str() : "was moved or taken away");
            r.queueFor = 0; r.queueSlot = -1; r.ask = true; r.legWhy = "its waiting spot has gone, on to"; return true;
        }
        if (r.holdsGoal && L - r.s > 40) {   // its turn came while it was still a good way off: straight to the place
            Log(0, "%s: its turn at %s before it got to its waiting spot: straight there", r.name.c_str(), gp->name.c_str());
            r.queueFor = 0; r.queueSlot = -1; r.waitAgainAt = now + 10; r.ask = true; r.legWhy = "its turn now, straight to"; return true;
        }
        // Another truck stands at its own spot of this place, in the way to this one's: they change spots. That one goes on to the free one
        // and keeps its place in the line, this one takes the spot it stands before. Live 25 Dec, Load 1: spot 2 lay past spot 3, but not in
        // a row with it (0.1 m too far to the side), so the one at spot 3 was not moved up and the next to come was sent to spot 2. It stood
        // behind spot 3 with its tail in the way out, the loaded one gave way to it, and the one at spot 3 waited for that one: a ring
        // Looked for while it is still a good way off (its way goes through where that one stands), so it comes on to its new spot as to any;
        // and once it stands behind that one, if it can drive on to the spot nose first from there
        if (!r.holdsGoal && !AtWaitSpot(r) && !r.movesUp && now >= r.noSwapTill) for (auto& kv : runs) {
            TruckRun& t = kv.second; const MachineView* tm = kv.first == r.name ? nullptr : Mach(kv.first);
            if (!tm || !t.controlling || t.goal != r.goal || t.st != r.st || t.queueFor != r.goal || t.queueSlot < 0 || (size_t)t.queueSlot >= gp->waits.size() || t.queueSlot == r.queueSlot || t.holdsGoal || t.ask || t.planning
                || !AtWaitSpot(t) || now < t.noSwapTill || std::fabs(tm->o.v) > 0.3 || InRow(*gp, r.queueSlot, t.queueSlot)) continue;   // (never the one in front in a row to a spot behind)
            const WaitSpot& his = gp->waits[t.queueSlot]; const V2 u = Dir(his.h), tail = his.p - u * 10.5; bool change = false;
            if (r.blockedBy == t.name && now - r.blockedSince > 3 && std::fabs(m.o.v) < 0.3) {
                const V2 d = his.p - m.o.p; const double f = Dot(d, u);
                change = f > 6 && std::fabs(d.x * u.z - d.z * u.x) < 0.75 * f && std::fabs(Wrap(m.o.h - his.h)) < 50 * DEG;
            } else if (L - r.s > 30 && Dist(m.o.p, his.p) > 40 && SegDist(his.p, tail, gp->waits[r.queueSlot].p) > 5)
                for (double x = r.s + 25; x < L - 3 && !change; x += 2) change = SegDist(his.p, tail, r.path.At(x)) < 3.6;   // (two half widths and some)
            if (!change) continue;
            const int a = r.queueSlot, b = t.queueSlot;
            Log(0, "%s stands at %s of %s, in %s's way to %s: they change waiting spots", t.name.c_str(), WaitName(*gp, b).c_str(), gp->name.c_str(), r.name.c_str(), WaitName(*gp, a).c_str());
            t.queueSlot = a; t.queueP = gp->waits[a].p; t.queueH = gp->waits[a].h; t.movesUp = true; t.movesUpTries = 0; t.noSwapTill = now + 60; t.ask = true; t.legWhy = "makes way, on to its other waiting spot for its turn at";
            r.queueSlot = b; r.queueP = his.p; r.queueH = his.h; r.spotAt = -1; r.noSwapTill = now + 60; r.legWhy = "to its waiting spot, for its turn at";
            if (WayAhead(r, L)) return false;   // (its new way from a point ahead, while it drives on)
            r.ask = true; return true;
        }
        // The line moves up: the spot ahead in its row has come free (the one on it went to the place), and this one stands at its
        // own. It drives on to it and keeps its place in the line; the one behind it follows. Live 23 Dec, Load 1, three spots in a
        // row: those at spots 2 and 3 stayed where they were and the next truck to come was sent to spot 1, past both of them:
        // "could only back onto waiting spot 1 from where it is" six times in ten minutes, each followed by a way on to the place
        if (!r.holdsGoal && AtWaitSpot(r) && r.spotAt >= 0 && now - r.spotAt > 2 && now >= r.noSwapTill && std::fabs(m.o.v) < 0.3) {
            const int k = WaitSlotFree(r);
            if (k >= 0 && k < r.queueSlot && InRow(*gp, r.queueSlot, k)) {
                bool between = false; for (auto& kv : runs) { const TruckRun& t = kv.second; if (kv.first != r.name && t.controlling && t.queueFor == r.goal && t.queueSlot > k && t.queueSlot < r.queueSlot) between = true; }
                // (the one that stood there well gone: asked while it was still pulling off, the way on to it went round its tail and backed in)
                // (not one that stands at a spot of its own: with spots 11 m apart the tail of the one ahead is that near, and nobody moved up behind it)
                for (auto& kv : mach) { const MachineView& o = kv.second; if (kv.first == r.name || now - o.seen > 1) continue;
                    if (auto ot = runs.find(kv.first); ot != runs.end() && ot->second.controlling && ot->second.queueFor == r.goal && ot->second.queueSlot >= 0 && ot->second.queueSlot != k && AtWaitSpot(ot->second)) continue;
                    if (SegDist(gp->waits[k].p, gp->waits[k].p - Dir(gp->waits[k].h) * 10.5, o.o.p - Dir(o.o.h) * 4) < 9) between = true; }
                if (!between) {
                    r.movesUpTries = 0;
                    Log(0, "%s: moves up from %s to %s of %s", r.name.c_str(), WaitName(*gp, r.queueSlot).c_str(), WaitName(*gp, k).c_str(), gp->name.c_str());
                    r.queueSlot = k; r.queueP = gp->waits[k].p; r.queueH = gp->waits[k].h; r.movesUp = true; r.noSwapTill = now + 10; r.ask = true; r.legWhy = "moves up the line, to its waiting spot for its turn at"; return true;
                }
            }
        }
        if (r.movesUp && AtWaitSpot(r)) r.movesUp = false;
        return false;
    }
    if (gp->waits.empty()) { r.turnWaitT = -1; return false; }
    // (how near it has been to a spot on this leg: one it has passed by more than 20 m it does not turn back for)
    double dNow = 1e18; for (auto& w : gp->waits) dNow = std::min(dNow, Dist(m.o.p, w.p));
    r.spotNear = std::min(r.spotNear, dNow);
    if (r.holdsGoal || r.queueFor || dNow > r.spotNear + 20) { r.turnWaitT = -1; return false; }
    // When: it is about to stop for its turn, or before a one-lane road with no room past it (the place being taken); or it is by
    // the spot now with the turn not its own, standing, or as near as its way takes it (a spot at the start of a long way to the
    // place: that is where the user wants it to wait, not at the last place it could)
    const bool turn = r.waitingFor.rfind("waiting its turn", 0) == 0, room = r.noRoom && r.yielding;
    bool by = false;
    if (dNow < 150 && !(sStop - r.s <= 25 && (turn || room))) {
        auto lk = goalLock.find(r.goal); const bool taken = lk != goalLock.end() && lk->second != r.name;
        if (taken) {
            by = std::fabs(m.o.v) < 0.3;
            if (!by) { double ahead = 1e18; for (double x = r.s + 4; x <= std::min(L, r.s + 400); x += 4) { const V2 q = r.path.At(x); for (auto& w : gp->waits) ahead = std::min(ahead, Dist(q, w.p)); } by = ahead > dNow - 3; }
        }
    }
    if (!by && (sStop - r.s > 25 || (!turn && !room))) { r.turnWaitT = -1; return false; }
    // (since when it first waited on this leg: for the tick or two between one truck's turn and the next the place is nobody's and
    // it does not wait; counted afresh from there, one that stood in line by the spots lost its place to every truck that came later)
    if (r.turnWaitT < 0) { if (r.turnFirstT < 0) r.turnFirstT = now; r.turnWaitT = r.turnFirstT; }
    // the one that has waited longest goes to a spot that comes free: one waited on the road for 12 minutes while each spot that
    // came free went to a truck that had only just come
    for (auto& kv : runs) { const TruckRun& t = kv.second; if (kv.first != r.name && t.controlling && t.goal == r.goal && t.st == r.st && !t.holdsGoal && !t.queueFor && !t.ask && !t.planning && t.turnWaitT >= 0 && t.turnWaitT < r.turnWaitT - 0.5) return false; }
    if (now < r.waitAgainAt) return false;   // (it has only just left its way to a spot, the turn its own: not straight back if that is lost again)
    int k = WaitSlotFree(r);
    while (k >= 0 && WaitBehind(*gp, k, r.name)) k = WaitSlotFree(r, k + 1);   // not in before one that waits behind that spot in its row: the line moves up, and this one gets the spot at its end
    // A lower spot promised to a truck that is still much further from it than this one: this one takes it, and that one the spot
    // this one would have had. Trucks fill the spots in the order they get there, not the order they were told. Live 23 Dec, Load
    // 1: spot 2 was promised to a truck 573 m off; one that came by 112 s later, 136 m off, was sent to spot 3, on the way in to
    // spot 2, and the first had to find a way round it
    // (only one that is plainly further, as the crow flies and by its way; and one that has just given a spot up takes none back for
    // a minute: two trucks about as near took the one spot from each other every tick)
    if (now >= r.noSwapTill) for (int i = 0; i < (k < 0 ? (int)gp->waits.size() : k); i++) {
        TruckRun* t = nullptr; for (auto& kv : runs) if (kv.first != r.name && kv.second.controlling && kv.second.queueFor == r.goal && kv.second.queueSlot == i) t = &kv.second;
        if (!t || AtWaitSpot(*t) || t->movesUp || t->holdsGoal || t->st != r.st || WaitSpotBad(*gp, i) || WaitBehind(*gp, i, t->name)) continue;
        const MachineView* tm = Mach(t->name); if (!tm) continue;
        const double hisAir = Dist(tm->o.p, gp->waits[i].p), mineAir = Dist(m.o.p, gp->waits[i].p);
        const double his = t->ask || t->planning || t->path.pts.empty() ? hisAir * 1.3 : std::max(hisAir, t->path.Length() - t->s), mine = mineAir * 1.3;
        if (his < 40 || his < mine + 30 || hisAir < mineAir + 25) continue;
        t->noSwapTill = now + 60;
        Log(0, "%s: gets to %s of %s before %s does (%.0f m against %.0f m): takes it, %s", r.name.c_str(), WaitName(*gp, i).c_str(), gp->name.c_str(), t->name.c_str(), mine, his, k >= 0 ? ("and that one goes on to " + WaitName(*gp, k)).c_str() : "and that one waits for the next spot");
        if (k >= 0) { t->queueSlot = k; t->queueP = gp->waits[k].p; t->queueH = gp->waits[k].h; t->spotAt = -1; }
        else { t->queueFor = 0; t->queueSlot = -1; t->spotAt = -1; }
        // (its new way from a point ahead while it drives on, where that can be done: it does not stop for this)
        t->legWhy = k >= 0 ? "to its waiting spot, for its turn at" : "its waiting spot went to a nearer truck, on to";
        if (!WayAhead(*t, t->path.Length())) { t->ask = true; }
        k = i; break;
    }
    if (k < 0) return false;
    const WaitSpot& w = gp->waits[k];
    if (SegDist(w.p, w.p - Dir(w.h) * 10.5, m.o.p) < 1.5 && std::fabs(Wrap(m.o.h - w.h)) < 0.5 && std::fabs(m.o.v) < 0.3) return false;   // (it stands on it as it is)
    r.queueToGo = L - r.s;   // (how far it still was from the place: what it counts as, for whose turn is next, till it stands at the spot)
    r.queueFor = r.goal; r.queueSlot = k; r.queueP = w.p; r.queueH = w.h; r.ask = true; r.legWhy = "to its waiting spot, for its turn at";
    Log(0, "%s: %s is taken: to %s to wait its turn (%.0f, %.0f h %.0f)", r.name.c_str(), gp->name.c_str(), WaitName(*gp, k).c_str(), w.p.x, w.p.z, w.h / DEG);
    return true;
}
// no way to its spot: not again for two minutes, and the card says so
void Board::WaitFailed(TruckRun& r, const std::string& why) {
    const Place* gp = FindPlace(r.queueFor);
    Log(1, "%s: cannot get to %s of %s to wait its turn (%s): waits on the way in", r.name.c_str(), gp ? WaitName(*gp, r.queueSlot).c_str() : "the waiting spot", gp ? gp->name.c_str() : "its place", why.c_str());
    waitOff[r.queueFor] = {now + 120, r.name + " could not get to " + (gp ? WaitName(*gp, r.queueSlot) : std::string("the waiting spot")) + ": " + why};
}
// for the state: what is wrong with its spots, and who waits at each
void Board::WaitState(const Place& p, Json& o) const {
    if (p.waits.empty()) return;
    Json w = Json::Arr(), who = Json::Arr(), bad = Json::Arr();
    for (size_t i = 0; i < p.waits.size(); i++) {
        std::string why; const bool no = WaitSpotBad(p, i, &why); bad.Push(no); if (no) { std::string n = WaitName(p, i); n[0] = (char)std::toupper((unsigned char)n[0]); w.Push(n + " is not used: " + why + ". Move it"); }
        std::string name; for (auto& kv : runs) if (kv.second.controlling && kv.second.queueFor == p.id && kv.second.queueSlot == (int)i) name = kv.first;
        who.Push(name);
    }
    if (auto it = waitOff.find(p.id); it != waitOff.end() && now < it->second.first) { char b[80]; snprintf(b, sizeof b, " (tried again in %.0f s; trucks wait on the road meanwhile)", std::max(1.0, it->second.first - now)); w.Push(it->second.second + b); }
    if (w.Size()) o.Set("waitWarn", w);
    o.Set("waitWho", who); o.Set("waitBad", bad);
}

}
