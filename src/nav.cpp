#include "nav.h"
#include <unordered_map>
#include <atomic>
#include <cfloat>
#include <chrono>
#include <numeric>
#include <queue>

namespace fb {
namespace {
constexpr double LEDGE = 0.8;            // a 1 m slope this steep is a ledge, not a hill
constexpr double OFF = 3.0;              // a metre off the roads counts as this many on them
double NowMs() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
V2 Unit(V2 d) { double l = Len(d); return l > 1e-9 ? d * (1 / l) : V2{0, 1}; }
}  // namespace

// ---------------------------------------------------------------------------------------------------------------
// the ground
std::shared_ptr<CostGrid> MakeCostGrid(const NavGrid& n) {
    if (n.w < 16 || n.h < 16 || !(n.step > 0) || n.y.size() != (size_t)n.w * n.h) return nullptr;
    auto c = std::make_shared<CostGrid>(); CostGrid& g = *c; size_t N = n.y.size();
    static std::atomic<unsigned> made{0}; g.serial = ++made; g.w = n.w; g.h = n.h; g.step = n.step; g.x0 = n.x0; g.z0 = n.z0; g.y = n.y; g.water = n.water; g.water.resize(N, 0);
    g.gx.assign(N, 0); g.gz.assign(N, 0); g.treeD.assign(N, 8); g.ledgeD.assign(N, 8);
    int r = std::max(1, (int)std::lround(2 / n.step)), w = n.w, h = n.h, e = std::max(1, (int)std::lround(1 / n.step));
    auto Y = [&](int x, int z) { return n.y[(size_t)z * w + x]; };
    double span = 2.0 * r * n.step;
    for (int z = r; z < h - r; z++) for (int x = r; x < w - r; x++) {
        size_t i = (size_t)z * w + x;
        g.gx[i] = (float)((Y(x + r, z) + Y(x + r, z - e) + Y(x + r, z + e) - Y(x - r, z) - Y(x - r, z - e) - Y(x - r, z + e)) / (3 * span));
        g.gz[i] = (float)((Y(x, z + r) + Y(x - e, z + r) + Y(x + e, z + r) - Y(x, z - r) - Y(x - e, z - r) - Y(x + e, z - r)) / (3 * span));
        float y = Y(x, z); double s = std::max(std::fabs(Y(x + e, z) - y), std::fabs(Y(x, z + e) - y)) / (e * n.step);
        if (s > LEDGE || g.water[i] > 0.8) g.ledgeD[i] = 0;   // deep water counts as an edge to keep off
    }
    // rough ground: how far the ground 1 m to each side is from a straight line through it
    g.rough.assign(N, 0); g.bog.assign(N, 0);
    for (int z = e; z < h - e; z++) for (int x = e; x < w - e; x++) {
        float y = Y(x, z); g.rough[(size_t)z * w + x] = 0.5f * std::max(std::fabs(Y(x + e, z) + Y(x - e, z) - 2 * y), std::fabs(Y(x, z + e) + Y(x, z - e) - 2 * y));
    }
    // swamp: the game has no mud of its own, but ground that hardly stands above water close by is soft. Every sample
    // learns its nearest water (two sweeps) and that water's level.
    if (std::any_of(g.water.begin(), g.water.end(), [](float d) { return d > 0.05f; })) {
        std::vector<int> near(N, -1);
        // Compare squared cell distances during propagation. Only the final falloff needs metres.
        auto dist2 = [w](int i, int s) {
            long long dx = i % w - s % w, dz = i / w - s / w;
            return dx * dx + dz * dz;
        };
        for (size_t i = 0; i < N; i++) if (g.water[i] > 0.05f) near[i] = (int)i;
        auto take = [&](size_t i, size_t j) { if (near[j] >= 0 && near[j] != near[i] && (near[i] < 0 || dist2((int)i, near[j]) < dist2((int)i, near[i]))) near[i] = near[j]; };
        for (int z = 1; z < h - 1; z++) for (int x = 1; x < w - 1; x++) { size_t i = (size_t)z * w + x; take(i, i - 1); take(i, i - w); take(i, i - w - 1); take(i, i - w + 1); }
        for (int z = h - 2; z > 0; z--) for (int x = w - 2; x > 0; x--) { size_t i = (size_t)z * w + x; take(i, i + 1); take(i, i + w); take(i, i + w + 1); take(i, i + w - 1); }
        for (size_t i = 0; i < N; i++) if (near[i] >= 0) {
            double rise = n.y[i] - (n.y[near[i]] + g.water[near[i]]), d = std::sqrt((double)dist2((int)i, near[i])) * n.step;
            g.bog[i] = (float)(Cl(1 - d / 7, 0, 1) * Cl(1.3 - rise / 0.5, 0, 1)); if (g.water[i] > 0.05f) g.bog[i] = 1;
        }
    }
    // distance to the nearest ledge: two sweeps
    float a = (float)n.step, b = a * 1.41421f;
    for (int z = 1; z < h - 1; z++) for (int x = 1; x < w - 1; x++) { float* d = &g.ledgeD[(size_t)z * w + x]; *d = std::min({*d, d[-1] + a, d[-w] + a, d[-w - 1] + b, d[-w + 1] + b}); }
    for (int z = h - 2; z > 0; z--) for (int x = w - 2; x > 0; x--) { float* d = &g.ledgeD[(size_t)z * w + x]; *d = std::min({*d, d[1] + a, d[w] + a, d[w + 1] + b, d[w - 1] + b}); }
    int R = (int)std::ceil(6 / n.step);
    for (V2 t : n.trees) {
        int cx = (int)std::lround((t.x - n.x0) / n.step), cz = (int)std::lround((t.z - n.z0) / n.step);
        for (int z = std::max(0, cz - R); z <= std::min(h - 1, cz + R); z++) for (int x = std::max(0, cx - R); x <= std::min(w - 1, cx + R); x++) {
            float d = (float)std::hypot(n.x0 + x * n.step - t.x, n.z0 + z * n.step - t.z); float& o = g.treeD[(size_t)z * w + x]; if (d < o) o = d;
        }
    }
    return c;
}
// ---- keep-out zones
bool InPoly(const std::vector<V2>& poly, V2 p) {
    bool in = false; for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) { const V2 &a = poly[i], &b = poly[j]; if ((a.z > p.z) != (b.z > p.z) && p.x < (b.x - a.x) * (p.z - a.z) / (b.z - a.z) + a.x) in = !in; }
    return poly.size() >= 3 && in;
}
double PolyDist(const std::vector<V2>& poly, V2 p) {
    if (InPoly(poly, p)) return 0; double d = 1e18;
    for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) d = std::min(d, Dist(p, poly[j] + (poly[i] - poly[j]) * SegT(poly[j], poly[i], p)));
    return d;
}
void StampKeepOut(CostGrid& g, const std::vector<std::vector<V2>>& zones, const std::vector<std::string>& names, double margin) {
    g.keep.clear(); g.keepNames.clear(); if (zones.empty() || g.w <= 0 || g.h <= 0) return;
    g.keep.assign((size_t)g.w * g.h, 0); g.keepNames = names; g.keepNames.resize(zones.size());
    for (size_t k = 0; k < zones.size() && k < 255; k++) {
        const auto& z = zones[k]; if (z.size() < 3) continue; Box b; for (V2 q : z) b.Add(q);
        int x0 = std::max(0, (int)std::floor((b.x0 - margin - g.x0) / g.step)), x1 = std::min(g.w - 1, (int)std::ceil((b.x1 + margin - g.x0) / g.step));
        int z0 = std::max(0, (int)std::floor((b.z0 - margin - g.z0) / g.step)), z1 = std::min(g.h - 1, (int)std::ceil((b.z1 + margin - g.z0) / g.step));
        for (int zi = z0; zi <= z1; zi++) for (int xi = x0; xi <= x1; xi++) {
            uint8_t& c = g.keep[(size_t)zi * g.w + xi]; if (c) continue;
            if (PolyDist(z, {g.x0 + xi * g.step, g.z0 + zi * g.step}) <= margin) c = (uint8_t)(k + 1);
        }
    }
    // how deep each sample in a zone is: the shortest drive from it (over ground a machine can drive, zones or not) to ground
    // outside every zone that it can drive. Zones that overlap or touch are one zone here; one against a wall is left round it
    const size_t N = (size_t)g.w * g.h; g.keepDepth.assign(N, FLT_MAX);
    auto ok = [&](size_t i, V2 d) { return g.Mul({g.x0 + (double)(i % g.w) * g.step, g.z0 + (double)(i / g.w) * g.step}, d, true, Load::Any, false) >= 0; };
    using Q = std::pair<float, size_t>; std::priority_queue<Q, std::vector<Q>, std::greater<Q>> q;
    static const int DX[8] = {1, -1, 0, 0, 1, 1, -1, -1}, DZ[8] = {0, 0, 1, -1, 1, -1, 1, -1};
    for (size_t i = 0; i < N; i++) if (g.keep[i]) {
        const int x = (int)(i % g.w), z = (int)(i / g.w);
        for (int m = 0; m < 8; m++) { int nx = x + DX[m], nz = z + DZ[m]; if (nx < 0 || nz < 0 || nx >= g.w || nz >= g.h) continue; size_t j = (size_t)nz * g.w + nx;
            if (!g.keep[j] && ok(j, {(double)DX[m], (double)DZ[m]}) && ok(i, {(double)DX[m], (double)DZ[m]})) { float d = (float)(g.step * (m > 3 ? 1.41421 : 1)); if (d < g.keepDepth[i]) { g.keepDepth[i] = d; } } }
        if (g.keepDepth[i] < FLT_MAX) q.push({g.keepDepth[i], i});
    }
    while (!q.empty()) {
        auto [c, i] = q.top(); q.pop(); if (c > g.keepDepth[i]) continue; const int x = (int)(i % g.w), z = (int)(i / g.w);
        for (int m = 0; m < 8; m++) { int nx = x + DX[m], nz = z + DZ[m]; if (nx < 0 || nz < 0 || nx >= g.w || nz >= g.h) continue; size_t j = (size_t)nz * g.w + nx;
            if (!g.keep[j]) continue; const float d = c + (float)(g.step * (m > 3 ? 1.41421 : 1)); if (d >= g.keepDepth[j] || !ok(j, {(double)-DX[m], (double)-DZ[m]})) continue;
            g.keepDepth[j] = d; q.push({d, j}); }
    }
}
// what a slope costs. The limits (what is refused) are the same empty and loaded: a way that is there stays there, it is
// only taken last. Up: slow and it may spin; down: brakes; across: it leans, with a full body most of all.
static double SlopeCost(double up, double cross, bool loaded) {
    auto over = [](double v, double a) { return std::max(0.0, v - a); }; double dn = -up; cross = std::fabs(cross);
    if (loaded) return 5 * over(up, 0.04) + 30 * over(up, 0.18) + 1.5 * over(dn, 0.08) + 15 * over(dn, 0.2) + 4 * over(cross, 0.05) + 30 * over(cross, 0.14);
    return 2.5 * over(up, 0.06) + 12 * over(up, 0.25) + 1 * over(dn, 0.1) + 8 * over(dn, 0.25) + 2 * over(cross, 0.07) + 15 * over(cross, 0.2);
}
double CostGrid::Mul(V2 p, V2 d, bool road, Load load, bool keepOut) const {
    if (!In(p, 4)) return -1;
    int i = At(p); if (keepOut && !keep.empty() && keep[i]) return -1; double gX = gx[i], gZ = gz[i], up = gX * d.x + gZ * d.z, along = std::fabs(up), cross = std::fabs(gX * d.z - gZ * d.x);
    double tr = treeD[i], le = ledgeD[i], wa = water[i], ro = std::max(0.0, rough[i] - 0.06); bool loaded = load == Load::Full;
    if (road) {   // someone built it: a little more is allowed, and trees may stand closer
        if (along > 0.55 || cross > 0.42 || tr < 1.9 || le < 1.0 || wa > 0.7) return -1;
        if (load == Load::Any) return 1 + 1.5 * std::max(0.0, along - 0.12) + 1.5 * std::max(0.0, cross - 0.08) + 2 * wa;
        return 1 + (loaded ? 0.5 : 0.8) * SlopeCost(up, cross, loaded) + 2 * wa + (loaded ? 1.0 : 0.5) * bog[i] + (loaded ? 3 : 2) * ro;
    }
    if (along > 0.42 || cross > 0.32 || tr < 2.5 || le < 2.0 || wa > 0.6) return -1;
    if (load == Load::Any) return OFF * (1 + 2 * along + 4 * cross + 0.3 * std::max(0.0, 5 - tr) + 0.25 * std::max(0.0, 5 - le) + 4 * wa);
    return OFF * (1 + SlopeCost(up, cross, loaded) + 0.3 * std::max(0.0, 5 - tr) + 0.25 * std::max(0.0, 5 - le) + 4 * wa + (loaded ? 3.0 : 1.5) * bog[i] + (loaded ? 4 : 2.5) * ro);
}
bool CostGrid::Line(V2 a, V2 b, bool road, double* cost, Load load) const {
    double L = Dist(a, b), sum = 0; V2 d = Unit(b - a); int n = std::max(1, (int)std::ceil(L));
    for (int i = 0; i <= n; i++) { double m = Mul(a + (b - a) * ((double)i / n), d, road, load); if (m < 0) return false; sum += m; }
    if (cost) *cost = L * sum / (n + 1);
    return true;
}

// ---------------------------------------------------------------------------------------------------------------
// the ride
double (*RoadBend)(V2 p, V2 u) = nullptr;
namespace {
constexpr double TRACK = 1.1;            // a wheel's track from the middle of a hauler
constexpr double TOP = 5.5;              // m/s: what the ride is counted against (the board's road speed, about)
double YB(const CostGrid& g, V2 p) {     // the ground between the samples
    double fx = Cl((p.x - g.x0) / g.step, 0, g.w - 1.001), fz = Cl((p.z - g.z0) / g.step, 0, g.h - 1.001); int x = (int)fx, z = (int)fz; fx -= x; fz -= z;
    const float* y = &g.y[(size_t)z * g.w + x];
    return (y[0] * (1 - fx) + y[1] * fx) * (1 - fz) + (y[g.w] * (1 - fx) + y[g.w + 1] * fx) * fz;
}
}  // namespace
double Bend(const CostGrid& g, V2 p, V2 u) {
    if (!g.In(p, 3.5)) return 0;
    double y0 = YB(g, p), tyre = std::fabs(YB(g, p + u) + YB(g, p - u) - 2 * y0), base = std::fabs(YB(g, p + u * 2.5) + YB(g, p - u * 2.5) - 2 * y0) / 6.25;
    return std::max(tyre, base) + (RoadBend ? RoadBend(p, u) : 0);
}
double RideSpeed(double bend, bool loaded) { return std::sqrt((loaded ? 2.4 : 5.0) / std::max(1e-3, bend - 0.04)); }   // a jolt of 0.25 g full (it spills at about 0.4), 0.5 g empty
double RideJolt(const CostGrid& g, V2 p, V2 u, double off) {   // (and as far again either way: it does not keep to its line to the inch)
    V2 r{-u.z, u.x}; double j = 0; for (double w : {-TRACK, TRACK}) for (double e : {-0.35, 0.0, 0.35}) j = std::max(j, Bend(g, p + r * (off + w + e), u)); return j;
}

// ---------------------------------------------------------------------------------------------------------------
// the way over open ground, in squares of 2 m: the cost from one or more places to everywhere
namespace {
struct Soft { V2 p; double r; };          // round the start and the end a machine may stand where it would not be sent
struct Field {
    const CostGrid& g; const std::vector<uint8_t>* road = nullptr; const std::vector<uint8_t>* extra = nullptr; std::vector<Soft> soft; bool hard = false;
    Load load = Load::Any; bool rev = false;     // rev: the cost from everywhere TO the start, so it is driven the other way
    bool noKeep = false;                         // as if there were no keep-out zones (only to say why there is no way)
    mutable double depth0 = -1; mutable int keep0 = 0;   // the start's depth in the keep-out zones (CostGrid::keepDepth) and the zone, once looked up
    int k, w, h; double cell; std::vector<float> d; std::vector<int> prev, src;
    explicit Field(const CostGrid& c) : g(c) { k = std::max(1, (int)std::lround(2 / c.step)); w = (c.w - 1) / k; h = (c.h - 1) / k; cell = k * c.step; }
    V2 P(int i) const { return {g.x0 + (i % w) * cell, g.z0 + (i / w) * cell}; }
    int I(V2 p) const { return std::clamp((int)std::lround((p.z - g.z0) / cell), 0, h - 1) * w + std::clamp((int)std::lround((p.x - g.x0) / cell), 0, w - 1); }
    double Mul(V2 p, V2 dir) const {
        // a keep-out zone: never, and no soft start or end lets it in. Only a machine that stands in one already drives out of it,
        // the shortest way (it costs 8 times as much there)
        if (!noKeep && !g.keep.empty() && g.In(p, 4)) if (g.keep[g.At(p)]) {
            if (depth0 < 0) { depth0 = soft.empty() ? 0 : g.KeepDepth(soft[0].p); keep0 = soft.empty() ? 0 : g.KeepAt(soft[0].p); }
            // only out of it: never deeper in than it stands (and a little, while it turns), and near where it stands: in the zone it
            // stands in as far as its way out is long and a turn on a truck's circle (KEEP_TURN) more, so it can steer out of one
            // drawn right beside it; in any other zone no further than its way out is long (never across one, or back in elsewhere)
            const double dp = g.keepDepth[g.At(p)], reach = depth0 + (g.keep[g.At(p)] == keep0 ? KEEP_TURN : 3.0);
            if (depth0 <= 0 || dp >= FLT_MAX || dp > depth0 + 1.5 || Dist(p, soft[0].p) > reach) return -1;
            double m = MulIn(p, dir, false); return m < 0 ? -1 : m * 20;
        }
        return MulIn(p, dir, !noKeep);
    }
    double MulIn(V2 p, V2 dir, bool keepOut) const {
        if (rev) dir = dir * -1;
        if (!g.In(p, 4)) return -1;
        bool rd = road && !road->empty() && (*road)[g.At(p)];
        double m = g.Mul(p, dir, rd, load, keepOut); if (rd && m > 0) m *= 1.4;   // (so a route joins the road itself rather than run along it)
        if (m < 0 && !rd && g.treeD[g.At(p)] > 2.4) { m = g.Mul(p, dir, true, load, keepOut); if (m > 0) { int i = g.At(p); m *= OFF * (4 + 25 * std::max(0.0, std::fabs(g.gx[i] * dir.x + g.gz[i] * dir.z) - 0.35)); } }   // a steep spot, as a road may have: only if there is no better way
        if (m < 0) {
            int i = g.At(p); bool wall = std::hypot(g.gx[i], g.gz[i]) > 0.6;   // (but never up or down a wall or a cliff close by: only off its foot)
            for (const Soft& s : soft) if (Dist(p, s.p) < s.r && g.treeD[i] > 1.6 && g.water[i] < 1.0 && !wall) m = OFF * 5;
            if (m < 0) return -1;
        }
        if (extra) { int e = (*extra)[I(p)]; if (e > 200) { if (hard && Dist(p, soft[0].p) > 2) return -1; e = 30; } m *= 1 + e; }
        return m;
    }
    void Run(const std::vector<V2>& from, double maxCost = DBL_MAX, int stopAt = -1) {
        size_t N = (size_t)w * h; d.assign(N, FLT_MAX); prev.assign(N, -1); src.assign(N, -1);
        using Q = std::pair<float, int>; std::priority_queue<Q, std::vector<Q>, std::greater<Q>> q;
        for (size_t i = 0; i < from.size(); i++) { int c = I(from[i]); if (d[c] > 0) { d[c] = 0; src[c] = (int)i; q.push({0.0f, c}); } }
        static const int DX[8] = {1, -1, 0, 0, 1, 1, -1, -1}, DZ[8] = {0, 0, 1, -1, 1, -1, 1, -1};
        const double S = std::sqrt(0.5);
        while (!q.empty()) {
            float c = q.top().first; int i = q.top().second; q.pop(); if (c > d[i]) continue; if (c > maxCost || i == stopAt) break;
            int x = i % w, z = i / w;
            for (int m = 0; m < 8; m++) {
                int nx = x + DX[m], nz = z + DZ[m]; if (nx < 0 || nz < 0 || nx >= w || nz >= h) continue;
                int j = nz * w + nx; if (d[j] <= c) continue;
                bool dia = m > 3; V2 dir = dia ? V2{DX[m] * S, DZ[m] * S} : V2{(double)DX[m], (double)DZ[m]};
                double mu = Mul(P(j), dir); if (mu < 0) continue;
                float nd = c + (float)(mu * cell * (dia ? 1.41421 : 1));
                if (nd < d[j] && Mul((P(i) + P(j)) * 0.5, dir) >= 0) { d[j] = nd; prev[j] = i; src[j] = src[i]; q.push({nd, j}); }
            }
        }
    }
    std::vector<V2> Back(int i) const { std::vector<V2> o; for (; i >= 0; i = prev[i]) o.push_back(P(i)); return o; }   // from here back to where it came from
    double Straight(V2 a, V2 b) const {
        double L = Dist(a, b), s = 0; V2 u = Unit(b - a); int n = std::max(1, (int)std::ceil(L));
        for (int i = 0; i <= n; i++) { double m = Mul(a + (b - a) * ((double)i / n), u); if (m < 0) return -1; s += m; }
        return L * s / (n + 1);
    }
    // fewer, longer stretches where the straight line is as good
    std::vector<V2> Pull(const std::vector<V2>& p) const {
        std::vector<V2> o; if (p.empty()) return o; o.push_back(p[0]); size_t i = 0;
        while (i + 1 < p.size()) {
            size_t best = i + 1; double run = 0;
            for (size_t j = i + 1; j < p.size() && Dist(p[i], p[j]) < 40; j++) {
                double c = Straight(p[j - 1], p[j]); run += c < 0 ? 50 : c;
                double s = Straight(p[i], p[j]); if (s >= 0 && s <= run * 1.03 + 0.5) best = j;
            }
            o.push_back(p[best]); i = best;
        }
        return o;
    }
};

// ---- the net's graph while it is made
struct Maker {
    Net& n;
    int NodeAt(V2 p) { for (size_t i = 0; i < n.nodes.size(); i++) if (Dist(n.nodes[i].p, p) < 2.5) return (int)i; n.nodes.push_back({p, {}}); return (int)n.nodes.size() - 1; }
    int Add(int a, int b, int road, int lanes) {
        if (a == b) return -1;
        for (int e : n.nodes[a].edges) if (n.edges[e].a == b || n.edges[e].b == b) return e;
        Net::Edge e{a, b, Dist(n.nodes[a].p, n.nodes[b].p), lanes != 2}; e.road = road; e.lanes = lanes; n.edges.push_back(e);
        int i = (int)n.edges.size() - 1; n.nodes[a].edges.push_back(i); n.nodes[b].edges.push_back(i); return i;
    }
    int Split(int e, V2 p) {
        int a = n.edges[e].a, b = n.edges[e].b, road = n.edges[e].road, lanes = n.edges[e].lanes;
        p = n.nodes[a].p + (n.nodes[b].p - n.nodes[a].p) * SegT(n.nodes[a].p, n.nodes[b].p, p);
        if (Dist(p, n.nodes[a].p) < 2.5 || Dist(p, n.nodes[b].p) < 2.5) return Dist(p, n.nodes[a].p) < Dist(p, n.nodes[b].p) ? a : b;
        n.nodes.push_back({p, {e}}); int m = (int)n.nodes.size() - 1;
        n.edges[e].b = m; n.edges[e].len = Dist(n.nodes[a].p, p); auto& eb = n.nodes[b].edges; eb.erase(std::remove(eb.begin(), eb.end(), e), eb.end());
        Add(m, b, road, lanes); return m;
    }
    void Cut(int e) {   // take an edge out (the last one moves into its number)
        auto off = [&](int nd, int x) { auto& v = n.nodes[nd].edges; v.erase(std::remove(v.begin(), v.end(), x), v.end()); };
        off(n.edges[e].a, e); off(n.edges[e].b, e); int last = (int)n.edges.size() - 1;
        if (last != e) { off(n.edges[last].a, last); off(n.edges[last].b, last); n.edges[e] = n.edges[last]; n.nodes[n.edges[e].a].edges.push_back(e); n.nodes[n.edges[e].b].edges.push_back(e); }
        n.edges.pop_back();
    }
    template <class F> double Nearest(V2 p, int& e, V2& q, F use) const {
        double best = DBL_MAX; e = -1;
        for (size_t i = 0; i < n.edges.size(); i++) {
            if (!use((int)i)) continue;
            V2 a = n.nodes[n.edges[i].a].p, b = n.nodes[n.edges[i].b].p, c = a + (b - a) * SegT(a, b, p); double d = Dist(p, c);
            if (d < best) { best = d; e = (int)i; q = c; }
        }
        return best;
    }
    std::vector<double> Far(int from, double max) const {   // along the roads
        std::vector<double> d(n.nodes.size(), DBL_MAX); using Q = std::pair<double, int>; std::priority_queue<Q, std::vector<Q>, std::greater<Q>> q; d[from] = 0; q.push({0, from});
        while (!q.empty()) {
            double c = q.top().first; int i = q.top().second; q.pop(); if (c > d[i]) continue; if (c > max) break;
            for (int e : n.nodes[i].edges) { int j = n.edges[e].a == i ? n.edges[e].b : n.edges[e].a; double nd = c + n.edges[e].len; if (nd < d[j]) { d[j] = nd; q.push({nd, j}); } }
        }
        return d;
    }
    void Link(int a, int b, const std::vector<V2>& mid) {   // an automatic join from node a to node b through `mid`
        std::vector<V2> pts{n.nodes[a].p}; for (V2 p : mid) if (Dist(p, pts.back()) > 2.6 && Dist(p, n.nodes[b].p) > 2.6) pts.push_back(p);
        pts.push_back(n.nodes[b].p); int at = a;
        for (size_t i = 1; i < pts.size(); i++) {
            V2 p0 = pts[i - 1]; int k = std::max(1, (int)std::ceil(Dist(p0, pts[i]) / 8));
            for (int j = 1; j <= k; j++) { int to = i + 1 == pts.size() && j == k ? b : NodeAt(p0 + (pts[i] - p0) * ((double)j / k)); Add(at, to, -1, 0); at = to; }
        }
        n.links.push_back(pts);
    }
};
bool Wide(const CostGrid& g, V2 a, V2 b) {   // room for two trucks side by side: level and clear 4 m to both sides
    V2 d = Unit(b - a), r{-d.z, d.x}; int k = std::max(1, (int)std::ceil(Dist(a, b) / 2));
    for (int i = 0; i <= k; i++) {
        V2 p = a + (b - a) * ((double)i / k);
        for (double o : {-4.0, -2.2, 2.2, 4.0}) { V2 q = p + r * o; if (g.Mul(q, d, true) < 0 || std::fabs(g.Y(q) - g.Y(p)) > 0.12 * std::fabs(o) || g.water[g.At(q)] > 0.3) return false; }
    }
    return true;
}
// Passing places. The sticks run along one side of a road as often as down its middle, so a stretch with room for two trucks may
// lie all to one side of the line, and a haul road a kilometre long came out as one lane from end to end: a truck waited at the
// top for one at the bottom. Where there is room like that, long enough to wait in, the line is moved over to its middle (4 m at
// most, gently in and out), and there it is two lanes like any other wide stretch. Junctions and roads told how many lanes stay.
void Bays(Net& n, const CostGrid& g) {
    std::vector<char> seen(n.edges.size(), 0);
    auto can = [&](int e) { return n.edges[e].lanes == 0 && n.edges[e].road >= 0; };
    for (size_t e0 = 0; e0 < n.edges.size(); e0++) {
        if (seen[e0] || !can((int)e0)) continue;
        // the chain of stretches it is in, from junction to junction
        std::vector<int> nodes{n.edges[e0].a, n.edges[e0].b}, es{(int)e0}; seen[e0] = 1;
        for (int end = 0; end < 2; end++) {
            for (;;) {
                int nd = nodes.back(), last = es.back(); const auto& N = n.nodes[nd].edges; if (N.size() != 2) break;
                int x = N[0] == last ? N[1] : N[0]; if (seen[x] || !can(x)) break;
                seen[x] = 1; es.push_back(x); nodes.push_back(n.edges[x].a == nd ? n.edges[x].b : n.edges[x].a);
            }
            std::reverse(nodes.begin(), nodes.end()); std::reverse(es.begin(), es.end());
        }
        const int m = (int)nodes.size(), K = 9; if (m < 4) continue;   // each node: moved over by -4..4 m
        std::vector<V2> p0(m), side(m); for (int i = 0; i < m; i++) p0[i] = n.nodes[nodes[i]].p;
        for (int i = 0; i < m; i++) { V2 d = p0[std::min(i + 1, m - 1)] - p0[std::max(0, i - 1)]; double l = Len(d); side[i] = l > 1e-6 ? V2{d.z / l, -d.x / l} : V2{0, 0}; }
        auto at = [&](int i, int c) { return p0[i] + side[i] * (double)(c - K / 2); };
        std::vector<char> wide((size_t)(m - 1) * K * K, 0), ok((size_t)(m - 1) * K * K, 0), barred(m - 1, 0); auto ix = [&](int i, int a, int b) { return ((size_t)i * K + a) * K + b; };
        bool any = false;
        for (int i = 0; i + 1 < m; i++) for (int a = 0; a < K; a++) for (int b = 0; b < K; b++) {
            if (std::abs(a - b) > 2) continue; V2 A = at(i, a), B = at(i + 1, b);
            ok[ix(i, a, b)] = (a == K / 2 && b == K / 2) || g.Line(A, B, true); wide[ix(i, a, b)] = ok[ix(i, a, b)] && Wide(g, A, B); any = any || wide[ix(i, a, b)];
        }
        if (!any) continue;
        std::vector<int> best(m, K / 2); bool good = false;
        for (int round = 0; round < 8 && !good; round++) {
            std::vector<double> d((size_t)m * K, DBL_MAX); std::vector<int> from((size_t)m * K, -1);
            for (int i = 0; i < m; i++) for (int b = 0; b < K; b++) {
                bool fixed = i == 0 || i == m - 1; if (fixed && b != K / 2) continue; double off = 0.15 * std::abs(b - K / 2);
                if (!i) { d[b] = 0; continue; }
                double l = Dist(p0[i - 1], p0[i]);
                for (int a = 0; a < K; a++) {
                    double c = d[(size_t)(i - 1) * K + a]; if (c == DBL_MAX || !ok[ix(i - 1, a, b)]) continue;
                    bool w = wide[ix(i - 1, a, b)] && !barred[i - 1]; c += (w ? 0 : l * (1 + 0.5 * std::abs(b - K / 2))) + off + 0.3 * std::abs(a - b);
                    if (c < d[(size_t)i * K + b]) { d[(size_t)i * K + b] = c; from[(size_t)i * K + b] = a; }
                }
            }
            if (d[(size_t)(m - 1) * K + K / 2] == DBL_MAX) break;
            for (int i = m - 1, c = K / 2; i >= 0; i--) { best[i] = c; c = i ? from[(size_t)i * K + c] : c; }
            // a wide stretch too short to wait in is none: without it, once more
            good = true;
            for (int i = 0; i + 1 < m;) {
                if (barred[i] || !wide[ix(i, best[i], best[i + 1])]) { i++; continue; }
                int k = i; double L = 0; while (k + 1 < m && !barred[k] && wide[ix(k, best[k], best[k + 1])]) { L += Dist(at(k, best[k]), at(k + 1, best[k + 1])); k++; }
                if (L < BAY) { good = false; for (int x = i; x < k; x++) barred[x] = 1; }
                i = k;
            }
        }
        if (!good) continue;
        for (int i = 1; i + 1 < m; i++) n.nodes[nodes[i]].p = at(i, best[i]);
        for (int i = 0; i + 1 < m; i++) n.edges[es[i]].len = Dist(n.nodes[nodes[i]].p, n.nodes[nodes[i + 1]].p);
    }
}
}  // namespace

// Where to make a passing place on a long one-lane section that has none: near its middle, on the side where the ground beside
// the road is nearest the road's own level over 30 m (the least to cut or fill), dry and clear of trees.
static void Hints(Net& n, const CostGrid& g) {
    for (int sec = 0; sec < n.nSec; sec++) {
        const auto& ends = n.secEnds[sec]; if (ends.size() != 2) continue;
        // the section as a chain, from one end to the other
        std::vector<int> nodes{ends[0]}; std::vector<double> at{0}; std::map<int, int> roads; int last = -1;
        for (;;) {
            int nd = nodes.back(), next = -1; for (int e : n.nodes[nd].edges) if (e != last && n.edges[e].sec == sec) { next = e; break; }
            if (next < 0 || nodes.size() > n.nodes.size()) break;
            const Net::Edge& E = n.edges[next]; nodes.push_back(E.a == nd ? E.b : E.a); at.push_back(at.back() + E.len); roads[E.road]++; last = next;
            if (nodes.back() == ends[1]) break;
        }
        const double L = at.back(); const int m = (int)nodes.size(); if (L < BAY_ASK || nodes.back() != ends[1] || m < 6) continue;
        int road = -1, most = 0; for (auto& kv : roads) if (kv.second > most) { most = kv.second; road = kv.first; }
        if (road < 0) continue;
        auto P = [&](int i) { return n.nodes[nodes[i]].p; };
        double best = DBL_MAX; Net::BayHint h;
        for (int i = 1; i + 1 < m; i++) {
            if (at[i] < 0.35 * L || at[i] > 0.65 * L) continue;   // (the longer part sets how many loads an hour the road carries: near the middle or not at all)
            for (double side : {-1.0, 1.0}) {
                double work = 0; int k = 0; bool can = true;
                for (int j = 1; j + 1 < m && can; j++) {
                    if (std::fabs(at[j] - at[i]) > 15) continue;
                    V2 d = Unit(P(j + 1) - P(j - 1)), r{-d.z * side, d.x * side};
                    for (double o : {3.0, 5.0, 7.0}) {
                        V2 q = P(j) + r * o; if (!g.In(q, 4)) { can = false; break; }
                        int c = g.At(q); work += std::fabs(g.y[c] - g.Y(P(j))) + (g.water[c] > 0.3 ? 3 : 0) + (g.treeD[c] < 2.5 ? 1 : 0); k++;
                    }
                }
                if (!can || !k) continue;
                work /= k; double score = (work + 0.2) * (1 + 3 * std::fabs(at[i] - L / 2) / L);   // off the middle, the longer part stays long
                if (score < best) { V2 d = Unit(P(i + 1) - P(i - 1)); best = score; h.at = P(i); h.p = P(i) + V2{-d.z * side, d.x * side} * 4.4; h.a = at[i]; h.b = L - at[i]; h.work = work; }
            }
        }
        if (best == DBL_MAX) continue;
        h.road = road; h.sec = sec; h.len = L; n.hints.push_back(h);
    }
}

std::shared_ptr<Net> BuildNet(const std::vector<RoadIn>& roads, const CostGrid* g, const std::vector<V2>& marks) {
    auto out = std::make_shared<Net>(); Net& n = *out; Maker M{n}; n.info.resize(roads.size());
    for (size_t r = 0; r < roads.size(); r++) {
        std::vector<V2> s;
        for (size_t i = 0; i < roads[r].pts.size(); i++) {
            V2 p = roads[r].pts[i]; if (!i) { s.push_back(p); continue; }
            V2 a = roads[r].pts[i - 1]; int k = std::max(1, (int)std::ceil(Dist(a, p) / 8)); for (int j = 1; j <= k; j++) s.push_back(a + (p - a) * ((double)j / k));
        }
        // where it runs along a road that is there already (drawn over the sticks), it IS that road
        size_t m = s.size(); if (m < 2) continue;
        std::vector<char> same(m - 1, 0); auto other = [&](int e) { return n.edges[e].road != (int)r && !(n.edges[e].road >= 0 && roads[n.edges[e].road].exact); };   // (nor onto an exact one)
        for (size_t i = 0; i + 1 < m; i++) {
            int e, e2; V2 q; if (roads[r].exact || M.Nearest((s[i] + s[i + 1]) * 0.5, e, q, other) > 4) continue;
            V2 d = Unit(s[i + 1] - s[i]), de = Unit(n.nodes[n.edges[e].b].p - n.nodes[n.edges[e].a].p);
            if (std::fabs(Dot(d, de)) > 0.8 && M.Nearest(s[i], e2, q, other) < 4.5 && M.Nearest(s[i + 1], e2, q, other) < 4.5) same[i] = 1;
        }
        for (size_t i = 0; i + 1 < m; i++) {
            if (same[i]) continue;
            auto node = [&](size_t k, bool joins) { if (joins) { int e; V2 q; if (M.Nearest(s[k], e, q, other) < 4.5) return M.Split(e, q); } return M.NodeAt(s[k]); };
            int a = node(i, i > 0 && same[i - 1]), b = node(i + 1, i + 2 < m && same[i + 1]);
            M.Add(a, b, (int)r, roads[r].lanes);
        }
    }
    // roads that cross meet there
    for (size_t i = 0; i < n.edges.size(); i++) for (size_t j = i + 1; j < n.edges.size(); j++) {
        Net::Edge A = n.edges[i], B = n.edges[j]; if (A.a == B.a || A.a == B.b || A.b == B.a || A.b == B.b) continue;
        V2 p = n.nodes[A.a].p, u = n.nodes[A.b].p - p, q = n.nodes[B.a].p, v = n.nodes[B.b].p - q; double c = u.x * v.z - u.z * v.x; if (std::fabs(c) < 1e-9) continue;
        double s = ((q - p).x * v.z - (q - p).z * v.x) / c, t = ((q - p).x * u.z - (q - p).z * u.x) / c; if (s < 0 || s > 1 || t < 0 || t > 1) continue;
        int x = M.Split((int)i, p + u * s), y = M.Split((int)j, p + u * s); if (x != y) M.Add(x, y, -1, 1);
    }
    // what nothing can drive is no road (a line of sticks across a pit)
    if (g) for (int e = (int)n.edges.size() - 1; e >= 0; e--) {
        V2 a = n.nodes[n.edges[e].a].p, b = n.nodes[n.edges[e].b].p; if (g->Line(a, b, true)) continue;
        n.dropped.push_back({a, b}); if (n.edges[e].road >= 0) n.info[n.edges[e].road].bad += n.edges[e].len;
        M.Cut(e);
    }
    // a road's end close to another road joins it
    size_t nodes0 = n.nodes.size(); double reach = g ? 12 : 8;
    for (size_t i = 0; i < nodes0; i++) {
        if (n.nodes[i].edges.size() != 1) continue;
        V2 p = n.nodes[i].p; std::vector<double> far = M.Far((int)i, 40); int e; V2 q;
        double d = M.Nearest(p, e, q, [&](int x) { return std::min(far[n.edges[x].a], far[n.edges[x].b]) > 30; });
        if (d > reach || (g && !g->Line(p, q, true))) continue;
        int to = M.Split(e, q); if (to != (int)i) M.Link((int)i, to, {});
    }
    if (g && !n.edges.empty()) {
        // pieces that are still apart: the shortest drivable way between them
        std::vector<int> up(n.nodes.size()); std::iota(up.begin(), up.end(), 0);
        auto root = [&](int i) { while (up[i] != i) i = up[i] = up[up[i]]; return i; };
        for (auto& e : n.edges) up[root(e.a)] = root(e.b);
        std::vector<V2> src; std::vector<int> id; for (size_t i = 0; i < n.nodes.size(); i++) if (!n.nodes[i].edges.empty()) { src.push_back(n.nodes[i].p); id.push_back((int)i); }
        Field f(*g); f.Run(src);
        struct Meet { double c; int u, v; }; std::map<std::pair<int, int>, Meet> meet;
        static const int NX[4] = {1, 0, 1, -1}, NZ[4] = {0, 1, 1, 1};
        for (int z = 0; z < f.h; z++) for (int x = 0; x < f.w; x++) for (int s = 0; s < 4; s++) {
            int nx = x + NX[s], nz = z + NZ[s]; if (nx < 0 || nx >= f.w || nz >= f.h) continue;
            int i = z * f.w + x, j = nz * f.w + nx; if (f.src[i] < 0 || f.src[j] < 0) continue;
            int a = root(id[f.src[i]]), b = root(id[f.src[j]]); if (a == b) continue;
            double m = f.Mul((f.P(i) + f.P(j)) * 0.5, Unit(f.P(j) - f.P(i))); if (m < 0) continue;
            double c = f.d[i] + f.d[j] + m * Dist(f.P(i), f.P(j)); auto key = std::make_pair(std::min(a, b), std::max(a, b)); auto it = meet.find(key);
            if (it == meet.end() || c < it->second.c) meet[key] = Meet{c, i, j};
        }
        std::vector<Meet> ms; for (auto& kv : meet) ms.push_back(kv.second);
        std::sort(ms.begin(), ms.end(), [](const Meet& a, const Meet& b) { return a.c < b.c; });
        for (auto& m : ms) {
            int a = id[f.src[m.u]], b = id[f.src[m.v]]; if (root(a) == root(b)) continue;
            std::vector<V2> p = f.Back(m.u), q = f.Back(m.v); std::reverse(p.begin(), p.end()); p.insert(p.end(), q.begin(), q.end());
            double L = 0; for (size_t i = 1; i < p.size(); i++) L += Dist(p[i - 1], p[i]);
            if (L > 300) continue;
            p.front() = n.nodes[a].p; p.back() = n.nodes[b].p; up[root(a)] = root(b); p = f.Pull(p); M.Link(a, b, std::vector<V2>(p.begin() + 1, p.end() - 1));
        }
        // a dead end with another road a short way off, but a long way round
        size_t k = n.nodes.size(); const double MAXC = 60 * OFF * 1.6;
        for (size_t i = 0; i < k; i++) {
            if (n.nodes[i].edges.size() != 1) continue;
            std::vector<double> far = M.Far((int)i, 1e9); Field s(*g); s.Run({n.nodes[i].p}, MAXC); double best = DBL_MAX; int to = -1;
            for (size_t j = 0; j < n.nodes.size(); j++) {
                if (j == i || n.nodes[j].edges.empty() || Dist(n.nodes[i].p, n.nodes[j].p) > 60) continue;
                double c = s.d[s.I(n.nodes[j].p)]; if (c > MAXC || far[j] < 5 * c / OFF + 60) continue;
                if (c < best) { best = c; to = (int)j; }
            }
            if (to < 0) continue;
            std::vector<V2> p = s.Back(s.I(n.nodes[to].p)); std::reverse(p.begin(), p.end()); if (p.size() < 2) continue;
            p.front() = n.nodes[i].p; p.back() = n.nodes[to].p; p = s.Pull(p);
            M.Link((int)i, to, std::vector<V2>(p.begin() + 1, p.end() - 1));
        }
    }
    // a passing place marked by hand: two lanes there, whatever the ground looks like
    for (auto& e : n.edges) { if (e.road < 0) continue; V2 mid = (n.nodes[e.a].p + n.nodes[e.b].p) * 0.5; for (V2 q : marks) if (Dist(mid, q) < BAY_MARK) e.lanes = 2; }
    if (g) Bays(n, *g);
    // lanes: where the ground is level and wide two trucks can pass, if such a stretch is long enough to wait in
    for (auto& e : n.edges) {
        V2 a = n.nodes[e.a].p, b = n.nodes[e.b].p; e.oneLane = e.lanes == 1 || (e.lanes == 0 && !(g && Wide(*g, a, b)));
        double c = e.len; if (g && !g->Line(a, b, true, &c)) c = e.len * OFF * 1.5;
        e.cost = e.road < 0 ? c * 1.3 : c;
    }
    if (g) {
        std::vector<char> seen(n.edges.size(), 0);
        for (size_t e0 = 0; e0 < n.edges.size(); e0++) {
            if (seen[e0] || n.edges[e0].oneLane) continue;
            std::vector<int> run{(int)e0}; seen[e0] = 1; double L = 0; bool autos = true;
            for (size_t k = 0; k < run.size(); k++) {
                Net::Edge E = n.edges[run[k]]; L += E.len; if (E.lanes != 0) autos = false;
                for (int nd : {E.a, E.b}) if (n.nodes[nd].edges.size() == 2) for (int x : n.nodes[nd].edges) if (!seen[x] && !n.edges[x].oneLane) { seen[x] = 1; run.push_back(x); }
            }
            if (autos && L < BAY) for (int e : run) n.edges[e].oneLane = true;
        }
    }
    // one-lane sections (see board_route.cpp)
    for (size_t e0 = 0; e0 < n.edges.size(); e0++) {
        if (!n.edges[e0].oneLane || n.edges[e0].sec >= 0) continue;
        int sec = n.nSec++; n.secEnds.emplace_back(); std::vector<int> stack{(int)e0}; n.edges[e0].sec = sec;
        while (!stack.empty()) {
            int e = stack.back(); stack.pop_back();
            for (int nd : {n.edges[e].a, n.edges[e].b}) {
                const auto& N = n.nodes[nd]; int o = N.edges.size() == 2 ? (N.edges[0] == e ? N.edges[1] : N.edges[0]) : -1; auto& ends = n.secEnds[sec];
                if (o >= 0 && n.edges[o].oneLane) { if (n.edges[o].sec < 0) { n.edges[o].sec = sec; stack.push_back(o); } }
                else if (std::find(ends.begin(), ends.end(), nd) == ends.end()) ends.push_back(nd);
            }
        }
    }
    for (size_t r = 0; r < roads.size(); r++) {
        bool one = false, any = false;
        for (size_t i = 0; i + 1 < roads[r].pts.size(); i++) {
            int e; V2 q; double d = M.Nearest((roads[r].pts[i] + roads[r].pts[i + 1]) * 0.5, e, q, [](int) { return true; });
            int s = e >= 0 && d < 4.5 ? n.edges[e].sec : -1; n.info[r].secs.push_back(s); any = true; one = one || s >= 0;
        }
        n.info[r].oneLane = roads[r].lanes == 0 ? (one || !any) : roads[r].lanes == 1;
    }
    if (g) Hints(n, *g);
    if (g) {
        n.onRoad.assign(g->y.size(), 0); int R = (int)std::ceil(2.5 / g->step);
        for (auto& e : n.edges) {
            V2 a = n.nodes[e.a].p, b = n.nodes[e.b].p; int k = std::max(1, (int)std::ceil(e.len));
            for (int i = 0; i <= k; i++) {
                V2 p = a + (b - a) * ((double)i / k); if (!g->In(p, 4)) continue;
                int c = g->At(p); for (int z = -R; z <= R; z++) for (int x = -R; x <= R; x++) if (std::hypot(x, z) * g->step <= 2.5) n.onRoad[c + z * g->w + x] = 1;
            }
        }
    }
    return out;
}

bool NetStillGood(const Net& n, const CostGrid& g) {
    if (n.onRoad.size() != g.y.size()) return false;
    for (auto& e : n.edges) if (e.cost < e.len * OFF && !g.Line(n.nodes[e.a].p, n.nodes[e.b].p, true)) return false;
    for (auto& d : n.dropped) if (g.Line(d.first, d.second, true)) return false;
    return true;
}

// ---------------------------------------------------------------------------------------------------------------
// paths on the net
// spans: stretches of one section; the entry is the section's end it comes in by
void MakeSpans(Path& path, const Net& n) {
    path.spans.clear();
    // A route found over the ground often joins a one-lane road a little way along it, not at its end, and drives the first or
    // last metres of it as open ground. Those metres are the same narrow road: they belong to its section all the same, or a
    // truck would drive into that end of it unasked while another comes along it the other way.
    std::vector<int> added(path.pts.size(), 0);
    for (size_t i = 0; i + 1 < path.pts.size(); i++) {
        PathPt& a = path.pts[i]; const PathPt& b = path.pts[i + 1]; if (a.sec >= 0 || a.road) continue;
        double l = Dist(a.p, b.p); if (l < 0.05) continue; V2 d = (b.p - a.p) * (1 / l);
        int k = std::max(1, (int)std::ceil(l / 4)), sec = -1;
        for (int t = 0; t < k; t++) {
            V2 c = a.p + (b.p - a.p) * ((t + 0.5) / k); int here = -1; double best = 3.2;
            for (auto& E : n.edges) {
                if (!E.oneLane || E.sec < 0) continue; V2 x = n.nodes[E.a].p, y = n.nodes[E.b].p; double u = SegT(x, y, c);
                auto isEnd = [&](int nd) { const auto& e = n.secEnds[E.sec]; return std::find(e.begin(), e.end(), nd) != e.end(); };
                if ((u <= 0 && isEnd(E.a)) || (u >= 1 && isEnd(E.b))) continue;   // beyond the road's end: open ground
                double dd = Dist(c, x + (y - x) * u);
                if (dd < best && std::fabs(Dot(Unit(y - x), d)) > 0.8) { best = dd; here = E.sec; }
            }
            if (here < 0 || (sec >= 0 && here != sec)) { sec = -1; break; }
            sec = here;
        }
        if (sec >= 0) { a.sec = sec; added[i] = 1; }
    }
    // A way round something that stands on a one-lane road leaves it for the ground beside it and comes back onto it past that
    // (PlanForward's rejoin). Those metres are still in the narrow road: a truck there is in that section, not before it, and keeps
    // it; were the section cut in two there, the truck would look as if it waited to go in at an end and the road be given to
    // another coming the other way, nose to nose. A stretch off the road between two pieces of one section, beside it all along, is its
    for (size_t i = 0; i + 1 < path.pts.size(); i++) {
        const int sec = path.pts[i].sec; if (sec < 0 || path.pts[i + 1].sec >= 0) continue;
        size_t j = i + 1; while (j < path.pts.size() && path.pts[j].sec < 0) j++;
        if (j >= path.pts.size() || path.pts[j].sec != sec || path.pts[j].s - path.pts[i].s > 150) { i = j - 1; continue; }
        const auto& ends = n.secEnds[sec]; auto isEnd = [&](int nd) { return std::find(ends.begin(), ends.end(), nd) != ends.end(); };
        bool beside = true;
        for (size_t k = i + 1; k < j && beside; k++) {
            double best = 1e9;
            for (auto& E : n.edges) {
                if (E.sec != sec) continue; V2 x = n.nodes[E.a].p, y = n.nodes[E.b].p; double u = SegT(x, y, path.pts[k].p);
                if ((u <= 0 && isEnd(E.a)) || (u >= 1 && isEnd(E.b))) continue;   // beyond the road's end: open ground
                best = std::min(best, Dist(path.pts[k].p, x + (y - x) * u));
            }
            beside = best < 12;
        }
        if (beside) for (size_t k = i + 1; k < j; k++) { path.pts[k].sec = sec; added[k] = 1; }
        i = j - 1;
    }
    for (size_t i = 0; i + 1 < path.pts.size();) {
        int sec = path.pts[i].sec; if (sec < 0) { i++; continue; }
        size_t j = i; while (j + 1 < path.pts.size() && path.pts[j].sec == sec) j++;
        Span sp{sec, -1, path.pts[i].s, path.pts[j].s}; const auto& ends = n.secEnds[sec];
        auto isEnd = [&](int k) { return k >= 0 && std::find(ends.begin(), ends.end(), k) != ends.end(); };
        if (isEnd(path.pts[i].node)) sp.entry = path.pts[i].node;
        else if (isEnd(path.pts[j].node) && ends.size() == 2) sp.entry = ends[0] == path.pts[j].node ? ends[1] : ends[0];
        else sp.entry = -2;   // it starts and ends inside the section: it takes the whole section for itself
        if (sp.entry == -2 && ends.size() == 2 && (added[i] || added[j - 1])) {   // it comes on or goes off by an end after all, over the ground
            auto nearest = [&](V2 p, double& dd) { int e = -1; dd = 1e9; for (int x : ends) if (double q = Dist(n.nodes[x].p, p); q < dd) { dd = q; e = x; } return e; };
            double d0, d1; int e0 = nearest(path.pts[i].p, d0), e1 = nearest(path.pts[j].p, d1);
            if (d0 < 12 && !(e1 == e0 && d1 < d0)) sp.entry = e0;
            else if (d1 < 12) sp.entry = ends[0] == e1 ? ends[1] : ends[0];
        }
        path.spans.push_back(sp); i = j;
    }
}
bool Retag(Path& path, const Net& n, double fromS) {
    auto nodeAt = [&](V2 p) { for (size_t i = 0; i < n.nodes.size(); i++) if (!n.nodes[i].edges.empty() && Dist(n.nodes[i].p, p) < 0.6) return (int)i; return -1; };
    std::vector<PathPt> out;
    for (size_t i = 0; i < path.pts.size(); i++) {
        PathPt a = path.pts[i]; a.node = -1; a.sec = -1;
        if (!a.road || i + 1 >= path.pts.size()) { if (i && path.pts[i - 1].road) a.node = nodeAt(a.q); out.push_back(a); continue; }
        a.node = nodeAt(a.q); const PathPt& b = path.pts[i + 1];
        std::vector<std::pair<double, int>> mid;   // junctions that are new on this stretch
        for (size_t k = 0; k < n.nodes.size(); k++) {
            V2 x = n.nodes[k].p; if (n.nodes[k].edges.empty() || Dist(x, a.q) < 0.6 || Dist(x, b.q) < 0.6) continue;
            double t = SegT(a.q, b.q, x); if (Dist(a.q + (b.q - a.q) * t, x) < 0.6) mid.push_back({t, (int)k});
        }
        std::sort(mid.begin(), mid.end()); std::vector<PathPt> part{a};
        for (auto& m : mid) { PathPt c = a; c.p = a.p + (b.p - a.p) * m.first; c.q = a.q + (b.q - a.q) * m.first; c.s = a.s + (b.s - a.s) * m.first; c.node = m.second; part.push_back(c); }
        for (size_t k = 0; k < part.size(); k++) {
            V2 e = k + 1 < part.size() ? part[k + 1].q : b.q, c = (part[k].q + e) * 0.5; double best = 0.6; const Net::Edge* on = nullptr;
            for (auto& E : n.edges) { V2 x = n.nodes[E.a].p, y = n.nodes[E.b].p; double d = Dist(c, x + (y - x) * SegT(x, y, c)); if (d < best && std::fabs(Dot(Unit(y - x), Unit(e - part[k].q))) > 0.95) { best = d; on = &E; } }
            if (b.s >= fromS && (!on || on->oneLane == part[k].two)) return false;
            part[k].sec = on && on->oneLane ? on->sec : -1;
        }
        out.insert(out.end(), part.begin(), part.end());
    }
    path.pts.swap(out); MakeSpans(path, n); return true;
}

// ---------------------------------------------------------------------------------------------------------------
// a route
namespace {
struct Aim {                              // what a drive ends on: a line to come onto, its way, or a point
    std::vector<V2> pts; std::vector<double> s; double s0 = 0, s1 = 0; bool point = false;
    void Set(const std::vector<V2>& p) { pts = p; s.assign(p.size(), 0); for (size_t i = 1; i < p.size(); i++) s[i] = s[i - 1] + Dist(p[i - 1], p[i]); s0 = 0; s1 = s.empty() ? 0 : s.back(); }
    V2 At(double q) const { for (size_t i = 1; i < pts.size(); i++) if (q <= s[i]) return pts[i - 1] + (pts[i] - pts[i - 1]) * (s[i] > s[i - 1] ? Cl((q - s[i - 1]) / (s[i] - s[i - 1]), 0, 1) : 0); return pts.back(); }
    double Hit(V2 p, double h) const {    // on it here, going its way: where on it (metres), or < 0
        if (point) return Dist(p, pts[0]) < 1.6 ? 0 : -1;
        for (size_t i = 0; i + 1 < pts.size(); i++) {
            if (s[i + 1] < s0 || s[i] > s1) continue;
            double t = SegT(pts[i], pts[i + 1], p), q = s[i] + (s[i + 1] - s[i]) * t; if (q < s0 || q > s1) continue;
            if (Dist(p, pts[i] + (pts[i + 1] - pts[i]) * t) < 0.8 && std::fabs(Wrap(HeadingOf(pts[i + 1] - pts[i]) - h)) < 14 * DEG) return q;
        }
        return -1;
    }
};
// a drive a machine can really make: arcs no tighter than it steers, from a pose onto the aim
struct Drive { bool ok = false; std::vector<V2> pts; double hit = 0, endH = 0, cost = 0; };
Drive Arcs(const Field& f, V2 from, double h0, double R, const Aim& aim, int budget) {
    Drive out; double at0 = aim.Hit(from, h0); if (at0 >= 0) { out.ok = true; out.hit = at0; out.pts = {from}; out.endH = h0; return out; }
    std::vector<V2> src; if (aim.point) src = aim.pts; else for (double s = aim.s0; s <= aim.s1 + 0.01; s += 2) src.push_back(aim.At(s));
    Field to(f); to.rev = !f.rev; to.Run(src, DBL_MAX, to.I(from)); float h00 = to.d[to.I(from)]; if (h00 >= FLT_MAX) return out;
    to.Run(src, h00 * 1.6 + 250);
    constexpr int H = 24; constexpr double DS = 2.5; struct N { V2 p; float h, g; int up; signed char k; }; std::vector<N> ns; ns.reserve(60000);
    std::vector<float> best((size_t)f.w * f.h * H, FLT_MAX); using Q = std::pair<float, int>; std::priority_queue<Q, std::vector<Q>, std::greater<Q>> q;
    auto key = [&](V2 p, double h) { int b = (int)std::floor((h / (2 * PI) + 1) * H + 0.5) % H; return (size_t)f.I(p) * H + b; };
    h0 = Wrap(h0); ns.push_back({from, (float)h0, 0, -1, 0}); best[key(from, h0)] = 0; q.push({h00, 0}); int found = -1, looked = 0;
    while (!q.empty()) {
        int i = q.top().second; q.pop(); N c = ns[i]; if (c.g > best[key(c.p, c.h)] + 1e-3) continue;
        if (++looked > budget) break;
        double hit = aim.Hit(c.p, c.h); if (hit >= 0) { found = i; out.hit = hit; break; }
        for (int k = -2; k <= 2; k++) {
            double turn = k * 0.5 * DS / R, h = c.h + turn; V2 mid = c.p + Dir(c.h + turn * 0.25) * (DS / 2), e = c.p + Dir(c.h + turn * 0.5) * DS;
            double m1 = f.Mul(mid, Dir(c.h + turn * 0.5)); if (m1 < 0) continue;
            double m2 = f.Mul(e, Dir(h)); if (m2 < 0) continue;
            float hh = to.d[to.I(e)]; if (hh >= FLT_MAX) continue;
            h = Wrap(h); float g = c.g + (float)(DS * (0.5 * (m1 + m2) + 0.5 * std::abs(k) + 0.4 * std::abs(k - c.k))); size_t b = key(e, h); if (g >= best[b] - 1e-3) continue;
            best[b] = g; ns.push_back({e, (float)h, g, i, (signed char)k}); q.push({g + hh, (int)ns.size() - 1});
        }
    }
    if (found < 0) return out;
    out.ok = true; out.endH = ns[found].h; out.cost = ns[found].g;
    for (int i = found; i >= 0; i = ns[i].up) { out.pts.push_back(ns[i].p); if (ns[i].up >= 0) { const N& u = ns[ns[i].up]; out.pts.push_back(u.p + Dir(u.h + ns[i].k * 0.5 * DS / R * 0.25) * (DS / 2)); } }
    std::reverse(out.pts.begin(), out.pts.end()); return out;
}
}  // namespace

// what stands about, on the field's squares: dearer within `second`, not at all within `hard` (when the field is hard). A square
// counts by its middle, so one given a hard distance of its own is marked a little wider: no point of the square comes nearer
static void MarkAvoid(Field& f, const RouteAsk& q, std::vector<uint8_t>& extra) {
    extra.assign((size_t)f.w * f.h, 0);
    for (auto& a : q.avoid) {
        double h = a.Hard() + (a.hard >= 0 ? 0.7 : 0), far = std::max(a.second, h); int r = (int)std::ceil(far / f.cell), c = f.I(a.first), cx = c % f.w, cz = c / f.w;
        for (int z = std::max(0, cz - r); z <= std::min(f.h - 1, cz + r); z++) for (int x = std::max(0, cx - r); x <= std::min(f.w - 1, cx + r); x++) {
            double d = Dist(f.P(z * f.w + x), a.first); uint8_t& e = extra[(size_t)z * f.w + x]; if (d < far) e = std::max<uint8_t>(e, d < h ? 255 : 12); }
    }
    f.extra = &extra;
}
// where along a road line something stands so close that it cannot be driven past on it (hard distances only): from, to; -1 none
static bool Blocked(const RouteAsk& q, V2 p) { for (auto& a : q.avoid) if (a.Hard() > 0 && Dist(p, a.first) < a.Hard()) return true; return false; }
// The line over rough ground: where a stretch has a pothole or a rut under a wheel track and there is room beside it (the
// rest of its own lane on two lanes, a verge that carries it, open ground), the line moves over by up to 1.2 m for it,
// so the wheels go either side of the hole or past it; in over 8 m, held until the back wheels are past, out over 8 m.
static void RideLine(Path& P, const CostGrid& g, const Net& n, const RouteAsk& q, double runIn) {
    double L = P.Length(), from = 12, to = L - std::max(12.0, runIn + 4); if (to - from < 4 || P.pts.size() < 2) return;
    Load load = q.loaded ? Load::Full : Load::Empty; const double A = q.loaded ? 2.4 : 5.0, RAMP = 8;
    auto seg = [&](double s) { size_t k = 0; while (k + 2 < P.pts.size() && P.pts[k + 1].s <= s) k++; return k; };
    auto frame = [&](double s, V2& c, V2& u, V2& r) { c = P.At(s); u = Unit(P.At(s + 1) - P.At(s - 1)); r = {-u.z, u.x}; };
    auto lineQ = [&](size_t k, double s) { const PathPt &a = P.pts[k], &b = P.pts[k + 1]; double t = b.s > a.s ? Cl((s - a.s) / (b.s - a.s), 0, 1) : 0; return a.q + (b.q - a.q) * t; };
    auto room = [&](double s, double o) {   // the truck's body has ground to stand on with its middle o m right of the line
        V2 c, u, r; frame(s, c, u, r); size_t k = seg(s); const PathPt& a = P.pts[k];
        if (a.road && a.two && Dot(c - lineQ(k, s), r) + o < 1.3) return false;   // not over the middle of a two-lane road
        for (double e : {o - 1.5, o, o + 1.5}) { V2 x = c + r * e; bool rd = !n.onRoad.empty() && g.In(x, 1) && n.onRoad[g.At(x)]; if (g.Mul(x, u, rd, load) < 0) return false; }
        return true;
    };
    auto jolt = [&](double s, double o) { V2 c, u, r; frame(s, c, u, r); return RideJolt(g, c, u, o); };
    auto bad = [&](double j) { return j - 0.04 > A / (TOP * TOP); };
    // the stretches where the line as it is jolts: runs of rough metres, joined when they are close
    std::vector<std::pair<double, double>> runs;
    for (double s = from; s <= to; s += 1) if (bad(jolt(s, 0))) { if (!runs.empty() && s - runs.back().second < 2 * RAMP + 8) runs.back().second = s; else runs.push_back({s, s}); }
    struct Shift { double a, b, o; }; std::vector<Shift> shifts;   // held at o from a to b
    for (auto& rn : runs) {
        double a = rn.first - 2, b = rn.second + 6; if (a - RAMP < from - 4 || b + RAMP > to) continue;
        double worst0 = 0; for (double s = rn.first - 1; s <= rn.second + 1; s += 0.5) worst0 = std::max(worst0, jolt(s, 0));
        double bestO = 0, best = worst0;
        for (double o : {0.4, -0.4, 0.8, -0.8, 1.2, -1.2}) {
            if (double w0 = q.wander * q.wanderMax; w0 * o > 0 && std::fabs(w0 + o) > 1.2 + 1e-9) continue;   // with this trip's wander (Net's line already has it): 1.2 m to one side in all
            double w = 0; for (double s = rn.first - 1; s <= rn.second + 1 && w < best; s += 0.5) w = std::max(w, jolt(s, o)); if (w + 0.02 * std::fabs(o) >= best + 0.02 * std::fabs(bestO)) continue;
            bool ok = true; for (double s = a - RAMP; ok && s <= b + RAMP; s += 1) ok = room(s, s < a ? o * (s - a + RAMP) / RAMP : s > b ? o * (b + RAMP - s) / RAMP : o);
            if (ok) { best = w; bestO = o; }
        }
        if (bestO != 0 && RideSpeed(best, q.loaded) > RideSpeed(worst0, q.loaded) + 0.5) shifts.push_back({a, b, bestO});
    }
    if (shifts.empty()) return;
    auto off = [&](double s) { for (auto& h : shifts) { if (s < h.a - RAMP || s > h.b + RAMP) continue; return s < h.a ? h.o * (s - h.a + RAMP) / RAMP : s > h.b ? h.o * (h.b + RAMP - s) / RAMP : h.o; } return 0.0; };
    // the points as they were, moved over, and more of them where the line moves
    std::vector<PathPt> out; const double off0 = P.sOffRoad;
    auto put = [&](PathPt t, double s) { V2 c, u, r; frame(s, c, u, r); t.p = t.p + r * off(s); out.push_back(t); };
    for (size_t i = 0; i < P.pts.size(); i++) {
        const PathPt& a = P.pts[i]; put(a, a.s); if (i + 1 >= P.pts.size()) break;
        const PathPt& b = P.pts[i + 1];
        for (auto& h : shifts) for (double s = h.a - RAMP; s <= h.b + RAMP + 1e-6; s += 2) {
            if (s <= a.s + 0.4 || s >= b.s - 0.4) continue;
            PathPt m = a; m.p = P.At(s); m.q = lineQ(i, s); m.node = -1; m.v = 99; m.s = s; put(m, s);
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const PathPt& x, const PathPt& y) { return x.s < y.s; });
    double s = 0; for (size_t i = 0; i < out.size(); i++) { if (i) s += Dist(out[i - 1].p, out[i].p); if (off0 >= 0 && out[i].s == off0) P.sOffRoad = s; out[i].s = s; }
    P.pts.swap(out);
}
// how fast over the ground under the wheels, along the line it drives
static void RideCaps(Path& P, const CostGrid& g, bool loaded) {
    P.ride.clear(); double L = P.Length();
    for (double s = 0; s <= L; s += 1) {
        double v = 99;
        for (double t = s; t < s + 1 && t <= L; t += 0.25) { V2 u = Unit(P.At(t + 1) - P.At(t - 1)); v = std::min(v, RideSpeed(RideJolt(g, P.At(t), u), loaded)); }
        if (v < TOP + 2) P.ride.push_back({s, std::max(1.5, v)});
    }
}

static RouteAnswer PlanForward(const RouteAsk& q, const Net& n, const CostGrid& g) {
    double t0 = NowMs(); RouteAnswer A; A.name = q.name; A.id = q.id;
    auto done = [&](const char* why) { A.why = why; A.ok = !why[0]; A.ms = NowMs() - t0; return A; };
    if (!g.In(q.from, 5)) return done("it stands at the edge of the site, off the map");
    if (!g.In(q.to, 5)) return done("that point is at the edge of the site, off the map");
    Field f(g); f.road = &n.onRoad; f.load = q.loaded ? Load::Full : Load::Empty; f.soft = {{q.from, 7}, {q.to, 5}}; std::vector<uint8_t> extra;
    if (!q.avoid.empty()) { MarkAvoid(f, q, extra); f.hard = q.hard; }
    // the run-in: the last metres straight, the way the place faces
    Aim in; double run = 0;
    if (q.hasH) {
        for (double L : {14.0, 9.0, 6.0}) { bool ok = true; for (double s = 0; s <= L; s += 1) if (f.Mul(q.to - Dir(q.toH) * s, Dir(q.toH)) < 0) ok = false; if (ok) { run = L; break; } }
        if (run == 0) return done("there is no room to drive into that place the way it faces: turn it or move it");
        in.Set({q.to - Dir(q.toH) * run, q.to}); in.s1 = std::max(2.0, run - 5);
    } else { in.Set({q.to}); in.point = true; }
    V2 goalAt = q.to - Dir(q.toH) * run;
    Field S(f), G(f); G.rev = true; S.Run({q.from}); G.Run({goalAt}); float toGoal = S.d[S.I(goalAt)];
    if (toGoal >= FLT_MAX) return done("there is no way there it could drive: water, cliffs or trees are in the way");
    double direct = toGoal;

    // over the net: from where it can join it to where it leaves it; the state is a stretch and the way along it
    int E2 = (int)n.edges.size() * 2; std::vector<double> d(E2, DBL_MAX); std::vector<int> prev(E2, -1); using Q = std::pair<double, int>; std::priority_queue<Q, std::vector<Q>, std::greater<Q>> pq;
    auto tail = [&](int x) { return x & 1 ? n.edges[x / 2].b : n.edges[x / 2].a; }; auto head = [&](int x) { return x & 1 ? n.edges[x / 2].a : n.edges[x / 2].b; };
    auto way = [&](int x) { return HeadingOf(n.nodes[head(x)].p - n.nodes[tail(x)].p); };
    // a rough stretch costs the time it takes slowed down for it: as if it were that much longer (what the line can miss of it, beside it, not counted)
    auto rideCost = [&](V2 a, V2 b, double lane) {
        double L = Dist(a, b); if (L < 1) return 0.0; V2 u = Unit(b - a), r{-u.z, u.x}; int k = (int)L; std::vector<double> v(k + 1, TOP);
        for (int i = 0; i <= k; i++) {
            V2 p = a + u * (i + 0.5 * (L - k)); double j = RideJolt(g, p, u, lane);
            if (RideSpeed(j, q.loaded) < TOP) for (double o : {-1.2, -0.6, 0.6, 1.2}) {
                if (lane > 0 && lane + o < 1.3) continue; bool ok = true; for (double e : {-1.5, 1.5}) ok = ok && g.Mul(p + r * (lane + o + e), u, true) >= 0;
                if (ok) j = std::min(j, RideJolt(g, p, u, lane + o)); }
            v[i] = std::min(TOP, RideSpeed(j, q.loaded));
        }
        double c = 0; for (int i = 0; i <= k; i++) { double w = TOP; for (int d = std::max(0, i - 6); d <= std::min(k, i + 6); d++) w = std::min(w, v[d]); c += TOP / w - 1; }
        return c * L / (k + 1);
    };
    std::vector<double> ec(E2);   // each stretch both ways: up it loaded is not what down it empty is
    for (int x = 0; x < E2; x++) {
        const Net::Edge& e = n.edges[x / 2]; V2 a = n.nodes[tail(x)].p, b = n.nodes[head(x)].p; double c;
        if (!g.Line(a, b, true, &c, q.loaded ? Load::Full : Load::Empty)) c = e.len * OFF * 1.5; else c += rideCost(a, b, e.oneLane ? 0 : q.laneOffset);
        ec[x] = e.road < 0 ? c * 1.3 : c; int near = 0; for (auto& v : q.avoid) if (Dist(v.first, a + (b - a) * SegT(a, b, v.first)) < std::max(3.5, v.Hard())) near++;
        ec[x] += 150 * std::min(near, 3);   // (a body is many points: as dear as a few)
    }
    // who comes the other way on a one-lane stretch (RouteAsk::flow): what it would wait for them there, spread over the stretch
    std::vector<double> pen(E2, 0.0); std::vector<std::string> penWho(E2); bool anyPen = false;
    if (!q.flow.empty() && q.flowWeight > 0) {
        std::vector<double> secLen(std::max(0, n.nSec), 0.0); for (auto& e : n.edges) if (e.oneLane && e.sec >= 0 && e.sec < n.nSec) secLen[e.sec] += e.len;
        for (int x = 0; x < E2; x++) {
            const Net::Edge& e = n.edges[x / 2]; if (!e.oneLane || e.sec < 0 || e.sec >= n.nSec || e.len < 0.5) continue;
            V2 a = n.nodes[tail(x)].p, b = n.nodes[head(x)].p, u = Unit(b - a), mid = (a + b) * 0.5; const double L = std::max(e.len, secLen[e.sec]);
            const double mine = std::max(0.0, Dist(q.from, mid) - 0.5 * L);   // (about how far it is from the stretch's nearer end)
            std::vector<std::pair<int, double>> w;   // per truck, the longest it would wait
            for (auto& fl : q.flow) {
                if (Dot(fl.d, u) > -0.5 || Dist(fl.p, a + (b - a) * SegT(a, b, fl.p)) > 5) continue;
                if (mine < fl.start - 15) continue;   // this one is on it first: that one waits
                const double wait = fl.clear - mine; if (wait <= 0) continue;
                bool had = false; for (auto& k : w) if (k.first == fl.who) { k.second = std::max(k.second, wait); had = true; }
                if (!had) { w.push_back({fl.who, wait}); if (penWho[x].empty()) penWho[x] = fl.name; }
            }
            std::sort(w.begin(), w.end(), [](auto& A, auto& B) { return A.second > B.second; });
            double sum = 0; for (size_t k = 0; k < w.size() && k < 3; k++) sum += w[k].second * (k ? 0.5 : 1.0);   // (those behind the first come through with it)
            pen[x] = q.flowWeight * std::min(sum, 600.0) * e.len / L; if (pen[x] > 0) anyPen = true;
        }
    }
    double via = DBL_MAX; int last = -1;
    auto search = [&](bool traffic) {
        std::fill(d.begin(), d.end(), DBL_MAX); std::fill(prev.begin(), prev.end(), -1);
        auto cost = [&](int x) { return ec[x] + (traffic ? pen[x] : 0.0); };
        for (int x = 0; x < E2; x++) {
            V2 p = n.nodes[tail(x)].p; double c = S.d[S.I(p)]; if (c >= FLT_MAX) continue;
            if (Dist(p, q.from) > 3 && std::fabs(Wrap(HeadingOf(p - q.from) - q.h)) > 100 * DEG) c += 30;
            if (std::fabs(Wrap(way(x) - q.h)) > 100 * DEG && Dist(p, q.from) < 25) c += 25;
            c += cost(x); d[x] = c; pq.push({c, x});
        }
        while (!pq.empty()) {
            double c = pq.top().first; int x = pq.top().second; pq.pop(); if (c > d[x]) continue;
            int v = head(x);
            for (int e : n.nodes[v].edges) {
                int y = n.edges[e].a == v ? 2 * e : 2 * e + 1; double t = std::fabs(Wrap(way(y) - way(x))), nd = c + cost(y) + (e == x / 2 ? 60 : t > 100 * DEG ? 30 : 0);
                if (nd < d[y]) { d[y] = nd; prev[y] = x; pq.push({nd, y}); }
            }
        }
        via = DBL_MAX; last = -1;
        for (int x = 0; x < E2; x++) { double c = G.d[G.I(n.nodes[head(x)].p)]; if (d[x] == DBL_MAX || c >= FLT_MAX) continue; if (d[x] + c < via) { via = d[x] + c; last = x; } }
    };
    std::vector<int> plain;   // the cheapest way by road with nobody about: to say when it takes another
    if (anyPen) { search(false); for (int x = last; x >= 0; x = prev[x]) plain.push_back(x); }
    search(anyPen);
    std::vector<int> seq; for (int x = last; x >= 0; x = prev[x]) seq.push_back(x);
    std::reverse(seq.begin(), seq.end());
    if (anyPen) {   // (what it would wait is no reason to leave the roads: against the way over the open ground the road counts as it is)
        std::reverse(plain.begin(), plain.end());
        // Another road, or nothing: the way that keeps off the one-lane stretch must come onto the roads and leave them where the
        // cheapest one does, no more over the open ground than that. With one road only, the cheapest way to "keep off" it was to
        // come onto it further along, or leave it sooner, across the ground beside it: a loaded truck at a pit mouth and the one
        // waiting to load there then each stood in the other's way for good (lanelayouts: loadmouth, brokenbay)
        auto ground = [&](const std::vector<int>& w) { return w.empty() ? 0.0 : double(S.d[S.I(n.nodes[tail(w.front())].p)]) + double(G.d[G.I(n.nodes[head(w.back())].p)]); };
        if (plain != seq && (plain.empty() || seq.empty() || ground(seq) > ground(plain) + 10)) {
            search(false); seq.clear(); for (int x = last; x >= 0; x = prev[x]) seq.push_back(x); std::reverse(seq.begin(), seq.end());
        } else for (int x : seq) via -= pen[x];
        if (plain != seq && !plain.empty() && !seq.empty()) { std::string who; for (int x : plain) if (pen[x] > 0 && !penWho[x].empty()) { who = penWho[x]; break; } if (!who.empty()) A.traffic = "takes another road: " + who + " comes the other way on the one-lane road"; }
    }
    Aim road; if (!seq.empty()) { std::vector<V2> p{n.nodes[tail(seq[0])].p}; for (int x : seq) p.push_back(n.nodes[head(x)].p); road.Set(p); }
    bool onNet = last >= 0 && via < direct + 20 && road.s1 > 12;
    // something stands on the road ahead, too close to drive by on it: back onto the road only past it, round it over the ground beside
    // (no room there either: the same ask without hard distances keeps to the road, and the truck waits behind it)
    double rejoin = 0;
    if (onNet && q.hard && !q.avoid.empty()) {
        double from = 0, best = DBL_MAX, b0 = -1, b1 = -1;
        for (double s = 0; s <= road.s1; s += 1) { double d = Dist(road.At(s), q.from); if (d < best) { best = d; from = s; } }
        for (double s = from; s <= std::min(road.s1, from + 120); s += 1) {
            size_t i = 1; while (i + 1 < road.s.size() && road.s[i] < s) i++;   // (the stretch it is on, and how wide that is)
            V2 dir = Unit(road.At(s + 1) - road.At(s - 1)), p = road.At(s) + V2{-dir.z, dir.x} * (n.edges[seq[i - 1] / 2].oneLane ? 0 : q.laneOffset);
            if (Blocked(q, p)) { if (b0 < 0) b0 = s; b1 = s; } else if (b0 >= 0 && s > b1 + 8) break;
        }
        if (b0 >= 0) { rejoin = b1 + 6; if (rejoin > road.s1 - 4) onNet = false; }
    }

    Drive on, off; double back = 0, leave = 0, L = road.s1;
    // first as it stands; when there is no room to turn, back up a little first, straight
    // (a short sharp lip behind its back wheels can hold it, and the slopes above are too smooth to show one: only over it when there is no other way)
    auto lip = [&](double b) {
        for (double s = q.wb + 1; s <= b + q.wb + 1; s += 0.5) for (double w : {-1.4, 1.4}) {
            V2 p = q.from - Dir(q.h) * s + Left(q.h) * w; if (!g.In(p, 3)) return true; if (g.y[g.At(p - Dir(q.h))] - g.y[g.At(p)] > 0.6) return true; }
        return false; };
    for (bool over : {false, true}) for (double b : {0.0, 4.0, 8.0, 12.0, 18.0, 26.0, 34.0}) {
        if (on.ok) break; if (over != (b > 0 && lip(b))) continue;
        if (b > 0) { if (!q.canBack || q.noBackStraight) break; bool ok = true; for (double s = 0; s <= b + 8; s += 1) if (f.Mul(q.from - Dir(q.h) * s, Dir(q.h)) < 0) ok = false; if (!ok) break; }
        V2 p0 = q.from - Dir(q.h) * b; back = b; bool net = onNet;
        if (net) { road.s0 = rejoin; road.s1 = std::min(L, std::max(70.0, rejoin + 45)); on = Arcs(f, p0, q.h, q.radius, road, rejoin > 0 ? 150000 : 60000); }
        if (!net || !on.ok) { net = false; on = Arcs(f, p0, q.h, q.radius, in, 250000); }
        if (on.ok) { onNet = net; break; }
    }
    if (!on.ok) return done("it has no room to turn round where it stands: drive it out a few metres yourself");
    if (onNet) {
        // where to leave the road: not the first place that can be done from but the cheapest, the road still to drive counted
        bool ok = false; double best = DBL_MAX, at = L; int good = 0;
        for (double b : {0.0, 8.0, 16.0, 28.0, 45.0, 70.0}) {
            double lv = L - b; if (lv < on.hit + 3) break;
            double h = HeadingOf(road.At(lv) - road.At(std::max(0.0, lv - 3))); Drive o = Arcs(f, road.At(lv), h, q.radius, in, 120000); if (!o.ok) continue;
            double c = o.cost - 1.3 * b; if (c < best) { best = c; at = lv; off = std::move(o); ok = true; }
            if (++good >= 4) break;
        }
        leave = at;
        if (!ok) {
            off = Arcs(f, on.pts.back(), on.endH, q.radius, in, 250000); if (!off.ok) return done("it cannot turn into that place the way it faces: turn it or move it");
            on.pts.insert(on.pts.end(), off.pts.begin() + 1, off.pts.end()); on.hit = off.hit; onNet = false;
        }
    }
    // put it together: arcs, the roads, arcs, the run-in
    struct Raw { V2 p; bool road = false, two = false; int sec = -1, node = -1; }; std::vector<Raw> raw; size_t offIdx = 0; Path& P = A.path;
    auto leg = [&](const std::vector<V2>& p, size_t from) { for (size_t i = from; i < p.size(); i++) { Raw r; r.p = p[i]; raw.push_back(r); } };
    leg(on.pts, 0);
    if (onNet) {
        double s = on.hit + std::min(2.5, (leave - on.hit) / 2), at = 0;
        for (size_t i = 0; i < seq.size(); i++) {
            const Net::Edge& e = n.edges[seq[i] / 2]; double a = at, b = road.s[i + 1]; at = b; if (b <= s + 1e-6 || a >= leave - 1e-6) continue;
            Raw r; r.road = true; r.two = !e.oneLane; r.sec = e.oneLane ? e.sec : -1; r.p = road.At(std::max(a, s)); r.node = a >= s - 0.5 ? tail(seq[i]) : -1; raw.push_back(r);
        }
        Raw r; r.p = road.At(leave); r.node = leave > L - 0.5 ? head(seq.back()) : -1; raw.push_back(r); offIdx = raw.size() - 1;
        leg(off.pts, 1);
    }
    double hit = onNet ? off.hit : on.hit; Raw end; end.p = q.to;
    if (q.hasH) { double s = hit + std::min(2.0, (run - hit) / 2); if (run - s > 4) { Raw r; r.p = in.At((s + run) / 2); raw.push_back(r); } raw.push_back(end); }
    else if (V2 d = q.to - raw.back().p; Len(d) > 0.3 && std::fabs(Wrap(HeadingOf(d) - (onNet ? off.endH : on.endH))) < 25 * DEG) raw.push_back(end);   // (not for a last turn on the spot)
    // keep right: on two lanes, and on long stretches of open ground where there is room, so trucks that meet can pass
    // Off the end of a one-lane road more so: trucks wait there for those who come out of it, and stand clear of their way
    if (onNet) {
        std::vector<Raw> d; size_t off2 = offIdx;
        for (size_t i = 0; i < raw.size(); i++) {
            if (i == offIdx) off2 = d.size();
            d.push_back(raw[i]); if (i + 1 == raw.size() || raw[i].road || (i + 2 == raw.size() && q.hasH)) continue;   // (the run-in stays one straight line)
            int k = (int)(Dist(raw[i].p, raw[i + 1].p) / 6); for (int j = 1; j <= k; j++) { Raw m; m.p = raw[i].p + (raw[i + 1].p - raw[i].p) * ((double)j / (k + 1)); d.push_back(m); }
        }
        raw.swap(d); offIdx = off2;
    }
    size_t N = raw.size(); std::vector<double> ss(N, 0), amt(N, 0); std::vector<V2> sh(N); for (size_t i = 1; i < N; i++) ss[i] = ss[i - 1] + Dist(raw[i - 1].p, raw[i].p);
    double m0 = -1e9, m1 = -1e9;   // where it goes onto a one-lane road, and comes off one
    for (size_t i = 0; i < N; i++) if (raw[i].sec >= 0) { if (m0 < 0) m0 = ss[i]; m1 = i + 1 < N ? ss[i + 1] : ss[i]; }
    for (size_t i = 0; i < N; i++) {
        V2 a = raw[i ? i - 1 : 0].p, b = raw[std::min(i + 1, N - 1)].p, dir = Unit(b - a); sh[i] = {-dir.z, dir.x}; bool l = raw[i].road && raw[i].two, pl = i && raw[i - 1].road && raw[i - 1].two; double w = 0;
        if (l || pl) w = l && pl ? 1 : 0.5; else if (!raw[i].road && !(i && raw[i - 1].road)) w = Cl((std::min(ss[i], ss.back() - ss[i]) - 18) / 12, 0, 1);
        for (double k = 0.25; w > 0 && k <= 1; k += 0.25) if (g.Mul(raw[i].p + sh[i] * (q.laneOffset * k), dir, l || pl) < 0 || Blocked(q, raw[i].p + sh[i] * (q.laneOffset * k))) w = 0;   // clear all the way across, not only at the far side (and of what stands there)
        amt[i] = w * q.laneOffset;
        if (w > 0 && !raw[i].road && ((m0 > 0 && ss[i] < m0 && ss[i] > m0 - 55) || (m1 > 0 && ss[i] > m1 && ss[i] < m1 + 55))) { double x = amt[i]; while (x < w * 3.5 && g.Mul(raw[i].p + sh[i] * (x + 0.5), dir, false) >= 0) x += 0.5; amt[i] = x; }
    }
    for (size_t i = 1; i < N; i++) amt[i] = std::min(amt[i], amt[i - 1] + 0.2 * std::max(1.0, Dist(raw[i].p, raw[i - 1].p)));
    for (size_t i = N - 1; i-- > 0;) amt[i] = std::min(amt[i], amt[i + 1] + 0.2 * std::max(1.0, Dist(raw[i].p, raw[i + 1].p)));
    // wander: each trip's line a little to one side of the last (q.wander, from WanderOf), so that the wheels do not all run in
    // the same two ruts. Only where there is room: the truck's body (1.4 m each side) and 0.6 m more on ground as good and about
    // as level as under the usual line; on a one-lane road that room on both sides, whichever way this trip goes. Never closer to
    // oncoming traffic than 0.3 m from the road's line, not within 25 m of the end (the place and its run-in are driven exactly),
    // not right at the start or near machines that stand about, and in and out at 6 cm a metre at most.
    if (q.wander != 0 && q.wanderMax > 0) {
        constexpr double HALF = 1.4, MARGIN = 0.6, RATE = 0.06;
        double sg = q.wander > 0 ? 1 : -1, u = std::min(1.0, std::fabs(q.wander)); std::vector<double> wv(N, 0);
        auto dirAt = [&](size_t i) { return Unit(raw[std::min(i + 1, N - 1)].p - raw[i ? i - 1 : 0].p); };
        auto rdAt = [&](size_t i) { return raw[i].road || (i && raw[i - 1].road); };
        auto body = [&](size_t i, double lat, double* tilt) {   // room for the body with its line `lat` right of the road's
            V2 a = raw[i].p + sh[i] * (lat - HALF - MARGIN), b = raw[i].p + sh[i] * (lat + HALF + MARGIN), d = dirAt(i);
            for (double k = 0; k <= 1.001; k += 0.25) if (g.Mul(a + (b - a) * k, d, rdAt(i)) < 0) return false;
            if (tilt) *tilt = std::fabs(g.Y(b) - g.Y(a));
            return true;
        };
        for (size_t i = 0; i < N; i++) {
            double e = Cl((ss[i] - 6) / 12, 0, 1) * Cl((ss.back() - ss[i] - 25) / 15, 0, 1); if (e <= 0) continue;
            bool near = false; for (auto& a : q.avoid) if (Dist(raw[i].p, a.first) < a.second + 3) near = true; if (near) continue;
            double most = q.wanderMax, t0 = 0, t = 0;
            if (sg < 0 && amt[i] > 0.3) most = std::min(most, std::max(0.0, amt[i] - HALF - 0.3));   // towards those who come the other way
            bool one = raw[i].sec >= 0 || (i && raw[i - 1].sec >= 0);
            if (one && !(body(i, amt[i] - q.wanderMax, nullptr) && body(i, amt[i] + q.wanderMax, nullptr))) continue;   // a narrow one-lane road: its one line
            if (!body(i, amt[i], &t0)) continue;
            for (double f : {1.0, 0.5}) { double w = u * most * e * f; if (w > 0.02 && body(i, amt[i] + sg * w, &t) && t <= t0 + 0.15) { wv[i] = w; break; } }
        }
        auto smooth = [&] {
            for (size_t i = 1; i < N; i++) wv[i] = std::min(wv[i], wv[i - 1] + RATE * Dist(raw[i].p, raw[i - 1].p));
            for (size_t i = N - 1; i-- > 0;) wv[i] = std::min(wv[i], wv[i + 1] + RATE * Dist(raw[i].p, raw[i + 1].p));
        };
        smooth();
        // and between the points: the body's sides on drivable ground all along, wherever the usual line's are
        for (int round = 0; round < 6; round++) {
            bool bad = false;
            for (size_t i = 0; i + 1 < N; i++) {
                if (wv[i] <= 0 && wv[i + 1] <= 0) continue;
                V2 a0 = raw[i].p + sh[i] * amt[i], b0 = raw[i + 1].p + sh[i + 1] * amt[i + 1], a1 = a0 + sh[i] * (sg * wv[i]), b1 = b0 + sh[i + 1] * (sg * wv[i + 1]);
                V2 d = Unit(b1 - a1), side{-d.z, d.x}; bool rd = rdAt(i + 1); int k = std::max(1, (int)std::ceil(Dist(a1, b1) / 2)); bool ok = true;
                for (int j = 0; j <= k && ok; j++) {
                    double f = (double)j / k; V2 p1 = a1 + (b1 - a1) * f, p0 = a0 + (b0 - a0) * f;
                    for (double o : {-HALF, HALF}) if (g.Mul(p1 + side * o, d, rd) < 0 && g.Mul(p0 + side * o, d, rd) >= 0) ok = false;
                }
                if (!ok) { wv[i] = wv[i + 1] = 0; bad = true; }
            }
            if (!bad) break;
            smooth();
        }
        for (size_t i = 0; i < N; i++) amt[i] += sg * wv[i];
    }
    double s = 0;
    for (size_t i = 0; i < N; i++) {
        PathPt t; t.q = raw[i].p; t.p = raw[i].p + sh[i] * amt[i]; t.sec = raw[i].sec; t.road = raw[i].road; t.two = raw[i].two; t.node = raw[i].node;
        if (!P.pts.empty() && Dist(P.pts.back().p, t.p) < 0.3) {
            PathPt& b = P.pts.back(); if (i + 1 == N) { b.p = t.p; break; }
            if (t.node >= 0) b.node = t.node;
            b.sec = t.sec; b.road = t.road; b.two = t.two; b.q = t.q; if (onNet && i == offIdx) P.sOffRoad = s;
            continue;
        }
        if (!P.pts.empty()) s += Dist(P.pts.back().p, t.p);
        t.s = s; P.pts.push_back(t); if (onNet && i == offIdx) P.sOffRoad = s;
    }
    // how fast: by the bend over 5 m, and at a walk where there is little room
    for (size_t i = 0; i < P.pts.size(); i++) {
        V2 a = P.At(P.pts[i].s - 5), b = P.pts[i].p, c = P.At(P.pts[i].s + 5); double k = P.pts[i].s > 4 && P.pts[i].s < s - 4 ? std::fabs(Wrap(HeadingOf(c - b) - HeadingOf(b - a))) / 5 : 0;
        P.pts[i].v = Cl(std::sqrt(1.7 / std::max(k, 1e-3)), 2, 99); /* (1.7 m/s2 across: 1.3 had the haulers at 2 to 4 m/s on a winding haul road, live 16 Dec) */ int j = g.At(b); if (g.In(b, 1) && (g.treeD[j] < 2.8 || g.ledgeD[j] < 2)) P.pts[i].v = std::min(P.pts[i].v, 2.5);
        if (!g.In(b, 1)) continue;
        // and by the ground: downhill so the brakes hold, leaning, over bumps, through the soft (not uphill: it needs its run)
        V2 u = Unit(c - a); double up = g.gx[j] * u.x + g.gz[j] * u.z, cr = std::fabs(g.gx[j] * u.z - g.gz[j] * u.x), ld = q.loaded ? 1 : 0.35;
        auto slow = [&](double over, double per) { if (over > 0) P.pts[i].v = std::min(P.pts[i].v, std::max(2.0, 7.5 - ld * per * over)); };
        slow(-up - 0.10, 22); slow(cr - 0.08, 28); slow(g.rough[j] - 0.12, 20); if (g.bog[j] > 0.5) P.pts[i].v = std::min(P.pts[i].v, q.loaded ? 3.0 : 4.0);
    }
    RideLine(P, g, n, q, q.hasH ? run : 0); RideCaps(P, g, q.loaded);
    P.planned = true; P.back = back; P.direct = !onNet; MakeSpans(P, n); return done("");
}

// How much a slope is to be shunned where a truck backs in: the line it reverses along and, most of all, where it stops and changes
// direction, its body standing on the ground there (along, and across worse: a truck that leans as it backs is what goes wrong).
// From a few % (5 along, 4 across) on; nothing refused, so where all of it slopes it still backs in, over the least of it
static double TiltOver(double along, double cross) { return std::max(0.0, std::fabs(along) - 0.05) + 2 * std::max(0.0, std::fabs(cross) - 0.04); }
static double LineTilt(const CostGrid& g, V2 p, double h) {   // a metre of the reverse line at p, heading h
    if (!g.In(p, 1)) return 0; int i = g.At(p); V2 d = Dir(h); return TiltOver(g.gx[i] * d.x + g.gz[i] * d.z, g.gx[i] * d.z - g.gz[i] * d.x);
}
static double PoseTilt(const CostGrid& g, V2 front, double h, double wb) {   // the body standing with its front axle at `front`, facing h
    V2 d = Dir(h), l = Left(h); double sx = 0, sz = 0, worst = 0; int k = 0;
    for (double s : {1.0, 0.0, -0.5 * wb, -wb, -wb - 2}) for (double w : {-1.2, 0.0, 1.2}) {
        V2 p = front + d * s + l * w; if (!g.In(p, 1)) continue; int i = g.At(p); sx += g.gx[i]; sz += g.gz[i]; k++;
        worst = std::max(worst, TiltOver(g.gx[i] * d.x + g.gz[i] * d.z, g.gx[i] * d.z - g.gz[i] * d.x));
    }
    if (!k) return 0; sx /= k; sz /= k; return TiltOver(sx * d.x + sz * d.z, sx * d.z - sz * d.x) + 0.3 * worst;   // how it stands, and the worst under a wheel
}
constexpr double LINE_TILT = 40, POSE_TILT = 1200;   // cost per metre (and at the stop) of 1 (100%) over: at 17% along some 5 a metre and 150 at the stop
// Backing in to a tip: searched from the place outwards, the way it would drive out of it: straight first (so that it comes in
// straight), then bends of any size either way, over ground that carries it. Where such a line starts well for the way it comes
// from, it drives there forwards and reverses along it. One change of direction, at most some 45 m of reversing. The straight at the
// end (OUT) is long enough for the truck to settle on the mark's line before it gets there: its wheelbase and some more for an
// articulated one, whose back half takes longer to come in line; where there is no room for that, the short one of old (7 m)
static RouteAnswer PlanBackInOut(const RouteAsk& q, const Net& n, const CostGrid& g, double OUT);
static RouteAnswer PlanBackIn(const RouteAsk& q, const Net& n, const CostGrid& g) {
    const double out = std::max(7.0, q.wb + (q.lr > 0 ? 6.0 : 4.0));
    RouteAnswer A = PlanBackInOut(q, n, g, out); if (A.ok || out <= 7.0) return A;
    double ms = A.ms; A = PlanBackInOut(q, n, g, 7.0); A.ms += ms; return A;
}
static RouteAnswer PlanBackInOut(const RouteAsk& q, const Net& n, const CostGrid& g, double OUT) {
    double t0 = NowMs(); RouteAnswer A; A.name = q.name; A.id = q.id; A.why = "no way to back in"; if (!g.In(q.to, 5) || !g.In(q.from, 5)) return A;
    std::vector<uint8_t> extra; Field f(g); f.road = &n.onRoad; f.load = q.loaded ? Load::Full : Load::Empty; f.soft = {{q.from, 7}, {q.to, 4}};
    // never backed into a machine; but a spot a truck got stuck on close to the mark (as it backed in, or pulled out) shut the place to
    // it, and it gave up ("drive it out yourself"): when there is no other way (not hard) it is only dear, kept off the spot itself
    if (!q.avoid.empty()) { RouteAsk s = q; if (!q.hard) for (auto& a : s.avoid) if (a.ground) a.hard = 0; MarkAvoid(f, s, extra); f.hard = true; }
    f.Run({q.from});
    struct Nd { V2 p; double h, len, c; int prev; double k; }; std::vector<Nd> nd; const double R = q.radius * 1.15, DS = 1.5;
    using Q = std::pair<double, int>; std::priority_queue<Q, std::vector<Q>, std::greater<Q>> pq; std::unordered_map<long long, double> best;
    auto key = [&](const Nd& a) { long long x = std::llround(a.p.x), z = std::llround(a.p.z), t = std::llround(a.h / (12 * DEG)); t = (t % 30 + 30) % 30; return ((x + 100000) * 1000000 + (z + 100000)) * 30 + t; };
    struct Cand { double c; int i; }; std::vector<Cand> cs; nd.push_back({q.to, q.toH, 0, 0, -1, 0}); pq.push({0, 0}); const double tail = q.wb + 1;
    auto stand = [&](const Nd& a) {   // where it stops to change direction, and the last of the line up to there (also in the order: a flat place some tens of metres further on beats a slope)
        double c = POSE_TILT * PoseTilt(g, a.p + Dir(a.h) * tail, a.h, q.wb); for (double s = 1; s <= tail; s += 1) c += LINE_TILT * LineTilt(g, a.p + Dir(a.h) * s, a.h); return c; };
    auto clear = [&](V2 p, double h) { double m = f.Mul(p, Dir(h)); if (m < 0) return -1.0; for (double w : {-1.3, 1.3}) if (Dist(p, q.to) > 2.5 && f.Mul(p + Left(h) * w, Dir(h)) < 0) m += 6; return m; };
    while (!pq.empty() && nd.size() < 60000) {
        auto [c0, i] = pq.top(); pq.pop(); Nd a = nd[i]; { auto it = best.find(key(a)); if (it != best.end() && it->second < c0 - 1e-6) continue; }
        if (a.len >= OUT) {   // could it start here? it needs to stand straight, and to come to a stop straight
            bool ok = true; for (double s = 1; ok && s <= tail; s += 1) ok = f.Mul(a.p + Dir(a.h) * s, Dir(a.h)) >= 0;
            V2 start = a.p + Dir(a.h) * tail, run = start - Dir(a.h) * (R + 4); if (ok && g.In(run, 5)) {
                double d = f.d[f.I(run)]; if (d < FLT_MAX) {   // which way it comes there: against it means a turn first
                    int at = f.I(run), pv = at; for (int k = 0; k < 4 && f.prev[pv] >= 0; k++) pv = f.prev[pv];
                    double off = pv == at ? 0 : std::fabs(Wrap(HeadingOf(f.P(at) - f.P(pv)) - a.h)); cs.push_back({d + c0 + stand(a) + 14 * std::max(0.0, off - 0.5), i}); } }
        }
        if (a.len >= 45) continue;
        for (double b : {0.0, 0.5, -0.5, 1.0, -1.0}) {   // (slope counted past the straight at the end, which is the same for all)
            if (a.len < OUT && b != 0) continue; Nd e = a; double k = b / R; e.h = Wrap(a.h + k * DS); e.p = a.p + Dir(a.h + k * DS * 0.5) * DS; if (std::fabs(Wrap(e.h - q.toH)) > 170 * DEG) continue;
            double m = clear(e.p, e.h), m2 = f.Mul(a.p + Dir(a.h + k * DS * 0.25) * (DS * 0.5), Dir(a.h)); if (m < 0 || m2 < 0) continue;
            e.len = a.len + DS; e.prev = i; e.k = b; e.c = a.c + DS * (2 + 0.6 * m + 0.4 * std::fabs(b) + (a.len >= OUT ? LINE_TILT * LineTilt(g, e.p, e.h) : 0)) + 1.2 * std::fabs(b - a.k); long long kk = key(e); auto it = best.find(kk); if (it != best.end() && it->second <= e.c) continue;
            best[kk] = e.c; nd.push_back(e); pq.push({e.c, (int)nd.size() - 1});
        }
    }
    std::sort(cs.begin(), cs.end(), [](const Cand& a, const Cand& b) { return a.c < b.c; });
    // They are told apart by the last of the way only, from where it comes near the place: over a whole haul the first one found
    // looked good enough, and it drove round the place in a circle to it. What counts is metres driven, backwards two for one
    std::vector<int> tried; RouteAnswer got; double gotC = DBL_MAX; int tries = 0; V2 near0 = q.from; double nearH = q.h; bool far = Dist(q.from, q.to) > 110;
    auto ask = [&](const Nd& a) { RouteAsk b = q; b.backFirst = false; b.to = a.p + Dir(a.h) * tail; b.toH = a.h; return b; };
    std::vector<std::pair<double, int>> order;
    for (const Cand& c : cs) {
        if (tries >= 12 || (tries >= 3 && NowMs() - t0 > 2500)) break; const Nd& a = nd[c.i]; bool near = false;
        for (int t : tried) if (Dist(nd[t].p, a.p) < 5 && std::fabs(Wrap(nd[t].h - a.h)) < 25 * DEG) near = true; if (near) continue;
        const double st = stand(a); if (0.75 * a.c + st + Dist(near0, a.p) * 0.9 > gotC) continue;
        tried.push_back(c.i); tries++; RouteAsk b = ask(a); if (far && order.empty()) {   // how it comes to the place
            RouteAnswer F = PlanForward(b, n, g); if (!F.ok) continue; const Path& P = F.path; double s = 0; for (double x = 0; x < P.Length(); x += 2) if (Dist(P.At(x), q.to) > 70) s = x; near0 = P.At(s); nearH = HeadingOf(P.At(s + 2) - P.At(s)); }
        if (far) { b.from = near0; b.h = nearH; b.canBack = false; }
        RouteAnswer B = PlanForward(b, n, g); if (!B.ok) continue;
        double cost = 0.75 * a.c + st + B.path.Length() + (B.path.back > 0 ? 10 + 2 * B.path.back : 0); order.push_back({cost, c.i}); gotC = std::min(gotC, cost);
    }
    std::sort(order.begin(), order.end());
    for (auto& o : order) {
        const Nd& a = nd[o.second]; RouteAnswer B = PlanForward(ask(a), n, g); if (!B.ok) continue;
        got = std::move(B); auto& L = got.path.backIn; L.clear(); for (double s = tail; s > 0.5; s -= 1) L.push_back(a.p + Dir(a.h) * s);
        for (int i = o.second; i >= 0; i = nd[i].prev) L.push_back(nd[i].p);
        V2 d = Dir(q.toH); for (double s = 1; s < q.wb; s += 1) L.push_back(q.to - d * s); L.push_back(q.to - d * q.wb);   // for the rear axle, which leads
        break;
    }
    if (got.ok) A = std::move(got); A.ms = NowMs() - t0; return A;
}

// What a way costs, to set reversing against a loop over the open ground: a metre on a road 1, beside it 3; backwards half as much again
static double WayCost(const Path& p, const Net& n, const CostGrid& g) {
    auto onRoad = [&](V2 a) { return !n.onRoad.empty() && g.In(a, 1) && n.onRoad[g.At(a)]; }; double c = 0;
    for (size_t i = 0; i + 1 < p.pts.size(); i++) c += (p.pts[i + 1].s - p.pts[i].s) * (p.pts[i].road || onRoad(p.pts[i].p) ? 1 : 3.0);
    for (auto* l : {&p.backOut, &p.backIn}) for (size_t i = 0; i + 1 < l->size(); i++) c += Dist((*l)[i], (*l)[i + 1]) * (onRoad((*l)[i]) ? 1.5 : 2.8);
    for (auto& l : p.turn) { c += 8; for (size_t i = 0; i + 1 < l.p.size(); i++) c += Dist(l.p[i], l.p[i + 1]) * (l.rev ? 4.5 : 3.5); }   // (each stop and change of direction a few metres more; slow going)
    if (p.backOut.empty()) c += p.back * 2; return c;
}
static RouteAnswer PlanOnce(const RouteAsk& q, const Net& n, const CostGrid& g);
// Backing out: from where it stands backwards, straight or in a bend, along the road it stands on or into an opening beside it, to where
// it can drive on forwards the way it has to go: what a driver does on a narrow road instead of looping over the ground beside it.
static RouteAnswer PlanBackOut(const RouteAsk& q, const Net& n, const CostGrid& g, double most) {
    double t0 = NowMs(); RouteAnswer A; A.name = q.name; A.id = q.id; A.why = "no way to back out"; if (!g.In(q.to, 5) || !g.In(q.from, 5)) return A;
    Field f(g); f.road = &n.onRoad; f.load = q.loaded ? Load::Full : Load::Empty; f.soft = {{q.from, 7}, {q.to, 5}}; std::vector<uint8_t> extra;
    if (!q.avoid.empty()) { MarkAvoid(f, q, extra); f.hard = true; }
    Field G(f); G.rev = true; G.Run({q.to});
    auto onRoad = [&](V2 a) { return !n.onRoad.empty() && g.In(a, 1) && n.onRoad[g.At(a)]; };
    struct Nd { V2 p; double h, len, c, str; int prev; double k; }; std::vector<Nd> nd; const double R = q.radius * 1.2, DS = 1.5, wb = std::max(3.0, q.wb), tail = wb + 1.5;
    using Q = std::pair<double, int>; std::priority_queue<Q, std::vector<Q>, std::greater<Q>> pq; std::unordered_map<long long, double> best;
    auto key = [&](const Nd& a) { long long x = std::llround(a.p.x), z = std::llround(a.p.z), t = std::llround(a.h / (12 * DEG)); t = (t % 30 + 30) % 30; return (((x + 100000) * 1000000 + (z + 100000)) * 30 + t) * 2 + (a.str >= tail); };
    struct Cand { double c; int i; }; std::vector<Cand> cs; nd.push_back({q.from - Dir(q.h) * wb, q.h, 0, 0, 0, -1, 0}); pq.push({0, 0});
    while (!pq.empty() && nd.size() < 50000) {
        auto [c0, i] = pq.top(); pq.pop(); Nd a = nd[i]; { auto it = best.find(key(a)); if (it != best.end() && it->second < c0 - 1e-6) continue; }
        if (a.len >= 6 && a.str >= tail) {   // could it drive on from here? its ends in line again, and the way on ahead of it
            V2 ahead = a.p + Dir(a.h) * (wb + 5); if (g.In(ahead, 5)) {
                int at = G.I(ahead), pv = at; double d = G.d[at]; if (d < FLT_MAX) { for (int k = 0; k < 4 && G.prev[pv] >= 0; k++) pv = G.prev[pv]; double off = pv == at ? 0 : std::fabs(Wrap(HeadingOf(G.P(pv) - G.P(at)) - a.h)); cs.push_back({d + c0 + 25 * std::max(0.0, off - 0.4), i}); } }
        }
        if (a.len >= 60) continue;
        for (double b : {0.0, 0.5, -0.5, 1.0, -1.0}) {
            Nd e = a; double k = b / R; e.h = Wrap(a.h + k * DS); V2 d = Dir(a.h + k * DS * 0.5); e.p = a.p - d * DS; V2 back = d * -1.0; if (!g.In(e.p, 5) || std::fabs(Wrap(e.h - q.h)) > 150 * DEG) continue;
            double m = f.Mul(e.p, back), m2 = f.Mul(a.p - d * (DS * 0.5), back), m3 = f.Mul(e.p - Dir(e.h) * 2.4, Dir(e.h) * -1.0); if (m < 0 || m2 < 0 || m3 < 0) continue;   // (2.4: what hangs over behind the axle)
            for (double w : {-1.3, 1.3}) if (e.len > 4 && f.Mul(e.p + Left(e.h) * w, back) < 0) m += 4;
            if (b != 0) { V2 fr = e.p + Dir(e.h) * wb; if (a.len > 4 && f.Mul(fr, Dir(e.h)) < 0) continue; }   // its front swings out
            e.len = a.len + DS; e.prev = i; e.k = b; e.str = b == 0 ? a.str + DS : 0; e.c = a.c + DS * ((onRoad(e.p) ? 1.5 : 2.4) + 0.4 * m + 0.3 * std::fabs(b)) + 1.2 * std::fabs(b - a.k);
            long long kk = key(e); auto it = best.find(kk); if (it != best.end() && it->second <= e.c) continue; best[kk] = e.c; nd.push_back(e); pq.push({e.c, (int)nd.size() - 1});
        }
    }
    std::sort(cs.begin(), cs.end(), [](const Cand& a, const Cand& b) { return a.c < b.c; });
    std::vector<int> tried; double gotC = most; RouteAnswer got; int tries = 0;
    for (const Cand& c : cs) {
        if (tries >= 6 || NowMs() - t0 > 2000) break; const Nd& a = nd[c.i]; bool near = false;
        for (int t : tried) if (Dist(nd[t].p, a.p) < 6 && std::fabs(Wrap(nd[t].h - a.h)) < 25 * DEG) near = true; if (near) continue;
        tried.push_back(c.i); tries++; RouteAsk b = q; b.mustBack = false; b.from = a.p + Dir(a.h) * wb; b.h = a.h; RouteAnswer B = PlanOnce(b, n, g); if (!B.ok || B.path.back > 0) continue;
        std::vector<V2> l; for (int i = c.i; i >= 0; i = nd[i].prev) l.push_back(nd[i].p); std::reverse(l.begin(), l.end()); B.path.backOut = l; B.path.back = a.len;
        double cost = WayCost(B.path, n, g); if (cost >= gotC) continue; gotC = cost; got = std::move(B);
    }
    if (got.ok) A = std::move(got); A.ms = NowMs() - t0; return A;
}
// a keep-out zone within r m of p
static bool KeepNear(const CostGrid& g, V2 p, double r) {
    if (g.keep.empty()) return false; int R = (int)std::ceil(r / g.step), cx = (int)std::lround((p.x - g.x0) / g.step), cz = (int)std::lround((p.z - g.z0) / g.step);
    for (int z = std::max(0, cz - R); z <= std::min(g.h - 1, cz + R); z++) for (int x = std::max(0, cx - R); x <= std::min(g.w - 1, cx + R); x++)
        if (g.keep[(size_t)z * g.w + x] && std::hypot((x - cx) * g.step, (z - cz) * g.step) <= r) return true;
    return false;
}
// The whole machine in plan, for turning in tight places: nose, front axle, hinge, and the back half (swung in on a curve) to the tail
namespace {
struct Body {
    static constexpr int N = 6; const CostGrid& g; const Field* f; double wb, lr, lf;
    Body(const RouteAsk& q, const CostGrid& c, const Field* fl) : g(c), f(fl) { wb = std::max(2.5, q.wb); lr = Cl(q.lr, 0.0, wb - 0.5); lf = wb - lr; }
    double Bend(double k) const {   // how far its back half is turned from its front, steady on a curve k: the hinge's angle, or for a rigid one the front axle's line against the body
        if (lr <= 0) return std::asin(Cl(lf * k, -0.95, 0.95)); double lo = -1.2, hi = 1.2; auto F = [&](double x) { return std::sin(x) / (lf * std::cos(x) + lr); };
        for (int i = 0; i < 30; i++) { double m = 0.5 * (lo + hi); (F(m) < k ? lo : hi) = m; } return 0.5 * (lo + hi); }
    void Pts(V2 p, double h, double b, V2* o) const {
        V2 hg = p - Dir(lr > 0 ? h : h - b) * lf, d = Dir(h - b) * -1.0; o[0] = p + Dir(h) * 1.2; o[1] = p; o[2] = hg; o[3] = hg + d * (0.5 * lr); o[4] = hg + d * lr; o[5] = hg + d * (lr + 2.4);
        if (lr <= 0) { o[3] = p + d * (0.5 * wb); o[4] = p + d * wb; o[5] = p + d * (wb + 2.4); } }
    double Room(V2 b) const {   // how far from anything it must not touch: a ledge (a wall's foot or top, a drop), a tree, deep water, a machine
        if (!g.In(b, 4)) return 0.0; int i = g.At(b); double r = std::min<double>(g.ledgeD[i], g.treeD[i] - 0.4);
        if (g.water[i] > 0.6 || (f && f->extra && (*f->extra)[f->I(b)] > 200) || (!g.keep.empty() && g.keep[i])) r = 0; return r; }
    // the first `upTo` metres of a planned way, driven forwards from where it stands (a straight back first included), with `need` round the body
    bool Clear(const RouteAsk& q, const Path& p, double upTo, double need) const {
        V2 o[N]; Pts(q.from, q.h, 0, o); double start[N]; for (int j = 0; j < N; j++) start[j] = Room(o[j]);
        // the back half as it is drawn along behind (its axle after the hinge, a rigid one's after the front axle): not where a steady
        // curve would have it, which where the way bends one way and then the other swings the tail out over ground it never goes near
        V2 R = o[4]; const double arm = lr > 0 ? lr : wb; int step = 0;
        for (double s = 0; s <= std::min(upTo, p.Length()); s += 0.25, step++) {
            V2 a = p.At(s), c = p.At(s + 1.5); if (Dist(a, c) < 0.3) continue; double h = HeadingOf(c - a);
            V2 pv = lr > 0 ? a - Dir(h) * lf : a, e = pv - R; if (Len(e) > 1e-6) R = pv - e * (arm / Len(e));
            if (step % 4) continue; Pts(a, h, Wrap(h - HeadingOf(pv - R)), o);
            for (int j = 0; j < N; j++) if (Room(o[j]) < std::min(need, start[j] - 0.15) && Dist(a, q.from) > 1) return false;
        }
        return true; }
};
}  // namespace
// Turning in several goes: where there is no room for a loop (a dead-end cutting, a narrow bench, a load bay with its wall ahead, the
// end of a road) a driver pulls forward on full lock, backs up on the other lock, and again, until the machine faces the way on.
// Searched from where it stands in short arcs both ways, the whole body (nose to tail, the back half swung in on a curve) kept
// clear of walls, drops, trees and machines standing about, to a place reached backwards from which it can drive on forwards; the
// rest of the way is planned from there. Every change of direction costs, so it takes as few goes as the room allows.
static RouteAnswer PlanTurn(const RouteAsk& q, const Net& n, const CostGrid& g, double most, bool backFirst) {
    double t0 = NowMs(); RouteAnswer A; A.name = q.name; A.id = q.id; A.why = "no room to turn round"; if (!g.In(q.to, 5) || !g.In(q.from, 5) || !q.canBack) return A;
    Field f(g); f.road = &n.onRoad; f.load = q.loaded ? Load::Full : Load::Empty; f.soft = {{q.from, 7}, {q.to, 5}}; std::vector<uint8_t> extra;
    if (!q.avoid.empty()) {
        extra.assign((size_t)f.w * f.h, 0);
        for (auto& a : q.avoid) {
            int r = (int)std::ceil(a.second / f.cell), c = f.I(a.first), cx = c % f.w, cz = c / f.w;
            for (int z = std::max(0, cz - r); z <= std::min(f.h - 1, cz + r); z++) for (int x = std::max(0, cx - r); x <= std::min(f.w - 1, cx + r); x++) {
                double d = Dist(f.P(z * f.w + x), a.first); uint8_t& e = extra[(size_t)z * f.w + x]; if (d < a.second) e = std::max<uint8_t>(e, a.second < 8 && d < (a.second > 7 ? 5.0 : 3.4) ? 255 : 12); } }
        f.extra = &extra; f.hard = true;
    }
    Field G(f); G.rev = true; G.Run({q.to});
    const double R = q.radius, DS = 1.0, NEED = 1.5; Body B0(q, g, f.extra ? &f : nullptr); constexpr int NB = Body::N;
    double bends[5]; for (int b = -2; b <= 2; b++) bends[b + 2] = B0.Bend(b * 0.5 / R);   // (steered on no more than five curves)
    auto body = [&](V2 p, double h, int bi, V2* o) { B0.Pts(p, h, bends[bi + 2], o); };
    auto room = [&](V2 b) { return B0.Room(b); };
    double need0[NB]; { V2 o[NB]; body(q.from, q.h, 0, o); for (int j = 0; j < NB; j++) need0[j] = Cl(room(o[j]) - 0.15, 0.0, NEED); }   // (it may stand closer than that now: only away from there)
    auto fits = [&](V2 p, double h, int bi, double len) { V2 o[NB]; body(p, h, bi, o); for (int j = 0; j < NB; j++) if (room(o[j]) < (len < 6 ? need0[j] : NEED)) return false; return true; };
    struct Nd { V2 p; double h, c, leg, len; int prev; float k; signed char rev, b; unsigned char cusps; };
    std::vector<Nd> nd; nd.reserve(1 << 16); using Q = std::pair<double, int>; std::priority_queue<Q, std::vector<Q>, std::greater<Q>> pq; std::unordered_map<long long, double> best;
    auto key = [&](const Nd& a) { long long x = std::llround(a.p.x), z = std::llround(a.p.z), t = std::llround(a.h / (7.5 * DEG)); t = (t % 48 + 48) % 48; return ((((x + 100000) * 1000000 + (z + 100000)) * 48 + t) * 2 + (a.rev > 0)) * 5 + (a.b + 2); };   // (how it is steered too: that comes round only so fast)
    struct Cand { double c; int i; }; std::vector<Cand> cs; double firstGood = DBL_MAX;
    auto way = [&](V2 p, double& h) {   // which way the way on leaves from here
        if (!g.In(p, 5)) return false; int at = G.I(p), pv = at; if (G.d[at] >= FLT_MAX) return false; for (int k = 0; k < 4 && G.prev[pv] >= 0; k++) pv = G.prev[pv];
        if (pv == at) return false; h = HeadingOf(G.P(pv) - G.P(at)); return true; };
    auto guess = [&](const Nd& a) { double w; return way(a.p + Dir(a.h) * 6, w) ? 8 * std::max(0.0, std::fabs(Wrap(w - a.h)) - 0.3) : 0.0; };   // (the search goes first where it turns most)
    nd.push_back({q.from, Wrap(q.h), 0, 0, 0, -1, 0, -1, 0, 0}); pq.push({0, 0});
    while (!pq.empty() && nd.size() < 200000 && NowMs() - t0 < 1500) {
        int i = pq.top().second; pq.pop(); Nd a = nd[i]; double c0 = a.c; { auto it = best.find(key(a)); if (it != best.end() && it->second < c0 - 1e-6) continue; }
        if (c0 > firstGood + 30) break;
        if (a.rev == 1 && a.leg >= 2) {   // could it drive on forwards from here? room ahead of it, and the way on lies ahead
            bool ok = true; for (double s = 1; ok && s <= 4; s += 1) ok = room(a.p + Dir(a.h) * (1.4 + s)) >= NEED;
            V2 ahead = a.p + Dir(a.h) * 6; if (ok && g.In(ahead, 5)) {
                double d = G.d[G.I(ahead)], w = a.h; if (d < FLT_MAX) {
                    way(ahead, w); double off = std::fabs(Wrap(w - a.h));
                    if (off < 0.8) cs.push_back({d + 4.5 * c0 + 30 * std::max(0.0, off - 0.4), i}); if (off < 0.5) firstGood = std::min(firstGood, c0); } }   // (facing the way on, near enough)
        }
        for (int dr = 0; dr < 2; dr++) {   // 0 forwards, 1 backwards
            bool cusp = a.rev >= 0 && dr != a.rev; if (cusp && (a.leg < 2 || a.cusps >= 14)) continue; if (a.rev < 0 && backFirst && dr == 0) continue;
            for (int b = -2; b <= 2; b++) {
                if (a.rev >= 0 && std::abs(b - a.b) > 1) continue;   // the hinge or the wheels come round only so fast, standing or not
                double k = b * 0.5 / R, sg = dr ? -1 : 1; Nd e = a; e.h = Wrap(a.h + sg * k * DS); e.p = a.p + Dir(a.h + sg * k * DS * 0.5) * (sg * DS);
                if (Dist(e.p, q.from) > 32 || !g.In(e.p, 5)) continue;
                e.len = a.len + DS; if (e.len > 90 || !fits(e.p, e.h, b, e.len) || (a.rev >= 0 && a.b != b && !fits(e.p, e.h, a.b, e.len))) continue;   // (and while the hinge comes round)
                int j = g.At(e.p); V2 u = Dir(e.h); double up = std::fabs(g.gx[j] * u.x + g.gz[j] * u.z), cr = std::fabs(g.gx[j] * u.z - g.gz[j] * u.x); if (up > 0.3 || cr > 0.22) continue;
                e.leg = cusp ? DS : a.leg + DS; e.rev = (signed char)dr; e.b = (signed char)b; e.k = (float)k; e.cusps = (unsigned char)(a.cusps + cusp); e.prev = i;
                e.c = a.c + DS * ((dr ? 1.3 : 1.0) + 0.25 * std::abs(b) + 4 * up + 6 * cr) + (a.rev >= 0 ? 0.6 * std::abs(b - a.b) : 0) + (cusp ? 6 : 0);
                long long kk = key(e); auto it = best.find(kk); if (it != best.end() && it->second <= e.c) continue; best[kk] = e.c; nd.push_back(e); pq.push({e.c + guess(e), (int)nd.size() - 1});
            }
        }
    }
    std::sort(cs.begin(), cs.end(), [](const Cand& a, const Cand& b) { return a.c < b.c; });
    std::vector<int> tried; double gotC = most; RouteAnswer got; int tries = 0;
    for (const Cand& c : cs) {
        // (out of time it stops only once it has a way, or has tried three: the first can fail where the next does not, and a slow
        // machine, or a sanitizer build, must not turn that into "no room to turn round")
        if (tries >= 6 || (NowMs() - t0 > 3000 && (got.ok || tries >= 3))) break; const Nd& a = nd[c.i]; bool near = false;
        for (int t : tried) if (Dist(nd[t].p, a.p) < 4 && std::fabs(Wrap(nd[t].h - a.h)) < 20 * DEG) near = true; if (near) continue;
        tried.push_back(c.i); tries++; RouteAsk b = q; b.mustBack = false; b.from = a.p; b.h = a.h; RouteAnswer B = PlanOnce(b, n, g); if (!B.ok || B.path.back > 0 || !B.path.backOut.empty()) continue;
        { RouteAsk at = q; at.from = a.p; at.h = a.h; if (!B0.Clear(at, B.path, 25, NEED - 0.2)) continue; }   // (the way on as planned looks only where the axle goes: the body too, as it sets off)
        std::vector<int> ch; for (int i = c.i; i >= 0; i = nd[i].prev) ch.push_back(i); std::reverse(ch.begin(), ch.end());
        for (size_t i = 1; i < ch.size(); i++) {   // a leg for each way it goes; it starts where the last one stopped
            const Nd& e = nd[ch[i]]; if (i == 1 || e.rev != nd[ch[i - 1]].rev) { Path::Leg l; l.rev = e.rev > 0; const Nd& s0 = nd[ch[i - 1]]; l.p.push_back(s0.p); l.h.push_back((float)s0.h); l.k.push_back(e.k); B.path.turn.push_back(l); }
            Path::Leg& l = B.path.turn.back(); l.p.push_back(e.p); l.h.push_back((float)e.h); l.k.push_back(e.k);
        }
        double cost = WayCost(B.path, n, g); if (cost >= gotC) continue; gotC = cost; got = std::move(B);
    }
    if (got.ok) A = std::move(got);
    A.ms = NowMs() - t0; return A;
}
// does it set off with a loop over open ground? The first 100 m: how much of it beside the roads, and how far it turns there
static bool Loops(const Path& p, const Net& n, const CostGrid& g, double h) {
    double turn = 0, off = 0, was = h; for (double s = 0; s + 2 <= std::min(100.0, p.Length()); s += 2) {
        V2 a = p.At(s), d = p.At(s + 2) - a; if (Len(d) < 0.5) continue; double w = HeadingOf(d); if (!n.onRoad.empty() && g.In(a, 1) && n.onRoad[g.At(a)] == 0) off += 2; turn = std::max(turn, std::fabs(Wrap(w - h))); was = w; }
    (void)was; return turn > 75 * DEG && off > 10;
}
double WanderOf(const std::string& truck, int trip) {   // the golden ratio's steps: each trip's line falls in the widest gap left by those before
    uint32_t h = 2166136261u; for (unsigned char c : truck) h = (h ^ c) * 16777619u;
    double x = (h % 1000) / 1000.0 + trip * 0.6180339887498949; return 2 * (x - std::floor(x)) - 1;
}
static RouteAnswer PlanRouteIn(const RouteAsk& q, const Net& n, const CostGrid& g);
// no way there, and keep-out zones on the map: is it them? Then the reason names the zone
RouteAnswer PlanRoute(const RouteAsk& q, const Net& n, const CostGrid& g) {
    if (!g.keep.empty() && g.In(q.from, 5) && g.In(q.to, 5)) {   // a place in a zone, or standing in one with no way out: no route at all
        RouteAnswer A; A.name = q.name; A.id = q.id; const int at = g.KeepAt(q.to), from = g.KeepAt(q.from);
        if (from && g.KeepDepth(q.from) >= FLT_MAX) { A.why = "it stands in keep-out zone " + g.KeepName(from) + " and there is no way out of it it could drive: drive it out by hand, or move or switch off the zone"; return A; }
        if (at) { A.why = "that place is in keep-out zone " + g.KeepName(at) + " (or right by it): move the place or the zone, or switch the zone off"; return A; }
    }
    RouteAnswer A = PlanRouteIn(q, n, g);
    if (A.ok || g.keep.empty() || !g.In(q.from, 5) || !g.In(q.to, 5)) return A;
    Field f(g); f.road = &n.onRoad; f.load = q.loaded ? Load::Full : Load::Empty; f.soft = {{q.from, 7}, {q.to, 5}};
    Field with(f); with.Run({q.from}, DBL_MAX, with.I(q.to)); if (with.d[with.I(q.to)] < FLT_MAX) return A;   // (there is a way round them: something else stops it)
    Field free(f); free.noKeep = true; free.Run({q.from}, DBL_MAX, free.I(q.to)); if (free.d[free.I(q.to)] >= FLT_MAX) return A;
    int k = 0; for (int i = free.I(q.to); i >= 0 && !k; i = free.prev[i]) k = g.KeepAt(free.P(i));   // the zone the way would go through
    A.why = "keep-out zone " + g.KeepName(k) + " blocks every way there"; return A;
}
static RouteAnswer PlanRouteIn(const RouteAsk& q, const Net& n, const CostGrid& g) {
    double t0 = NowMs(); RouteAnswer A = PlanOnce(q, n, g);
    if (!q.canBack) {   // tracks: no room for even its tight loop, so it turns on the spot first, as little as it can (the follower pivots it)
        if (!A.ok && q.radius <= 3.6) {
            // A pivot sweeps the tail across the cutting. If that would cross a wall,
            // back straight to the first clearing using the normal rear obstacle checks.
            const double tail = q.wb + 2.6;
            const V2 reverse = Dir(q.h) * -1;
            auto room = [&](V2 p) {
                if (!g.In(p, tail + 1)) return false;
                int i = g.At(p);
                if (g.ledgeD[i] < tail + 1 || g.treeD[i] < tail + 1) return false;
                if (KeepNear(g, p, tail + 1)) return false;   // (its tail would swing over a keep-out zone)
                for (const auto& a : q.avoid)
                    if (a.Hard() > 0 && Dist(a.first, p) < tail + a.Hard()) return false;
                return true;
            };
            RouteAsk b = q;
            double back = 0;
            if (!room(q.from)) {
                A.why = "no room to pivot or back out safely";
                if (!q.noBackOut) {
                    // The reverse leg holds no lane locks. Never back onto a road.
                    for (double s = 0; s <= 160 + tail; s += 0.5) {
                        V2 p = q.from + reverse * s;
                        if (g.Mul(p, reverse, false) < 0 || Blocked(q, p) ||
                            (!n.onRoad.empty() && n.onRoad[g.At(p)])) break;
                        if (s <= tail) continue;
                        V2 pivot = q.from + reverse * (s - tail);
                        if (room(pivot)) { b.from = pivot; back = s - tail; break; }
                    }
                }
            }
            if (back > 0 || room(q.from)) {
                for (int i = 1; i <= 6 && !A.ok; i++) for (int sd : {1, -1}) {
                    b.h = Wrap(q.h + sd * i * 30 * DEG);
                    RouteAnswer B = PlanOnce(b, n, g);
                    if (B.ok) { B.path.back = back; A = std::move(B); break; }
                }
            }
        }
        A.ms = NowMs() - t0; return A;
    }
    RouteAsk q2 = q; q2.from = q.from - Dir(q.h) * A.path.back;   // (after the straight back, if any)
    bool scrapes = A.ok && A.path.backOut.empty() && !Body(q2, g, nullptr).Clear(q2, A.path, 25, 1.2);   // it would set off with its body over a wall or a drop
    bool tight = !A.ok || A.path.back > 0 || q.mustBack || scrapes;   // no room to turn where it stands: a turn in several goes may beat a long way backwards
    bool road = false;
    if (A.ok && !q.mustBack) {   // only on or beside a road: on open ground it just turns
        if (!q.noBackOut && !n.onRoad.empty() && A.path.back <= 0) for (double s = 0; s <= 15 && !road; s += 3) for (double w : {-9.0, -4.5, 0.0, 4.5, 9.0}) { V2 p = q.from - Dir(q.h) * s + Left(q.h) * w; if (g.In(p, 1) && n.onRoad[g.At(p)]) road = true; }
        road = road && Loops(A.path, n, g, q.h); if (!road && !tight) return A;
    }
    if (road || !A.ok || q.mustBack) { RouteAnswer B = PlanBackOut(q, n, g, A.ok && !q.mustBack ? WayCost(A.path, n, g) - 8 : DBL_MAX); if (B.ok) A = std::move(B); }
    // a turn in several goes only where there is no room to turn as it stands: where it can loop (beside a road or not), it loops
    if (tight && (!q.noBackOut || !A.ok || scrapes)) { RouteAnswer T = PlanTurn(q, n, g, A.ok && !scrapes ? WayCost(A.path, n, g) - 8 : DBL_MAX, q.mustBack); if (T.ok) A = std::move(T); }
    A.ms = NowMs() - t0; return A;
}

// when it cannot be driven into nose first (a tip with the edge behind it), the machine pulls up past it and backs in:
// straight out of the place, a bend either way or none, and straight again for its whole length
static RouteAnswer PlanOnce(const RouteAsk& q, const Net& n, const CostGrid& g) {
    if (q.avoid.size() && !q.hard) {   // round whoever stands there; only if that cannot be done, as if they will move
        RouteAsk h = q; h.hard = true; RouteAnswer a = PlanOnce(h, n, g); if (a.ok) return a;
    }
    double t0 = NowMs(); RouteAnswer A; bool first = q.backFirst && q.hasH && q.canBack && Dist(q.from, q.to) > 1;
    if (first) { A = PlanBackIn(q, n, g); if (A.ok) return A; }
    A = PlanForward(q, n, g);
    if (A.ok || first || !q.hasH || !q.canBack || !g.In(q.to, 5) || !g.In(q.from, 5)) return A;
    Field f(g); f.road = &n.onRoad; f.load = q.loaded ? Load::Full : Load::Empty; f.soft = {{q.from, 7}, {q.to, 5}}; f.Run({q.from});
    struct Cand { double c; std::vector<V2> line; double h; }; std::vector<Cand> cs; double R = q.radius * 1.2;
    for (double out : {8.0, 14.0}) for (int side : {0, 1, -1}) for (double ang : {30.0, 60.0, 90.0}) {
        if (!side && ang > 30) continue;
        std::vector<V2> l; V2 p = q.to; double h = q.toH, bend = side ? ang * DEG : 0, len = out + R * bend + q.wb + 1; bool ok = true;
        double tilt = 0; for (double s = 0; ok && s <= len; s += 1) {
            l.push_back(p); double k = s >= out && s < out + R * bend ? side / R : 0;
            if (f.Mul(p, Dir(h)) < 0) ok = false; if (s >= out) tilt += LINE_TILT * LineTilt(g, p, h);
            h += k * 0.5; p = p + Dir(h); h += k * 0.5;
        }
        if (!ok) continue;
        V2 run = l.back() - Dir(h) * 9; double c = f.d[f.I(run)]; if (c >= FLT_MAX) continue;
        std::reverse(l.begin(), l.end()); cs.push_back({c + 3 * len + (side ? 0 : 30) + tilt + POSE_TILT * PoseTilt(g, l.front(), h, q.wb), l, h});
    }
    std::sort(cs.begin(), cs.end(), [](const Cand& a, const Cand& b) { return a.c < b.c; });
    for (size_t i = 0; i < cs.size() && i < 6; i++) {
        RouteAsk b = q; b.to = cs[i].line.front(); b.toH = cs[i].h; RouteAnswer B = PlanForward(b, n, g); if (!B.ok) continue;
        B.path.backIn = cs[i].line; B.path.backIn.push_back(q.to); V2 d = Dir(q.toH);
        for (double s = 1; s <= q.wb + 0.01; s += 1) B.path.backIn.push_back(q.to - d * s);   // for the rear axle, which leads
        B.path.backIn.push_back(q.to - d * q.wb); B.ms = NowMs() - t0; return B;
    }
    A.ms = NowMs() - t0; return A;
}

RouteLook LookAt(const Path& p, const CostGrid& g) {
    RouteLook o; o.len = p.Length();
    for (double s = 0; s + 1 <= o.len; s += 1) {
        V2 a = p.At(s), d = p.At(s + 1) - a; if (Len(d) < 0.2 || !g.In(a, 1)) continue; d = Unit(d); int i = g.At(a);
        double up = g.gx[i] * d.x + g.gz[i] * d.z; if (up > 0) o.climb += up; o.up = std::max(o.up, up); o.down = std::max(o.down, -up);
        o.cross = std::max(o.cross, (double)std::fabs(g.gx[i] * d.z - g.gz[i] * d.x)); if (g.bog[i] > 0.5) o.bog += 1;
    }
    for (size_t i = 0; i + 1 < p.pts.size(); i++) if (p.pts[i].road) o.road += p.pts[i + 1].s - p.pts[i].s;
    return o;
}

// ---------------------------------------------------------------------------------------------------------------
// the ground where a machine is to stand and work
Spot CheckSpot(const CostGrid& g, PlaceKind k, V2 p, double h) {
    Spot o; o.p = p; o.h = h; V2 f = Dir(h), l = Left(h); char t[160];
    auto note = [&](int level, double cost, const char* fmt, double v) { o.level = std::max(o.level, level); o.score += cost; snprintf(t, sizeof t, fmt, v); o.notes.push_back(t); };
    if (!g.In(p, 14)) { note(2, 100, "at the edge of the site", 0); return o; }
    // where it stands: a truck's body behind its front; a loader works in the 14 m behind the face it digs
    double from = k == PlaceKind::Dig ? -14 : -9, to = k == PlaceKind::Dig ? -3 : 1, side = k == PlaceKind::Dig ? 3 : 2;
    double sx = 0, sz = 0, wet = 0, bog = 0, tree = 8, ledge = 8, lo = 1e9, hi = -1e9, rough = 0; int n = 0;
    for (double s = from; s <= to + 0.01; s += 1) for (double w = -side; w <= side + 0.01; w += 1) {
        int i = g.At(p + f * s + l * w); sx += g.gx[i]; sz += g.gz[i]; n++; wet = std::max(wet, (double)g.water[i]); bog += g.bog[i]; tree = std::min(tree, (double)g.treeD[i]);
        if (k != PlaceKind::Dump || s > -4) rough = std::max(rough, (double)g.rough[i]), ledge = std::min(ledge, (double)g.ledgeD[i]);   // (an edge behind a tipping truck is what a tip is for)
        double e = g.y[i]; lo = std::min(lo, e); hi = std::max(hi, e);
    }
    sx /= n; sz /= n; bog /= n; double along = std::fabs(sx * f.x + sz * f.z), cross = std::fabs(sx * l.x + sz * l.z);
    // leaning sideways with the body up is how a truck goes over
    double c1 = k == PlaceKind::Dump ? 0.07 : 0.10, c2 = k == PlaceKind::Dump ? 0.14 : k == PlaceKind::Load ? 0.155 : 0.20, a1 = k == PlaceKind::Dump ? 0.12 : 0.15, a2 = k == PlaceKind::Load ? 0.18 : 2 * a1;
    if (k == PlaceKind::Load && (cross > c2 || along > a2)) { note(2, 8 + 60 * std::max(cross, along), "slopes %.0f%%: Steady Loader only fills a truck that stands about level", 100 * std::max(cross, along)); cross = along = 0; }   // (its core.h: lean under 0.17, pitch under 0.2)
    if (cross > c2) note(2, 8 + 60 * cross, k == PlaceKind::Dump ? "leans %.0f%% sideways: a truck can go over with its body up" : "leans %.0f%% sideways", 100 * cross);
    else if (cross > c1) note(1, 2 + 30 * cross, "leans %.0f%% sideways", 100 * cross);
    if (along > a2) note(2, 6 + 20 * along, "on a %.0f%% slope", 100 * along); else if (along > a1) note(1, 1 + 10 * along, "on a %.0f%% slope", 100 * along);
    if (wet > 0.5) note(2, 12 + 5 * wet, "stands in %.1f m of water", wet); else if (wet > 0.1) note(1, 5 + 5 * wet, "stands in %.1f m of water", wet); else if (bog > 0.35) note(1, 2 + 3 * bog, "soft ground beside water", 0);
    if (tree < 1.6) note(2, 8, "a tree stands %.1f m away: fell it or move the place", tree); else if (tree < 2.6) note(1, 2, "a tree stands %.1f m away", tree);
    if (k != PlaceKind::Dig && ledge < 0.8) note(2, 8, "on the edge of a drop", 0); else if (k != PlaceKind::Dig && ledge < 2) note(1, 2, "a drop %.1f m away", ledge);
    if (rough > 0.35 && k != PlaceKind::Dig) note(1, 1 + rough, "bumps of %.1f m: level it first", rough);
    // a truck drives in and out again
    if (k != PlaceKind::Dig) {
        bool in = true, out = true; for (double s = 1; s <= 14; s += 1) { if (s <= 9 && g.Mul(p + f * s, f, true) < 0) out = false; if (g.Mul(p - f * s, f, true) < 0) in = false; }
        if (!in && !out) note(2, 15, "no room to drive in or out", 0); else if (!in && k == PlaceKind::Dump) o.score += 0.5;   // (backing in to tip is how it is done)
        else if (!in) note(1, 3, "no straight run in: a truck has to back in", 0); else if (!out) note(1, 3, "no way on ahead: a truck has to back out", 0);
    }
    return o;
}
// the truck stands across the dig line, its body over it, so the loader backs out, turns and tips: on the side and at the
// distance where the ground is best, the truck can get in and out, and the loader has firm ground between
Spot PlanLoad(const CostGrid& g, const Net* n, V2 dig, double h, double more) {
    auto at = [&](double back, int side) { return dig - Dir(h) * back + Left(h) * (4.8 * side); };
    Spot best = CheckSpot(g, PlaceKind::Load, at(17 + more, 1), Wrap(h + PI / 2)); double bs = 1e9;
    for (double back : {17 + more, 19 + more, 15 + more, 21 + more}) for (int side : {1, -1}) for (double turn : {0.0, 15.0, -15.0}) {
        V2 p = at(back, side); double ph = Wrap(h + side * PI / 2 + turn * DEG); Spot c = CheckSpot(g, PlaceKind::Load, p, ph);
        double v = c.score + 0.25 * std::fabs(back - 17 - more) + 0.04 * std::fabs(turn) + (side > 0 ? 0 : 0.4);
        for (double s = 2; s < back - 3; s += 2) for (double w : {-3.0, 0.0, 3.0}) { V2 q = dig - Dir(h) * s + Left(h) * w; if (!g.In(q, 2)) { v += 10; continue; } int i = g.At(q); v += 0.15 * g.bog[i] + (g.water[i] > 0.5 ? 1 : 0) + (g.treeD[i] < 1.5 ? 1 : 0); }
        {   // a loaded truck drives out forwards: the side whose nose points at open ground (a pit's way out, not its wall) is
            // left at once, without backing out or a turn in several goes (as Load 1 on NE-ORE, 16 Dec: a minute and more a load)
            double run = 0; for (double s = 1; s <= 30 && g.In(p + Dir(ph) * s, 2) && g.Mul(p + Dir(ph) * s, Dir(ph), true) >= 0; s += 1) run = s;
            v += 0.12 * (30 - run);
        }
        if (n && !n->onRoad.empty()) {   // on from there towards a road, rather than turning round on the spot
            double d0 = 60; for (auto& nd : n->nodes) if (!nd.edges.empty()) { V2 u = nd.p - p; double d = Len(u); if (d > 5 && d < d0) d0 = d + (Dot(u, Dir(ph)) < 0 ? 12 : 0); }
            v += 0.04 * std::min(d0, 60.0);
        }
        if (v < bs) { bs = v; best = c; }
    }
    return best;
}
Spot FindSpot(const CostGrid& g, PlaceKind k, V2 p, double h, double reach) {
    Spot as = CheckSpot(g, k, p, h); if (!as.level) return as;
    if (k == PlaceKind::Dig) {   // where to dig is where the ore is, but it can be come at from another side
        Spot best = as; double bs = as.score - 1.5;
        for (int t = -6; t <= 6; t++) { Spot c = CheckSpot(g, k, p, Wrap(h + t * 15 * DEG)); double v = c.score + 0.3 * std::abs(t); if (c.level <= as.level && v < bs) { bs = v; best = c; } }
        if (best.h != as.h) { as.better = true; as.h = best.h; }
        return as;
    }
    bool can = g.In(p, 5) && g.Mul(p, Dir(h), true) >= 0; Spot best = as; double bs = as.score - 1.5;
    static const double TURN[] = {0, 15, -15, 30, -30, 60, -60, 90, -90, 180};
    for (double r = 0; r <= reach; r += 2) for (int a = 0; a < (r > 0 ? 12 : 1); a++) for (double tn : TURN) {
        if (k == PlaceKind::Load && std::fabs(tn) > 15 && tn != 180) continue;   // the loader comes from its side
        V2 q = p + Dir(a * 30 * DEG) * r; double away = 0.12 * r + 0.01 * std::fabs(tn); if (away >= bs) continue;
        if (can && r > 0 && !g.Line(p, q, true)) continue;                        // on the same side of the water and the drops
        Spot c = CheckSpot(g, k, q, Wrap(h + tn * DEG)); if (c.level > as.level || c.level == 2) continue;
        double v = c.score + away; if (v < bs) { bs = v; best = c; }
    }
    if (bs < as.score - 1.5 && best.score < as.score) { as.better = true; as.p = best.p; as.h = best.h; }
    return as;
}

// ---------------------------------------------------------------------------------------------------------------
NavWorker::NavWorker(bool t) : threaded(t) { if (t) th = std::thread([this] { Loop(); }); }
NavWorker::~NavWorker() { { std::lock_guard<std::mutex> l(mu); stop = true; } cv.notify_all(); if (th.joinable()) th.join(); }
void NavWorker::Post(std::function<void()> j) { if (!threaded) { j(); return; } { std::lock_guard<std::mutex> l(mu); q.push_back(std::move(j)); } cv.notify_one(); }
void NavWorker::Loop() {
    for (;;) {
        std::function<void()> j;
        { std::unique_lock<std::mutex> l(mu); cv.wait(l, [&] { return stop || !q.empty(); }); if (stop) return; j = std::move(q.front()); q.pop_front(); }
        j();
    }
}
}  // namespace fb
