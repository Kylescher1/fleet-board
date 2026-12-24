// Fleet Board: road condition (see roadcond.h)
#include "roadcond.h"
#include "nav.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <map>
#include <mutex>

namespace fb {
namespace {
const float NaN = std::numeric_limits<float>::quiet_NaN();

// the ground between its samples
float Height(const NavGrid& g, double x, double z) {
    double fx = (x - g.x0) / g.step, fz = (z - g.z0) / g.step; int i = (int)std::floor(fx), k = (int)std::floor(fz);
    if (i < 0 || k < 0 || i + 1 >= g.w || k + 1 >= g.h) return NaN;
    double u = fx - i, v = fz - k; const float* a = &g.y[(size_t)k * g.w + i]; const float* b = a + g.w;
    return (float)((a[0] * (1 - u) + a[1] * u) * (1 - v) + (b[0] * (1 - u) + b[1] * u) * v);
}
// a road's line, by length along it
struct Line {
    std::vector<V2> p; std::vector<double> s;
    explicit Line(const std::vector<V2>& pts) { for (V2 q : pts) { if (!p.empty() && Dist(p.back(), q) < 1e-6) continue; s.push_back(p.empty() ? 0 : s.back() + Dist(p.back(), q)); p.push_back(q); } }
    double L() const { return s.empty() ? 0 : s.back(); }
    V2 At(double t) const {
        if (p.size() < 2) return p.empty() ? V2{} : p[0];
        t = Cl(t, 0, L()); size_t i = std::upper_bound(s.begin(), s.end(), t) - s.begin(); i = std::min(std::max<size_t>(i, 1), p.size() - 1);
        double d = s[i] - s[i - 1]; return d < 1e-9 ? p[i] : p[i - 1] + (p[i] - p[i - 1]) * ((t - s[i - 1]) / d);
    }
    V2 Dir(double t) const { V2 d = At(t + 1.5) - At(t - 1.5); double l = Len(d); return l < 1e-9 ? V2{0, 1} : d * (1 / l); }
    std::vector<V2> Piece(double a, double b) const {
        std::vector<V2> o{At(a)}; for (size_t i = 0; i < p.size(); i++) if (s[i] > a && s[i] < b) o.push_back(p[i]); o.push_back(At(b)); return o;
    }
};
float Median(std::vector<float>& v) { if (v.empty()) return NaN; size_t m = v.size() / 2; std::nth_element(v.begin(), v.begin() + m, v.end()); return v[m]; }
// running median, then running mean, over the valid values (NaN: none there; it is filled from its neighbours)
std::vector<float> Smooth(const std::vector<float>& x, int half) {
    int n = (int)x.size(); std::vector<float> m(n, NaN), o(n, NaN), w;
    for (int i = 0; i < n; i++) { w.clear(); for (int k = std::max(0, i - half); k <= std::min(n - 1, i + half); k++) if (!std::isnan(x[k])) w.push_back(x[k]); if (!w.empty()) m[i] = Median(w); }
    int h2 = std::max(1, half / 2);
    for (int i = 0; i < n; i++) { double a = 0; int c = 0; for (int k = std::max(0, i - h2); k <= std::min(n - 1, i + h2); k++) if (!std::isnan(m[k])) a += m[k], c++; if (c) o[i] = (float)(a / c); }
    return o;
}
double Clamp01(double v) { return Cl(v, 0, 1); }
}  // namespace

const char* SpotKindName(SpotKind k) {
    switch (k) { case SpotKind::Pothole: return "pothole"; case SpotKind::Rut: return "rut"; case SpotKind::Heap: return "heap"; case SpotKind::Ridge: return "ridge";
        case SpotKind::Washboard: return "washboard"; case SpotKind::CrossSlope: return "cross"; case SpotKind::Edge: return "edge"; }
    return "?";
}

const RoadStretch* RoadCondition::At(double s) const {
    for (auto& t : stretches) if (s >= t.s0 && s <= t.s1) return &t;
    return nullptr;
}
double RoadCondition::Along(V2 p, double* lateral) const {
    double best = 1e18, bs = 0, run = 0, lat = 0;
    for (size_t i = 0; i + 1 < pts.size(); i++) {
        V2 a = pts[i], b = pts[i + 1]; double t = SegT(a, b, p), l = Dist(a, b); V2 q = a + (b - a) * t; double d = Dist(p, q);
        if (d < best) { best = d; bs = run + t * l; V2 u = l > 1e-9 ? (b - a) * (1 / l) : V2{0, 1}; lat = Dot(p - q, V2{u.z, -u.x}); }
        run += l;
    }
    if (lateral) *lateral = lat;
    return bs;
}
const RoadCondition* RoadConds::Find(int id) const { for (auto& r : roads) if (r.id == id) return &r; return nullptr; }
const RoadStretch* RoadConds::StretchAt(V2 p, double tol, const RoadCondition** road) const {
    const RoadStretch* best = nullptr; double bd = 1e18;
    for (auto& r : roads) {
        if (!r.known) continue;
        double lat = 0, s = r.Along(p, &lat); const RoadStretch* t = r.At(s);
        if (t && std::fabs(lat) <= std::max(tol, r.width / 2) && std::fabs(lat) < bd) { best = t; bd = std::fabs(lat); if (road) *road = &r; }
    }
    return best;
}
bool FineGround::Covers(const std::vector<V2>& pts, double half) const {
    if (pts.size() < 2 || blocks.empty()) return false;
    double bs = B * step;
    for (size_t i = 0; i + 1 < pts.size(); i++) {
        V2 a = pts[i], b = pts[i + 1]; int n = std::max(1, (int)std::ceil(Dist(a, b) / (step * 4))); V2 d = b - a; double l = Len(d); V2 lf = l > 1e-9 ? V2{d.z / l, -d.x / l} : V2{1, 0};
        for (int t = 0; t <= n; t++) for (double o : {-half, 0.0, half}) {
            V2 p = a + d * ((double)t / n) + lf * o; double fx = (p.x - x0) / step, fz = (p.z - z0) / step;
            if (fx < 0 || fz < 0 || fx + 1 >= w || fz + 1 >= h) return false;
            for (int cx = 0; cx < 2; cx++) for (int cz = 0; cz < 2; cz++) if (!Block((int)((fx + cx) * step / bs), (int)((fz + cz) * step / bs))) return false;
        }
    }
    return true;
}
std::shared_ptr<FineGround> ReadStrips(const std::vector<std::vector<V2>>& lines, double half, int w, int h, double step, double x0, double z0,
                                       const std::function<bool(int, int, int, float*)>& row, int B, size_t maxBlocks) {
    auto f = std::make_shared<FineGround>(); f->step = step; f->x0 = x0; f->z0 = z0; f->B = B; f->w = w; f->h = h;
    if (w < 2 || h < 2 || step <= 0) return f;
    int nbx = (w + B - 1) / B, nbz = (h + B - 1) / B; double bs = B * step;
    std::unordered_map<int64_t, double> want;   // block -> how far its middle is from a line (nearest first, when there are too many)
    for (auto& ln : lines) for (size_t i = 0; i + 1 < ln.size(); i++) {
        V2 a = ln[i], b = ln[i + 1]; int n = std::max(1, (int)std::ceil(Dist(a, b) / (bs / 4)));
        for (int t = 0; t <= n; t++) {
            V2 p = a + (b - a) * ((double)t / n); double r = half + step;
            for (int bz = (int)std::floor((p.z - r - z0) / bs); bz <= (int)std::floor((p.z + r - z0) / bs); bz++)
                for (int bx = (int)std::floor((p.x - r - x0) / bs); bx <= (int)std::floor((p.x + r - x0) / bs); bx++) {
                    if (bx < 0 || bz < 0 || bx >= nbx || bz >= nbz) continue;
                    V2 m{x0 + (bx + 0.5) * bs, z0 + (bz + 0.5) * bs}; double d = Dist(m, a + (b - a) * SegT(a, b, m)); auto it = want.find(FineGround::Key(bx, bz));
                    if (it == want.end()) want[FineGround::Key(bx, bz)] = d; else it->second = std::min(it->second, d);
                }
        }
    }
    std::vector<std::pair<double, int64_t>> order; for (auto& kv : want) order.push_back({kv.second, kv.first});
    std::sort(order.begin(), order.end()); if (order.size() > maxBlocks) order.resize(maxBlocks);
    std::map<int, std::vector<int>> byRow; for (auto& o : order) byRow[(int)(o.second / 65536)].push_back((int)(o.second % 65536));
    std::vector<float> buf;
    for (auto& kv : byRow) {   // a run of blocks side by side is read a row at a time
        int bz = kv.first; std::vector<int>& cols = kv.second; std::sort(cols.begin(), cols.end());
        for (size_t a = 0; a < cols.size();) {
            size_t b = a; while (b + 1 < cols.size() && cols[b + 1] == cols[b] + 1) b++;
            int i0 = cols[a] * B, i1 = std::min(w, (cols[b] + 1) * B), n = i1 - i0; buf.assign((size_t)n * B, NaN); bool ok = true;
            for (int r = 0; r < B && ok; r++) { int k = bz * B + r; if (k >= h) break; ok = row(k, i0, n, buf.data() + (size_t)r * n); }
            if (ok) for (size_t c = a; c <= b; c++) {
                std::vector<float> blk((size_t)B * B, NaN); int cx = cols[c] * B - i0;
                for (int r = 0; r < B; r++) for (int i = 0; i < B && cx + i < n; i++) { float v = buf[(size_t)r * n + cx + i]; blk[(size_t)r * B + i] = std::isfinite(v) ? v : NaN; }
                f->blocks[FineGround::Key(cols[c], bz)] = std::move(blk);
            }
            a = b + 1;
        }
    }
    return f;
}
bool SameGround(const FineGround& a, const FineGround& b, float tol) {
    if (a.blocks.size() != b.blocks.size() || a.step != b.step || a.x0 != b.x0 || a.z0 != b.z0 || a.B != b.B) return false;
    for (auto& kv : a.blocks) {
        auto it = b.blocks.find(kv.first); if (it == b.blocks.end()) return false;
        const std::vector<float>& p = kv.second; const std::vector<float>& q = it->second;
        for (size_t i = 0; i < p.size(); i++) if (!(std::fabs(p[i] - q[i]) < tol) && !(std::isnan(p[i]) && std::isnan(q[i]))) return false;
    }
    return true;
}

namespace {
RoadCondition Survey1(const RoadCondIn& in, double step, const std::function<float(double, double)>& Ht, const RoadCondParams& P) {
    RoadCondition rc; rc.id = in.id; rc.name = in.name; rc.key = in.key; rc.pts = in.pts; rc.width = in.width; rc.res = step; rc.seesRuts = step <= 0.3;
    Line ln(in.pts); double L = ln.L(); rc.len = L;
    if (L < 1 || step <= 0) return rc;
    // ---- the ribbon: ni stations along, nj across
    const double ds = std::max(0.25, step / 2); const int ni = (int)std::floor(L / ds) + 1, nj = std::max(4, (int)std::lround(in.width / ds)); const double dl = in.width / nj;
    std::vector<float> y((size_t)ni * nj); std::vector<V2> at(ni), left(ni); std::vector<double> off(nj);
    for (int j = 0; j < nj; j++) off[j] = -in.width / 2 + (j + 0.5) * dl;
    for (int i = 0; i < ni; i++) {
        double s = std::min(L, i * ds); at[i] = ln.At(s); V2 d = ln.Dir(s); left[i] = {d.z, -d.x};
        for (int j = 0; j < nj; j++) { V2 q = at[i] + left[i] * off[j]; y[(size_t)i * nj + j] = Ht(q.x, q.z); }
    }
    // ---- what the road is meant to be at each station: a straight line across, its slope the median of the slopes between
    // samples well apart (Theil-Sen), its height a little above the median: ruts, the commonest damage, can take up nearly half
    // a lane's width and should not pull it down; heaps are few
    std::vector<float> c(ni, NaN), k(ni, NaN); int good = 0;
    { std::vector<double> X, Y; std::vector<float> sl, h;
    for (int i = 0; i < ni; i++) {
        X.clear(); Y.clear(); for (int j = 0; j < nj; j++) { float v = y[(size_t)i * nj + j]; if (!std::isnan(v)) X.push_back(off[j]), Y.push_back(v); }
        if ((int)X.size() * 2 < nj || X.size() < 3) continue;
        sl.clear(); for (size_t a = 0; a < X.size(); a++) for (size_t b = a + 1; b < X.size(); b++) if (X[b] - X[a] >= in.width / 3) sl.push_back((float)((Y[b] - Y[a]) / (X[b] - X[a])));
        if (sl.empty()) continue;
        float b = Median(sl); h.clear(); for (size_t m = 0; m < X.size(); m++) h.push_back((float)(Y[m] - b * X[m]));
        size_t q = std::min(h.size() - 1, (size_t)(h.size() * 0.6)); std::nth_element(h.begin(), h.begin() + q, h.end());
        c[i] = h[q]; k[i] = b; good++;
    } }
    if (good * 2 < ni) return rc;
    rc.known = true;
    std::vector<float> cs = Smooth(c, std::max(2, (int)std::lround(P.smooth / 2 / ds))), ks = Smooth(k, std::max(2, (int)std::lround(2.0 / ds)));
    std::vector<float> r((size_t)ni * nj, NaN);
    for (int i = 0; i < ni; i++) for (int j = 0; j < nj; j++) { float v = y[(size_t)i * nj + j]; if (!std::isnan(v) && !std::isnan(cs[i]) && !std::isnan(ks[i])) r[(size_t)i * nj + j] = v - cs[i] - ks[i] * (float)off[j]; }
    auto Spot = [&](SpotKind kind, double si, double o, double depth, double len, double wid, double area, double vol, double sev, double s0, double s1) {
        RoadSpot p; p.kind = kind; p.s = Cl(si, 0, L); p.off = o; int i = (int)Cl(std::lround(p.s / ds), 0, ni - 1); p.p = ln.At(p.s) + left[i] * o;
        p.depth = depth; p.len = len; p.wid = wid; p.area = area; p.vol = vol; p.sev = Clamp01(sev); p.s0 = Cl(s0, 0, L); p.s1 = Cl(s1, 0, L); rc.spots.push_back(p);
    };
    // ---- dips and heaps: patches of the left-over that go deeper (higher) than minDepth, grown to half of it
    std::vector<int> lab((size_t)ni * nj, -1); std::vector<char> edgeCell((size_t)ni * nj, 0); std::vector<int> q;
    const float lo = (float)(P.minDepth * 0.5);
    for (int sign = -1; sign <= 1; sign += 2)
        for (size_t start = 0; start < r.size(); start++) {
            if (lab[start] >= 0 || std::isnan(r[start]) || r[start] * sign <= lo) continue;
            q.assign(1, (int)start); lab[start] = (int)start; size_t h = 0; double ext = 0, sw = 0, si = 0, so = 0, vol = 0; int i0 = ni, i1 = -1, j0 = nj, j1 = -1, n = 0;
            std::vector<int> rowsTouch; int touch = 0;
            while (h < q.size()) {
                int cix = q[h++], i = cix / nj, j = cix % nj; float v = r[cix] * sign; n++; ext = std::max(ext, (double)v); vol += v * ds * dl; sw += v; si += v * i; so += v * off[j];
                i0 = std::min(i0, i); i1 = std::max(i1, i); j0 = std::min(j0, j); j1 = std::max(j1, j); if (j == 0 || j == nj - 1) touch++;
                const int nb[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                for (auto& d : nb) { int a = i + d[0], b = j + d[1]; if (a < 0 || b < 0 || a >= ni || b >= nj) continue; size_t e = (size_t)a * nj + b; if (lab[e] < 0 && !std::isnan(r[e]) && r[e] * sign > lo) { lab[e] = (int)start; q.push_back((int)e); } }
            }
            if (ext < P.minDepth || n < 2) continue;
            double len = (i1 - i0 + 1) * ds, wid = (j1 - j0 + 1) * dl, area = n * ds * dl;
            bool elong = len >= 3 && len >= 2.5 * wid, edge = elong && touch * 2 > (i1 - i0 + 1);
            SpotKind kd = edge ? SpotKind::Edge : elong && wid <= 1.8 ? (sign < 0 ? SpotKind::Rut : SpotKind::Ridge) : (sign < 0 ? SpotKind::Pothole : SpotKind::Heap);
            double sev = kd == SpotKind::Edge ? 0.5 * ext / 0.6 : kd == SpotKind::Pothole || kd == SpotKind::Rut ? ext / 0.2 : ext / 0.3;
            if (edge) for (size_t m = 0; m < q.size(); m++) edgeCell[q[m]] = 1;
            Spot(kd, si / sw * ds, so / sw, sign * ext, len, wid, area, vol, sev, i0 * ds, i1 * ds);
        }
    // ---- washboard: a regular up and down of the road's middle profile, three waves and more
    std::vector<float> prof(ni, NaN);
    { std::vector<float> w; for (int i = 0; i < ni; i++) { w.clear(); for (int j = 0; j < nj; j++) { float v = r[(size_t)i * nj + j]; if (!std::isnan(v)) w.push_back(v); } if ((int)w.size() * 2 >= nj) prof[i] = Median(w); } }
    {
        struct Ex { int i; float v; }; std::vector<Ex> ex; const float hy = (float)(P.washMin * 0.4); int dir = 0; Ex cur{-1, 0}, hi{-1, 0}, lo{-1, 0};
        for (int i = 0; i < ni; i++) {   // turning points, each at least hy from the last
            float v = prof[i]; if (std::isnan(v)) { if (dir) ex.push_back(cur); ex.push_back({i, NaN}); hi.i = -1; dir = 0; continue; }
            if (hi.i < 0) { hi = lo = {i, v}; continue; }
            if (!dir) {
                if (v > hi.v) hi = {i, v};
                if (v < lo.v) lo = {i, v};
                if (hi.v - v > hy && hi.i > lo.i) { ex.push_back(hi); cur = {i, v}; dir = -1; }
                else if (v - lo.v > hy && lo.i > hi.i) { ex.push_back(lo); cur = {i, v}; dir = 1; }
            } else if (dir > 0) { if (v > cur.v) cur = {i, v}; else if (cur.v - v > hy) { ex.push_back(cur); cur = {i, v}; dir = -1; } }
            else { if (v < cur.v) cur = {i, v}; else if (v - cur.v > hy) { ex.push_back(cur); cur = {i, v}; dir = 1; } }
        }
        for (size_t a = 0; a + 1 < ex.size();) {
            size_t b = a;   // a run of turning points with waves short and high enough
            while (b + 1 < ex.size() && !std::isnan(ex[b].v) && !std::isnan(ex[b + 1].v) && (ex[b + 1].i - ex[b].i) * ds <= 2.5 && std::fabs(ex[b + 1].v - ex[b].v) >= 0.6 * P.washMin) b++;
            if (b - a >= 6) {
                // regular: whole waves (two turning points on: what sampling does to a short wave evens out over two) of much the same length
                std::vector<float> amp, wave; for (size_t m = a; m < b; m++) { amp.push_back(std::fabs(ex[m + 1].v - ex[m].v)); if (m + 2 <= b) wave.push_back((float)((ex[m + 2].i - ex[m].i) * ds)); }
                float am = Median(amp), wl = Median(wave); for (auto& x : wave) x = std::fabs(x - wl); float spread = Median(wave) / wl;
                if (am >= P.washMin && spread < 0.25) { double s0 = ex[a].i * ds, s1 = ex[b].i * ds; Spot(SpotKind::Washboard, (s0 + s1) / 2, 0, am, s1 - s0, in.width, (s1 - s0) * in.width, 0, am / 0.08, s0, s1); }
            }
            a = b + 1;
        }
    }
    // ---- side slope
    for (int i = 0; i < ni;) {
        if (std::isnan(ks[i]) || std::fabs(ks[i]) <= P.maxCross) { i++; continue; }
        int e = i; float worst = ks[i]; while (e + 1 < ni && !std::isnan(ks[e + 1]) && std::fabs(ks[e + 1]) > P.maxCross && (ks[e + 1] > 0) == (ks[i] > 0)) { e++; if (std::fabs(ks[e]) > std::fabs(worst)) worst = ks[e]; }
        if ((e - i) * ds >= 4) Spot(SpotKind::CrossSlope, (i + e) * ds / 2, 0, worst, (e - i) * ds, in.width, (e - i) * ds * in.width, 0, 0.25 + (std::fabs(worst) - P.maxCross) / 0.1, i * ds, e * ds);
        i = e + 1;
    }
    // ---- the stretches (and the grade sticks: where along the road each stands, and its height)
    std::vector<std::pair<double, double>> sticks;
    for (size_t m = 0; m < in.grade.size() && m < in.pts.size(); m++) if (std::isfinite(in.grade[m])) sticks.push_back({rc.Along(in.pts[m]), in.grade[m]});
    int nst = std::max(1, (int)std::lround(L / P.stretch)); double sl = L / nst;
    for (int t = 0; t < nst; t++) {
        RoadStretch st; st.s0 = t * sl; st.s1 = t + 1 == nst ? L : (t + 1) * sl; st.line = ln.Piece(st.s0, st.s1);
        int a = (int)std::ceil(st.s0 / ds - 1e-9), b = std::min(ni - 1, (int)std::floor(st.s1 / ds + 1e-9)); double sq = 0; int n = 0;
        for (int i = a; i <= b; i++) {
            if (!std::isnan(ks[i])) st.cross = std::max(st.cross, (double)std::fabs(ks[i]));
            for (int j = 0; j < nj; j++) { size_t e = (size_t)i * nj + j; float v = r[e]; if (std::isnan(v) || edgeCell[e]) continue; sq += v * v; n++; st.dip = std::min(st.dip, (double)v); st.bump = std::max(st.bump, (double)v); }
        }
        st.rms = n ? std::sqrt(sq / n) : 0;
        int ia = std::max(0, a), ib = std::max(ia, b); if (!std::isnan(cs[ia]) && !std::isnan(cs[ib]) && ib > ia) st.grade = (cs[ib] - cs[ia]) / ((ib - ia) * ds);
        for (auto& gs : sticks) if (gs.first >= st.s0 && gs.first < st.s1 + (t + 1 == nst ? 1e-6 : 0)) { int i = (int)Cl(std::lround(gs.first / ds), 0, ni - 1); if (!std::isnan(cs[i])) { st.toGrade += cs[i] - gs.second; st.sticks++; } }
        if (st.sticks) st.toGrade /= st.sticks;
        for (auto& p : rc.spots) if (p.s1 >= st.s0 && p.s0 <= st.s1) { if (p.kind == SpotKind::Rut) st.rut = std::max(st.rut, -p.depth); if (p.kind == SpotKind::Washboard) st.wash = std::max(st.wash, p.depth); }
        double cm = 100;
        st.score = Cl(6 * st.rms * cm + 2 * std::max(0.0, -st.dip * cm - 2) + 1.5 * std::max(0.0, st.bump * cm - 2) + 6 * std::max(0.0, st.cross * 100 - 4) + 5 * st.wash * cm, 0, 100);
        st.level = st.score < 15 ? 0 : st.score < 35 ? 1 : st.score < 60 ? 2 : 3;
        rc.stretches.push_back(std::move(st));
    }
    { std::vector<double> sc; for (auto& st : rc.stretches) sc.push_back(st.score); std::sort(sc.rbegin(), sc.rend()); size_t m = std::max<size_t>(1, sc.size() / 4); double a = 0; for (size_t i = 0; i < m; i++) a += sc[i]; rc.score = a / m; }
    rc.level = rc.score < 15 ? 0 : rc.score < 35 ? 1 : rc.score < 60 ? 2 : 3;
    std::stable_sort(rc.spots.begin(), rc.spots.end(), [](const RoadSpot& a, const RoadSpot& b) { return a.sev != b.sev ? a.sev > b.sev : a.area > b.area; });
    if (rc.spots.size() > 300) rc.spots.resize(300);
    return rc;
}

}  // namespace
RoadCondition SurveyRoad(const RoadCondIn& in, const NavGrid& g, const RoadCondParams& P) {
    if (g.w < 2 || g.h < 2 || g.y.size() != (size_t)g.w * g.h) { RoadCondition rc; rc.id = in.id; rc.name = in.name; rc.key = in.key; rc.pts = in.pts; rc.width = in.width; rc.len = Line(in.pts).L(); return rc; }
    return Survey1(in, g.step, [&](double x, double z) { return Height(g, x, z); }, P);
}
RoadCondition SurveyRoad(const RoadCondIn& in, const FineGround& g, const RoadCondParams& P) {
    const float* last = nullptr; int lx = -1, lz = -1; const int B = g.B;   // (the block read last: most lookups are in it)
    auto cell = [&](int i, int k) -> float {
        if (i < 0 || k < 0 || i >= g.w || k >= g.h) return NaN;
        int bx = i / B, bz = k / B; if (bx != lx || bz != lz) { last = g.Block(bx, bz); lx = bx; lz = bz; }
        return last ? last[(size_t)(k % B) * B + i % B] : NaN;
    };
    return Survey1(in, g.step, [&](double x, double z) {
        double fx = (x - g.x0) / g.step, fz = (z - g.z0) / g.step; int i = (int)std::floor(fx), k = (int)std::floor(fz); double u = fx - i, v = fz - k;
        float a = cell(i, k), b = cell(i + 1, k), c = cell(i, k + 1), d = cell(i + 1, k + 1);
        return (float)((a * (1 - u) + b * u) * (1 - v) + (c * (1 - u) + d * u) * v);
    }, P);
}

std::shared_ptr<RoadConds> SurveyRoads(const std::vector<RoadCondIn>& roads, const NavGrid& g, const FineGround* fine, const RoadCondParams& prm) {
    auto t0 = std::chrono::steady_clock::now(); auto out = std::make_shared<RoadConds>();
    for (auto& r : roads) out->roads.push_back(fine && fine->Covers(r.pts, r.width / 2 + 0.5) ? SurveyRoad(r, *fine, prm) : SurveyRoad(r, g, prm));
    out->ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return out;
}

Json RoadCondJ(const RoadCondition& c, size_t maxSpots) {
    auto R = [](double v, double k) { return std::round(v * k) / k; };
    Json o = Json::Obj(); o.Set("id", c.id); o.Set("name", c.name); o.Set("known", c.known); o.Set("len", R(c.len, 10)); o.Set("width", c.width);
    o.Set("res", c.res); o.Set("seesRuts", c.seesRuts); o.Set("score", R(c.score, 1)); o.Set("level", c.level);
    Json st = Json::Arr();
    for (auto& t : c.stretches) {
        Json x = Json::Obj(); x.Set("s0", R(t.s0, 10)); x.Set("s1", R(t.s1, 10)); x.Set("score", R(t.score, 1)); x.Set("level", t.level);
        if (t.sticks) x.Set("toGrade", R(t.toGrade, 100));
        x.Set("rms", R(t.rms, 1000)); x.Set("rut", R(t.rut, 100)); x.Set("cross", R(t.cross, 1000)); x.Set("grade", R(t.grade, 1000));
        Json l = Json::Arr(); for (V2 p : t.line) { Json q = Json::Arr(); q.Push(R(p.x, 10)); q.Push(R(p.z, 10)); l.Push(q); } x.Set("pts", l); st.Push(x);
    }
    o.Set("stretches", st);
    Json sp = Json::Arr();
    for (size_t i = 0; i < c.spots.size() && i < maxSpots; i++) {
        const RoadSpot& p = c.spots[i]; Json x = Json::Obj(); x.Set("i", (int)i); x.Set("kind", SpotKindName(p.kind)); x.Set("x", R(p.p.x, 10)); x.Set("z", R(p.p.z, 10));
        x.Set("s", R(p.s, 10)); x.Set("s0", R(p.s0, 10)); x.Set("s1", R(p.s1, 10)); x.Set("off", R(p.off, 10)); x.Set("depth", R(p.depth, 1000));
        x.Set("len", R(p.len, 10)); x.Set("wid", R(p.wid, 10)); x.Set("vol", R(p.vol, 100)); x.Set("sev", R(p.sev, 100)); sp.Push(x);
    }
    o.Set("spots", sp); o.Set("nSpots", (int)c.spots.size());
    return o;
}

// ---------------------------------------------------------------------------------------------------------------
// the board's side: when to work it out, what the page gets, the roll / regrade button
std::shared_ptr<const RoadConds> Board::RoadCond() { std::lock_guard<std::mutex> l(mu); return conds; }
std::vector<std::vector<V2>> Board::RoadLines() {
    std::lock_guard<std::mutex> l(mu); std::vector<std::vector<V2>> o;
    for (auto& r : staked) o.push_back(r.pts);
    for (auto& r : roads) o.push_back(r.pts);
    return o;
}
void Board::PumpCond() {
    if (condOut) { std::lock_guard<std::mutex> l(condOut->mu); if (condOut->fresh) { condOut->fresh = false; if (condOut->cond && condOut->cond->ver > condSkip) conds = condOut->cond; condBusy = false; } }
    if (!condDirty || condBusy || !navGrid) return;
    if (graphDirty || gridDirty || netBusy) return;    // a new net is on its way: it says which "auto" roads are one lane
    if (conds && now < condAt + 2 && now >= condAt) return;
    std::vector<RoadCondIn> in; size_t k = 0;   // in the net's order: staked, then drawn
    auto lanesOf = [&](int lanes) { if (!lanes && net && k < net->info.size()) lanes = net->info[k].oneLane ? 1 : 2; return lanes == 2 ? 8.0 : 4.0; };
    for (auto& r : staked) {
        if (LeftOut(r.key)) { k++; continue; }   // (its copy on the board is read instead, or it was deleted)
        auto p = prefs.find(r.key); RoadCondIn x; x.id = r.id; x.key = r.key; x.name = p != prefs.end() && !p->second.name.empty() ? p->second.name : r.name;
        x.pts = r.pts; x.grade = r.grade; x.width = lanesOf(p == prefs.end() ? 0 : p->second.lanes); in.push_back(std::move(x)); k++;
    }
    for (auto& r : roads) { RoadCondIn x; x.id = r.id; x.name = r.name; x.pts = r.pts; x.width = r.oneLane ? 4 : 8; in.push_back(std::move(x)); k++; }
    if (!worker) worker = std::make_unique<NavWorker>(ownThread);
    if (!condOut) condOut = std::make_shared<CondOut>();
    condDirty = false; condBusy = true; condAt = now; int ver = ++condVer;
    auto out = condOut; auto grid = navGrid; auto fine = fineGround;
    worker->Post([=] {
        auto c = SurveyRoads(in, *grid, fine.get()); c->ver = ver;
        std::lock_guard<std::mutex> l(out->mu); out->cond = c; out->fresh = true;
    });
    if (!ownThread) { std::lock_guard<std::mutex> l(condOut->mu); if (condOut->fresh) { condOut->fresh = false; if (condOut->cond && condOut->cond->ver > condSkip) conds = condOut->cond; condBusy = false; } }
}
Json CondJOf(const RoadConds& c, bool hooked) {
    Json o = Json::Obj(), a = Json::Arr(); o.Set("ver", c.ver); o.Set("ms", std::round(c.ms * 10) / 10);
    for (auto& r : c.roads) a.Push(RoadCondJ(r));
    o.Set("roads", std::move(a)); o.Set("hooked", hooked); return o;
}
Json Board::CondJ() const { return CondJOf(*conds, (bool)fixHook); }
Json Board::RoadFix(const Json& c) {
    auto err = [](const std::string& e) { Json o = Json::Obj(); o.Set("ok", false); o.Set("error", e); return o; };
    if (!conds) return err("the roads' condition is not known yet");
    const RoadCondition* r = conds->Find((int)c["road"].Num()); if (!r) return err("no such road");
    RoadFixAsk q; q.road = r->id; q.how = c["how"].Str();
    if (c.Has("spot")) {
        int i = (int)c["spot"].Num(); if (i < 0 || i >= (int)r->spots.size()) return err("no such spot");
        const RoadSpot& p = r->spots[i]; q.spot = i; q.kind = p.kind; q.depth = p.depth; q.vol = p.vol; q.p = p.p;
        q.s0 = std::max(0.0, p.s0 - 3); q.s1 = std::min(r->len, p.s1 + 3);
        if (q.how.empty()) q.how = p.kind == SpotKind::Heap || p.kind == SpotKind::CrossSlope || p.kind == SpotKind::Edge || (p.kind == SpotKind::Ridge && p.depth > 0.15) ? "regrade" : "roll";
    } else {
        q.s0 = Cl(c["s0"].Num(), 0, r->len); q.s1 = Cl(c.Has("s1") ? c["s1"].Num() : r->len, q.s0, r->len);
        Line ln(r->pts); q.p = ln.At((q.s0 + q.s1) / 2); if (q.how.empty()) q.how = "regrade";
    }
    if (q.how != "roll" && q.how != "regrade") return err("how: roll or regrade");
    if (fixHook) return fixHook(q);
    Json o = Json::Obj(); o.Set("ok", true); o.Set("queued", false); o.Set("how", q.how); o.Set("s0", q.s0); o.Set("s1", q.s1);
    if (q.how == "regrade") for (auto& j : gradeJobs) if (j.road == q.road) {   // the road's grading job (board_works.cpp): it grades the whole road
        if (j.active) { o.Set("queued", true); o.Set("note", j.name + " is grading it already"); return o; }
        Json s = Json::Obj(); s.Set("op", "grade.start"); s.Set("id", j.id); Json a = WorksCommand(s);
        if (!a["ok"].Bool()) return a;
        o.Set("queued", true); o.Set("job", j.id); o.Set("note", j.name + " started: the dozer grades " + r->name); return o;
    }
    Log(0, "%s: %s %.0f-%.0f m asked for; no %s job does it yet", r->name.c_str(), q.how.c_str(), q.s0, q.s1, q.how == "roll" ? "roller" : "grading");
    o.Set("note", q.how == "roll" ? "Noted. No roller job can take it yet" : "No grading job for " + r->name + " yet: set one up under Road works"); return o;
}
}  // namespace fb
