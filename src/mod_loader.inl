// Shared by Fleet Board and Steady Loader, the same file in both: include it inside the glue's own namespace, after mod_truck.inl.
// ---- wheel loaders that mods bring: hinged in the middle, an arm on the front half, and on the arm a carrier that takes a bucket. The bucket
// is a machine of its own, pinned on and let go in the game. Found by what turns on what, and its levers by name. Seen in the game on the
// Volvo L350H (24 December 2026, build 8bc760ee0dcf, its player at the levers): the poses, limits and lever directions below, and
//   bucket +1050 the loader it is pinned to (0: let go); loader +11C8 = bucket +1A9C the load in it, kg (10462 with a scoop in, 0 tipped out)
struct ModLoader {
    uintptr_t spec = 0; bool ok = false; std::string why;   // why: said only of one that has the parts of a loader
    int front = -1, rear = -1, arm = -1, carrier = -1, nBody = 0; double axleF = 0, axleR = 0, axleY = 0, hinge = 0, steer = 0, armAt[2] = {}, pinAt[2] = {}, armLim[2] = {}, curlLim[2] = {};   // places: height, forward
    int cDrive = -1, cSteer = -1, cBrake = -1, cPark = -1, cLift = -1, cTilt = -1;
};
uintptr_t ModLoaderKg() { return MOD_SPEC == 0x1D70 ? 0x11C8 : 0; }      // known on that one build only: on another its load cannot be read, and it is not worked
uintptr_t ModPinnedTo() { return MOD_SPEC == 0x1D70 ? 0x1050 : 0; }
ModLoader ReadModLoader(uintptr_t spec, uintptr_t m) {
    ModLoader t; t.spec = spec; uintptr_t live, hin, art, axl, con;
    t.nBody = ListAt(m + MOD_BODIES, MOD_BODY_EACH, live, 64); int nh = ListAt(spec + 0x38, MOD_HINGE, hin, 64), na = ListAt(spec + MOD_ART, 0x1C0, art, 32), nx = ListAt(spec + MOD_AXLE, 0xA0, axl, 16), nc = ListAt(spec + MOD_CTL, MOD_CTL_EACH, con, 64);
    if (t.nBody < 4 || nh < 2 || na < 1 || nx != 2 || nc < 5) return t;
    auto is = [](const std::string& n, std::initializer_list<const char*> l) { for (const char* s : l) if (n == s) return true; return false; };
    for (int k = 0; k < nc && k < 32; k++) { std::string n = TextAt(con + MOD_CTL_EACH * k);
        if (is(n, {"throttle", "drive", "gas", "travel", "accelerator"})) t.cDrive = k; else if (is(n, {"steer", "steering"})) t.cSteer = k; else if (is(n, {"brake", "brakes", "service_brake", "foot_brake"})) t.cBrake = k;
        else if (is(n, {"park", "parking_brake", "handbrake", "park_brake"})) t.cPark = k; else if (is(n, {"lift", "boom", "arm", "arms", "raise", "loader_lift"})) t.cLift = k; else if (is(n, {"tilt", "bucket", "curl", "crowd", "loader_tilt"})) t.cTilt = k; }
    double z[2]; int on[2]; for (int k = 0; k < 2; k++) { float y = RdOr<float>(axl + 0xA0 * k + 0x34, NAN), zz = RdOr<float>(axl + 0xA0 * k + 0x38, NAN); on[k] = RdOr<int>(axl + 0xA0 * k + 0x20, -1); if (!std::isfinite(y) || !std::isfinite(zz) || on[k] < 0 || on[k] >= t.nBody) return t; z[k] = zz; t.axleY = y; }
    const int a = z[0] > z[1] ? 0 : 1; t.front = on[a]; t.rear = on[1 - a]; t.axleF = z[a]; t.axleR = z[1 - a]; if (t.front == t.rear) return t;
    for (int k = 0; k < na; k++) { uintptr_t q = art + 0x1C0 * k; int pa = RdOr<int>(q + 0x20, -1), ch = RdOr<int>(q + 0x24, -1); float hz = RdOr<float>(q + 0x38, NAN); if (!((pa == t.front && ch == t.rear) || (pa == t.rear && ch == t.front)) || !std::isfinite(hz)) continue;
        for (int i = 0; i < 2; i++) { float y = RdOr<float>(q + 0x40 + 0xC0 * i + 0x24, 0), lo = RdOr<float>(q + 0x40 + 0xC0 * i + 0x30, 0), hi = RdOr<float>(q + 0x40 + 0xC0 * i + 0x34, 0); if (std::fabs(y) > 0.9 && lo < -20 * DEG && hi > 20 * DEG && hi < 60 * DEG) { t.hinge = hz; t.steer = std::min(-lo, hi); } } }
    if (t.steer == 0) return t;
    // a hinge across the machine: its angle counts up as the front end rises (axis to the right, x < 0)
    auto hinge = [&](int from, double range, int& to, double* at, double* lim) { for (int k = 0; k < nh; k++) { uintptr_t q = hin + MOD_HINGE * k; float p[3], ax = RdOr<float>(q + 0x40, 0), lo = RdOr<float>(q + 0x50, NAN), hi = RdOr<float>(q + 0x54, NAN); int ch = RdOr<int>(q + 0x28, -1);
        if (RdOr<int>(q + 0x24, -1) != from || ch < 0 || ch >= t.nBody || std::fabs(ax) < 0.9 || !(hi - lo > range) || !ReadRaw(q + 0x30, p, sizeof p) || !std::isfinite(p[1]) || !std::isfinite(p[2])) continue;
        to = ch; at[0] = p[1]; at[1] = p[2]; lim[0] = ax < 0 ? lo : -hi; lim[1] = ax < 0 ? hi : -lo; return true; } return false; };
    if (!hinge(t.front, 40 * DEG, t.arm, t.armAt, t.armLim) || !hinge(t.arm, 60 * DEG, t.carrier, t.pinAt, t.curlLim)) return t;
    if (t.cDrive < 0 || t.cSteer < 0 || t.cBrake < 0 || t.cLift < 0 || t.cTilt < 0) { t.why = "a mod's wheel loader, but its levers go by names that are not known"; return t; }
    if (!ModLoaderKg()) { t.why = "a mod's wheel loader: how much is in its bucket cannot be read in this version of the game"; return t; }
    t.ok = true; return t;
}
