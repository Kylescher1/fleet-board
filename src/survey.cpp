#include "survey.h"
#include "roadcond.h"
#include "builds.h"
#include "json.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <numeric>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace fb {
namespace {
// ---- 5c25db8fe242, measured in Kyle's game (December 2026) against the game's own debug dump
// (what moves from build to build is in builds.h; these are the same in both builds there)
constexpr size_t CELL = 32, CELL_IDS = 0x0C, CELL_THICK = 0x10;         // 4 layers: ids (low 5 bits), thicknesses
constexpr size_t MAT_PRICE = 0xC4;   // a material's price; its record's size is the build's (Build::material)
constexpr int STICK_AREAS = 10; constexpr size_t STICK = 24;
constexpr size_t TREE = 736, TREE_STATE = 0xA4, TREE_X = 192, TREE_Z = 208;

constexpr int T = 64, EVERY = 2;                          // samples a tile side; one sample every 2nd cell (0.5 m)
constexpr size_t TILE_BYTES = T * T * 4;                  // u16 height, u8 material, u8 water
constexpr float H_OFF = -300.0f, H_STEP = 0.01f, W_STEP = 0.05f, ORE_STEP = (float)OreGrid::STEP;

long long NowMs() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
template <class V> void Put(std::string& s, V v) { s.append((const char*)&v, sizeof v); }
double FArg(const std::string& q, const char* k, double def) { size_t i = q.find(k); while (i != std::string::npos && i > 0 && q[i - 1] != '&') i = q.find(k, i + 1); return i == std::string::npos ? def : strtod(q.c_str() + i + strlen(k), nullptr); }
uint32_t Arg(const std::string& q, const char* k) { size_t i = q.find(k); return i == std::string::npos ? 0 : (uint32_t)strtoul(q.c_str() + i + strlen(k), nullptr, 10); }
}  // namespace

std::vector<std::vector<int>> ChainSticks(const std::vector<std::pair<double, double>>& p, double maxGap) {
    struct E { double d; int a, b; };
    int n = (int)p.size(); std::vector<E> es;
    double maxGap2 = maxGap * maxGap;
    for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) {
        double dx = p[i].first - p[j].first, dz = p[i].second - p[j].second;
        double d2 = dx * dx + dz * dz;
        if (d2 <= maxGap2) es.push_back({std::sqrt(d2), i, j});
    }
    std::sort(es.begin(), es.end(), [](const E& a, const E& b) { return a.d < b.d; });
    std::vector<int> up(n); std::iota(up.begin(), up.end(), 0);
    auto root = [&](int i) { while (up[i] != i) i = up[i] = up[up[i]]; return i; };
    std::vector<std::vector<int>> nb(n), out;
    for (auto& e : es) {
        if (nb[e.a].size() > 1 || nb[e.b].size() > 1 || root(e.a) == root(e.b)) continue;
        up[root(e.a)] = root(e.b); nb[e.a].push_back(e.b); nb[e.b].push_back(e.a);
    }
    std::vector<char> done(n, 0);
    for (int i = 0; i < n; i++) {
        if (done[i] || nb[i].size() > 1) continue;
        std::vector<int> c; int at = i, from = -1;
        while (at >= 0) { done[at] = 1; c.push_back(at); int nx = -1; for (int k : nb[at]) if (k != from) nx = k; from = at; at = nx; }
        out.push_back(c);
    }
    return out;
}

bool Survey::Read(uint64_t a, void* out, size_t n) const {
#ifdef _WIN32
    if (a < 0x10000 || a > 0x7FFFFFFFFFFFull) return false;
    SIZE_T got = 0; return ReadProcessMemory((HANDLE)proc, (LPCVOID)a, out, n, &got) && got == n;
#else
    (void)a; (void)out; (void)n; return false;
#endif
}
void Survey::Start(void* process, void (*log)(const char*)) {
    Stop();
#ifdef _WIN32
    proc = process ? process : (void*)GetCurrentProcess();
#else
    proc = process;
#endif
    say = log; gen = treeVer = (uint32_t)time(nullptr); run = true; th = std::thread([this] { Loop(); });
}
void Survey::Stop() { run = false; if (th.joinable()) th.join(); }

void Survey::Loop() {
#ifdef _WIN32
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
#endif
    long long next = -7000; uint32_t active = 0;
    while (run) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        long long now = NowMs(); uint32_t load = epoch; uint64_t s = site;
        if (active != load) {
            active = load; next = now - 7000;
            std::lock_guard<std::mutex> l(mu);
            sw = sh = 0; tileVer.clear(); tiles.clear(); trees.clear(); treeVer++;
            features = R"({"ready":false})"; staked.clear(); fine = nullptr;
        }
        bool page = now - askedAt < 12000, board = now - navAskedAt < 2000;   // who wants it: a page with the map, the board's way-finding
        if (!build || !s || !(page || board) || now < next + (page ? 0 : 7000)) continue;
        bool ok = false;
        try { Features(s); ok = Ground(s); Trees(s); if (ok && board && load == epoch) { try { Strips(s); } catch (...) { } MakeNav(load); } } catch (...) { ok = false; }   // (no memory for it: try again later)
        if (ok && !told) { told = true; if (say) { char t[160]; snprintf(t, sizeof t, "survey: the ground read in %lld ms, %d x %d samples, layers %s, water %s", NowMs() - now, sw, sh, cellsKnown ? "yes" : "no", waterKnown ? "yes" : "no"); say(t); } }
        next = NowMs() + (ok ? 3000 : page ? 1000 : -6000);
    }
}

bool Survey::Ground(uint64_t s) {
    uint64_t g = s + build->grid; uint32_t w = 0, h = 0; float cell = 0; int32_t ox = 0, oz = 0;
    if (!Rd(g + build->gW, w) || !Rd(g + build->gH, h) || !Rd(g + build->gCell, cell) || !Rd(g + build->gOX, ox) || !Rd(g + build->gOZ, oz)) return false;
    if (w < 64 || h < 64 || w > 16384 || h > 16384 || !(cell > 0.05f && cell < 4.0f)) return false;
    size_t n = (size_t)w * h; uint64_t cells[2], surf[2], wat[2];
    if (!Rd(g + build->gCells, cells) || !Rd(g + build->gSurface, surf) || !Rd(g + build->gWater, wat)) return false;
    ListEnds(cells, CELL); ListEnds(surf, 4); ListEnds(wat, 4);
    if (surf[1] - surf[0] != n * 4) return false;
    // the heights are enough for the ground; the layers (what each cell is made of) and the water only where they read as a
    // whole grid. Without the layers the ground shows as material 0 and the ore is not known (MakeNav)
    bool layers = cells[1] - cells[0] == n * CELL, water = wat[1] - wat[0] == n * 4;
    cellsKnown = layers; waterKnown = water;

    int nw = (int)(w / EVERY), nh = (int)(h / EVERY), ntw = (nw + T - 1) / T, nth = (nh + T - 1) / T;
    float st = cell * EVERY, nx0 = (ox + 0.5f) * cell, nz0 = (oz + 0.5f) * cell;
    bool fresh = nw != sw || nh != sh || st != step || nx0 != x0 || nz0 != z0;   // (only this thread writes them)
    rowBuf.resize(w * CELL); bandBuf.resize((size_t)ntw * TILE_BYTES); srBuf.resize(w); wrBuf.assign(w, 0.0f);
    if (fresh) {
        std::lock_guard<std::mutex> l(mu);
        sw = nw; sh = nh; tw = ntw; th_ = nth; step = st; x0 = nx0; z0 = nz0; gen++;
        tiles.assign((size_t)tw * th_ * TILE_BYTES, 0); tileVer.assign((size_t)tw * th_, 0);
    }
    if (oreT.size() != (size_t)nw * nh * 3) { oreT.assign((size_t)nw * nh * 3, 0); oreVer++; }   // three values a sample: see survey.h
    oreRow.resize((size_t)nw * 3);
    for (int ty = 0; ty < nth && run; ty++) {
        std::fill(bandBuf.begin(), bandBuf.end(), (uint8_t)0);
        for (int r = 0; r < T && ty * T + r < nh; r++) {
            size_t z = (size_t)(ty * T + r) * EVERY;
            if ((layers && !Read(cells[0] + z * w * CELL, rowBuf.data(), rowBuf.size())) || !Read(surf[0] + z * w * 4, srBuf.data(), w * 4ull)) return false;
            if (!layers) std::fill(rowBuf.begin(), rowBuf.end(), (uint8_t)0);
            if (water && !Read(wat[0] + z * w * 4, wrBuf.data(), w * 4ull)) return false;
            for (int x = 0; x < nw; x++) {
                const uint8_t* c = rowBuf.data() + (size_t)x * EVERY * CELL; float t[4]; memcpy(t, c + CELL_THICK, 16);
                int top = t[3] > 0 ? 3 : t[2] > 0 ? 2 : t[1] > 0 ? 1 : 0;
                float y = srBuf[(size_t)x * EVERY], d = wrBuf[(size_t)x * EVERY];
                if (!std::isfinite(y)) y = 0;
                if (!(d > 0.02f)) d = 0;
                uint8_t* o = bandBuf.data() + (size_t)(x / T) * TILE_BYTES; int k = r * T + x % T;
                uint16_t q = (uint16_t)std::clamp((y - H_OFF) / H_STEP + 0.5f, 0.0f, 65535.0f); memcpy(o + k * 2, &q, 2);
                o[T * T * 2 + k] = c[CELL_IDS + top] & 31;
                // the layers from the top down, as runs: ore on top (0: none), then what is not ore under it, then the ore under that
                float run[3] = {0, 0, 0}; int at = 0;
                for (int L = top; L >= 0; L--) {
                    if (!(t[L] > 0)) continue;
                    bool isOre = oreMask >> (c[CELL_IDS + L] & 31) & 1;
                    if (at == 0 && !isOre) at = 1; else if (at == 1 && isOre) at = 2; else if (at == 2 && !isOre) break;
                    run[at] += t[L];
                }
                for (int k = 0; k < 3; k++) oreRow[(size_t)x * 3 + k] = (uint8_t)(std::isfinite(run[k]) ? std::clamp(run[k] / ORE_STEP + 0.5f, 0.0f, 255.0f) : 0);
                o[T * T * 3 + k] = d > 0 ? (uint8_t)std::clamp(d / W_STEP + 0.5f, 1.0f, 255.0f) : 0;
            }
            uint8_t* to = oreT.data() + (size_t)(ty * T + r) * nw * 3;
            if (memcmp(to, oreRow.data(), (size_t)nw * 3)) { memcpy(to, oreRow.data(), (size_t)nw * 3); oreVer++; }
        }
        {
            std::lock_guard<std::mutex> l(mu); bool any = false;
            for (int tx = 0; tx < ntw; tx++) {
                size_t i = (size_t)ty * tw + tx; uint8_t* to = tiles.data() + i * TILE_BYTES; const uint8_t* from = bandBuf.data() + tx * TILE_BYTES;
                if (tileVer[i] && !memcmp(to, from, TILE_BYTES)) continue;
                if (!any) { any = true; ver++; }
                memcpy(to, from, TILE_BYTES); tileVer[i] = ver;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));   // a little at a time
    }
    return true;
}

bool Survey::Trees(uint64_t s) {
    uint64_t v[2]; if (!Rd(s + build->trees, v) || (ListEnds(v, TREE), v[1] < v[0]) || (v[1] - v[0]) % TREE || (v[1] - v[0]) / TREE > 200000) return false;
    size_t n = (size_t)(v[1] - v[0]) / TREE; treeBuf.resize(n * TREE); std::vector<float> t;
    t.reserve(trees.size());
    if (n && !Read(v[0], treeBuf.data(), treeBuf.size())) return false;
    for (size_t i = 0; i < n; i++) {
        const uint8_t* p = treeBuf.data() + i * TREE; int32_t st; double x, z; memcpy(&st, p + TREE_STATE, 4); memcpy(&x, p + TREE_X, 8); memcpy(&z, p + TREE_Z, 8);
        if (st != 0 || !std::isfinite(x) || !std::isfinite(z) || std::fabs(x) > 1e5 || std::fabs(z) > 1e5) continue;   // standing ones
        t.push_back(std::round((float)x * 10) / 10); t.push_back(std::round((float)z * 10) / 10);
    }
    std::lock_guard<std::mutex> l(mu);
    if (t != trees) { trees.swap(t); treeVer++; }
    return true;
}

bool Survey::Features(uint64_t s) {
    Json o = Json::Obj(), mats = Json::Arr(), roads = Json::Arr(); uint64_t v[2]; std::vector<std::string> names;
    const uint64_t MATERIAL = build->material;
    if (Rd(s + build->materials, v) && (ListEnds(v, MATERIAL), v[1] > v[0]) && (v[1] - v[0]) % MATERIAL == 0 && (v[1] - v[0]) / MATERIAL <= 64)
        for (uint64_t a = v[0]; a < v[1]; a += MATERIAL) {
            uint64_t str[2]; char nm[48] = {}; float price = 0; Json m = Json::Obj();
            if (Rd(a, str) && str[1] < sizeof nm) Read(str[0], nm, (size_t)str[1]);
            Rd(a + MAT_PRICE, price); m.Set("name", std::string(nm)); names.push_back(nm); m.Set("price", std::isfinite(price) ? (double)price : 0.0); mats.Push(m);
        }
    if (!names.empty() && names != matNames) {   // which ids are ore (Ground counts their layers)
        matNames = names; { std::lock_guard<std::mutex> l(mu); layerNames = names; } oreMask = 0; for (size_t i = 0; i < names.size() && i < 32; i++) if (IsOre(names[i])) oreMask |= 1u << i;
        oreVer++;
    }
    std::vector<GameRoad> found; std::vector<GradeStick> sticks;
    for (int i = 0; i < STICK_AREAS; i++) {
        int32_t mode = 0; uint64_t a = s + build->sticks + 0x20ull * i;
        if (!Rd(a, mode) || !Rd(a + 8, v) || (ListEnds(v, STICK), v[1] <= v[0]) || (v[1] - v[0]) % STICK || (v[1] - v[0]) / STICK > 4000) continue;
        size_t n = (size_t)(v[1] - v[0]) / STICK; std::vector<float> f(n * 6); if (!Read(v[0], f.data(), n * STICK)) continue;
        std::vector<std::pair<double, double>> p; bool ok = true;
        for (size_t k = 0; k < n; k++) { float x = f[k * 6], z = f[k * 6 + 1]; if (!(std::fabs(x) < 1e5f && std::fabs(z) < 1e5f)) ok = false; p.push_back({x, z}); }
        if (!ok) continue;
        for (size_t k = 0; k < n; k++) { float y = f[k * 6 + 3]; if (std::isfinite(y) && std::fabs(y) < 1e4f) sticks.push_back({i, {p[k].first, p[k].second}, (double)y}); }
        Json r = Json::Obj(), runs = Json::Arr(); r.Set("area", i); r.Set("mode", (int)mode);
        int part = 0;
        for (auto& c : ChainSticks(p, 60)) {
            if (c.size() > 1) {   // known by its oldest stick, so it stays the same road while more are added
                GameRoad g; char b[64]; int old = *std::min_element(c.begin(), c.end()); snprintf(b, sizeof b, "area%d:%.2f,%.2f", i, p[old].first, p[old].second); g.key = b;
                g.name = "Road " + std::to_string(i + 1) + (part ? std::string(1, (char)('a' + std::min(part, 25))) : ""); part++;
                for (int k : c) { g.pts.push_back({p[k].first, p[k].second}); float y = f[(size_t)k * 6 + 3]; g.grade.push_back(std::isfinite(y) && std::fabs(y) < 1e4f ? (double)y : NAN); }
                found.push_back(g);
            }
            Json line = Json::Arr();
            for (int k : c) { Json q = Json::Arr(); q.Push(std::round(p[k].first * 100) / 100); q.Push(std::round(p[k].second * 100) / 100); float y = f[(size_t)k * 6 + 3]; q.Push(std::isfinite(y) ? std::round(y * 100.0) / 100 : 0.0); line.Push(q); }
            runs.Push(line);
        }
        r.Set("runs", runs); roads.Push(r);
    }
    o.Set("ready", true); o.Set("materials", mats); o.Set("roads", roads);
    std::string d = o.Dump(); staked.swap(found); stickPts.swap(sticks); std::lock_guard<std::mutex> l(mu); features.swap(d); return true;
}

// ---- for the board: 1 m samples, the trees and the sticks, and only when something that matters has changed
void Survey::MakeNav(uint32_t load) {
    NavData now; { std::lock_guard<std::mutex> l(navMu); if (load == navEpoch) now = nav; }
    bool roads = now.grid && now.roads.size() == staked.size();
    for (size_t i = 0; roads && i < staked.size(); i++) { roads = now.roads[i].key == staked[i].key && now.roads[i].pts.size() == staked[i].pts.size() && now.roads[i].grade.size() == staked[i].grade.size(); for (size_t j = 0; roads && j < staked[i].pts.size(); j++) roads = Dist(now.roads[i].pts[j], staked[i].pts[j]) < 0.05; for (size_t j = 0; roads && j < staked[i].grade.size(); j++) roads = std::fabs(now.roads[i].grade[j] - staked[i].grade[j]) < 0.02 || (std::isnan(now.roads[i].grade[j]) && std::isnan(staked[i].grade[j])); }
    roads = roads && now.sticks.size() == stickPts.size();
    for (size_t i = 0; roads && i < stickPts.size(); i++) roads = now.sticks[i].group == stickPts[i].group && Dist(now.sticks[i].p, stickPts[i].p) < 0.05 && std::fabs(now.sticks[i].y - stickPts[i].y) < 0.01;
    // Fast path: if no terrain tile, tree, or site generation changed since last NavGrid build, skip allocating & scanning the whole grid
    bool gridUnchanged = now.grid && gen == navGen && ver == navGroundVer && treeVer == navTreeVer;
    bool oreChanged = false;
    if (matNames.empty() || !cellsKnown) { if (now.ore) { now.ore.reset(); oreChanged = true; } }   // (the materials or the layers not read: not known)
    else if (!now.ore || !gridUnchanged || oreVer != navOreVer) {   // the ground's material, for ore first: at the same samples as the grid
        int k = std::max(1, (int)std::lround(1.0 / step)); auto o = std::make_shared<OreGrid>();
        o->w = sw / k; o->h = sh / k; o->step = step * k; o->x0 = x0; o->z0 = z0; o->mats = matNames; size_t n = (size_t)o->w * o->h;
        o->top.resize(n); o->ore.resize(n); o->y.resize(n); o->gap.resize(n); o->under.resize(n);
        for (int z = 0; z < o->h; z++) for (int x = 0; x < o->w; x++) {
            int sx = x * k, sz = z * k; const uint8_t* t = tiles.data() + ((size_t)(sz / T) * tw + sx / T) * TILE_BYTES; int c = (sz % T) * T + sx % T; uint16_t q; memcpy(&q, t + c * 2, 2);
            size_t i = (size_t)z * o->w + x, si = (size_t)sz * sw + sx;
            o->y[i] = H_OFF + q * H_STEP; o->top[i] = t[T * T * 2 + c]; bool in = si * 3 + 2 < oreT.size();
            o->ore[i] = in ? oreT[si * 3] * ORE_STEP : 0; o->gap[i] = in ? oreT[si * 3 + 1] : 255; o->under[i] = in ? oreT[si * 3 + 2] : 0;
        }
        const OreGrid* p = now.ore.get();
        bool same = p && p->w == o->w && p->h == o->h && p->step == o->step && p->x0 == o->x0 && p->z0 == o->z0 && p->mats == o->mats && p->top == o->top && p->gap == o->gap && p->under == o->under;
        for (size_t i = 0; same && i < n; i++) same = std::fabs(p->ore[i] - o->ore[i]) < 0.04f && std::fabs(p->y[i] - o->y[i]) < 0.04f;
        navOreVer = oreVer;
        if (!same) { now.ore = o; oreChanged = true; }
    }
    if (gridUnchanged && roads && now.fine == fine && !oreChanged) return;
    if (!gridUnchanged) {
        auto g = std::make_shared<NavGrid>(); int k = std::max(1, (int)std::lround(1.0 / step));   // (only this thread writes what is read here)
        g->w = sw / k; g->h = sh / k; g->step = step * k; g->x0 = x0; g->z0 = z0; size_t n = (size_t)g->w * g->h; g->y.resize(n); g->water.resize(n);
        for (int z = 0; z < g->h; z++) for (int x = 0; x < g->w; x++) {
            int sx = x * k, sz = z * k; const uint8_t* t = tiles.data() + ((size_t)(sz / T) * tw + sx / T) * TILE_BYTES; int c = (sz % T) * T + sx % T; uint16_t q; memcpy(&q, t + c * 2, 2);
            g->y[(size_t)z * g->w + x] = H_OFF + q * H_STEP; g->water[(size_t)z * g->w + x] = t[T * T * 3 + c] * W_STEP;
        }
        g->trees.reserve(trees.size() / 2);
        for (size_t i = 0; i + 1 < trees.size(); i += 2) g->trees.push_back({trees[i], trees[i + 1]});
        bool same = now.grid && now.grid->w == g->w && now.grid->h == g->h && now.grid->step == g->step && now.grid->x0 == g->x0 && now.grid->z0 == g->z0 && now.grid->trees.size() == g->trees.size();
        int moved = 0;   // a few centimetres over a few square metres counts too: a dozer regrading a road waits for it (regrade.cpp)
        for (size_t i = 0; same && i < n; i++) { same = std::fabs(now.grid->y[i] - g->y[i]) < 0.25f && std::fabs(now.grid->water[i] - g->water[i]) < 0.25f; if (std::fabs(now.grid->y[i] - g->y[i]) > 0.04f && ++moved >= 4) same = false; }
        for (size_t i = 0; same && i < g->trees.size(); i++) same = Dist(now.grid->trees[i], g->trees[i]) < 0.5;
        navGen = gen; navGroundVer = ver; navTreeVer = treeVer;
        if (same && roads && now.fine == fine && !oreChanged) return;
        if (!same) now.grid = g;
    }
    now.fine = fine;
    now.roads = staked; now.sticks = stickPts;
    std::lock_guard<std::mutex> l(navMu);
    nav = std::move(now); navEpoch = load; navVer++;
}
bool Survey::Wanted() const {
    return NowMs() - askedAt.load(std::memory_order_relaxed) < 12000;
}
// the game's heights at full resolution along the roads (staked ones and the board's drawn ones), for the road condition
bool Survey::Strips(uint64_t s) {
    uint64_t g = s + build->grid; uint32_t w = 0, h = 0; float cell = 0; int32_t ox = 0, oz = 0; uint64_t surf[2];
    if (!Rd(g + build->gW, w) || !Rd(g + build->gH, h) || !Rd(g + build->gCell, cell) || !Rd(g + build->gOX, ox) || !Rd(g + build->gOZ, oz) || !Rd(g + build->gSurface, surf)) return false;
    ListEnds(surf, 4);
    if (w < 64 || h < 64 || w > 16384 || h > 16384 || !(cell > 0.05f && cell < 4.0f) || surf[1] - surf[0] != (uint64_t)w * h * 4) return false;
    std::vector<std::vector<V2>> lines; for (auto& r : staked) lines.push_back(r.pts);
    { std::lock_guard<std::mutex> l(mu); lines.insert(lines.end(), boardLines.begin(), boardLines.end()); }
    if (lines.empty()) { fine = nullptr; return true; }
    auto f = ReadStrips(lines, 6.0, (int)w, (int)h, cell, (ox + 0.5) * cell, (oz + 0.5) * cell, [&](int k, int i0, int n, float* out) {
        return run && Read(surf[0] + ((uint64_t)k * w + i0) * 4, out, (size_t)n * 4);
    });
    if (!fine || !SameGround(*fine, *f)) fine = f;   // (heights that did not move: the same ground, nothing new for the board)
    return true;
}
bool Survey::TakeNav(uint32_t* seen, NavData* out) {
    navAskedAt = NowMs(); if (navVer == *seen) return false;
    std::unique_lock<std::mutex> l(navMu, std::try_to_lock);
    if (!l || epoch != navEpoch) return false;
    *out = nav; *seen = navVer; return true;
}

// GET /api/layers?x=&z=&h=&n=&step=   the game's four soil layers as they are stored, at n points (40 at most) from (x, z) on along
// heading h (degrees), `step` m apart (1): for checking what the layers are against what is dug and sold. Read only, as the survey.
std::string Survey::Layers(const std::string& query) const {
    Json o = Json::Obj(), pts = Json::Arr(); uint64_t s = site, g = s + (build ? build->grid : 0); uint32_t w = 0, h = 0; float cell = 0; int32_t ox = 0, oz = 0; uint64_t cells[2], surf[2];
    if (!build || !s || !Rd(g + build->gW, w) || !Rd(g + build->gH, h) || !Rd(g + build->gCell, cell) || !Rd(g + build->gOX, ox) || !Rd(g + build->gOZ, oz) || !Rd(g + build->gCells, cells) || !Rd(g + build->gSurface, surf)
        || (ListEnds(cells, CELL), ListEnds(surf, 4), false) || w < 64 || h < 64 || w > 16384 || h > 16384 || !(cell > 0.05f && cell < 4.0f) || cells[1] - cells[0] != (uint64_t)w * h * CELL) { o.Set("ready", false); return o.Dump(); }
    double x = FArg(query, "x=", 0), z = FArg(query, "z=", 0), hd = FArg(query, "h=", 0) * DEG, st = Cl(FArg(query, "step=", 1), 0.1, 50); int n = (int)Cl(FArg(query, "n=", 1), 1, 40);
    std::vector<std::string> names; { std::lock_guard<std::mutex> l(const_cast<std::mutex&>(mu)); names = layerNames; }
    for (int k = 0; k < n; k++) {
        V2 p = V2{x, z} + Dir(hd) * (k * st); long long i = std::llround(p.x / cell - 0.5 - ox), j = std::llround(p.z / cell - 0.5 - oz);
        Json q = Json::Obj(); q.Set("x", std::round(p.x * 100) / 100); q.Set("z", std::round(p.z * 100) / 100);
        uint8_t c[CELL]; float y = 0;
        if (i < 0 || j < 0 || i >= (long long)w || j >= (long long)h || !Read(cells[0] + ((uint64_t)j * w + i) * CELL, c, CELL) || !Rd(surf[0] + ((uint64_t)j * w + i) * 4, y)) { q.Set("ok", false); pts.Push(q); continue; }
        float t[4]; memcpy(t, c + CELL_THICK, 16); Json ls = Json::Arr(); double sum = 0;
        for (int L = 3; L >= 0; L--) {   // index 3 first: taken to be the top
            Json e = Json::Obj(); int id = c[CELL_IDS + L] & 31; e.Set("layer", L); e.Set("id", id); e.Set("raw", (int)c[CELL_IDS + L]); e.Set("name", id < (int)names.size() ? names[id] : std::string("?"));
            e.Set("thick", std::isfinite(t[L]) ? std::round((double)t[L] * 1000) / 1000 : -1.0); if (std::isfinite(t[L]) && t[L] > 0) sum += t[L]; ls.Push(e);
        }
        char hex[3 * 12 + 1] = {}; for (int b = 0; b < 12; b++) snprintf(hex + b * 3, 4, "%02x ", c[b]);
        q.Set("surface", std::isfinite(y) ? std::round((double)y * 1000) / 1000 : 0.0); q.Set("sum", std::round(sum * 1000) / 1000); q.Set("layers", ls); q.Set("head", std::string(hex, 35)); pts.Push(q);
    }
    o.Set("ready", true); o.Set("cell", (double)cell); o.Set("points", pts); return o.Dump();
}

bool Survey::Handle(const std::string& path, const std::string& query, std::string* type, std::string* body, int* code) {
    bool terrain = path == "/api/terrain", tree = path == "/api/trees";
    if (path == "/api/layers") { *code = 200; *type = "application/json; charset=utf-8"; *body = Layers(query); return true; }
    if (!terrain && !tree && path != "/api/features") return false;
    askedAt = NowMs(); *code = 200; *type = "application/octet-stream";
    std::lock_guard<std::mutex> l(mu); uint32_t since = Arg(query, "since=");
    if (terrain) {   // 12 words (magic, gen, ver, samples w, h, tile, tiles sent, 0, step, x0, z0, height offset), then the tiles
        if (Arg(query, "gen=") != gen) since = 0;   // a page that still holds another site, or another run of the game
        uint32_t k = 0; for (uint32_t t : tileVer) k += t > since;
        if (!k) { *code = 204; return true; }
        body->reserve(48 + k * (TILE_BYTES + 8));
        Put(*body, 0x31544246u); Put(*body, gen); Put(*body, ver); Put(*body, (uint32_t)sw); Put(*body, (uint32_t)sh); Put(*body, (uint32_t)T); Put(*body, k); Put(*body, 0u);
        Put(*body, step); Put(*body, x0); Put(*body, z0); Put(*body, H_OFF);
        for (size_t i = 0; i < tileVer.size(); i++) if (tileVer[i] > since) {
            Put(*body, (uint32_t)(i % tw)); Put(*body, (uint32_t)(i / tw)); body->append((const char*)tiles.data() + i * TILE_BYTES, TILE_BYTES);
        }
    } else if (tree) {   // version, count, then x, z
        if (treeVer == since) { *code = 204; return true; }
        Put(*body, treeVer); Put(*body, (uint32_t)(trees.size() / 2)); body->append((const char*)trees.data(), trees.size() * 4);
    } else { *type = "application/json; charset=utf-8"; *body = features; }
    return true;
}
}  // namespace fb
