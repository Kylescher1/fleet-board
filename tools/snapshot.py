#!/usr/bin/env python3
"""Takes a copy of the site the running game is on (read only: GET requests to the board) for build/scenario to play.
  python3 tools/snapshot.py DIR [--url http://127.0.0.1:8787]
DIR gets real.bin (ground, water, trees, the game's roads), plan.json and state.json. It is the owner's own site: keep it out of the repository.
From WSL it asks through curl.exe, as WSL itself cannot reach the game's port."""
import array, json, os, shutil, struct, subprocess, sys
def get(url):
    exe = shutil.which("curl.exe") or "curl"
    return subprocess.run([exe, "-s", "-f", "-m", "30", url], check=True, capture_output=True).stdout
def main():
    a = sys.argv[1:]; url = "http://127.0.0.1:8787"
    if "--url" in a: i = a.index("--url"); url = a[i + 1]; del a[i:i + 2]
    if len(a) != 1: sys.exit(__doc__)
    out = a[0]; os.makedirs(out, exist_ok=True)
    state = get(url + "/api/state?full=1"); plan = get(url + "/api/plan"); ter = get(url + "/api/terrain"); tr = get(url + "/api/trees")
    magic, gen, ver, w, h, T, k, _ = struct.unpack_from("<8I", ter); step, x0, z0, off = struct.unpack_from("<4f", ter, 32)
    assert magic == 0x31544246, "not a terrain answer"
    Y = array.array("f", [0]) * (w * h); W = array.array("f", [0]) * (w * h); at = 48
    for _ in range(k):
        tx, tz = struct.unpack_from("<2I", ter, at); at += 8
        q = array.array("H"); q.frombytes(ter[at:at + T * T * 2]); wet = ter[at + T * T * 3:at + T * T * 4]; at += T * T * 4
        for r in range(min(T, h - tz * T)):
            n = min(T, w - tx * T); o = (tz * T + r) * w + tx * T
            Y[o:o + n] = array.array("f", [off + v * 0.01 for v in q[r * T:r * T + n]]); W[o:o + n] = array.array("f", [v * 0.05 for v in wet[r * T:r * T + n]])
    _, nt = struct.unpack_from("<2I", tr); s = json.loads(state); roads = [r for r in s["roads"] if r.get("src") == "game"]
    with open(os.path.join(out, "real.bin"), "wb") as f:
        f.write(struct.pack("<2i3d", w, h, step, x0, z0)); f.write(Y.tobytes()); f.write(W.tobytes()); f.write(struct.pack("<i", nt)); f.write(tr[8:8 + nt * 8]); f.write(struct.pack("<i", len(roads)))
        for r in roads: f.write(struct.pack("<3i", 0, 0, len(r["pts"]))); f.write(b"".join(struct.pack("<2f", *p) for p in r["pts"]))
    open(os.path.join(out, "state.json"), "wb").write(state); open(os.path.join(out, "plan.json"), "wb").write(plan)
    print(f"{out}: {w}x{h} samples of {step} m, {nt} trees, {len(roads)} roads, {len(s['machines'])} machines")
main()
