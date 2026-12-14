// how good are the routes over Kyle's own ground? Planner only, nothing is driven.  bench.exe <real.bin>
#include "../src/nav.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
using namespace fb;
struct M { double len = 0, up = 0, down = 0, steepUp = 0, steepDn = 0, cross = 0, wet = 0, bog = 0, road = 0, tree = 99, hardUp = 0, t = 0; int n = 0, fail = 0; };
static std::vector<float> bogD; static std::vector<float> bogH;
int main(int c, char** a) {
    FILE* f = fopen(a[1], "rb"); int w, h, k, nr; double st, x0, z0; size_t g0 = fread(&w, 4, 1, f); g0 = fread(&h, 4, 1, f); g0 = fread(&st, 8, 1, f); g0 = fread(&x0, 8, 1, f); g0 = fread(&z0, 8, 1, f);
    std::vector<float> Y(w * h), W(w * h); g0 = fread(Y.data(), 4, w * h, f); g0 = fread(W.data(), 4, w * h, f); g0 = fread(&k, 4, 1, f); std::vector<float> t(k * 2); g0 = fread(t.data(), 4, k * 2, f);
    NavGrid g; g.w = w / 2; g.h = h / 2; g.step = 2 * st; g.x0 = x0; g.z0 = z0; for (int z = 0; z < g.h; z++) for (int x = 0; x < g.w; x++) { g.y.push_back(Y[z * 2 * w + x * 2]); g.water.push_back(W[z * 2 * w + x * 2]); }
    for (int i = 0; i < k; i++) g.trees.push_back({t[i * 2], t[i * 2 + 1]});
    std::vector<RoadIn> roads; g0 = fread(&nr, 4, 1, f); for (int i = 0; i < nr; i++) { int q[3]; g0 = fread(q, 4, 3, f); std::vector<float> p(q[2] * 2); g0 = fread(p.data(), 4, q[2] * 2, f); RoadIn r; r.lanes = 0; for (int j = 0; j < q[2]; j++) r.pts.push_back({p[j * 2], p[j * 2 + 1]}); roads.push_back(r); } fclose(f);
    auto G = MakeCostGrid(g); auto N = BuildNet(roads, G.get());
    // how near standing water, and how far above it: worked out here on its own, not with the planner's layer
    int R = (int)std::ceil(6 / G->step); auto boggy = [&](V2 p) { int cx = (int)std::lround((p.x - G->x0) / G->step), cz = (int)std::lround((p.z - G->z0) / G->step); float y = G->y[cz * G->w + cx]; if (G->water[cz * G->w + cx] > .05f) return true;
        for (int z = -R; z <= R; z++) for (int x = -R; x <= R; x++) { int X = cx + x, Z = cz + z; if (X < 0 || Z < 0 || X >= G->w || Z >= G->h || std::hypot(x, z) * G->step > 6) continue; int i = Z * G->w + X; if (G->water[i] > .05f && y - (G->y[i] + G->water[i]) < .4f) return true; } return false; };
    auto run = [&](V2 A, double ah, V2 B, double bh, bool hasH, bool loaded, M& m, bool show) {
        RouteAsk q; q.from = A; q.h = ah; q.to = B; q.toH = bh; q.hasH = hasH; q.radius = 9;
#ifdef TERRAIN
        q.loaded = loaded;
#endif
        RouteAnswer r = PlanRoute(q, *N, *G); if (!r.ok) { m.fail++; if (show) printf("    no way: %s\n", r.why.c_str()); return; }
        m.n++; M o; auto& p = r.path; for (double s = 0; s + 1 <= p.Length(); s += 1) {
            V2 u = p.At(s), v = p.At(s + 1), d = v - u; double L = Len(d); if (L < .2) continue; d = d * (1 / L); int i = G->At(u); double al = G->gx[i] * d.x + G->gz[i] * d.z, cr = std::fabs(G->gx[i] * d.z - G->gz[i] * d.x);
            o.len += 1; if (al > 0) o.up += al; else o.down -= al; o.steepUp = std::max(o.steepUp, al); o.steepDn = std::max(o.steepDn, -al); o.cross = std::max(o.cross, cr); if (al > .18) o.hardUp += 1; if (G->water[i] > .05) o.wet += 1; if (boggy(u)) o.bog += 1; o.tree = std::min(o.tree, (double)G->treeD[i]); }
        for (size_t i = 0; i + 1 < p.pts.size(); i++) if (p.pts[i].road) o.road += p.pts[i + 1].s - p.pts[i].s;
        if (getenv("DUMP") && !show) printf("T %d %.0f %.0f %.1f %.1f %.1f %.1f %.3f %.3f %.3f %.0f\n", (int)loaded, A.x, A.z, o.len, o.up, o.hardUp, o.bog, o.steepUp, o.steepDn, o.cross, o.road);
        m.len += o.len; m.up += o.up; m.down += o.down; m.steepUp += o.steepUp; m.steepDn += o.steepDn; m.cross += o.cross; m.wet += o.wet; m.bog += o.bog; m.road += o.road; m.tree = std::min(m.tree, o.tree); m.hardUp += o.hardUp; m.t += r.ms;
        if (show && getenv("SEGS")) { for (size_t i = 0; i + 1 < p.pts.size();) { size_t j = i; while (j + 1 < p.pts.size() && p.pts[j].road == p.pts[i].road) j++;
            double cr = 0, up = 0, at = 0, cost = 0; for (double s = p.pts[i].s; s + 1 <= p.pts[j].s; s += 1) { V2 u = p.At(s), d = p.At(s + 1) - u; double L = Len(d); if (L < .2) continue; d = d * (1 / L); int k = G->At(u); double c = std::fabs(G->gx[k] * d.z - G->gz[k] * d.x); if (c > cr) cr = c, at = s; up = std::max(up, G->gx[k] * d.x + G->gz[k] * d.z); double m = G->Mul(u, d, p.pts[i].road); cost += m < 0 ? 20 : m; }
            V2 a = p.pts[i].p, b = p.pts[j].p, w = p.At(at); printf("      %s s %.0f-%.0f (%.0f,%.0f)->(%.0f,%.0f) cost %.0f, up %.2f, across %.2f at s %.0f (%.0f,%.0f)\n", p.pts[i].road ? "road" : "open", p.pts[i].s, p.pts[j].s, a.x, a.z, b.x, b.z, cost, up, cr, at, w.x, w.z); i = j; } }
        if (show) printf("    %.0f m, climbs %.0f m, steepest up %.2f down %.2f across %.2f, %.0f m steeper than 18%% up, %.0f m boggy or wet, %.0f%% by road, %.0f ms\n", o.len, o.up, o.steepUp, o.steepDn, o.cross, o.hardUp, o.bog, 100 * o.road / o.len, r.ms); };
    if (c > 2) {   // his places: kind name x z h
        FILE* q = fopen(a[2], "r"); char k[20], nm[40]; double x, z, h, dx = 0, dz = 0, dh = 0; bool dig = false;
        while (fscanf(q, "%19s %39s %lf %lf %lf", k, nm, &x, &z, &h) == 5) { PlaceKind K = k[1] == 'i' ? PlaceKind::Dig : k[0] == 'l' ? PlaceKind::Load : k[0] == 'd' ? PlaceKind::Dump : PlaceKind::Park; if (K == PlaceKind::Dig) dx = x, dz = z, dh = h, dig = true;
            Spot s = FindSpot(*G, K, {x, z}, h * DEG, K == PlaceKind::Load ? 10 : 24); Spot b = CheckSpot(*G, K, s.p, s.h); printf("%s: level %d, score %.1f", nm, s.level, s.score); for (auto& t : s.notes) printf("; %s", t.c_str()); if (s.better) printf("  -> %.1f,%.1f facing %.0f (level %d, %.1f)", s.p.x, s.p.z, s.h / DEG, b.level, b.score); printf("\n"); }
        if (dig) { Spot s = PlanLoad(*G, N.get(), {dx, dz}, dh * DEG); printf("load spot it would plan for the dig: %.1f,%.1f facing %.0f, level %d, score %.1f%s%s\n", s.p.x, s.p.z, s.h / DEG, s.level, s.score, s.notes.empty() ? "" : "; ", s.notes.empty() ? "" : s.notes[0].c_str()); } return 0;
    }
    for (int ld = 0; ld < 2; ld++) { M m; printf("%s\n", ld ? "LOADED" : "EMPTY"); printf("  mine to the sell site\n"); run({378.6, -531.1}, -73.3 * DEG, {290.7, 202.6}, 0, false, ld, m, true); printf("  sell site to the mine\n"); run({290.7, 202.6}, 0, {378.6, -531.1}, -73.3 * DEG, true, ld, m, true);
        M q; srand(7); std::vector<V2> ok; while (ok.size() < (getenv("DUMP") ? 400 : 80)) { V2 p{G->x0 + 20 + (G->w * G->step - 40) * rand() / RAND_MAX, G->z0 + 20 + (G->h * G->step - 40) * rand() / RAND_MAX}; int i = G->At(p); if (G->water[i] > .02 || G->treeD[i] < 6 || G->ledgeD[i] < 6 || std::hypot(G->gx[i], G->gz[i]) > .15) continue; ok.push_back(p); }
        for (size_t i = 0; i + 1 < ok.size(); i += 2) run(ok[i], HeadingOf(ok[i + 1] - ok[i]), ok[i + 1], 0, false, ld, q, false);
        double n = std::max(1, q.n); printf("  40 random trips: %d found, %d no way; on average %.0f m, climb %.1f m, steepest up %.2f, down %.2f, across %.2f, %.1f m over 18%% up, %.1f m boggy or wet (%.1f in water), %.0f%% by road, %.0f ms\n", q.n, q.fail, q.len / n, q.up / n, q.steepUp / n, q.steepDn / n, q.cross / n, q.hardUp / n, q.bog / n, q.wet / n, 100 * q.road / std::max(1., q.len), q.t / n); }
}
