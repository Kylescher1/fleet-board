// Fleet Board: a truck that leans too far to be loaded. Steady Loader loads a truck only when it stands about level (its ready.h:
// the sine of its lean under 0.17 sideways, of its nose under 0.2), and says so in its report when it will not take the one the
// board calls ready ("hauler_2 leans 10 deg sideways, too much to load (9 at most)"). Before this the truck stood there for good,
// the loader full beside it (live, 16 Dec: five minutes at Load 1 on the valley site). Now:
//  - the truck moves on to flatter ground a few metres on (the flattest the map shows within the loader's reach, ahead of it, that
//    it can drive to in one go and nobody stands on), and stands again; twice at most per visit;
//  - the stand that worked is kept for the place, so the next trucks plan to it straight away and are not refused at all. (Not a
//    stand picked off the map before any truck came: in the simulator the planner then often backed in to it, the loader in its way;
//    where one truck went, forwards, the next ones go too)
//  - none flat enough: it stays (as before), the log and the job card say to move the load place to flatter ground.
#include "nav.h"
#include <algorithm>
#include <cstring>

namespace fb {

static constexpr double ROLL_MAX = 0.17, PITCH_MAX = 0.20;   // Steady Loader's (ready.h), for a truck not yet begun

// the rear frame of a hauler (hinge 1.9 m behind its front, the body over 5 m behind that): the part Steady Loader reads its lean off
void StandLean(const CostGrid& g, V2 p, double h, double& roll, double& pitch) {
    roll = pitch = 0; const V2 f = Dir(h), l = Left(h); double sx = 0, sz = 0; int n = 0;
    for (double s = -7; s <= -2 + 1e-9; s += 1) for (double w : {-1.5, -0.5, 0.5, 1.5}) {
        V2 q = p + f * s + l * w; if (!g.In(q, 1)) continue; int i = g.At(q); sx += g.gx[i]; sz += g.gz[i]; n++; }
    if (!n) return; sx /= n; sz /= n;
    const double along = sx * f.x + sz * f.z, cross = sx * l.x + sz * l.z, k = 1 / std::sqrt(1 + along * along + cross * cross);
    roll = cross * k; pitch = along * k;
}
double LeanRatio(const CostGrid& g, V2 p, double h) { double r, q; StandLean(g, p, h, r, q); return std::max(std::fabs(r) / ROLL_MAX, std::fabs(q) / PITCH_MAX); }

Board::LevelStand& Board::LevelOf(const Place& p) {
    LevelStand& L = levelAt[p.id];
    if (Dist(L.at, p.p) > 0.05 || std::fabs(Wrap(L.atH - p.h)) > 0.001) { L = LevelStand(); L.at = p.p; L.atH = p.h; }   // (the place was moved: all of it afresh)
    return L;
}

// Where trucks should stand at load place lp, when not on its mark: the stand a truck had to move on to (and was loaded at, or
// at least not refused at yet). Not where the way in is drawn by hand: that is the user's
bool Board::StandFor(const Place& lp, V2& p, double& h) {
    if (!ground || lp.kind != PlaceKind::Load || !lp.entry.empty()) return false;
    const LevelStand& L = LevelOf(lp); if (!L.has) return false;
    p = L.p; h = L.h; return true;
}

// its job's loader says it will not load this truck for its lean (Steady Loader's ready.h WhyNotTaken, word for word)
bool Board::LoadRefused(const Job& j, const TruckRun& r, double& deg, double& lim, bool& nose) const {
    auto it = loaders.find(j.loader); if (it == loaders.end() || it->second.repT < 0 || now - it->second.repT > 3) return false;
    const char* pr = it->second.rep.problem; const size_t n = r.name.size();
    if (strncmp(pr, r.name.c_str(), n) || pr[n] != ' ') return false;
    deg = lim = 0;
    if (sscanf(pr + n + 1, "leans %lf deg sideways, too much to load (%lf at most)", &deg, &lim) == 2) { nose = false; return true; }
    if (sscanf(pr + n + 1, "stands %lf deg nose up or down, too steep to load (%lf at most)", &deg, &lim) == 2) { nose = true; return true; }
    return false;
}

// Loading, nothing in it yet: refused for its lean for 4 s (and not just after it came: the loader's word may be of where it stood
// before), it moves on; twice at most, then it stays and says why
bool Board::LevelStep(TruckRun& r, const MachineView& m, Job& j) {
    if (j.loader.empty()) return false;
    Place* lp = FindPlace(r.goal); if (!lp || lp->kind != PlaceKind::Load) return false;
    if (r.bucketsIn > 0) {   // loaded where it stands: that stand is good
        r.leanSince = -1; j.loadMoves = 0;
        if (auto L = levelAt.find(lp->id); L != levelAt.end()) { L->second.gaveUp = false; if (L->second.leanDeg > 0) { L->second.leanDeg = 0; levelVer++; } }
        return false;
    }
    double deg = 0, lim = 0; bool nose = false;
    if (now - r.t0 < 3 || !LoadRefused(j, r, deg, lim, nose)) { r.leanSince = -1; return false; }
    if (r.leanSince < 0) r.leanSince = now;
    if (now - r.leanSince < 4 || r.relevels > 2) return false;
    { LevelStand& L = LevelOf(*lp); if (deg > L.leanDeg + 0.5 || nose != L.leanNose) { L.leanDeg = deg; L.leanNose = nose; levelVer++; } }   // (for the place's ground check)
    if (r.relevels < 2 && ground && Relevel(r, m, j, deg, lim, nose)) return true;
    // nowhere flatter a few metres on: the load place itself moves to level ground the loader can serve (MoveLoadLevel), and the
    // job runs on. The map is scaled by how much more the truck leans than the map says where it stands, as in Relevel
    if (ground) {
        const double r0 = LeanRatio(*ground, m.o.p, m.o.h), rm = std::sin(std::fabs(deg) * DEG) / (nose ? PITCH_MAX : ROLL_MAX), k = Cl(rm / std::max(r0, 0.1), 1.0, 2.5);
        j.loadFailed.push_back(m.o.p); while (j.loadFailed.size() > 32) j.loadFailed.erase(j.loadFailed.begin());   // (kept short here too: MoveLoadLevel may say no before it does)
        char b[120]; snprintf(b, sizeof b, "truck leaned %.0f\xc2\xb0%s", deg, nose ? " nose up or down" : "");
        if (MoveLoadLevel(j, *lp, k, b)) return true;
    }
    const char* why = !ground ? "the ground is not known to find a flatter stand" : "there is no level ground within 40 m that the loader can serve it at";
    LevelStand& L = LevelOf(*lp); L.gaveUp = true; r.relevels = 3;
    Log(2, "%s: leans %.0f deg %s at %s, more than %s loads (%.0f at most), and %s: %s stands on a slope, move the load place to flatter ground", r.name.c_str(), deg, nose ? "nose up or down" : "sideways",
        lp->name.c_str(), j.loader.c_str(), lim, why, lp->name.c_str());
    return false;
}

// how far a truck standing at p, facing h, leans as a share of what Steady Loader takes: the worse of its rear frame (what it reads)
// and its front frame
static double FrameLean(const CostGrid& g, V2 p, double h) { return std::max(LeanRatio(g, p, h), LeanRatio(g, p + Dir(h) * 4, h)); }
static double SegDist(V2 p, V2 a, V2 b) { V2 d = b - a; double l2 = Dot(d, d), t = l2 > 0 ? Cl(Dot(p - a, d) / l2, 0.0, 1.0) : 0; return Dist(p, a + d * t); }

// A level stand for a job's load place, within 40 m of it: the truck's whole stand (both frames, the map's lean scaled by k) under
// half of what the loader takes (about 5 deg), the place's own ground check good (firm, dry, room to drive in and out), behind the
// dig face and clear of the dig line, drivable from where the place was and for the loader from its dig, no further from the dig
// than it was (and 30 m at the most), clear of the other places and of machines standing still, not where trucks could not be
// loaded before. Closest to the dig first (the loader's cycle: 12 to 15 m from it wherever there is such a stand), then to where the place was
bool Board::FindLevelLoad(const Job& j, const Place& lp, double k, V2& at, double& h, double& lean) const {
    if (!ground) return false;
    const double avoid = k >= 2.4 ? 10 : 4;   // the map does not show what the truck leaned (ruts, spill): well away from where that was, not a step on
    const CostGrid& g = *ground; const Place* dig = FindPlace(j.dig); if (!dig) return false;
    const V2 u = Dir(dig->h), work = dig->p - u * 6, a = dig->p - u * 6, e = dig->p + u * 8;
    const double maxDig = std::max(30.0, Dist(lp.p - Dir(lp.h) * 4.8, dig->p) + 5);
    std::vector<double> hs; for (double t : {0.0, -15.0, 15.0, -30.0, 30.0}) hs.push_back(Wrap(lp.h + t * DEG));
    for (int sd : {1, -1}) for (double t : {0.0, -15.0, 15.0}) hs.push_back(Wrap(dig->h + sd * PI / 2 + t * DEG));
    double best = 1e18; bool any = false;
    for (double x = -40; x <= 40 + 1e-6; x += 2) for (double z = -40; z <= 40 + 1e-6; z += 2) {
        const V2 q = lp.p + V2{x, z}; const double dq = Dist(q, lp.p); if (dq > 40 || dq < 3 || !g.In(q, 14)) continue;
        bool tried = false; for (V2 f : j.loadFailed) tried = tried || Dist(f, q) < avoid; if (tried) continue;
        bool nearOther = false; for (auto& o : places) if (o.id != lp.id && o.id != dig->id && Dist(o.p, q) < 12) nearOther = true; if (nearOther) continue;
        for (double hq : hs) {
            const V2 bed = q - Dir(hq) * 4.8, tail = q - Dir(hq) * 9;
            if (Dot(q - dig->p, u) > -3 || Dot(tail - dig->p, u) > -3) continue;                       // behind the face, not on the bank
            if (SegDist(q, a, e) < 6 || SegDist(bed, a, e) < 6 || SegDist(tail, a, e) < 5) continue;   // and off the loader's dig line
            const double dd = Dist(bed, dig->p); if (dd < 8 || dd > maxDig) continue;
            const double pred = k * FrameLean(g, q, hq); if (pred > 0.5) continue;
            // (the loader's cycle: every 10 m more to the truck is some 9 s a bucket, half a minute a truck. Up to 15 m from the dig it
            // costs little, past that more than any lean it may still stand at or any step from where the place was)
            const double cost0 = 6 * pred + 0.5 * std::max(0.0, dd - 12) + 1.5 * std::max(0.0, dd - 15) + 0.15 * dq + 0.01 * std::fabs(Wrap(hq - lp.h)) / DEG;
            if (cost0 >= best) continue;
            Spot s = CheckSpot(g, PlaceKind::Load, q, hq); if (s.level) continue;
            const double cost = cost0 + 0.5 * s.score; if (cost >= best) continue;
            if (!g.Line(lp.p, q, false) || !g.Line(work, bed, false)) continue;                       // the trucks and the loader get there
            bool clear = true;
            for (auto& kv : mach) {   // nobody standing there (its own trucks and loader come and go)
                const MachineView& o = kv.second; if (now - o.seen > 1 || std::fabs(o.o.v) > 0.3 || kv.first == j.loader || std::find(j.trucks.begin(), j.trucks.end(), kv.first) != j.trucks.end()) continue;
                if (Dist(o.o.p, q) < 6 || Dist(o.o.p, bed) < 6 || Dist(o.o.p, tail) < 6) clear = false;
            }
            if (!clear) continue;
            best = cost; any = true; at = q; h = hq; lean = pred;
        }
    }
    return any;
}

// moves job j's load place lp to the level stand FindLevelLoad finds (six times at most before a truck is loaded again, never back
// to a spot that failed), says so, and sends its trucks that are on their way there, or stand there not yet loaded, to it
bool Board::MoveLoadLevel(Job& j, Place& lp, double k, const std::string& why) {
    if (!ground || lp.kind != PlaceKind::Load || j.loader.empty() || IsDigger(j.loader) || j.loadMoves >= 6) return false;
    // never from under a truck that is being loaded there (buckets in it, or one going in now): it would stand at the old spot with
    // half a load while the loader took the rest to the new one (another truck's route failing, PumpNav, asked for the move)
    for (auto& t : j.trucks) if (auto it = runs.find(t); it != runs.end() && it->second.goal == lp.id && it->second.st == Run::Loading && (it->second.bucketsIn > 0 || it->second.loaded || Pouring(j.loader, t))) return false;
    j.loadFailed.push_back(lp.p); { V2 sp; double sh; if (StandFor(lp, sp, sh)) j.loadFailed.push_back(sp); }
    while (j.loadFailed.size() > 32) j.loadFailed.erase(j.loadFailed.begin());
    V2 at; double h = lp.h, lean = 0; if (!FindLevelLoad(j, lp, k, at, h, lean)) return false;
    const double d = Dist(at, lp.p); const V2 o = lp.p; const double oh = lp.h; lp.p = at; lp.h = h; PlacePathsMoved(lp, o, oh);
    j.loadMoves++; j.loadMovedAt = now; levelVer++; dirty = true;
    char b[240]; snprintf(b, sizeof b, "moved %.0f m to level ground (%s)", d, why.c_str()); j.loadMoved = b;
    Log(1, "%s: moves %s %.0f m to level ground (%s)", j.name.c_str(), lp.name.c_str(), d, why.c_str());
    for (auto& t : j.trucks) {
        auto it = runs.find(t); if (it == runs.end()) continue; TruckRun& r = it->second; const MachineView* m = Mach(t);
        if (r.goal != lp.id || !m || r.loaded || r.bucketsIn > 0 || (r.st != Run::ToLoad && r.st != Run::Loading)) continue;
        r.relevels = 0; r.levelTried.clear(); r.leanSince = -1; StartLeg(r, *m, Run::ToLoad, lp.id, "the load place moved: to");
    }
    loaders[j.loader].orderVersion++;
    return true;
}

// the ground under a load place's stand changes (the pit floor as the loader works beside it: ruts, spill), so that a truck would
// now lean more than the loader takes there by the map: moved to level ground before the next truck comes, not after it is refused.
// Only a change: a place set on a slope says so in its ground check, and the first truck there finds out (LevelStep)
void Board::LoadLevelTick() {
    if (!ground) return;
    for (auto& j : jobs) {
        if (!j.active || j.paused || j.loader.empty() || IsDigger(j.loader)) continue;
        if (now - j.loadCheckAt < 2 && now >= j.loadCheckAt) continue;
        j.loadCheckAt = now;
        Place* lp = FindPlace(j.load); if (!lp || lp->kind != PlaceKind::Load) continue;
        V2 sp = lp->p; double sh = lp->h; StandFor(*lp, sp, sh);
        LevelStand& L = LevelOf(*lp); if (L.mapOn == ground.get()) continue;
        const double was = L.mapRatio, ratio = FrameLean(*ground, sp, sh); L.mapOn = ground.get(); L.mapRatio = ratio;
        if (was < 0 || was > 0.8 || ratio <= 1.0) continue;
        bool busy = false; for (auto& t : j.trucks) if (auto it = runs.find(t); it != runs.end() && it->second.goal == lp->id && it->second.st == Run::Loading && (it->second.bucketsIn > 0 || it->second.loaded || Pouring(j.loader, t))) busy = true;   // (or the first bucket going in now)
        if (busy) { L.mapOn = nullptr; L.mapRatio = was; continue; }   // (being loaded there: looked at again once it has gone)
        double ro, pi; StandLean(*ground, sp, sh, ro, pi);
        char b[160]; snprintf(b, sizeof b, "the ground under the stand changed: a truck would lean %.0f\xc2\xb0 there", std::asin(std::min(1.0, std::max(std::fabs(ro), std::fabs(pi)))) / DEG);
        if (!MoveLoadLevel(j, *lp, 1.0, b)) Log(2, "%s: the ground where the trucks stand at %s changed: a truck would lean more than %s loads there, and there is no level ground within 40 m to move it to: move the load place to flatter ground", j.name.c_str(), lp->name.c_str(), j.loader.c_str());
    }
}

// a load place's ground check (CheckPlaces): the stand the trucks use if not its mark, the lean of each frame of a truck there, and
// the lean a truck was refused for there
void Board::StandNotes(const Place& p, int& level, std::vector<std::string>& notes) {
    if (!ground || p.kind != PlaceKind::Load) return;
    V2 sp = p.p; double sh = p.h; char b[220];
    if (StandFor(p, sp, sh) && Dist(sp, p.p) > 1) {
        Spot t = CheckSpot(*ground, PlaceKind::Load, sp, sh);
        for (auto& n : t.notes) { snprintf(b, sizeof b, "where the trucks stand, %.0f m on: %s", Dist(sp, p.p), n.c_str()); notes.push_back(b); }
        level = std::max(level, t.level);
    }
    // the rear frame is what Steady Loader reads (and refuses a truck for); the front frame, over a bank say, is only noted
    double ro, pi, fr, fp; StandLean(*ground, sp, sh, ro, pi); StandLean(*ground, sp + Dir(sh) * 2.5, sh, fr, fp);
    const bool side = std::fabs(ro) / ROLL_MAX >= std::fabs(pi) / PITCH_MAX; const double ratio = LeanRatio(*ground, sp, sh), front = LeanRatio(*ground, sp + Dir(sh) * 2.5, sh);
    const double deg = std::asin(std::min(1.0, std::fabs(side ? ro : pi))) / DEG, fdeg = std::asin(std::min(1.0, std::max(std::fabs(fr), std::fabs(fp)))) / DEG;
    const char* how = side ? "sideways" : "nose up or down";
    if (ratio > 1 && level < 2) { snprintf(b, sizeof b, "a truck would lean about %.0f deg %s there: more than Steady Loader loads (%.0f at most)", deg, how, std::floor(std::asin(side ? ROLL_MAX : PITCH_MAX) / DEG)); notes.push_back(b); level = 2; }
    else if (ratio > 0.7 && level < 1) { snprintf(b, sizeof b, "a truck would lean about %.0f deg %s there, near the most Steady Loader loads", deg, how); notes.push_back(b); level = 1; }
    else if (front > 1 && level < 1) { snprintf(b, sizeof b, "a truck's front would stand %.0f deg off level there", fdeg); notes.push_back(b); level = 1; }
    auto it = levelAt.find(p.id);
    if (it != levelAt.end() && it->second.leanDeg > 0 && Dist(it->second.at, p.p) < 0.05) {
        snprintf(b, sizeof b, "a truck stood here %.0f deg %s: Steady Loader would not load it", it->second.leanDeg, it->second.leanNose ? "nose up or down" : "leaning sideways"); notes.push_back(b); level = 2; }
}

// on to the flattest stand it can drive to in one go: ahead, up to 11 m, veering up to 2.5 m to a side and turning up to 20 deg,
// within the loader's reach and not into its ground, over ground it can drive, nobody there. The map's lean is scaled by how much
// more the truck leans than the map says where it stands (the map smooths the ground over 4 m)
bool Board::Relevel(TruckRun& r, const MachineView& m, const Job& j, double deg, double lim, bool nose) {
    const CostGrid& g = *ground; Place lp; if (!GoalOf(r, lp)) return false; const Place* dig = FindPlace(j.dig);
    const V2 p0 = m.o.p; const double h0 = m.o.h, r0 = LeanRatio(g, p0, h0);
    const double rm = std::sin(std::fabs(deg) * DEG) / (nose ? PITCH_MAX : ROLL_MAX), k = Cl(rm / std::max(r0, 0.1), 1.0, 4.0);
    Geometry G = GeometryOf(m.o); double R = m.o.steer == Obs::Steer::Wheels ? 1.15 * G.lf / std::sin(G.gmax) : 1.15 * (G.lf * std::cos(G.gmax) + G.lr) / std::sin(G.gmax); R = Cl(R, 3.5, 20);
    const V2 work = dig ? dig->p - Dir(dig->h) * 5 : V2{1e9, 1e9}; auto workD = [&](V2 q) { return Dist(q, work); };
    double keep = 1e9; for (double s : {0.0, -4.0, -8.0}) keep = std::min(keep, workD(p0 + Dir(h0) * s)); keep = std::min(keep, 10.0);
    double best = 1e9; std::vector<V2> bestPts; V2 bp; double bh = 0, bPred = 0;
    std::vector<V2> pts;
    for (double d : {3.0, 4.5, 6.0, 7.5, 9.0, 11.0}) for (double y : {0.0, -1.25, 1.25, -2.5, 2.5}) for (double t : {0.0, -10.0, 10.0, -20.0, 20.0}) {
        const V2 P1 = p0 + Dir(h0) * d + Left(h0) * y; const double H1 = Wrap(h0 + t * DEG);
        if (!g.In(P1, 12) || Dist(P1, lp.p) > 14 || (dig && Dist(P1, dig->p) > 40)) continue;
        bool tried = false; for (V2 q : r.levelTried) tried |= Dist(q, P1) < 1.5; if (tried) continue;
        const double rr = LeanRatio(g, P1, H1), pred = k * rr; if (pred > 0.85 || rr > 0.8 * r0) continue;
        // the way there: a Hermite curve from its pose to that one, no tighter than it turns
        const V2 T0 = Dir(h0) * d, T1 = Dir(H1) * d; bool ok = true; pts.clear();
        for (int i = 0; i <= 12 && ok; i++) {
            const double u = i / 12.0, u2 = u * u, u3 = u2 * u;
            const V2 q = p0 * (2 * u3 - 3 * u2 + 1) + T0 * (u3 - 2 * u2 + u) + P1 * (-2 * u3 + 3 * u2) + T1 * (u3 - u2);
            const V2 d1 = p0 * (6 * u2 - 6 * u) + T0 * (3 * u2 - 4 * u + 1) + P1 * (-6 * u2 + 6 * u) + T1 * (3 * u2 - 2 * u);
            const V2 d2 = p0 * (12 * u - 6) + T0 * (6 * u - 4) + P1 * (-12 * u + 6) + T1 * (6 * u - 2);
            const double sp = Len(d1); if (sp < 1e-6) { ok = false; break; }
            if (std::fabs(d1.x * d2.z - d1.z * d2.x) / (sp * sp * sp) > 1 / R) ok = false;
            if (!g.In(q, 6) || g.Mul(q, d1 * (1 / sp), false) < 0) ok = false;
            pts.push_back(q);
        }
        if (!ok) continue;
        std::vector<V2> body; for (double s : {0.0, -4.0, -8.0}) body.push_back(P1 + Dir(H1) * s);
        for (V2 q : body) { if (workD(q) < keep - 0.5) ok = false; }
        for (auto& kv : mach) {   // nobody on the way or where it will stand
            const MachineView& o = kv.second; if (!ok || kv.first == r.name || now - o.seen > 1 || Ignored(kv.first, o)) continue;
            for (V2 q : pts) if (Dist(q, o.o.p) < 3.5) ok = false;
            for (V2 q : body) if (Dist(q, o.o.p) < 3.5) ok = false;
        }
        if (!ok) continue;
        const double cost = pred + 0.05 * d + 0.15 * std::fabs(y) + 0.01 * std::fabs(t);
        if (cost < best) { best = cost; bestPts = pts; bp = P1; bh = H1; bPred = pred; }
    }
    if (bestPts.empty()) return false;
    Path P; P.direct = true;
    for (V2 q : bestPts) { PathPt t; t.p = q; t.s = P.pts.empty() ? 0 : P.pts.back().s + Dist(P.pts.back().p, q); P.pts.push_back(t); }
    r.st = Run::ToLoad; r.path = P; r.s = 0; r.backing = r.backingIn = false; r.iv = 0; r.t0 = now; r.lastMoveT = now; r.lastMoveP = m.o.p; r.pushT = -1; r.tryT = 0;
    r.leanSince = -1; r.relevels++; r.levelTried.push_back(bp);
    if (const Place* pl = FindPlace(r.goal)) { LevelStand& L = LevelOf(*pl); L.has = true; L.p = bp; L.h = bh; }   // (the next trucks plan to it)
    Log(1, "%s: leans %.0f deg %s at %s, more than %s loads (%.0f at most): moves on %.1f m to flatter ground (by the map %.0f%% of what it takes there) and stands again (%d of 2)",
        r.name.c_str(), deg, nose ? "nose up or down" : "sideways", lp.name.c_str(), j.loader.c_str(), lim, Dist(p0, bp), 100 * bPred, r.relevels);
    return true;
}

}  // namespace fb
