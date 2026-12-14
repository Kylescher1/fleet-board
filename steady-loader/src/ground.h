// Steady Loader: where the pile begins. No game memory here: the simulator runs the same code on a copy of a real pit.
#pragma once
#include "core.h"
namespace sl {
inline double Median(std::vector<double> v) { std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end()); return v[v.size() / 2]; }
inline double MedianSmall(double a[3], int n) {
    if (n == 2) return a[0] < a[1] ? a[1] : a[0];
    if (a[0] > a[1]) std::swap(a[0], a[1]);
    if (a[1] > a[2]) std::swap(a[1], a[2]);
    if (a[0] > a[1]) std::swap(a[0], a[1]);
    return a[1];
}
// Where the pile begins on the dig line through p facing h, and the level it stands on. The board's dig place may be anywhere
// on the pile's near side, so this takes level ground behind it first, then goes forward to the first rise.
template <class G> bool FindFoot(const G& ground, V2 p, double h, Site& s) {
    constexpr double ST = 0.5; constexpr int N = 85;        // from 32 m before p to 10 m past it
    double y[N];
    V2 f = Dir(h), l = Left(h);
    for (int i = 0; i < N; i++) {
        V2 base = p + f * (-32 + i * ST);
        double a[3]; int na = 0;
        for (double x : {-1.0, 0.0, 1.0}) { double q; if (ground(base + l * x, q)) a[na++] = q; }
        if (na < 2) return false;
        y[i] = MedianSmall(a, na);
    }
    for (int back = 0; back <= 12; back += 4) {             // 8 m of approach ending 5 m before p, or further back when that is on the pile
        int b = (int)((32 - 5 - back) / ST), a = b - 16; if (a < 0) break;
        double sx = 0, sy = 0, sxx = 0, sxy = 0; int n = 0;
        for (int i = a; i <= b; i++) { double x = i * ST; sx += x; sy += y[i]; sxx += x * x; sxy += x * y[i]; n++; }
        double k = (n * sxy - sx * sy) / (n * sxx - sx * sx), c = (sy - k * sx) / n, worst = 0;
        for (int i = a; i <= b; i++) worst = std::max(worst, fabs(y[i] - c - k * i * ST));
        if (fabs(k) > 0.15 || worst > 0.35) continue;       // not a place to drive on
        for (int i = b - 4; i + 2 < N; i++) if (y[i] - c - k * i * ST > 0.3 && y[i + 2] - c - k * (i + 2) * ST > 0.5) {
            double at = i * ST - 0.5;
            s.set = true; s.p = p + f * (at - 32); s.h = h; s.slope = Cl(k, -0.12, 0.12); s.y = c + k * at; return true;
        }
    }
    return false;
}

// The same, and it can stand there: where the ordered line lies on a side slope or behind a hump, the nearest line within 4 m and
// 25 degrees of it on which the loader stands about level. turned: how far it had to go from what was ordered.
template <class G> bool FindDig(const G& ground, V2 p, double h, Site& s) {
    bool got = false; double best = 1e9;
    V2 lh = Left(h);
    for (double off : {0.0, 1.0, -1.0, 2.0, -2.0, 3.0, -3.0, 4.0, -4.0}) for (double turn : {0.0, 12.0, -12.0, 25.0, -25.0}) {
        Site t; double th = h + turn * DEG; if (!FindFoot(ground, p + lh * off, th, t)) continue;
        V2 ft = Dir(t.h);
        double lean = 0; for (double a = -9; a < 0.1; a += 0.75) lean = std::max(lean, SteepFn(ground, Pose{t.p + ft * a, t.h, 0}));
        double far = Dist(t.p, p), c = fabs(off) * 0.6 + fabs(turn) / 12 + 0.15 * far + 1.0 * std::max(0.0, lean / DEG - 11);
        if (c < best) { best = c; s = t; got = true; }
    }
    return got;
}
}  // namespace sl
