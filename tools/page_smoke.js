// Page smoke test: starts build/fleet_sim on an empty site, opens the page in a real browser and drives it with the mouse:
// draws a road, digs (which makes the job and its load spot), places a dump spot, puts two haulers on the job, starts
// it, and checks that the trucks move. Fails on any console error or uncaught exception in the page.
//
//   make build/fleet_sim && node tools/page_smoke.js [--keep] [--shot out.png] [--headed]
//
// Needs Node and Playwright (npm i -g playwright, or a local one). The browser: Playwright's own Chromium if it is
// installed, else Chrome (CHROME=/path/to/chrome to choose). --keep leaves the simulator running at the end.
"use strict";
const { spawn, execSync } = require("child_process");
const net = require("net"), path = require("path"), fs = require("fs");

function playwright() {
  try { return require("playwright"); } catch (e) {}
  const root = execSync("npm root -g").toString().trim();
  return require(path.join(root, "playwright"));
}
const args = process.argv.slice(2), has = (f) => args.includes(f), arg = (f) => { const i = args.indexOf(f); return i >= 0 ? args[i + 1] : null; };
const ROOT = path.join(__dirname, ".."), SIM = path.join(ROOT, "build", "fleet_sim");
// the simulator serves no ground: the page asks for it and gets 404, which the browser logs as an error. Those are expected
const EXPECTED_404 = /\/api\/(features|terrain|trees)|favicon/;
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
let sim = null, browser = null, failed = 0;
const ok = (c, what) => { console.log(`  ${c ? "ok  " : "FAIL"} ${what}`); if (!c) failed++; return c; };

function freePort() { return new Promise((res) => { const s = net.createServer(); s.listen(0, "127.0.0.1", () => { const p = s.address().port; s.close(() => res(p)); }); }); }
async function until(what, fn, ms = 15000) { const t0 = Date.now(); for (;;) { try { const v = await fn(); if (v) return v; } catch (e) {} if (Date.now() - t0 > ms) throw new Error("timed out waiting for " + what); await sleep(150); } }

async function main() {
  if (!fs.existsSync(SIM)) { console.log("no build/fleet_sim: run make build/fleet_sim first"); process.exit(2); }
  const port = await freePort(), base = `http://127.0.0.1:${port}`;
  sim = spawn(SIM, ["--empty", "--port", String(port), "--speed", "3"], { cwd: ROOT, stdio: ["ignore", "pipe", "pipe"] });
  let simOut = ""; sim.stdout.on("data", (d) => (simOut += d)); sim.stderr.on("data", (d) => (simOut += d));
  const api = async (p, body) => (await fetch(base + p, body ? { method: "POST", headers: { "Content-Type": "application/json", "X-Fleet-Board": "1" }, body: JSON.stringify(body) } : { cache: "no-store" })).json();
  const state = () => api("/api/state?full=1");
  await until("the simulator", () => state());
  console.log(`page smoke: build/fleet_sim on ${base}`);

  const pw = playwright(); const headless = !has("--headed");
  try { browser = await pw.chromium.launch({ headless }); }
  catch (e) { browser = await pw.chromium.launch({ headless, executablePath: process.env.CHROME || ["/usr/bin/google-chrome", "/usr/bin/chromium", "/usr/bin/chromium-browser"].find((p) => fs.existsSync(p)) }); }
  const page = await browser.newPage({ viewport: { width: 1360, height: 860 } });
  const errors = [];
  page.on("console", (m) => { if (m.type() !== "error") return; const url = (m.location() || {}).url || ""; if (/Failed to load resource/.test(m.text()) && EXPECTED_404.test(url)) return; errors.push(m.text() + (url ? " (" + url + ")" : "")); });
  page.on("pageerror", (e) => errors.push("uncaught: " + e.message));
  await page.goto(base + "/");
  await until("the page to be connected", () => page.evaluate(() => connected && S.machines.length > 0));
  ok(true, "the page connects and lists " + (await page.evaluate(() => S.machines.length)) + " machines");
  await sleep(500); if (await page.locator("#modal.show").count()) { await page.keyboard.press("Escape"); await sleep(200); }   // the welcome on a new site: away with it, as a player would
  // the view: the yard, the loader and the ground west of them, about 2 px a metre
  await page.evaluate(() => { view.cx = -10; view.cz = -50; view.s = 2.4; view.fitted = true; });
  await sleep(300);
  const at = async (x, z) => { const p = await page.evaluate(([x, z]) => { const r = document.getElementById("map").getBoundingClientRect(), s = toS(x, z); return [r.left + s[0], r.top + s[1]]; }, [x, z]); return { x: p[0], y: p[1] }; };
  const click = async (x, z) => { const p = await at(x, z); await page.mouse.click(p.x, p.y); await sleep(120); };
  const drag = async (a, b) => { const p = await at(a[0], a[1]), q = await at(b[0], b[1]); await page.mouse.move(p.x, p.y); await page.mouse.down(); for (let i = 1; i <= 8; i++) { await page.mouse.move(p.x + (q.x - p.x) * i / 8, p.y + (q.y - p.y) * i / 8); await sleep(20); } await page.mouse.up(); await sleep(300); };
  // a tool's button: in Plan every tool has its own; in Run the place tools sit under Places (its menu opens first)
  const ws = async (w) => { await page.click(`#ws [data-ws="${w}"]`); await sleep(200); };
  const tool = async (t) => { const vis = () => page.locator(`[data-tool="${t}"]:visible`).first(); if (!(await vis().count())) { await page.click("#placesBtn"); await sleep(120); } await vis().click(); await sleep(150); };

  // 1. a road, in Plan: click along it, Enter to finish
  await ws("plan");
  await tool("road");
  for (const [x, z] of [[60, -45], [20, -50], [-20, -65], [-60, -85]]) await click(x, z);
  await page.keyboard.press("Enter");
  const road = await until("the road", async () => (await state()).roads.find((r) => r.src === "board"));
  ok(road && road.pts.length >= 4, `a road drawn with the mouse: ${road.name}, ${road.pts.length} points`);

  // 2. dig here: press where the bucket meets the pile and drag towards it. It makes the job and its load spot
  await tool("dig");
  if (await page.locator("#menu").isVisible()) await page.locator("#menu .mi").first().click();
  await drag([0, 0], [0, 8]);
  let s = await until("the job", async () => { const s = await state(); return s.jobs.length && s.jobs[0].dig ? s : null; });
  const job = s.jobs[0];
  ok(job.loader === "large_loader_2" && s.places.some((p) => p.kind === "load"), `dig here: ${job.name} for ${job.loader}, with a load spot`);

  // 3. a dump spot, dragged the way the trucks drive in: with the job open in Run it becomes the job's dump
  await ws("run");
  await page.click(`#pane [data-tjob="${job.id}"]`); await sleep(200);
  await tool("dump");
  await drag([-70, -100], [-76, -110]);
  s = await until("the dump spot", async () => { const s = await state(); return s.places.some((p) => p.kind === "dump") ? s : null; });
  let j = s.jobs.find((x) => x.id === job.id);
  if (!j.dump) { const d = s.places.find((p) => p.kind === "dump"); await api("/api/cmd", { op: "job.set", id: job.id, dump: d.id }); ok(false, "the dump spot did not become the job's dump by itself (set through the API to go on)"); }
  else ok(true, "a dump spot placed with the mouse is the job's dump");

  // 4. trucks on the job, and Start
  await tool("select");
  await page.click(`#pane [data-tjob="${job.id}"]`); await sleep(200);
  for (const t of ["hauler_2", "hauler_3"]) { const b = page.locator(`[data-jtruck="${t}"]`).first(); await b.click(); await sleep(250); }
  j = await until("the trucks on the job", async () => { const j = (await state()).jobs.find((x) => x.id === job.id); return j.trucks.length >= 2 ? j : null; });
  ok(j.trucks.length === 2, "two haulers put on the job: " + j.trucks.join(", "));
  await until("the Start button", async () => (await page.locator('[data-jact="job.start"]').count()) > 0);
  await page.locator('[data-jact="job.start"]').first().click();
  j = await until("the job to run", async () => { const j = (await state()).jobs.find((x) => x.id === job.id); return j.active ? j : null; });
  ok(j.active, "Start pressed: the job runs");

  // 5. the trucks move, as the page itself sees them
  const pos = () => page.evaluate(() => Object.fromEntries(S.machines.filter((m) => m.name === "hauler_2" || m.name === "hauler_3").map((m) => [m.name, [m.x, m.z]])));
  const p0 = await pos(); let moved = {};
  await until("the trucks to move", async () => { const p = await pos(); for (const n in p0) if (p[n] && Math.hypot(p[n][0] - p0[n][0], p[n][1] - p0[n][1]) > 5) moved[n] = true; return Object.keys(moved).length === 2; }, 40000).catch(() => {});
  ok(Object.keys(moved).length === 2, "both trucks move on the page: " + (Object.keys(moved).join(", ") || "none"));
  const runs = (await state()).machines.filter((m) => m.name === "hauler_2" || m.name === "hauler_3").map((m) => `${m.name}: ${(m.run && m.run.st) || ""} ${(m.run && m.run.why) || ""}`.trim());
  if (runs.length) console.log("    " + runs.join("; "));

  // 6. STOP ALL from the page
  await page.click("#stopall"); await sleep(600);
  s = await state(); ok(s.jobs.every((x) => !x.active), "STOP ALL stops the job");

  // 7. the dark theme, and the Settings workspace
  await page.click("#themeBtn"); if (await page.evaluate(() => document.documentElement.dataset.theme !== "dark")) await page.click("#themeBtn");
  await page.keyboard.press("3"); await sleep(400);
  ok(await page.evaluate(() => document.documentElement.dataset.theme === "dark" && !!document.querySelector("#setBody .set-d")), "the dark theme, and Settings opens as a workspace");
  if (arg("--dark")) await page.screenshot({ path: arg("--dark") });
  await page.evaluate(() => { setWs("run"); setTheme("auto"); }); await sleep(200);

  if (arg("--shot")) await page.screenshot({ path: arg("--shot") });
  ok(errors.length === 0, "no console errors" + (errors.length ? ":\n      " + errors.join("\n      ") : ""));
  if (failed && !arg("--shot")) { const f = path.join(require("os").tmpdir(), "page_smoke_fail.png"); await page.screenshot({ path: f }).catch(() => {}); console.log("  screenshot: " + f); }
  if (failed) console.log("  simulator said:\n" + simOut.split("\n").slice(-15).join("\n"));
}

main().catch((e) => { console.log("  FAIL " + (e && e.stack || e)); failed++; }).finally(async () => {
  if (browser) await browser.close().catch(() => {});
  if (sim && !has("--keep")) sim.kill("SIGTERM");
  console.log(failed ? `page smoke: ${failed} failed` : "page smoke: all ok");
  process.exit(failed ? 1 : 0);
});
