// The size of a mod truck's body as read from its file (src/mod_truck.inl), and which file of a mod a machine comes from. The files here are
// made up, with the shapes of the real ones: a body with a chute at its tail, one whose floor slopes all the way, and one on tracks.
//   modbed file.toml ...   reads real files instead and prints what it makes of them
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>
#include "modbed_part.inl"
static int fails = 0;
#define CHECK(c) do { if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
static bool Near(double a, double b) { return std::fabs(a - b) < 0.02; }
int main(int argc, char** argv) {
    for (int i = 1; i < argc; i++) { ModBucket k = ParseModBucket(ReadText(argv[i])); if (k.ok) { printf("%s: a bucket, half %.3f, lip %.3f %.3f, %.2f m3\n", argv[i], k.half, k.lipZ, k.lipY, k.volume); continue; } ModBed b = ParseModBed(ReadText(argv[i])); printf("%s: ok %d, rail %.2f, front %.2f, back %.2f, %.1f m3, ground %.2f\n", argv[i], b.ok, b.railY, b.front, b.back, b.volume, b.ground); }
    if (argc > 1) return 0;
    auto file = [](const char* hopper, const char* run) { return std::string("[[body]]\nname = \"bed\"\nshape = [\n  { hopper = { ") + hopper + " } },\n]\n" + run + "\n[[lamp]]\nat = [0.5, 1.0, 4.0]\n"; };
    const char* wheels = "[wheels]\nradius = 1.0\n[[axle]]\nz = 2.0\ny = 1.1\ntrack = 3.0\n";
    ModBed a = ParseModBed(file("floor_half_width = 1.0, rail_half_width = 1.2, floor_y = 0.4, rail_y = 1.6, front_z = -3.0, chute_z = -6.2, lip_z = -8.0", wheels));
    CHECK(a.ok && Near(a.back, -6.2) && Near(a.front, -3.0) && Near(a.ground, 0.1));
    ModBed r = ParseModBed(file("floor_half_width = 1.86, rail_half_width = 1.885, floor_y = 2.17, rail_y = 3.32, front_z = 0.67, chute_z = 0.55, lip_z = -3.71", wheels));
    CHECK(r.ok && Near(r.back, -2.71) && r.volume > 8 && r.volume < 11);
    ModBed t = ParseModBed(file("floor_half_width = 2.16, rail_half_width = 2.25, floor_y = 0.24, rail_y = 1.56, front_z = 0.68, chute_z = -3.28, lip_z = -3.385", "[[track_pair]]\naxle_y = -0.58\nradius = 0.45\n"));
    CHECK(t.ok && Near(t.ground, -1.03));
    CHECK(!ParseModBed(file("floor_half_width = 1.0, rail_half_width = 1.2, floor_y = 0.4, rail_y = 1.6, front_z = 0.5, chute_z = 0.4, lip_z = -0.4", wheels)).ok);
    CHECK(!ParseModBed("name = \"no body\"\n").ok);
    const std::string bk = "name = \"b\"\n[[body]]\nhalf_width = 9\n[bucket]\nhalf_width = 1.945\ndepth = 2.10\nwall_height = 1.39\nlip_z = 2.415\nstrike_lip = [2.415,0.032]\n[[recovery]]\nlip_z = 1\n";
    ModBucket u = ParseModBucket(bk); CHECK(u.ok && Near(u.half, 1.945) && Near(u.lipZ, 2.415) && std::fabs(u.lipY - 0.032) < 1e-6 && Near(u.volume, 11.355)); CHECK(!ParseModBucket("[bucket]\nhalf_width = 2\n").ok);
    CHECK(SecNum("[[steer]]\nheld = true\n", "[[steer]]", "held") == 1 && std::isnan(SecNum("[[steer]]\nheld_up = true\n", "[[steer]]", "held")) && std::isnan(SecNum(bk, "[bucket]", "nothing")));
    const std::string list = "id = \"a_mod\"\nname = \"A mod\"\n\n[[item]]\nid = \"big_truck\"\nfile = \"loader.toml\"\n\n[[item]]\nfile = \"classic.toml\"\nid = \"big_truck_classic\"\n[[item]]\nid = \"out\"\nfile = \"..\\\\x.toml\"\n";
    CHECK(ModItemFile(list, "big_truck") == "loader.toml" && ModItemFile(list, "big_truck_classic") == "classic.toml");
    CHECK(ModItemFile(list, "a_mod").empty() && ModItemFile(list, "out").empty() && ModItemFile(list, "none").empty());
    printf("%s\n", fails ? "failed" : "mod truck bodies: ok"); return fails ? 1 : 0;
}
