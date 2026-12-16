// An excavator as a job's loader (board_digger.cpp): it must be set up before its job starts, the setup is kept with the plan, the
// load place goes beside it within its reach, and a truck gets right up to it and is loaded. Included by tests.cpp.
static void TestExcavatorJob() {
    printf("an excavator loads the trucks\n");
    sim::World w; w.board.PlanOnOwnThread(false);
    w.Add("excavator_2", {0, 0}, 0); w.loaders.push_back(sim::FakeLoader{"excavator_2"}); w.loaders[0].still = true;   // (it never drives)
    w.Add("hauler_2", {40, -40}, 180);
    NavData d; d.grid = Land(200, Flat); w.board.SetNav(d); for (int i = 0; i < 30; i++) w.Step(1.0 / 60);
    Json r = Cmd(w.board, R"({"op":"dig.here","loader":"excavator_2","x":0,"z":4,"h":0})"); CHECK(r["ok"].Bool(), "dig.here: %s", r.Dump().c_str());
    int job = (int)r["job"].Num(), load = (int)r["load"].Num();
    Json st = StateOf(w.board); Json lp = Find(st["places"], load);
    V2 lpP{lp["x"].Num(), lp["z"].Num()}; double lpH = lp["h"].Num() * DEG; V2 bed = lpP - Dir(lpH) * 4.8;
    printf("    load place %.1f, %.1f facing %.0f: the body's middle %.1f m from the excavator\n", lpP.x, lpP.z, lp["h"].Num(), Len(bed));
    CHECK(Len(bed) > 2.8 && Len(bed) < 5.2 && std::cos(lpH - PI) > 0.9, "the load place is beside it, within its reach, facing away from the dig");
    Json dm = Cmd(w.board, R"({"op":"place.set","kind":"dump","x":-60,"z":-90,"h":-90})");
    char b[240]; snprintf(b, sizeof b, R"({"op":"job.set","id":%d,"dump":%d,"buckets":4,"trucks":["hauler_2"]})", job, (int)dm["id"].Num()); CHECK(Cmd(w.board, b)["ok"].Bool(), "job.set");
    snprintf(b, sizeof b, R"({"op":"job.start","id":%d})", job); Json s0 = Cmd(w.board, b);
    CHECK(!s0["ok"].Bool() && s0["error"].Str().find("set up") != std::string::npos, "a job with an excavator that was never set up does not start: %s", s0.Dump().c_str());
    // the controls lab asks; Steady Loader runs it and says what it found
    CHECK(Cmd(w.board, R"({"op":"digger.setup","name":"excavator_2"})")["ok"].Bool(), "digger.setup");
    FleetDiggerSetup g{}; CHECK(w.board.DiggerGet("excavator_2", &g) == 1 && g.state == FLEET_DIGGER_ASKED, "the setup is asked for");
    FleetDiggerSetup s{}; s.version = FLEET_LINK_VERSION; s.state = FLEET_DIGGER_DONE; snprintf(s.kind, sizeof s.kind, "excavator/9");
    for (int k = 0; k < 4; k++) { s.input[k] = k + 2; s.sign[k] = k & 1 ? -1 : 1; s.rate[k] = 0.5 + 0.1 * k; } s.bucket_open = 0.7; s.bucket_curl = -1.9; s.reach_min = 2.8; s.reach_max = 5.5; s.tail = 1.8; snprintf(s.note, sizeof s.note, "reach 2.8 to 5.5 m");
    w.board.DiggerPut("excavator_2", &s);
    Json one = PersonOf(w.board, "excavator_2"); CHECK(one["digger"]["state"].Str() == "done", "the page sees it set up: %s", one["digger"].Dump().c_str());
    // set up, a dig place beyond its reach is brought in to where it digs (3.7 to 4.3 m with this setup)
    CHECK(Cmd(w.board, R"({"op":"dig.here","loader":"excavator_2","x":0,"z":9,"h":0})")["ok"].Bool(), "dig.here again");
    { Json d0 = Find(StateOf(w.board)["places"], (int)StateOf(w.board)["jobs"][(size_t)0]["dig"].Num()); double r = std::hypot(d0["x"].Num(), d0["z"].Num());
      printf("    a dig place 9 m out is moved to %.2f m\n", r); CHECK(r > 3.7 && r < 4.3, "the dig place is brought within its reach (%.2f m)", r); }
    Json s1 = Cmd(w.board, b); CHECK(s1["ok"].Bool(), "and once set up it starts: %s", s1.Dump().c_str());
    // a setup is not run while its job works
    CHECK(!Cmd(w.board, R"({"op":"digger.setup","name":"excavator_2"})")["ok"].Bool(), "no setup while its job runs");
    // the plan keeps it
    { Board b2; std::string err; CHECK(b2.LoadPlan(w.board.PlanJson(), &err), "plan loads: %s", err.c_str()); FleetDiggerSetup q{}; CHECK(b2.DiggerGet("excavator_2", &q) == 1 && q.state == FLEET_DIGGER_DONE && q.input[3] == 5 && q.sign[1] == -1 && std::fabs(q.reach_max - 5.5) < 1e-9 && !strcmp(q.kind, "excavator/9"), "the plan keeps the setup"); }
    double closest = 99, loadingT = -1;
    for (int k = 0; k < 60 * 60 * 8; k++) {
        w.Step(1.0 / 60); auto it = w.board.Runs().find("hauler_2"); const sim::SimM* h = w.Find("hauler_2");
        if (h) closest = std::min(closest, Len(h->p - Dir(h->HR()) * 4.8));
        if (it != w.board.Runs().end() && it->second.st == Run::Loading && loadingT < 0) loadingT = w.t;
    }
    int loads = w.board.Runs().at("hauler_2").loads;
    printf("    stood to be loaded after %.0f s, its body's middle %.1f m from the excavator at the closest; %d loads in 8 minutes\n", loadingT, closest, loads);
    CHECK(loadingT > 0 && closest < 5.6, "the truck gets right up to the excavator (%.1f m)", closest);
    CHECK(loads >= 2, "and is loaded and goes to tip: %d loads", loads);
}
