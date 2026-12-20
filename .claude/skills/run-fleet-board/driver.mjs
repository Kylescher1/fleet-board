// Drive the Fleet Board page against the simulator, headless. Starts build/fleet_sim on a free port (never 8787: the
// real game's board lives there), opens the page in Playwright's Chromium, runs the commands read from stdin, one a line,
// then stops both. Run from the repo root:
//
//   node .claude/skills/run-fleet-board/driver.mjs [--empty|--staked|--nojob|--excavator] [--trucks N] [--speed X]
//        [--size 1440x900] [--url http://...]   (--url: attach to a board that is already running; no sim started)
//
// Commands (stdin):  open [#hash]       load the page (waits for the board to answer)
//                    shot NAME          screenshot -> $SHOTS/NAME.png (SHOTS default /tmp/fleet-board-shots)
//                    click SELECTOR     Playwright selector, e.g. text=Jobs or button:has-text("Send")
//                    key KEY            keyboard press, e.g. r, Escape, Enter, Control+z
//                    type TEXT          type into the focused element
//                    mouse X Y          click at page coordinates; `mouse dbl X Y` double-clicks
//                    wait-text TEXT     wait (15 s) until TEXT is on the page
//                    sleep MS           wait
//                    eval JS            evaluate in the page, prints the result as JSON
//                    state [KEY]        GET /api/state?full=1 and print it (or only KEY)
//                    cmd {JSON}         POST /api/cmd with the board's header (sim only)
//                    size WxH           resize the viewport
//                    errors             print the page's console errors so far (404s of ground calls are expected
//                                       on the sim: it has no ground) and exit 1 at the end if there were others
//                    # ...              comment
import { spawn } from "node:child_process";
import { createRequire } from "node:module";
import fs from "node:fs"; import net from "node:net"; import path from "node:path"; import readline from "node:readline";
const ROOT = process.cwd(), require = createRequire(path.join(ROOT, "build", "x.js"));
let pw; try { pw = require("playwright-core"); } catch { try { pw = require("playwright"); } catch { console.error("no playwright: npm install --prefix build --ignore-scripts playwright-core@1.66.0"); process.exit(2); } }
const argv = process.argv.slice(2), val = (f, d) => { const i = argv.indexOf(f); return i >= 0 ? argv[i + 1] : d; };
const SHOTS = process.env.SHOTS || "/tmp/fleet-board-shots"; fs.mkdirSync(SHOTS, { recursive: true });
const [W, H] = val("--size", "1440x900").split("x").map(Number);
const EXPECTED = /\/api\/(features|terrain|trees|layers)|favicon|404 \(Not Found\)/;
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const freePort = () => new Promise((res) => { const s = net.createServer(); s.listen(0, "127.0.0.1", () => { const p = s.address().port; s.close(() => res(p)); }); });
async function until(what, fn, ms = 15000) { const t0 = Date.now(); for (;;) { try { const v = await fn(); if (v) return v; } catch {} if (Date.now() - t0 > ms) throw new Error("timed out: " + what); await sleep(150); } }

let base = val("--url"), sim = null, browser = null, bad = 0;
const stop = async () => { try { await browser?.close(); } catch {} if (sim) sim.kill("SIGTERM"); };
process.on("SIGINT", async () => { await stop(); process.exit(130); });
try {
  if (!base) {
    const SIM = path.join(ROOT, "build", "fleet_sim");
    if (!fs.existsSync(SIM)) { console.error("no build/fleet_sim: make -j8 build/fleet_sim"); process.exit(2); }
    const port = await freePort(); base = `http://127.0.0.1:${port}`;
    const simArgs = ["--port", String(port)];
    for (const f of ["--empty", "--staked", "--nojob", "--excavator", "--surface"]) if (argv.includes(f)) simArgs.push(f);
    for (const f of ["--trucks", "--speed"]) if (val(f)) simArgs.push(f, val(f));
    sim = spawn(SIM, simArgs, { cwd: ROOT, stdio: ["ignore", "ignore", "pipe"] });
    sim.on("exit", (c) => { if (c) console.error(`fleet_sim exited ${c}`); });
  }
  await until("the board at " + base, async () => (await fetch(base + "/api/state")).ok);
  console.log(`board: ${base}${sim ? " (fleet_sim " + sim.pid + ")" : ""}`);
  // playwright-core wants the Chromium build it was released with; if that one is not downloaded, use any Chromium
  // already in Playwright's cache (CHROME=/path/to/chrome overrides both)
  const cached = () => { const d = path.join(process.env.HOME, ".cache", "ms-playwright"); const out = [];
    for (const n of fs.existsSync(d) ? fs.readdirSync(d).sort().reverse() : []) for (const f of ["chrome-headless-shell-linux64/chrome-headless-shell", "chrome-linux64/chrome", "chrome-linux/chrome"]) if (fs.existsSync(path.join(d, n, f))) out.push(path.join(d, n, f));
    return out; };
  for (const exe of [process.env.CHROME, undefined, ...cached()]) {
    if (exe === undefined && process.env.CHROME) continue;
    try { browser = await pw.chromium.launch({ headless: true, args: ["--no-sandbox"], executablePath: exe }); if (exe) console.log("chromium: " + exe); break; } catch (e) { if (exe === undefined && !/Executable doesn't exist/.test(e.message)) throw e; }
  }
  if (!browser) throw new Error("no Chromium: npx playwright-core install chromium-headless-shell, or CHROME=/path/to/chrome");
  const page = await (await browser.newContext({ viewport: { width: W, height: H } })).newPage();
  const errs = [];
  page.on("console", (m) => { if (m.type() === "error") errs.push(m.text()); });
  page.on("pageerror", (e) => errs.push("uncaught: " + e.message));
  const api = async (p, body) => (await fetch(base + p, body ? { method: "POST", headers: { "Content-Type": "application/json", "X-Fleet-Board": "1" }, body } : { cache: "no-store" })).json();
  const rl = readline.createInterface({ input: process.stdin });
  for await (const raw of rl) {
    const line = raw.trim(); if (!line || line.startsWith("#")) continue;
    const sp = line.indexOf(" "), c = sp < 0 ? line : line.slice(0, sp), a = sp < 0 ? "" : line.slice(sp + 1);
    try {
      if (c === "open") { await page.goto(base + "/" + a); await until("the page connected", () => page.evaluate(() => document.body && document.body.innerText.length > 50)); await sleep(800); }
      else if (c === "shot") { const f = path.join(SHOTS, (a || "shot") + ".png"); await page.screenshot({ path: f }); console.log("shot " + f); }
      else if (c === "click") await page.click(a, { timeout: 5000 });
      else if (c === "key") await page.keyboard.press(a);
      else if (c === "type") await page.keyboard.type(a);
      else if (c === "mouse") { const p = a.split(/\s+/), dbl = p[0] === "dbl"; const [x, y] = p.slice(dbl ? 1 : 0).map(Number); dbl ? await page.mouse.dblclick(x, y) : await page.mouse.click(x, y); }
      else if (c === "wait-text") await page.waitForFunction((t) => document.body.innerText.includes(t), a, { timeout: 15000 });
      else if (c === "sleep") await sleep(Number(a));
      else if (c === "eval") console.log(JSON.stringify(await page.evaluate(a)));
      else if (c === "state") { const s = await api("/api/state?full=1"); console.log(JSON.stringify(a ? s[a] : s).slice(0, 4000)); }
      else if (c === "cmd") { if (!sim) throw new Error("cmd refused: attached with --url (never POST to a real game's board)"); console.log(JSON.stringify(await api("/api/cmd", a))); }
      else if (c === "size") { const [w, h] = a.split("x").map(Number); await page.setViewportSize({ width: w, height: h }); }
      else if (c === "errors") { const other = errs.filter((e) => !EXPECTED.test(e)); console.log(`console errors: ${errs.length} (${other.length} unexpected)`); other.forEach((e) => console.log("  " + e)); bad += other.length; errs.length = 0; }
      else throw new Error("unknown command " + c);
      console.log("ok " + line.slice(0, 80));
    } catch (e) { bad++; console.log("FAIL " + line.slice(0, 80) + ": " + e.message.split("\n")[0]); }
  }
} catch (e) { console.error(e.message); bad++; }
await stop();
process.exit(bad ? 1 : 0);
