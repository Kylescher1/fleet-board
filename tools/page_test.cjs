// Run against a local fleet_sim with playwright-core and Chrome.
const { chromium } = require("playwright-core");
const assert = require("node:assert/strict");

async function main() {
  const browser = await chromium.launch({
    executablePath: process.env.CHROME || "/usr/bin/google-chrome",
    args: ["--enable-unsafe-swiftshader", "--use-angle=swiftshader"],
  });
  try {
    const page = await browser.newPage();
    const errors = [];
    page.on("pageerror", e => { console.error(e); errors.push(e.message); });
    await page.goto("http://127.0.0.1:18919/");
    // A syntax check misses startup errors, e.g. resize using uninitialized animation state.
    await page.waitForFunction(() => connected && S.machines.length && lastDrawAt > 0);
    const results = await page.evaluate(() => {
      if (!gl) throw Error("WebGL 2 unavailable");
      // Count uploads of color textures on two adjacent tiles, then on single-tile edits.
      let repaints = 0;
      const original = uploadColors;
      uploadColors = (...args) => { repaints++; original(...args); };
      ground.mats = [{ name: "rock" }, { name: "sand" }];
      const cells = 64 * 64, tile = 8 + cells * 4;
      const buf = new ArrayBuffer(48 + 2 * tile);
      const header = new Uint32Array(buf, 0, 12);
      header.set([0x31544246, 7, 1, 128, 64, 64, 2, 0]);
      new Float32Array(buf, 0, 12).set([.5, -32, -16, -300], 8);
      new Uint32Array(buf, 48 + tile, 2)[0] = 1;
      const update = () => { header[2]++; takeTerrain(buf); draw(); return repaints; };
      const first = update();
      header[6] = 1;
      new Uint16Array(buf, 56, cells)[0] = 32000;
      const height = update();
      new Uint8Array(buf, 56 + 2 * cells, cells)[1] = 1;
      const material = update();
      new Uint8Array(buf, 56 + 3 * cells, cells)[2] = 20;
      return [first, height, material, update(), ground.H[0], ground.M[1], ground.D[2], gl.getError()];
    });
    assert.deepEqual(results, [1, 1, 2, 3, 20, 1, 20, 0]);
    // A road's lanes: the card's buttons set them, the message's Undo takes it back, and an exact line stays one lane.
    const lanes = () => page.evaluate(() => { const r = allRoads().find(r => r.label === "Narrow cut"); return [lanesOf(r), roadOne(r), document.querySelector('[data-lanes][aria-checked="true"]')?.dataset.lanes]; });
    await page.evaluate(() => select({ type: "road", id: allRoads().find(r => r.label === "Narrow cut").id }));
    await page.waitForSelector('[data-lanes="two"]');
    assert.deepEqual(await lanes(), ["one", true, "one"]);
    await page.evaluate(() => document.querySelector('[data-lanes="two"]').click());   // (not page.click: the first-visit dialog is open over the page)
    await page.waitForFunction(() => document.querySelector('[data-lanes="two"]')?.getAttribute("aria-checked") === "true" && document.querySelector(".toast.undo3"));
    assert.deepEqual(await lanes(), ["two", false, "two"]);
    await page.evaluate(() => document.querySelector(".toast.undo3 button").click());
    await page.waitForFunction(() => document.querySelector('[data-lanes="one"]')?.getAttribute("aria-checked") === "true");
    assert.deepEqual(await page.evaluate(() => [roadOne({ exact: true, oneLane: false }), lanesOf({ id: -1, src: "game", lanes: "auto", oneLane: false }), roadOne({ id: -1, src: "game", lanes: "one", oneLane: false })]), [true, "auto", true]);
    await page.evaluate(() => select(null));
    await page.evaluate(() => {
      window.loss = gl.getExtension("WEBGL_lose_context");
      loss.loseContext();
    });
    await page.waitForFunction(() => !G && !ground.ok);
    await page.evaluate(() => loss.restoreContext());
    await page.waitForFunction(() => !gl.isContextLost() && !ground.gen);
    assert.deepEqual(errors, []);
  } finally {
    await browser.close();
  }
}
main().catch(e => { console.error(e); process.exitCode = 1; });
