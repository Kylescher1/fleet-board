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
bool Board::LevelStep(TruckRun& r, const MachineView& m, const Job& j) {
    if (j.loader.empty()) return false;
    const Place* lp = FindPlace(r.goal); if (!lp || lp->kind != PlaceKind::Load) return false;
    if (r.bucketsIn > 0) { r.leanSince = -1; if (auto L = levelAt.find(lp->id); L != levelAt.end()) L->second.gaveUp = false; return false; }
    double deg = 0, lim = 0; bool nose = false;
    if (now - r.t0 < 3 || !LoadRefused(j, r, deg, lim, nose)) { r.leanSince = -1; return false; }
    if (r.leanSince < 0) r.leanSince = now;
    if (now - r.leanSince < 4 || r.relevels > 2) return false;
    if (r.relevels < 2 && ground && Relevel(r, m, j, deg, lim, nose)) return true;
    const char* why = !ground ? "the ground is not known to find a flatter stand" : r.relevels ? "it is no better where it moved to" : "there is no flatter stand close by that it can get to";
    LevelStand& L = LevelOf(*lp); L.gaveUp = true; r.relevels = 3;
    Log(2, "%s: leans %.0f deg %s at %s, more than %s loads (%.0f at most), and %s: %s stands on a slope, move the load place to flatter ground", r.name.c_str(), deg, nose ? "nose up or down" : "sideways",
        lp->name.c_str(), j.loader.c_str(), lim, why, lp->name.c_str());
    return false;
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
