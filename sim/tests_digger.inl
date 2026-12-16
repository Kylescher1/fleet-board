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
    CHECK(s0["ok"].Bool() && s0["settingUp"].Bool() && !StateOf(w.board)["jobs"][(size_t)0]["active"].Bool(), "a job with an excavator that was never set up asks for its setup and waits: %s", s0.Dump().c_str());
    FleetDiggerSetup g{}; CHECK(w.board.DiggerGet("excavator_2", &g) == 1 && g.state == FLEET_DIGGER_ASKED, "the setup is asked for");
    // not wanted after all: Stop takes the ask back; the controls lab (or the job card's Set up) asks again
    snprintf(b, sizeof b, R"({"op":"job.stop","id":%d})", job); CHECK(Cmd(w.board, b)["ok"].Bool(), "job.stop");
    CHECK(w.board.DiggerGet("excavator_2", &g) == 1 && g.state == FLEET_DIGGER_NONE, "Stop takes the ask back (state %d)", g.state);
    CHECK(Cmd(w.board, R"({"op":"digger.setup","name":"excavator_2"})")["ok"].Bool(), "digger.setup");
    CHECK(w.board.DiggerGet("excavator_2", &g) == 1 && g.state == FLEET_DIGGER_ASKED, "the setup is asked for");
    snprintf(b, sizeof b, R"({"op":"job.start","id":%d})", job);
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

// "This excavator loads the trucks": the board sets it up by itself. Start with an excavator that was never set up asks for its setup,
// which Steady Loader (here the sim's stand-in, as digger_glue.inl) begins only with nobody in it or within 15 m; once it is done the
// job's dig place and load spot are fitted to the reach it found and the job starts. A failed setup, Stop and STOP ALL each leave the
// job stopped, and the game's own excavator is refused with the reason.
static void TestExcavatorAutoSetup() {
    printf("an excavator chosen as a job's loader sets itself up\n");
    auto make = [](sim::World& w, bool fails) {
        w.board.PlanOnOwnThread(false);
        w.Add("excavator_2", {0, 0}, 0); sim::FakeLoader L{"excavator_2"}; L.still = true; L.digger = true; L.setupFails = fails; L.reachMax = 7.5; w.loaders.push_back(L);
        w.Add("excavator_9", {60, 0}, 0).digWhyNot = "it is the game's own excavator, and Steady Loader cannot read its arm";
        w.Add("hauler_2", {40, -40}, 180);
        sim::SimM& p = w.Add("walker", {6, -6}, 0); p.pause = 1e9;   // somebody standing beside it
        NavData d; d.grid = Land(200, Flat); w.board.SetNav(d); for (int i = 0; i < 30; i++) w.Step(1.0 / 60);
    };
    auto run = [](sim::World& w, double s) { for (int k = 0; k < (int)(s * 60); k++) w.Step(1.0 / 60); };
    auto job0 = [](sim::World& w) { return StateOf(w.board)["jobs"][(size_t)0]; };
    sim::World w; make(w, false);
    // the game's own excavator: never a loader, and the page says why
    { Json e = PersonOf(w.board, "excavator_9"); CHECK(e["digger"]["cannot"].Str().find("game's own") != std::string::npos, "the page says why the game's own excavator cannot load: %s", e["digger"].Dump().c_str());
      Json r = Cmd(w.board, R"({"op":"dig.here","loader":"excavator_9","x":60,"z":4,"h":0})"); CHECK(!r["ok"].Bool() && r["error"].Str().find("cannot") != std::string::npos, "dig.here refuses it: %s", r.Dump().c_str()); }
    // Dig here with the excavator (not set up: its reach is not known), a dump spot, a truck
    Json r = Cmd(w.board, R"({"op":"dig.here","loader":"excavator_2","x":0,"z":9,"h":0})"); CHECK(r["ok"].Bool(), "dig.here: %s", r.Dump().c_str());
    const int job = (int)r["job"].Num(); char b[240];
    { Json r9 = Cmd(w.board, (std::string(R"({"op":"job.set","id":)") + std::to_string(job) + R"(,"loader":"excavator_9"})").c_str()); CHECK(!r9["ok"].Bool() && r9["error"].Str().find("game's own") != std::string::npos, "nor can a job card choose it: %s", r9.Dump().c_str()); }
    Json dm = Cmd(w.board, R"({"op":"place.set","kind":"dump","x":-60,"z":-90,"h":-90})");
    snprintf(b, sizeof b, R"({"op":"job.set","id":%d,"dump":%d,"buckets":3,"trucks":["hauler_2"]})", job, (int)dm["id"].Num()); CHECK(Cmd(w.board, b)["ok"].Bool(), "job.set");
    char start[80]; snprintf(start, sizeof start, R"({"op":"job.start","id":%d})", job);
    // in it: refused at once
    w.seated = "excavator_2"; run(w, 0.2);
    { Json s = Cmd(w.board, start); CHECK(!s["ok"].Bool() && s["error"].Str().find("get out") != std::string::npos, "not while you sit in it: %s", s.Dump().c_str()); }
    w.seated.clear(); run(w, 0.2);
    { Json s = Cmd(w.board, start); CHECK(s["ok"].Bool() && s["settingUp"].Bool(), "Start asks for its setup: %s", s.Dump().c_str()); }
    run(w, 5);
    { Json j = job0(w), e = PersonOf(w.board, "excavator_2");
      printf("    asked, somebody 8 m away: \"%s\" / \"%s\"\n", e["digger"]["note"].Str().c_str(), j["loaderStatus"].Str().c_str());
      CHECK(!j["active"].Bool() && j["settingUp"].Bool() && e["digger"]["state"].Str() == "asked" && e["digger"]["thenStart"].Str() == j["name"].Str(), "the job waits for the setup: %s", e["digger"].Dump().c_str());
      CHECK(e["digger"]["note"].Str().find("walker") != std::string::npos && j["loaderStatus"].Str().find("setting up") != std::string::npos, "and the card says who holds it");
      CHECK(w.loaders[0].setupBegun == 0, "it does not begin with somebody within 15 m"); }
    w.Find("walker")->p = {30, -30}; run(w, 2);
    { Json e = PersonOf(w.board, "excavator_2"); CHECK(w.loaders[0].setupBegun == 1 && e["digger"]["state"].Str() == "running" && !job0(w)["active"].Bool(), "with everybody clear it begins; the job still waits: %s", e["digger"].Dump().c_str()); }
    const V2 h0 = w.Find("hauler_2")->p;
    run(w, 36);
    { Json e = PersonOf(w.board, "excavator_2"); double moved = Len(w.Find("hauler_2")->p - h0); printf("    the truck moved %.1f m during the setup\n", moved);
      CHECK(e["digger"]["state"].Str() == "running" && !job0(w)["active"].Bool() && moved < 0.5, "no truck drives while the arm is being set up (%.1f m)", moved); }
    run(w, 5);
    { Json j = job0(w), st = StateOf(w.board), e = PersonOf(w.board, "excavator_2");
      CHECK(e["digger"]["state"].Str() == "done" && j["active"].Bool() && !j["settingUp"].Bool(), "set up, the job starts by itself: %s", j.Dump().c_str());
      Json dg = Find(st["places"], (int)j["dig"].Num()), lp = Find(st["places"], (int)j["load"].Num()); double rd = std::hypot(dg["x"].Num(), dg["z"].Num());
      V2 bed = V2{lp["x"].Num(), lp["z"].Num()} - Dir(lp["h"].Num() * DEG) * 4.8;
      printf("    the dig place 9 m out is now %.1f m out (it digs %.1f to %.1f); the truck's body at the load spot %.1f m from it\n", rd, e["digger"]["digFrom"].Num(), e["digger"]["digTo"].Num(), Len(bed));
      CHECK(rd >= e["digger"]["digFrom"].Num() - 0.05 && rd <= e["digger"]["digTo"].Num() + 0.05, "the dig place is fitted to the reach it found (%.1f m)", rd);
      CHECK(Len(bed) > 2.8 && Len(bed) < 7.2, "the load spot is within its reach (%.1f m)", Len(bed)); }
    run(w, 8 * 60);
    { int loads = w.board.Runs().at("hauler_2").loads; printf("    %d loads in the 8 minutes after\n", loads); CHECK(loads >= 2, "and the trucks are loaded: %d loads", loads); }
    // the plan keeps the setup: started again, it does not set itself up again
    snprintf(b, sizeof b, R"({"op":"job.stop","id":%d})", job); Cmd(w.board, b);
    { Json s = Cmd(w.board, start); CHECK(s["ok"].Bool() && !s["settingUp"].Bool() && w.loaders[0].setupBegun == 1, "set up once, a job starts at once after: %s", s.Dump().c_str()); }

    // a setup that fails: the job stays stopped and its card says why
    { sim::World f; make(f, true); f.Find("walker")->p = {30, -30};
      Json r2 = Cmd(f.board, R"({"op":"dig.here","loader":"excavator_2","x":0,"z":4,"h":0})"); int j2 = (int)r2["job"].Num(); Json dm2 = Cmd(f.board, R"({"op":"place.set","kind":"dump","x":-60,"z":-90,"h":-90})");
      snprintf(b, sizeof b, R"({"op":"job.set","id":%d,"dump":%d,"trucks":["hauler_2"]})", j2, (int)dm2["id"].Num()); Cmd(f.board, b);
      snprintf(b, sizeof b, R"({"op":"job.start","id":%d})", j2); CHECK(Cmd(f.board, b)["settingUp"].Bool(), "Start asks for the setup");
      run(f, 45); Json j = job0(f);
      printf("    failed: \"%s\"\n", j["loaderStatus"].Str().c_str());
      CHECK(!j["active"].Bool() && !j["settingUp"].Bool() && j["loaderStatus"].Str().find("setup failed") != std::string::npos && j["loaderStatus"].Str().find("no control moved") != std::string::npos, "a failed setup leaves the job stopped, with the reason: %s", j.Dump().c_str());
      CHECK(f.Find("hauler_2") && Len(f.Find("hauler_2")->p - V2{40, -40}) < 0.5, "and no truck drove");
      // Stop while it runs: the ask is taken back, the stand-in lets go, and nothing starts later
      f.loaders[0].setupFails = false; CHECK(Cmd(f.board, b)["settingUp"].Bool(), "Start again (try again)"); run(f, 3);
      CHECK(f.loaders[0].setupT >= 0, "it runs");
      snprintf(b, sizeof b, R"({"op":"job.stop","id":%d})", j2); Cmd(f.board, b); run(f, 1);
      CHECK(f.loaders[0].setupT < 0 && PersonOf(f.board, "excavator_2")["digger"]["state"].Str() == "none", "Stop stops the setup part way");
      run(f, 60); CHECK(!job0(f)["active"].Bool(), "and the job does not start later");
      // STOP ALL as well
      snprintf(b, sizeof b, R"({"op":"job.start","id":%d})", j2); Cmd(f.board, b); run(f, 3); CHECK(f.loaders[0].setupT >= 0, "it runs again");
      Cmd(f.board, R"({"op":"stopall"})"); run(f, 60);
      CHECK(f.loaders[0].setupT < 0 && !job0(f)["active"].Bool() && !job0(f)["settingUp"].Bool(), "STOP ALL stops it too"); }
    // on a slope it is not asked for
    { sim::World s; s.board.PlanOnOwnThread(false); s.Add("excavator_2", {0, 0}, 0); NavData d; d.grid = Land(200, [](double x, double) { return 0.4 * x; }); s.board.SetNav(d); run(s, 0.5);
      Json q = Cmd(s.board, R"({"op":"digger.setup","name":"excavator_2"})"); CHECK(!q["ok"].Bool() && q["error"].Str().find("slope") != std::string::npos, "not on a slope: %s", q.Dump().c_str()); }
}
