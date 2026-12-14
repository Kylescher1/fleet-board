// made by tools/embed.py from web/index.html: do not edit
#include <string>
namespace fb {
static const char* const kParts[] = {
    R"FBPAGE(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Fleet Board · Dirt Town</title>
<style>
:root {
  --paper: #f3efe6; --paper2: #ebe5d8; --ink: #26231d; --ink2: #5d564a; --ink3: #8f8676; --rule: #d9d1c1;
  --panel: #fbf9f4; --accent: #2f6fb3; --accent2: #e8eef6; --ok: #2e8b57; --warn: #c98a12; --bad: #c0392b;
  --dig: #8a5a2b; --load: #2f6fb3; --dump: #d0702a; --park: #6b6f76;
  --loader: #f2b705; --hauler: #e8702a; --truck: #2a9d8f; --dozer: #d9a400; --excavator: #b5651d; --other: #9aa0a6; --person: #2b2b2b;
  --shadow: 0 1px 2px rgba(40,30,10,.08), 0 4px 14px rgba(40,30,10,.08);
  font-family: system-ui, -apple-system, "Segoe UI", Roboto, sans-serif; font-size: 14px; color: var(--ink);
}
* { box-sizing: border-box; }
html, body { margin: 0; height: 100%; overflow: hidden; background: var(--paper); }
button { font: inherit; color: inherit; }
#app { display: grid; grid-template-columns: 340px 1fr; grid-template-rows: 52px 1fr; height: 100%; }
/* top bar */
#top { grid-column: 1 / 3; display: flex; align-items: center; gap: 10px; padding: 0 12px; background: var(--ink); color: #f3efe6; }
#brand { display: flex; align-items: baseline; gap: 8px; min-width: 316px; }
#brand b { font-size: 17px; letter-spacing: .3px; }
#brand span { color: #b9b09f; font-size: 12px; }
.conn { width: 9px; height: 9px; border-radius: 50%; background: #777; display: inline-block; margin-right: 6px; vertical-align: 1px; }
.conn.on { background: #46c37b; box-shadow: 0 0 0 3px rgba(70,195,123,.25); } .conn.off { background: var(--bad); }
#tools { display: flex; gap: 3px; background: #3a362e; border-radius: 9px; padding: 3px; }
.tool { border: 0; background: transparent; color: #e9e3d6; padding: 6px 10px; border-radius: 7px; cursor: pointer; display: flex; gap: 6px; align-items: center; white-space: nowrap; }
.tool:hover { background: #4b463c; } .tool.on { background: #f3efe6; color: var(--ink); }
.tool kbd { font-size: 10px; opacity: .55; border: 1px solid currentColor; border-radius: 3px; padding: 0 3px; }
.sw { width: 10px; height: 10px; border-radius: 2px; display: inline-block; }
#topright { margin-left: auto; display: flex; gap: 8px; align-items: center; }
.tbtn { border: 1px solid #5a5447; background: #3a362e; color: #f3efe6; padding: 6px 10px; border-radius: 8px; cursor: pointer; }
.tbtn:hover { background: #4b463c; } .tbtn.on { background: #f3efe6; color: var(--ink); }
#stopall { background: var(--bad); border: 0; color: #fff; font-weight: 700; padding: 8px 16px; border-radius: 8px; cursor: pointer; letter-spacing: .5px; box-shadow: 0 0 0 2px rgba(255,255,255,.15) inset; }
#stopall:hover { background: #a93226; }
#status { font-size: 12px; color: #d6cfbf; white-space: nowrap; }
/* side panel */
#side { background: var(--panel); border-right: 1px solid var(--rule); display: flex; flex-direction: column; min-height: 0; }
#tabs { display: flex; border-bottom: 1px solid var(--rule); }
.tab { flex: 1; border: 0; background: transparent; padding: 11px 4px 9px; cursor: pointer; color: var(--ink2); border-bottom: 2px solid transparent; font-weight: 600; font-size: 13px; }
.tab.on { color: var(--ink); border-bottom-color: var(--ink); }
.tab .n { font-weight: 500; color: var(--ink3); font-size: 11px; margin-left: 3px; }
#pane { overflow: auto; flex: 1; padding: 10px 12px 18px; }
h3 { font-size: 11px; text-transform: uppercase; letter-spacing: .9px; color: var(--ink3); margin: 16px 2px 6px; font-weight: 700; }
h3:first-child { margin-top: 4px; }
.row { display: flex; align-items: center; gap: 9px; padding: 7px 8px; border-radius: 8px; cursor: pointer; }
.row:hover { background: var(--paper2); } .row.sel { background: var(--accent2); box-shadow: inset 3px 0 0 var(--accent); }
.row .nm { font-weight: 600; } .row .sub { font-size: 12px; color: var(--ink2); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
.row .grow { flex: 1; min-width: 0; } .row .right { font-size: 12px; color: var(--ink3); text-align: right; white-space: nowrap; }
.dot { width: 12px; height: 12px; border-radius: 3px; flex: none; border: 1px solid rgba(0,0,0,.25); }
.chip { display: inline-flex; align-items: center; gap: 5px; border-radius: 20px; padding: 2px 9px 2px 7px; font-size: 12px; background: var(--paper2); border: 1px solid var(--rule); white-space: nowrap; }
.chip.go { background: #e3f3ea; border-color: #bfe3cd; } .chip.wait { background: #fbf0d7; border-color: #f0d9a4; } .chip.bad { background: #f8e0dc; border-color: #ecb8b0; }
.chip .x { cursor: pointer; opacity: .5; margin-left: 2px; } .chip .x:hover { opacity: 1; }
.card { background: #fff; border: 1px solid var(--rule); border-radius: 11px; padding: 11px 12px; margin: 8px 0; box-shadow: var(--shadow); }
.card.active { border-color: #9fd0b2; box-shadow: 0 0 0 2px #dff1e6, var(--shadow); }
.card h4 { margin: 0 0 6px; font-size: 15px; display: flex; align-items: center; gap: 8px; }
.card h4 input { font: inherit; font-weight: 700; border: 1px solid transparent; background: transparent; padding: 1px 4px; border-radius: 5px; width: 100%; color: var(--ink); }
.card h4 input:hover { border-color: var(--rule); } .card h4 input:focus { border-color: var(--accent); outline: none; background: #fff; }
.kv { display: grid; grid-template-columns: 82px 1fr; gap: 5px 8px; align-items: center; font-size: 13px; margin: 6px 0; }
.kv > span:nth-child(odd) { color: var(--ink3); font-size: 12px; }
.btn { border: 1px solid var(--rule); background: #fff; padding: 6px 11px; border-radius: 8px; cursor: pointer; font-size: 13px; }
.btn:hover { background: var(--paper2); } a.btn, label.btn { text-decoration: none; color: inherit; display: inline-block; } .btn:disabled { opacity: .45; cursor: default; }
.btn.pri { background: var(--ink); color: #fff; border-color: var(--ink); } .btn.pri:hover { background: #3a362e; }
.btn.go { background: var(--ok); color: #fff; border-color: var(--ok); } .btn.go:hover { background: #24734a; }
.btn.danger { color: var(--bad); } .btn.sm { padding: 3px 8px; font-size: 12px; } .btn.pick { padding: 3px 7px; }
.btns { display: flex; gap: 6px; flex-wrap: wrap; margin-top: 8px; }
select, input[type=number], input[type=text] { font: inherit; font-size: 13px; padding: 4px 6px; border: 1px solid var(--rule); border-radius: 6px; background: #fff; color: var(--ink); min-width: 0; }
select { max-width: 100%; }
.field { display: flex; gap: 4px; align-items: center; }
.field select { flex: 1; }
.muted { color: var(--ink3); font-size: 12px; } .small { font-size: 12px; }
.loaderline { font-size: 12px; color: var(--ink2); background: var(--paper); border-radius: 7px; padding: 6px 8px; margin-top: 6px; }
.empty { color: var(--ink3); text-align: center; padding: 28px 10px; line-height: 1.5; }
.stat { display: flex; gap: 14px; margin-top: 6px; } .stat div { font-size: 12px; color: var(--ink3); } .stat b { display: block; font-size: 18px; color: var(--ink); }
/* map */
#mapwrap { position: relative; min-width: 0; min-height: 0; }
canvas#ground { position: absolute; inset: 0; width: 100%; height: 100%; display: none; }
#layers { position: absolute; top: 12px; right: 12px; width: 206px; background: rgba(251,249,244,.95); border: 1px solid var(--rule); border-radius: 11px; box-shadow: var(--shadow); font-size: 12.5px; overflow: hidden; }
#layerHead { width: 100%; border: 0; background: none; text-align: left; font-weight: 700; padding: 8px 11px; cursor: pointer; display: flex; justify-content: space-between; } #layerHead::after { content: "\25B4"; color: var(--ink3); } .shut #layerHead::after { content: "\25BE"; }
#layers.shut { width: 96px; } #layers.shut #layerList { display: none; }
#layerList { padding: 0 11px 10px; } #layerList label { display: flex; align-items: center; gap: 7px; padding: 3px 0; cursor: pointer; } #layerList input { margin: 0; accent-color: var(--ink); }
#layerList em { margin-left: auto; font-style: normal; color: var(--ink3); font-size: 11px; font-variant-numeric: tabular-nums; }
.k { width: 16px; height: 11px; border-radius: 3px; flex: none; border: 1px solid rgba(0,0,0,.18); } .k-relief { background: linear-gradient(135deg,#efe3c0,#8d7a63); } .k-contours { background: repeating-linear-gradient(0deg,#f3ead4 0 2px,#8a5c32 2px 3px); } .k-trees { background: #4d7547; } .k-water { background: #5c9dbf; }
.k-ore { background: linear-gradient(90deg,#b8401c 50%,#1f5fc4 50%); } .k-built { background: #fad062; border-color: #4a2c10; } .k-sell { background: #1d7a46; } .k-machines { background: #9aa0a6; } .k-grid { background: #fff; }
.ores { border-top: 1px solid var(--rule); margin-top: 6px; padding-top: 6px; } .ores span { display: flex; align-items: center; gap: 7px; padding: 2px 0; } .ores i { width: 10px; height: 10px; border-radius: 50%; border: 1px solid rgba(0,0,0,.35); }
.ramp { height: 8px; border-radius: 4px; margin-top: 8px; background: linear-gradient(90deg,#99b98b,#b8cc99,#dadcaa,#ead7a4,#debc8a,#c8a27c,#e8e0d6); } .rampt { display: flex; justify-content: space-between; color: var(--ink3); font-size: 11px; margin-top: 2px; }
#north { position: absolute; left: 14px; top: 14px; width: 38px; height: 38px; border-radius: 50%; background: rgba(251,249,244,.95); border: 1px solid var(--rule); box-shadow: var(--shadow); pointer-events: none; } #banner.show ~ #north, #banner.show ~ #layers { top: 70px; }
canvas#map { position: absolute; inset: 0; width: 100%; height: 100%; display: block; cursor: grab; }
canvas#map.crosshair { cursor: crosshair; } canvas#map.grabbing { cursor: grabbing; } canvas#map.pointer { cursor: pointer; } canvas#map.move { cursor: move; }
#hint { position: absolute; top: 12px; left: 50%; transform: translateX(-50%); background: rgba(38,35,29,.92); color: #f3efe6; padding: 8px 14px; border-radius: 9px; font-size: 13px; pointer-events: none; box-shadow: var(--shadow); max-width: 80%; text-align: center; }
#hint:empty { display: none; }
#hint b { color: #ffd479; }
#log { position: absolute; left: 12px; bottom: 12px; width: min(560px, calc(100% - 200px)); background: rgba(251,249,244,.95); border: 1px solid var(--rule); border-radius: 10px; box-shadow: var(--shadow); font-size: 12px; }
#log header { display: flex; align-items: center; padding: 5px 10px; cursor: pointer; color: var(--ink2); font-weight: 600; gap: 8px; }
#log header .last { font-weight: 400; color: var(--ink3); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; flex: 1; }
#log .lines { max-height: 170px; overflow: auto; padding: 0 10px 8px; display: none; }
#log.open .lines { display: block; } #log.open header .last { display: none; }
#log .ln { padding: 1px 0; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; } #log .ln .t { color: var(--ink3); margin-right: 6px; font-variant-numeric: tabular-nums; }
#log .l1 { color: #8a5d00; } #log .l2 { color: var(--bad); font-weight: 600; }
#mapctl { position: absolute; right: 12px; bottom: 12px; display: flex; flex-direction: column; gap: 6px; align-items: flex-end; }
#mapctl .grp { display: flex; flex-direction: column; background: #fff; border: 1px solid var(--rule); border-radius: 9px; box-shadow: var(--shadow); overflow: hidden; }
#mapctl .grp button { border: 0; background: #fff; width: 34px; height: 32px; cursor: pointer; font-size: 16px; } #mapctl .grp button + button { border-top: 1px solid var(--rule); }
#mapctl .grp button:hover { background: var(--paper2); } #mapctl .grp button.on { background: var(--accent2); color: var(--accent); }
#scale { font-size: 11px; color: var(--ink2); background: rgba(255,255,255,.85); padding: 2px 6px; border-radius: 5px; }
#coords:empty { display: none; }
#coords { font-size: 11px; color: var(--ink2); background: rgba(255,255,255,.85); padding: 2px 6px; border-radius: 5px; font-variant-numeric: tabular-nums; }
#banner { position: absolute; top: 12px; left: 12px; right: 12px; background: #fff6e0; border: 1px solid #f0d9a4; color: #6b4b00; padding: 10px 14px; border-radius: 10px; display: none; box-shadow: var(--shadow); }
#banner.show { display: block; }
#tip { position: absolute; pointer-events: none; background: rgba(38,35,29,.94); color: #f3efe6; font-size: 12px; padding: 6px 9px; border-radius: 7px; display: none; white-space: nowrap; z-index: 5; line-height: 1.45; }
#tip b { color: #fff; }
#toasts { position: fixed; top: 62px; left: 50%; transform: translateX(-50%); display: flex; flex-direction: column; gap: 6px; z-index: 30; align-items: center; }
.toast { background: var(--ink); color: #fff; padding: 8px 14px; border-radius: 9px; box-shadow: var(--shadow); font-size: 13px; animation: tin .18s ease-out; }
.toast.err { background: var(--bad); }
@keyframes tin { from { opacity: 0; transform: translateY(-6px); } }
#menu { position: fixed; background: #fff; border: 1px solid var(--rule); border-radius: 10px; box-shadow: 0 8px 28px rgba(0,0,0,.18); padding: 5px; z-index: 40; display: none; min-width: 210px; }
#menu .mi { padding: 7px 10px; border-radius: 6px; cursor: pointer; display: flex; align-items: center; gap: 8px; }
#menu .mi:hover { background: var(--paper2); } #menu .sep { height: 1px; background: var(--rule); margin: 4px 2px; } #menu .mh { font-size: 11px; color: var(--ink3); padding: 4px 10px 2px; text-transform: uppercase; letter-spacing: .7px; }
#modal { position: fixed; inset: 0; background: rgba(30,25,15,.35); display: none; z-index: 50; align-items: center; justify-content: center; }
#modal.show { display: flex; }
#modal .box { background: var(--panel); border-radius: 14px; width: min(620px, 92vw); max-height: 86vh; overflow: auto; padding: 20px 24px; box-shadow: 0 20px 60px rgba(0,0,0,.3); }
#modal h2 { margin: 0 0 10px; } #modal ol { padding-left: 20px; line-height: 1.6; } #modal li { margin: 4px 0; }
.lab { display: grid; grid-template-columns: 34px 1fr 48px; gap: 3px 6px; align-items: center; font-size: 11px; font-variant-numeric: tabular-nums; margin-top: 6px; }
.lab .bar { height: 8px; background: var(--paper2); border-radius: 4px; position: relative; overflow: hidden; }
.lab .bar i { position: absolute; top: 0; bottom: 0; background: var(--accent); }
.lab .hot { color: var(--bad); font-weight: 700; }
@media (max-width: 860px) {
  #app { grid-template-columns: 1fr; grid-template-rows: 52px 1fr 42%; }
  #side { grid-row: 3; border-right: 0; border-top: 1px solid var(--rule); }
  #mapwrap { grid-row: 2; } #brand, .tool kbd, .tool .lbl, #status, #coords { display: none; }
  #top { gap: 6px; padding: 0 6px; } .tool { padding: 6px 8px; } #stopall { padding: 8px 10px; } #log { width: calc(100% - 70px); bottom: 40px; }
}
</style>
</head>
<body>
<div id="app">
  <header id="top">
    <div id="brand"><b>Fleet Board</b><span id="sitetime">Dirt Town</span></div>
    <div id="tools">
      <button class="tool on" data-tool="select" title="Select and move (V)">&#x2196; <spa)FBPAGE",
    R"FBPAGE(n class="lbl">Select</span> <kbd>V</kbd></button>
      <button class="tool" data-tool="dig" title="A loader digs here: drag towards the pile (D)"><span class="sw" style="background:var(--dig)"></span><span class="lbl">Dig here</span> <kbd>D</kbd></button>
      <button class="tool" data-tool="load" title="Where trucks stand to be loaded: drag the way they drive in (L)"><span class="sw" style="background:var(--load)"></span><span class="lbl">Load spot</span> <kbd>L</kbd></button>
      <button class="tool" data-tool="dump" title="Where trucks tip: drag the way they drive in (U)"><span class="sw" style="background:var(--dump)"></span><span class="lbl">Dump spot</span> <kbd>U</kbd></button>
      <button class="tool" data-tool="park" title="A place to park machines (P)"><span class="sw" style="background:var(--park)"></span><span class="lbl">Park</span> <kbd>P</kbd></button>
      <button class="tool" data-tool="road" title="Draw a road: click points, double-click to finish (R)">&#x301C; <span class="lbl">Road</span> <kbd>R</kbd></button>
    </div>
    <div id="topright">
      <span id="status"><span class="conn" id="conn"></span><span id="connText">connecting…</span></span>
      <button class="tbtn" id="helpBtn" title="How it works (?)">?</button>
      <button id="stopall" title="Stop every job and brake every machine the board drives (Shift+Esc)">STOP ALL</button>
    </div>
  </header>
  <aside id="side">
    <nav id="tabs">
      <button class="tab on" data-tab="fleet">Fleet<span class="n" id="nFleet"></span></button>
      <button class="tab" data-tab="jobs">Jobs<span class="n" id="nJobs"></span></button>
      <button class="tab" data-tab="places">Places<span class="n" id="nPlaces"></span></button>
      <button class="tab" data-tab="settings">Settings</button>
    </nav>
    <div id="pane"></div>
  </aside>
  <main id="mapwrap">
    <canvas id="ground"></canvas><canvas id="map"></canvas>
    <div id="banner"></div>
    <svg id="north" viewBox="0 0 38 38" aria-label="north is up"><path d="M19 5l6 15h-12z" fill="#c0392b"/><path d="M19 33l-5-11h10z" fill="#b9b09f"/><text x="19" y="18.5" text-anchor="middle" font-size="7.5" font-weight="800" fill="#fff" font-family="system-ui">N</text></svg>
    <div id="layers"><button id="layerHead">Map</button><div id="layerList"></div></div>
    <div id="hint"></div>
    <div id="tip"></div>
    <div id="log"><header><span>Log</span><span class="last" id="logLast"></span><span id="logArrow">&#x25B4;</span></header><div class="lines" id="logLines"></div></div>
    <div id="mapctl">
      <div class="grp">
        <button id="zin" title="Zoom in (+)">+</button><button id="zout" title="Zoom out (-)">&minus;</button><button id="zfit" title="Show everything (0)">&#x2922;</button>
      </div>
      <div class="grp">
        <button id="bFollow" title="Follow the selected machine (F)">&#x2316;</button><button id="bTrails" title="Show where machines have driven (T)">&#x2234;</button>
      </div>
      <span id="coords"></span>
      <span id="scale"></span>
    </div>
  </main>
</div>
<div id="toasts"></div>
<div id="menu"></div>
<div id="modal"><div class="box" id="modalBox"></div></div>

<script>
"use strict";
// ======================================================================================================== state
const S = { machines: [], places: [], roads: [], jobs: [], sections: [], settings: {}, log: [], t: 0, seated: "", host: true };
const prev = new Map();          // machine name -> {x,z,h,at} for smooth movement between polls
let trails = {};
let connected = false, lastOk = 0, fullAt = 0, needFull = true, everConnected = false;
const ui = {
  tab: "fleet", tool: "select", sel: null,   // sel: {type:'machine'|'place'|'road', id}
  oneLane: true, roadPts: [], pick: null,     // pick: {job, field} — the next place made or clicked goes into that job
  digLoader: null, follow: false, trails: localStorage.fbTrails !== "0", flip: localStorage.fbFlip === "1",
  labels: localStorage.fbLabels !== "0", lab: null, hover: null, logOpen: false,
};
const view = { cx: 0, cz: 0, s: 2.2, fitted: false };
const KIND_COLOR = { loader: "#f2b705", hauler: "#e8702a", truck: "#2a9d8f", dozer: "#d9a400", excavator: "#b5651d", other: "#9aa0a6", person: "#2b2b2b" };
const PLACE_COLOR = { dig: "#8a5a2b", load: "#2f6fb3", dump: "#d0702a", park: "#6b6f76" };
const GEO = { loader: { lf: 1.76, lr: 1.76, w: 2.6, nose: 3.6, tail: 3.0 }, hauler: { lf: 1.9, lr: 3.0, w: 2.9, nose: 1.6, tail: 4.6 },
              truck: { lf: 4.2, lr: 0, w: 2.5, nose: 1.5, tail: 3.8 }, dozer: { lf: 0, lr: 0, w: 3.6, nose: 3.2, tail: 3.2 },
              excavator: { lf: 0, lr: 0, w: 3.4, nose: 3.0, tail: 3.0 }, other: { lf: 0, lr: 0, w: 2.4, nose: 2.0, tail: 2.0 } };
const $ = (id) => document.getElementById(id);
const esc = (s) => String(s ?? "").replace(/[&<>"']/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c]));
const DEG = Math.PI / 180;
const fmtT = (t) => { t = Math.max(0, Math.floor(t)); const h = Math.floor(t / 3600), m = Math.floor(t / 60) % 60, s = t % 60; return (h ? h + ":" + String(m).padStart(2, "0") : m) + ":" + String(s).padStart(2, "0"); };
const kmh = (v) => Math.abs(v * 3.6).toFixed(0);
const placeById = (id) => S.places.find((p) => p.id === id);
const jobById = (id) => S.jobs.find((j) => j.id === id);
const machine = (n) => S.machines.find((m) => m.name === n);
const jobOfTruck = (n) => S.jobs.find((j) => j.trucks.includes(n));
const jobOfLoader = (n) => S.jobs.find((j) => j.loader === n);
const isTruck = (m) => m && (m.kind === "hauler" || m.kind === "truck");

// ======================================================================================================== API
async function api(op, data = {}) {
  try {
    const r = await fetch("/api/cmd", { method: "POST", headers: { "Content-Type": "application/json", "X-Fleet-Board": "1" }, body: JSON.stringify({ op, ...data }) });
    const j = await r.json();
    if (!j.ok) toast(j.error || "That did not work", true);
    needFull = true; poll();
    return j;
  } catch (e) { toast("Not connected to the game", true); return { ok: false }; }
}
let polling = false;
async function poll() {
  if (polling) return; polling = true;
  try {
    const full = needFull || performance.now() - fullAt > 2500;
    const r = await fetch("/api/state" + (full ? "?full=1" : ""), { cache: "no-store" });
    const j = await r.json();
    const now = performance.now();
    for (const m of S.machines) prev.set(m.name, { x: m.x, z: m.z, h: m.h, g: m.g, at: now });
    Object.assign(S, j);
    if (full) { fullAt = now; needFull = false; }
    if (!connected) { connected = true; everConnected = true; setConn(); }
    lastOk = now;
    if (!view.fitted && (S.machines.length || S.places.length)) { fit(); view.fitted = true; }
    renderSide(); renderLog(); setConn();
  } catch (e) {
    if (connected || !everConnected) { connected = false; setConn(); }
  } finally { polling = false; }
}
async function pollTrails() { if (!connected || !ui.trails) return; try { trails = await (await fetch("/api/trails", { cache: "no-store" })).json(); } catch (e) {} }
setInterval(poll, 250); setInterval(pollTrails, 4000); poll();

function setConn() {
  $("conn").className = "conn " + (connected ? "on" : "off");
  $("connText").textContent = connected ? (S.host ? "live" : "watching (guest)") + " · site " + fmtT(S.t) : "not connected";
  const b = $("banner");
  if (!connected) { b.innerHTML = everConnected ? "<b>Lost the game.</b> The board will reconnect by itself once the game runs again." : "<b>Waiting for the game…</b> Start Dirt Town with the Fleet Board mod and load a site. This page reconnects by itself."; b.classList.add("show"); }
  else if (!S.host) { b.innerHTML = "<b>You are a guest in a multiplayer game.</b> Only the host's game drives machines: this board just watches."; b.classList.add("show"); }
  else b.classList.remove("show");
  $("sitetime").textContent = S.seated ? "you are in " + S.seated : "Dirt Town";
}
function toast(text, err) {
  const d = document.createElement("div"); d.className = "toast" + (err ? " err" : ""); d.textContent = text;
  $("toasts").appendChild(d); setTimeout(() => d.remove(), err ? 4200 : 2400);
}

// ======================================================================================================== map maths
const cv = $("map"), cx = cv.getContext("2d");
let W = 0, H = 0, DPR = 1;
function resize() { const r = cv.getBoundingClientRect(); DPR = window.devicePixelRatio || 1; W = r.width; H = r.height; cv.width = W * DPR; cv.height = H * DPR; if (fitAt && view.cx === fitAt[0] && view.cz === fitAt[1] && view.s === fitAt[2]) fit(); }
let fitAt = null;   // the view fit() chose: kept fitted while the window changes, until it is moved
new ResizeObserver(resize).observe(cv); resize();
// north is up: the game's -z (its own mission texts put the azurite, at z -517, in the northwest), and east is +x
const MX = () => (ui.flip ? -1 : 1);
function toS(x, z) { return [W / 2 + MX() * (x - view.cx) * view.s, H / 2 + (z - view.cz) * view.s]; }
function toW(px, py) { return [view.cx + MX() * (px - W / 2) / view.s, view.cz + (py - H / 2) / view.s]; }
function dirS(hDeg) { const h = hDeg * DEG; return [MX() * Math.sin(h), Math.cos(h)]; }   // a heading as a screen direction
function headingFrom(dx, dz) { return Math.atan2(dx, dz) / DEG; }                       // world delta -> heading (deg)
function fit() {
  const pts = [];
  if (ground.ok) { const b = siteBox(); pts.push([b[0], b[1]], [b[2], b[3]]); }
  else for (const m of S.machines) pts.push([m.x, m.z]);
  for (const p of S.places) pts.push([p.x, p.z]);
  for (const r of S.roads) for (const q of r.pts) pts.push(q);
  if (!pts.length) return;
  let x0 = Infinity, x1 = -Infinity, z0 = Infinity, z1 = -Infinity;
  for (const [x, z] of pts) { x0 = Math.min(x0, x); x1 = Math.max(x1, x); z0 = Math.min(z0, z); z1 = Math.max(z1, z); }
  // leave room for the labels, the zoom buttons on the right and the log at the bottom
  const [padL, padR, padT, padB] = ground.ok ? [24, 24, 24, 24] : [50, 90, 50, 80];
  view.s = Math.max(0.15, Math.min(12, Math.min((W - padL - padR) / Math.max(40, x1 - x0), (H - padT - padB) / Math.max(40, z1 - z0))));
  view.cx = (x0 + x1) / 2; view.cz = (z0 + z1) / 2;
  const [sx, sy] = toS(view.cx, view.cz), [tx, ty] = [padL + (W - padL - padR) / 2, padT + (H - padT - padB) / 2];
  view.cx -= MX() * (tx - sx) / view.s; view.cz -= (ty - sy) / view.s; fitAt = [view.cx, view.cz, view.s];
}
function zoomAt(px, py, k) {
  const [wx, wz] = toW(px, py);
  view.s = Math.max(0.08, Math.min(40, view.s * k));
  const [nx, nz] = toW(px, py); view.cx += wx - nx; view.cz += wz - nz;
}
function lerpAngle(a, b, t) { let d = ((b - a + 540) % 360) - 180; return a + d * t; }
// a machine where it is now, moved smoothly between polls
function drawnPose(m) {
  const p = prev.get(m.name); if (!p || m.h == null || p.h == null) return { x: m.x, z: m.z, h: m.h, g: m.g };
  const t = Math.min(1, (performance.now() - p.at) / 250);
  if (Math.hypot(m.x - p.x, m.z - p.z) > 15) return { x: m.x, z: m.z, h: m.h, g: m.g };
  return { x: p.x + (m.x - p.x) * t, z: p.z + (m.z - p.z) * t, h: lerpAngle(p.h, m.h, t), g: p.g + (m.g - p.g) * t };
}

// ======================================================================================================== the ground
// Heights, top material and water come from the game in tiles (survey.cpp). The relief, contours, water and trees are
// drawn by the graphics card on the canvas under the map, and only when the view or the ground changed.
const layers = Object.assign({ relief: true, contours: true, trees: true, water: true, ore: true, built: true, sell: true, machines: true, grid: false }, JSON.parse(localStorage.fbLayers || "{}"));
const ORE = { rusty_ore: ["Ironstone", "#b8401c"], rusty_ore_2: ["Ironstone", "#b8401c"], blue_ore_2: ["Azurite", "#1f5fc4"], quartz: ["Quartz", "#f4eefc"], quartz_gravel: ["Quartz", "#f4eefc"] };
const ORE_COLOR = { Ironstone: "#b8401c", Azurite: "#1f5fc4", Quartz: "#f4eefc" }, ORE_INK = { Ironstone: "#7c2206", Azurite: "#0d3b8c", Quartz: "#4b3f66" };
const MAT_TINT = { rock: ["#9b9891", .62], gravel: ["#a9a59c", .6], asphalt: ["#5d5c5c", .92], concrete: ["#c3c1ba", .9], roadmix: ["#a08f78", .75], sand: ["#ecd9a0", .8], ice: ["#d5ecf7", .9], snow: ["#f7f9fb", .9], dirt: ["#b98d63", .42] };
const MAT_NAME = { duff: "forest floor", roadmix: "road mix" };
const ground = { ok: false, gen: 0, ver: 0, w: 0, h: 0, step: 0, x0: 0, z0: 0, H: null, M: null, D: null, lo: 0, hi: 1, rev: 0, trees: null, treeVer: 0, mats: [], built: [], ores: [], oreAt: 0 };
const hex3 = (h) => [1, 3, 5].map((i) => parseInt(h.slice(i, i + 2), 16));
function groundIdx(x, z) { if (!ground.ok) return -1; const i = Math.round((x - ground.x0) / ground.step), j = Math.round((z - ground.z0) / ground.step); return i < 0 || j < 0 || i >= ground.w || j >= ground.h ? -1 : j * ground.w + i; }
const siteBox = () => [ground.x0 - ground.step / 2, ground.z0 - ground.step / 2, ground.x0 + (ground.w - .5) * ground.step, ground.z0 + (ground.h - .5) * ground.step];

const gcv = $("ground"), gl = gcv.getContext("webgl2", { alpha: false, antialias: false, powerPreference: "low-power" });
const LV = 4;   // height levels: every 0.5, 1, 2 and 4 m
let G = null;
const VS = `#version 300 es
void main() { vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2); gl_Position = vec4(p * 2. - 1., 0, 1); }`;
const FS = `#version 300 es
precision highp float; precision highp sampler2D;
uniform sampler2D uH, uTint, uOre, uWat; uniform vec2 uRes, uC, uO, uN; uniform float uS, uStep, uFlip, uLo, uHi, uCI; uniform int uL; uniform vec4 uOn;
out vec4 o;
vec4 w3(float t) { float s = 1. - t; return vec4(s*s*s, 3.*t*t*t - 6.*t*t + 4., 3.*s*s*s - 6.*s*s + 4., t*t*t) / 6.; }
vec4 d3(float t) { float s = 1. - t; return vec4(-s*s, 3.*t*t - 4.*t, -3.*s*s + 4.*s, t*t) / 2.; }
vec3 hgt(vec2 u) {   // a smooth height and its slope: cubic B-spline over 4 x 4 samples
  float k = float(1 << uL); vec2 q = (u + .5) / k - .5, f = floor(q), t = q - f; ivec2 n = textureSize(uH, uL) - 1;
  vec4 wx = w3(t.x), wy = w3(t.y), dx = d3(t.x), dy = d3(t.y); vec3 r = vec3(0);
  for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) { float h = texelFetch(uH, clamp(ivec2(f) + ivec2(i - 1, j - 1), ivec2(0), n), uL).r; r += h * vec3(wx[i]*wy[j], dx[i]*wy[j], wx[i]*dy[j]); }
  return vec3(r.x, r.yz / (k * uStep));
}
vec3 ramp(float t) {
  vec3 c[7] = vec3[7](vec3(.600,.725,.545), vec3(.722,.800,.600), vec3(.855,.863,.667), vec3(.918,.843,.643), vec3(.871,.737,.541), vec3(.784,.635,.486), vec3(.910,.878,.839));
  float p = clamp(t, 0., .9999) * 6.; int i = int(p); return mix(c[i], c[i + 1], fract(p));
}
float line()FBPAGE",
    R"FBPAGE(float v, float w) { float d = fwidth(v); return (1. - smoothstep(w - .5, w + .5, abs(fract(v - .5) - .5) / max(d, 1e-5))) * (1. - smoothstep(.22, .5, d)); }
void main() {
  vec2 px = vec2(gl_FragCoord.x, uRes.y - gl_FragCoord.y) - uRes * .5, w = uC + vec2(px.x * uFlip, px.y) / uS, u = (w - uO) / uStep;
  vec2 uv = (u + .5) / uN; vec3 hh = hgt(clamp(u, vec2(0), uN - 1.)); float h = hh.x;
  vec4 tint = texture(uTint, uv), ore = texture(uOre, uv, .6), wat = texture(uWat, uv, 1.2);
  vec3 c = ramp((h - uLo) / (uHi - uLo)); c = c * (1. - tint.a) + tint.rgb;
  float wet = uOn.z * smoothstep(.34, .66, wat.r), oa = uOn.w * smoothstep(.12, .5, ore.a);
  vec3 oc = ore.rgb / max(ore.a, .01); c = mix(c, oc, oa * .9);
  vec3 n = normalize(vec3(-hh.y * uFlip, 1., -hh.z) * vec3(1.35, 1., 1.35));
  float a = dot(n, normalize(vec3(-.62, .62, -.62))), b = dot(n, normalize(vec3(.25, .62, -.8))), e = dot(n, normalize(vec3(-.8, .62, .25)));
  float sh = (a * .62 + b * .19 + e * .19) / .60, slope = length(hh.yz);
  vec3 lit = c * mix(vec3(.42, .44, .56), vec3(1.07, 1.05, 1.0), clamp(sh, 0., 1.12)); lit *= 1. - .16 * smoothstep(.7, 2.2, slope);
  c = mix(c, lit, uOn.x * (1. - wet));
  float ci = h / uCI, mn = line(ci, .55), mj = line(ci / 5., 1.15);
  vec3 ink = mix(vec3(.40, .26, .13), oc * .35, oa);
  c = mix(c, ink, uOn.y * (1. - wet) * max(mn * .34, mj * .66));
  float od = (oa - .5) / max(fwidth(oa), 1e-4); c = mix(c, oc * .3, (1. - smoothstep(.6, 1.7, abs(od))) * step(.02, oa) * .85);
  float dep = wat.g * 12.75 / max(wat.r, .05); vec3 wc = mix(vec3(.60, .80, .87), vec3(.16, .40, .58), 1. - exp(-dep * .55));
  c = mix(c, wc, wet * .93); float wd = (wet - .5) / max(fwidth(wet), 1e-4); c = mix(c, vec3(.13, .36, .53), (1. - smoothstep(.5, 1.5, abs(wd))) * step(.02, wet) * .8);
  vec2 m = min(w - uO + uStep * .5, uO + (uN - .5) * uStep - w); float ed = min(m.x, m.y) * uS;
  vec3 pap = vec3(.886, .867, .827) * (1. - .16 * exp(-max(-ed, 0.) / 14.));
  o = vec4(mix(pap, c, clamp(ed + .5, 0., 1.)), 1);
}`;
const TVS = `#version 300 es
layout(location = 0) in vec2 p; uniform vec2 uRes, uC; uniform float uS, uFlip, uShadow; out float vr;
void main() {
  float j = fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453), d = max((3.4 + 2.6 * j) * uS, 2.2); vr = j;
  vec2 q = (p - uC) * vec2(uFlip, 1) * uS + uShadow * d * .2; gl_Position = vec4(q / uRes * 2. * vec2(1, -1), 0, 1); gl_PointSize = d + 1.;
}`;
const TFS = `#version 300 es
precision highp float; in float vr; uniform float uS, uShadow; out vec4 o;
void main() {
  vec2 q = gl_PointCoord * 2. - 1.; float an = atan(q.y, q.x), r = length(q) * (1.08 + .07 * sin(an * 5. + vr * 40.) + .04 * sin(an * 9. + vr * 90.)), e = fwidth(length(q)), a = 1. - smoothstep(1. - e * 1.5, 1., r), far = 1. - smoothstep(.8, 4., uS);
  if (uShadow > 0.) { o = vec4(.10, .14, .08, a * .30 * (1. - far * .5)); return; }
  float l = clamp(.50 - dot(q, vec2(.26, .32)) - r * .08 + .07 * sin(q.x * 9. + vr * 30.) * sin(q.y * 8. + vr * 50.), 0., 1.);
  o = vec4(mix(vec3(.15, .27, .15), vec3(.40, .52, .29), l) * (.9 + .2 * vr), a * mix(.96, .72, far));
}`;
function program(vs, fs) {
  const p = gl.createProgram();
  for (const [t, s] of [[gl.VERTEX_SHADER, vs], [gl.FRAGMENT_SHADER, fs]]) { const o = gl.createShader(t); gl.shaderSource(o, s); gl.compileShader(o); if (!gl.getShaderParameter(o, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(o)); gl.attachShader(p, o); }
  gl.linkProgram(p); if (!gl.getProgramParameter(p, gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(p));
  const u = {}; for (let i = 0, n = gl.getProgramParameter(p, gl.ACTIVE_UNIFORMS); i < n; i++) { const a = gl.getActiveUniform(p, i); u[a.name] = gl.getUniformLocation(p, a.name); }
  return { p, u };
}
function glReset() {   // new textures for a site of this size
  if (!gl) return;
  if (!G) G = { land: program(VS, FS), tree: program(TVS, TFS), vao: gl.createVertexArray(), tvao: gl.createVertexArray(), tbuf: gl.createBuffer(), tex: null, n: 0 };
  if (G.tex) Object.values(G.tex).forEach((t) => gl.deleteTexture(t));
  G.tex = {}; G.lev = [];
  const tex = (fmt, levels, min, mag) => { const t = gl.createTexture(); gl.bindTexture(gl.TEXTURE_2D, t); gl.texStorage2D(gl.TEXTURE_2D, levels, fmt, ground.w, ground.h); for (const [k, v] of [[gl.TEXTURE_MIN_FILTER, min], [gl.TEXTURE_MAG_FILTER, mag], [gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE], [gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE]]) gl.texParameteri(gl.TEXTURE_2D, k, v); return t; };
  G.tex.h = tex(gl.R32F, LV, gl.NEAREST_MIPMAP_NEAREST, gl.NEAREST);
  for (const k of ["tint", "ore", "wat"]) G.tex[k] = tex(gl.RGBA8, 6, gl.LINEAR_MIPMAP_LINEAR, gl.LINEAR);
  for (let l = 1; l < LV; l++) { const w = Math.max(1, ground.w >> l), h = Math.max(1, ground.h >> l); G.lev[l] = { w, h, a: new Float32Array(w * h) }; }
  G.lev[0] = { w: ground.w, h: ground.h, a: ground.H };
}
function glUpload(x0, y0, x1, y1) {   // the samples in this rectangle changed
  if (!gl || !G) return;
  const lut = ground.mats.map((m) => { const t = MAT_TINT[m.name]; return t ? [...hex3(t[0]), t[1]] : null; }), olut = ground.mats.map((m) => ORE[m.name] && hex3(ORE[m.name][1]));
  const w = x1 - x0, h = y1 - y0, tint = new Uint8Array(w * h * 4), ore = new Uint8Array(w * h * 4), wat = new Uint8Array(w * h * 4);
  for (let y = 0, o = 0; y < h; y++) for (let x = 0, k = (y0 + y) * ground.w + x0; x < w; x++, k++, o += 4) {
    const m = ground.M[k], t = lut[m], q = olut[m], d = ground.D[k];
    if (t) { tint[o] = t[0] * t[3]; tint[o + 1] = t[1] * t[3]; tint[o + 2] = t[2] * t[3]; tint[o + 3] = 255 * t[3]; }
    if (q) { ore[o] = q[0]; ore[o + 1] = q[1]; ore[o + 2] = q[2]; ore[o + 3] = 255; }
    if (d) { wat[o] = 255; wat[o + 1] = d; } wat[o + 3] = 255;
  }
  gl.pixelStorei(gl.UNPACK_ALIGNMENT, 1);
  for (const [k, a] of [["tint", tint], ["ore", ore], ["wat", wat]]) { gl.bindTexture(gl.TEXTURE_2D, G.tex[k]); gl.texSubImage2D(gl.TEXTURE_2D, 0, x0, y0, w, h, gl.RGBA, gl.UNSIGNED_BYTE, a); }
  gl.bindTexture(gl.TEXTURE_2D, G.tex.h);
  for (let l = 0; l < LV; l++) {
    const L = G.lev[l], P = G.lev[l - 1], ax = x0 >> l, ay = y0 >> l, bx = Math.min(L.w, ((x1 - 1) >> l) + 1), by = Math.min(L.h, ((y1 - 1) >> l) + 1);
    if (bx <= ax || by <= ay) continue;
    if (l) for (let y = ay; y < by; y++) for (let x = ax; x < bx; x++) { const i = y * 2 * P.w + x * 2; L.a[y * L.w + x] = (P.a[i] + P.a[i + 1] + P.a[i + P.w] + P.a[i + P.w + 1]) / 4; }
    gl.pixelStorei(gl.UNPACK_ROW_LENGTH, L.w);
    gl.texSubImage2D(gl.TEXTURE_2D, l, ax, ay, bx - ax, by - ay, gl.RED, gl.FLOAT, L.a, ay * L.w + ax);
    gl.pixelStorei(gl.UNPACK_ROW_LENGTH, 0);
  }
}
let groundKey = "";
function drawGround() {
  gcv.style.display = ground.ok && G ? "block" : "none"; if (!ground.ok || !G) return;
  const ci = contourStep(), key = [view.cx, view.cz, view.s, W, H, DPR, MX(), ground.rev, ci, JSON.stringify(layers)].join();
  if (key === groundKey) return; groundKey = key;
  const w = Math.round(W * DPR), h = Math.round(H * DPR); if (gcv.width !== w || gcv.height !== h) { gcv.width = w; gcv.height = h; }
  const s = view.s * DPR, on = (v) => (v ? 1 : 0); let p = G.land;
  gl.viewport(0, 0, w, h); gl.disable(gl.BLEND); gl.useProgram(p.p); gl.bindVertexArray(G.vao);
  ["h", "tint", "ore", "wat"].forEach((k, i) => { gl.activeTexture(gl.TEXTURE0 + i); gl.bindTexture(gl.TEXTURE_2D, G.tex[k]); });
  gl.activeTexture(gl.TEXTURE0);
  gl.uniform1i(p.u.uH, 0); gl.uniform1i(p.u.uTint, 1); gl.uniform1i(p.u.uOre, 2); gl.uniform1i(p.u.uWat, 3);
  gl.uniform2f(p.u.uRes, w, h); gl.uniform2f(p.u.uC, view.cx, view.cz); gl.uniform2f(p.u.uO, ground.x0, ground.z0); gl.uniform2f(p.u.uN, ground.w, ground.h);
  gl.uniform1f(p.u.uS, s); gl.uniform1f(p.u.uStep, ground.step); gl.uniform1f(p.u.uFlip, MX()); gl.uniform1f(p.u.uLo, ground.lo); gl.uniform1f(p.u.uHi, ground.hi); gl.uniform1f(p.u.uCI, ci);
  gl.uniform1i(p.u.uL, Math.max(0, Math.min(LV - 1, Math.round(Math.log2(1.1 / (s * ground.step)))))); gl.uniform4f(p.u.uOn, on(layers.relief), on(layers.contours), on(layers.water), on(layers.ore));
  gl.drawArrays(gl.TRIANGLES, 0, 3);
  if (layers.trees && G.n) {
    p = G.tree; gl.useProgram(p.p); gl.bindVertexArray(G.tvao); gl.enable(gl.BLEND); gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA);
    gl.uniform2f(p.u.uRes, w, h); gl.uniform2f(p.u.uC, view.cx, view.cz); gl.uniform1f(p.u.uS, s); gl.uniform1f(p.u.uFlip, MX());
    for (const sh of [1, 0]) { gl.uniform1f(p.u.uShadow, sh); gl.drawArrays(gl.POINTS, 0, G.n); }
  }
}
let groundBusy = false;
async function pollGround() {
  if (groundBusy || !connected || document.hidden || !gl) return; groundBusy = true;
  try {
    const fr = await fetch("/api/features", { cache: "no-store" }); if (fr.status !== 200) return;   // an older DLL: no ground
    const f = await fr.json(); if (!f.ready) return;
    ground.built = f.roads || [];
    const matKey = JSON.stringify(f.materials), matsNew = matKey !== ground.matKey; ground.matKey = matKey; ground.mats = f.materials;
    const r = await fetch(`/api/terrain?since=${matsNew ? 0 : ground.ver}&gen=${ground.gen}`, { cache: "no-store" });
    if (r.status === 200) takeTerrain(await r.arrayBuffer());
    if (!G) return;
    const t = await fetch(`/api/trees?since=${ground.treeVer}`, { cache: "no-store" });
    if (t.status === 200) {
      const b = await t.arrayBuffer(); ground.treeVer = new Uint32Array(b, 0, 1)[0]; ground.trees = new Float32Array(b, 8); G.n = ground.trees.length / 2;
      gl.bindVertexArray(G.tvao); gl.bindBuffer(gl.ARRAY_BUFFER, G.tbuf); gl.bufferData(gl.ARRAY_BUFFER, ground.trees, gl.STATIC_DRAW); gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 0, 0); ground.rev++;
    }
    renderLegend();
  } catch (e) { if (!(e instanceof TypeError && /fetch/i.test(e.message))) console.error(e); } finally { groundBusy = false; }
}
setInterval(pollGround, 2500); setTimeout(pollGround, 300);
function takeTerrain(buf) {
  const I = new Uint32Array(buf, 0, 12), F = new Float32Array(buf, 0, 12); if (I[0] !== 0x31544246) return;
  const [, gen, ver, w, h, T, n] = I, first = gen !== ground.gen || !ground.H;
  if (first) { Object.assign(ground, { gen, w, h, step: F[8], x0: F[9], z0: F[10], H: new Float32Array(w * h), M: new Uint8Array(w * h), D: new Uint8Array(w * h), ores: [] }); glReset(); }
  const off = F[11], rects = [];
  for (let i = 0, o = 48; i < n; i++, o += 8 + T * T * 4) {
    const [tx, ty] = new Uint32Array(buf, o, 2), hq = new Uint16Array(buf, o + 8, T * T), m = new Uint8Array(buf, o + 8 + T * T * 2, T * T), d = new Uint8Array(buf, o + 8 + T * T * 3, T * T);
    const X = tx * T, Y = ty * T, cw = Math.min(T, w - X), ch = Math.min(T, h - Y);
    for (let y = 0; y < ch; y++) for (let x = 0, k = (Y + y) * w + X, q = y * T; x < cw; x++, k++, q++) { ground.H[k] = hq[q] * .01 + off; ground.M[k] = m[q]; ground.D[k] = d[q]; }
    rects.push([X, Y, X + cw, Y + ch]);
  }
  if (rects.length > 150) glUpload(0, 0, w, h); else for (const r of rects) glUpload(...r);
  if (G) for (const k of ["tint", "ore", "wat"]) { gl.bindTexture(gl.TEXTURE_2D, G.tex[k]); gl.generateMipmap(gl.TEXTURE_2D); }
  const s = []; for (let k = 0; k < w * h; k += 97) s.push(ground.H[k]); s.sort((a, b) => a - b);
  if (first || n > 150) { ground.lo = s[Math.floor(s.length * .01)]; ground.hi = Math.max(ground.lo + 5, s[Math.floor(s.length * .995)]); }
  ground.ver = ver; ground.ok = true; ground.rev++;
  if (first) { fit(); view.fitted = true; }
  if (first || n > 150 || performance.now() - ground.oreAt > 10000) findOre();
}
// ore lying open on the surface, gathered into patches: cells of 4 m that touch or nearly touch
function findOre() {
  ground.oreAt = performance.now(); const c = 8, cw = Math.ceil(ground.w / c), ch = Math.ceil(ground.h / c), by = {}; ground.ores = [];
  const names = ground.mats.map((m) => (ORE[m.name] ? ORE[m.name][0] : null));
  for (let j = 0, k = 0; j < ground.h; j++) for (let i = 0; i < ground.w; i++, k++) { const n = names[ground.M[k]]; if (n) { const g = by[n] || (by[n] = new Uint16Array(cw * ch)); g[((j / c) | 0) * cw + ((i / c) | 0)]++; } }
  for (const [name, g] of Object.entries(by)) for (let s = 0; s < g.length; s++) {
    if (!g[s]) continue;
    const st = [s], cells = []; let n = 0, sx = 0, sy = 0; const took = (q) => { cells.push([q, g[q]]); n += g[q]; sx += (q % cw) * g[q]; sy += ((q / cw) | 0) * g[q]; g[q] = 0; };
    took(s);
    while (st.length) { const q = st.pop(), x = q % cw, y = (q / cw) | 0; for (let dy = -3; dy <= 3; dy++) for (let dx = -3; dx <= 3; dx++) { const a = x + dx, b = y + dy, r = b * cw + a; if (a >= 0 && b >= 0 && a < cw && b < ch && g[r]) { took(r); st.push(r); } } }
    const area = n * ground.step * ground.step; if (area < 12) continue;
    let best = cells[0], bd = 1e9; for (const e of cells) { const d = Math.hypot(e[0] % cw - sx / n, ((e[0] / cw) | 0) - sy / n) - e[1] / 64; if (d < bd) { bd = d; best = e; } }
    ground.ores.push({ name, area, x: ground.x0 + (best[0] % cw + .5) * c * ground.step, z: ground.z0 + (((best[0] / cw) | 0) + .5) * c * ground.step });
  }
  ground.ores.sort((a, b) => b.area - a.area);
}
function contourStep() { const s = view.s; return s < 1.4 ? 5 : s < 4 ? 2 : s < 11 ? 1 : .5; }
// heights written along the index contours, as on a printed map
let clKey = "", clAt = [];
function drawContourLabels() {
  if (!layers.contours || !ground.ok) return;
  const step = contourStep() * 5, key = [view.cx, view.cz, view.s, W, H, ground.rev, MX()].join();
  if (key !== clKey) {
    clKey = key; clAt = []; const g = 26, nx = Math.ceil(W / g) + 1; let prevRow = null;
    for (let py = 0; py < H + g; py += g) {
      const row = []; for (let i = 0; i < nx; i++) { const w = toW(i * g, py), k = groundIdx(w[0], w[1]); row.push(k < 0 || ground.D[k] ? null : ground.H[k]); }
      for (let i = 0; i + 1 < nx; i++) {
        const a = row[i], b = row[i + 1], d = prevRow && prevRow[i]; if (a == null || b == null || d == null) continue;
        const v = Math.ceil(Math.min(a, b) / step) * step; if (v > Math.max(a, b) || a === b) continue;
        const gx = b - a, gy = a - d, sl = Math.hypot(gx, gy); if (sl > step * 1.1 || sl < step * .04) continue;   // too steep to read, or flat
        const x = (i + (v - a) / (b - a)) * g; if (clAt.some((q) => Math.hypot(q[0] - x, q[1] - py) < 150)) continue;
        let an = Math.atan2(gx, -gy); if (an > Math.PI / 2) an -= Math.PI; if (an < -Math.PI / 2) an += Math.PI; clAt.push([x, py, an, v]);
      }
      prevRow = row;
    }
  }
  cx.font = "600 10px system-ui"; cx.textAlign = "center"; cx.textBaseline = "middle"; cx.lineJoin = "round";
  for (const [x, y, an, v] of clAt) { cx.save(); cx.translate(x, y); cx.rotate(an); cx.strokeStyle = "rgba(240,232,214,.85)"; cx.lineWidth = 3; cx.strokeText(v, 0, 0); cx.fillStyle = "#6b4522"; cx.fillText(v, )FBPAGE",
    R"FBPAGE(0, 0); cx.restore(); }
}
// the roads staked out in the game with grade sticks
const runLen = (r) => { let l = 0; for (let i = 1; i < r.length; i++) l += Math.hypot(r[i][0] - r[i - 1][0], r[i][1] - r[i - 1][1]); return l; };
function smoothLine(pts) {   // through every stick, rounded between them
  const q = pts.map((p) => toS(p[0], p[1])); cx.beginPath(); cx.moveTo(...q[0]);
  for (let i = 0; i + 1 < q.length; i++) { const a = q[i - 1] || q[i], b = q[i], c = q[i + 1], d = q[i + 2] || c; cx.bezierCurveTo(b[0] + (c[0] - a[0]) / 6, b[1] + (c[1] - a[1]) / 6, c[0] - (d[0] - b[0]) / 6, c[1] - (d[1] - b[1]) / 6, c[0], c[1]); }
}
function drawBuilt() {
  if (!layers.built) return;
  const w = Math.max(3.2, Math.min(5 * view.s, 46)), runs = []; cx.lineCap = cx.lineJoin = "round";
  for (const r of ground.built) for (const run of r.runs) if (run.length > 1) runs.push([r, run]);
  for (const [, run] of runs) { smoothLine(run); cx.strokeStyle = "rgba(74,44,16,.9)"; cx.lineWidth = w + 2.6; cx.stroke(); }
  if (view.s > 3.7) { cx.globalCompositeOperation = "destination-out"; for (const [, run] of runs) { smoothLine(run); cx.strokeStyle = "#000"; cx.lineWidth = w; cx.stroke(); } cx.globalCompositeOperation = "source-over"; }   // closer in, the real ground shows through
  for (const [, run] of runs) { smoothLine(run); cx.strokeStyle = `rgba(250,208,98,${Math.max(.28, Math.min(1, 1.45 - view.s * .12)).toFixed(2)})`; cx.lineWidth = w; cx.stroke(); }
  if (view.s > 2.4) for (const [, run] of runs) for (const p of run) { const [a, b] = toS(p[0], p[1]); cx.fillStyle = "#fff"; cx.strokeStyle = "#4a2c10"; cx.lineWidth = 1.3; cx.beginPath(); cx.arc(a, b, Math.min(4.5, 1 + view.s * .6), 0, 7); cx.fill(); cx.stroke(); }
  if (!ui.labels) return;
  for (const [r, run] of runs) {
    const L = runLen(run); if (L * view.s < 60) continue;
    const i = Math.floor((run.length - 1) / 2), a = toS(...run[i]), b = toS(...run[i + 1]);
    mapLabels.push({ t: `Road ${r.area + 1} · ${Math.round(L)} m`, x: (a[0] + b[0]) / 2, y: (a[1] + b[1]) / 2 + w / 2 + 4, c: "#4a2c0c", b: 1, pr: 3 });
  }
}
const isSell = (m) => m.name === "feeder";
function pill(x, y, text, bg, fg) {   // a map pin: a label with its tip on (x, y)
  cx.font = "800 12px system-ui"; const w = cx.measureText(text).width + 18, h = 22, t = y - 12 - h;
  cx.shadowColor = "rgba(0,0,0,.35)"; cx.shadowBlur = 6; cx.shadowOffsetY = 2; cx.fillStyle = bg; roundRect(x - w / 2, t, w, h, 7); cx.fill(); cx.beginPath(); cx.moveTo(x - 6, t + h - 1); cx.lineTo(x, y); cx.lineTo(x + 6, t + h - 1); cx.fill(); cx.shadowColor = "transparent"; cx.shadowBlur = cx.shadowOffsetY = 0;
  cx.strokeStyle = "rgba(255,255,255,.9)"; cx.lineWidth = 1.4; roundRect(x - w / 2, t, w, h, 7); cx.stroke();
  cx.fillStyle = fg; cx.textAlign = "center"; cx.textBaseline = "middle"; cx.fillText(text, x, t + h / 2 + .5); labelBoxes.push([x - w / 2, t, w, h + 12]);
}
function drawSell() { if (layers.sell) for (const m of S.machines) if (isSell(m)) pill(...toS(m.x, m.z), "$ SELL ORE", "#1d7a46", "#fff"); }
function oreLabels() {
  if (!layers.ore) return;
  for (const o of ground.ores) {
    if (o.area * view.s < 60) continue; const [x, y] = toS(o.x, o.z); if (x < -40 || y < -20 || x > W + 40 || y > H + 20) continue;
    mapLabels.push({ t: `${o.name} · ${o.area < 100 ? Math.round(o.area) : (Math.round(o.area / 10) * 10).toLocaleString("en")} m²`, x, y: y - 7, c: ORE_INK[o.name], b: 1, pr: 2 });
  }
}
let mapLabels = [];
function haloLabel(l) {
  cx.font = (l.b ? "700 12px" : "600 11px") + " system-ui"; const w = cx.measureText(l.t).width + 6, b = [l.x - w / 2, l.y - 1, w, 15];
  if (labelBoxes.some((o) => b[0] < o[0] + o[2] && o[0] < b[0] + b[2] && b[1] < o[1] + o[3] && o[1] < b[1] + b[3])) return;
  labelBoxes.push(b); cx.textAlign = "center"; cx.textBaseline = "top"; cx.lineJoin = "round"; cx.strokeStyle = "rgba(255,252,243,.92)"; cx.lineWidth = 3.6; cx.strokeText(l.t, l.x, l.y); cx.fillStyle = l.c; cx.fillText(l.t, l.x, l.y);
}
const nice = (n) => (n === "walker_you" ? "You" : n.replace(/_/g, " ").replace(/^./, (c) => c.toUpperCase()));
// the layers card
const LAYERS = [["relief", "Relief"], ["contours", "Contours"], ["trees", "Trees"], ["water", "Water"], ["ore", "Ore on the surface"], ["built", "Roads you built"], ["sell", "Sell site"], ["machines", "Other machines"], ["grid", "Grid"]];
let legendHtml = "";
function renderLegend() {
  const len = ground.built.reduce((a, r) => a + r.runs.reduce((b, q) => b + runLen(q), 0), 0), ore = {}; for (const o of ground.ores) ore[o.name] = (ore[o.name] || 0) + o.area;
  const sub = { built: len ? (len / 1000).toFixed(1) + " km" : "", trees: ground.trees ? (ground.trees.length / 2).toLocaleString("en") : "" };
  let h = LAYERS.map(([k, t]) => `<label><input type="checkbox" data-layer="${k}" ${layers[k] ? "checked" : ""}><i class="k k-${k}"></i>${t}<em>${sub[k] || ""}</em></label>`).join("");
  if (ground.ok) {
    h += `<div class="ores">` + Object.entries(ore).map(([n, a]) => `<span><i style="background:${ORE_COLOR[n]}"></i>${n}<em>${Math.round(a).toLocaleString("en")} m²</em></span>`).join("") + `</div>`;
    h += `<div class="ramp"></div><div class="rampt"><span>${Math.round(ground.lo)} m</span><span>height</span><span>${Math.round(ground.hi)} m</span></div>`;
  }
  if (h === legendHtml) return; legendHtml = h; $("layerList").innerHTML = h;
  $("layerList").querySelectorAll("[data-layer]").forEach((el) => (el.onchange = () => { layers[el.dataset.layer] = el.checked; localStorage.fbLayers = JSON.stringify(layers); legendHtml = ""; }));
}
$("layerHead").onclick = () => { const s = $("layers").classList.toggle("shut"); localStorage.fbLayersShut = s ? "1" : "0"; };
if (localStorage.fbLayersShut === "1" || innerWidth < 860) $("layers").classList.add("shut");
renderLegend();

// ======================================================================================================== drawing
function draw() {
  requestAnimationFrame(draw);
  cx.setTransform(DPR, 0, 0, DPR, 0, 0);
  cx.clearRect(0, 0, W, H); if (!ground.ok || !G) { cx.fillStyle = "#f3efe6"; cx.fillRect(0, 0, W, H); }
  if (ui.follow && ui.sel && ui.sel.type === "machine") { const m = machine(ui.sel.id); if (m) { const p = drawnPose(m); view.cx += (p.x - view.cx) * 0.15; view.cz += (p.z - view.cz) * 0.15; } }
  labelBoxes = []; mapLabels = [];
  drawGround(); if (layers.grid || !ground.ok) drawGrid(); drawContourLabels(); drawBuilt(); drawRoads(); if (ui.trails) drawTrails(); drawPlaces(); drawPaths(); drawMachines(); drawDraft(); drawSell(); oreLabels();
  // labels last, so none is hidden under a machine: the selected first, then machines, then places
  const ml = [...machineLabels].sort((a, b) => b[4] - a[4]);
  for (const [t, x, y, sel, force] of ml) label(t, x, y, sel ? "#2f6fb3" : "#3c372d", (sel ? "700 " : "600 ") + "11px system-ui", "rgba(251,249,244,.9)", force);
  for (const [t, x, y, col, sel] of placeLabels) label(t, x, y, col, "700 11px system-ui", "rgba(251,249,244,.85)", sel);
  for (const l of mapLabels.sort((a, b) => a.pr - b.pr)) haloLabel(l);
  updateScale();
}
// labels: one per spot, the later loser is left out unless it is selected
let labelBoxes = [];
function label(text, x, y, color, font, bg, force) {
  cx.font = font; const w = cx.measureText(text).width + 8, b = [x - w / 2, y - 1, w, 15];
  if (!force && labelBoxes.some((o) => b[0] < o[0] + o[2] && o[0] < b[0] + b[2] && b[1] < o[1] + o[3] && o[1] < b[1] + b[3])) return;
  labelBoxes.push(b); cx.fillStyle = bg; cx.fillRect(...b); cx.fillStyle = color; cx.textAlign = "center"; cx.textBaseline = "top"; cx.fillText(text, x, y);
}
function drawGrid() {
  const steps = [5, 10, 25, 50, 100, 250, 500, 1000];
  let minor = steps.find((s) => s * view.s >= 18) || 1000, major = steps.find((s) => s >= minor * 5) || minor * 5;
  const [ax, az] = toW(0, H), [bx, bz] = toW(W, 0);
  const x0 = Math.min(ax, bx), x1 = Math.max(ax, bx), z0 = Math.min(az, bz), z1 = Math.max(az, bz);
  for (const [step, col, lw] of [[minor, "#e7e1d4", 1], [major, "#d6cdb9", 1.2]]) {
    cx.strokeStyle = col; cx.lineWidth = lw; cx.beginPath();
    for (let x = Math.floor(x0 / step) * step; x <= x1; x += step) { const [sx] = toS(x, 0); cx.moveTo(Math.round(sx) + .5, 0); cx.lineTo(Math.round(sx) + .5, H); }
    for (let z = Math.floor(z0 / step) * step; z <= z1; z += step) { const [, sy] = toS(0, z); cx.moveTo(0, Math.round(sy) + .5); cx.lineTo(W, Math.round(sy) + .5); }
    cx.stroke();
  }
  cx.fillStyle = "#b3a993"; cx.font = "10px system-ui"; cx.textBaseline = "top";
  for (let x = Math.floor(x0 / major) * major; x <= x1; x += major) { const [sx] = toS(x, 0); cx.fillText("x " + x, sx + 3, 4); }
  cx.textBaseline = "bottom";
  for (let z = Math.floor(z0 / major) * major; z <= z1; z += major) { const [, sy] = toS(0, z); cx.fillText("z " + z, 4, sy - 2); }
}
function pathLine(pts) { cx.beginPath(); pts.forEach(([x, z], i) => { const [a, b] = toS(x, z); i ? cx.lineTo(a, b) : cx.moveTo(a, b); }); }
function drawRoads() {
  const taken = new Map(); for (const s of S.sections) if (s.users.length) taken.set(s.sec, s);
  const waiting = new Set(); for (const s of S.sections) if (s.waiting.length) waiting.add(s.sec);
  cx.lineCap = "round"; cx.lineJoin = "round";
  for (const r of S.roads) {
    const w = Math.max(r.oneLane ? 3 : 5, (r.oneLane ? 5 : 9) * view.s);
    const sel = ui.sel && ui.sel.type === "road" && ui.sel.id === r.id, hov = ui.hover && ui.hover.type === "road" && ui.hover.id === r.id;
    pathLine(r.pts); cx.strokeStyle = sel ? "#2f6fb3" : hov ? "#a79a80" : "#b9ad95"; cx.lineWidth = w + 3; cx.stroke();
    pathLine(r.pts); cx.strokeStyle = "#d8cfbd"; cx.lineWidth = w; cx.stroke();
    // a one-lane section held by trucks: tinted, with the way they go
    for (let i = 0; i + 1 < r.pts.length; i++) {
      const sec = r.secs ? r.secs[i] : -1, t = taken.get(sec);
      if (t || waiting.has(sec)) {
        pathLine([r.pts[i], r.pts[i + 1]]); cx.strokeStyle = t ? "rgba(232,112,42,.35)" : "rgba(201,138,18,.18)"; cx.lineWidth = w; cx.stroke();
      }
    }
    cx.setLineDash(r.oneLane ? [8, 6] : [10, 10]); pathLine(r.pts);
    cx.strokeStyle = r.oneLane ? "#c98a12" : "#fbf9f4"; cx.lineWidth = r.oneLane ? 2 : 1.5; cx.stroke(); cx.setLineDash([]);
    if (sel) for (const [x, z] of r.pts) { const [a, b] = toS(x, z); cx.fillStyle = "#fff"; cx.strokeStyle = "#2f6fb3"; cx.lineWidth = 2; cx.beginPath(); cx.arc(a, b, 5, 0, 7); cx.fill(); cx.stroke(); }
    if (ui.labels && view.s > 0.6 && r.pts.length > 1) {
      const i = Math.floor((r.pts.length - 1) / 2), [a, b] = toS(...r.pts[i]), [c, d] = toS(...r.pts[i + 1]);
      let ang = Math.atan2(d - b, c - a); if (ang > Math.PI / 2) ang -= Math.PI; if (ang < -Math.PI / 2) ang += Math.PI;
      cx.save(); cx.translate((a + c) / 2, (b + d) / 2); cx.rotate(ang); cx.font = "600 11px system-ui"; cx.textAlign = "center"; cx.textBaseline = "bottom";
      cx.fillStyle = "#7c715d"; cx.fillText(r.name + (r.oneLane ? " · one lane" : ""), 0, -w / 2 - 3); cx.restore();
    }
  }
}
function drawTrails() {
  cx.lineWidth = 1.5;
  for (const [name, pts] of Object.entries(trails)) {
    const m = machine(name); if (!m || pts.length < 2) continue;
    pathLine(pts); cx.strokeStyle = (KIND_COLOR[m.kind] || "#999") + "55"; cx.stroke();
  }
}
// a truck's outline at a place: its front at (x, z), the body behind
function ghostTruck(x, z, h, color, dashed, label) {
  const [sx, sy] = toS(x, z), [dx, dy] = dirS(h), px = -dy, py = dx, s = view.s;
  const L = 10.5 * s, Wd = Math.max(2.9 * s, 6);
  cx.save(); cx.translate(sx, sy); cx.rotate(Math.atan2(dy, dx));
  cx.setLineDash(dashed ? [4, 3] : []); cx.strokeStyle = color; cx.lineWidth = 2; cx.fillStyle = color + "22";
  roundRect(-Math.max(L - 1.5 * s, 10), -Wd / 2, Math.max(L, 14), Wd, 3); cx.fill(); cx.stroke(); cx.setLineDash([]);
  cx.restore();
  return [sx, sy, dx, dy, px, py];
}
function roundRect(x, y, w, h, r) { cx.beginPath(); cx.moveTo(x + r, y); cx.arcTo(x + w, y, x + w, y + h, r); cx.arcTo(x + w, y + h, x, y + h, r); cx.arcTo(x, y + h, x, y, r); cx.arcTo(x, y, x + w, y, r); cx.closePath(); }
function arrow(sx, sy, dx, dy, len, color, lw = 2.5) {
  const ex = sx + dx * len, ey = sy + dy * len;
  cx.strokeStyle = color; cx.fillStyle = color; cx.lineWidth = lw; cx.beginPath(); cx.moveTo(sx, sy); cx.lineTo(ex, ey); cx.stroke();
  const a = Math.atan2(dy, dx); cx.beginPath(); cx.moveTo(ex + Math.cos(a) * 6, ey + Math.sin(a) * 6);
  cx.lineTo(ex + Math.cos(a + 2.4) * 7, ey + Math.sin(a + 2.4) * 7); cx.lineTo(ex + Math.cos(a - 2.4) * 7, ey + Math.sin(a - 2.4) * 7); cx.closePath(); cx.fill();
  return [ex, ey];
}
function handleLen() { return Math.max(26, 9 * view.s); }
let placeLabels = [];
function drawPlaces() {
  placeLabels = [];
  for (const p of S.places) {
    const col = PLACE_COLOR[p.kind], sel = ui.sel && ui.sel.type === "place" && ui.sel.id === p.id, hov = ui.hover && ui.hover.type === "place" && ui.hover.id === p.id;
    const [sx, sy] = toS(p.x, p.z), [dx, dy] = dirS(p.h);
    if (p.kind === "dig") {
      // the pile's face: a wedge pointing into the pile, the dig line behind it
      cx.setLineDash([3, 4]); cx.strokeStyle = col + "aa"; cx.lineWidth = 1.5; cx.beginPath(); cx.moveTo(sx, sy); cx.lineTo(sx - dx * 15 * view.s, sy - dy * 15 * view.s); cx.stroke(); cx.setLineDash([]);
      const r = Math.max(9, 2.6 * view.s), px = -dy, py = dx;
      cx.fillStyle = col; cx.beginPath(); cx.moveTo(sx + dx * r * 1.3, sy + dy * r * 1.3); cx.lineTo(sx + px * r - dx * r * .5, sy + py * r - dy * r * .5); cx.lineTo(sx - px * r - dx * r * .5, sy - py * r - dy * r * .5); cx.closePath(); cx.fill();
      // the pile, sketched
      cx.strokeStyle = col + "66"; cx.lineWidth = 1.2;
      for (let k = 1; k <= 3; k++) { cx.beginPath(); cx.arc(sx + dx * (r * 1.6 + k * 4), sy + dy * (r * 1.6 + k * 4), r * (0.9 + k * .35), Math.atan2(dy, dx) - 0.9, Math.atan2(dy, dx) + 0.9); cx.stroke(); }
    } else if (p.kind === "park") {
      const r = Math.max(9, 3 * view.s); cx.fillStyle = col; roundRect(sx - r, sy - r, 2 * r, 2 * r, 4); cx.fill();
      cx.fillStyle = "#fff"; cx.font = `700 ${Math.round(r * 1.2)}px system-ui`; cx.textAlign = "center"; cx.textBaseline = "middle"; cx.fillText("P", sx, sy + 1);
      arrow(sx + dx * r, sy + dy * r, dx, dy, 8, col, 2);
    } else {
      ghostTruck(p.x, p.z, p.h, col, true);
      arrow(sx, sy, dx, dy, 10, col, 2.5);
      if (p.kind === "dump") { const bx = sx - dx * Math.max(9 * view.s, 12), by = sy - dy * Math.max(9 * view.s, 12); cx.fillStyle = col; cx.beginPath(); cx.arc(bx - dx * 5, by - dy * 5, 3.5, 0, 7); cx.fill(); cx.beginPath(); cx.arc(bx - dx * 9 + dy * 4, by - dy * 9 - dx * 4, 2.5, 0, 7); cx.fill(); }
    }
    if (sel || hov) {   // the turn handle
      const L = handleLen(), [hx, hy] = [)FBPAGE",
    R"FBPAGE(sx + dx * L, sy + dy * L];
      cx.strokeStyle = "#2f6fb3"; cx.lineWidth = 1.5; cx.setLineDash([3, 3]); cx.beginPath(); cx.moveTo(sx, sy); cx.lineTo(hx, hy); cx.stroke(); cx.setLineDash([]);
      cx.fillStyle = "#fff"; cx.beginPath(); cx.arc(hx, hy, 6, 0, 7); cx.fill(); cx.stroke();
      cx.beginPath(); cx.arc(sx, sy, 5, 0, 7); cx.fillStyle = "#2f6fb3"; cx.fill();
    }
    if (ui.labels || sel) {
      const t = p.name + (p.kind === "dig" && p.grade != null ? ` · to ${p.grade} m` : "");
      placeLabels.push([t, sx, sy + Math.max(12, 4 * view.s) + 2, col, sel]);
    }
  }
}
function drawPaths() {
  for (const m of S.machines) {
    if (!m.run || !m.run.path || m.run.path.length < 2) continue;
    const pose = drawnPose(m);
    pathLine([[pose.x, pose.z], ...m.run.path.slice(1)]);
    cx.setLineDash([6, 5]); cx.strokeStyle = (KIND_COLOR[m.kind] || "#999") + (ui.sel && ui.sel.id === m.name ? "ee" : "88"); cx.lineWidth = 2; cx.stroke(); cx.setLineDash([]);
  }
}
function runColor(m) {
  if (!m.run) return null;
  const st = m.run.st;
  if (st === "blocked") return "#c0392b";
  if (m.run.why && /waiting|giving way|you are driving|paused/.test(m.run.why)) return "#c98a12";
  if (m.run.driving && st !== "idle") return "#2e8b57";
  return null;
}
let machineLabels = [];
function drawMachines() {
  machineLabels = [];
  const order = [...S.machines].sort((a, b) => (a.kind === "person") - (b.kind === "person"));
  for (const m of order) {
    if (isSell(m) && layers.sell) continue;
    if (!layers.machines && m.kind === "other" && !(ui.sel && ui.sel.id === m.name)) continue;
    const pose = drawnPose(m), [sx, sy] = toS(pose.x, pose.z), col = KIND_COLOR[m.kind] || "#999";
    const sel = ui.sel && ui.sel.type === "machine" && ui.sel.id === m.name, hov = ui.hover && ui.hover.type === "machine" && ui.hover.id === m.name;
    if (m.kind === "person") {
      cx.fillStyle = "#fff"; cx.beginPath(); cx.arc(sx, sy, 6, 0, 7); cx.fill();
      cx.fillStyle = col; cx.beginPath(); cx.arc(sx, sy, 4, 0, 7); cx.fill();
      if (sel || hov) { cx.strokeStyle = "#2f6fb3"; cx.lineWidth = 2; cx.beginPath(); cx.arc(sx, sy, 9, 0, 7); cx.stroke(); }
      continue;
    }
    const g = GEO[m.kind] || GEO.other, k = Math.max(view.s, 1.6);   // never drawn smaller than 1.6 px a metre
    const h = pose.h == null ? 0 : pose.h, gg = pose.g || 0;
    const [fdx, fdy] = dirS(h), [rdx, rdy] = dirS(h - gg);
    const ring = runColor(m);
    const body = (ox, oy, dx, dy, back, front, w, fill) => {   // a body from `back` behind to `front` ahead of (ox, oy)
      cx.save(); cx.translate(ox, oy); cx.rotate(Math.atan2(dy, dx));
      roundRect(-back * k, -w * k / 2, (back + front) * k, w * k, Math.min(4, k)); cx.fillStyle = fill; cx.fill();
      cx.lineWidth = sel ? 2.5 : 1.2; cx.strokeStyle = sel ? "#2f6fb3" : "rgba(30,25,15,.55)"; cx.stroke(); cx.restore();
    };
    if (ring) { cx.strokeStyle = ring + "55"; cx.lineWidth = 6; cx.beginPath(); cx.arc(sx - fdx * (g.lf + 2) * k, sy - fdy * (g.lf + 2) * k, (g.lf + g.lr + 4.5) * k * .62, 0, 7); cx.stroke(); }
    if (g.lf > 0 && g.lr > 0) {   // articulated: front and rear halves round the hinge
      const hx = sx - fdx * g.lf * k, hy = sy - fdy * g.lf * k;
      body(hx, hy, rdx, rdy, g.lr + g.tail - 1, 0.4, g.w, shade(col, -14));
      body(hx, hy, fdx, fdy, 0.2, g.lf + g.nose, g.w * 0.92, col);
      if (m.kind === "loader") { cx.fillStyle = "#555"; const bx = sx + fdx * (g.nose - .2) * k, by = sy + fdy * (g.nose - .2) * k; cx.save(); cx.translate(bx, by); cx.rotate(Math.atan2(fdy, fdx)); cx.fillRect(-.4 * k, -1.5 * k, .9 * k, 3 * k); cx.restore(); }
      if (m.kind === "hauler" && m.bed > 2) { cx.save(); cx.translate(hx - rdx * 2.5 * k, hy - rdy * 2.5 * k); cx.rotate(Math.atan2(rdy, rdx)); cx.fillStyle = "rgba(255,255,255,.8)"; cx.font = `700 ${Math.max(9, 1.6 * k)}px system-ui`; cx.textAlign = "center"; cx.textBaseline = "middle"; cx.fillText("▲", 0, 0); cx.restore(); }
    } else body(sx, sy, fdx, fdy, g.lf + g.tail, g.nose, g.w, col);
    if (m.h == null) { cx.fillStyle = "#fff"; cx.font = "700 10px system-ui"; cx.textAlign = "center"; cx.textBaseline = "middle"; cx.fillText("?", sx, sy); }
    if (m.rec) { cx.fillStyle = "#c0392b"; cx.beginPath(); cx.arc(sx + 10, sy - 10, 4 + Math.sin(performance.now() / 200) * 1.5, 0, 7); cx.fill(); }
    if (ui.labels || sel || hov) {
      const t = nice(m.name) + (m.run && m.run.st !== "idle" ? " · " + m.run.st : "");
      machineLabels.push([t, sx, sy + Math.max(10, (g.w / 2 + 1) * k) + 4, sel, sel || hov]);
    }
  }
}
function shade(hex, amt) {
  const n = parseInt(hex.slice(1), 16), r = Math.max(0, Math.min(255, (n >> 16) + amt)), g = Math.max(0, Math.min(255, ((n >> 8) & 255) + amt)), b = Math.max(0, Math.min(255, (n & 255) + amt));
  return "#" + ((r << 16) | (g << 8) | b).toString(16).padStart(6, "0");
}
// what is being drawn right now: a place being dragged out, a road being laid
function drawDraft() {
  if (drag && drag.kind === "new") {
    const [x, z] = drag.w0, h = drag.h, col = PLACE_COLOR[ui.tool];
    if (ui.tool === "dig") {
      const [sx, sy] = toS(x, z), [dx, dy] = dirS(h);
      arrow(sx, sy, dx, dy, 30, col, 3);
      const lx = x - Math.sin(h * DEG) * 17 + Math.cos(h * DEG) * 4.8, lz = z - Math.cos(h * DEG) * 17 - Math.sin(h * DEG) * 4.8;
      if (!(ui.digLoader && jobOfLoader(ui.digLoader) && jobOfLoader(ui.digLoader).load)) ghostTruck(lx, lz, h + 90, PLACE_COLOR.load, true);
    } else if (ui.tool === "park") { const [sx, sy] = toS(x, z), [dx, dy] = dirS(h); arrow(sx, sy, dx, dy, 24, col, 3); }
    else { ghostTruck(x, z, h, col, false); const [sx, sy] = toS(x, z), [dx, dy] = dirS(h); arrow(sx, sy, dx, dy, 24, col, 3); }
  }
  if (ui.tool === "road" && ui.roadPts.length) {
    const pts = [...ui.roadPts]; if (mouse.w) pts.push(snapPoint(mouse.w));
    pathLine(pts); cx.strokeStyle = ui.oneLane ? "#c98a12" : "#7c715d"; cx.lineWidth = 3; cx.setLineDash([7, 5]); cx.stroke(); cx.setLineDash([]);
    for (const [x, z] of ui.roadPts) { const [a, b] = toS(x, z); cx.fillStyle = "#fff"; cx.strokeStyle = "#7c715d"; cx.lineWidth = 2; cx.beginPath(); cx.arc(a, b, 4.5, 0, 7); cx.fill(); cx.stroke(); }
  }
  if (ui.tool === "road" && mouse.w) {
    const sp = snapPoint(mouse.w); if (sp.snapped) { const [a, b] = toS(...sp); cx.strokeStyle = "#2f6fb3"; cx.lineWidth = 2; cx.beginPath(); cx.arc(a, b, 9, 0, 7); cx.stroke(); }
  }
}
function updateScale() {
  const target = 110 / view.s, steps = [1, 2, 5, 10, 20, 25, 50, 100, 200, 250, 500, 1000, 2000];
  const m = steps.reduce((a, b) => (Math.abs(b - target) < Math.abs(a - target) ? b : a));
  const el = $("scale"); const txt = `${m} m`;
  if (el.dataset.m !== txt) { el.dataset.m = txt; el.innerHTML = `<span style="display:inline-block;width:${Math.round(m * view.s)}px;border-bottom:2px solid #5d564a;border-left:2px solid #5d564a;border-right:2px solid #5d564a;height:6px;margin-right:6px"></span>${txt}`; }
  else el.firstChild.style.width = Math.round(m * view.s) + "px";
}
requestAnimationFrame(draw);

// ======================================================================================================== hit testing
function snapPoint(w) {
  let best = null, bd = 10 / view.s + 1.5;
  for (const r of S.roads) for (const q of r.pts) { const d = Math.hypot(q[0] - w[0], q[1] - w[1]); if (d < bd) { bd = d; best = q; } }
  for (const q of ui.roadPts.slice(0, -1)) { const d = Math.hypot(q[0] - w[0], q[1] - w[1]); if (d < bd) { bd = d; best = q; } }
  const out = best ? [best[0], best[1]] : [w[0], w[1]]; out.snapped = !!best; return out;
}
function segDistPx(px, py, a, b) {
  const [ax, ay] = toS(...a), [bx, by] = toS(...b), dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
  const t = l2 ? Math.max(0, Math.min(1, ((px - ax) * dx + (py - ay) * dy) / l2)) : 0;
  return Math.hypot(px - ax - dx * t, py - ay - dy * t);
}
function hitTest(px, py) {
  // place handles first (the selected or hovered place), then machines, places, road points, roads
  for (const p of S.places) {
    if (!((ui.sel && ui.sel.type === "place" && ui.sel.id === p.id) || (ui.hover && ui.hover.type === "place" && ui.hover.id === p.id))) continue;
    const [sx, sy] = toS(p.x, p.z), [dx, dy] = dirS(p.h), L = handleLen();
    if (Math.hypot(px - sx - dx * L, py - sy - dy * L) < 10) return { type: "place", id: p.id, part: "turn" };
  }
  let best = null, bd = 16;
  for (const m of S.machines) {
    const pose = drawnPose(m), g = GEO[m.kind] || GEO.other, k = Math.max(view.s, 1.6);
    const [sx, sy] = toS(pose.x, pose.z), [dx, dy] = dirS(pose.h || 0);
    const cxp = sx - dx * (g.lf + g.lr) * k * 0.5, cyp = sy - dy * (g.lf + g.lr) * k * 0.5;
    const d = Math.min(Math.hypot(px - sx, py - sy), Math.hypot(px - cxp, py - cyp) - (m.kind === "person" ? 0 : 4 * k));
    if (d < bd) { bd = d; best = { type: "machine", id: m.name }; }
  }
  if (best) return best;
  bd = 16;
  for (const p of S.places) {
    const [sx, sy] = toS(p.x, p.z); let d = Math.hypot(px - sx, py - sy);
    if (p.kind === "load" || p.kind === "dump") { const [dx, dy] = dirS(p.h); d = Math.min(d, Math.hypot(px - sx + dx * 5 * view.s, py - sy + dy * 5 * view.s) - 3 * view.s); }
    if (d < bd) { bd = d; best = { type: "place", id: p.id, part: "body" }; }
  }
  if (best) return best;
  if (ui.sel && ui.sel.type === "road") {
    const r = S.roads.find((r) => r.id === ui.sel.id);
    if (r) for (let i = 0; i < r.pts.length; i++) { const [sx, sy] = toS(...r.pts[i]); if (Math.hypot(px - sx, py - sy) < 9) return { type: "road", id: r.id, part: "pt", i }; }
  }
  for (const r of S.roads) {
    const w = Math.max(r.oneLane ? 3 : 5, (r.oneLane ? 5 : 9) * view.s) / 2 + 4;
    for (let i = 0; i + 1 < r.pts.length; i++) if (segDistPx(px, py, r.pts[i], r.pts[i + 1]) < w) return { type: "road", id: r.id, part: "line" };
  }
  return null;
}

// ======================================================================================================== mouse and keys
const mouse = { x: 0, y: 0, w: null };
let drag = null;   // {kind:'pan'|'new'|'move'|'turn'|'roadpt', ...}
cv.addEventListener("contextmenu", (e) => e.preventDefault());
cv.addEventListener("pointerdown", (e) => {
  hideMenu(); cv.setPointerCapture(e.pointerId);
  const r = cv.getBoundingClientRect(), px = e.clientX - r.left, py = e.clientY - r.top, w = toW(px, py);
  if (e.button === 2) { openMapMenu(e.clientX, e.clientY, w); return; }
  if (e.button === 1 || spaceDown) { drag = { kind: "pan", px, py, cx: view.cx, cz: view.cz }; return; }
  if (ui.tool === "road") { addRoadPoint(w, e.detail >= 2); return; }
  if (ui.tool !== "select") {
    if (ui.tool === "dig" && !ui.digLoader) { pickLoaderThen(e.clientX, e.clientY, () => {}); return; }
    drag = { kind: "new", w0: w, px, py, h: defaultHeading(w) }; return;
  }
  const hit = hitTest(px, py);
  if (ui.pick && hit && hit.type === "place") { const p = placeById(hit.id); if (p && pickWants(p.kind)) { finishPick(p.id); return; } }
  if (ui.pick && hit && hit.type === "machine" && ui.pick.field === "truck") { finishPickTruck(hit.id); return; }
  if (hit && hit.type === "place") { select(hit); const p = placeById(hit.id); drag = { kind: hit.part === "turn" ? "turn" : "move", id: p.id, px, py, ox: p.x, oz: p.z, w0: w, moved: false }; return; }
  if (hit && hit.type === "road" && hit.part === "pt") { drag = { kind: "roadpt", id: hit.id, i: hit.i, moved: false }; return; }
  if (hit) { select(hit); }
  else { if (!e.shiftKey) select(null); }
  drag = { kind: "pan", px, py, cx: view.cx, cz: view.cz, moved: false };
});
cv.addEventListener("pointermove", (e) => {
  const r = cv.getBoundingClientRect(), px = e.clientX - r.left, py = e.clientY - r.top;
  mouse.x = px; mouse.y = py; mouse.w = toW(px, py);
  const gi = groundIdx(...mouse.w), gm = gi < 0 ? "" : (ground.mats[ground.M[gi]] || {}).name || "";
  $("coords").textContent = `x ${mouse.w[0].toFixed(1)}  z ${mouse.w[1].toFixed(1)}` + (gi < 0 ? "" : `  ·  height ${ground.H[gi].toFixed(1)} m  ·  ${ORE[gm] ? ORE[gm][0] : MAT_NAME[gm] || gm}${ground.D[gi] ? `, ${(ground.D[gi] * .05).toFixed(1)} m of water` : ""}`);
  if (drag) {
    if (drag.kind === "pan") { if (Math.hypot(px - drag.px, py - drag.py) > 3) { drag.moved = true; ui.follow = false; $("bFollow").classList.remove("on"); } view.cx = drag.cx - MX() * (px - drag.px) / view.s; view.cz = drag.cz - (py - drag.py) / view.s; cv.className = "grabbing"; return; }
    if (drag.kind === "new") { if (Math.hypot(px - drag.px, py - drag.py) > 6) drag.h = headingFrom(mouse.w[0] - drag.w0[0], mouse.w[1] - drag.w0[1]); return; }
    const p = placeById(drag.id);
    if (drag.kind === "move" && p) { drag.moved = true; p.x = drag.ox + mouse.w[0] - drag.w0[0]; p.z = drag.oz + mouse.w[1] - drag.w0[1]; return; }
    if (drag.kind === "turn" && p) { drag.moved = true; p.h = headingFrom(mouse.w[0] - p.x, mouse.w[1] - p.z); if (e.shiftKey) p.h = Math.round(p.h / 15) * 15; return; }
    if (drag.kind === "roadpt") { const rd = S.roads.find((x) => x.id === drag.id); if (rd) { drag.moved = true; const sp = snapPoint(mouse.w); rd.pts[drag.i] = [sp[0], sp[1]]; } return; }
  }
  const hit = ui.tool === "select" || ui.pick ? hitTest(px, py) : null;
  ui.hover = hit;
  cv.className = ui.tool !== "select" ? "crosshair" : hit ? (hit.type === "place" ? "move" : "pointer") : "";
  showTip(hit, px, py);
});
cv.addEventListener("pointerup", async (e) => {
  const d = drag; drag = null; cv.className = ui.tool !== "select" ? "crosshair" : "";
  if (!d) return;
  if (d.kind === "new") { await createPlace(ui.tool, d.w0, d.h); return; }
  if (d.kind === "move" && d.moved) { const p = placeById(d.id); await api("place.set", { id: d.id, x: p.x, z: p.z }); return; }
  if (d.kind === "turn" && d.moved) { const p = placeById(d.id); await api("place.set", { id: d.id, h: p.h }); return; }
  if (d.kind === "roadpt" && d.moved) { const rd = S.roads.find((x) => x.id === d.id); await api("road.set", { id: d.id, pts: rd.pts }); return; }
});
cv.addEventListener("pointerleave", () => { $("tip").style.display = "none"; ui.hover = null; });
cv.addEventListener("wheel", (e) => { e.preventDefault(); const r = cv.getBoundingClientRect(); zoomAt(e.clientX - r.left, e.clientY - r.top, Math.exp(-e.deltaY * 0.0015)); }, { passive: false });
cv.addEventListener("dblclick", (e) => { if (ui.tool === "road") finishRoad(); });
let spaceDown = false;
document.addEventListener("keydown", (e) => {
  if (e.target.matches("input, select, textarea")) { if (e.key === "Escape") e.target.blur(); return; }
  if (e.key === " ") { spaceDown = true; e.preventDefault(); return; }
  if (e.key === "Escape" && e.shiftKey) { stopAll(); return; }
  const k = e.key.toLowerCase();
  if (e.ctrlKey || e.metaKey || e.altKey) return;
  if (k === "escape")FBPAGE",
    R"FBPAGE() { if (ui.tool === "road" && ui.roadPts.length) { ui.roadPts = []; setHint(); return; } if (ui.pick) { ui.pick = null; setHint(); return; } hideMenu(); closeModal(); setTool("select"); return; }
  if (k === "enter" && ui.tool === "road") { finishRoad(); return; }
  if (k === "backspace" && ui.tool === "road" && ui.roadPts.length) { ui.roadPts.pop(); setHint(); e.preventDefault(); return; }
  if ((k === "delete" || k === "backspace") && ui.sel) { deleteSelected(); e.preventDefault(); return; }
  const tools = { v: "select", d: "dig", l: "load", u: "dump", p: "park", r: "road" };
  if (tools[k]) { setTool(tools[k]); return; }
  if (k === "f") toggleFollow(); else if (k === "t") toggleTrails(); else if (k === "0") fit(); else if (k === "+" || k === "=") zoomAt(W / 2, H / 2, 1.3); else if (k === "-") zoomAt(W / 2, H / 2, 1 / 1.3);
  else if (k === "?") openHelp(); else if (k === "1") setTab("fleet"); else if (k === "2") setTab("jobs"); else if (k === "3") setTab("places"); else if (k === "4") setTab("settings");
});
document.addEventListener("keyup", (e) => { if (e.key === " ") spaceDown = false; });

function showTip(hit, px, py) {
  const tip = $("tip");
  if (!hit || drag) { tip.style.display = "none"; return; }
  let html = "";
  if (hit.type === "machine") {
    const m = machine(hit.id); if (!m) { tip.style.display = "none"; return; }
    html = `<b>${esc(m.name)}</b> · ${m.kind}<br>${kmh(m.v)} km/h${m.kg != null ? " · " + Math.round(m.kg) + " kg" : ""}${m.bed != null && m.bed > 1 ? " · body " + m.bed.toFixed(0) + "°" : ""}`;
    if (m.run) html += `<br>${esc(m.run.why || m.run.st)}`;
    if (m.loaderRun) html += `<br>${esc(m.loaderRun.status)}`;
  } else if (hit.type === "place") {
    const p = placeById(hit.id); if (!p) return;
    html = `<b>${esc(p.name)}</b> · ${p.kind} place<br>${hit.part === "turn" ? "drag to turn it" : "drag to move it"}`;
    const users = S.jobs.filter((j) => j.dig === p.id || j.load === p.id || j.dump === p.id).map((j) => j.name);
    if (users.length) html += "<br>used by " + esc(users.join(", "));
  } else if (hit.type === "road") {
    const r = S.roads.find((x) => x.id === hit.id); if (!r) return;
    html = `<b>${esc(r.name)}</b><br>${r.oneLane ? "one lane: one way at a time" : "two lanes"}${hit.part === "pt" ? "<br>drag the point to move it" : ""}`;
  }
  tip.innerHTML = html; tip.style.display = "block";
  tip.style.left = Math.min(px + 14, W - tip.offsetWidth - 6) + "px"; tip.style.top = Math.min(py + 14, H - tip.offsetHeight - 6) + "px";
}

// ======================================================================================================== actions
function setTool(t) {
  if (t === "dig" && !ui.digLoader) {
    const sel = ui.sel && ui.sel.type === "machine" && machine(ui.sel.id);
    const loaders = S.machines.filter((m) => m.kind === "loader");
    if (sel && sel.kind === "loader") ui.digLoader = sel.name;
    else if (loaders.length === 1) ui.digLoader = loaders[0].name;
  }
  if (t !== "road") ui.roadPts = [];
  ui.tool = t;
  document.querySelectorAll(".tool").forEach((b) => b.classList.toggle("on", b.dataset.tool === t));
  cv.className = t === "select" ? "" : "crosshair";
  setHint();
}
function setHint(extra) {
  const h = $("hint"); let s = "";
  if (ui.pick) {
    s = ui.pick.field === "truck" ? `Click a truck on the map to add it to <b>${esc(jobById(ui.pick.job)?.name)}</b> · Esc to cancel`
      : `Click a ${ui.pick.field} place, or make a new one with the <b>${ui.pick.field === "dump" ? "Dump spot" : ui.pick.field === "load" ? "Load spot" : "Dig here"}</b> tool · Esc to cancel`;
  } else if (ui.tool === "dig") s = ui.digLoader ? `<b>${esc(ui.digLoader)}</b> digs where you press: drag towards the pile, let go. <a href="#" id="chgLoader" style="color:#ffd479">other loader</a>` : "Pick the loader first";
  else if (ui.tool === "load") s = "Where a truck stands to be loaded: press at its front, drag the way it drives in";
  else if (ui.tool === "dump") s = "Where a truck tips: press where its front stops, drag the way it drives in (the load goes out behind)";
  else if (ui.tool === "park") s = "A park place: press, drag the way machines face there";
  else if (ui.tool === "road") s = ui.roadPts.length ? `${ui.roadPts.length} point${ui.roadPts.length > 1 ? "s" : ""} · click on · double-click or Enter to finish · Backspace takes the last back · <b style="cursor:pointer">${ui.oneLane ? "one lane" : "two lanes"}</b> (O to switch)`
      : `Click points along the road; points snap onto other roads to join them. This road: <b>${ui.oneLane ? "one lane" : "two lanes"}</b> (O to switch)`;
  if (extra) s = extra;
  h.innerHTML = s;
  const a = document.getElementById("chgLoader"); if (a) a.onclick = (e) => { e.preventDefault(); const r = a.getBoundingClientRect(); pickLoaderThen(r.left, r.bottom + 4, () => {}); };
}
document.addEventListener("keydown", (e) => { if (e.key.toLowerCase() === "o" && ui.tool === "road" && !e.target.matches("input,select")) { ui.oneLane = !ui.oneLane; setHint(); } });
function defaultHeading(w) {
  if (ui.tool === "dig" && ui.digLoader) { const m = machine(ui.digLoader); if (m) return headingFrom(w[0] - m.x, w[1] - m.z); }
  // along the nearest road
  let best = null, bd = 30;
  for (const r of S.roads) for (let i = 0; i + 1 < r.pts.length; i++) {
    const [a, b] = [r.pts[i], r.pts[i + 1]], dx = b[0] - a[0], dz = b[1] - a[1], l2 = dx * dx + dz * dz || 1;
    const t = Math.max(0, Math.min(1, ((w[0] - a[0]) * dx + (w[1] - a[1]) * dz) / l2)), d = Math.hypot(w[0] - a[0] - dx * t, w[1] - a[1] - dz * t);
    if (d < bd) { bd = d; best = headingFrom(dx, dz); }
  }
  return best ?? 0;
}
async function createPlace(kind, w, h) {
  if (kind === "dig") {
    const r = await api("dig.here", { loader: ui.digLoader, x: w[0], z: w[1], h });
    if (r.ok) { toast(`${ui.digLoader} digs here`); select({ type: "place", id: r.dig }); setTab("jobs"); setTool("select"); }
    return;
  }
  const r = await api("place.set", { kind, x: w[0], z: w[1], h });
  if (!r.ok) return;
  if (ui.pick && pickWants(kind)) { await finishPick(r.id); setTool("select"); return; }
  select({ type: "place", id: r.id }); setTool("select"); setTab("places");
}
function addRoadPoint(w, dbl) {
  if (dbl) { finishRoad(); return; }
  const sp = snapPoint(w), last = ui.roadPts[ui.roadPts.length - 1];
  if (last && Math.hypot(sp[0] - last[0], sp[1] - last[1]) < 1) return;
  ui.roadPts.push([sp[0], sp[1]]); setHint();
}
async function finishRoad() {
  if (ui.roadPts.length < 2) { toast("A road needs two points or more", true); return; }
  const r = await api("road.set", { pts: ui.roadPts, oneLane: ui.oneLane });
  ui.roadPts = []; setHint();
  if (r.ok) { select({ type: "road", id: r.id }); toast("Road added"); }
}
function select(hit) {
  ui.sel = hit ? { type: hit.type, id: hit.id } : null;
  if (hit && hit.type === "machine") { ui.lab = null; }
  if (hit && hit.type === "machine" && ui.tab !== "fleet") setTab("fleet");
  if (hit && hit.type !== "machine" && ui.tab === "fleet") setTab("places");
  renderSide(true);
}
function centerOn(x, z) { view.cx = x; view.cz = z; if (view.s < 1.5) view.s = 2.5; }
async function deleteSelected() {
  const s = ui.sel; if (!s) return;
  if (s.type === "place") { const p = placeById(s.id); if (p && confirm(`Delete ${p.name}?`)) { await api("place.del", { id: s.id }); ui.sel = null; } }
  else if (s.type === "road") { const r = S.roads.find((x) => x.id === s.id); if (r && confirm(`Delete ${r.name}?`)) { await api("road.del", { id: s.id }); ui.sel = null; } }
}
function stopAll() { api("stopall").then((r) => r.ok && toast("Everything stopped")); }
$("stopall").onclick = stopAll;
document.querySelectorAll(".tool").forEach((b) => (b.onclick = () => setTool(b.dataset.tool)));
function toggleFollow() { ui.follow = !ui.follow; $("bFollow").classList.toggle("on", ui.follow); if (ui.follow && !(ui.sel && ui.sel.type === "machine")) toast("Select a machine to follow"); }
function toggleTrails() { ui.trails = !ui.trails; localStorage.fbTrails = ui.trails ? "1" : "0"; $("bTrails").classList.toggle("on", ui.trails); if (ui.trails) pollTrails(); }
$("bFollow").onclick = toggleFollow; $("bTrails").onclick = toggleTrails; $("bTrails").classList.toggle("on", ui.trails);
$("zin").onclick = () => zoomAt(W / 2, H / 2, 1.3); $("zout").onclick = () => zoomAt(W / 2, H / 2, 1 / 1.3); $("zfit").onclick = fit;
$("helpBtn").onclick = openHelp;
$("log").querySelector("header").onclick = () => { ui.logOpen = !ui.logOpen; $("log").classList.toggle("open", ui.logOpen); $("logArrow").innerHTML = ui.logOpen ? "&#x25BE;" : "&#x25B4;"; renderLog(true); };

// picking a place or truck for a job's field
function pickWants(kind) { return ui.pick && ui.pick.field === kind; }
function startPick(job, field) {
  ui.pick = { job, field }; setTool(field === "truck" ? "select" : "select");
  setHint(); if (field !== "truck") toast(`Click a ${field} place on the map, or draw a new one`);
}
async function finishPick(placeId) { const p = ui.pick; ui.pick = null; setHint(); await api("job.set", { id: p.job, [p.field]: placeId }); }
async function finishPickTruck(name) {
  const m = machine(name), p = ui.pick;
  if (!isTruck(m)) { toast("That is not a truck", true); return; }
  ui.pick = null; setHint(); await api("job.set", { id: p.job, addTruck: name });
}

// menus
function hideMenu() { $("menu").style.display = "none"; }
function openMenu(x, y, items) {
  const m = $("menu"); m.innerHTML = "";
  for (const it of items) {
    if (it === "-") { m.insertAdjacentHTML("beforeend", '<div class="sep"></div>'); continue; }
    if (it.head) { m.insertAdjacentHTML("beforeend", `<div class="mh">${esc(it.head)}</div>`); continue; }
    const d = document.createElement("div"); d.className = "mi"; d.innerHTML = it.html || esc(it.text);
    d.onclick = () => { hideMenu(); it.fn(); }; m.appendChild(d);
  }
  m.style.display = "block";
  m.style.left = Math.min(x, innerWidth - m.offsetWidth - 8) + "px"; m.style.top = Math.min(y, innerHeight - m.offsetHeight - 8) + "px";
}
document.addEventListener("pointerdown", (e) => { if (!$("menu").contains(e.target) && e.target !== cv) hideMenu(); });
function pickLoaderThen(x, y, then) {
  const loaders = S.machines.filter((m) => m.kind === "loader");
  if (!loaders.length) { toast("No loader on the site", true); setTool("select"); return; }
  openMenu(x, y, [{ head: "Which loader digs?" }, ...loaders.map((m) => ({ html: `<span class="dot" style="background:${KIND_COLOR.loader}"></span>${esc(m.name)}`, fn: () => { ui.digLoader = m.name; setTool("dig"); then(); } }))]);
}
function openMapMenu(x, y, w) {
  const loaders = S.machines.filter((m) => m.kind === "loader"), items = [];
  const hit = hitTest(x - cv.getBoundingClientRect().left, y - cv.getBoundingClientRect().top);
  if (hit && hit.type === "machine") {
    const m = machine(hit.id); select(hit);
    items.push({ head: m.name });
    items.push(...machineActions(m).map((a) => ({ text: a.text, fn: a.fn })));
    openMenu(x, y, items); return;
  }
  if (hit && (hit.type === "place" || hit.type === "road")) {
    select(hit);
    items.push({ text: "Delete", fn: deleteSelected });
    if (hit.type === "road") { const r = S.roads.find((q) => q.id === hit.id); items.push({ text: r.oneLane ? "Make it two lanes" : "Make it one lane", fn: () => api("road.set", { id: r.id, oneLane: !r.oneLane }) }); }
    openMenu(x, y, items); return;
  }
  items.push({ head: `x ${w[0].toFixed(0)}  z ${w[1].toFixed(0)}` });
  for (const l of loaders) items.push({ html: `<span class="dot" style="background:${PLACE_COLOR.dig}"></span>${esc(l.name)} digs here`, fn: () => { ui.digLoader = l.name; ui.tool = "dig"; createPlace("dig", w, headingFrom(w[0] - l.x, w[1] - l.z)).then(() => setTool("select")); } });
  items.push({ html: `<span class="dot" style="background:${PLACE_COLOR.load}"></span>Load spot here`, fn: () => createPlace("load", w, defaultHeading(w)) });
  items.push({ html: `<span class="dot" style="background:${PLACE_COLOR.dump}"></span>Dump spot here`, fn: () => createPlace("dump", w, defaultHeading(w)) });
  items.push({ html: `<span class="dot" style="background:${PLACE_COLOR.park}"></span>Park place here`, fn: () => createPlace("park", w, defaultHeading(w)) });
  items.push("-", { text: "Start a road here", fn: () => { setTool("road"); ui.roadPts = [snapPoint(w)]; setHint(); } });
  openMenu(x, y, items);
}
function machineActions(m) {
  const a = [];
  if (m.kind === "loader") {
    a.push({ text: "Dig here… (pick the spot)", fn: () => { ui.digLoader = m.name; setTool("dig"); } });
    const j = jobOfLoader(m.name); if (j) a.push({ text: `Open ${j.name}`, fn: () => { setTab("jobs"); } });
  }
  if (isTruck(m)) {
    const j = jobOfTruck(m.name);
    for (const jb of S.jobs) if (jb !== j) a.push({ text: `Add to ${jb.name}`, fn: () => api("job.set", { id: jb.id, addTruck: m.name }) });
    if (j) a.push({ text: `Take off ${j.name}`, fn: () => api("job.set", { id: j.id, removeTruck: m.name }) });
    if (m.run && m.run.st === "loading") a.push({ text: "Send on (it is loaded)", fn: () => api("truck.send", { name: m.name }) });
    for (const p of S.places.filter((p) => p.kind === "park")) a.push({ text: `Park at ${p.name}`, fn: () => api("truck.park", { name: m.name, place: p.id }) });
  }
  if (m.kind !== "person") {
    a.push({ text: m.rec ? "Stop recording: make it a road" : "Record a road as it drives", fn: () => api(m.rec ? "record.stop" : "record.start", { name: m.name, oneLane: ui.oneLane }).then((r) => r.ok && m.rec && toast("Road recorded")) });
    if (m.run && m.run.st !== "idle" || jobOfLoader(m.name)) a.push({ text: "Stop it", fn: () => api("machine.stop", { name: m.name }) });
  }
  a.push({ text: "Centre the map on it", fn: () => centerOn(m.x, m.z) });
  return a;
}

// ======================================================================================================== side panel
document.querySelectorAll(".tab").forEach((b) => (b.onclick = () => setTab(b.dataset.tab)));
function setTab(t) { ui.tab = t; document.querySelectorAll(".tab").forEach((b) => b.classList.toggle("on", b.dataset.tab === t)); renderSide(true); }
let lastSideHtml = "", sideFrozenUntil = 0;
// while a field or list in the panel is in use, live updates would wipe it: hold them until it is done with
const editing = (el) => el.matches && el.matches("input[type=text], input[type=number], input:not([type]), select");
$("pane").addEventListener("focusin", (e) => { if (editing(e.target)) sideFrozenUntil = Infinity; });
$("pane").addEventListener("focusout", (e) => { if (editing(e.target)) sideFrozenUntil = performance.now() + 300; });
$("pane").addEventListener("change", (e) => { if (editing(e.target)) { sideFrozenUntil = 0; setTimeout(()FBPAGE",
    R"FBPAGE() => e.target.blur(), 0); } }, true);
function renderSide(force) {
  $("nFleet").textContent = S.machines.filter((m) => m.kind !== "person").length || "";
  $("nJobs").textContent = S.jobs.length || ""; $("nPlaces").textContent = S.places.length + S.roads.length || "";
  if (!force && performance.now() < sideFrozenUntil) return;   // the user is typing in the panel: leave it be
  const html = ui.tab === "fleet" ? fleetHtml() : ui.tab === "jobs" ? jobsHtml() : ui.tab === "places" ? placesHtml() : settingsHtml();
  if (html !== lastSideHtml || force) { const st = $("pane").scrollTop; $("pane").innerHTML = html; $("pane").scrollTop = st; lastSideHtml = html; bindSide(); }
}
function statusChip(m) {
  if (m.loaderRun) { const st = m.loaderRun.status; const cls = /not answering|not answered|stopped|cannot/.test(st) ? "wait" : "go"; return `<span class="chip ${cls}">${esc(st)}</span>`; }
  if (!m.run) return "";
  const c = runColor(m), cls = c === "#c0392b" ? "bad" : c === "#c98a12" ? "wait" : c ? "go" : "";
  return `<span class="chip ${cls}">${esc(m.run.st)}</span>`;
}
function machineRow(m) {
  const sel = ui.sel && ui.sel.type === "machine" && ui.sel.id === m.name;
  const sub = m.run ? m.run.why : m.loaderRun ? m.loaderRun.status : m.drivable ? "free" : "";
  return `<div class="row ${sel ? "sel" : ""}" data-m="${esc(m.name)}"><span class="dot" style="background:${KIND_COLOR[m.kind]}"></span>
    <div class="grow"><div class="nm">${esc(isSell(m) ? "Sell site" : nice(m.name))}</div><div class="sub">${esc(isSell(m) ? "tip ore into its hopper" : sub)}</div></div>
    <div class="right">${isSell(m) ? "" : kmh(m.v) + " km/h"}${m.kg != null && m.kg > 50 ? "<br>" + (m.kg / 1000).toFixed(1) + " t" : ""}</div></div>`;
}
function fleetHtml() {
  if (!S.machines.length) return `<div class="empty">${connected ? "No machines on this site yet." : "Waiting for the game…"}</div>`;
  let h = "";
  const sel = ui.sel && ui.sel.type === "machine" ? machine(ui.sel.id) : null;
  if (sel) h += machineCard(sel);
  const groups = [["loader", "Loaders"], ["hauler", "Haulers"], ["truck", "Trucks"], ["dozer", "Dozers"], ["excavator", "Excavators"], ["other", "Other machines"]];
  for (const [k, title] of groups) {
    const ms = S.machines.filter((m) => m.kind === k); if (!ms.length) continue;
    h += `<h3>${title}</h3>` + ms.map(machineRow).join("");
  }
  const people = S.machines.filter((m) => m.kind === "person").length;
  if (people) h += `<h3>People</h3><div class="muted" style="padding:0 8px">${people} on foot. Machines on jobs keep ${(S.settings.keepDist || 8) + 4} m from them.</div>`;
  return h;
}
function machineCard(m) {
  const j = isTruck(m) ? jobOfTruck(m.name) : jobOfLoader(m.name);
  let h = `<div class="card"><h4><span class="dot" style="background:${KIND_COLOR[m.kind]}"></span>${esc(m.name)} <span class="muted" style="font-weight:400">${m.kind}</span></h4>`;
  h += `<div class="kv"><span>Where</span><span>x ${m.x.toFixed(1)} · z ${m.z.toFixed(1)}${m.y ? " · y " + m.y.toFixed(1) : ""}</span>`;
  h += `<span>Heading</span><span>${m.h == null ? "unknown" : m.h.toFixed(0) + "°" + (m.hKnown ? "" : " (from its tracks)")}${Math.abs(m.g) > 0.5 ? " · hinge " + m.g.toFixed(0) + "°" : ""}</span>`;
  h += `<span>Speed</span><span>${kmh(m.v)} km/h</span>`;
  if (m.kg != null) h += `<span>Load</span><span>${Math.round(m.kg)} kg</span>`;
  if (m.bed != null) h += `<span>Body</span><span>${m.bed.toFixed(0)}° tipped</span>`;
  if (j) h += `<span>Job</span><span><a href="#" data-gojob="${j.id}">${esc(j.name)}</a>${j.active ? (j.paused ? " · paused" : " · running") : " · stopped"}</span>`;
  if (m.run) h += `<span>Now</span><span>${statusChip(m)} ${esc(m.run.why)}</span><span>Loads</span><span>${m.run.loads}${m.run.cycle ? " · last round " + fmtT(m.run.cycle) : ""}</span>`;
  if (m.loaderRun) h += `<span>Loader</span><span>${esc(m.loaderRun.status)}</span>`;
  if (!m.drivable && m.kind !== "person") h += `<span></span><span class="muted">The board shows this machine but cannot drive it (its controls are not mapped for this game build).</span>`;
  h += `</div><div class="btns">`;
  for (const [i, a] of machineActions(m).entries()) h += `<button class="btn sm" data-act="${i}">${esc(a.text)}</button>`;
  h += `<button class="btn sm" data-lab="1">${ui.lab === m.name ? "Close the controls lab" : "Controls lab"}</button></div>`;
  if (ui.lab === m.name) h += labHtml(m);
  return h + `</div>`;
}
const labSeen = {};
function labHtml(m) {
  if (!m.ctl) return `<div class="muted" style="margin-top:8px">Reading its control inputs…</div>`;
  const names = ["drive", "steer", "lift", "tilt", "brake", "park"];
  let h = `<div class="muted" style="margin-top:8px"><b>Test the board's driving</b> (2 s, then the brakes; the log says what changed). Get out of it first, and keep 10 m clear.</div>
    <div class="btns">${[["creep", "Creep forward"], ["back", "Back up"], ["left", "Steer left"], ["right", "Steer right"]].concat(m.kind === "hauler" || m.kind === "truck" ? [["tip", "Tip body"], ["lower", "Lower body"]] : []).map(([w, t]) => `<button class="btn sm" data-test="${w}">${t}</button>`).join("")}</div>
    <div class="muted" style="margin-top:8px">Its control inputs as the game holds them, live. Drive it yourself and see which line moves: tip the body and note the line that changes, then set <b>hauler tip input</b> in mod_configs\\fleet_board.ini.</div><div class="lab">`;
  const seen = labSeen[m.name] || (labSeen[m.name] = m.ctl.map(() => ({ lo: Infinity, hi: -Infinity })));
  m.ctl.forEach((v, i) => {
    const s = seen[i] || (seen[i] = { lo: Infinity, hi: -Infinity }); s.lo = Math.min(s.lo, v); s.hi = Math.max(s.hi, v);
    const moved = s.hi - s.lo > 0.05, x = Math.max(-1, Math.min(1, v));
    h += `<span class="${moved ? "hot" : ""}">+${(i * 4).toString(16).toUpperCase().padStart(2, "0")}</span><span class="bar"><i style="left:${50 + Math.min(0, x) * 50}%;width:${Math.abs(x) * 50}%"></i></span><span>${v.toFixed(2)} ${names[i] ? "<span class='muted'>" + names[i] + "</span>" : ""}</span>`;
  });
  return h + `</div>`;
}
function placeOptions(kind, cur) {
  const ps = S.places.filter((p) => p.kind === kind);
  return `<option value="0">${ps.length ? "— pick —" : "none yet"}</option>` + ps.map((p) => `<option value="${p.id}" ${p.id === cur ? "selected" : ""}>${esc(p.name)}</option>`).join("");
}
function jobsHtml() {
  let h = `<div class="btns" style="margin:2px 0 6px"><button class="btn pri" data-newjob="1">+ New job</button>`;
  const loaders = S.machines.filter((m) => m.kind === "loader");
  if (loaders.length) h += `<button class="btn" data-digtool="1">Dig here…</button>`;
  h += `</div>`;
  if (!S.jobs.length) return h + `<div class="empty">No jobs yet.<br><br>Quickest start: <b>Dig here</b> (D), drag on the map towards the pile.<br>The board makes the job and a load spot beside the dig.<br>Then add a <b>Dump spot</b> (U) and trucks.</div>`;
  const trucks = S.machines.filter(isTruck);
  for (const j of S.jobs) {
    const run = j.active && !j.paused;
    h += `<div class="card ${run ? "active" : ""}" data-job="${j.id}"><h4><input value="${esc(j.name)}" data-jname="${j.id}" aria-label="job name"><span class="chip ${run ? "go" : j.paused ? "wait" : ""}">${run ? "running" : j.paused ? "paused" : "stopped"}</span></h4>`;
    h += `<div class="kv"><span>Loader</span><span class="field"><select data-jf="loader"><option value="">none (load by hand)</option>${loaders.map((m) => `<option ${m.name === j.loader ? "selected" : ""}>${esc(m.name)}</option>`).join("")}</select></span>`;
    for (const [f, label] of [["dig", "Dig"], ["load", "Load spot"], ["dump", "Dump spot"]]) {
      if (f === "dig" && !j.loader) continue;
      h += `<span><span class="sw" style="background:${PLACE_COLOR[f]}"></span> ${label}</span><span class="field"><select data-jf="${f}">${placeOptions(f, j[f])}</select><button class="btn pick" title="Pick on the map" data-pick="${f}">&#x2316;</button></span>`;
    }
    h += `<span>Buckets</span><span class="field"><input type="number" min="1" max="20" value="${j.buckets}" data-jf="buckets" style="width:64px"> <span class="muted">per truck</span></span>`;
    h += `</div><div class="muted" style="margin:6px 0 4px">Trucks</div><div class="btns" style="margin-top:0">`;
    for (const t of j.trucks) { const m = machine(t); h += `<span class="chip ${m && m.run ? (runColor(m) === "#c0392b" ? "bad" : runColor(m) === "#c98a12" ? "wait" : runColor(m) ? "go" : "") : "bad"}" title="${esc(m && m.run ? m.run.why : "not on the site")}"><span class="dot" style="width:9px;height:9px;background:${KIND_COLOR.hauler}"></span>${esc(t)} · ${esc(m && m.run ? m.run.st : "missing")}${m && m.run && m.run.st === "loading" ? ` <a href="#" data-send="${esc(t)}" title="Send it on">send</a>` : ""}<span class="x" data-rm="${esc(t)}" title="Take it off the job">&times;</span></span>`; }
    const free = trucks.filter((m) => !j.trucks.includes(m.name));
    h += `<select data-addtruck="1" style="max-width:150px"><option value="">+ add a truck…</option>${free.map((m) => `<option>${esc(m.name)}${jobOfTruck(m.name) ? " (from " + esc(jobOfTruck(m.name).name) + ")" : ""}</option>`).join("")}</select><button class="btn pick" title="Click a truck on the map" data-pick="truck">&#x2316;</button></div>`;
    if (j.loader) h += `<div class="loaderline"><b>${esc(j.loader)}:</b> ${esc(j.loaderStatus)}</div>`;
    else if (j.trucks.length) h += `<div class="loaderline">No loader: load each truck yourself, then press <b>send</b> on it.</div>`;
    const missing = [!j.load && "a load spot", !j.dump && "a dump spot", j.loader && !j.dig && "a dig place", !j.trucks.length && !j.loader && "a truck"].filter(Boolean);
    h += `<div class="stat"><div><b>${j.loads}</b>loads</div><div><b>${j.trucks.length}</b>trucks</div><div><b>${j.buckets}</b>buckets each</div></div>`;
    h += `<div class="btns">`;
    if (!j.active) h += `<button class="btn go" data-jact="job.start" ${missing.length ? "disabled title='needs " + missing.join(", ") + "'" : ""}>&#x25B6; Start</button>`;
    else if (j.paused) h += `<button class="btn go" data-jact="job.resume">&#x25B6; Go on</button><button class="btn" data-jact="job.stop">&#x25A0; Stop</button>`;
    else h += `<button class="btn" data-jact="job.pause">&#x275A;&#x275A; Pause</button><button class="btn" data-jact="job.stop">&#x25A0; Stop</button>`;
    h += `<button class="btn danger sm" data-jdel="1" style="margin-left:auto">Delete</button></div>`;
    if (missing.length && !j.active) h += `<div class="muted" style="margin-top:6px">Needs ${missing.join(", ")} before it can start.</div>`;
    h += `</div>`;
  }
  return h;
}
function placesHtml() {
  let h = "";
  const sel = ui.sel;
  if (sel && sel.type === "place") { const p = placeById(sel.id); if (p) h += placeCard(p); }
  if (sel && sel.type === "road") { const r = S.roads.find((x) => x.id === sel.id); if (r) h += roadCard(r); }
  h += `<h3>Places</h3>`;
  if (!S.places.length) h += `<div class="muted" style="padding:0 8px">None yet: use the tools at the top, or right-click the map.</div>`;
  for (const p of S.places) h += `<div class="row ${sel && sel.type === "place" && sel.id === p.id ? "sel" : ""}" data-p="${p.id}"><span class="dot" style="background:${PLACE_COLOR[p.kind]}"></span><div class="grow"><div class="nm">${esc(p.name)}</div><div class="sub">${p.kind} · x ${p.x.toFixed(0)} z ${p.z.toFixed(0)} · ${p.h.toFixed(0)}°</div></div></div>`;
  h += `<h3>Roads</h3>`;
  if (!S.roads.length) h += `<div class="muted" style="padding:0 8px">No roads: trucks drive straight across. Draw roads (R) or record one by driving it (right-click a machine). Mark narrow ones <b>one lane</b>: trucks then take turns on them and wait at the ends.</div>`;
  for (const r of S.roads) { let len = 0; for (let i = 1; i < r.pts.length; i++) len += Math.hypot(r.pts[i][0] - r.pts[i - 1][0], r.pts[i][1] - r.pts[i - 1][1]);
    h += `<div class="row ${sel && sel.type === "road" && sel.id === r.id ? "sel" : ""}" data-r="${r.id}"><span class="dot" style="background:${r.oneLane ? "#c98a12" : "#d8cfbd"}"></span><div class="grow"><div class="nm">${esc(r.name)}</div><div class="sub">${r.oneLane ? "one lane" : "two lanes"} · ${len.toFixed(0)} m</div></div></div>`; }
  return h;
}
function placeCard(p) {
  const users = S.jobs.filter((j) => j.dig === p.id || j.load === p.id || j.dump === p.id);
  let h = `<div class="card"><h4><span class="dot" style="background:${PLACE_COLOR[p.kind]}"></span><input value="${esc(p.name)}" data-pname="${p.id}"></h4><div class="kv">`;
  h += `<span>Kind</span><span>${{ dig: "dig place: the loader digs here, facing the pile", load: "load spot: trucks stand here to be loaded", dump: "dump spot: trucks tip here", park: "park place" }[p.kind]}</span>`;
  h += `<span>Where</span><span>x ${p.x.toFixed(1)} · z ${p.z.toFixed(1)}</span><span>Facing</span><span class="field"><input type="number" step="5" value="${p.h.toFixed(0)}" data-ph="${p.id}" style="width:70px">°</span>`;
  if (p.kind === "dig") h += `<span>Cut to</span><span class="field"><input type="number" step="0.1" placeholder="ground" value="${p.grade ?? ""}" data-pgrade="${p.id}" style="width:90px"> <span class="muted">m (y); empty: the ground there</span></span>`;
  h += `<span>Used by</span><span>${users.length ? users.map((j) => esc(j.name)).join(", ") : "<span class='muted'>no job</span>"}</span></div>`;
  h += `<div class="muted">Drag it on the map to move it, drag its round handle to turn it (Shift: 15° steps).</div><div class="btns"><button class="btn sm" data-center="1">Show on the map</button><button class="btn danger sm" data-del="1">Delete</button></div></div>`;
  return h;
}
function roadCard(r) {
  let h = `<div class="card"><h4><span class="dot" style="background:${r.oneLane ? "#c98a12" : "#d8cfbd"}"></span><input value="${esc(r.name)}" data-rname="${r.id}"></h4>`;
  h += `<div class="kv"><span>Lanes</span><span class="field"><label><input type="radio" name="lanes" data-lanes="1" ${r.oneLane ? "checked" : ""}> one lane</label>&nbsp; <label><input type="radio" name="lanes" data-lanes="2" ${r.oneLane ? "" : "checked"}> two</label></span><span>Points</span><span>${r.pts.length}</span></div>`;
  h += `<div class="muted">${r.oneLane ? "One lane: trucks going one way take it in turns with those coming the other way, and wait " + (S.settings.holdDist || 12) + " m before it." : "Two lanes: trucks keep right and pass each other."} Drag its points to reshape it; a point dropped on another road's point joins them.</div>`;
  h += `<div class="btns"><button class="btn danger sm" data-del="1">Delete</button></div></div>`;
  return h;
}
function settingsHtml() {
  const s = S.settings || {};
  const num = (k, label, unit, step = 1) => `<span>${label}</span><span class="field"><input typ)FBPAGE",
    R"FBPAGE(e="number" step="${step}" value="${s[k] ?? ""}" data-set="${k}" style="width:80px"> <span class="muted">${unit}</span></span>`;
  let h = `<h3>Driving</h3><div class="kv" style="grid-template-columns:150px 1fr">`;
  h += num("maxSpeed", "Top speed", "km/h") + num("laneSpeed", "On one-lane roads", "km/h") + num("keepDist", "Gap to keep", "m") + num("holdDist", "Wait before one-lane", "m") + num("waitDist", "Queue before a busy spot", "m") + num("laneOffset", "Keep right by", "m", 0.1);
  h += `</div><h3>Tipping</h3><div class="kv" style="grid-template-columns:150px 1fr">` + num("tipDeg", "Tipped at", "°") + num("tipSeconds", "Tip time (no angle known)", "s") + `</div>`;
  h += `<div class="kv" style="grid-template-columns:150px 1fr"><span>When you get in</span><span><label><input type="checkbox" data-set="driveWhileSeated" ${s.driveWhileSeated ? "checked" : ""}> keep driving it</label></span></div>`;
  h += `<h3>Map</h3><div class="kv" style="grid-template-columns:150px 1fr"><span>East–west</span><span><label><input type="checkbox" data-flip="1" ${ui.flip ? "checked" : ""}> flip it</label></span><span>Labels</span><span><label><input type="checkbox" data-labels="1" ${ui.labels ? "checked" : ""}> names on the map</label></span></div>`;
  h += `<div class="muted">North is up. The map is read live from the game; the card at its top right switches what it shows.</div>`;
  h += `<h3>Plan</h3><div class="muted">Places, roads, jobs and these settings are kept in <code>mods\\fleet_board\\plan.json</code> and come back when the game starts.</div>`;
  h += `<div class="btns"><a class="btn" href="/api/plan" download="fleet_plan.json">Save a copy…</a><label class="btn">Load a plan…<input type="file" accept=".json" data-import="1" hidden></label><button class="btn danger" data-clear="1">Clear the plan</button></div>`;
  h += `<h3>About</h3><div class="muted">Fleet Board for Dirt Town · the page talks to the game at ${esc(location.host)} · <a href="#" data-help="1">How it works</a></div>`;
  return h;
}
function bindSide() {
  const P = $("pane");
  P.querySelectorAll("[data-m]").forEach((el) => (el.onclick = () => { select({ type: "machine", id: el.dataset.m }); const m = machine(el.dataset.m); if (m) centerOn(m.x, m.z); }));
  P.querySelectorAll("[data-p]").forEach((el) => (el.onclick = () => { const p = placeById(+el.dataset.p); select({ type: "place", id: p.id }); centerOn(p.x, p.z); }));
  P.querySelectorAll("[data-r]").forEach((el) => (el.onclick = () => { const r = S.roads.find((x) => x.id === +el.dataset.r); select({ type: "road", id: r.id }); const q = r.pts[Math.floor(r.pts.length / 2)]; centerOn(q[0], q[1]); }));
  P.querySelectorAll("[data-act]").forEach((el) => (el.onclick = () => { const m = machine(ui.sel.id); machineActions(m)[+el.dataset.act].fn(); }));
  P.querySelectorAll("[data-lab]").forEach((el) => (el.onclick = () => { ui.lab = ui.lab === ui.sel.id ? null : ui.sel.id; api("lab.watch", { name: ui.lab || "" }); renderSide(true); }));
  P.querySelectorAll("[data-test]").forEach((el) => (el.onclick = () => api("machine.test", { name: ui.sel.id, what: el.dataset.test }).then((r) => r.ok && toast("Testing… watch the log"))));
  P.querySelectorAll("[data-gojob]").forEach((el) => (el.onclick = (e) => { e.preventDefault(); setTab("jobs"); }));
  P.querySelectorAll("[data-newjob]").forEach((el) => (el.onclick = () => api("job.set", {})));
  P.querySelectorAll("[data-digtool]").forEach((el) => (el.onclick = (e) => { ui.digLoader = null; const r = el.getBoundingClientRect(); const ls = S.machines.filter((m) => m.kind === "loader"); if (ls.length === 1) { ui.digLoader = ls[0].name; setTool("dig"); } else pickLoaderThen(r.left, r.bottom + 4, () => {}); }));
  P.querySelectorAll(".card[data-job]").forEach((card) => {
    const id = +card.dataset.job;
    card.querySelectorAll("[data-jname]").forEach((el) => (el.onchange = () => api("job.set", { id, name: el.value })));
    card.querySelectorAll("[data-jf]").forEach((el) => (el.onchange = () => { const f = el.dataset.jf; api("job.set", { id, [f]: f === "loader" ? el.value : +el.value }); }));
    card.querySelectorAll("[data-pick]").forEach((el) => (el.onclick = () => startPick(id, el.dataset.pick)));
    card.querySelectorAll("[data-addtruck]").forEach((el) => (el.onchange = () => { if (el.value) api("job.set", { id, addTruck: el.value.replace(/ \(from .*\)$/, "") }); }));
    card.querySelectorAll("[data-rm]").forEach((el) => (el.onclick = () => api("job.set", { id, removeTruck: el.dataset.rm })));
    card.querySelectorAll("[data-send]").forEach((el) => (el.onclick = (e) => { e.preventDefault(); api("truck.send", { name: el.dataset.send }); }));
    card.querySelectorAll("[data-jact]").forEach((el) => (el.onclick = () => api(el.dataset.jact, { id })));
    card.querySelectorAll("[data-jdel]").forEach((el) => (el.onclick = () => { if (confirm("Delete this job? Its trucks stop; its places stay.")) api("job.del", { id }); }));
  });
  P.querySelectorAll("[data-pname]").forEach((el) => (el.onchange = () => api("place.set", { id: +el.dataset.pname, name: el.value })));
  P.querySelectorAll("[data-ph]").forEach((el) => (el.onchange = () => api("place.set", { id: +el.dataset.ph, h: +el.value })));
  P.querySelectorAll("[data-pgrade]").forEach((el) => (el.onchange = () => api("place.set", { id: +el.dataset.pgrade, grade: el.value === "" ? null : +el.value })));
  P.querySelectorAll("[data-rname]").forEach((el) => (el.onchange = () => api("road.set", { id: +el.dataset.rname, name: el.value })));
  P.querySelectorAll("[data-lanes]").forEach((el) => (el.onchange = () => api("road.set", { id: ui.sel.id, oneLane: el.dataset.lanes === "1" })));
  P.querySelectorAll("[data-del]").forEach((el) => (el.onclick = deleteSelected));
  P.querySelectorAll("[data-center]").forEach((el) => (el.onclick = () => { const p = placeById(ui.sel.id); centerOn(p.x, p.z); }));
  P.querySelectorAll("[data-set]").forEach((el) => (el.onchange = () => api("settings.set", { settings: { [el.dataset.set]: el.type === "checkbox" ? el.checked : +el.value } })));
  P.querySelectorAll("[data-flip]").forEach((el) => (el.onchange = () => { ui.flip = el.checked; localStorage.fbFlip = ui.flip ? "1" : "0"; }));
  P.querySelectorAll("[data-labels]").forEach((el) => (el.onchange = () => { ui.labels = el.checked; localStorage.fbLabels = ui.labels ? "1" : "0"; }));
  P.querySelectorAll("[data-help]").forEach((el) => (el.onclick = (e) => { e.preventDefault(); openHelp(); }));
  P.querySelectorAll("[data-clear]").forEach((el) => (el.onclick = () => { if (confirm("Clear every place, road and job? (Save a copy first if you may want it back.)")) api("plan.clear"); }));
  P.querySelectorAll("[data-import]").forEach((el) => (el.onchange = async () => {
    const f = el.files[0]; if (!f) return;
    const r = await (await fetch("/api/plan", { method: "POST", headers: { "X-Fleet-Board": "1" }, body: await f.text() })).json();
    toast(r.ok ? "Plan loaded" : "Could not load it: " + r.error, !r.ok); needFull = true; view.fitted = false;
  }));
}
let logShown = -1;
function renderLog(force) {
  const L = S.log || []; if (!L.length) return;
  const last = L[L.length - 1]; $("logLast").textContent = last.text;
  if (!ui.logOpen || (!force && S.logSeq === logShown)) return;
  logShown = S.logSeq;
  const el = $("logLines"), atBottom = el.scrollTop + el.clientHeight >= el.scrollHeight - 4;
  el.innerHTML = L.slice(-120).map((l) => `<div class="ln l${l.level}"><span class="t">${fmtT(l.t)}</span>${esc(l.text)}</div>`).join("");
  if (atBottom || force) el.scrollTop = el.scrollHeight;
}

// ======================================================================================================== help
function openHelp() {
  $("modalBox").innerHTML = `<h2>Fleet Board</h2>
  <p>A live map of the site. Tell the loader where to dig, where trucks load and tip, and which trucks run the job. The board drives the trucks; <b>Steady Loader</b> drives the loader.</p>
  <ol>
    <li><b>Dig here</b> (D): drag from where the bucket should meet the pile, towards the pile. The board makes a job for that loader and a load spot beside the dig (move it if you like).</li>
    <li><b>Dump spot</b> (U): press where a truck's front should stop to tip, drag the way it drives in. The load goes out behind it.</li>
    <li>In <b>Jobs</b>, add trucks (or right-click a truck on the map) and press <b>Start</b>.</li>
    <li>Optional: draw <b>roads</b> (R) or record one by driving it. Narrow roads should be <b>one lane</b>: trucks take turns on them, waiting where the road ends or widens. Without roads, trucks drive straight across.</li>
  </ol>
  <p><b>Safety:</b> machines on jobs stop for people and for anything in their way. Getting into a machine takes it back from the board until you get out. <b>STOP ALL</b> (Shift+Esc) stops every job and brakes everything the board drives.</p>
  <p class="muted">Keys: V select · D dig · L load · U dump · P park · R road (O: one/two lanes) · Del delete · F follow · T trails · 0 show all · Space+drag or drag to pan · wheel to zoom · right-click for more.</p>
  <div class="btns"><button class="btn pri" onclick="closeModal()">Got it</button></div>`;
  $("modal").classList.add("show");
}
function closeModal() { $("modal").classList.remove("show"); }
$("modal").onclick = (e) => { if (e.target === $("modal")) closeModal(); };
if (!localStorage.fbSeenHelp) { localStorage.fbSeenHelp = "1"; setTimeout(openHelp, 400); }
setTool("select"); renderSide(true);
</script>
</body>
</html>
)FBPAGE",
};
const char* BuiltInPage() {
    static std::string page;
    if (page.empty()) for (const char* p : kParts) page += p;
    return page.c_str();
}
}  // namespace fb
