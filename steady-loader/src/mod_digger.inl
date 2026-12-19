// Shared by Fleet Board and Steady Loader, the same file in both: include it inside the glue's own namespace, after mod_truck.inl.
// ---- excavators of the mods' class of machines (mod_truck.inl has the record's layout): a house that swings on the tracks, a boom,
// a stick and a bucket, each child of a hinge. Found by the names of its bodies, which the excavator mods seen all use (the EX-55:
// under, house, post, boom, stick, bucket; the Long Reach Excavator: chassis, house, boom, stick, bucket; the R 9350: hull, house,
// boom, stick, bucket). NOT seen in the game yet: this reads what mod_truck.inl reads (seen on two mod dump trucks, number for number
// against their files), and nothing else. The game's own excavator is read this way only if it is of the same class.
struct ModDigger {
    uintptr_t spec = 0; bool ok = false; std::string why;
    int base = -1, house = -1, boom = -1, stick = -1, bucket = -1, nBody = 0;
    float pin[3][3] = {};                   // the boom's foot, the stick's pin, the bucket's pin: where their hinges are, in the machine's own frame
    std::vector<std::string> ctl;           // its controls by name (lower case), in the order of its inputs (row + MOD_INPUTS + 4 k)
};
inline bool DigName(const std::string& n, std::initializer_list<const char*> l) { for (const char* s : l) if (n == s) return true; return false; }
ModDigger ReadModDigger(uintptr_t m, uintptr_t spec) {
    ModDigger d; d.spec = spec; d.why = "it is a mod's machine, and not an excavator the loader can read";
    uintptr_t live = 0, hin = 0, con = 0, bod = 0, be = 0;
    d.nBody = ListAt(m + MOD_BODIES, MOD_BODY_EACH, live, 64); int nh = ListAt(spec + 0x38, MOD_HINGE, hin, 64), nc = ListAt(spec + MOD_CTL, MOD_CTL_EACH, con, 64);
    if (d.nBody < 4 || nh < 3 || nc < 3 || !Rd(spec + 0x20, bod) || !Rd(spec + 0x28, be) || be <= bod || (be - bod) % d.nBody) return d;
    size_t bs = (be - bod) / d.nBody;
    for (int i = 0; i < d.nBody; i++) {
        std::string n = TextAt(bod + bs * i);
        if (d.house < 0 && DigName(n, {"house", "upper", "superstructure", "upperstructure", "tourelle", "turret", "oberwagen"})) d.house = i;
        else if (d.base < 0 && DigName(n, {"under", "undercarriage", "chassis", "hull", "base", "carbody", "lower", "frame", "unterwagen", "tracks"})) d.base = i;
        else if (d.boom < 0 && DigName(n, {"boom", "fleche", "ausleger"})) d.boom = i;
        else if (d.stick < 0 && DigName(n, {"stick", "arm", "dipper", "balancier", "stiel"})) d.stick = i;
        else if (d.bucket < 0 && DigName(n, {"bucket", "godet", "coupler", "loeffel", "attachment"})) d.bucket = i;
    }
    if (d.house < 0 || d.boom < 0 || d.stick < 0 || d.bucket < 0) return d;
    if (d.base < 0) d.base = d.house == 0 ? 1 : 0;
    d.why = "an excavator, but the pins of its boom, stick and bucket were not found";
    int got = 0;
    for (int k = 0; k < nh; k++) {
        uintptr_t a = hin + MOD_HINGE * k; int ch = RdOr<int>(a + 0x28, -1); int which = ch == d.boom ? 0 : ch == d.stick ? 1 : ch == d.bucket ? 2 : -1; if (which < 0) continue;
        float p[3]; if (!ReadRaw(a + 0x30, p, sizeof p) || !std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2]) || std::fabs(p[1]) > 40 || std::fabs(p[2]) > 60) return d;
        memcpy(d.pin[which], p, sizeof p); got |= 1 << which;
    }
    if (got != 7) return d;
    for (int k = 0; k < nc && k < 32; k++) d.ctl.push_back(TextAt(con + MOD_CTL_EACH * k));
    d.ok = true; d.why.clear(); return d;
}
