// ---- the goal benchmark (FLEET_ONLY=goal): NE-ORE as it is live, 3 haulers and the wheel loader, measured, not judged.
// The owner's goal: 3 haulers + 1 wheel loader on NE-ORE reach 12 dumps an hour or more, each a full 3-bucket load. This puts the
// live site in the simulator as closely as it can (the roads from the game, Load 1 on the pit floor, Dig 1, Dump 1 at the feeder
// that the trucks back in to, the live speeds) and prints where each truck's time goes. It fails only on a smoke threshold (4 dumps
// an hour, no deadlock): the number itself is for comparing one change against another.
//   BENCH_MIN=<sim minutes> (default 60), BENCH_BUCKET=<lo>,<hi> (s a bucket, default 70,100), BENCH_FIRST=<s> (the first bucket
//   into a truck when the loader stands full and waiting: default as any other), BENCH_SEED, BENCH_LOAD=<x>,<z>,<h>, BENCH_DIG=<x>,<z>,<h>
//   FLEET_LOG=1 (or 2) logs as the other scenes do
static bool GoalTriple(const char* env, double& a, double& b, double& c) { const char* s = getenv(env); return s && sscanf(s, "%lf,%lf,%lf", &a, &b, &c) == 3; }
static void TestGoalBench() {
    using namespace lay; Scene S; S.report = true; S.checkFrom = 60;
    S.minutes = getenv("BENCH_MIN") ? std::max(1.0, atof(getenv("BENCH_MIN"))) : 60;
    double bLo = 70, bHi = 100; if (const char* e = getenv("BENCH_BUCKET")) { double a, b; if (sscanf(e, "%lf,%lf", &a, &b) == 2 && a > 0 && b >= a) bLo = a, bHi = b; }
    const double first = getenv("BENCH_FIRST") ? atof(getenv("BENCH_FIRST")) : -1;
    double lx = 380, lz = -534, lh = 90, dx = 405.1, dz = -542.9, dh = 128.1;   // Load 1 live (≈, the coordinator's reading), Dig 1 from the live plan.json
    GoalTriple("BENCH_LOAD", lx, lz, lh); GoalTriple("BENCH_DIG", dx, dz, dh);
    const V2 load{lx, lz}, mark{314.4, 204.4}; const double markH = 93.4;
    S.name = "goal: NE-ORE live, 3 haulers + wheel loader, 3 buckets of ~5 t at " + N(bLo) + "-" + N(bHi) + " s";
    NeOreGround(S, true);
    const std::string loaderName = "large_loader_3";
    S.trucks = {"hauler_2", "delivered_hauler_l30d", "delivered_hauler_l40d"};
    S.setup = [=](sim::World& w) {
        if (getenv("BENCH_SEED")) w.rng.seed(atoi(getenv("BENCH_SEED")));
        Do(w, R"({"op":"settings.set","settings":{"maxSpeed":30,"laneSpeed":22,"keepDist":8,"holdDist":12,"waitDist":12,"tipSeconds":9,"tipDeg":48,"laneOffset":2,"wander":0.4}})");
        const V2 dig{dx, dz};
        w.Add(loaderName, dig - Dir(dh * DEG) * 8, dh);
        sim::FakeLoader L{loaderName}; L.waits = true; L.clears = 1; L.pours = true; L.judges = true; w.loaders.push_back(L);   // as Steady Loader now: waits full, makes way, judges the stance, pours over 1.5 s
        // the feeder behind Dump 1 (the trucks back in to it): on the mark's line, 8.7 m behind it, as the live mark is lined up with it
        w.Add("feeder_1", mark - Dir(markH * DEG) * (5.68 + 3), markH);
        for (int i = 0; i < 3; i++) {
            sim::SimM& x = w.Add(S.trucks[i], {330.0 + 14 * i, 196}, 90);
            if (i > 0) {   // the mod trucks: their own geometry, a body up to 56 deg, and no weight (the glue cannot read what is in them)
                x.geomKnown = true; x.geom = i == 1 ? Geometry{1.7, 4.0, 40 * DEG, 10.5} : Geometry{1.8, 4.3, 40 * DEG, 10.9};
                x.axleBack = x.geom.lf + x.geom.lr; x.bedMax = 56; x.kgHidden = true;
            }
        }
        w.Step(1.0 / 60);   // (the board sees them all before the places are put)
        w.bucketSeconds = bLo + (bHi - bLo) * std::uniform_real_distribution<double>(0, 1)(w.rng);
        int job = (int)Do(w, R"({"op":"job.set","loader":")" + loaderName + R"(","name":"NE-ORE"})")["id"].Num();
        int d = (int)Do(w, "{\"op\":\"place.set\",\"kind\":\"dig\",\"name\":\"Dig 1\",\"x\":" + N(dx) + ",\"z\":" + N(dz) + ",\"h\":" + N(dh) + "}")["id"].Num();
        int l = (int)Do(w, "{\"op\":\"place.set\",\"kind\":\"load\",\"name\":\"Load 1\",\"x\":" + N(lx) + ",\"z\":" + N(lz) + ",\"h\":" + N(lh) + "}")["id"].Num();
        int t = (int)Do(w, "{\"op\":\"place.set\",\"kind\":\"dump\",\"name\":\"Dump 1\",\"x\":" + N(mark.x) + ",\"z\":" + N(mark.z) + ",\"h\":" + N(markH) + "}")["id"].Num();
        Do(w, "{\"op\":\"place.lineup\",\"id\":" + N(t) + "}");   // lined up with the feeder, as the live mark is
        Do(w, "{\"op\":\"job.set\",\"id\":" + N(job) + ",\"dig\":" + N(d) + ",\"load\":" + N(l) + ",\"dump\":" + N(t) + ",\"buckets\":3,\"trucks\":[\"" + S.trucks[0] + "\",\"" + S.trucks[1] + "\",\"" + S.trucks[2] + "\"]}");
        Do(w, "{\"op\":\"job.start\",\"id\":" + N(job) + "}");
    };
    // what each truck does, second by second
    struct Truck { std::map<std::string, double> in; std::map<std::string, double> why; int dumps = 0, full = 0; double kg = 0, tipKg = 0, lastDump = -1, cycles = 0, cycleN = 0;
                   bool tipping = false; double still = 0, longest = 0, longestAt = 0; std::string longestWhy, stillWhy; };
    struct M { std::map<std::string, Truck> tr; std::map<std::string, double> loader; double quiet = 0, worstQuiet = 0, worstQuietAt = 0, firstDump = -1, lastDump = -1;
               int deadlocks = 0; double lastT0 = -1, bucketSum = 0; int bucketN = 0; double loaderSecs = 0; };
    static M m; m = M{};
    auto reason = [](const TruckRun& r) {   // its words, with names and numbers taken out, so like reasons add up
        std::string s = !r.waitingFor.empty() ? r.waitingFor : r.why, o; bool skip = false;
        for (char c : s) { if (c == '(') skip = true; if (!skip && !isdigit((unsigned char)c)) o += c; if (c == ')') skip = false; }
        for (auto& n : {"hauler_2", "delivered_hauler_l30d", "delivered_hauler_l40d", "large_loader_3"}) for (size_t k; (k = o.find(n)) != std::string::npos;) o.replace(k, strlen(n), "<m>");
        while (!o.empty() && (o.back() == ' ' || o.back() == ',' || o.back() == ':' || o.back() == '.')) o.pop_back();
        return o.size() > 60 ? o.substr(0, 60) : o.empty() ? std::string("(no reason given)") : o;
    };
    S.during = [=](sim::World& w, int sec) {
        sim::FakeLoader* L = w.loaders.empty() ? nullptr : &w.loaders[0];
        if (L) {   // a new bucket begun: its own time, 70 to 100 s (the first into a truck the loader waited full for: BENCH_FIRST)
            if (L->t0 != m.lastT0) { m.lastT0 = L->t0; m.bucketSum += w.bucketSeconds; m.bucketN++;
                w.bucketSeconds = first > 0 && !L->loading.empty() && L->bucketsIn == 0 && L->full ? first : bLo + (bHi - bLo) * std::uniform_real_distribution<double>(0, 1)(w.rng); }
            m.loader[L->state]++; m.loaderSecs++;
        }
        bool anyMoving = false, busy = L && (L->state == "loading" || L->state == "dumping");
        for (auto& n : S.trucks) {
            auto it = w.board.Runs().find(n); sim::SimM* x = w.Find(n); if (it == w.board.Runs().end() || !x) continue;
            const TruckRun& r = it->second; Truck& T = m.tr[n]; const bool moving = std::fabs(x->v) > 0.3; anyMoving |= moving;
            const bool tip = r.st == fb::Run::Tipping || r.st == fb::Run::Lowering; busy |= tip;
            if (tip && !T.tipping) { T.tipping = true; T.tipKg = x->kg; }
            if (!tip && T.tipping) {   // a dump: what came out of the body (the simulator knows, weighed or not)
                T.tipping = false; double out = T.tipKg - x->kg;
                if (T.tipKg > 1000) { T.dumps++; T.kg += out; if (T.tipKg >= 3 * 5200 - 100) T.full++; if (T.lastDump >= 0) { T.cycles += w.t - T.lastDump; T.cycleN++; } T.lastDump = w.t;
                                      if (m.firstDump < 0) m.firstDump = w.t; m.lastDump = w.t; }
            }
            std::string what; const double toLoad = Dist(x->p, load);
            if (r.st == fb::Run::Loading) what = L && L->loading == n ? "loading" : "waiting at load";
            else if (tip) what = "tipping";
            else if (r.st == fb::Run::ToDump) what = moving ? "hauling loaded" : "waiting elsewhere";
            else if (r.st == fb::Run::ToLoad) what = moving ? "returning" : toLoad < 60 ? "waiting near load" : "waiting elsewhere";
            else what = std::string("other: ") + RunName(r.st);
            T.in[what]++;
            if (what == "waiting elsewhere" || what == "waiting near load") T.why[std::string(what == "waiting near load" ? "near load: " : r.st == fb::Run::ToDump ? "loaded: " : "empty: ") + reason(r)]++;
            if (!moving && r.st != fb::Run::Loading && !tip) { if (T.still == 0) { char b[160]; snprintf(b, sizeof b, "%s at %.0f,%.0f: %s", RunName(r.st), x->p.x, x->p.z, reason(r).c_str()); T.stillWhy = b; } T.still++; if (T.still > T.longest) { T.longest = T.still; T.longestAt = w.t; T.longestWhy = T.stillWhy; } }
            else T.still = 0;
        }
        if (sec < 60) return;
        // a deadlock: no truck moving, no bucket going in and no body up, for over 2 minutes
        if (anyMoving || busy || (L && L->state == "making way for a truck")) m.quiet = 0; else m.quiet++;
        if (m.quiet > m.worstQuiet) { m.worstQuiet = m.quiet; m.worstQuietAt = w.t; }
        if (m.quiet == 121) { m.deadlocks++; printf("    DEADLOCK at %.0f s: nobody has moved for 2 minutes\n", w.t); for (auto& n : S.trucks) { auto it = w.board.Runs().find(n); auto* x = w.Find(n); if (it != w.board.Runs().end() && x) printf("      %s: %s, %s | %s at %.0f,%.0f\n", n.c_str(), RunName(it->second.st), it->second.why.c_str(), it->second.waitingFor.c_str(), x->p.x, x->p.z); } if (L) printf("      %s: %s %s\n", L->name.c_str(), L->state.c_str(), L->problem.c_str()); }
    };
    S.after = [=](sim::World& w) {
        const double secs = S.minutes * 60; int dumps = 0, full = 0; double kg = 0;
        for (auto& kv : m.tr) { dumps += kv.second.dumps; full += kv.second.full; kg += kv.second.kg; }
        const double perH = dumps * 3600 / secs, steady = dumps > 1 && m.lastDump > m.firstDump ? (dumps - 1) * 3600 / (m.lastDump - m.firstDump) : 0;
        const double meanBucket = m.bucketN > 1 ? m.bucketSum / m.bucketN : (bLo + bHi) / 2, ceiling = 3600 / (3 * meanBucket);
        printf("\n  ==== GOAL BENCH: NE-ORE, %.0f sim minutes (goal: 12 dumps/h, full 3-bucket loads) ====\n", S.minutes);
        printf("  dumps/h          %5.1f   (steady, first dump to last: %.1f; %d dumps, the first at %.0f s)\n", perH, steady, dumps, m.firstDump);
        printf("  full loads       %5d of %d  (3 buckets, >= %.1f t)\n", full, dumps, (3 * 5200 - 100) / 1000.0);
        printf("  t/h              %5.1f   (%.1f t tipped)\n", kg / 1000 * 3600 / secs, kg / 1000);
        printf("  loader ceiling   %5.1f   dumps/h (3 buckets at %.0f s mean, back to back)\n", ceiling, meanBucket);
        double idle = 0; for (auto& kv : m.loader) if (kv.first != "loading" && kv.first != "dumping") idle += kv.second;
        printf("  loader idle      %5.0f%%  (", m.loaderSecs ? 100 * idle / m.loaderSecs : 0.0); { bool f = true; for (auto& kv : m.loader) { printf("%s%s %.0f%%", f ? "" : ", ", kv.first.c_str(), 100 * kv.second / std::max(1.0, m.loaderSecs)); f = false; } } printf(")\n");
        printf("  deadlocks        %5d   (longest all-quiet: %.0f s at %.0f s)\n", m.deadlocks, m.worstQuiet, m.worstQuietAt);
        static const char* cols[] = {"loading", "waiting at load", "waiting near load", "hauling loaded", "tipping", "returning", "waiting elsewhere"};
        printf("\n  %-24s %5s %5s %6s %6s %6s %6s %6s %6s %6s %6s %6s\n", "truck (% of its time)", "dumps", "full", "cycle", "load", "@load", "nearL", "haul", "tip", "return", "elsew", "other");
        for (auto& n : S.trucks) {
            Truck& T = m.tr[n]; double tot = 0, other = 0; for (auto& kv : T.in) tot += kv.second; for (auto& kv : T.in) if (kv.first.rfind("other", 0) == 0) other += kv.second; tot = std::max(1.0, tot);
            printf("  %-24s %5d %5d %5.0fs", n.c_str(), T.dumps, T.full, T.cycleN ? T.cycles / T.cycleN : 0.0);
            for (auto c : cols) printf(" %5.0f%%", 100 * T.in[c] / tot); printf(" %5.0f%%\n", 100 * other / tot);
        }
        printf("\n  waiting, by reason (truck-seconds):\n");
        std::map<std::string, double> why; for (auto& kv : m.tr) for (auto& q : kv.second.why) why[q.first] += q.second;
        std::vector<std::pair<double, std::string>> ws; for (auto& kv : why) ws.push_back({kv.second, kv.first}); std::sort(ws.rbegin(), ws.rend());
        for (size_t i = 0; i < ws.size() && i < 12; i++) printf("    %6.0f  %s\n", ws[i].first, ws[i].second.c_str());
        printf("\n  longest stop (outside loading and tipping):\n");
        for (auto& n : S.trucks) { Truck& T = m.tr[n]; printf("    %-24s %4.0f s, ending %.0f s: %s\n", n.c_str(), T.longest, T.longestAt, T.longestWhy.c_str()); }
        printf("  ==== end goal bench ====\n");
        CHECK(perH >= 4, "goal bench smoke: at least 4 dumps an hour (%.1f)", perH);
        CHECK(!m.deadlocks, "goal bench smoke: no deadlock (%d; longest all-quiet %.0f s)", m.deadlocks, m.worstQuiet);
    };
    RunScene(S);
}
