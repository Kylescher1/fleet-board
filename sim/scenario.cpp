// scenario: plays a real site, as tools/snapshot.py copied it out of the running game, without the game: its ground, trees, roads, plan
// and machines, the board as it is built here, and stand-ins for the loader and the trucks' physics (sim.h). No screen, no web page.
//   ./build/scenario DIR [--minutes 60] [--job ID] [--trucks a,b,c] [--waits ID:JSON] [--bucket 25] [--seed 1] [--place "x,z,h;x,z,h"] [--machines FILE] [--net FILE] [--log]
// --machines: the machines stand as in this other state file (an earlier moment of the same site). --net: writes the board's own roads there, to compare
// --place: the job's trucks start there instead, empty (caught on the road, two that met have forgotten who goes first: they start nose to nose)
// It says how many loads were dumped, how long each truck stood, and every ring: trucks that each wait for the next, round to the
// first, for RING_S or more. Exit 1 when there was a ring. (--seed moves the trucks' starts a little: another run of the same site)
#include "sim.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
using namespace fb;
static const double RING_S = 20;
static bool g_log = false; static sim::World* W = nullptr;
static std::string Text(const std::string& n) { std::string t; if (FILE* f = fopen(n.c_str(), "rb")) { char b[65536]; size_t k; while ((k = fread(b, 1, sizeof b, f)) > 0) t.append(b, k); fclose(f); } return t; }
static bool Ground(const std::string& file, const Json& s, NavData& d) {
    FILE* f = fopen(file.c_str(), "rb"); if (!f) return false; int w = 0, h = 0, k = 0, nr = 0; double st = 0, x0 = 0, z0 = 0; bool ok = true; auto rd = [&](void* p, size_t z, size_t n) { ok = ok && fread(p, z, n, f) == n; };
    rd(&w, 4, 1); rd(&h, 4, 1); rd(&st, 8, 1); rd(&x0, 8, 1); rd(&z0, 8, 1); if (!ok || w < 2 || h < 2 || (long long)w * h > 100000000) { fclose(f); return false; }
    std::vector<float> Y((size_t)w * h), A((size_t)w * h); rd(Y.data(), 4, Y.size()); rd(A.data(), 4, A.size()); rd(&k, 4, 1); if (!ok || k < 0 || k > 10000000) { fclose(f); return false; }
    std::vector<float> t((size_t)k * 2); rd(t.data(), 4, t.size()); rd(&nr, 4, 1);
    auto g = std::make_shared<NavGrid>(); const int e = std::max(1, (int)std::lround(1.0 / st)); g->w = w / e; g->h = h / e; g->step = st * e; g->x0 = x0; g->z0 = z0;
    for (int z = 0; z < g->h; z++) for (int x = 0; x < g->w; x++) { g->y.push_back(Y[(size_t)z * e * w + x * e]); g->water.push_back(A[(size_t)z * e * w + x * e]); }
    for (int i = 0; i < k; i++) g->trees.push_back({t[i * 2], t[i * 2 + 1]});
    d.grid = g; std::vector<const Json*> own; for (size_t i = 0; i < s["roads"].Size(); i++) if (s["roads"][i]["src"].Str() == "game") own.push_back(&s["roads"][i]);
    for (int i = 0; ok && i < nr; i++) { int q[3] = {0, 0, 0}; rd(q, 4, 3); if (!ok || q[2] < 0 || q[2] > 1000000) { ok = false; break; } std::vector<float> p((size_t)q[2] * 2); rd(p.data(), 4, p.size()); GameRoad r;
        r.key = (size_t)i < own.size() ? (*own[i])["key"].Str() : "k" + std::to_string(i); r.name = (size_t)i < own.size() ? (*own[i])["name"].Str() : "Road " + std::to_string(i + 1); for (int j = 0; j < q[2]; j++) r.pts.push_back({p[j * 2], p[j * 2 + 1]}); d.roads.push_back(r); }
    fclose(f); return ok;
}
// who this truck waits for now ("" nobody): what stands in its way, the one it lets by, those on the one-lane road, the one at the place
static std::vector<std::string> WaitsFor(const TruckRun& r) {
    std::vector<std::string> o; if (!r.controlling) return o;
    if (!r.blockedBy.empty()) o.push_back(r.blockedBy);
    if (r.waitingFor.rfind("giving way to ", 0) == 0 && !r.resvFor.empty()) o.push_back(r.resvFor);
    const size_t p = r.waitingFor.find('('); if (p != std::string::npos && (r.waitingFor.rfind("giving way on", 0) == 0 || r.waitingFor.rfind("waiting its turn", 0) == 0)) {
        std::string t = r.waitingFor.substr(p + 1); for (size_t a = 0; a < t.size();) { size_t b = t.find_first_of(" ,)", a); if (b == std::string::npos) b = t.size(); std::string n = t.substr(a, b - a); if (n.rfind("hauler", 0) == 0) o.push_back(n); a = b + 1; } }
    return o;
}
int main(int c, char** a) {
    if (c < 2) { printf("scenario DIR [--minutes 60] [--job ID] [--trucks a,b,c] [--waits ID:JSON] [--bucket 25] [--seed 1] [--log]\n"); return 2; }
    const std::string dir = a[1]; double minutes = 60, bucket = 25; int job = 0, seed = 1; std::string trucks, waits, place, from, net;
    for (int i = 2; i < c; i++) { auto is = [&](const char* n) { return !strcmp(a[i], n) && i + 1 < c; };
        if (is("--minutes")) minutes = atof(a[++i]); else if (is("--job")) job = atoi(a[++i]); else if (is("--trucks")) trucks = a[++i]; else if (is("--waits")) waits = a[++i]; else if (is("--bucket")) bucket = atof(a[++i]); else if (is("--machines")) from = a[++i]; else if (is("--net")) net = a[++i]; else if (is("--place")) place = a[++i]; else if (is("--seed")) seed = atoi(a[++i]); else if (!strcmp(a[i], "--log")) g_log = true; else { printf("what is %s?\n", a[i]); return 2; } }
    Json s; if (!Json::Parse(Text(dir + "/state.json"), s)) { printf("%s/state.json cannot be read\n", dir.c_str()); return 2; }
    NavData d; if (!Ground(dir + "/real.bin", s, d)) { printf("%s/real.bin cannot be read\n", dir.c_str()); return 2; }
    if (!from.empty()) { Json q; if (!Json::Parse(Text(from), q)) { printf("%s cannot be read\n", from.c_str()); return 2; } s.Set("machines", q["machines"]); }
    sim::World w; W = &w; w.board.PlanOnOwnThread(false); w.bucketSeconds = bucket; w.rng.seed(seed); std::mt19937 rng(seed); auto U = [&](double q) { return seed == 1 ? 0.0 : std::uniform_real_distribution<double>(-q, q)(rng); };
    w.board.SetLog([](const char* l) { if (g_log && strncmp(l, "cost:", 5)) printf("  [%6.0f] %s\n", W->t, l); });
    w.hills = MakeCostGrid(*d.grid);
    const Json* J = nullptr; for (size_t i = 0; i < s["jobs"].Size(); i++) if (job ? (int)s["jobs"][i]["id"].Num() == job : s["jobs"][i]["active"].Bool()) { J = &s["jobs"][i]; break; }
    if (!J) { printf("no such job, or none was running\n"); return 2; } job = (int)(*J)["id"].Num(); const std::string loader = (*J)["loader"].Str(); std::set<std::string> on;
    if (trucks.empty()) for (size_t i = 0; i < (*J)["trucks"].Size(); i++) on.insert((*J)["trucks"][i].Str()); else for (size_t p = 0; p < trucks.size();) { size_t q = trucks.find(',', p); if (q == std::string::npos) q = trucks.size(); on.insert(trucks.substr(p, q - p)); p = q + 1; }
    std::vector<std::array<double, 3>> put; for (size_t p = 0; p < place.size();) { size_t q = place.find(';', p); if (q == std::string::npos) q = place.size(); std::array<double, 3> v{}; if (sscanf(place.substr(p, q - p).c_str(), "%lf,%lf,%lf", &v[0], &v[1], &v[2]) != 3) { printf("--place: x,z,h;x,z,h...\n"); return 2; } put.push_back(v); p = q + 1; }
    if (!put.empty() && put.size() < on.size()) { printf("--place: %d trucks, %d places\n", (int)on.size(), (int)put.size()); return 2; }
    size_t nput = 0; for (size_t i = 0; i < s["machines"].Size(); i++) { const Json& m = s["machines"][i]; const std::string n = m["name"].Str(), k = m["kind"].Str(); if (k == "person") continue;   // (people walk about at random in the simulator: left out)
        const bool t = on.count(n) > 0; auto& x = w.Add(n, {m["x"].Num() + (t ? U(3) : 0), m["z"].Num() + (t ? U(3) : 0)}, m["h"].Num());
        for (int q = 0; q < 32; q++) if (k == KindName((Kind)q)) { x.kind = (Kind)q; break; }
        if (t && !put.empty()) { const auto& v = put[nput++]; x.p = {v[0] + U(2), v[1] + U(2)}; x.hf = v[2] * DEG; } else if (x.kind == Kind::Hauler && m["kg"].Num() > 1000) x.kg = m["kg"].Num();
        if (n == loader) { sim::FakeLoader L; L.name = n; L.waits = true; w.loaders.push_back(L); } }
    std::string err; if (!w.board.LoadPlan(Text(dir + "/plan.json"), &err)) { printf("the plan: %s\n", err.c_str()); return 2; }
    w.board.SetNav(d); for (int i = 0; i < 120; i++) w.Step(1.0 / 60);
    if (!net.empty()) { if (FILE* f = fopen(net.c_str(), "wb")) { const std::string t = w.board.State(true); fwrite(t.data(), 1, t.size(), f); fclose(f); } return 0; }
    auto cmd = [&](const std::string& q) { Json j; Json::Parse(q, j); Json r = w.board.Command(j); if (!r["ok"].Bool()) printf("%s -> %s\n", q.substr(0, 160).c_str(), r.Dump().c_str()); return r["ok"].Bool(); };
    if (!waits.empty()) { const size_t p = waits.find(':'); if (p == std::string::npos || !cmd("{\"op\":\"place.set\",\"id\":" + waits.substr(0, p) + ",\"waits\":" + waits.substr(p + 1) + "}")) return 2; }
    std::string l; for (auto& n : on) l += (l.empty() ? "\"" : ",\"") + n + "\""; const std::string id = std::to_string(job);
    if (!cmd("{\"op\":\"job.set\",\"id\":" + id + ",\"trucks\":[" + l + "]}") || !cmd("{\"op\":\"job.start\",\"id\":" + id + "}")) return 2;
    struct T { V2 p; double since = 0, worst = 0, total = 0, at = 0; std::string why; double kg = 0; }; std::map<std::string, T> st; int loads = 0; double tons = 0;
    std::map<std::string, double> ring; int rings = 0; double ringS = 0;
    for (long i = 0; i < (long)(minutes * 3600); i++) {
        w.Step(1.0 / 60); if (i % 60) continue;
        const auto& runs = w.board.Runs(); std::map<std::string, std::vector<std::string>> on2;
        for (auto& kv : runs) { const TruckRun& r = kv.second; auto* x = w.Find(kv.first); if (!x || !on.count(kv.first)) continue; T& t = st[kv.first];
            if (t.kg > 3000 && x->kg < 500) { loads++; tons += t.kg / 1000; } if (x->kg < 500 || x->kg > t.kg) t.kg = x->kg;
            if (Dist(t.p, x->p) > 1 || r.st == Run::Loading || r.st == Run::Tipping) { t.p = x->p; t.since = w.t; } else { t.total++; if (w.t - t.since > t.worst) { t.worst = w.t - t.since; t.at = w.t; t.why = r.why; } }
            if (std::fabs(x->v) < 0.2) on2[kv.first] = WaitsFor(r); }
        std::set<std::string> now;
        for (auto& kv : on2) { std::vector<std::string> path{kv.first}; std::set<std::string> seen; bool hit = false;
            std::function<void(const std::string&)> go = [&](const std::string& n) { auto it = on2.find(n); if (it == on2.end() || hit) return; for (auto& q : it->second) { if (hit) return; if (q == kv.first) { hit = true; return; } if (!seen.insert(q).second) continue; path.push_back(q); go(q); if (!hit) path.pop_back(); } };
            go(kv.first); if (!hit) continue; if (*std::min_element(path.begin(), path.end()) != kv.first) continue; std::string n; for (auto& q : path) n += q + " -> "; now.insert(n + kv.first); }
        for (auto it = ring.begin(); it != ring.end();) { if (!now.count(it->first)) { if (w.t - it->second >= RING_S) printf("  ring for %.0f s till %.0f s: %s\n", w.t - it->second, w.t, it->first.c_str()); it = ring.erase(it); } else ++it; }
        for (auto& n : now) { auto it = ring.emplace(n, w.t).first; if (w.t - it->second >= RING_S && w.t - it->second < RING_S + 1) { rings++; if (g_log) for (auto& kv : runs) if (on.count(kv.first)) { auto* x = w.Find(kv.first); printf("    %s at %.1f, %.1f h %.0f: %s\n", kv.first.c_str(), x->p.x, x->p.z, x->hf / DEG, kv.second.why.c_str()); } } if (w.t - it->second >= RING_S) ringS++; }
    }
    for (auto& kv : ring) if (w.t - kv.second >= RING_S) printf("  ring for %.0f s, never ended: %s\n", w.t - kv.second, kv.first.c_str());
    for (auto& kv : st) printf("  %-10s stood %4.0f s in all, the longest %3.0f s (at %.0f s: %s)\n", kv.first.c_str(), kv.second.total, kv.second.worst, kv.second.at, kv.second.why.c_str());
    printf("%.0f min, %d trucks: %d loads (%.1f an hour, %.0f t), %d rings (%.0f s)\n", minutes, (int)on.size(), loads, loads / minutes * 60, tons, rings, ringS); return rings ? 1 : 0;
}
