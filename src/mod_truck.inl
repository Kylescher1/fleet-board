// Shared by Fleet Board and Steady Loader, the same file in both: include it inside the glue's own namespace, after ReadRaw, Rd and RdOr.
// ---- trucks that mods bring. They are all one class of the game: a list of bodies, joints, axles and named controls, read from the mod's
// file into a record the machine points at. Seen on two such machines in the game, number for number against their files:
//   machine +12E8 the record; +12F8 its bodies as they are now, E0 each, the pose at +20 (of the model's own origin, whichever body)
//   record  +20 bodies (name); +38 hinges, E0 each: parent +24, child +28, place +30, axis +40, limits +50 +54; +68 articulations, 1C0 each:
//           parent +20, child +24, place +30, two axes at +40 and +100: direction +20, limits +30 +34; +850 axles, A0 each: body +20, place +30
//           +7F0 controls, B0 each, by name. A control's value is in the machine's row of inputs at +50, 4 each, in the order of that list
constexpr uintptr_t MOD_INPUTS = 0x50;
// The machine's and the record's numbers above are build 25c710534b58's. Build 6b14b4017d86 (staging, 19 December 2026) moved them: the
// machine's record +1B30, its bodies +1B40; in the record hinges F0 each (same fields), articulations at +80, axles at +B68,
// controls at +B00, D0 each (name first, as before). Found by pairing the two builds' code; SetModLayout picks them by the game's id.
// 8bc760ee0dcf (staging, 19 Dec afternoon): record +1D70, bodies +1D80 now 0x100 each (frame still at +0x20); in the record hinges
// 0x100 each (the same fields first), articulations +80, axles +D80, controls +D00, F8 each. Found as for 6b14b4017d86.
uintptr_t MOD_BODY_EACH = 0xE0;
uintptr_t MOD_SPEC = 0x12E8, MOD_BODIES = 0x12F8, MOD_HINGE = 0xE0, MOD_ART = 0x68, MOD_AXLE = 0x850, MOD_CTL = 0x7F0, MOD_CTL_EACH = 0xB0;
void SetModLayout(const char* id) {
    if (id && !strcmp(id, "6b14b4017d86")) { MOD_SPEC = 0x1B30; MOD_BODIES = 0x1B40; MOD_HINGE = 0xF0; MOD_ART = 0x80; MOD_AXLE = 0xB68; MOD_CTL = 0xB00; MOD_CTL_EACH = 0xD0; }
    if (id && !strcmp(id, "8bc760ee0dcf")) { MOD_SPEC = 0x1D70; MOD_BODIES = 0x1D80; MOD_BODY_EACH = 0x100; MOD_HINGE = 0x100; MOD_ART = 0x80; MOD_AXLE = 0xD80; MOD_CTL = 0xD00; MOD_CTL_EACH = 0xF8; }
}
enum { MT_HINGE, MT_WHEELS, MT_TRACKS };
struct ModTruck {
    uintptr_t spec = 0; bool ok = false; std::string why; int front = 0, rear = 0, bed = -1, nBody = 0; int steer = MT_HINGE;
    double lf = 0, lr = 0, maxSteer = 0, ahead = 0, axleBack = 0, len = 0, bedMax = 0; int cDrive = -1, cSteer = -1, cTip = -1, cBrake = -1, cPark = -1;
    bool held = false;   // its steering lever turns the hinge for as long as it is held over (a mod's wheel loader, mod_loader.inl)
    double size = 1; double sign = 1;   // which way its steering goes: found out as it drives, should it not be the game's way
};
std::string TextAt(uintptr_t a) { uintptr_t p = 0; uint64_t n = 0; char b[64]; if (!Rd(a, p) || !Rd(a + 8, n) || !p || !n || n >= sizeof b || !ReadRaw(p, b, (size_t)n)) return ""; std::string s(b, (size_t)n); for (auto& c : s) c = (char)tolower((unsigned char)c); return s; }
int ListAt(uintptr_t a, size_t stride, uintptr_t& first, int most) { uintptr_t e = 0; if (!ListAt2(a, stride, first, e) || e < first || (e - first) % stride || (e - first) / stride > (size_t)most) return -1; return (int)((e - first) / stride); }
// The record's bodies, by name: their first and the size of one. With {first, end} the size is the span over the count;
// a list that keeps its count (8bc760ee0dcf) gives no span, so the size is the one every body's name reads well at.
bool BodyNames(uintptr_t spec, int n, uintptr_t& bod, size_t& bs) {
    uint64_t v[2]; if (n < 1 || !Rd(spec + 0x20, v)) return false;
    bod = (uintptr_t)v[0];
    if (v[1] > v[0]) { if ((v[1] - v[0]) % n) return false; bs = (size_t)((v[1] - v[0]) / n); return true; }
    if (v[1] != (uint64_t)n) return false;
    for (bs = 0x40; bs <= 0x800; bs += 8) { int k = 0; for (; k < n && !TextAt(bod + bs * k).empty(); k++) {} if (k == n) return true; }
    return false;
}
ModTruck ReadModTruck(uintptr_t m, uintptr_t spec) {
    ModTruck t; t.spec = spec; uintptr_t live, hin, art, axl, con, bod; size_t bs = 0; t.why = "it is a mod's machine, and not a dump truck the board can read";
    t.nBody = ListAt(m + MOD_BODIES, MOD_BODY_EACH, live, 64); int nh = ListAt(spec + 0x38, MOD_HINGE, hin, 64), na = ListAt(spec + MOD_ART, 0x1C0, art, 32), nx = ListAt(spec + MOD_AXLE, 0xA0, axl, 16), nc = ListAt(spec + MOD_CTL, MOD_CTL_EACH, con, 64);
    if (t.nBody < 2 || nh < 1 || na < 0 || nx < 0 || nc < 2 || !BodyNames(spec, t.nBody, bod, bs)) return t;
    auto is = [](const std::string& n, std::initializer_list<const char*> l) { for (const char* s : l) if (n == s) return true; return false; };
    auto has = [](const std::string& n, std::initializer_list<const char*> l) { for (const char* s : l) if (n.find(s) != std::string::npos) return true; return false; };
    for (int k = 0; k < nc && k < 32; k++) { std::string n = TextAt(con + MOD_CTL_EACH * k);
        if (is(n, {"throttle", "drive", "gas", "travel", "accelerator"})) t.cDrive = k; else if (is(n, {"steer", "steering", "turn", "wheel"})) t.cSteer = k; else if (is(n, {"tip", "dump", "bed", "hoist", "body", "tipper", "dump_bed", "bed_tip", "bed_lift"})) t.cTip = k;
        else if (is(n, {"brake", "brakes", "service_brake", "foot_brake"})) t.cBrake = k; else if (is(n, {"park", "parking_brake", "handbrake", "hand_brake", "park_brake"})) t.cPark = k; }
    int bedOn = -1;
    for (int k = 0; k < nh; k++) {
        uintptr_t a = hin + MOD_HINGE * k; int pa = RdOr<int>(a + 0x24, -1), ch = RdOr<int>(a + 0x28, -1); if (pa < 0 || ch < 0 || pa >= t.nBody || ch >= t.nBody) continue;
        std::string jn = TextAt(a), cn = TextAt(bod + bs * ch); float ax = RdOr<float>(a + 0x40, 0), lo = RdOr<float>(a + 0x50, 0), hi = RdOr<float>(a + 0x54, 0);
        if ((has(cn, {"bed", "dump", "tipper", "skip", "box"}) || has(jn, {"tip", "dump", "bed", "hoist"})) && !has(cn, {"gate", "ram"}) && std::fabs(ax) > 0.9 && hi - lo > 25 * DEG && hi - lo < 100 * DEG) { t.bed = ch; bedOn = pa; t.bedMax = (hi - lo) / DEG; break; }
    }
    if (t.bed < 0 || t.cTip < 0) return t;
    t.why = "it is a mod's dump truck, but the board cannot make out how it drives"; if (t.cDrive < 0 || t.cSteer < 0) return t;
    std::vector<std::pair<int, double>> ax; for (int k = 0; k < nx; k++) { float z = RdOr<float>(axl + 0xA0 * k + 0x38, NAN); int b = RdOr<int>(axl + 0xA0 * k + 0x20, -1); if (!std::isfinite(z) || std::fabs(z) > 30 || b < 0 || b >= t.nBody) return t; ax.push_back({b, z}); }
    if (nx == 0) {   // on tracks
        t.steer = MT_TRACKS; t.front = 0; t.rear = bedOn; t.lf = t.lr = 1.6; t.maxSteer = 40 * DEG; t.axleBack = 1.7; t.len = 8; t.ok = true; t.why.clear(); return t; }
    if (nx < 2) return t;
    double zf = -1e9, zr = 1e9; int bf = 0; for (auto& a : ax) { if (a.second > zf) zf = a.second, bf = a.first; zr = std::min(zr, a.second); }
    double sum = 0; int n = 0; t.steer = MT_WHEELS; t.front = t.rear = bedOn;
    for (int k = 0; k < na; k++) {
        uintptr_t a = art + 0x1C0 * k; int pa = RdOr<int>(a + 0x20, -1), ch = RdOr<int>(a + 0x24, -1); float hz = RdOr<float>(a + 0x38, NAN); if (pa < 0 || ch < 0 || pa >= t.nBody || ch >= t.nBody || !std::isfinite(hz)) continue;
        for (int q = 0; q < 2; q++) {
            float y = RdOr<float>(a + 0x40 + 0xC0 * q + 0x24, 0), lo = RdOr<float>(a + 0x40 + 0xC0 * q + 0x30, 0), hi = RdOr<float>(a + 0x40 + 0xC0 * q + 0x34, 0); if (std::fabs(y) < 0.9 || lo > -10 * DEG || hi < 10 * DEG || hi > 80 * DEG) continue;
            if (hz < zf - 0.5 && hz > zr + 0.5 && (bf == pa || bf == ch)) {
                t.steer = MT_HINGE; t.front = bf; t.rear = bf == pa ? ch : pa; t.maxSteer = hi; t.ahead = zf + 0.5; t.lf = t.ahead - hz; for (auto& x : ax) if (x.first != bf) sum += x.second, n++; if (!n) return t; t.lr = hz - sum / n; }
        }
    }
    if (t.steer == MT_WHEELS) { for (auto& x : ax) if (x.second < zf - 1) sum += x.second, n++; if (!n) return t; t.ahead = zf; t.lf = zf - sum / n; t.lr = 0; t.maxSteer = 35 * DEG; }
    t.axleBack = t.ahead - zr; t.len = t.axleBack + 4.8; if (t.lf < 0.5 || t.lf > 12 || t.lr < 0 || t.lr > 12 || t.axleBack > 20) return t;
    t.ok = true; t.why.clear(); return t;
}

// the size of a mod's body, from the mod's own file in the player's game folder (read here, never copied): where its rails are, how long and how
// wide it is, and how high the truck's own origin stands. All in the truck's own measures, metres, forward and up.
struct ModBed { bool ok = false; double railY = 0, railX = 0, front = 0, back = 0, volume = 0, nose = 0, tail = 0, half = 0, ground = 0; };
double NumAfter(const std::string& s, const char* key) { size_t a = 0, n = strlen(key); while ((a = s.find(key, a)) != std::string::npos) { size_t q = a + n; if (a && (isalnum((unsigned char)s[a - 1]) || s[a - 1] == '_')) { a = q; continue; } while (q < s.size() && s[q] == ' ') q++; if (q < s.size() && s[q] == '=') return atof(s.c_str() + q + 1); a = q; } return NAN; }
ModBed ParseModBed(const std::string& text) {
    ModBed b; double rad = 0, axY = 0, axZ = -1e9, track = 0, nose = -1e9; std::string sec; size_t p = 0; double hy = 0, fy = 0, rw = 0, fw = 0, fz = 0, cz = 0, lz = 0; bool hop = false; double tRad = 0, tAxY = 0;
    while (p < text.size()) {
        size_t e = text.find('\n', p); if (e == std::string::npos) e = text.size(); std::string l = text.substr(p, e - p); p = e + 1; if (size_t c = l.find('#'); c != std::string::npos) l.resize(c);
        size_t s = l.find_first_not_of(" \t"); if (s == std::string::npos) continue; if (l[s] == '[' && l.find('=') == std::string::npos) { sec = l; continue; }
        if (size_t k = l.find("hopper"); k != std::string::npos && !hop) { std::string q = l.substr(k + 6); hy = NumAfter(q, "rail_y"); fy = NumAfter(q, "floor_y"); rw = NumAfter(q, "rail_half_width"); fw = NumAfter(q, "floor_half_width"); fz = NumAfter(q, "front_z"); cz = NumAfter(q, "chute_z"); lz = NumAfter(q, "lip_z"); hop = true; }
        double v; if (sec.find("track_pair") != std::string::npos) {   // on tracks: the ground is under its rollers
            if (l.compare(s, 6, "axle_y") == 0) tAxY = atof(l.c_str() + l.find('=') + 1); if (l.compare(s, 6, "radius") == 0) tRad = atof(l.c_str() + l.find('=') + 1); continue; }
        if (!std::isnan(v = NumAfter(l, "radius")) && rad == 0 && l.find("radius") == s) rad = v;
        if (!std::isnan(v = NumAfter(l, "track")) && v > 1 && v < 5) track = std::max(track, v);
        if (sec.find("axle") != std::string::npos && l.compare(s, 2, "y ") == 0) axY = atof(l.c_str() + l.find('=') + 1);
        if (l.compare(s, 4, "at =") == 0) { size_t c1 = l.find(','), c2 = c1 == std::string::npos ? c1 : l.find(',', c1 + 1); if (c2 != std::string::npos) nose = std::max(nose, atof(l.c_str() + c2 + 1)); }
    }
    (void)axZ; double all[] = {hy, fy, rw, fw, fz, cz, lz}; for (double v : all) if (!std::isfinite(v) || std::fabs(v) > 30) return b;
    // where its floor starts up to the lip is the back of what is loaded; one that slopes all the way (a rock body) is loaded to 1 m from the lip
    const double back = fz - cz < 1 ? lz + 1 : cz;
    if (!hop || hy - fy < 0.3 || rw < 0.5 || rw > 4 || fz - back < 1 || cz < lz - 0.1 || nose < fz || nose > 30) return b;
    b.railY = hy; b.railX = rw; b.front = fz; b.back = back; b.volume = (fw + rw) * (hy - fy) * (fz - 0.5 * (cz + lz)); b.nose = nose + 0.25; b.tail = lz - 0.1; b.half = std::max(rw, track / 2 + 0.35) + 0.05; b.ground = tRad > 0 ? tAxY - tRad : rad > 0 && axY != 0 ? axY - rad : 0; b.ok = true; return b;
}
std::string ReadText(const std::string& path) { std::string s; FILE* f = fopen(path.c_str(), "rb"); if (!f) return s; char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0 && s.size() < 2000000) s.append(b, n); fclose(f); return s; }
// a mod's list of what it brings (its mod.toml): the file of the machine with this id, "" for none. The file need not be named after it
std::string ModItemFile(const std::string& list, const std::string& id) {
    auto val = [](const std::string& l) { size_t a = l.find('"'), b = a == std::string::npos ? a : l.find('"', a + 1); return b == std::string::npos ? std::string() : l.substr(a + 1, b - a - 1); };
    size_t p = 0; std::string sec, at, file; auto hit = [&] { return sec.compare(0, 8, "[[item]]") == 0 && at == id && !file.empty() && file.find_first_of("\\/:*?") == std::string::npos; };
    while (p < list.size()) {
        size_t e = list.find('\n', p); if (e == std::string::npos) e = list.size(); std::string l = list.substr(p, e - p); p = e + 1; size_t s = l.find_first_not_of(" \t"); if (s == std::string::npos) continue; l = l.substr(s);
        if (l[0] == '[') { if (hit()) return file; sec = l; at.clear(); file.clear(); continue; }
        if (l.compare(0, 2, "id") == 0 && l.find_first_of(" =") == 2) at = val(l); else if (l.compare(0, 4, "file") == 0 && l.find_first_of(" =") == 4) file = val(l);
    }
    return hit() ? file : "";
}
// a number of a section of such a file, by its key; of a list the k'th
double SecNum(const std::string& text, const char* section, const char* key, int k = 0) {
    size_t p = 0; std::string sec; const size_t n = strlen(key);
    while (p < text.size()) { size_t e = text.find('\n', p); if (e == std::string::npos) e = text.size(); std::string l = text.substr(p, e - p); p = e + 1; size_t s = l.find_first_not_of(" \t"); if (s == std::string::npos || l[s] == '#') continue; l = l.substr(s);
        if (l[0] == '[' && l.find('=') == std::string::npos) { sec = l.substr(0, l.find_last_of(']') + 1); continue; }
        if (sec != section || l.compare(0, n, key) || (n < l.size() && l[n] != ' ' && l[n] != '=')) continue; size_t q = l.find('='); if (q == std::string::npos) continue; q++; for (int i = 0; i < k; i++) { q = l.find(',', q); if (q == std::string::npos) return NAN; q++; }
        while (q < l.size() && (l[q] == ' ' || l[q] == '[')) q++; if (l.compare(q, 4, "true") == 0) return 1; if (l.compare(q, 5, "false") == 0) return 0; char* end; double v = strtod(l.c_str() + q, &end); return end == l.c_str() + q ? NAN : v; }
    return NAN;
}
struct ModBucket { bool ok = false; double half = 0, lipZ = 0, lipY = 0, volume = 0; };   // the lip in the bucket's own frame, forward and up; volume: width x depth x wall, m3
ModBucket ParseModBucket(const std::string& t) {
    ModBucket b; const char* s = "[bucket]"; b.half = SecNum(t, s, "half_width"); b.lipZ = SecNum(t, s, "strike_lip"); b.lipY = SecNum(t, s, "strike_lip", 1); if (std::isnan(b.lipZ)) { b.lipZ = SecNum(t, s, "lip_z"); b.lipY = 0.03; }
    b.volume = 2 * b.half * SecNum(t, s, "depth") * SecNum(t, s, "wall_height"); b.ok = std::isfinite(b.lipZ) && std::isfinite(b.lipY) && std::isfinite(b.volume) && b.half > 0.5 && b.half < 4 && b.volume > 0.5 && b.volume < 80; return b;
}
// the file machine "delivered_abc_2" comes from: abc.toml in one of the mods' folders. take: is given each one found, true: that is it
template <class F> bool ModFiles(const std::string& machine, F take) {
    char exe[MAX_PATH] = {}; GetModuleFileNameA(nullptr, exe, sizeof exe); std::string dir = exe; dir.resize(dir.find_last_of("\\/") == std::string::npos ? 0 : dir.find_last_of("\\/"));
    std::string want = machine; if (want.compare(0, 10, "delivered_") == 0) want = want.substr(10); std::vector<std::string> names{want};
    if (size_t u = want.find_last_of('_'); u != std::string::npos && want.find_first_not_of("0123456789", u + 1) == std::string::npos) names.push_back(want.substr(0, u));
    for (auto& n : names) if (n.find_first_of("\\/:.*?") != std::string::npos) return false;
    for (const std::string& root : {dir + "\\mods", dir + "\\..\\..\\workshop\\content\\5275590"}) {
        WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA((root + "\\*").c_str(), &fd); if (h == INVALID_HANDLE_VALUE) continue; bool got = false;
        do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == '.') continue;
            for (auto& n : names) for (const char* sub : {"\\", "\\machines\\"}) if (!got) { std::string t = ReadText(root + "\\" + fd.cFileName + sub + n + ".toml"); if (!t.empty()) got = take(t); }
            if (!got) if (std::string list = ReadText(root + "\\" + fd.cFileName + "\\mod.toml"); !list.empty()) for (auto& n : names) if (!got) if (std::string file = ModItemFile(list, n); !file.empty()) got = take(ReadText(root + "\\" + fd.cFileName + "\\" + file));
        } while (!got && FindNextFileA(h, &fd));
        FindClose(h); if (got) return true;
    }
    return false;
}
ModBed FindModBed(const std::string& machine) { ModBed got; ModFiles(machine, [&](const std::string& t) { got = ParseModBed(t); return got.ok; }); return got; }
constexpr double STOCK_BED = 9.0;   // m3, the game's own hauler: a mod's truck gets its buckets in the same measure
