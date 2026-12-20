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
<script id="themeBoot">
// light or dark: what Settings > Look says (localStorage.fbTheme), else what the computer is set to. Here at the top, so that the page never flashes in the other one
const themeDark = matchMedia("(prefers-color-scheme: dark)"), themePick = () => localStorage.fbTheme || "auto";
// /?strip=1 (or #strip): only the haul line, dark, for a small window laid over the top of the game
const STRIP_ONLY = /[?&]strip=1\b/.test(location.search) || location.hash === "#strip"; if (STRIP_ONLY) document.documentElement.classList.add("strip-only");
function setTheme(t) { if (t) { if (t === "auto") delete localStorage.fbTheme; else localStorage.fbTheme = t; } document.documentElement.dataset.theme = STRIP_ONLY ? "dark" : /^(light|dark)$/.test(themePick()) ? themePick() : themeDark.matches ? "dark" : "light"; }
themeDark.addEventListener("change", () => setTheme()); addEventListener("storage", (e) => { if (e.key === "fbTheme") setTheme(); }); setTheme();
</script>
<style>
/* Fleet Board's look (06-build-plan.md). Neutral greys, one blue accent, light and dark. Colour on screen means a machine's
   state or an alert. Panels are docked and split by 1 px rules; only what floats over the map has a shadow.
   Backgrounds --paper window, map paper · --panel docked panels · --surface fields, buttons · --surface2 hover, inset · --press pressed · --float over the map · --bar app and status bars
   Text       --ink value · --ink2 label · --ink3 caption (4.5:1 or better on the backgrounds above)
   Lines      --rule between panels · --rule2 field and button borders
   Meaning    --ok --warn --bad (dots, edges) · --*-ink (words) · --*-soft (backgrounds) · --*-line (borders on soft) · --bad-fill (STOP ALL)
   Accent     --accent (selected, focus, active tool, primary button) · --accent-soft · --accent-line
   States     --st-move --st-work --st-wait --st-stuck --st-idle (machines only), --st-on (glyph on a state colour)
   No transitions inside the tree, the inspector or the dock: they are redrawn four times a second. */
:root {
  color-scheme: light;
  --paper: #eceeef; --paper2: #e9ebed; --panel: #f5f6f7; --surface: #ffffff; --surface2: #e9ebed; --press: #dcdfe3; --float: rgba(255,255,255,.97); --bar: #e2e4e7; --veil: rgba(20,24,30,.32);
  --ink: #1c1e22; --ink2: #474c54; --ink3: #626871; --on-ink: #fff; --on-accent: #fff; --link: #0b5fb5;
  --rule: #d8dbdf; --rule2: #b4b9c0;
  --accent: #0b6bcb; --accent-hover: #095aab; --accent-soft: #dcebfa; --accent2: var(--accent-soft); --accent-line: #8fbdea; --focus: #0b6bcb;
  --ok: #008a6e; --ok-ink: #00664f; --ok-soft: #dcf1ec; --ok-line: #9fd5c7; --ok-fill: #007a61; --ok-fill2: #00664f;
  --warn: #c98500; --warn-ink: #6f4a00; --warn-soft: #fbf0d6; --warn-line: #e7cf94;
  --bad: #d92b39; --bad-ink: #a81623; --bad-soft: #fbe3e5; --bad-line: #efb1b7; --bad-fill: #c81e2c; --bad-fill2: #a81623;
  --st-move: #257de0; --st-work: #008a6e; --st-wait: #c98500; --st-stuck: #d92b39; --st-idle: #afb3b9; --st-on: #ffffff;
  --dig: #8a5a2b; --load: #2f6fb3; --dump: #c4601c; --fill: #96691f; --park: #5d626a; --ore: #7d4bb3; --way: #c2306f; --keepout: #c62828;
  --map: #eceeef; --map-grid: rgba(28,30,34,.07); --map-grid2: rgba(28,30,34,.14);
  --idle: #afb3b9; --edge: rgba(0,0,0,.22); --scroll: #b4b9c0;
  --fs-xs: 11px; --fs-s: 12px; --fs-m: 13px; --fs-l: 15px; --fs-xl: 20px;
  --sp1: 4px; --sp2: 8px; --sp3: 12px; --sp4: 16px; --sp5: 24px;
  --r-s: 3px; --r-m: 4px; --r-l: 6px; --r-full: 99px;
  --h-ctl: 24px; --h-row: 24px; --h-app: 32px; --h-tool: 56px; --h-status: 22px; --w-browser: 248px; --w-insp: 320px; --h-dock: 112px;
  --shadow-s: 0 1px 2px rgba(20,24,30,.10); --shadow: 0 1px 2px rgba(20,24,30,.10), 0 4px 12px rgba(20,24,30,.12); --shadow-l: 0 2px 6px rgba(20,24,30,.12), 0 12px 32px rgba(20,24,30,.20);
  --ease: .1s ease-out;
  --k1: #257de0; --k2: #e0732f; --k3: #00a383; --k4: #d69a00; --k5: #c8578c; --k6: #5d626a;
  font-family: "Segoe UI", system-ui, -apple-system, Roboto, "Helvetica Neue", sans-serif; font-size: 12px; line-height: 16px; color: var(--ink);
}
:root[data-theme=dark] {
  color-scheme: dark;
  --paper: #1b1c1e; --paper2: #36383d; --panel: #26272b; --surface: #2e3034; --surface2: #36383d; --press: #42454b; --float: rgba(38,39,43,.97); --bar: #202124; --veil: rgba(0,0,0,.55);
  --ink: #e7e8ea; --ink2: #b7bac0; --ink3: #979ba3; --on-ink: #1b1c1e; --link: #7db4f5;
  --rule: #3a3c41; --rule2: #54575e;
  --accent: #2870cf; --accent-hover: #3a82e0; --accent-soft: #1f3350; --accent-line: #3b659b; --focus: #6aa9f5;
  --ok: #09aa9f; --ok-ink: #5fd4c9; --ok-soft: #173533; --ok-line: #24605b; --ok-fill: #0a8078; --ok-fill2: #086a63;
  --warn: #c69609; --warn-ink: #ecc763; --warn-soft: #3a3013; --warn-line: #6b5717;
  --bad: #f16b7d; --bad-ink: #f79aa6; --bad-soft: #43222a; --bad-line: #7a3a45; --bad-fill: #c9303f; --bad-fill2: #a82431;
  --st-move: #3589fc; --st-work: #09aa9f; --st-wait: #c69609; --st-stuck: #f16b7d; --st-idle: #666b73; --st-on: #111214;
  --dig: #c08a55; --load: #6aa5e6; --dump: #e68a4a; --fill: #c9984f; --park: #9a9fa7; --ore: #a985dc; --way: #e36a9d; --keepout: #ef6b6b;
  --map: #1b1c1e; --map-grid: rgba(231,232,234,.06); --map-grid2: rgba(231,232,234,.12);
  --idle: #666b73; --edge: rgba(255,255,255,.22); --scroll: #54575e;
  --shadow-s: 0 1px 2px rgba(0,0,0,.4); --shadow: 0 1px 2px rgba(0,0,0,.4), 0 4px 12px rgba(0,0,0,.4); --shadow-l: 0 2px 6px rgba(0,0,0,.45), 0 12px 32px rgba(0,0,0,.55);
  --k1: #3589fc; --k2: #e68a4a; --k3: #09aa9f; --k4: #c69609; --k5: #e36a9d; --k6: #9a9fa7;
}
/* ---- base */
* { box-sizing: border-box; scrollbar-width: thin; scrollbar-color: var(--scroll) transparent; }
html, body { margin: 0; height: 100%; overflow: hidden; background: var(--paper); }
button, input, select, textarea { font: inherit; color: inherit; }
button { cursor: pointer; }
a { color: var(--link); text-underline-offset: 2px; }
code { font-family: ui-monospace, "Cascadia Mono", Consolas, monospace; font-size: .93em; overflow-wrap: anywhere; }
kbd { font: inherit; font-size: 10px; line-height: 12px; color: var(--ink3); border: 1px solid var(--rule2); border-radius: 2px; padding: 0 3px; white-space: nowrap; }
input[type=checkbox] { accent-color: var(--accent); cursor: pointer; }
:where(button, a, input, select, textarea, summary, label, [tabindex]):focus-visible { outline: 2px solid var(--focus); outline-offset: 1px; }
@media (prefers-reduced-motion: reduce) { *, ::before, ::after { transition: none !important; animation: none !important; scroll-behavior: auto !important; } }
.sr, .vh { position: absolute; width: 1px; height: 1px; overflow: hidden; clip-path: inset(50%); white-space: nowrap; }
svg.ic { width: 16px; height: 16px; flex: none; fill: none; stroke: currentColor; stroke-width: 1.5; stroke-linecap: round; stroke-linejoin: round; }
.num, .kv, .tiles, #statusbar, #coords, #scale { font-variant-numeric: tabular-nums; }

/* ---- the skeleton */
#app { display: grid; height: 100%; grid-template-columns: var(--w-browser) minmax(0, 1fr) var(--w-insp); grid-template-rows: var(--h-app) var(--h-tool) minmax(0, 1fr) auto var(--h-status);
  grid-template-areas: "app app app" "tool tool tool" "browser canvas insp" "browser dock insp" "status status status"; }
#side { display: contents; }
.panel { background: var(--panel); display: flex; flex-direction: column; min-height: 0; min-width: 0; }
.phead { height: 28px; flex: none; display: flex; align-items: center; gap: 6px; padding: 0 var(--sp2) 0 var(--sp3); font-size: var(--fs-xs); font-weight: 600; letter-spacing: .06em; text-transform: uppercase; color: var(--ink2); border-bottom: 1px solid var(--rule); white-space: nowrap; }
.phead .grow { flex: 1; min-width: 0; overflow: hidden; text-overflow: ellipsis; }
.pbody { flex: 1; overflow: auto; min-height: 0; overscroll-behavior: contain; }

/* ---- icon buttons (app bar, map controls, dock) */
.ibtn { height: var(--h-ctl); min-width: var(--h-ctl); display: inline-flex; align-items: center; justify-content: center; gap: 5px; padding: 0 5px; border: 1px solid transparent; background: none; border-radius: var(--r-m); color: var(--ink2); transition: background var(--ease), color var(--ease); }
.ibtn:hover { background: var(--surface2); color: var(--ink); } .ibtn:active { background: var(--press); }
.ibtn.on { background: var(--accent-soft); color: var(--ink); border-color: var(--accent-line); }
.ibtn:disabled { opacity: .4; cursor: default; background: none; }

/* ---- application bar */
#top { grid-area: app; display: flex; align-items: center; gap: var(--sp2); padding: 0 var(--sp2) 0 var(--sp3); background: var(--bar); border-bottom: 1px solid var(--rule); min-width: 0; }
#brand { display: flex; align-items: center; gap: 8px; min-width: 0; white-space: nowrap; }
#brand b { font-weight: 600; font-size: var(--fs-m); display: flex; align-items: center; gap: 6px; }
#brand b::before { content: ""; width: 10px; height: 10px; background: var(--accent); border-radius: 2px; }
#sitetime { color: var(--ink2); padding-left: var(--sp2); border-left: 1px solid var(--rule2); overflow: hidden; text-overflow: ellipsis; }
#topright { margin-left: auto; display: flex; align-items: center; gap: 4px; flex: none; }
#status { display: inline-flex; align-items: center; gap: 6px; color: var(--ink2); white-space: nowrap; margin-right: 6px; }
.conn { width: 7px; height: 7px; border-radius: 50%; background: var(--ink3); display: inline-block; flex: none; }
.conn.on { background: var(--ok); } .conn.off { background: var(--bad); } .conn.late { background: var(--warn); }
#people { display: none; } #people.show { display: inline-flex; } #people .dot { width: 6px; height: 6px; border-radius: 50%; background: var(--ok); border: 0; } #people.watch .dot { background: var(--warn); }
#alertBtn .n, #alertText b { font-weight: 600; } #alertText:empty { display: none; }
#alertBtn.bad, #alertBtn.wait { color: var(--ink); }
#alertText b { display: inline-block; min-width: 16px; padding: 0 5px; border-radius: var(--r-full); background: var(--bad-fill); color: #fff; font-size: var(--fs-xs); line-height: 15px; text-align: center; }
#alertBtn.wait #alertText b { background: var(--warn); color: #1c1e22; }
#alertText .w { margin-left: 4px; }
#alertBtn.new { animation: alnew .7s ease-in-out 3; } @keyframes alnew { 50% { box-shadow: 0 0 0 4px color-mix(in srgb, var(--bad) 30%, transparent); } }
#stopall { height: var(--h-ctl); padding: 0 10px; border: 0; border-radius: var(--r-m); background: var(--bad-fill); color: #fff; font-weight: 700; letter-spacing: .04em; font-size: var(--fs-xs); display: inline-flex; align-items: center; gap: 6px; white-space: nowrap; margin-left: 4px; }
#stopall i { width: 8px; height: 8px; background: #fff; border-radius: 1px; flex: none; }
#stopall:hover { background: var(--bad-fill2); } #stopall:active { transform: translateY(1px); }
#stopall.busy { background: var(--bad-fill2); } #stopall.done { background: var(--ok-fill); } #stopall.fail { background: var(--surface); color: var(--bad-ink); box-shadow: 0 0 0 2px var(--bad); } #stopall.fail i { background: var(--bad); }

/* ---- toolbar: workspace switch and the tool groups */
#toolbar { grid-area: tool; display: flex; align-items: stretch; background: var(--panel); border-bottom: 1px solid var(--rule); min-width: 0; }
#ws { flex: none; display: flex; flex-direction: column; justify-content: center; gap: 2px; padding: 0 var(--sp2); width: var(--w-browser); border-right: 1px solid var(--rule); }
#ws .cap, .tgroup .cap { font-size: 10px; letter-spacing: .06em; text-transform: uppercase; color: var(--ink3); line-height: 12px; }
#ws .seg { display: flex; background: var(--surface2); border-radius: var(--r-m); padding: 2px; }
#ws .seg button { flex: 1; height: 26px; border: 0; background: none; border-radius: var(--r-s); font-size: var(--fs-m); font-weight: 600; color: var(--ink2); }
#ws .seg button:hover { color: var(--ink); }
#ws .seg button[aria-selected=true] { background: var(--surface); color: var(--ink); box-shadow: var(--shadow-s); }
#tools { display: flex; align-items: stretch; flex: 1; min-width: 0; overflow-x: auto; overflow-y: hidden; scrollbar-width: none; }
.tgroup { display: flex; flex-direction: column; padding: 4px 6px 2px; border-right: 1px solid var(--rule); flex: none; }
.tgroup .tg { display: flex; gap: 1px; flex: 1; align-items: center; }
.tgroup .cap { text-align: center; }
#app[data-ws=plan] .tgroup[data-for=run], #app[data-ws=run] .tgroup[data-for=plan], #app[data-ws=settings] .tgroup:not([data-for=all]) { display: none; }
.tool { min-width: 48px; padding: 0 6px; height: 36px; display: flex; flex-direction: column; align-items: center; justify-content: center; gap: 2px; border: 1px solid transparent; background: none; border-radius: var(--r-m); color: var(--ink2); font-size: var(--fs-xs); line-height: 12px; white-space: nowrap; position: relative; text-decoration: none; }
.tool:hover { background: var(--surface2); color: var(--ink); } .tool:active { background: var(--press); }
.tool.on { background: var(--accent-soft); border-color: var(--accent-line); color: var(--ink); }
.tool:disabled { opacity: .4; cursor: default; background: none; }
.tool kbd { position: absolute; top: 1px; right: 2px; border: 0; padding: 0; font-size: 9px; line-height: 10px; }
.tool .sw { width: 14px; height: 14px; border-radius: 3px; border: 1.5px solid var(--c); color: var(--c); font-size: 9px; font-weight: 700; line-height: 11px; text-align: center; background: color-mix(in srgb, var(--c) 14%, transparent); display: inline-block; flex: none; }
.tool .sw.dia { transform: rotate(45deg) scale(.82); }
.tool .car { display: none; }
.tool input[type=file] { display: none; }
body.viewer #tools .tool:not([data-tool=select]):not([data-cmd=save]) { opacity: .35; pointer-events: none; }
.tgrp { position: relative; display: flex; }
#placeMenu { display: none; position: absolute; top: calc(100% + 6px); left: 0; z-index: 70; flex-direction: column; gap: 1px; min-width: 190px; padding: 4px; background: var(--surface); border: 1px solid var(--rule); border-radius: var(--r-l); box-shadow: var(--shadow-l); }
#placeMenu.show { display: flex; }
#placeMenu .tool { flex-direction: row; justify-content: flex-start; gap: 8px; height: 26px; padding: 0 8px; font-size: var(--fs-s); }
#placeMenu .tool kbd { position: static; margin-left: auto; }
#toolsBtn { display: none; }

/* ---- browser: the tree */
#browser { grid-area: browser; border-right: 1px solid var(--rule); }
.find { margin: 6px var(--sp2); display: flex; align-items: center; gap: 5px; height: var(--h-ctl); padding: 0 6px; background: var(--surface); border: 1px solid var(--rule2); border-radius: var(--r-m); color: var(--ink3); flex: none; }
.find:focus-within { border-color: var(--focus); box-shadow: 0 0 0 1px var(--focus); }
.)FBPAGE",
    R"FBPAGE(find input { border: 0; background: none; outline: 0; flex: 1; min-width: 0; color: var(--ink); padding: 0; height: 22px; }
.find input::placeholder { color: var(--ink3); }
#pane { padding-bottom: var(--sp2); }
.trow { height: var(--h-row); display: flex; align-items: center; gap: 5px; padding: 0 4px 0 0; color: var(--ink); white-space: nowrap; cursor: pointer; position: relative; }
.trow:hover { background: var(--surface2); }
.trow.sel, .trow[aria-current=true] { background: var(--accent-soft); box-shadow: inset 2px 0 0 var(--accent); }
.trow:focus-visible { outline: 2px solid var(--focus); outline-offset: -2px; }
.trow .tw { width: 16px; height: 16px; flex: none; border: 0; background: none; padding: 0; color: var(--ink3); display: grid; place-items: center; }
.trow .tw svg { width: 10px; height: 10px; fill: none; stroke: currentColor; stroke-width: 1.5; } .trow .tw[aria-expanded=false] svg { transform: rotate(-90deg); }
.trow .eye { width: 20px; height: 20px; flex: none; border: 0; background: none; padding: 0; color: var(--ink3); display: grid; place-items: center; border-radius: var(--r-s); opacity: .55; }
.trow:hover .eye, .trow .eye:focus-visible, .trow.off .eye { opacity: 1; }
.trow .eye:hover { background: var(--press); color: var(--ink); } .trow .eye svg { width: 14px; height: 14px; }
.trow.off > .nm, .trow.off > .mk, .trow.off > .sd, .trow.off > .q { opacity: .45; }
.trow .nm { flex: 1; min-width: 0; overflow: hidden; text-overflow: ellipsis; }
.trow.grp .nm { font-weight: 600; }
.trow .ct, .trow .q { color: var(--ink3); font-size: var(--fs-xs); flex: none; } .trow .q { max-width: 104px; overflow: hidden; text-overflow: ellipsis; text-align: right; }
.trow.sub { padding-left: 18px; } .trow.sub2 { padding-left: 34px; }
.trow.note { color: var(--ink3); cursor: default; font-size: var(--fs-xs); } .trow.note:hover { background: none; }
.tnone { padding: 2px 12px 6px 38px; color: var(--ink3); font-size: var(--fs-xs); line-height: 15px; white-space: normal; }
.tnone .btn { margin-top: 4px; }
.tonly { display: flex; align-items: center; gap: 6px; margin: 0 var(--sp2) 6px; padding: 2px 2px 2px 8px; border-radius: var(--r-m); background: var(--accent-soft); font-size: var(--fs-xs); }
.tonly span { flex: 1; }
.mk { width: 14px; height: 14px; flex: none; border-radius: 3px; border: 1.5px solid var(--c); color: var(--c); font-size: 9px; font-weight: 700; line-height: 11px; text-align: center; background: color-mix(in srgb, var(--c) 14%, transparent); font-style: normal; }
.mk.line { height: 0; border-width: 0 0 3px; border-radius: 0; background: none; } .mk.line.two { border-bottom-style: double; border-bottom-width: 4px; } .mk.dia { transform: rotate(45deg) scale(.78); }
.mk.ko { background: repeating-linear-gradient(135deg, color-mix(in srgb, var(--c) 40%, transparent) 0 2px, transparent 2px 4px); }
/* the state dot: colour family + glyph + shape (hollow: empty body; square: parked) */
.sd { width: 14px; height: 14px; flex: none; border-radius: 50%; background: var(--c, var(--st-idle)); color: var(--st-on); font: 800 9px/14px system-ui, sans-serif; text-align: center; font-style: normal; }
.sd.sq { border-radius: 3px; } .sd.hollow { background: var(--surface); box-shadow: inset 0 0 0 2px var(--c); color: var(--ink2); }
.sd.move { --c: var(--st-move); } .sd.work { --c: var(--st-work); } .sd.wait { --c: var(--st-wait); } .sd.stuck { --c: var(--st-stuck); } .sd.idle { --c: var(--st-idle); } .sd.you { --c: var(--accent); }
.sd.idle:not(.hollow) { box-shadow: inset 0 0 0 1.5px var(--ink3); }
/* map layers, under the tree */
#layers { border-top: 1px solid var(--rule); margin-top: 4px; padding-bottom: var(--sp3); }
#layerHead { width: 100%; height: var(--h-row); border: 0; background: none; text-align: left; font-weight: 600; padding: 0 8px 0 4px; display: flex; align-items: center; gap: 5px; color: var(--ink); }
#layerHead:hover { background: var(--surface2); }
#layerHead::before { content: ""; width: 16px; height: 16px; flex: none; background: var(--ink3); -webkit-mask: url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 10 10'%3E%3Cpath d='M2 3.5l3 3 3-3' fill='none' stroke='black' stroke-width='1.5'/%3E%3C/svg%3E") center / 10px no-repeat; mask: url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 10 10'%3E%3Cpath d='M2 3.5l3 3 3-3' fill='none' stroke='black' stroke-width='1.5'/%3E%3C/svg%3E") center / 10px no-repeat; }
#layers.shut #layerHead::before { transform: rotate(-90deg); }
#layers.shut #layerList { display: none; }
#layerList { padding: 0 8px 0 20px; }
#layerList > label { height: var(--h-row); display: flex; align-items: center; gap: 6px; cursor: pointer; padding-right: 2px; }
#layerList > label:hover { background: var(--surface2); }
#layerList > label > input { appearance: none; -webkit-appearance: none; order: 9; width: 20px; height: 20px; margin: 0 0 0 auto; border-radius: var(--r-s); flex: none; background: var(--ink3); cursor: pointer;
  -webkit-mask: url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16' fill='none' stroke='black' stroke-width='1.5' stroke-linecap='round'%3E%3Cpath d='M3 3l10 10M6.2 4a6 6 0 0 1 1.8-.5c4 0 6.5 4.5 6.5 4.5a11 11 0 0 1-2 2.4M9.8 12a6 6 0 0 1-1.8.5C4 12.5 1.5 8 1.5 8a11 11 0 0 1 2-2.4'/%3E%3C/svg%3E") center / 14px no-repeat;
  mask: url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16' fill='none' stroke='black' stroke-width='1.5' stroke-linecap='round'%3E%3Cpath d='M3 3l10 10M6.2 4a6 6 0 0 1 1.8-.5c4 0 6.5 4.5 6.5 4.5a11 11 0 0 1-2 2.4M9.8 12a6 6 0 0 1-1.8.5C4 12.5 1.5 8 1.5 8a11 11 0 0 1 2-2.4'/%3E%3C/svg%3E") center / 14px no-repeat; }
#layerList > label > input:checked { -webkit-mask-image: url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16' fill='none' stroke='black' stroke-width='1.5'%3E%3Cpath d='M1.5 8S4 3.5 8 3.5 14.5 8 14.5 8 12 12.5 8 12.5 1.5 8 1.5 8z'/%3E%3Ccircle cx='8' cy='8' r='2'/%3E%3C/svg%3E"); mask-image: url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16' fill='none' stroke='black' stroke-width='1.5'%3E%3Cpath d='M1.5 8S4 3.5 8 3.5 14.5 8 14.5 8 12 12.5 8 12.5 1.5 8 1.5 8z'/%3E%3Ccircle cx='8' cy='8' r='2'/%3E%3C/svg%3E"); }
#layerList > label > input:focus-visible { outline: 2px solid var(--focus); }
#layerList > label:has(input:not(:checked)) > :not(input) { opacity: .45; }
#layerList em { margin-left: auto; font-style: normal; color: var(--ink3); font-size: var(--fs-xs); }
.k { width: 14px; height: 10px; border-radius: 2px; flex: none; border: 1px solid var(--edge); }
.k-relief { background: linear-gradient(135deg,#e6dcc0,#8d7a63); } .k-contours { background: repeating-linear-gradient(0deg,var(--surface) 0 2px,#8a5c32 2px 3px); } .k-trees { background: #4d7547; } .k-water { background: #5c9dbf; }
.k-ore { background: linear-gradient(90deg,#b8401c 50%,#1f5fc4 50%); } .k-built { background: #f6d27a; border-color: #4a2c10; } .k-sell { background: #1d7a46; }
.k-slope { background: linear-gradient(90deg,#f0ad2e 50%,#cf3a22 50%); } .k-surface { background: linear-gradient(90deg,#3f9b4f,#e0b83a,#e57b2c,#c92f1c); }
.k-keepout { background: repeating-linear-gradient(135deg,var(--keepout) 0 2px,transparent 2px 5px); } .k-machines { background: var(--st-idle); } .k-grid { background: var(--surface); }
.k-routes { background: linear-gradient(#1c7ed6, #1c7ed6) center / 100% 3px no-repeat; border-color: #1c7ed6; } .k-plans { background: repeating-linear-gradient(90deg, #6b4a2a 0 3px, transparent 3px 6px) center / 100% 3px no-repeat; border-color: #e8702a; }
.spots { display: flex; flex-wrap: wrap; gap: 4px; margin: 2px 0 6px; }
.spots button, .rclist button { height: 22px; border: 1px solid var(--rule2); background: var(--surface); color: var(--ink); border-radius: var(--r-m); padding: 0 7px; font-size: var(--fs-xs); white-space: nowrap; }
.spots button:hover, .rclist button:hover { background: var(--surface2); }
.stkey { display: flex; gap: 10px; padding: 0 0 4px 20px; font-size: var(--fs-xs); color: var(--ink2); } .stkey span { display: flex; align-items: center; gap: 4px; } .stkey i { width: 10px; height: 10px; border-radius: 2px; } .stkey .s1 { background: #f0ad2e; } .stkey .s2 { background: repeating-linear-gradient(135deg,#c92f1c 0 2px,#ea6a4a 2px 4px); }
.rclist { padding: 0 0 6px 20px; font-size: var(--fs-xs); color: var(--ink2); } .rclist .rcn { padding: 2px 0 4px; } .rclist .rcs { display: flex; align-items: center; gap: 5px; padding: 1px 0; }
.rclist .rcs i { width: 9px; height: 9px; border-radius: 50%; flex: none; border: 1px solid var(--edge); } .rclist .rcs span { flex: 1; min-width: 0; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; } .rclist .rcs.on span { font-weight: 600; color: var(--ink); }
.lkey { margin: 8px 0 4px; font-size: var(--fs-xs); } .lkey summary { cursor: pointer; font-weight: 600; color: var(--ink2); padding: 2px 0; }
.lk { display: grid; grid-template-columns: auto 1fr; gap: 6px 8px; margin-top: 6px; align-items: baseline; color: var(--ink2); } .lk > b { font-weight: 600; }
.lk i { display: inline-block; vertical-align: -1px; margin: 0 3px 0 0; } .lk .sq { width: 10px; height: 10px; border-radius: 2px; }
.lk .mk { width: 13px; height: 13px; border-radius: 50%; color: #fff; font: 700 8px/13px system-ui; text-align: center; border: 0; } .lk .mk.ring { background: none; border: 2px solid var(--accent); }
.lk .ln { width: 20px; height: 0; vertical-align: 3px; } .lk .ln.band { height: 7px; vertical-align: 0; background: #e8702a8c; border-radius: 2px; }
.ores { border-top: 1px solid var(--rule); margin-top: 6px; padding-top: 6px; font-size: var(--fs-xs); } .ores span { display: flex; align-items: center; gap: 6px; padding: 1px 0; } .ores i { width: 9px; height: 9px; border-radius: 50%; border: 1px solid var(--edge); } .ores em { margin-left: auto; font-style: normal; color: var(--ink3); }
.ramp { position: relative; height: 7px; border-radius: 3px; margin-top: 8px; background: linear-gradient(90deg,#99b98b,#b8cc99,#dadcaa,#ead7a4,#debc8a,#c8a27c,#e8e0d6); } .rampt { display: flex; justify-content: space-between; color: var(--ink3); font-size: var(--fs-xs); margin-top: 3px; }
#rampAt { display: none; position: absolute; top: -3px; width: 3px; height: 13px; margin-left: -1.5px; border-radius: 2px; background: var(--ink); box-shadow: 0 0 0 1.5px var(--surface); pointer-events: none; }

/* ---- the inspector */
#inspector { grid-area: insp; border-left: 1px solid var(--rule); }
#insp { flex: 1; overflow: auto; min-height: 0; overscroll-behavior: contain; position: relative; }
.insp-x { position: absolute; top: 8px; right: 8px; z-index: 3; width: var(--h-ctl); height: var(--h-ctl); border: 0; border-radius: var(--r-m); background: none; color: var(--ink3); font-size: 17px; line-height: 1; }
.insp-x:hover { background: var(--surface2); color: var(--ink); }
#insp > .card { margin: 0; border: 0; border-radius: 0; box-shadow: none; padding: var(--sp3) var(--sp3) var(--sp4); background: none; }
#insp > .card > h4 { padding-right: 28px; }
#insp > .card > .btns:last-child { position: sticky; bottom: calc(-1 * var(--sp4)); z-index: 2; margin: 10px calc(-1 * var(--sp3)) calc(-1 * var(--sp4)); padding: 8px var(--sp3) 10px; background: var(--panel); border-top: 1px solid var(--rule); }
/* section heads inside a card: the caps captions of the mockup's NOW / JOB / DO */
.sec, .card .fold, .tips3 h5, .rw h5, .kpi h5, .ln3 .lh3 b, .ihead { font-size: var(--fs-xs); font-weight: 600; letter-spacing: .06em; text-transform: uppercase; color: var(--ink3); }
h5.sec { margin: var(--sp3) calc(-1 * var(--sp3)) 6px; padding: 8px var(--sp3) 0; border-top: 1px solid var(--rule); display: flex; align-items: baseline; gap: 6px; }
h5.sec span { margin-left: auto; text-transform: none; letter-spacing: 0; font-weight: 400; }
.ihome { padding: 0 0 var(--sp4); }
.ihome > h5.sec { margin: 0 0 4px; padding: 8px var(--sp3) 0; }
.ihome > h5.sec:first-child { border-top: 0; }
.ihome > :not(h5):not(.trow):not(.need):not(.al) { margin-left: var(--sp3); margin-right: var(--sp3); }
.ihome > .need { margin: 0 0 1px; border-radius: 0; border-width: 0 0 1px; }
.ihome .trow { padding: 0 var(--sp3); }
.ihome .pt { padding: 2px var(--sp3) 6px; } .ihome .pt b { font-size: var(--fs-l); font-weight: 600; display: block; line-height: 20px; } .ihome .pt small { color: var(--ink3); font-size: var(--fs-xs); }
.stkeys { display: flex; flex-wrap: wrap; gap: 4px 6px; padding: 0 var(--sp3); }
.stchip { display: inline-flex; align-items: center; gap: 5px; height: 20px; padding: 0 6px 0 0; color: var(--ink2); white-space: nowrap; }
#guide { flex: none; display: none; border-top: 1px solid var(--rule); background: var(--panel); max-height: 46%; overflow: auto; } #guide.show { display: block; }
#guide .gh { display: flex; align-items: center; gap: 4px; padding: 0 6px 0 0; } #guide .gt { flex: 1; min-width: 0; border: 0; background: none; text-align: left; padding: 7px 4px 7px var(--sp3); font-weight: 600; display: flex; align-items: center; gap: 6px; white-space: nowrap; }
#guide .gt::before { content: "\25BE"; color: var(--ink3); font-weight: 400; } #guide .gt[aria-expanded=false]::before { content: "\25B8"; }
#guide .gn { margin-left: auto; font-weight: 400; font-size: var(--fs-xs); color: var(--ink3); overflow: hidden; text-overflow: ellipsis; } #guide .gx { border: 0; background: none; color: var(--ink3); font-size: 16px; width: 24px; height: 24px; border-radius: var(--r-m); } #guide .gx:hover { background: var(--surface2); color: var(--ink); }
#guide .gb { height: 2px; background: var(--rule); } #guide .gb i { display: block; height: 100%; background: var(--accent); }
#guide ol { list-style: none; margin: 0; padding: 4px var(--sp3) 10px; } #guide li { display: flex; gap: 8px; padding: 3px 0; line-height: 16px; color: var(--ink2); }
#guide li > i { flex: none; width: 16px; height: 16px; border: 1.5px solid var(--rule2); border-radius: 50%; font: 700 10px/13px system-ui, sans-serif; text-align: center; font-style: normal; color: var(--ink2); }
#guide li.ok > i { background: var(--ok); border-color: var(--ok); color: #fff; } #guide li.now { color: var(--ink); } #guide li.now > i { border-color: var(--accent); background: var(--accent); color: #fff; } #guide li.now b { display: block; } #guide li .btns { margin: 6px 0 2px; }

/* ---- inside cards and lists (the content the board writes) */
.card { background: none; border: 0; padding: 0; margin: 0 0 var(--sp2); }
.card.active { box-shadow: none; }
.card h4 { margin: 0 0 6px; font-size: var(--fs-l); line-height: 20px; font-weight: 600; display: flex; align-items: center; gap: 8px; min-height: 24px; }
.card h4 input, .card h4 input[type=text] { font: inherit; font-weight: 600; border: 1px solid transparent; background: transparent; padding: 0 4px; margin-left: -4px; border-radius: var(--r-s); width: 100%; height: 24px; min-height: 0; color: var(--ink))FBPAGE",
    R"FBPAGE(; box-shadow: none; }
.card h4 input:hover { border-color: var(--rule2); } .card h4 input:focus { border-color: var(--focus); outline: none; background: var(--surface); box-shadow: 0 0 0 1px var(--focus); }
.card h4 .chip { flex: none; }
.card .card { margin: var(--sp2) 0; padding: var(--sp2); border: 1px solid var(--rule); border-radius: var(--r-l); background: var(--surface); }
.kv { display: grid; grid-template-columns: 96px minmax(0, 1fr); gap: 2px var(--sp2); align-items: center; margin: 4px 0; }
.kv > span { min-height: var(--h-ctl); display: flex; align-items: center; flex-wrap: wrap; gap: 4px; min-width: 0; }
.kv > span:nth-child(odd) { color: var(--ink2); }
.kv label { display: inline-flex; align-items: center; gap: 6px; cursor: pointer; } .kv label input { margin: 0; }
.fx { display: flex; gap: 5px; flex-wrap: wrap; align-items: center; }
.btn { height: var(--h-ctl); padding: 0 9px; border: 1px solid var(--rule2); background: var(--surface); border-radius: var(--r-m); display: inline-flex; align-items: center; justify-content: center; gap: 5px; color: var(--ink); font-size: var(--fs-s); font-weight: 400; white-space: nowrap; text-decoration: none; line-height: 1; }
.btn:hover { background: var(--surface2); } .btn:active { background: var(--press); }
a.btn, label.btn { color: var(--ink); }
.btn:disabled, .btn:disabled:hover { opacity: .45; cursor: not-allowed; background: var(--surface); }
.btn.pri { background: var(--accent); border-color: var(--accent); color: var(--on-accent); font-weight: 600; } .btn.pri:hover { background: var(--accent-hover); border-color: var(--accent-hover); }
.btn.go { background: var(--surface); border-color: var(--ok); color: var(--ok-ink); font-weight: 600; } .btn.go:hover { background: var(--ok-soft); }
.btn.danger { color: var(--bad-ink); } .btn.danger:hover { background: var(--bad-soft); border-color: var(--bad-line); }
.btn.sm { height: 22px; padding: 0 7px; } .btn.pick { padding: 0 6px; }
.btn.sm.on3 { border-color: var(--accent); background: var(--accent-soft); }
.btns { display: flex; gap: 6px; flex-wrap: wrap; margin-top: var(--sp2); align-items: center; }
select, input[type=number], input[type=text], input[type=search], input:not([type]) { font: inherit; height: var(--h-ctl); padding: 0 6px; border: 1px solid var(--rule2); border-radius: var(--r-m); background: var(--surface); color: var(--ink); min-width: 0; font-variant-numeric: tabular-nums; }
.find input { border: 0; height: 22px; padding: 0; }
select:hover, input[type=number]:hover, input[type=text]:hover { border-color: var(--ink3); }
select:focus, input[type=number]:focus, input[type=text]:focus, input:not([type]):focus { outline: none; border-color: var(--focus); box-shadow: 0 0 0 1px var(--focus); }
select:disabled, input:disabled { opacity: .55; cursor: not-allowed; } ::placeholder { color: var(--ink3); opacity: 1; }
select { max-width: 100%; cursor: pointer; padding-right: 2px; }
.field { display: flex; gap: 6px; align-items: center; flex-wrap: wrap; } .field select { flex: 1; }
.muted { color: var(--ink3); font-size: var(--fs-s); line-height: 16px; } .small { font-size: var(--fs-s); } .bad-t { color: var(--bad-ink); }
.card > .muted, .card > .small { margin: 4px 0; }
.empty { color: var(--ink3); padding: var(--sp4) var(--sp3); line-height: 16px; }
.chip { display: inline-flex; align-items: center; gap: 5px; height: 20px; border-radius: var(--r-full); padding: 0 8px; font-size: var(--fs-xs); font-weight: 600; background: var(--surface2); color: var(--ink2); white-space: nowrap; border: 0; }
.chip::before { content: ""; width: 6px; height: 6px; border-radius: 50%; background: var(--ink3); }
.chip.go { background: var(--ok-soft); color: var(--ok-ink); } .chip.go::before { background: var(--ok); }
.chip.wait { background: var(--warn-soft); color: var(--warn-ink); } .chip.wait::before { background: var(--warn); }
.chip.bad { background: var(--bad-soft); color: var(--bad-ink); } .chip.bad::before { background: var(--bad); }
.chip .x { cursor: pointer; opacity: .7; margin-left: 2px; }
.dot { width: 10px; height: 10px; border-radius: 3px; flex: none; border: 1px solid var(--edge); display: inline-block; }
.pil { display: inline-flex; align-items: baseline; gap: 6px; } .pil::before { content: ""; flex: none; position: relative; top: -1px; width: 7px; height: 7px; border-radius: 50%; background: var(--idle); }
.pil.go::before { background: var(--st-work); } .pil.wait::before { background: var(--warn); } .pil.bad::before { background: var(--bad); } .pil.you::before { background: var(--accent); }
.say { margin: 2px 0 8px; display: flex; gap: 8px; align-items: baseline; line-height: 16px; } .say .pil { flex: 1; font-weight: 600; color: var(--ink); align-items: baseline; }
.note { line-height: 16px; color: var(--ink); background: var(--warn-soft); border-left: 3px solid var(--warn); border-radius: 0 var(--r-m) var(--r-m) 0; padding: 6px 8px; margin: 6px 0; }
.need { background: var(--surface); border: 1px solid var(--rule); border-left: 3px solid var(--warn); border-radius: 0 var(--r-m) var(--r-m) 0; padding: 7px 9px; margin: 6px 0; line-height: 16px; color: var(--ink2); }
.need > b:first-child { display: block; color: var(--ink); font-weight: 600; } .need.bad { border-left-color: var(--bad); } .need .btns { margin-top: 6px; } .need.sel { box-shadow: inset 0 0 0 1px var(--accent-line); background: var(--accent-soft); }
.need .for { font-weight: 400; color: var(--ink3); margin-left: 6px; font-size: var(--fs-xs); }
.loaderline { color: var(--ink2); background: var(--surface2); border-radius: var(--r-m); padding: 6px 8px; margin-top: 6px; line-height: 16px; } .loaderline.light { background: var(--warn-soft); } .loaderline .fl-bar { max-width: 220px; }
.tiles { display: grid; grid-template-columns: repeat(auto-fit, minmax(64px, 1fr)); gap: 1px; margin: 8px 0; background: var(--rule); border: 1px solid var(--rule); border-radius: var(--r-m); overflow: hidden; }
.tiles div { background: var(--surface); padding: 5px 8px; font-size: var(--fs-xs); color: var(--ink3); line-height: 14px; } .tiles b { display: block; font-size: var(--fs-l); line-height: 20px; color: var(--ink); font-weight: 600; } .tiles b small { font-size: var(--fs-xs); font-weight: 400; color: var(--ink3); }
.trip { border: 1px solid var(--accent-line); background: var(--accent-soft); border-radius: var(--r-m); padding: 6px 8px; margin: 6px 0 2px; display: flex; align-items: center; gap: 8px; line-height: 16px; } .trip .grow { flex: 1; min-width: 0; } .trip b { display: block; overflow: hidden; text-overflow: ellipsis; font-weight: 600; } .trip .btn { flex: none; }
.fold { width: 100%; border: 0; background: none; text-align: left; padding: 8px 0 4px; margin: var(--sp2) 0 0; border-top: 1px solid var(--rule); color: var(--ink2); font-size: var(--fs-s); font-weight: 600; display: flex; gap: 6px; align-items: baseline; }
.fold::before { content: "\25B8"; color: var(--ink3); width: 9px; flex: none; } .fold[aria-expanded=true]::before { content: "\25BE"; }
.fold .r { margin-left: auto; font-weight: 400; color: var(--ink3); text-transform: none; letter-spacing: 0; font-size: var(--fs-xs); overflow: hidden; text-overflow: ellipsis; white-space: nowrap; } .fold:hover { color: var(--ink); }
#insp .card .fold { margin: var(--sp3) calc(-1 * var(--sp3)) 4px; padding: 8px var(--sp3) 2px; width: calc(100% + 2 * var(--sp3)); }
.row { display: flex; align-items: center; gap: 8px; padding: 4px var(--sp3); min-height: 28px; cursor: pointer; }
.row:hover { background: var(--surface2); } .row.sel { background: var(--accent-soft); box-shadow: inset 2px 0 0 var(--accent); }
.row .nm { font-weight: 600; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; } .row .sub { font-size: var(--fs-xs); color: var(--ink2); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
.row .grow { flex: 1; min-width: 0; } .row .right { font-size: var(--fs-xs); color: var(--ink3); text-align: right; white-space: nowrap; }
.row .qs { opacity: 0; } .row:hover .qs, .row:focus-within .qs, .row.sel .qs { opacity: 1; } @media (hover: none) { .row .qs { opacity: 1; } }
.row .sub .pil { display: block; overflow: hidden; text-overflow: ellipsis; } .row .sub .pil::before { display: inline-block; margin-right: 6px; }
.dim .nm { font-weight: 400; color: var(--ink2); }
.fl-tag { font-weight: 400; font-size: var(--fs-xs); color: var(--ink3); margin-left: 6px; }
.fl-way { min-width: 54px; font-size: var(--fs-xs); color: var(--ink2); } .fl-way b { display: block; color: var(--ink); }
.fl-bar { height: 3px; border-radius: 2px; background: var(--rule); overflow: hidden; margin-top: 4px; } .fl-bar i { display: block; height: 100%; background: var(--st-work); transition: width .9s linear; }
.fl-bar.bucket i { background: var(--dig); } .fl-bar.wait i, .fl-bar.bucket.wait i { background: var(--warn); } .fl-bar.bad i { background: var(--bad); } .trip .fl-bar { background: var(--accent-line); margin-top: 5px; } .trip .fl-bar i { background: var(--accent); }
.fl-stood b { color: var(--warn-ink); } .fl-stood b::before { content: "\275A\275A"; font-size: 8px; letter-spacing: -1px; margin-right: 4px; position: relative; top: -1px; }
.fl-stop { color: var(--bad-ink); } .fl-send, .fl-stop { min-width: 44px; }
.fl-name { flex: 1; min-width: 0; overflow-wrap: anywhere; } .fl-card .say .pil { flex: 1; }
.fl-row { gap: 8px; } .fl-row.fl-c { min-height: 24px; }
.fl-find { width: 100%; }
.tipl { display: block; font-size: var(--fs-xs); color: var(--ink2); margin-top: 2px; } .tipl.bad { color: var(--bad-ink); font-weight: 600; }
div.tipl { margin: 6px 0; padding: 5px 8px; border-radius: var(--r-m); background: var(--surface2); font-size: var(--fs-s); } div.tipl.bad { background: var(--bad-soft); }
.legs { display: inline-flex; gap: 2px; margin-left: 6px; vertical-align: 1px; } .legs i { width: 12px; height: 4px; border-radius: 2px; background: var(--rule); } .legs .past { background: var(--ok-line); } .legs .on { background: var(--st-work); } .legs .on.wait { background: var(--warn); } .legs .on.bad { background: var(--bad); }
.jt .legs i.on { background: var(--st-move); } .jt .legs i.past { background: color-mix(in srgb, var(--st-move) 35%, transparent); } .jt .legs i.on.wait { background: var(--warn); } .jt .legs i.on.bad { background: var(--bad); }
.tr { display: flex; align-items: center; gap: 8px; padding: 4px 0; border-top: 1px solid var(--rule); } .tr .grow { flex: 1; min-width: 0; } .tr .sub { font-size: var(--fs-xs); color: var(--ink2); }
.tr .x { border: 0; background: none; color: var(--ink3); width: 22px; height: 22px; font-size: 15px; border-radius: var(--r-m); flex: none; } .tr .x:hover { color: var(--bad-ink); background: var(--bad-soft); }
.jt .jgo { flex: 1; min-width: 0; display: flex; align-items: center; gap: 8px; border: 0; background: none; text-align: left; padding: 2px; border-radius: var(--r-m); } .jt .jgo:hover { background: var(--surface2); } .jt .sub { display: block; } .jt .ld { flex: none; font-size: var(--fs-xs); color: var(--ink2); }
.jt.sel .jgo { background: var(--accent-soft); }
.jacts { margin: 0 0 8px; }
.flow, .jflow { display: grid; grid-template-columns: 1fr 14px 1fr 14px 1fr; align-items: stretch; margin: 8px 0; } .jflow.two, .flow { grid-template-columns: 1fr 18px 1fr; }
.flow .arr, .jflow .arr { align-self: center; text-align: center; color: var(--ink3); font-size: var(--fs-xs); }
.flow .st, .jflow .st { display: block; text-align: left; background: var(--surface); border: 1px solid var(--rule); border-top: 2px solid var(--c); border-radius: var(--r-m); padding: 5px 6px; min-width: 0; font-size: var(--fs-xs); line-height: 14px; color: var(--ink2); overflow-wrap: break-word; }
.jflow button.st:hover { background: var(--surface2); } .flow .st b, .jflow .st b { display: block; font-size: var(--fs-s); color: var(--ink); font-weight: 600; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; } .jflow .none, .flow .st.none { border-style: dashed; border-top-style: dashed; } .jflow .none b, .flow .st.none b { color: var(--ink3); white-space: normal; }
.jg { list-style: none; margin: 4px 0 0; padding: 0; } .jg > li { display: flex; gap: 8px; position: relative; padding: 4px 0; }
.jg > li:not(:last-child)::before { content: ""; position: absolute; left: 9.5px; top: 26px; bottom: -4px; width: 1px; background: var(--rule); }
.jg .n { flex: none; width: 20px; height: 20px; margin-top: 2px; border-radius: 50%; display: grid; place-items: center; font-size: var(--fs-xs); font-weight: 700; background: var(--surface2); color: var(--ink2); border: 1px solid var(--rule2); }
.jg .done > .n { background: var(--ok); border-color: var(--ok); color: #fff; } .jg .now > .n, .jg .picking > .n { background: var(--accent); border-color: var(--accent); color: #fff; }
.jg .b { flex: 1; min-width: 0; } .jg .hd { display: flex; align-items: center; gap: 6px; min-height: 24px; } .jg .hd b { white-space: nowrap; font-weight: 600; } .jg li:not(.done):not(.now) .hd b { color: var(--ink2); }
.jg .hd .v { flex: 1; min-width: 0; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; font-size: var(--fs-xs); color: var(--ink2); } .jg .bd { padding: 2px 0 6px; } .jg .bd .muted { color: var(--ink2); } .jg .bd select { flex: 1; }
.jpick { margin-top: 6px; padding: 6px 8px; border-radius: var(--r-m); background: var(--accent-soft); border: 1px solid var(--accent-line); line-height: 16px; }
.jstart { width: 100%; height: 28px; font-weight: 600; }
.jchips { display: grid; grid-template-columns: 1fr 1fr; gap: 4px; margin-top: 6px; }
.jchip { display: flex; align-items: center; gap: 6px; min-width: 0; min-height: 34px; text-align: left; padding: 3px 7px; border: 1px solid var(--rule2); border-radius: var(--r-m); background: var(--surface); color: var(--ink2); font-size: var(--fs-xs); line-height: 14px; }
.jchip:hover:not(:disabled) { background: var(--surface2); } .jchip .t { min-width: 0; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; } .jchip b { display: block; font-size: var(--fs-s); color: var(--ink); overflow: hidden; text-overflow: ellipsis; font-weight: 600; }
.jchip[aria-pressed=true] { background: var(--accent-soft); border-color: var(--accent); box-shadow: inset 0 0 0 1px var(--accent); } .jchip.no:not([aria-pressed=true]) { opacity: .6; } .jchip:disabled { cursor: default; opacity: .5; }
.jfirst p { margin: 0 0 8px; line-height: 16px; color: var(--ink2); } .jfirst ol { list-style: none; margin: 0 0 10px; padding: 0; color: var(--ink2); } .jfirst li { border-left: 3px solid var(--c); padding: 2px 0 2px 8px; margin: 4px 0; } .jfirst li b { color: var(--ink); }
.jtips { margin-top: 6px; }
.flash { animation: flash 1.2s ease-out; } @keyframes flash { 0% { box-shadow: 0 0 0 3px var(--accent); } 100% { box-shadow: 0 0 0 0 transparent; } }
.tips3, .rw { margin: var(--sp3) calc(-1 * var(--sp3)) 0; padding: 8px var(--sp3) 0; border-top: 1px solid var(--rule); }
.tips3 h5, .rw h5 {)FBPAGE",
    R"FBPAGE( margin: 0 0 6px; display: flex; align-items: center; gap: 8px; }
.tipt { width: 100%; border-collapse: collapse; font-size: var(--fs-xs); font-variant-numeric: tabular-nums; margin: 4px 0 6px; }
.tipt th { text-align: left; font-weight: 600; color: var(--ink3); padding: 2px 4px; border-bottom: 1px solid var(--rule2); } .tipt td { padding: 3px 4px; border-bottom: 1px solid var(--rule); vertical-align: top; }
.tipt tr.bad td { background: var(--bad-soft); } .tipt .dot { width: 8px; height: 8px; margin-right: 5px; vertical-align: 0; }
.rw-c { margin-left: auto; font-weight: 600; font-size: var(--fs-xs); color: var(--ink2); display: inline-flex; align-items: center; gap: 6px; text-transform: none; letter-spacing: 0; }
.rw-c i { width: 56px; height: 6px; border-radius: 3px; background: linear-gradient(90deg, var(--c) var(--w), var(--rule) var(--w)); }
.rw-j { display: flex; align-items: center; gap: 8px; padding: 5px 7px; border: 1px solid var(--rule); border-radius: var(--r-m); margin-bottom: 6px; } .rw-j.on { border-color: var(--ok-line); background: var(--ok-soft); } .rw-j .grow { min-width: 0; }
.seg { display: grid; grid-template-columns: repeat(4, 1fr); border: 1px solid var(--rule2); border-radius: var(--r-m); overflow: hidden; margin: 6px 0; }
.seg button { border: 0; border-left: 1px solid var(--rule2); background: var(--surface); padding: 4px; font-size: var(--fs-s); font-weight: 600; color: var(--ink2); line-height: 14px; } .seg button:first-child { border-left: 0; }
.seg.n2 { grid-template-columns: repeat(2, 1fr); } .seg.n3 { grid-template-columns: repeat(3, 1fr); } .seg small { display: block; font-size: 10px; font-weight: 400; color: var(--ink3); } .seg button:disabled { cursor: default; opacity: .55; }
.seg button[aria-checked=true] { background: var(--accent-soft); color: var(--ink); box-shadow: inset 0 0 0 1px var(--accent); } .seg button:focus-visible { outline: 2px solid var(--focus); outline-offset: -2px; }
.ln3 { margin: 6px 0 8px; } .ln3 .lh3 { display: flex; justify-content: space-between; align-items: baseline; } .ln3 .seg { margin: 4px 0 5px; }
.lb3 { display: inline-block; font-size: var(--fs-xs); font-weight: 600; line-height: 16px; padding: 0 6px; border-radius: var(--r-full); border: 1px solid var(--rule2); color: var(--ink2); background: var(--surface); white-space: nowrap; } .lb3.exact { border-color: var(--accent-line); color: var(--accent); } .lb3.two { border-style: dashed; }
.rd { width: 16px; height: 8px; border-radius: 2px; flex: none; border: 1px solid var(--rule2); background: var(--surface2); display: inline-block; position: relative; } .rd.two::after, .rd.exact::after { content: ""; position: absolute; left: 2px; right: 2px; top: 3px; border-top: 1px dashed var(--ink3); } .rd.exact::after { border-top-style: solid; border-color: var(--accent); }
.fields { display: grid; gap: 8px; margin: 8px 0; }
.fields > label { display: grid; gap: 3px; font-size: var(--fs-xs); font-weight: 600; color: var(--ink2); }
.fields > label > select, .fields > label > input:not([type=checkbox]) { width: 100%; }
.fields > label .in { display: flex; flex-wrap: wrap; align-items: center; gap: 6px; font-weight: 400; color: var(--ink); font-size: var(--fs-s); }
.fields > label.chk { display: flex; align-items: center; gap: 8px; font-weight: 400; color: var(--ink); font-size: var(--fs-s); }
.lab { display: grid; grid-template-columns: 34px 1fr 48px; gap: 3px 6px; align-items: center; font-size: var(--fs-xs); margin-top: 6px; font-variant-numeric: tabular-nums; }
.lab .bar { height: 7px; background: var(--surface2); border-radius: 3px; position: relative; overflow: hidden; } .lab .bar i { position: absolute; top: 0; bottom: 0; background: var(--accent); } .lab .hot { color: var(--bad-ink); font-weight: 700; }
.addrow3 { display: grid; grid-template-columns: repeat(4, 1fr); gap: 4px; margin: 2px 0 8px; } .addrow3 button { border: 1px solid var(--rule2); background: var(--surface); border-radius: var(--r-m); padding: 6px 2px 5px; font-size: var(--fs-xs); display: flex; flex-direction: column; align-items: center; gap: 4px; white-space: nowrap; } .addrow3 button:hover { background: var(--surface2); }
.start3 { display: flex; gap: 10px; align-items: center; width: 100%; text-align: left; border: 1px solid var(--rule); background: var(--surface); border-radius: var(--r-m); padding: 8px 10px; margin: 4px 0; } .start3:hover { background: var(--surface2); } .start3 b { display: block; font-weight: 600; } .start3 span.t { font-size: var(--fs-xs); color: var(--ink2); line-height: 14px; }
.fold.grp3 { border-top: 0; margin-top: 6px; padding: 4px 0 2px; font-size: var(--fs-xs); text-transform: uppercase; letter-spacing: .06em; color: var(--ink3); }
.row.p3 { position: relative; }
/* the job's KPIs (Performance): dumps an hour against the goal, where each truck's time goes */
.kpi { margin: 6px 0 4px; font-size: var(--fs-xs); color: var(--ink2); }
.kpi h5 { margin: 10px 0 4px; }
.kpi .kr { display: grid; grid-template-columns: 84px 1fr 56px; align-items: center; gap: 6px; margin: 3px 0; }
.kpi .kr > span:last-child { text-align: right; color: var(--ink); font-variant-numeric: tabular-nums; }
.kpi .kt { position: relative; height: 6px; background: var(--surface2); border-radius: 3px; }
.kpi .kt > i { position: absolute; left: 0; top: 0; bottom: 0; border-radius: 3px; background: var(--ink2); } .kpi .kt > i.met { background: var(--ink); }
.kpi .kgoal { position: absolute; top: -3px; bottom: -3px; width: 0; border-left: 2px dashed var(--ink); }
.kpi .ks { display: flex; gap: 1px; height: 8px; border-radius: 3px; overflow: hidden; background: var(--surface2); } .kpi .ks > i { display: block; height: 100%; min-width: 2px; }
.kpi .kl { display: flex; flex-wrap: wrap; gap: 2px 10px; margin: 4px 0; } .kpi .kl span::before { content: ""; display: inline-block; width: 8px; height: 8px; border-radius: 2px; margin-right: 4px; background: var(--c); }
.kpi .kn { white-space: nowrap; overflow: hidden; text-overflow: ellipsis; color: var(--ink); } .kpi .kr > span.kw { grid-column: 2 / 4; text-align: left; color: var(--ink3); margin: -1px 0 3px; }
.kpi .khint { margin: 8px 0 2px; padding: 6px 8px; border-left: 3px solid var(--warn); background: var(--warn-soft); color: var(--ink); border-radius: 0 var(--r-m) var(--r-m) 0; }

/* ---- the map */
#mapwrap { grid-area: canvas; position: relative; min-width: 0; min-height: 0; overflow: hidden; background: var(--map); }
canvas#ground { position: absolute; inset: 0; width: 100%; height: 100%; display: none; }
canvas#map { position: absolute; inset: 0; width: 100%; height: 100%; display: block; cursor: grab; touch-action: none; }
canvas#map.crosshair { cursor: crosshair; } canvas#map.grabbing { cursor: grabbing; } canvas#map.pointer { cursor: pointer; } canvas#map.move { cursor: move; }
canvas#map:focus-visible { outline: 2px solid var(--focus); outline-offset: -2px; }
.float { position: absolute; background: var(--float); border: 1px solid var(--rule); border-radius: var(--r-l); box-shadow: var(--shadow); }
#north { top: var(--sp2); right: var(--sp2); width: 36px; height: 36px; border-radius: 50%; display: grid; place-items: center; pointer-events: none; z-index: 2; }
#north svg { width: 26px; height: 26px; }
#banner { position: absolute; top: var(--sp2); left: var(--sp2); right: 56px; z-index: 3; background: var(--warn-soft); border: 1px solid var(--warn-line); color: var(--ink); padding: 8px 12px; border-radius: var(--r-l); display: none; box-shadow: var(--shadow); line-height: 16px; }
#banner.show { display: flex; gap: 12px; align-items: flex-start; } #banner .grow { flex: 1; min-width: 0; } #banner.lost { background: var(--bad-soft); border-color: var(--bad-line); }
#banner a { color: inherit; } #banner button { border: 0; background: none; color: inherit; font-size: 16px; line-height: 1; padding: 2px 4px; opacity: .65; } #banner button:hover { opacity: 1; }
/* KPI strip: Run only */
#strip { top: var(--sp2); left: 50%; transform: translateX(-50%); display: flex; align-items: stretch; white-space: nowrap; z-index: 2; max-width: calc(100% - 120px); overflow: hidden; }
#strip:empty, #app:not([data-ws=run]) #strip { display: none; }
#banner.show ~ #strip { top: var(--bannerend, 64px); }
.kp { padding: 5px 12px 6px; min-width: 74px; background: none; border: 0; border-right: 1px solid var(--rule); text-align: left; color: var(--ink); position: relative; }
.kp:last-child { border-right: 0; } button.kp:hover { background: var(--surface2); }
.kp b { display: block; font-size: var(--fs-xl); line-height: 22px; font-weight: 600; font-variant-numeric: tabular-nums; } .kp b small { font-size: var(--fs-xs); font-weight: 400; color: var(--ink3); margin-left: 3px; }
.kp > span { color: var(--ink2); font-size: var(--fs-xs); display: flex; align-items: center; gap: 5px; }
.kp .kd { width: 7px; height: 7px; border-radius: 50%; background: var(--c); flex: none; }
.kp.hot { box-shadow: inset 0 -3px 0 var(--bad); } .kp.warm { box-shadow: inset 0 -3px 0 var(--warn); }
.kp[aria-pressed=true] { background: var(--accent-soft); }
.kp.rate { min-width: 180px; } .kp .meter { margin-top: 4px; height: 5px; background: var(--surface2); border-radius: 3px; position: relative; } .kp .meter i { position: absolute; left: 0; top: 0; bottom: 0; border-radius: 3px; background: var(--ink2); } .kp .meter u { position: absolute; top: -3px; bottom: -3px; width: 0; border-left: 2px dashed var(--ink); }
/* view controls, bottom centre */
#mapctl { bottom: var(--sp2); left: 50%; transform: translateX(-50%); display: flex; padding: 2px; gap: 1px; z-index: 2; align-items: center; }
#mapctl .sep { width: 1px; align-self: stretch; background: var(--rule); margin: 3px; }
#mapctl .ibtn svg { width: 16px; height: 16px; fill: none; stroke: currentColor; stroke-width: 1.5; stroke-linecap: round; stroke-linejoin: round; }
/* the command panel: what the active tool does next, with its buttons */
#hint { top: var(--sp2); left: var(--sp2); width: 272px; z-index: 4; box-shadow: var(--shadow-l); line-height: 16px; overflow: hidden; }
#hint:empty { display: none; }
#banner.show ~ #hint { top: var(--bannerend, 64px); }
#hint > :not(.st3):not(.hb3) { display: block; padding: 8px 10px; }
#hint b { font-weight: 600; } #hint a { color: var(--link); }
.st3 { display: flex; flex-direction: column; } .st3 > b { height: 28px; display: flex; align-items: center; padding: 0 10px; background: var(--surface2); border-bottom: 1px solid var(--rule); font-size: var(--fs-xs); letter-spacing: .06em; text-transform: uppercase; }
.st3 .s { display: flex; gap: 8px; align-items: baseline; padding: 4px 10px 0; color: var(--ink3); } .st3 .s:last-of-type { padding-bottom: 2px; } .st3 .s.on { color: var(--ink); }
.st3 .s i { font-style: normal; font-weight: 700; font-size: 10px; flex: none; width: 16px; height: 16px; line-height: 16px; text-align: center; border-radius: 50%; background: var(--surface2); color: var(--ink2); } .st3 .s.on i { background: var(--accent); color: #fff; }
.st3 > span:not(.s) { padding: 6px 10px 2px; color: var(--ink2); font-size: var(--fs-xs); }
.hb3 { display: flex; flex-wrap: wrap; justify-content: flex-end; gap: 6px; padding: 8px 10px; margin-top: 6px; border-top: 1px solid var(--rule); }
.hb3:empty { display: none; }
.hb3 button { height: var(--h-ctl); border: 1px solid var(--rule2); background: var(--surface); color: var(--ink); border-radius: var(--r-m); padding: 0 8px; font-size: var(--fs-s); display: inline-flex; align-items: center; gap: 4px; } .hb3 button:hover { background: var(--surface2); } .hb3 button:disabled { opacity: .45; cursor: default; }
.hb3 button.pri { background: var(--accent); border-color: var(--accent); color: #fff; font-weight: 600; } .hb3 button.pri:hover { background: var(--accent-hover); } .hb3 button.pri kbd { color: rgba(255,255,255,.8); border-color: rgba(255,255,255,.5); }
.hb3 .sg3 { display: inline-flex; align-items: center; margin-right: auto; } .hb3 .sg3 button { border-radius: 0; margin-left: -1px; } .hb3 .sg3 button:first-child { border-radius: var(--r-m) 0 0 var(--r-m); margin-left: 0; } .hb3 .sg3 button:nth-last-of-type(1) { border-radius: 0 var(--r-m) var(--r-m) 0; } .hb3 .sg3 button[aria-checked=true] { background: var(--accent-soft); color: var(--ink); font-weight: 600; box-shadow: inset 0 0 0 1px var(--accent); position: relative; } .hb3 .sg3 kbd { margin-left: 5px; }
#mapwrap:has(#pickEnd)::after { content: ""; position: absolute; inset: 0; border: 2px solid var(--accent); pointer-events: none; }
#tip, #draftTip { position: absolute; pointer-events: none; background: var(--surface); color: var(--ink); font-size: var(--fs-s); padding: 5px 8px; border-radius: var(--r-m); border: 1px solid var(--rule); box-shadow: var(--shadow); display: none; z-index: 5; line-height: 16px; font-variant-numeric: tabular-nums; }
#tip { white-space: nowrap; } #tip b { color: var(--ink); } #tip .s1 { color: var(--warn-ink); } #tip .s2 { color: var(--bad-ink); } #tip .wet { color: var(--load); }
#draftTip { left: 0; top: 0; max-width: 250px; z-index: 4; } #draftTip b { font-weight: 600; } #draftTip .pil { display: flex; align-items: baseline; } #draftTip .pil.bad { color: var(--bad-ink); } #draftTip .pil.wait { color: var(--warn-ink); }
.stp { font-weight: 700; } #coords .s1 { color: var(--warn-ink); } #coords .s2 { color: var(--bad); } #coords b { color: var(--ink); font-weight: 600; }

/* ---- the dock: haul line and log */
#dock { grid-area: dock; background: var(--panel); border-top: 1px solid var(--rule); display: flex; flex-direction: column; height: var(--h-dock); min-width: 0; }
#dock.shut { height: 29px; } #dock.shut .dbody { display: none; }
#app[data-ws=settings] #dock, #app[data-ws=settings] #mapwrap { display: none; }
.dtabs { display: flex; align-items: center; height: 28px; flex: none; padding: 0 4px 0 var(--sp2); gap: 2px; border-bottom: 1px solid var(--rule); min-width: 0; }
.dtabs .dtab { height: 28px; border: 0; background: none; padding: 0 10px; color: var(--ink2); border-bottom: 2px solid transparent; font-weight: 600; font-size: var(--fs-xs); letter-spacing: .06em; text-transform: uppercase; flex: none; }
.dtabs .dtab:hover { color: var(--ink); } .dtabs .dtab[aria-selected=true] { color: var(--ink); border-bottom-color: var(--accent); }
#logLast { flex: 1; min-width: 0; color: var(--ink3); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; padding: 0 8px; font-size: var(--fs-xs); cursor: pointer; } #logLast.prob { color: var(--bad-ink); }
#dock[data-tab=log]:not(.shut) #logLast { visibility: hidden; }
#logFilter { display: none; height: 20px; border: 1px solid var(--rule2); border-radius: var(--r-m); overflow: hidden; flex: none; } #dock[data-tab=log]:not(.shut) #logFilter { display: flex; }
#logFilter button { border: 0; background: var(--surface); color: var(--ink2); padding: 0 8px; font-size: var(--fs-xs); } #logFilter button + button { border-left: 1px solid var(--rule2); } #logFilte)FBPAGE",
    R"FBPAGE(r button[aria-pressed=true] { background: var(--accent-soft); color: var(--ink); font-weight: 600; }
#logArrow svg { width: 10px; height: 10px; fill: none; stroke: currentColor; stroke-width: 1.5; } #dock.shut #logArrow svg { transform: rotate(180deg); }
.dbody { flex: 1; overflow: auto; min-height: 0; overscroll-behavior: contain; }
#dock[data-tab=haul] #log, #dock[data-tab=log] #haul { display: none; }
#log { min-height: 100%; } #logLines { padding: 2px 0 4px; }
#log .ln { display: grid; grid-template-columns: 58px minmax(0, 1fr) auto; gap: 0 8px; padding: 2px var(--sp3); line-height: 16px; } #log .ln:hover { background: var(--surface2); }
#log .ln .t { color: var(--ink3); text-align: right; white-space: nowrap; font-variant-numeric: tabular-nums; }
#log .l1 { font-weight: 600; } #log .ln.prob { color: var(--warn-ink); } #log .ln.prob.l2 { color: var(--bad-ink); }
#log .ln .n { align-self: start; background: var(--surface2); color: var(--ink2); border-radius: var(--r-full); padding: 0 6px; font-size: var(--fs-xs); font-weight: 600; }
#log .ln .who { border: 0; background: none; padding: 0; color: inherit; font-weight: 600; text-decoration: underline; text-decoration-color: var(--rule2); text-underline-offset: 2px; } #log .ln .who:hover { text-decoration-color: currentColor; }
#log .by { color: var(--ink3); font-size: var(--fs-xs); margin-left: 6px; white-space: nowrap; }
/* the haul line: one row a running job, load at the left, tip at the right; loaded trucks on the upper lane going right, empty ones on the lower lane coming back */
#haul { display: flex; flex-direction: column; font-variant-numeric: tabular-nums; min-width: 0; }
.hl-row { display: grid; grid-template-columns: 180px minmax(0, 1fr) 170px; align-items: center; gap: var(--sp3); padding: 0 var(--sp3); min-height: 40px; border-bottom: 1px solid var(--rule); }
.hl-end { min-width: 0; line-height: 16px; } .hl-end.r { text-align: right; }
.hl-end .hl-a { display: flex; gap: 6px; align-items: baseline; white-space: nowrap; overflow: hidden; } .hl-end.r .hl-a { justify-content: flex-end; }
.hl-end .hl-a b { font-weight: 600; overflow: hidden; text-overflow: ellipsis; } .hl-end .hl-a i { display: none; }
.hl-end .hl-k { display: block; color: var(--ink3); font-size: var(--fs-xs); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
.hl-end .hl-k.wait { color: var(--warn-ink); } .hl-end .hl-k.bad { color: var(--bad-ink); } .hl-end .hl-rate { color: var(--ink); font-weight: 600; }
.hl-track { position: relative; height: 32px; min-width: 0; }
.hl-track::before, .hl-track::after { content: ""; position: absolute; left: 0; right: 0; height: 2px; background: var(--rule2); border-radius: 1px; } .hl-track::before { top: 7px; } .hl-track::after { bottom: 7px; }
.hl-cap { position: absolute; top: 4px; bottom: 4px; width: 3px; border-radius: 1px; } .hl-cap.l { left: -3px; background: var(--load); } .hl-cap.r { right: -3px; background: var(--dump); }
.hl-lane { position: absolute; top: 5px; height: 6px; background: color-mix(in srgb, var(--warn) 45%, transparent); border-radius: 2px; transition: left .5s, width .5s; }
.hl-t { position: absolute; z-index: 1; left: 0; top: 0; height: 16px; display: flex; align-items: center; gap: 3px; padding: 0 4px 0 1px; border-radius: var(--r-full); background: var(--panel); color: var(--ink2); font-size: 10px; font-weight: 600; line-height: 16px; white-space: nowrap; cursor: pointer; transition: left .3s linear, top .3s ease-out, opacity .3s; }
.hl-t.up { top: 0; } .hl-t.dn { top: 16px; } .hl-t.idle { opacity: .5; }
.hl-t .sd { width: 13px; height: 13px; font-size: 8px; line-height: 13px; }
.hl-t.sel { box-shadow: 0 0 0 2px var(--accent); }
@keyframes hlBad { 50% { box-shadow: 0 0 0 3px color-mix(in srgb, var(--st-stuck) 35%, transparent); } } .hl-t.bad .sd { animation: hlBad 1.6s ease-in-out infinite; }
.hl-none { padding: 0 var(--sp3); color: var(--ink3); display: flex; align-items: center; min-height: 40px; line-height: 16px; }
.hl-none .btn { margin-left: 10px; }

/* ---- status bar */
#statusbar { grid-area: status; display: flex; align-items: center; gap: var(--sp3); padding: 0 var(--sp3); background: var(--bar); border-top: 1px solid var(--rule); font-size: var(--fs-xs); color: var(--ink2); white-space: nowrap; overflow: hidden; min-width: 0; }
#statusbar .grow { flex: 1; min-width: 0; overflow: hidden; text-overflow: ellipsis; }
#sbConn { display: inline-flex; align-items: center; gap: 5px; }
#coords .xz { color: var(--ink2); }
#scale { display: inline-flex; align-items: center; } #scale > span { border-color: var(--ink2) !important; height: 5px !important; border-width: 0 1px 1px !important; }

/* ---- the Settings workspace: one sheet in the middle */
#settings { grid-row: 3 / 5; grid-column: 2; background: var(--paper); overflow: auto; display: none; padding: var(--sp4) var(--sp5); min-width: 0; }
#app[data-ws=settings] #settings { display: block; }
.sheet { max-width: 760px; margin: 0 auto; }
.sheet > h2 { font-size: var(--fs-l); font-weight: 600; margin: 0 0 var(--sp2); display: flex; align-items: center; gap: var(--sp2); }
.sheet > h2 .find { margin: 0 0 0 auto; width: 260px; }
.set-in { padding: 0; }
.set-d { border: 1px solid var(--rule); border-radius: var(--r-l); background: var(--panel); margin: 0 0 var(--sp2); }
.set-d > summary { list-style: none; cursor: pointer; display: flex; align-items: baseline; gap: 10px; padding: 0 var(--sp4); height: 34px; align-items: center; }
.set-d > summary::-webkit-details-marker { display: none; } .set-d > summary::before { content: "\25B8"; color: var(--ink3); width: 10px; } .set-d[open] > summary::before { content: "\25BE"; }
.set-d > summary b { font-size: var(--fs-m); font-weight: 600; } .set-d > summary:hover { background: var(--surface2); } .set-d > summary:focus-visible { outline: 2px solid var(--focus); outline-offset: -2px; }
.set-d > summary span { margin-left: auto; color: var(--ink3); font-size: var(--fs-xs); text-align: right; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; max-width: 60%; }
.set-g { border-top: 1px solid var(--rule); } .set-d .set-g { border-radius: 0 0 var(--r-l) var(--r-l); }
.set-r { padding: 6px var(--sp4); } .set-r + .set-r { border-top: 1px solid var(--rule); } .set-r:hover { background: color-mix(in srgb, var(--surface2) 50%, transparent); }
.set-l { display: flex; align-items: center; gap: 8px; min-height: 24px; } .set-l > label { flex: 1; font-weight: 600; }
.set-l input[type=number] { width: 76px; text-align: right; } .set-l .u { width: 34px; color: var(--ink3); font-size: var(--fs-xs); } .set-l input[type=checkbox] { width: 16px; height: 16px; margin: 0; flex: none; }
.set-r p { margin: 2px 0 0; font-size: var(--fs-xs); line-height: 15px; color: var(--ink2); max-width: 64ch; } .set-r .rng { color: var(--ink3); }
.set-r .lnk { border: 0; background: none; padding: 0; font-size: var(--fs-xs); color: var(--link); text-decoration: underline; }
.set-r .btns { margin: 6px 0 4px; }
.set-r.ch .set-l > label::after { content: ""; display: inline-block; width: 6px; height: 6px; border-radius: 50%; background: var(--accent); margin-left: 6px; vertical-align: 2px; }
.set-r.ch input[type=number] { border-color: var(--accent); }
.set-foot { display: flex; flex-wrap: wrap; gap: 8px; align-items: center; margin-top: var(--sp3); } .set-foot .muted { flex: 1 1 100%; }
.set-in [hidden] { display: none !important; } .set-none { padding: 22px 4px; color: var(--ink3); text-align: center; }
#setReset { margin: var(--sp2) 0; }
.ppl { list-style: none; margin: 0; padding: 0; } .ppl li { display: flex; align-items: center; gap: 8px; padding: 4px 0; border-bottom: 1px solid var(--rule); } .ppl li:last-child { border-bottom: 0; }
.ppl .nm { flex: 1; min-width: 0; overflow: hidden; text-overflow: ellipsis; } .ppl .away { opacity: .55; } .ppl .tag { font-size: var(--fs-xs); color: var(--ink2); }
.share code { user-select: all; }

/* ---- floating things: alerts, menu, toasts, dialogs */
#alerts { position: fixed; top: calc(var(--h-app) + 4px); right: 110px; width: min(360px, calc(100vw - 16px)); max-height: calc(100vh - 80px); overflow: auto; z-index: 45; display: none; background: var(--panel); border: 1px solid var(--rule); border-radius: var(--r-l); box-shadow: var(--shadow-l); padding: 0 0 6px; }
#alerts.show { display: block; } #alerts h2 { margin: 0; height: 28px; display: flex; align-items: center; padding: 0 var(--sp3); font-size: var(--fs-xs); font-weight: 600; letter-spacing: .06em; text-transform: uppercase; color: var(--ink2); border-bottom: 1px solid var(--rule); }
#alerts .none { color: var(--ink2); margin: 10px var(--sp3); line-height: 16px; }
.al { display: flex; align-items: flex-start; gap: 4px; border-bottom: 1px solid var(--rule); box-shadow: inset 3px 0 0 var(--warn); } .al.bad { box-shadow: inset 3px 0 0 var(--bad); }
.al .go { flex: 1; min-width: 0; border: 0; background: none; text-align: left; padding: 8px 6px 8px var(--sp3); line-height: 16px; color: var(--ink2); } .al .go:hover b { text-decoration: underline; } .al .go b { display: block; color: var(--ink); font-weight: 600; } .al .go em { white-space: nowrap; font-style: normal; color: var(--ink3); font-size: var(--fs-xs); }
.al .btn { flex: none; margin: 8px 4px 0 0; } .al .x { flex: none; border: 0; background: none; color: var(--ink3); font-size: 16px; line-height: 1; width: 24px; height: 24px; margin: 6px 4px 0 0; border-radius: var(--r-m); } .al .x:hover { background: var(--surface2); color: var(--ink); }
#alerts .snd { display: flex; align-items: center; gap: 7px; font-size: var(--fs-xs); color: var(--ink2); padding: 8px var(--sp3) 2px; cursor: pointer; } #alerts .snd input { margin: 0; }
#menu { position: fixed; background: var(--surface); border: 1px solid var(--rule); border-radius: var(--r-l); box-shadow: var(--shadow-l); padding: 4px; z-index: 40; display: none; min-width: 200px; max-height: calc(100vh - 16px); overflow: auto; max-width: min(340px, 94vw); }
#menu .mi { min-height: 26px; padding: 4px 8px; border-radius: var(--r-s); cursor: pointer; display: flex; align-items: center; gap: 8px; } #menu .mi:hover { background: var(--surface2); } #menu .mi:active { background: var(--press); } #menu .mi.pri { font-weight: 600; }
#menu .mi .r { margin-left: auto; padding-left: 14px; color: var(--ink3); font-size: var(--fs-xs); white-space: nowrap; }
#menu .no { padding: 6px 8px; color: var(--ink2); font-size: var(--fs-xs); line-height: 15px; } #menu .sep { height: 1px; background: var(--rule); margin: 4px; } #menu .mh { font-size: 10px; font-weight: 600; color: var(--ink3); padding: 5px 8px 2px; text-transform: uppercase; letter-spacing: .06em; }
#menu .mi .lt { display: flex; flex-direction: column; min-width: 0; line-height: 15px; } #menu .mi .lt small { color: var(--ink2); font-size: var(--fs-xs); white-space: normal; } #menu .mi .lt b { font-weight: 600; white-space: normal; }
#toasts { position: fixed; top: calc(var(--h-app) + var(--h-tool) + 8px); left: 50%; transform: translateX(-50%); display: flex; flex-direction: column; gap: 6px; z-index: 55; align-items: center; pointer-events: none; width: max-content; max-width: 94vw; }
.toast { pointer-events: auto; display: flex; align-items: center; gap: 10px; max-width: min(520px, 94vw); padding: 4px 4px 4px 12px; background: var(--surface); color: var(--ink); border: 1px solid var(--rule); border-left: 3px solid var(--accent); border-radius: var(--r-l); box-shadow: var(--shadow-l); line-height: 16px; overflow-wrap: anywhere; animation: tin .15s ease-out; } .toast > span { padding: 5px 0; }
.toast.err { border-left-color: var(--bad); } .toast.ok { border-left-color: var(--ok); }
@keyframes tin { from { opacity: 0; transform: translateY(-4px); } }
.toast .act, .toast.undo3 button { flex: none; height: var(--h-ctl); border: 1px solid var(--rule2); background: var(--surface); color: var(--ink); font-weight: 600; border-radius: var(--r-m); padding: 0 9px; white-space: nowrap; } .toast .act:hover, .toast.undo3 button:hover { background: var(--surface2); }
.toast .n { flex: none; background: var(--surface2); border-radius: var(--r-full); padding: 0 6px; font-size: var(--fs-xs); font-weight: 700; }
.toast .x { flex: none; align-self: flex-start; border: 0; background: none; color: var(--ink3); font-size: 16px; line-height: 1; width: 24px; height: 24px; border-radius: var(--r-m); } .toast .x:hover { background: var(--surface2); color: var(--ink); }
#modal { position: fixed; inset: 0; background: var(--veil); display: none; z-index: 50; align-items: center; justify-content: center; }
#modal.show { display: flex; }
#modal .box { background: var(--panel); border-radius: var(--r-l); border: 1px solid var(--rule); width: min(620px, 92vw); max-height: 86vh; overflow: auto; padding: 20px 24px; box-shadow: var(--shadow-l); line-height: 18px; font-size: var(--fs-m); }
#modal h2 { margin: 0 0 10px; font-size: 18px; line-height: 24px; font-weight: 600; } #modal p { margin: 8px 0; } #modal ol { padding-left: 20px; margin: 8px 0; } #modal li { margin: 4px 0; }
#modal .box.hp { width: min(780px, 94vw); padding: 0; display: flex; flex-direction: column; overflow: hidden; max-height: 92%; outline: none; } #modal .box.hp.wel { width: min(600px, 94vw); }
.hp-top { display: flex; align-items: center; gap: 12px; padding: 12px 10px 10px 20px; } #modal .hp-top h2 { margin: 0; font-size: var(--fs-l); flex: 1; } .hp-x { border: 0; background: none; font-size: 18px; line-height: 1; color: var(--ink2); width: 28px; height: 28px; border-radius: var(--r-m); } .hp-x:hover { background: var(--surface2); }
.hp-body { display: grid; grid-template-columns: 180px 1fr; min-height: 0; border-top: 1px solid var(--rule); height: 500px; } .hp-nav { background: var(--paper); border-right: 1px solid var(--rule); padding: 8px 6px; overflow: auto; }
.hp-nav button { display: block; width: 100%; border: 0; background: none; text-align: left; height: 28px; padding: 0 10px; border-radius: var(--r-m); color: var(--ink2); } .hp-nav button:hover { background: var(--surface2); } .hp-nav button.on { background: var(--accent-soft); color: var(--ink); font-weight: 600; box-shadow: inset 2px 0 0 var(--accent); }
.hp-main { overflow: auto; padding: 14px 22px 20px; min-width: 0; min-height: 0; outline: none; } #modal .hp-main h2 { font-size: var(--fs-l); margin: 0 0 8px; } .hp-main h4 { margin: 14px 0 4px; font-size: var(--fs-m); font-weight: 600; } .hp-main p { margin: 0 0 10px; max-width: 72ch; } .hp-main dl { margin: 0; } .hp-main dt { font-weight: 600; margin-top: 10px; } .hp-main dt:first-child { margin-top: 0; } .hp-main dd { margin: 2px 0 0; color: var(--ink2); }
.hp-keys { width: 100%; border-collapse: collapse; } .hp-keys th { text-align: left; font-size: var(--fs-xs); text-transform: uppercase; letter-spacing: .06em; color: var(--ink3); font-weight: 600; padding: 14px 0 4px; } .hp-keys tr:first-child th { padding-top: 0; } .hp-keys td { padding: 4px 0; bo)FBPAGE",
    R"FBPAGE(rder-top: 1px solid var(--rule); vertical-align: top; } .hp-keys td:first-child { width: 180px; padding-right: 12px; }
.hp kbd { font-size: var(--fs-xs); line-height: 16px; background: var(--surface); color: var(--ink); border-bottom-width: 2px; padding: 0 5px; border-radius: var(--r-s); }
.wel-in { padding: 0 20px 18px; overflow: auto; } .wel-in > p { margin: 0 0 10px; }
.wel-c { display: flex; width: 100%; gap: 12px; align-items: center; text-align: left; border: 1px solid var(--rule); background: var(--surface); border-radius: var(--r-l); padding: 10px 12px; margin: 6px 0; line-height: 16px; }
.wel-c:hover:not(:disabled) { border-color: var(--accent-line); background: var(--accent-soft); } .wel-c:disabled { cursor: default; background: none; color: var(--ink2); }
.wel-c > span:first-child { flex: none; width: 32px; height: 32px; border-radius: var(--r-l); display: grid; place-items: center; font-size: 16px; color: #fff; background: var(--wc); } .wel-c:disabled > span:first-child { opacity: .4; }
.wel-c b { display: block; font-size: var(--fs-m); font-weight: 600; } .wel-c small { font-size: var(--fs-s); color: var(--ink2); } .wel-c kbd { margin-left: auto; }
.wel-f { display: flex; align-items: center; gap: 12px; flex-wrap: wrap; margin-top: 12px; color: var(--ink2); } .wel-f .grow { flex: 1; min-width: 200px; }
#whoami { position: fixed; left: 50%; bottom: 40px; transform: translateX(-50%); z-index: 60; background: var(--surface); color: var(--ink); border: 1px solid var(--rule); border-radius: var(--r-l); box-shadow: var(--shadow-l); padding: 8px 10px; display: none; gap: 8px; align-items: center; max-width: 94vw; flex-wrap: wrap; }
#whoami.show { display: flex; } #whoami input { width: 12em; }
#join { position: fixed; inset: 0; z-index: 90; background: var(--veil); display: none; align-items: center; justify-content: center; }
#join.show { display: flex; } #join .box { background: var(--panel); color: var(--ink); border: 1px solid var(--rule); border-radius: var(--r-l); padding: 18px 20px; max-width: 360px; width: 92vw; box-shadow: var(--shadow-l); } #join h3 { font-size: var(--fs-l); font-weight: 600; } #join input { width: 100%; margin: 4px 0 10px; } #join label { color: var(--ink2); } #join .err { color: var(--bad-ink); min-height: 16px; }

/* ---- narrower screens */
@media (max-width: 1400px) { :root { --w-browser: 228px; --w-insp: 300px; } .tool { min-width: 42px; padding: 0 4px; } }
@media (max-width: 1180px) { :root { --w-insp: 280px; } #brand #sitetime, #connText { display: none; } .tool kbd { display: none; } .tgroup .cap { display: none; } }
@media (min-width: 2200px) { :root { --w-browser: 280px; --w-insp: 360px; --h-dock: 132px; } }
.sheetx, #treeBtn { display: none; }
/* ---- a phone or a narrow window: the map fills the screen, the browser and the inspector are sheets from the bottom */
@media (max-width: 860px) {
  #app { grid-template-columns: minmax(0, 1fr); grid-template-rows: 40px 40px minmax(0, 1fr) auto; grid-template-areas: "app" "tool" "canvas" "dock"; }
  #statusbar { display: none; }
  #top { gap: 4px; padding: 0 4px 0 8px; } #brand b { font-size: var(--fs-s); } #status { margin-right: 0; } #helpBtn, #themeBtn, #undoBtn { display: none; }
  #toolbar { padding: 0 4px; gap: 4px; align-items: center; }
  #ws { width: auto; flex: 1; border: 0; padding: 0; } #ws .cap { display: none; } #ws .seg button { height: 28px; }
  #tools { display: none; } #toolsBtn, #treeBtn { display: inline-flex; height: 30px; }
  #tools.sheet { display: grid; grid-template-columns: repeat(4, 1fr); gap: 4px; position: fixed; left: 6px; right: 6px; bottom: 6px; z-index: 80; padding: 10px; background: var(--panel); border: 1px solid var(--rule); border-radius: var(--r-l); box-shadow: var(--shadow-l); max-height: 70vh; overflow: auto; }
  #tools.sheet .tgroup { display: contents; } #tools.sheet .tgroup .tg { display: contents; } #tools.sheet .cap { display: none; }
  #tools.sheet .tool { height: 52px; font-size: var(--fs-xs); border-color: var(--rule); } #tools.sheet kbd { display: none; } #tools.sheet #placesBtn { display: none; } #tools.sheet #placeMenu { display: contents; } #tools.sheet #placeMenu .tool { flex-direction: column; justify-content: center; height: 52px; }
  #app[data-ws=plan] #tools.sheet .tgroup[data-for=run], #app[data-ws=run] #tools.sheet .tgroup[data-for=plan] { display: none; }
  #browser, #inspector { position: fixed; left: 0; right: 0; bottom: 0; z-index: 30; height: 52vh; border: 1px solid var(--rule); border-radius: var(--r-l) var(--r-l) 0 0; box-shadow: var(--shadow-l); display: none; }
  #app.tree-open #browser { display: flex; } #app.insp-open #inspector { display: flex; } #app.tree-open #inspector { display: none; }
  .sheetx { display: inline-flex !important; margin-left: auto; }
  #dock { height: auto; max-height: 34vh; } #dock.open .dbody { display: block; flex: 0 1 auto; } #dock:not(.open) .dbody { display: none; } #dock.shut { height: auto; }
  #app.insp-open #dock, #app.tree-open #dock { display: none; }
  #strip { top: 6px; max-width: calc(100% - 60px); } .kp { min-width: 0; padding: 3px 8px 4px; } .kp b { font-size: 16px; line-height: 18px; } .kp.rate { min-width: 110px; } .kp.opt { display: none; }
  #hint { left: 6px; right: 6px; width: auto; top: 6px; } .st3 .s:not(.on) { display: none; } .hb3 kbd { display: none; }
  #mapctl { bottom: 6px; } #mapctl .ibtn { width: 34px; height: 34px; }
  #stopall { height: 30px; } #alertText .w { display: none; }
  .hl-row { grid-template-columns: 84px minmax(0, 1fr) 84px; gap: 8px; padding: 0 8px; }
  #settings { grid-area: canvas; grid-row: 3 / 5; padding: var(--sp2); } .sheet > h2 { flex-wrap: wrap; } .sheet > h2 .find { width: 100%; margin: 4px 0 0; }
  .hp-body { grid-template-columns: 1fr; grid-template-rows: auto 1fr; } .hp-nav { display: flex; gap: 4px; border-right: 0; border-bottom: 1px solid var(--rule); padding: 6px; } .hp-nav button { width: auto; flex: none; white-space: nowrap; }
  .hp-main { padding: 12px 14px; } .wel-in { padding: 0 14px 14px; } .hp-keys td:first-child { width: 120px; } .wel-c kbd { display: none; }
  .trow, #layerList > label { height: 36px; } .btn { height: 32px; } .btn.sm { height: 30px; } .ibtn { min-width: 32px; height: 32px; }
  #alerts { right: 6px; left: 6px; width: auto; }
}
@media (max-width: 480px) { #brand #sitetime { display: none; } #stopall { padding: 0 8px; } #status #connText { display: none; } }
@media (hover: none) { #coords { display: none; } }

/* ---- the haul line alone (/?strip=1), for a small window over the game */
.strip-only, .strip-only body { background: var(--panel); }
.strip-only body > :not(#app):not(#join):not(script) { display: none !important; }
.strip-only #app { display: flex; flex-direction: column; height: 100%; }
.strip-only #app > :not(#dock) { display: none !important; }
.strip-only #dock { display: flex !important; flex: 1; height: auto; border: 0; }
.strip-only #dock .dtabs, .strip-only #log { display: none !important; }
.strip-only #dock .dbody { display: flex !important; flex-direction: column; overflow: hidden; }
.strip-only #haul { display: flex !important; flex: 1; justify-content: center; }
.strip-only .hl-row { flex: 1 1 0; min-height: 0; }
</style>
</head>
<body>
<div id="app" data-ws="run">
  <header id="top">
    <div id="brand"><b>Fleet Board</b><span id="sitetime">Dirt Town</span></div>
    <button class="ibtn" id="undoBtn" title="Undo (Ctrl+Z)" aria-label="Undo" disabled><svg class="ic" aria-hidden="true"><use href="#i-undo"/></svg></button>
    <div id="topright">
      <span id="status" title="Connection to the game"><span class="conn" id="conn"></span><span id="connText">Connecting…</span></span>
      <button class="ibtn" id="people" title="Who is on the board"><svg class="ic" aria-hidden="true"><use href="#i-people"/></svg><span class="dot"></span><span id="peopleText"></span></button>
      <button class="ibtn" id="alertBtn" aria-haspopup="true" aria-expanded="false" aria-controls="alerts" aria-label="Nothing needs you"><svg class="ic" aria-hidden="true"><use href="#i-bell"/></svg><span id="alertText"></span></button>
      <button class="ibtn" id="themeBtn" title="Light or dark (the choice is kept in this browser)" aria-label="Switch between light and dark"><svg class="ic" aria-hidden="true"><use href="#i-theme"/></svg></button>
      <button class="ibtn" id="helpBtn" title="How it works (?)" aria-label="Help"><svg class="ic" aria-hidden="true"><use href="#i-help"/></svg></button>
      <button id="stopall" title="Stop every job and brake every machine the board drives (Shift+Esc)"><i aria-hidden="true"></i><span id="stopText">STOP ALL</span></button>
    </div>
  </header>

  <div id="toolbar">
    <div id="ws"><span class="cap">Workspace</span>
      <div class="seg" role="tablist" aria-label="Workspace">
        <button role="tab" data-ws="plan" aria-selected="false" title="Draw the site: places, roads, keep-out zones (1)">Plan</button>
        <button role="tab" data-ws="run" aria-selected="true" title="Run the jobs and watch the fleet (2)">Run</button>
        <button role="tab" data-ws="settings" aria-selected="false" title="How machines drive, tip and keep apart (3)">Settings</button>
      </div>
    </div>
    <button class="ibtn" id="treeBtn" aria-expanded="false" title="Jobs, fleet, places and map layers" aria-label="Browser"><svg class="ic" aria-hidden="true"><use href="#i-list"/></svg></button>
    <button class="ibtn" id="toolsBtn" aria-expanded="false" aria-controls="tools" title="Tools"><svg class="ic" aria-hidden="true"><use href="#i-tools"/></svg>Tools</button>
    <div id="tools" role="toolbar" aria-label="Tools">
      <div class="tgroup" data-for="both"><div class="tg">
        <button class="tool on" data-tool="select" title="Select and move (V)"><svg class="ic" aria-hidden="true"><use href="#i-select"/></svg><span class="lbl">Select</span><kbd>V</kbd></button>
        <button class="tool" data-tool="send" title="Send a machine to any point: click where, drag to set the way it faces (G)"><svg class="ic" aria-hidden="true"><use href="#i-send"/></svg><span class="lbl">Send</span><kbd>G</kbd></button>
      </div><span class="cap">Select</span></div>
      <div class="tgroup" data-for="plan"><div class="tg">
        <button class="tool" data-tool="dig" title="Dig here: a loader digs where you press; drag towards the pile (D)"><span class="sw" style="--c:var(--dig)">D</span><span class="lbl">Dig</span><kbd>D</kbd></button>
        <button class="tool" data-tool="load" title="Load spot: where trucks stand to be loaded; drag the way they drive in (L)"><span class="sw" style="--c:var(--load)">L</span><span class="lbl">Load</span><kbd>L</kbd></button>
        <button class="tool" data-tool="dump" title="Dump spot: where trucks tip; drag the way they drive in (U)"><span class="sw" style="--c:var(--dump)">U</span><span class="lbl">Dump</span><kbd>U</kbd></button>
        <button class="tool" data-tool="fill" title="Fill site: click its corners and double-click, or drag a box. Trucks tip over all of it, a spot at a time (I)"><span class="sw" style="--c:var(--fill)">I</span><span class="lbl">Fill site</span><kbd>I</kbd></button>
        <button class="tool" data-tool="park" title="Park: a place to park machines (P)"><span class="sw" style="--c:var(--park)">P</span><span class="lbl">Park</span><kbd>P</kbd></button>
        <button class="tool" data-tool="site" title="Ore site: a loader digs out the whole area, point by point. Click its corners, or drag a rectangle (A)"><span class="sw" style="--c:var(--ore)">A</span><span class="lbl">Ore site</span><kbd>A</kbd></button>
      </div><span class="cap">Places</span></div>
      <div class="tgroup" data-for="plan"><div class="tg">
        <button class="tool" data-tool="road" title="Road: click along it, double-click to finish (R)"><svg class="ic" aria-hidden="true"><use href="#i-road"/></svg><span class="lbl">Road</span><kbd>R</kbd></button>
        <button class="tool" data-tool="way" title="Waypoint: a point a job's trucks must pass, set in the job. Drag to set the way they face there (W)"><span class="sw dia" style="--c:var(--way)"></span><span class="lbl">Waypoint</span><kbd>W</kbd></button>
      </div><span class="cap">Roads</span></div>
      <div class="tgroup" data-for="plan"><div class="tg">
        <button class="tool" data-tool="keepout" title="Keep out: no machine the board drives goes in. Click its corners and double-click, or drag a box (K)"><span class="sw" style="--c:var(--keepout)">K</span><span class="lbl">Keep out</span><kbd>K</kbd></button>
      </div><span class="cap">Zones</span></div>
      <div class="tgroup" data-for="plan"><div class="tg">
        <a class="tool" data-cmd="save" id="planSave" href="/api/plan" download="fleet_plan.json" title="Save a copy of the plan (places, roads, jobs, driving settings) as a file"><svg class="ic" aria-hidden="true"><use href="#i-save"/></svg><span class="lbl">Save copy</span></a>
        <label class="tool" data-cmd="load" tabindex="0" role="button" title="Load a plan from a file: it takes the place of the plan you have now"><svg class="ic" aria-hidden="true"><use href="#i-open"/></svg><span class="lbl">Load</span><input type="file" accept=".json" data-import="1"></label>
      </div><span class="cap">Plan file</span></div>
      <div class="tgroup" data-for="run"><div class="tg">
        <button class="tool" data-cmd="newjob" title="New haul job: trucks go round between a load spot and a dump spot"><svg class="ic" aria-hidden="true"><use href="#i-haul"/></svg><span class="lbl">Haul job</span></button>
        <button class="tool" data-cmd="grade" title="Grading job: a dozer grades a road in passes"><svg class="ic" aria-hidden="true"><use href="#i-grade"/></svg><span class="lbl">Grading</span></button>
        <button class="tool" data-cmd="feed" title="Feed a dig face: a dozer pushes material up to a loader's dig place"><svg class="ic" aria-hidden="true"><use href="#i-feed"/></svg><span class="lbl">Feed face</span></button>
        <button class="tool" data-cmd="clear" title="Clear trees: a dozer knocks down the trees on and beside a road"><svg class="ic" aria-hidden="true"><use href="#i-tree"/></svg><span class="lbl">Clear trees</span></button>
        <button class="tool" data-cmd="roll" title="Roll a road: a roller drives it in overlapping strips"><svg class="ic" aria-hidden="true"><use href="#i-roll"/></svg><span class="lbl">Roll road</span></button>
        <div class="tgrp" id="placeGrp">
          <button class="tool" id="placesBtn" aria-haspopup="true" aria-expanded="false" aria-controls="placeMenu" title="Put a place on the map: dig, load, dump, fill, park, ore site"><span class="sw" id="placesSw" style="--c:var(--dump)"></span><span class="lbl" id="placesLbl">Places</span><span class="car" aria-hidden="true">&#x25BE;</span></button>
          <div id="placeMenu" role="menu" aria-label="Places">
            )FBPAGE",
    R"FBPAGE(<button class="tool" role="menuitem" data-tool="dig" title="A loader digs here: drag towards the pile (D)"><span class="sw" style="--c:var(--dig)">D</span><span class="lbl">Dig here</span><kbd>D</kbd></button>
            <button class="tool" role="menuitem" data-tool="load" title="Where trucks stand to be loaded: drag the way they drive in (L)"><span class="sw" style="--c:var(--load)">L</span><span class="lbl">Load spot</span><kbd>L</kbd></button>
            <button class="tool" role="menuitem" data-tool="dump" title="Where trucks tip: drag the way they drive in (U)"><span class="sw" style="--c:var(--dump)">U</span><span class="lbl">Dump spot</span><kbd>U</kbd></button>
            <button class="tool" role="menuitem" data-tool="fill" title="A fill site: click its corners and double-click, or drag a box (I)"><span class="sw" style="--c:var(--fill)">I</span><span class="lbl">Fill site</span><kbd>I</kbd></button>
            <button class="tool" role="menuitem" data-tool="park" title="A place to park machines (P)"><span class="sw" style="--c:var(--park)">P</span><span class="lbl">Park</span><kbd>P</kbd></button>
            <button class="tool" role="menuitem" data-tool="site" title="An ore site: a loader digs out the whole area (A)"><span class="sw" style="--c:var(--ore)">A</span><span class="lbl">Ore site</span><kbd>A</kbd></button>
          </div>
        </div>
      </div><span class="cap">Jobs</span></div>
      <div class="tgroup" data-for="run"><div class="tg">
        <button class="tool" data-cmd="startall" title="Start every haul job that is set up, and let paused ones go on"><svg class="ic" aria-hidden="true"><use href="#i-play"/></svg><span class="lbl">Start all</span></button>
        <button class="tool" data-cmd="pauseall" title="Pause every running haul job (Space pauses the selected machine's job)"><svg class="ic" aria-hidden="true"><use href="#i-pause"/></svg><span class="lbl">Pause all</span></button>
      </div><span class="cap">All jobs</span></div>
    </div>
  </div>

  <div id="side">
    <aside id="browser" class="panel" aria-label="Browser">
      <div class="phead"><span class="grow" id="browserTitle">Browser</span><button class="ibtn" id="foldAll" title="Fold every group" aria-label="Fold every group"><svg class="ic" aria-hidden="true"><use href="#i-fold"/></svg></button><button class="ibtn sheetx" data-sheetx="tree" aria-label="Close">&times;</button></div>
      <label class="find"><svg class="ic" aria-hidden="true"><use href="#i-search"/></svg><input type="search" id="treeFind" placeholder="Find a machine, place or road" aria-label="Find a machine, place or road" title="Find (/)" autocomplete="off" spellcheck="false"></label>
      <div class="pbody" id="browserBody">
        <div id="pane" role="tree" aria-label="Jobs, fleet and the plan"></div>
        <div id="layers"><button id="layerHead" aria-expanded="true">Map layers</button><div id="layerList"></div></div>
      </div>
    </aside>
    <aside id="inspector" class="panel" aria-label="Selected">
      <div class="phead"><span class="grow" id="inspHead">Inspector</span><button class="ibtn sheetx" data-sheetx="insp" aria-label="Close">&times;</button></div>
      <section id="insp"></section>
    </aside>
  </div>

  <main id="mapwrap">
    <canvas id="ground" aria-hidden="true"></canvas><canvas id="map" tabindex="0" role="application" aria-roledescription="site map" aria-label="Site map. Arrow keys or [ and ] pick the machines one after another; ? lists the keys."></canvas><div id="sr" class="vh" aria-live="polite"></div>
    <div id="banner"></div>
    <div id="north" class="float" aria-label="north is up"><svg viewBox="0 0 26 26" aria-hidden="true"><path d="M13 3l5 12H8z" fill="var(--bad)"/><path d="M13 23l-4-8h8z" fill="var(--rule2)"/></svg></div>
    <div id="strip" class="float" role="group" aria-label="The fleet at a glance"></div>
    <div id="hint" class="float" role="status"></div>
    <div id="tip"></div>
    <div id="mapctl" class="float" role="toolbar" aria-label="Map view">
      <button class="ibtn" id="zin" title="Zoom in (+)" aria-label="Zoom in"><svg aria-hidden="true" viewBox="0 0 16 16"><path d="M8 3v10M3 8h10"/></svg></button><button class="ibtn" id="zout" title="Zoom out (−)" aria-label="Zoom out"><svg aria-hidden="true" viewBox="0 0 16 16"><path d="M3 8h10"/></svg></button><button class="ibtn" id="zfit" title="Whole site (0)" aria-label="Show the whole site"><svg aria-hidden="true" viewBox="0 0 16 16"><path d="M2.5 6V2.5H6M10 2.5h3.5V6M13.5 10v3.5H10M6 13.5H2.5V10"/></svg></button>
      <span class="sep"></span>
      <button class="ibtn" id="bFollow" title="Follow the selected machine (F)" aria-label="Follow the selected machine"><svg aria-hidden="true" viewBox="0 0 16 16"><circle cx="8" cy="8" r="3.5"/><path d="M8 1.5v3M8 11.5v3M1.5 8h3M11.5 8h3"/></svg></button><button class="ibtn" id="bTrails" title="Where machines have driven (T)" aria-label="Show where machines have driven"><svg aria-hidden="true" viewBox="0 0 16 16"><path d="M3 13.5c0-3.5 3.5-3 5-5.5s1-5.5 5-5.5" stroke-dasharray="2 2.2"/></svg></button><button class="ibtn" id="bLabels" title="Names on the map" aria-label="Names on the map"><svg aria-hidden="true" viewBox="0 0 16 16"><path d="M2.5 4.5h7l4 3.5-4 3.5h-7z"/></svg></button>
    </div>
  </main>

  <section id="settings" aria-label="Settings"><div class="sheet"><h2>Settings<label class="find"><svg class="ic" aria-hidden="true"><use href="#i-search"/></svg><input type="search" id="setFind" placeholder="Find a setting" aria-label="Find a setting" title="Find (/)" autocomplete="off" spellcheck="false"></label></h2><div class="set-in" id="setBody"></div></div></section>

  <div id="dock" data-tab="haul">
    <div class="dtabs" role="tablist" aria-label="Bottom panel">
      <button class="dtab" role="tab" data-dock="haul" aria-selected="true">Haul line</button><button class="dtab" role="tab" data-dock="log" aria-selected="false">Log</button>
      <span class="last" id="logLast" title="Open the log"></span>
      <span id="logFilter" role="group" aria-label="What the log shows"><button data-lf="all" aria-pressed="true">All</button><button data-lf="bad" aria-pressed="false">Problems</button></span>
      <button class="ibtn" id="logArrow" aria-label="Fold the bottom panel" aria-expanded="true"><svg viewBox="0 0 10 10" aria-hidden="true"><path d="M2 3.5l3 3 3-3"/></svg></button>
    </div>
    <div class="dbody"><div id="haul" role="group" aria-label="Haul line: each truck between the load and the tip"></div><div id="log"><div class="lines" id="logLines"></div></div></div>
  </div>

  <footer id="statusbar"><span id="sbConn"><span class="conn" id="conn2"></span><span id="sbConnText">Connecting…</span></span><span id="siteClock"></span><span class="grow" id="shint"></span><span id="coords"></span><span id="scale"></span><span id="zoomPct" title="Zoom: 100% shows the whole site"></span></footer>
</div>
<div id="alerts" role="dialog" aria-label="What needs you"></div>
<div id="toasts"></div><div id="say" class="sr" role="status"></div><div id="sayNow" class="sr" role="alert"></div>
<div id="menu"></div>
<div id="modal"><div class="box" id="modalBox"></div></div>
<div id="whoami" role="dialog" aria-label="Your name"><label for="whoName">Your name, so that the others see who does what:</label><input id="whoName" maxlength="24" autocomplete="nickname"><button class="btn sm pri" id="whoOk">OK</button><button class="btn sm" id="whoLater">Later</button></div>
<div id="join" role="dialog" aria-label="Join the board"><form class="box" id="joinForm"><h3 style="margin-top:0">This board needs a PIN</h3><p class="muted">Ask the host for it: it is in Settings, Sharing, on the game's computer.</p><label for="joinName">Your name</label><input id="joinName" maxlength="24" autocomplete="nickname"><label for="joinPin">PIN</label><input id="joinPin" autocomplete="off" inputmode="text"><div class="err" id="joinErr"></div><button class="btn pri" type="submit">Join</button></form></div>
<svg width="0" height="0" style="position:absolute" aria-hidden="true"><defs>
  <symbol id="i-select" viewBox="0 0 16 16"><path d="M3.5 2.5l8.5 4.5-3.7 1 2.2 4.3-1.5.8L6.8 8.8 4 11.5z"/></symbol>
  <symbol id="i-send" viewBox="0 0 16 16"><path d="M4 14V2.5M4 3h8l-2 2.5 2 2.5H4"/></symbol>
  <symbol id="i-road" viewBox="0 0 16 16"><path d="M4.5 14L6.5 2M11.5 14L9.5 2M8 3.5v2M8 7.5v2M8 11.5v2"/></symbol>
  <symbol id="i-bell" viewBox="0 0 16 16"><path d="M3.2 11.5c1-1 1.3-2.2 1.3-4.2a3.5 3.5 0 0 1 7 0c0 2 .3 3.2 1.3 4.2zM6.7 13.8a1.5 1.5 0 0 0 2.6 0"/></symbol>
  <symbol id="i-people" viewBox="0 0 16 16"><circle cx="6" cy="5.5" r="2.3"/><path d="M1.8 13c.4-2.4 2-3.6 4.2-3.6s3.8 1.2 4.2 3.6M11 3.5a2.2 2.2 0 0 1 0 4.2M12.3 9.8c1.1.5 1.8 1.6 2 3.2"/></symbol>
  <symbol id="i-theme" viewBox="0 0 16 16"><circle cx="8" cy="8" r="5.5"/><path d="M8 2.5v11a5.5 5.5 0 0 0 0-11z" fill="currentColor"/></symbol>
  <symbol id="i-help" viewBox="0 0 16 16"><circle cx="8" cy="8" r="6"/><path d="M6.3 6.3a1.8 1.8 0 1 1 2.6 1.6c-.6.3-.9.7-.9 1.3M8 11.3v.2"/></symbol>
  <symbol id="i-search" viewBox="0 0 16 16"><circle cx="7" cy="7" r="4"/><path d="M10 10l3.5 3.5"/></symbol>
  <symbol id="i-eye" viewBox="0 0 16 16"><path d="M1.5 8S4 3.5 8 3.5 14.5 8 14.5 8 12 12.5 8 12.5 1.5 8 1.5 8z"/><circle cx="8" cy="8" r="2"/></symbol>
  <symbol id="i-eyeoff" viewBox="0 0 16 16"><path d="M3 3l10 10M6.2 4a6 6 0 0 1 1.8-.5c4 0 6.5 4.5 6.5 4.5a11 11 0 0 1-2 2.4M9.8 12a6 6 0 0 1-1.8.5C4 12.5 1.5 8 1.5 8a11 11 0 0 1 2-2.4"/></symbol>
  <symbol id="i-chev" viewBox="0 0 10 10"><path d="M2 3.5l3 3 3-3"/></symbol>
  <symbol id="i-fold" viewBox="0 0 16 16"><path d="M3 4h10M3 8h10M3 12h10"/></symbol>
  <symbol id="i-list" viewBox="0 0 16 16"><path d="M2.5 4h1M2.5 8h1M2.5 12h1M6 4h7.5M6 8h7.5M6 12h7.5"/></symbol>
  <symbol id="i-tools" viewBox="0 0 16 16"><path d="M3 13l5.5-5.5M8.5 7.5a3 3 0 1 1 3 3M3 3h4v4H3z"/></symbol>
  <symbol id="i-play" viewBox="0 0 16 16"><path d="M5 3.5l7 4.5-7 4.5z"/></symbol>
  <symbol id="i-pause" viewBox="0 0 16 16"><path d="M5.5 3.5v9M10.5 3.5v9"/></symbol>
  <symbol id="i-haul" viewBox="0 0 16 16"><path d="M1.5 10.5V6l6-1.5v6M7.5 6.5H11l2.5 2.5v1.5h-12"/><circle cx="4.5" cy="11.5" r="1.5"/><circle cx="11" cy="11.5" r="1.5"/></symbol>
  <symbol id="i-grade" viewBox="0 0 16 16"><path d="M2 12.5h12M3.5 12.5v-5h5l2 2.5v2.5M10.5 7l3 5.5"/></symbol>
  <symbol id="i-feed" viewBox="0 0 16 16"><path d="M2 13h12M9 13l2.5-6 2.5 6M2.5 9h5M5.5 7l2 2-2 2"/></symbol>
  <symbol id="i-tree" viewBox="0 0 16 16"><path d="M8 2l4 5.5H9.8l3 4H3.2l3-4H4zM8 11.5V14"/></symbol>
  <symbol id="i-roll" viewBox="0 0 16 16"><circle cx="5" cy="10.5" r="3"/><path d="M8 10.5h5.5v-4H9L8 8M2 13.5h12"/></symbol>
  <symbol id="i-save" viewBox="0 0 16 16"><path d="M8 2.5v8M5 7.5l3 3 3-3M3 13.5h10"/></symbol>
  <symbol id="i-open" viewBox="0 0 16 16"><path d="M8 10.5v-8M5 5.5l3-3 3 3M3 13.5h10"/></symbol>
  <symbol id="i-undo" viewBox="0 0 16 16"><path d="M5.5 3L2.5 6l3 3M2.5 6h7a3.5 3.5 0 0 1 0 7H6"/></symbol>
</defs></svg>

<script>
// several people on one board: every request of this page carries its token (who it is) and what it is doing right now
const team = { token: sessionStorage.fbToken || "", doing: "", hello: null, asked: false, seq: -1 };
{ const f0 = window.fetch.bind(window); window.fetch = (u, o = {}) => { if (typeof u === "string" && u.startsWith("/api/")) { const h = new Headers(o.headers || {}); if (team.token) h.set("X-Fleet-Token", team.token); if (team.doing) h.set("X-Fleet-Doing", encodeURIComponent(team.doing)); o = { ...o, headers: h }; } return f0(u, o); }; }
"use strict";
// ======================================================================================================== state
const S = { machines: [], places: [], roads: [], links: [], jobs: [], rolls: [], sections: [], settings: {}, log: [], t: 0, seated: "", host: true };
const prev = new Map();          // machine name -> {x,z,h,at} for smooth movement between polls
let trails = {};
let connected = false, lastOk = 0, fullAt = 0, needFull = true, everConnected = false;
const ui = {
  tab: "fleet", ws: /^(plan|run)$/.test(localStorage.fbWs || "") ? localStorage.fbWs : "run", tool: "select", sel: null,   // sel: {type:'machine'|'place'|'road', id}
  oneLane: true, roadPts: [], split: null, fillPts: [], pick: null,     // pick: {job, field} — the next place made or clicked goes into that job
  sendWho: null,                              // the machine the Send tool sends
  digLoader: null, follow: false, trails: localStorage.fbTrails !== "0", flip: localStorage.fbFlip === "1",
  labels: localStorage.fbLabels !== "0", lab: null, hover: null, logOpen: false, dock: localStorage.fbDock === "log" ? "log" : "haul", dockShut: localStorage.fbDockShut === "1",
};
const view = { cx: 0, cz: 0, s: 2.2, fitted: false };
const KIND_COLOR = { roller: "#7b6fd0", loader: "#f2b705", hauler: "#e8702a", truck: "#2a9d8f", dozer: "#8a9a1e", excavator: "#b5651d", other: "#9aa0a6", person: "#2b2b2b" };
// each machine its own hue within its kind's family, the same on every page and every visit: its body, its way ahead, its
// trail, its label and its row in the lists. The number in its name picks a step; a name without one, a hash of it
const hueCache = new Map(), HUE_STEP = [[0, 0], [-12, 14], [10, -14], [-4, 22], [14, 6], [-14, -6], [4, -20], [-8, 8]];
function hueOf(m) {
  if (!m) return "#9aa0a6"; const key = m.kind + "|" + m.name; let c = hueCache.get(key); if (c) return c;
  const base = KIND_COLOR[m.kind] || KIND_COLOR.other, n = /(\d+)\D*$/.exec(m.name), i = n ? +n[1] : [...m.name].reduce((a, ch) => (a * 31 + ch.charCodeAt(0)) >>> 0, 7);
  const [h, s0, l] = hexHsl(base), [dh, dl] = HUE_STEP[i % HUE_STEP.length];
  c = hslHex(h + (m.kind === "other" || m.kind === "person" ? 0 : dh), s0, Math.max(28, Math.min(68, l + dl))); hueCache.set(key, c); return c;
}
function hexHsl(hex) {
  const v = parseInt(hex.slice(1), 16), r = (v >> 16) / 255, g = ((v >> 8) & 255) / 255, b = (v & 255) / 255, mx = Math.max(r, g, b), mn = Math.min(r, g, b), l = (mx + mn) / 2, d = mx - mn;
  if (!d) return [0, 0, l * 100];
  const s = d / (1 - Math.abs(2 * l - 1)), h = mx === r ? ((g - b) / d + 6) % 6 : mx === g ? (b - r) / d + 2 : (r - g) / d + 4;
  return [h * 60, s * 100, l * 100];
}
function hslHex(h, s, l) {
  s /= 100; l /= 100; const k = (n) => (n + h / 30) % 12, a = s * Math.min(l, 1 - l), f = (n) => Math.round(255 * (l - a * Math.max(-1, Math.min(k(n) - 3, 9 - k(n), 1))));
  return "#" + [f(0), f(8), f(4)].map((x) => x.toString(16).padStart(2, "0")).join("");
}
const PLACE_COLOR = { dig: "#8a5a2b", load: "#2f6fb3", dump: "#d0702a", park: "#6b6f76", fill: "#a8762e" };
const GEO = { loader: { lf: 1.76, lr: 1.76, w: 2.6, nose: 3.6, tail: 3.0 }, hauler: { lf: 1.9, lr: 3.0, w: 2.9, nose: 1.6, tail: 4.6 },
              truck: { lf: 4.2, lr: 0, w: 2.5, nose: 1.5, tail: 3.8 }, dozer: { lf: 0, lr: 0, w: 3.6, nose: 3.2, tail: 3.2 },
 )FBPAGE",
    R"FBPAGE(             excavator: { lf: 0, lr: 0, w: 3.4, nose: 3.0, tail: 3.0 }, roller: { lf: 1.51, lr: 1.48, w: 2.3, nose: 1.4, tail: 1.6 }, other: { lf: 0, lr: 0, w: 2.4, nose: 2.0, tail: 2.0 } };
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
const roadById = (id) => allRoads().find((r) => r.id === id);
// how far along a road (m from its start) the point nearest to w is
function roadAt(r, w) { let best = 1e18, at = 0, run = 0; for (let i = 0; i + 1 < r.pts.length; i++) { const [ax, az] = r.pts[i], [bx, bz] = r.pts[i + 1], dx = bx - ax, dz = bz - az, L = Math.hypot(dx, dz) || 1e-9, t = Math.max(0, Math.min(1, ((w[0] - ax) * dx + (w[1] - az) * dz) / (L * L))), d = Math.hypot(ax + dx * t - w[0], az + dz * t - w[1]); if (d < best) { best = d; at = run + t * L; } run += L; } return at; }
const isTruck = (m) => m && (m.kind === "hauler" || m.kind === "truck");

// Every road is one kind of thing, whether it was staked in the game with grade sticks or drawn here: State lists them
// together. A mod older than this page lists only the drawn ones; the staked ones then come from /api/features.
let roadList = [], roadsOf = null, builtOf = null;
const isStaked = (r) => r.src === "game" || r.id < 0;
function allRoads() {
  if (roadsOf === S.roads && builtOf === ground.built) return mapHide ? hideRoads(roadList) : roadList;
  roadsOf = S.roads; builtOf = ground.built;
  const copied = new Set(S.roads.filter((r) => !isStaked(r) && r.from != null).map((r) => String(r.from)));   // a game road copied to the board: the copy stands for it
  roadList = S.roads.filter((r) => !(isStaked(r) && r.key != null && copied.has(String(r.key))));
  if (!S.roads.some(isStaked)) for (const r of ground.built) r.runs.forEach((run, i) => { if (run.length > 1) roadList.push({ id: -(r.area * 100 + i + 1), src: "game", old: true, name: `Road ${r.area + 1}`, oneLane: true, pts: run.map((p) => [p[0], p[1]]) }); });
  // no two roads show the same name: a later one gets the next free number
  const used = new Set(); let n = 1;
  for (const r of roadList) { if (r.name && !used.has(r.name)) { r.label = r.name; used.add(r.name); } else r.label = null; }
  for (const r of roadList) if (!r.label) { while (used.has("Road " + n)) n++; r.label = "Road " + n; used.add(r.label); }
  return mapHide ? hideRoads(roadList) : roadList;
}
// things hidden with the eyes of the browser leave the map: while it is drawn, and while a click looks for what is under it
let mapHide = false, hideOf = null, hideList = null, hideRev = 0, hideAt = -1;
function hideRoads(list) { const at = hideRev + "|" + inspKey(); if (hideOf !== list || hideAt !== at) { hideOf = list; hideAt = at; hideList = list.filter((r) => shownOrSel("road", r.id)); } return hideList; }
const shownOrSel = (type, id) => shown(type, id) || !!(ui.sel && ui.sel.type === type && ui.sel.id === id);
function withHidden(fn) {
  if (!hiddenOn.size || mapHide) return fn();
  const keep = { machines: S.machines, places: S.places, keepOuts: S.keepOuts, sites: S.sites };
  S.machines = keep.machines.filter((m) => shownOrSel("machine", m.name)); S.places = keep.places.filter((p) => shownOrSel("place", p.id));
  if (keep.keepOuts) S.keepOuts = keep.keepOuts.filter((k) => shownOrSel("keepout", k.id)); if (keep.sites) S.sites = keep.sites.filter((x) => shownOrSel("site", x.id));
  mapHide = true;
  try { return fn(); } finally { mapHide = false; Object.assign(S, keep); }
}

// ---- editing roads: each has a designation (one lane, two lanes, exact line) and comes from somewhere
const canEditRoad = (r) => !!r && !r.old && !isStaked(r);
// one lane as the trucks take it: an exact line is one lane whatever was set before; a staked road set by hand is as it was set (what the board made of it comes a moment later)
const roadOne = (r) => !!r.exact || (r.lanes === "one" || r.lanes === "two" ? r.lanes === "one" : r.oneLane !== false);
const roadKind = (r) => (r.exact ? "exact" : roadOne(r) ? "one" : "two");
// what a road's lanes are set to: "one", "two", or (a staked road left to the board) "auto"
const lanesOf = (r) => (r.exact ? "one" : isStaked(r) && r.lanes === "auto" ? "auto" : roadOne(r) ? "one" : "two");
const LANES = { auto: ["Auto", "by its ground", "The board reads the ground: two lanes where two trucks have room to pass, one lane elsewhere"], one: ["One lane", "trucks take turns", "Trucks use it both ways, one way at a time: the others wait at its ends"], two: ["Two lanes", "trucks pass", "Trucks use it both ways, keep right and pass each other on it"] };
const LANES_NOW = { auto: "lanes left to the board, by its ground", one: "one lane, trucks take turns on it", two: "two lanes, trucks pass on it" };
const lanesVal = (k) => (k === "auto" ? null : k === "one");
// an auto road that is one lane with two-lane stretches (passing places) in it
const roadMixed = (r) => r.lanes === "auto" && r.secs && r.secs.some((x) => x >= 0) && r.secs.some((x) => x < 0);
// sets a road's lanes (the card, the O key and the menu all come here), and offers to take it back
async function setLanes(r, to) {
  if (!r || r.old) return;
  if (r.exact) { toast("An exact line is always one lane: untick exact line on its card first", true); return; }
  const was = lanesOf(r), id = r.id, label = r.label; if (was === to) return;
  const q = await api("road.set", { id, oneLane: lanesVal(to) }); if (!q.ok) return;
  offerUndo(`${label}: ${LANES_NOW[to]}`, () => api("road.set", { id, oneLane: lanesVal(was) }));
}
// a passing place on a one-lane road: two lanes for 36 m around the point of the road nearest to w
async function passingPlace(r, w) {
  const p = roadNear(r, w).p, q = await api("way.set", { x: p[0], z: p[1], bay: true, name: "Passing place" }); if (!q.ok) return;
  offerUndo(`Passing place on ${r.label}: two lanes for 36 m there`, () => api("way.del", { id: q.id }));
}
const ROAD_KIND = { one: "one lane", two: "two lanes", exact: "exact line" };
const roadSrc = (r) => (r.old ? "shown only" : isStaked(r) ? "staked in the game" : r.from != null ? "copied from the game" : "drawn here");
const roadBadge = (r) => `<span class="lb3 ${roadKind(r)}">${ROAD_KIND[roadKind(r)]}</span>`;
const JOIN_M = 4, SPLIT_END_M = 3;   // the board's own limits: ends this close meet; no split this close to an end
// the point of a road's line nearest to w: {p, d: how far off, at: metres from its start, i: the stretch it is on}
function roadNear(r, w) {
  let out = { p: r.pts[0], d: 1e18, at: 0, i: 0 }, run = 0;
  for (let i = 0; i + 1 < r.pts.length; i++) { const [ax, az] = r.pts[i], [bx, bz] = r.pts[i + 1], dx = bx - ax, dz = bz - az, L = Math.hypot(dx, dz) || 1e-9, t = Math.max(0, Math.min(1, ((w[0] - ax) * dx + (w[1] - az) * dz) / (L * L))), p = [ax + dx * t, az + dz * t], d = Math.hypot(p[0] - w[0], p[1] - w[1]); if (d < out.d) out = { p, d, at: run + t * L, i }; run += L; }
  return out;
}
// the point s metres along a line, and the way the line runs there
function roadPt(pts, s) {
  let run = 0;
  for (let i = 0; i + 1 < pts.length; i++) { const a = pts[i], b = pts[i + 1], L = Math.hypot(b[0] - a[0], b[1] - a[1]); if (s <= run + L || i + 2 === pts.length) { const t = L ? Math.max(0, Math.min(1, (s - run) / L)) : 0; return [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t]; } run += L; }
  return pts[0];
}
// the part of a line from s0 to s1 metres along it
function roadCut(pts, s0, s1) {
  const out = [roadPt(pts, s0)]; let run = 0;
  for (let i = 0; i + 1 < pts.length; i++) { run += Math.hypot(pts[i + 1][0] - pts[i][0], pts[i + 1][1] - pts[i][1]); if (run > s0 + .01 && run < s1 - .01) out.push(pts[i + 1]); }
  out.push(roadPt(pts, s1)); return out;
}
// where two roads meet end to end: [{a, ae, b, be, p, d}] (ae, be: 0 the start, 1 the end)
function roadJoints(only) {
  const all = allRoads().filter((r) => r.pts.length > 1), out = [], end = (r, e) => (e ? r.pts[r.pts.length - 1] : r.pts[0]);
  for (let i = 0; i < all.length; i++) for (let j = i + 1; j < all.length; j++) {
    const a = all[i], b = all[j]; if (only && a !== only && b !== only) continue;
    for (const ae of [0, 1]) for (const be of [0, 1]) { const p = end(a, ae), q = end(b, be), d = Math.hypot(p[0] - q[0], p[1] - q[1]); if (d <= JOIN_M) out.push({ a, ae, b, be, p: [(p[0] + q[0]) / 2, (p[1] + q[1]) / 2], d }); }
  }
  return out;
}
// the roads that r could be joined with: [{other, end: which end of r, p}]
// two roads that meet at both ends are joined at the nearer pair: that one alone is offered
function roadMeets(r) {
  const by = new Map();
  for (const j of roadJoints(r)) { const m = j.a === r ? { other: j.b, end: j.ae, p: j.p, d: j.d } : { other: j.a, end: j.be, p: j.p, d: j.d }; if (canEditRoad(m.other) && (!by.has(m.other.id) || by.get(m.other.id).d > m.d)) by.set(m.other.id, m); }
  return [...by.values()];
}
const roadSets = (r) => ({ oneLane: r.oneLane !== false, exact: !!r.exact });
// the board has told the page about road id (so what the page knows is as new as the change that made it)
async function untilRoads(done) { for (let i = 0; i < 25 && !done(); i++) { needFull = true; await poll(); await new Promise((ok) => setTimeout(ok, 120)); } return done(); }
const untilRoad = (id) => untilRoads(() => S.roads.some((r) => r.id === id));
function startSplit(id) { if (ui.tool !== "select") setTool("select"); ui.split = id; setHint(); markDirty(); renderSide(true); }
function endSplit() { if (ui.split == null) return; ui.split = null; setHint(); markDirty(); renderSide(true); }
async function splitRoad(id, w, loose) {
  const r = roadById(id); if (!canEditRoad(r)) { endSplit(); return; }
  const n = roadNear(r, w), L = runLen(r.pts);
  if (n.d > (loose ? Math.max(6, 16 / view.s) : 1e9)) { toast("Click on the road itself, where it should break"); return; }
  if (n.at < SPLIT_END_M || L - n.at < SPLIT_END_M) { toast("That is too near the end of the road: split it further along"); return; }
  const label = r.label, q = await api("road.split", { id, x: n.p[0], z: n.p[1] });
  if (!q.ok) return;
  ui.split = null; select({ type: "road", id: q.id2 }); setHint();
  offerUndo(`${label} split at ${Math.round(n.at)} m: the new part is open, give it its own name and lanes`, async () => { const j = await api("road.join", { id, id2: q.id2 }); if (j.ok) { select({ type: "road", id }); toast(`${label} is one road again`); } });
}
async function joinRoads(id, m) {
  const a = roadById(id), b = m.other; if (!canEditRoad(a) || !canEditRoad(b)) return;
  const aName = a.name || a.label, bName = b.name || b.label, aSet = roadSets(a), bSet = roadSets(b), bId = b.id, near = (p, q) => Math.hypot(p[0] - q[0], p[1] - q[1]);
  const aPts = a.pts.map((p) => [p[0], p[1]]), bPts = b.pts.map((p) => [p[0], p[1]]), ends = (pts) => [pts[0], pts[pts.length - 1]];
  const q = await api("road.join", { id, id2: bId }); if (!q.ok) return;
  const kept = q.id ?? id; select({ type: "road", id: kept });
  // where the board joined them, read from the road it made: which of the two comes first in it, and the last point of that one
  await untilRoads(() => !S.roads.some((r) => r.id === bId));
  const made = S.roads.find((r) => r.id === kept), fits = made && made.pts.length >= aPts.length + bPts.length - 1 && !S.roads.some((r) => r.id === bId);
  const d0 = (pts) => Math.min(...ends(pts).map((e) => near(e, made.pts[0]))), aFirst = fits ? d0(aPts) <= d0(bPts) : m.end === 1;
  const at = fits ? made.pts[(aFirst ? aPts : bPts).length - 1].slice(0, 2) : [m.p[0], m.p[1]];
  offerUndo(`${bName} joined onto ${aName}: one road now, with ${aName}'s lanes`, async () => {
    // the first part keeps the id. Names are given in an order in which none is ever taken twice
    let s;
    if (aFirst) { s = await api("road.split", { id: kept, x: at[0], z: at[1], name: bName }); if (!s.ok) return; await untilRoad(s.id2); if (bSet.oneLane !== aSet.oneLane || bSet.exact !== aSet.exact) await api("road.set", { id: s.id2, ...bSet }); }
    else {
      if (!(await api("road.set", { id: kept, name: bName, ...bSet })).ok) return;
      s = await api("road.split", { id: kept, x: at[0], z: at[1], name: aName }); if (!s.ok) { api("road.set", { id: kept, name: aName, ...aSet }); return; }
      await untilRoad(s.id2); if (bSet.oneLane !== aSet.oneLane || bSet.exact !== aSet.exact) await api("road.set", { id: s.id2, ...aSet });
    }
    toast(`${aName} and ${bName} are two roads again`);
  });
}
async function delRoadPoint(id, i) {
  const r = roadById(id); if (!canEditRoad(r) || r.pts.length < 3) return;
  const old = r.pts.map((q) => [q[0], q[1]]), q = await api("road.set", { id, pts: old.filter((_, k) => k !== i) });
  if (q.ok) offerUndo(`Point ${i + 1} of ${r.label} deleted`, () => api("road.set", { id, pts: old }));
}
async function addRoadPoint2(id, w) {
  const r = roadById(id); if (!canEditRoad(r)) return;
  const n = roadNear(r, w), old = r.pts.map((q) => [q[0], q[1]]), pts = old.slice(); pts.splice(n.i + 1, 0, [n.p[0], n.p[1]]);
  const q = await api("road.set", { id, pts });
  if (q.ok) { select({ type: "road", id }); offerUndo("Point added: drag it to bend the road", () => api("road.set", { id, pts: old })); }
}
// a road staked in the game, copied to the board: the copy can be reshaped, split and joined, and stands for the staked one
async function adoptRoad(id) {
  const r = roadById(id); if (!r || !isStaked(r)) return;
  if (r.old || r.key == null) { toast("The mod in the game is older than this page: restart the game to get the new one", true); return; }
  const label = r.label, mixed = roadMixed(r), q = await api("road.set", { pts: r.pts.map((p) => [p[0], p[1]]), name: r.name || r.label, oneLane: roadOne(r), from: r.key });
  if (!q.ok) return;
  select({ type: "road", id: q.id });
  const key = String(r.key);
  offerUndo(`${label} copied to the board, ${mixed ? "one lane all along (its passing places are not copied: split it, or right-click it for a passing place)" : (roadOne(r) ? "one lane" : "two lanes") + ": reshape it, split it and name its parts here"}`, async () => {
    // the copy may have been split since: every part of it goes, and the staked road shows again
    const parts = S.roads.filter((x) => !isStaked(x) && x.from != null && String(x.from) === key); let n = 0;
    for (const x of parts.length ? par)FBPAGE",
    R"FBPAGE(ts : [{ id: q.id }]) if ((await api("road.del", { id: x.id })).ok) n++;
    if (!n) return;
    const back = await untilRoads(() => allRoads().some((x) => x.id === id));
    select(back ? { type: "road", id } : null); toast(`${label} is the staked road again${n > 1 ? `: its ${n} parts on the board are gone` : ""}`);
  });
}

// ======================================================================================================== API
// an edit says which version of the thing it was made on: if someone else changed it since, the board refuses it (Board::Stale)
const VER_OF = { "place.toplant": "places", "place.set": "places", "place.del": "places", "place.better": "places", "place.lineup": "places", "road.set": "roads", "road.del": "roads", "job.set": "jobs", "job.del": "jobs", "keepout.set": "keepOuts", "keepout.del": "keepOuts" };
const verItem = (op, id) => VER_OF[op] && id != null ? (S[VER_OF[op]] || []).find((x) => x.id === id) : null;
async function api(op, data = {}) {
  const it = verItem(op, data.id);
  if (it && it.ver != null && data.ver === undefined && !(op === "job.set" && Object.keys(data).every((k) => /^(id|addTruck|removeTruck)$/.test(k)))) data = { ...data, ver: it.ver };
  try {
    const r = await fetch("/api/cmd", { method: "POST", headers: { "Content-Type": "application/json", "X-Fleet-Board": "1" }, body: JSON.stringify({ op, ...data }) });
    const j = await r.json();
    if (j.ok && it && j.ver != null) it.ver = j.ver;
    if (!j.ok) toast(/unknown op/.test(j.error || "") ? "The mod in the game is older than this page: restart the game to get the new one" : j.error || "That did not work", true);
    needFull = true; poll();
    return j;
  } catch (e) { toast("Not connected to the game", true); return { ok: false }; }
}
let polling = false, lastPollAt = 0;
// the tips this page has seen, newest first: who, where (the dump of its job), how it went. And the trucks that drove off
// from a dump still loaded: an alert, once for each tip
const tipLog = [], tipSeen = new Map(), leftAlerted = new Set();
let honkSeen = null;   // a honk from the seat (the game's Board::HonkSend): shown once, as it comes; those from before the page opened are not
function noteHonk() { const n = S.honk ? S.honk.n : 0; if (honkSeen !== null && n > honkSeen && S.honk) toast(`Honk: ${S.honk.text.replace(/^\S+/, (w) => nice(w))}`, !/goes to tip/.test(S.honk.text), { key: "honk", ok: /goes to tip/.test(S.honk.text) }); honkSeen = n; }
function noteTips() {
  for (const m of S.machines || []) {
    const k = m.run && m.run.tip; if (!k) continue;
    const key = [k.carried, k.left, k.side, k.turn, k.retries, k.lineups, m.run.loads].join("|"); if (tipSeen.get(m.name) === key) continue;
    const first = !tipSeen.has(m.name); tipSeen.set(m.name, key); if (first && (k.ago || 0) > 120) continue;   // (from before this page)
    const j = jobOfTruck(m.name); tipLog.unshift({ at: Date.now(), name: m.name, dump: j ? j.dump : 0, job: j ? j.name : "", ...k, flag: m.run.tipFlag || "" }); if (tipLog.length > 60) tipLog.pop();
  }
  for (const m of S.machines || []) if (leftLoaded(m)) { const id = m.name + "|" + (tipSeen.get(m.name) || ""); if (!leftAlerted.has(id)) { leftAlerted.add(id); toast(`${nice(m.name)} left the dump still loaded: ${m.run.tipFlag}`, true); } }
}
async function poll() {
  if (polling) return;
  const tNow = performance.now();
  if (document.hidden && tNow - lastPollAt < 1400) return;
  polling = true; lastPollAt = tNow;
  try {
    const full = needFull || performance.now() - fullAt > 2500;
    // Consume the request before awaiting. An edit during this fetch needs another full reply.
    needFull = false;
    const r = await fetch("/api/state" + (full ? "?full=1" : ""), { cache: "no-store" });
    const j = await r.json();
    if (j.needPin) { joinShow(); lastOk = performance.now(); return; }   // (the game answers: it wants the PIN)
    if (!full && j.planSeq !== S.planSeq) needFull = team.soon = true;   // someone changed the plan: look again at once, at all of it
    const now = performance.now();
    const prevByName = new Map(S.machines.map((m) => [m.name, m]));
    let anyMoved = false, anyRec = false;
    const liveNames = new Set();
    for (const m of j.machines || []) {
      liveNames.add(m.name);
      if (m.rec) anyRec = true;
      const old = prevByName.get(m.name);
      if (old) {
        prev.set(m.name, { x: old.x, z: old.z, h: old.h, g: old.g, at: now });
        if (Math.abs(m.x - old.x) > 0.01 || Math.abs(m.z - old.z) > 0.01 || m.h !== old.h || Math.abs((m.g || 0) - (old.g || 0)) > 0.1 || Math.abs(m.v || 0) > 0.05) anyMoved = true;
      } else anyMoved = true;
    }
    for (const k of prev.keys()) if (!liveNames.has(k)) prev.delete(k);
    for (const k of mGlide.keys()) if (!liveNames.has(k)) mGlide.delete(k);
    if (drag && /^(move|turn|roadpt)$/.test(drag.kind)) { delete j.places; delete j.roads; }   // being dragged right now: ours is newer
    Object.assign(S, j); noteTips(); noteHonk();
    if (full) fullAt = now;
    if (!connected) { connected = true; everConnected = true; setConn(); }
    lastOk = now;
    if (!view.fitted && (S.machines.length || S.places.length)) { if (!viewBack()) fitNow(); view.fitted = true; }
    if (!document.hidden) markDirty(anyMoved || anyRec ? 320 : 0);
    if (!document.hidden) { renderSide(); renderLog(); setConn(); renderSettings(); renderGuide(); renderHaul(); } teamUpdate();
  } catch (e) {
    needFull = true;
    if (connected || !everConnected) { connected = false; setConn(); if (!document.hidden) { markDirty(); renderHaul(); } }
  } finally { polling = false; if (team.soon) { team.soon = false; setTimeout(poll, 0); } }
}
async function pollTrails() { if (!connected || !ui.trails || document.hidden) return; try { trails = await (await fetch("/api/trails", { cache: "no-store" })).json(); markDirty(); } catch (e) {} }
setInterval(poll, 250); setInterval(pollTrails, 4000);
document.addEventListener("visibilitychange", () => { if (!document.hidden) { needFull = true; lastPollAt = 0; poll(); markDirty(300); } });
poll();

// ======================================================================================================== people
// Every open page is a person: a name (asked once, kept in this browser) and a token from the board. The browser on the
// game's own computer is the host and always manages; others watch or manage as the host sets it in Settings.
const teamOf = () => S.team || null, iManage = () => !teamOf() || teamOf().me.manager !== false;
async function hello(pin) {
  if (team.hello) await team.hello;   // one at a time: a new name waits for the first hello, then says it
  team.hello = (async () => {
    try {
      const r = await fetch("/api/hello", { method: "POST", headers: { "Content-Type": "application/json", "X-Fleet-Board": "1" }, body: JSON.stringify({ name: localStorage.fbName || "", token: team.token, ...(pin != null ? { pin } : {}) }) });
      const j = await r.json();
      if (j.needPin) { joinShow(pin != null || j.error !== "This board needs a PIN: ask the host for it" ? j.error : ""); return j; }
      if (j.ok) { team.token = j.token; sessionStorage.fbToken = j.token; S.team = j.team; joinHide(); needFull = true; poll(); }
      return j;
    } catch (e) { return { ok: false }; } finally { team.hello = null; team.helloAt = performance.now(); }
  })();
  return team.hello;
}
hello();
function joinShow(err) {
  const J = $("join"); if (!J.classList.contains("show")) { J.classList.add("show"); $("joinName").value = localStorage.fbName || ""; ($("joinName").value ? $("joinPin") : $("joinName")).focus(); }
  if (err !== undefined) $("joinErr").textContent = err;
}
function joinHide() { $("join").classList.remove("show"); }
$("joinForm").onsubmit = async (e) => {
  e.preventDefault(); const n = $("joinName").value.trim(); if (n) localStorage.fbName = n;
  const j = await hello($("joinPin").value.trim()); if (j && j.ok) $("joinPin").value = "";
};
// the name card: asked at once on another device, and on the host's computer only once someone else is here
function whoAsk(show) { const W = $("whoami"); if (show && !W.classList.contains("show")) { $("whoName").value = teamOf() && teamOf().me.name !== "Host" && teamOf().me.name !== "Guest" ? teamOf().me.name : ""; W.classList.add("show"); } else if (!show) W.classList.remove("show"); }
async function setName(n) {
  n = n.trim().slice(0, 24); if (!n) return; localStorage.fbName = n; whoAsk(false); team.asked = true;
  const j = await hello(); if (j && j.ok && j.team.me.name !== n) toast(`Someone here is called ${n} already: you are ${j.team.me.name}`);
}
$("whoOk").onclick = () => setName($("whoName").value);
$("whoName").onkeydown = (e) => { if (e.key === "Enter") setName($("whoName").value); if (e.key === "Escape") { whoAsk(false); team.asked = true; } };
$("whoLater").onclick = () => { whoAsk(false); team.asked = true; };
$("people").onclick = () => openSettings("people");
addEventListener("pagehide", () => { if (team.token) fetch("/api/team", { method: "POST", keepalive: true, headers: { "Content-Type": "application/json", "X-Fleet-Board": "1" }, body: '{"op":"bye"}' }); });
const othersHere = () => (teamOf() ? teamOf().people.filter((p) => !p.me && !p.away) : []);
function teamUpdate() {
  const t = teamOf(); if (!t) return;
  if (!t.me.id && !team.hello && !(performance.now() - team.helloAt < 3000)) hello();   // the board forgot this page (the game restarted): say who it is again
  document.body.classList.toggle("viewer", !t.me.manager);
  const here = t.people.filter((p) => !p.away), b = $("people");
  b.classList.toggle("show", here.length > 1 || !t.me.host); b.classList.toggle("watch", !t.me.manager);
  $("peopleText").textContent = `${here.length} here${t.me.manager ? "" : " · you watch"}`;
  b.title = here.map((p) => `${p.name}${p.me ? " (you)" : ""}: ${p.host ? "host" : p.manager ? "manages" : "watches"}${p.doing ? ", " + p.doing : ""}`).join("\n");
  if (!team.asked && !localStorage.fbName && t.me.id && (!t.me.host || othersHere().length)) whoAsk(true);
  if (!t.me.manager && ui.tool !== "select" && ui.tool !== "send") setTool("select");
  const key = JSON.stringify([t.people.map((p) => [p.id, p.name, p.manager, p.away, p.role, p.doing]), t.others, t.pinSet, t.pin, t.stopAll, t.addrs, t.me.manager]);
  if (key !== team.key) { team.key = key; renderSettings(); }
}
// what this page is doing, for the others to see: set while a place or a road is being dragged
function doingNow() {
  if (!drag || !drag.moved) return "";
  if (drag.kind === "move" || drag.kind === "turn") { const p = placeById(drag.id); return p ? (drag.kind === "move" ? "moving " : "turning ") + p.name : ""; }
  if (drag.kind === "roadpt") { const r = roadById(drag.id); return r ? "reshaping " + r.label : ""; }
  return "";
}
setInterval(() => { const d = doingNow(); if (d && d !== team.doing) { const busy = othersHere().find((p) => p.doing && p.doing.replace(/^\w+ /, "") === d.replace(/^\w+ /, "")); if (busy) toast(`${busy.name} is ${busy.doing} right now`, true, { key: "busy" }); } team.doing = d; }, 200);
function peopleHtml() {
  const t = teamOf(); if (!t) return "";
  let h = `<div class="set-g"><div class="set-r"><ul class="ppl">`;
  for (const p of t.people) {
    const role = p.host ? "host" : p.manager ? "manages" : "watches";
    h += `<li class="${p.away ? "away" : ""}"><span class="nm"><b>${esc(p.name)}</b>${p.me ? " (you)" : ""} <span class="tag">${role}${p.away ? ", away" : ""}${p.doing ? " · " + esc(p.doing) : ""}</span></span>`;
    if (t.me.host && !p.host) h += `<select data-prole="${esc(p.id)}" aria-label="What ${esc(p.name)} may do"><option value="" ${!p.role ? "selected" : ""}>as set below</option><option value="manage" ${p.role === "manage" ? "selected" : ""}>manages</option><option value="watch" ${p.role === "watch" ? "selected" : ""}>watches</option></select>`;
    h += `</li>`;
  }
  h += `</ul>${t.me.id ? `<div class="btns"><button class="btn sm" data-rename="1">Change your name</button></div>` : ""}</div>`;
  if (t.me.host) {
    h += `<div class="set-r"><div class="set-l"><label for="set-others">Others can</label><select id="set-others" data-acc="others"><option value="watch" ${t.others === "watch" ? "selected" : ""}>watch</option><option value="manage" ${t.others === "manage" ? "selected" : ""}>manage</option></select></div><p>This computer always manages. Watching: they see everything live, but change nothing. Managing: they set up places, roads and jobs, and send machines, as you do.</p></div>`;
    h += `<div class="set-r"><div class="set-l"><label for="set-pin">Join PIN</label><input id="set-pin" data-acc="pin" value="${esc(t.pin || "")}" placeholder="none" maxlength="32" autocomplete="off" style="width:8em"></div><p>With a PIN, other devices see nothing until they type it. 4 characters or more; empty for none.</p></div>`;
    h += `<div class="set-r"><div class="set-l"><label for="set-stopall">STOP ALL works for</label><select id="set-stopall" data-acc="stopAll"><option value="everyone" ${t.stopAll === "everyone" ? "selected" : ""}>everyone</option><option value="managers" ${t.stopAll === "managers" ? "selected" : ""}>managers only</option></select></div><p>Normally everyone who can see the board can stop everything, watchers too.</p></div>`;
  } else h += `<div class="set-r"><p>${t.me.manager ? "You manage: you can change the plan and send machines." : "You watch: you see everything live but change nothing. The host can let you manage."} ${t.stopAll === "everyone" ? "STOP ALL works for you." : t.me.manager ? "" : "STOP ALL is for managers only on this board."}</p></div>`;
  const url = (ip) => `http://${ip}:${t.port || location.port || 8787}/`;
  if (t.me.host) h += `<div class="set-r share">${t.lan ? (t.addrs.length ? `<p>Others open the board at ${t.addrs.map((a) => `<code>${esc(url(a))}</code>`).join(" or ")}, on the same network (or a VPN). Guests in your multiplayer game manage the site this way: their own board only watches.</p>` : `<p>Others can open the board at this computer's network address, port ${t.port}. It could not be found here: see your network settings.</p>`)
    : `<p>Other devices can't reach this board yet. To let them (a tablet, or a guest in your multiplayer game), set <code>allow other devices = true</code> in <code>mod_configs\\fleet_board.ini</code> and restart the game. Then the address to share shows here.</p>`}</div>`;
  return h + `</div>`;
}
function bindPeople(P) {
  P.querySelectorAll("[data-prole]").forEach((el) => (el.onchange = async () => { const r = await (await fetch("/api/team", { method: "POST", headers: { "Content-Type": "application/json", "X-Fleet-Board": "1" }, body: JSON.stringify({ op: "role", id: el.dataset.prole, role: el.value }) })).json(); if (!r.ok) toast(r.error, true); needFull = true; poll(); }));
  P.querySelectorAll("[data-acc]").forEach((el) => (el.onchange = async () => {
    const r = await ()FBPAGE",
    R"FBPAGE(await fetch("/api/team", { method: "POST", headers: { "Content-Type": "application/json", "X-Fleet-Board": "1" }, body: JSON.stringify({ op: "access", [el.dataset.acc]: el.value.trim() }) })).json();
    if (!r.ok) toast(r.error, true); else if (el.dataset.acc === "pin") toast(el.value.trim() ? "Other devices need the PIN now" : "No PIN now");
    needFull = true; poll();
  }));
  P.querySelectorAll("[data-rename]").forEach((el) => (el.onclick = () => { team.asked = false; whoAsk(true); $("whoName").focus(); }));
}

function setConn() {
  const quiet = connected ? Math.round((performance.now() - lastOk) / 1000) : 0, late = quiet >= 3;   // the game has not answered for a while, though nothing failed
  $("conn").className = "conn " + (!connected ? "off" : late ? "late" : "on");
  const ct = !connected ? (everConnected ? "Lost the game" : "Not connected") : late ? `No answer for ${quiet} s` : S.host ? "Connected" : "Watching only";
  $("connText").textContent = ct; $("conn2").className = $("conn").className; $("sbConnText").textContent = connected && !late ? (S.host ? "Game connected" : "Watching the host's game") : ct;
  $("siteClock").textContent = connected ? "Site time " + fmtT(S.t) : "";
  $("status").title = !connected ? "This page reconnects by itself" : `${S.host ? "Connected to the game" : "Connected as a guest: only the host's game drives machines"} \u00b7 time on this site ${fmtT(S.t)}`;
  updateAlerts();
  bannerUpdate();
  $("sitetime").textContent = S.seated ? "you are in " + nice(S.seated) : "Dirt Town";
}
// the strip over the map for a special state: no game, a guest, no ground yet. Written only when it changes, so its buttons stay pressable
let bannerHtml = "", bannerShut = "", groundSays = "", groundSince = 0;
const agoText = (s) => (s < 60 ? "less than a minute" : s < 120 ? "a minute" : s < 3600 ? Math.floor(s / 60) + " minutes" : "over an hour");
function bannerUpdate() {
  const b = $("banner"); let key = "", h = "";
  if (!connected && !everConnected) { key = "wait"; h = `<b>Waiting for the game…</b> Start Dirt Town with the Fleet Board mod and load a site. This page connects by itself, no need to reload it. <a href="#" data-bhelp="start">How it works</a>`; }
  else if (!connected) { key = "lost"; h = `<b>Lost the game.</b> The map shows the site as it was ${agoText((performance.now() - lastOk) / 1000)} ago, and no button here reaches the machines, STOP ALL included. The board reconnects by itself once the game runs again.`; }
  else if (!S.host) { key = "guest"; h = `<b>You are a guest in a multiplayer game.</b> Only the host's game drives machines: this board just watches. To manage the site with the host, open the host's board instead: the host turns on <i>allow other devices</i> and gives you its address (Settings, People).`; }
  else if (groundSays && !ground.ok) {
    key = "ground-" + groundSays;
    h = groundSays === "old" ? `<b>No ground on the map.</b> The mod in the game is older than this page and doesn't send it: restart the game to get the new one. Machines, places and roads show as usual.`
      : groundSays === "nogl" ? `<b>No ground on the map.</b> This browser can't draw it (it needs WebGL 2). Machines, places and roads show as usual.`
      : `<b>The ground of this site isn't known yet.</b> It appears by itself once the game has read it. Machines, places and roads show already.`;
  }
  if (key !== bannerShut) bannerShut = "";   // put away, but something else is the matter now
  if (bannerShut) h = "";
  if (h === bannerHtml) return;
  bannerHtml = h; b.classList.toggle("lost", key === "lost"); b.classList.toggle("show", !!h);
  b.innerHTML = h && `<div class="grow" role="status">${h}</div>` + (/^(guest|ground)/.test(key) ? `<button data-bshut="${key}" title="Put this message away" aria-label="Put this message away">&times;</button>` : "");
  bannerRoom();
}
function bannerRoom() { const b = $("banner"); $("mapwrap").style.setProperty("--bannerend", b.offsetTop + b.offsetHeight + 10 + "px"); placeToasts(); }   // what hangs at the top of the map moves below the strip
addEventListener("resize", bannerRoom);
$("banner").onclick = (e) => {
  const x = e.target.closest("[data-bshut]"), a = e.target.closest("[data-bhelp]");
  if (x) { bannerShut = x.dataset.bshut; bannerUpdate(); } else if (a) { e.preventDefault(); openHelp(a.dataset.bhelp); }
};
async function askGround() {   // no ground on the map: find out why, to say so
  if (!connected || ground.ok) { groundSays = ""; groundSince = 0; return; }
  if (document.hidden) return;
  if (!groundSince) { groundSince = performance.now(); return; }
  if (!gl) { groundSays = "nogl"; return; }
  try { const r = await fetch("/api/features", { cache: "no-store" }); groundSays = r.status === 404 ? "old" : performance.now() - groundSince > 8000 ? "reading" : ""; } catch (e) {}
}
setInterval(askGround, 2000);
// messages: under the hint, the banner and an open list, in the middle of the free part of the map, never over them
function placeToasts() {
  const T = $("toasts"), map = $("mapwrap").getBoundingClientRect(), low = (el, on) => (on ? el.getBoundingClientRect().bottom + 8 : 0);
  const hintOn = !!$("hint").textContent, pop = $("alerts").classList.contains("show") && $("alerts").getBoundingClientRect();
  let top = Math.max(map.top + 10, low($("hint"), hintOn), low($("banner"), $("banner").classList.contains("show"))), l = map.left + 8, r = map.right - 8;
  if (pop && pop.left - l > 300) r = pop.left - 8; else if (pop) top = Math.max(top, pop.bottom + 8);
  const w = Math.min(440, r - l), lay = $("layers").getBoundingClientRect();
  if (!pop && (l + r) / 2 + w / 2 > lay.left && lay.height < 60) top = Math.max(top, lay.bottom + 8);   // a narrow screen: below the folded map card
  T.style.top = top + "px"; T.style.left = (l + r) / 2 + "px"; T.style.maxWidth = w + "px";
}
// err: true for something that went wrong (red, stays longer). opt: { ok (green), key (one message at a time with this key), act: { text, fn } (a button), ms (0: until it is closed), mute (not read out) }
function toast(text, err, opt = {}) {
  const T = $("toasts"), key = opt.key || (err ? "e:" : "n:") + text, old = [...T.children].find((d) => d.dataset.key === key), same = old && old.dataset.text === text;
  const n = same ? +old.dataset.n + 1 : 1, d = document.createElement("div"); d.className = "toast" + (err ? " err" : opt.ok ? " ok" : "");
  d.dataset.key = key; d.dataset.text = text; d.dataset.n = n;
  const add = (tag, cls, txt) => { const el = document.createElement(tag); el.className = cls; el.textContent = txt; d.appendChild(el); return el; };
  add("span", "", text); if (n > 1) add("small", "n", "×" + n);
  if (opt.act) add("button", "act", opt.act.text).onclick = () => { d.remove(); opt.act.fn(); };
  const x = add("button", "x", "×"); x.title = "Close"; x.setAttribute("aria-label", "Close this message"); x.onclick = () => d.remove();
  if (old) { d.style.animation = "none"; old.replaceWith(d); } else T.appendChild(d);
  while (T.children.length > 4) ([...T.children].find((c) => c !== d && !c.classList.contains("err")) || T.firstChild).remove();   // the plain ones make room first
  placeToasts();
  if (!opt.mute) { const s = $(err ? "sayNow" : "say"); s.textContent = ""; setTimeout(() => { s.textContent = text; }, 60); }
  let left = opt.ms ?? (err ? 9000 : 3500); if (!left) return d;
  const tick = setInterval(() => { if (!d.isConnected) clearInterval(tick); else if (!document.hidden && !d.matches(":hover, :focus-within") && (left -= 250) <= 0) { clearInterval(tick); d.remove(); } }, 250);   // waits while you read it or look elsewhere
  return d;
}
addEventListener("resize", () => placeToasts());
setInterval(() => { if (connected && performance.now() - lastOk > 2900) setConn(); if ($("toasts").firstChild) placeToasts(); }, 500);

// ---- "needs you": a machine that is blocked, a truck waiting for Send, a job that stopped by itself. Counted in the header and the tab's title
const alerts = new Map();        // "m:name" or "j:id" -> { title, why, bad, go, machine, job, t (site time), ok (when last true) }
const alertTold = new Map(), jobRan = new Map();
let alertT = 0, alertsFirst = true, alertsOpen = false, alertsHtml = "", alertsHeld = false, beepCtx = null;
const ago = (s) => (s < 5 ? "just now" : s < 60 ? Math.floor(s / 5) * 5 + " s ago" : s < 3600 ? Math.floor(s / 60) + " min ago" : `${Math.floor(s / 3600)} h ${Math.floor(s / 60) % 60} min ago`);
function updateAlerts() {
  if (!connected) { renderAlerts(); return; }
  const now = performance.now(), fresh = [];
  if (S.t < alertT - 2) { alerts.clear(); alertTold.clear(); jobRan.clear(); alertsFirst = true; }   // another site, or an older save
  alertT = S.t; if (now - stopAt < 3000) alertTold.clear();
  const raise = (key, a) => {
    const old = alerts.get(key); alerts.set(key, { ...a, t: old ? old.t : S.t, ok: now });
    if (!old && !(now - alertTold.get(key) < 60000)) fresh.push(key); else if (!old) alertTold.set(key, now);
  };
  for (const m of S.machines) {
    if (m.kind === "person" || isSell(m)) continue;
    const key = "m:" + m.name, n = stateOf(m).need, old = alerts.get(key);
    if (n) raise(key, { title: n.title, why: sayNames(n.why || "").replace(/^./, (c) => c.toUpperCase()).replace(/([^.!?])$/, "$1."), bad: !!n.bad, go: !!n.go, machine: m.name });
    else if (old && m.run && (m.run.planning || /^finding the way/.test(m.run.why || ""))) old.ok = now;   // it only tries again: not solved yet
  }
  for (const j of S.jobs) {
    if (jobRan.get(j.id) && !j.active && now - stopAt > 5000) {
      const line = [...(S.log || [])].reverse().find((l) => l.t > S.t - 10 && l.text.startsWith(j.name + " stopped")), why = line && line.text.slice(j.name.length + 8).replace(/^: */, "");
      if (why) raise("j:" + j.id, { title: `${j.name} stopped by itself`, why: sayNames(why[0].toUpperCase() + why.slice(1)) + ".", bad: true, job: j.id });   // without a reason somebody pressed Stop
    }
    if (j.active && jobRan.get(j.id) === false) for (const t of j.trucks) alertTold.delete("m:" + t);   // started afresh: tell about its trucks again
    jobRan.set(j.id, !!j.active); const a = alerts.get("j:" + j.id); if (a) { if (j.active) alerts.delete("j:" + j.id); else a.ok = now; }
  }
  for (const [k, a] of alerts) if (now - a.ok > (now - stopAt < 5000 ? 0 : 1500)) { alerts.delete(k); alertTold.set(k, now); for (const d of $("toasts").children) if (d.dataset.key === "al:" + k) d.remove(); }
  if (fresh.length && !alertsFirst && S.host) tellAlerts(fresh);
  for (const k of fresh) alertTold.set(k, now);
  alertsFirst = false; renderAlerts();
}
function tellAlerts(keys) {
  const b = $("alertBtn"); b.classList.remove("new"); void b.offsetWidth; b.classList.add("new"); alertBeep();
  if (alertsOpen) { $("sayNow").textContent = keys.map((k) => alerts.get(k).title).join(". "); return; }   // the list is open: it shows there
  if (keys.length > 2) { toast(`${keys.length} more need you`, true, { key: "al:many", act: { text: "Show them", fn: () => openAlerts(true) } }); return; }
  for (const k of keys) { const a = alerts.get(k); toast(a.title + "." + ((a.title + a.why).length < 140 ? " " + a.why : ""), true, { key: "al:" + k, ms: 10000, act: { text: a.job ? "Show the job" : "Show it", fn: () => showAlert(k) } }); }
}
function showAlert(key) {
  const a = alerts.get(key), [t, id] = a ? [a.job ? "j" : "m", a.job || a.machine] : [key[0], key.slice(2)];
  if (t === "j") openJob(+id); else showMachine(id);
}
function showMachine(name) { const m = machine(name); if (m) { select({ type: "machine", id: m.name }); centerOn(m.x, m.z); } }
function renderAlerts() {
  const list = connected ? [...alerts].sort((a, b) => b[1].bad - a[1].bad || b[1].t - a[1].t) : [], n = list.length, b = $("alertBtn"), text = n ? `<b>${n}</b><span class="w"> need${n === 1 ? "s" : ""} you</span>` : "";
  if (b.dataset.n !== n + text) { b.dataset.n = n + text; $("alertText").innerHTML = text; b.setAttribute("aria-label", n ? `${n} need${n === 1 ? "s" : ""} you: open the list` : "Nothing needs you"); b.title = n ? "What needs you" : "Nothing needs you right now"; }
  b.classList.toggle("bad", list.some((a) => a[1].bad)); b.classList.toggle("wait", n > 0 && !list.some((a) => a[1].bad));
  const title = (connected ? (n ? `(${n}) ` : "") : everConnected ? "Lost the game · " : "") + "Fleet Board · Dirt Town"; if (document.title !== title) document.title = title;
  if (!alertsOpen || alertsHeld) return;
  const html = `<h2>${n ? `${n} need${n === 1 ? "s" : ""} you` : "Needs you"}</h2>` + list.map(([k, a]) => `<div class="al ${a.bad ? "bad" : ""}"><button class="go" data-al="${esc(k)}" title="${a.job ? "Show the job" : "Show it on the map"}"><b>${esc(a.title)}</b>${esc(a.why)} <em>${ago(S.t - a.t)}</em></button>${a.go && S.host ? `<button class="btn sm pri" data-algo="${esc(a.machine)}">Loaded, go tip</button>` : ""}${a.job ? `<button class="x" data-alx="${esc(k)}" aria-label="Clear this" title="Clear this">×</button>` : ""}</div>`).join("")
    + (n ? "" : `<p class="none">${connected ? "Nothing right now. A stuck machine, a truck waiting for you to send it off, or a job that stops by itself shows up here." : "Not connected to the game."}</p>`)
    + `<label class="snd"><input type="checkbox" id="alertSnd" ${localStorage.fbSound === "1" ? "checked" : ""}> Quiet sound when something new needs you</label>`;
  if (html === alertsHtml) return; alertsHtml = html;
  const P = $("alerts"), f = P.contains(document.activeElement) ? document.activeElement : null, sel = f && (f.id ? "#" + f.id : ["al", "algo", "alx"].filter((k) => f.dataset[k]).map((k) => `[data-${k}="${CSS.escape(f.dataset[k])}"]`)[0]);
  P.innerHTML = html; if (f) { const g = sel && P.querySelector(sel); (g || b).focus(); }
}
function openAlerts(on) { alertsOpen = on; alertsHtml = ""; $("alerts").classList.toggle("show", on); $("alertBtn").setAttribute("aria-expanded", on); $("alertBtn").classList.remove("new"); if (on) for (const d of [...$("toasts").children]) if ((d.dataset.key || "").startsWith("al:")) d.remove(); renderAlerts(); placeToasts(); }
$("alertBtn").onclick = () => { openAlerts(!alertsOpen); if (alertsOpen && alerts.size === 1) showAlert([...alerts.keys()][0]); };   // a single one: straight to it
$("alerts").addEventListener("pointerdown", () => { alertsHeld = true; }); for (const ev of ["pointerup", "pointercancel"]) addEventListener(ev, () => setTimeout(() => { alertsHeld = false; }, 0));
$("alerts").onclick = (e) => {
  const at = (k) => { const el = e.target.closest(`[data-${k}]`); return el && el.dataset[k]; }, go = at("al"), tip = at("algo"), x = at("alx");
  if (go) showAlert(go); else if (tip) api("truck.send", { name: tip }); else if (x) { alerts.delete(x); renderAlerts(); }
};
$("alerts").onchange = (e) => { if (e.target.id === "alertSnd") { localStorage.fbSound = e.target.checked ? "1" : "0"; if (e.target.checked) alertBeep(); } };
document.addEventListener(")FBPAGE",
    R"FBPAGE(pointerdown", (e) => { if (alertsOpen && !e.target.closest("#alerts, #alertBtn, #toasts, #stopall")) openAlerts(false); if (beepCtx === null && localStorage.fbSound === "1") beepReady(); }, true);
document.addEventListener("keydown", (e) => { if (e.key === "Escape" && !e.shiftKey && alertsOpen) { e.stopImmediatePropagation(); const b = $("alerts").contains(document.activeElement); openAlerts(false); if (b) $("alertBtn").focus(); } }, true);
function beepReady() { try { beepCtx = beepCtx || new AudioContext(); beepCtx.resume(); } catch (e) { beepCtx = undefined; } return beepCtx; }   // a browser lets a page make sound only after a click on it
function alertBeep() {
  if (localStorage.fbSound !== "1" || !beepReady()) return;
  [[587, 0], [784, .16]].forEach(([f, at]) => { const o = beepCtx.createOscillator(), g = beepCtx.createGain(), t = beepCtx.currentTime + at; o.frequency.value = f; g.gain.setValueAtTime(0, t); g.gain.linearRampToValueAtTime(.05, t + .02); g.gain.exponentialRampToValueAtTime(.0005, t + .35); o.connect(g).connect(beepCtx.destination); o.start(t); o.stop(t + .4); });
}
let undo3 = null;   // what Undo would do right now: {fn, el}
function offerUndo(text, fn) {   // a toast with an Undo button; Ctrl+Z does the same while it shows
  dropUndo();
  const d = document.createElement("div"), b = document.createElement("button"), s = document.createElement("span"); d.className = "toast undo3"; s.textContent = text; b.textContent = "Undo"; b.title = "Ctrl+Z"; d.append(s, b);
  const u = { fn, el: d, text: text.split(".")[0].toLowerCase(), until: performance.now() + 12000 }; undo3 = u; b.onclick = () => runUndo(u);
  const tick = () => { if (undo3 !== u) return; if (performance.now() > u.until && !d.matches(":hover, :focus-within")) dropUndo(); else setTimeout(tick, 500); }; tick();
  placeToasts(); $("toasts").appendChild(d);
}
function dropUndo() { if (undo3) { undo3.el.remove(); undo3 = null; } }
function runUndo(u) { if (!u || undo3 !== u) return; dropUndo(); u.fn(); }

// ======================================================================================================== map maths
const cv = $("map"), cx = cv.getContext("2d");
let W = 0, H = 0, DPR = 1;
function resize() { const r = cv.getBoundingClientRect(); DPR = window.devicePixelRatio || 1; W = r.width; H = r.height; cv.width = W * DPR; cv.height = H * DPR; if (fitAt && view.cx === fitAt[0] && view.cz === fitAt[1] && view.s === fitAt[2]) fitNow(); markDirty(); }
let fitAt = null;   // the view fit() chose: kept fitted while the window changes, until it is moved
// north is up: the game's -z (its own mission texts put the azurite, at z -517, in the northwest), and east is +x
const MX = () => (ui.flip ? -1 : 1);
function toS(x, z) { return [W / 2 + MX() * (x - view.cx) * view.s, H / 2 + (z - view.cz) * view.s]; }
function toW(px, py) { return [view.cx + MX() * (px - W / 2) / view.s, view.cz + (py - H / 2) / view.s]; }
function dirS(hDeg) { const h = hDeg * DEG; return [MX() * Math.sin(h), Math.cos(h)]; }   // a heading as a screen direction
function headingFrom(dx, dz) { return Math.atan2(dx, dz) / DEG; }                       // world delta -> heading (deg)
function fitNow() {
  const pts = [];
  if (ground.ok) { const b = siteBox(); pts.push([b[0], b[1]], [b[2], b[3]]); }
  else for (const m of S.machines) pts.push([m.x, m.z]);
  for (const p of S.places) pts.push([p.x, p.z]);
  for (const r of allRoads()) for (const q of r.pts) pts.push(q);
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
// the view glides to where it is sent; a drag, the wheel or anything else that moves it takes over at once
const calmView = matchMedia("(prefers-reduced-motion: reduce)");
let glide = null, coast = null, viewWas = "";   // glide: {a, b: [cx, cz, s], t0, ms}; coast: {vx, vy, at} px/s after a flick
const viewKey = () => view.cx + "," + view.cz + "," + view.s;
function glideTo(cx, cz, s, ms = 420) {
  coast = null; const b = [cx, cz, s];
  if (calmView.matches || document.hidden) { glide = null; [view.cx, view.cz, view.s] = b; markDirty(); return; }
  glide = { a: [view.cx, view.cz, view.s], b, t0: performance.now(), ms }; viewWas = viewKey(); markDirty();
}
function fit() {   // everything, gliding there
  const a = [view.cx, view.cz, view.s]; glide = coast = null; fitNow();
  const b = [view.cx, view.cz, view.s]; [view.cx, view.cz, view.s] = a; ui.follow = false; $("bFollow").classList.remove("on"); glideTo(...b);
}
function zoomLeast() { if (!ground.ok) return .08; const b = siteBox(); return Math.min(1, .55 * Math.min(W / (b[2] - b[0]), H / (b[3] - b[1]))); }   // the site never shrinks to a dot
const fingersDown = new Set();   // under fingers the map follows at once, it does not glide
function zoomAt(px, py, k, ms = 220) {
  if (glide && viewWas !== viewKey()) glide = null; if (fingersDown.size || Math.abs(Math.log(k)) < .04) ms = 0;
  if (ui.follow) { px = W / 2; py = H / 2; }   // a followed machine stays in the middle
  const [cx0, cz0, s0] = glide ? glide.b : [view.cx, view.cz, view.s], s1 = Math.max(Math.min(zoomLeast(), s0), Math.min(40, s0 * k)), q = 1 / s0 - 1 / s1;
  const b = [cx0 + MX() * (px - W / 2) * q, cz0 + (py - H / 2) * q, s1];
  if (ms) glideTo(...b, ms); else { glide = coast = null; [view.cx, view.cz, view.s] = b; markDirty(); }
}
function stepView() {   // once a frame, before anything is drawn
  const now = performance.now();
  if (glide) {
    if (!ui.follow && viewWas !== viewKey()) { if (viewKey().startsWith(viewWas.slice(0, viewWas.lastIndexOf(",") + 1))) { view.cx = glide.b[0]; view.cz = glide.b[1]; } glide = null; }   // something else moved the view: that wins (a new scale alone: go there at once)
    else {
      const { a, b, t0, ms } = glide, t = Math.min(1, (now - t0) / ms), e = 1 - (1 - t) ** 3, s = t < 1 ? a[2] * (b[2] / a[2]) ** e : b[2];
      const w = t === 1 ? 1 : Math.abs(Math.log(b[2] / a[2])) < .02 ? e : (1 / a[2] - 1 / s) / (1 / a[2] - 1 / b[2]);   // the point zoomed at stays where it is on the screen
      view.s = s; if (!ui.follow) { view.cx = a[0] + (b[0] - a[0]) * w; view.cz = a[1] + (b[1] - a[1]) * w; }
      viewWas = viewKey(); if (t === 1) glide = null;
    }
  }
  if (coast) {
    const dt = Math.min(.05, (now - coast.at) / 1000), f = Math.exp(-dt / .2); coast.at = now;
    view.cx -= MX() * coast.vx * dt / view.s; view.cz -= coast.vy * dt / view.s; coast.vx *= f; coast.vy *= f;
    if (ui.follow || Math.hypot(coast.vx, coast.vy) < 15) coast = null;
  }
  if (ground.ok && !ui.follow && !glide) {   // the middle of the map stays on the site, so it cannot get lost
    const b = siteBox(), m = 60; view.cx = Math.max(b[0] - m, Math.min(b[2] + m, view.cx)); view.cz = Math.max(b[1] - m, Math.min(b[3] + m, view.cz));
  }
}
// the view is kept between visits: one for each site
const siteKey = () => (ground.ok ? [ground.w, ground.h, ground.x0, ground.z0].join() : "");
let viewKept = "", viewSite = ""; try { viewSite = JSON.parse(localStorage.fbView).site || ""; } catch (e) {}   // the site stays known while its ground is still loading
function keepView() {
  if (!view.fitted || drag || glide) return;
  const fitted = fitAt && view.cx === fitAt[0] && view.cz === fitAt[1] && view.s === fitAt[2], t = JSON.stringify({ site: (viewSite = siteKey() || viewSite), at: fitted ? null : [view.cx, view.cz, view.s] });
  if (t !== viewKept) { viewKept = t; try { localStorage.fbView = t; } catch (e) {} }
}
function viewBack() {   // true: the view of the last visit is back
  let v = null; try { v = JSON.parse(localStorage.fbView || "null"); } catch (e) {}
  if (!v || !Array.isArray(v.at) || v.at.length !== 3 || !v.at.every(Number.isFinite) || !(v.at[2] > 0) || (ground.ok && v.site !== siteKey())) return false;
  glide = coast = null; [view.cx, view.cz, view.s] = v.at; return true;
}
setInterval(keepView, 1000); addEventListener("pagehide", keepView);
// parts of the site to jump to, from what is on the map already
function viewSpots() {
  const of = (k) => S.places.filter((p) => k.includes(p.kind)), sell = S.machines.find(isSell), out = [];
  let mine = of(["dig"]); if (!mine.length) mine = of(["load"]);
  if (mine.length) out.push({ k: "mine", t: "Mine", tip: "Where the loaders dig", pts: [...mine, ...of(["load"]).filter((p) => mine.some((q) => Math.hypot(p.x - q.x, p.z - q.z) < 120))], least: 110 });
  if (sell) out.push({ k: "sell", t: "Sell site", tip: "The hopper that buys the ore", pts: [sell, ...of(["dump"]).filter((p) => Math.hypot(p.x - sell.x, p.z - sell.z) < 60)], least: 90 });
  return out;
}
function goSpot(k) {
  if (k === "site") { fit(); return; }
  const v = viewSpots().find((x) => x.k === k); if (!v) return;
  const xs = v.pts.map((p) => p.x), zs = v.pts.map((p) => p.z), mid = (a) => (Math.min(...a) + Math.max(...a)) / 2, ext = (a) => Math.max(...a) - Math.min(...a) + 40;
  ui.follow = false; $("bFollow").classList.remove("on");
  glideTo(mid(xs), mid(zs), Math.max(.15, Math.min(12, W / Math.max(v.least, ext(xs)), H / Math.max(v.least, ext(zs)))), 650);
}
function lerpAngle(a, b, t) { let d = ((b - a + 540) % 360) - 180; return a + d * t; }
// a machine where it is now, moved smoothly between polls: it glides on from where it was last drawn, over about the time
// the next answer takes to come, so an early or a late answer never makes it jump or stand still
const mGlide = new Map();         // machine name -> {m: the answer glided to, at, gap, dur, from}
function drawnPose(m) {
  const now = performance.now(); let a = mGlide.get(m.name);
  if (!a || a.m !== m) {
    const p = a ? glidePose(a, now) : prev.get(m.name) || m, gap = a ? Math.max(150, Math.min(700, a.gap * .8 + (now - a.at) * .2)) : 250;
    const jump = p.h == null || m.h == null || Math.hypot(m.x - p.x, m.z - p.z) > 15;
    a = { m, at: now, gap, dur: gap * 1.15, from: jump ? m : { x: p.x, z: p.z, h: p.h, g: p.g, bed: p.bed } }; mGlide.set(m.name, a);
  }
  return glidePose(a, now);
}
function glidePose(a, now) {
  const p = a.from, m = a.m, t = Math.min(1, (now - a.at) / a.dur), mix = (u, v) => (u == null || v == null ? v : u + (v - u) * t);
  return { x: mix(p.x, m.x), z: mix(p.z, m.z), h: m.h == null || p.h == null ? m.h : lerpAngle(p.h, m.h, t), g: mix(p.g, m.g), bed: mix(p.bed, m.bed) };
}

// ======================================================================================================== the ground
// Heights, top material and water come from the game in tiles (survey.cpp). The relief, contours, water and trees are
// drawn by the graphics card on the canvas under the map, and only when the view or the ground changed.
const layers = Object.assign({ relief: true, contours: true, trees: true, water: true, ore: true, built: true, sell: true, keepout: true, machines: true, plans: true, routes: true, grid: false, slope: false }, JSON.parse(localStorage.fbLayers || "{}"));
const ORE = { rusty_ore: ["Ironstone", "#b8401c"], rusty_ore_2: ["Ironstone", "#b8401c"], blue_ore_2: ["Azurite", "#1f5fc4"], quartz: ["Quartz", "#f4eefc"], quartz_gravel: ["Quartz", "#f4eefc"] };
const ORE_COLOR = { Ironstone: "#b8401c", Azurite: "#1f5fc4", Quartz: "#f4eefc" }, ORE_INK = { Ironstone: "#7c2206", Azurite: "#0d3b8c", Quartz: "#4b3f66" };
const MAT_TINT = { rock: ["#9b9891", .62], gravel: ["#a9a59c", .6], asphalt: ["#5d5c5c", .92], concrete: ["#c3c1ba", .9], roadmix: ["#a08f78", .75], sand: ["#ecd9a0", .8], ice: ["#d5ecf7", .9], snow: ["#f7f9fb", .9], dirt: ["#b98d63", .42] };
const MAT_NAME = { duff: "forest floor", roadmix: "road mix" };
// the board's words about what a dig place digs ("digging rusty_ore (1.2 m of it)"), with the materials as the map names them
const oreWords = (t) => String(t).replace(/\b[a-z][a-z0-9_]*\b/g, (w) => (ORE[w] ? ORE[w][0].toLowerCase() : MAT_NAME[w] || w));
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
uniform sampler2D uH, uTint, uOre, uWat; uniform vec2 uRes, uC, uO, uN; uniform float uS, uStep, uFlip, uLo, uHi, uCI, uSteep, uPx; uniform int uL; uniform vec4 uOn;
out vec4 o;
vec4 w3(float t) { float s = 1. - t; return vec4(s*s*s, 3.*t*t*t - 6.*t*t + 4., 3.*s*s*s - 6.*s*s + 4., t*t*t) / 6.; }
vec4 d3(float t) { float s = 1. - t; return vec4(-s*s, 3.*t*t - 4.*t, -3.*s*s + 4.*s, t*t) / 2.; }
vec3 hgt(vec2 u, int L) {   // a smooth height and its slope: cubic B-spline over 4 x 4 samples
  float k = float(1 << L); vec2 q = (u + .5) / k - .5, f = floor(q), t = q - f; ivec2 n = textureSize(uH, L) - 1;
  vec4 wx = w3(t.x), wy = w3(t.y), dx = d3(t.x), dy = d3(t.y); vec3 r = vec3(0);
  for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) { float h = texelFetch(uH, clamp(ivec2(f) + ivec2(i - 1, j - 1), ivec2(0), n), L).r; r += h * vec3(wx[i]*wy[j], dx[i]*wy[j], wx[i]*dy[j]); }
  return vec3(r.x, r.yz / (k * uStep));
}
vec4 soft(sampler2D s, vec2 u, int L) {   // ore and water with round edges instead of squares: the same spline in 4 reads
  float k = float(1 << L); vec2 n = vec2(textureSize(s, L)), q = (u + .5) / k - .5, f = floor(q), t = q - f; vec4 x = w3(t.x), y = w3(t.y);
  vec2 g = vec2(x.x + x.y, y.x + y.y), a = (f - .5 + vec2(x.y, y.y) / g) / n, b = (f + 1.5 + vec2(x.w, y.w) / (1. - g)) / n; float l = float(L);
  return mix(mix(textureLod(s, b, l), textur)FBPAGE",
    R"FBPAGE(eLod(s, vec2(a.x, b.y), l), g.x), mix(textureLod(s, vec2(b.x, a.y), l), textureLod(s, a, l), g.x), g.y);
}
vec3 ramp(float t) {
  vec3 c[7] = vec3[7](vec3(.600,.725,.545), vec3(.722,.800,.600), vec3(.855,.863,.667), vec3(.918,.843,.643), vec3(.871,.737,.541), vec3(.784,.635,.486), vec3(.910,.878,.839));
  float p = clamp(t, 0., .9999) * 6.; int i = int(p); return mix(c[i], c[i + 1], fract(p));
}
float line(float v, float w, float d) { return (1. - smoothstep(w - .5, w + .5, abs(fract(v - .5) - .5) / max(d, 1e-5))) * (1. - smoothstep(.22, .5, d)); }
void main() {
  vec2 px = vec2(gl_FragCoord.x, uRes.y - gl_FragCoord.y) - uRes * .5, w = uC + vec2(px.x * uFlip, px.y) / uS, u = (w - uO) / uStep;
  vec2 m = min(w - uO + uStep * .5, uO + (uN - .5) * uStep - w); float ed = min(m.x, m.y) * uS;
  vec3 pap = vec3(.886, .867, .827) * (1. - .16 * exp(-max(-ed, 0.) / 14.)); if (ed < -3.) { o = vec4(pap, 1); return; }   // beside the site: nothing to work out
  int lw = uS * uStep < 2.5 ? min(uL + 1, 3) : 0, lo = min(lw, max(uL, 1));
  vec2 uv = (u + .5) / uN; vec2 uu = clamp(u, vec2(0), uN - 1.); vec3 hh = hgt(uu, uL); float h = hh.x;
  vec4 tint = texture(uTint, uv), ore = soft(uOre, uu, lo), wat = soft(uWat, uu, lw);
  vec3 c = ramp((h - uLo) / (uHi - uLo)); c = c * (1. - tint.a) + tint.rgb;
  float wet = uOn.z * smoothstep(.34, .66, wat.r), oa = uOn.w * smoothstep(.12, .5, ore.a);
  vec3 oc = ore.rgb / max(ore.a, .01); c = mix(c, oc, oa * .9);
  vec3 n = normalize(vec3(-hh.y * uFlip, 1., -hh.z) * vec3(1.35, 1., 1.35));
  float a = dot(n, normalize(vec3(-.62, .62, -.62))), b = dot(n, normalize(vec3(.25, .62, -.8))), e = dot(n, normalize(vec3(-.8, .62, .25)));
  float sh = (a * .62 + b * .19 + e * .19) / .60, slope = length(hh.yz);
  vec3 lit = c * mix(vec3(.42, .44, .56), vec3(1.07, 1.05, 1.0), clamp(sh, 0., 1.12)); lit *= 1. - .16 * smoothstep(.7, 2.2, slope);
  c = mix(c, lit, uOn.x * (1. - wet));
  float ci = h / uCI, dc = slope / (uCI * uS), mn = line(ci, .5 * uPx, dc), mj = line(ci / 5., .95 * uPx, dc / 5.);
  vec3 ink = mix(vec3(.40, .26, .13), oc * .35, oa);
  c = mix(c, ink, uOn.y * (1. - wet) * max(mn * .34, mj * .66));
  float od = (ore.a - .31) / max(fwidth(ore.a), .01); c = mix(c, oc * .3, (1. - smoothstep(.6, 1.7, abs(od))) * step(.02, oa) * .85);
  if (uSteep > 0.) {   // too steep for trucks, measured over a few metres: amber, then red with stripes
    float g = uL >= 2 ? slope : length(hgt(uu, 2).yz), am = smoothstep(.17, .19, g), rd = smoothstep(.31, .33, g), st = smoothstep(.2, .35, abs(fract((w.x * uFlip + w.y) * uS / (8. * uPx)) - .5));
    c = mix(c, mix(vec3(.98, .68, .10), mix(vec3(.80, .17, .10), vec3(.93, .36, .24), st), rd) * mix(1., clamp(.45 + .55 * sh, .5, 1.1), uOn.x), am * mix(.5, .62, rd) * (1. - wet));
  }
  float dep = wat.g * 12.75 / max(wat.r, .05); vec3 wc = mix(vec3(.60, .80, .87), vec3(.16, .40, .58), 1. - exp(-dep * .55));
  c = mix(c, wc, wet * .93); float wd = (wat.r - .5) / max(fwidth(wat.r), .01); c = mix(c, vec3(.13, .36, .53), (1. - smoothstep(.5, 1.5, abs(wd))) * step(.02, wet) * .8);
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
function uploadColors(x0, y0, x1, y1) {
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
}
function glUpload(x0, y0, x1, y1, colors) {
  if (!gl || !G) return;
  // Bound temporary RGBA buffers even on a full-site download.
  if (colors) for (let y = y0; y < y1; y += 64) uploadColors(x0, y, x1, Math.min(y + 64, y1));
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
let groundKey = "", layersRev = 0;
function drawGround() {
  gcv.style.display = ground.ok && G ? "block" : "none"; if (!ground.ok || !G) return;
  const ci = contourStep(), key = `${view.cx},${view.cz},${view.s},${W},${H},${DPR},${MX()},${ground.rev},${ci},${layersRev}`;
  if (key === groundKey) return; groundKey = key;
  const w = Math.round(W * DPR), h = Math.round(H * DPR); if (gcv.width !== w || gcv.height !== h) { gcv.width = w; gcv.height = h; }
  const s = view.s * DPR, on = (v) => (v ? 1 : 0); let p = G.land;
  gl.viewport(0, 0, w, h); gl.disable(gl.BLEND); gl.useProgram(p.p); gl.bindVertexArray(G.vao);
  ["h", "tint", "ore", "wat"].forEach((k, i) => { gl.activeTexture(gl.TEXTURE0 + i); gl.bindTexture(gl.TEXTURE_2D, G.tex[k]); });
  gl.activeTexture(gl.TEXTURE0);
  gl.uniform1i(p.u.uH, 0); gl.uniform1i(p.u.uTint, 1); gl.uniform1i(p.u.uOre, 2); gl.uniform1i(p.u.uWat, 3);
  gl.uniform2f(p.u.uRes, w, h); gl.uniform2f(p.u.uC, view.cx, view.cz); gl.uniform2f(p.u.uO, ground.x0, ground.z0); gl.uniform2f(p.u.uN, ground.w, ground.h);
  gl.uniform1f(p.u.uS, s); gl.uniform1f(p.u.uStep, ground.step); gl.uniform1f(p.u.uFlip, MX()); gl.uniform1f(p.u.uLo, ground.lo); gl.uniform1f(p.u.uHi, ground.hi); gl.uniform1f(p.u.uCI, ci);
  gl.uniform1i(p.u.uL, Math.max(0, Math.min(LV - 1, Math.round(Math.log2(1.5 / (s * ground.step)))))); gl.uniform4f(p.u.uOn, on(layers.relief), on(layers.contours), on(layers.water), on(layers.ore));
  gl.uniform1f(p.u.uSteep, on(layers.slope)); gl.uniform1f(p.u.uPx, Math.max(1, DPR));
  gl.drawArrays(gl.TRIANGLES, 0, 3);
  if (layers.trees && G.n) {
    p = G.tree; gl.useProgram(p.p); gl.bindVertexArray(G.tvao); gl.enable(gl.BLEND); gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA);
    gl.uniform2f(p.u.uRes, w, h); gl.uniform2f(p.u.uC, view.cx, view.cz); gl.uniform1f(p.u.uS, s); gl.uniform1f(p.u.uFlip, MX());
    for (const sh of [1, 0]) { gl.uniform1f(p.u.uShadow, sh); gl.drawArrays(gl.POINTS, 0, G.n); }
  }
}
let groundBusy = false;
gcv.addEventListener("webglcontextlost", (e) => {
  e.preventDefault();
  G = null; ground.ok = false; groundKey = ""; markDirty();
});
gcv.addEventListener("webglcontextrestored", () => {
  // GPU resources were discarded. Request a new snapshot, including unchanged tiles and trees.
  ground.gen = ground.ver = ground.treeVer = 0;
  ground.H = ground.M = ground.D = ground.trees = null;
  pollGround();
});
async function pollGround() {
  if (groundBusy || !connected || document.hidden || !gl || gl.isContextLost()) return; groundBusy = true;
  try {
    const fr = await fetch("/api/features", { cache: "no-store" }); if (fr.status !== 200) return;   // an older DLL: no ground
    const f = await fr.json(); if (!f.ready) return;
    ground.built = f.roads || [];
    const matKey = JSON.stringify(f.materials), matsNew = matKey !== ground.matKey;
    const r = await fetch(`/api/terrain?since=${matsNew ? 0 : ground.ver}&gen=${ground.gen}`, { cache: "no-store" });
    if (r.status === 200) {
      const buf = await r.arrayBuffer();
      if (gl.isContextLost()) return;
      ground.mats = f.materials;
      takeTerrain(buf, matsNew);
      ground.matKey = matKey;
    }
    if (!G) return;
    const t = await fetch(`/api/trees?since=${ground.treeVer}`, { cache: "no-store" });
    if (t.status === 200) {
      const b = await t.arrayBuffer(); if (!G) return; ground.treeVer = new Uint32Array(b, 0, 1)[0]; ground.trees = new Float32Array(b, 8); G.n = ground.trees.length / 2;
      gl.bindVertexArray(G.tvao); gl.bindBuffer(gl.ARRAY_BUFFER, G.tbuf); gl.bufferData(gl.ARRAY_BUFFER, ground.trees, gl.STATIC_DRAW); gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 0, 0); ground.rev++; markDirty();
    }
    renderLegend();
  } catch (e) { if (!(e instanceof TypeError && /fetch/i.test(e.message))) console.error(e); } finally { groundBusy = false; }
}
setInterval(pollGround, 2500); let legendAt = "";   // what the legend is made from: it is made again only when one of these changes
setInterval(() => { if (document.hidden) return; const k = [S.planSeq, ground.rev, ground.ok, layersRev, S.roads && S.roads.length, (S.roadCond || []).length, JSON.stringify(surfaceSpots().map((p) => p.key)), [...new Set(S.machines.map((m) => m.kind))].join(), ui.sel && ui.sel.id, contourStep(), S.host].join("|"); if (k !== legendAt) { legendAt = k; renderLegend(); } }, 1000); setTimeout(pollGround, 300);
function takeTerrain(buf, matsNew = false) {
  const I = new Uint32Array(buf, 0, 12), F = new Float32Array(buf, 0, 12); if (I[0] !== 0x31544246) return;
  const [, gen, ver, w, h, T, n] = I, first = gen !== ground.gen || !ground.H;
  if (first) { Object.assign(ground, { gen, w, h, step: F[8], x0: F[9], z0: F[10], H: new Float32Array(w * h), M: new Uint8Array(w * h), D: new Uint8Array(w * h), ores: [] }); glReset(); }
  const off = F[11], rects = [];
  let materials = first || matsNew, colors = materials;
  for (let i = 0, o = 48; i < n; i++, o += 8 + T * T * 4) {
    const [tx, ty] = new Uint32Array(buf, o, 2), hq = new Uint16Array(buf, o + 8, T * T), m = new Uint8Array(buf, o + 8 + T * T * 2, T * T), d = new Uint8Array(buf, o + 8 + T * T * 3, T * T);
    const X = tx * T, Y = ty * T, cw = Math.min(T, w - X), ch = Math.min(T, h - Y);
    let repaint = first || matsNew;
    for (let y = 0; y < ch; y++) for (let x = 0, k = (Y + y) * w + X, q = y * T; x < cw; x++, k++, q++) {
      if (ground.M[k] !== m[q]) materials = repaint = true;
      if (ground.D[k] !== d[q]) repaint = true;
      ground.H[k] = hq[q] * .01 + off; ground.M[k] = m[q]; ground.D[k] = d[q];
    }
    colors ||= repaint;
    // Tiles arrive in row order. Batch adjacent uploads without expanding sparse edits to the whole site.
    const last = rects[rects.length - 1];
    if (last && last[1] === Y && last[2] === X && last[4] === repaint) last[2] += cw;
    else rects.push([X, Y, X + cw, Y + ch, repaint]);
  }
  if (n === Math.ceil(w / T) * Math.ceil(h / T)) glUpload(0, 0, w, h, colors);
  else for (const r of rects) glUpload(...r);
  if (G && colors) for (const k of ["tint", "ore", "wat"]) { gl.bindTexture(gl.TEXTURE_2D, G.tex[k]); gl.generateMipmap(gl.TEXTURE_2D); }
  if (first || n > 150) {
    const s = []; for (let k = 0; k < w * h; k += 97) s.push(ground.H[k]); s.sort((a, b) => a - b);
    ground.lo = s[Math.floor(s.length * .01)]; ground.hi = Math.max(ground.lo + 5, s[Math.floor(s.length * .995)]);
  }
  ground.ver = ver; ground.ok = true; ground.rev++; markDirty();
  if (first) { if (!viewBack()) fitNow(); view.fitted = true; }
  if (materials) {
    // A final small edit still needs a refresh even if no more tiles arrive.
    clearTimeout(oreTimer);
    const delay = first || n > 150 ? 0 : ground.oreAt + 10000 - performance.now();
    if (delay <= 0) findOre();
    else oreTimer = setTimeout(() => { if (ground.ok) { findOre(); markDirty(); } }, delay);
  }
}
// ore lying open on the surface, gathered into patches: cells of 4 m that touch or nearly touch
let oreTimer;
function findOre() {
  ground.oreAt = performance.now(); const c = 8, cw = Math.ceil(grou)FBPAGE",
    R"FBPAGE(nd.w / c), ch = Math.ceil(ground.h / c), by = {}; ground.ores = [];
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
  for (const [x, y, an, v] of clAt) { cx.save(); cx.translate(x, y); cx.rotate(an); cx.strokeStyle = "rgba(240,232,214,.85)"; cx.lineWidth = 3; cx.strokeText(v, 0, 0); cx.fillStyle = "#6b4522"; cx.fillText(v, 0, 0); cx.restore(); }
}
// the roads: one look for all of them, staked in the game or drawn here
const runLen = (r) => { let l = 0; for (let i = 1; i < r.length; i++) l += Math.hypot(r[i][0] - r[i - 1][0], r[i][1] - r[i - 1][1]); return l; };
function smoothLine(pts) {   // the line that is driven, its corners rounded a little: what is drawn stays within 2 m of it
  const q = pts.map((p) => toS(p[0], p[1])), n = q.length; cx.beginPath(); cx.moveTo(...q[0]);
  for (let i = 1; i + 1 < n; i++) {
    const a = q[i - 1], p = q[i], b = q[i + 1], la = Math.hypot(a[0] - p[0], a[1] - p[1]) || 1, lb = Math.hypot(b[0] - p[0], b[1] - p[1]) || 1, c = Math.min(la / 2, lb / 2, 6 * view.s);
    cx.lineTo(p[0] + (a[0] - p[0]) * c / la, p[1] + (a[1] - p[1]) * c / la); cx.quadraticCurveTo(p[0], p[1], p[0] + (b[0] - p[0]) * c / lb, p[1] + (b[1] - p[1]) * c / lb);
  }
  if (n > 1) cx.lineTo(...q[n - 1]);
}
const roadsShown = () => layers.built || ui.tool === "road" || (ui.sel && ui.sel.type === "road");
const roadW = (r) => (!roadOne(r) ? Math.max(4.6, Math.min(8 * view.s, 74)) : Math.max(3.2, Math.min(5 * view.s, 46)));   // 5 m for one lane, 8 m for two
function drawRoads() {
  if (!roadsShown()) return;
  const all = allRoads().filter((r) => r.pts.length > 1), links = (S.links || []).filter((l) => l.pts && l.pts.length > 1);
  const isOn = (o, r) => o && o.type === "road" && o.id === r.id, see = Math.max(.26, Math.min(1, 1.45 - view.s * .12));   // closer in, the real ground shows through
  const each = (f) => { for (const l of links) f(l, true); for (const r of all) f(r, false); };
  cx.lineCap = cx.lineJoin = "round";
  each((r, link) => { const sel = !link && isOn(ui.sel, r), hov = !link && isOn(ui.hover, r); smoothLine(r.pts); cx.strokeStyle = sel ? "#2f6fb3" : hov ? "#2b1806" : link ? "rgba(74,44,16,.5)" : "rgba(74,44,16,.9)"; cx.lineWidth = roadW(r) + (sel || hov ? 5 : 2.6); cx.stroke(); });
  if (view.s > 3.7) { cx.globalCompositeOperation = "destination-out"; cx.strokeStyle = "#000"; each((r) => { smoothLine(r.pts); cx.lineWidth = roadW(r); cx.stroke(); }); cx.globalCompositeOperation = "source-over"; }
  each((r, link) => { smoothLine(r.pts); cx.strokeStyle = link ? `rgba(252,232,178,${(see * .8).toFixed(2)})` : `rgba(246,210,122,${see.toFixed(2)})`; cx.lineWidth = roadW(r); cx.stroke(); });
  // two lanes: a thin broken line down the middle
  cx.setLineDash([7, 7]); cx.lineCap = "butt"; cx.lineWidth = Math.max(1, Math.min(2, view.s * .4)); cx.strokeStyle = "rgba(74,44,16,.6)";
  for (const r of all) if (!roadOne(r)) { smoothLine(r.pts); cx.stroke(); }
  cx.setLineDash([]);
  // a passing place marked on a one-lane road: that stretch drawn as the two lanes it is, 18 m each way
  for (const w of mpWays()) {
    if (!w.bay) continue; let on = null;
    for (const r of all) { if (!roadOne(r)) continue; const n = roadNear(r, [w.x, w.z]); if (n.d < 18 && (!on || n.d < on.n.d)) on = { r, n }; }
    if (!on) continue;
    const L = runLen(on.r.pts), cut = roadCut(on.r.pts, Math.max(0, on.n.at - 18), Math.min(L, on.n.at + 18)), W2 = roadW({ oneLane: false });
    cx.lineCap = "butt"; pathLine(cut); cx.strokeStyle = "rgba(74,44,16,.9)"; cx.lineWidth = W2 + 2.6; cx.stroke(); cx.strokeStyle = "#f6d27a"; cx.lineWidth = W2; cx.stroke();
    cx.setLineDash([7, 7]); cx.lineWidth = Math.max(1, Math.min(2, view.s * .4)); cx.strokeStyle = "rgba(74,44,16,.6)"; cx.stroke(); cx.setLineDash([]);
  }
  // an exact line: one unbroken line down the middle, the line that is driven
  cx.lineWidth = Math.max(1.2, Math.min(2.4, view.s * .5)); cx.strokeStyle = "rgba(74,44,16,.8)";
  for (const r of all) if (r.exact) { pathLine(r.pts); cx.stroke(); }
  cx.lineCap = "round";
  // a one-lane stretch trucks hold or wait for: tinted
  // a one-lane stretch a truck holds: in that truck's colour (Plans and who waits); one trucks wait for: lightly tinted
  const taken = new Map(), waiting = new Set(), f = planFocus(); for (const s of S.sections) { if (s.users.length) taken.set(s.sec, s.users[0]); if (s.waiting.length) waiting.add(s.sec); }
  if (taken.size || waiting.size) for (const r of all) for (let i = 0, j; i + 1 < r.pts.length; i = j) {   // one line for each stretch, so its see-through colour is even
    const of = (n) => { const sec = r.secs ? r.secs[n] : -1; return taken.has(sec) ? "t" + taken.get(sec) : waiting.has(sec) ? "w" : ""; }, is = of(i);
    for (j = i + 1; j + 1 < r.pts.length && of(j) === is;) j++;
    if (!is) continue;
    const who = is[0] === "t" && machine(is.slice(1)), col = who && layers.plans ? hueOf(who) : "#e8702a", a = is === "w" ? "4d" : f && who && who !== f ? "40" : "8c";
    pathLine(r.pts.slice(i, j + 1)); cx.lineCap = "butt"; cx.strokeStyle = is === "w" ? "#c98a12" + a : col + a; cx.lineWidth = roadW(r); cx.stroke(); cx.lineCap = "round";
  }
  drawRoadBreaks();
  for (const r of all) {
    const sel = isOn(ui.sel, r);
    if (sel) for (const p of r.pts) { const [a, b] = toS(p[0], p[1]); cx.fillStyle = "#fff"; cx.strokeStyle = isStaked(r) ? "#4a2c10" : "#2f6fb3"; cx.lineWidth = isStaked(r) ? 1.3 : 2; cx.beginPath(); cx.arc(a, b, isStaked(r) ? 3 : 5.5, 0, 7); cx.fill(); cx.stroke(); }
    const L = runLen(r.pts), hov = isOn(ui.hover, r); if (!ui.labels && !sel && !hov || L * view.s < 60 && !sel && !hov) continue;
    if (!sel && !hov) { roadName(r, L); continue; }   // its name lies along it; the one in hand gets the full label
    const d = roadW(r) / 2 + 4, at = []; for (const [x, y] of alongRoad(r.pts, L)) at.push([x, y + d], [x, y - d - 13]);   // it may stand at a few places along the road
    mapLabels.push({ k: "r" + r.id, t: `${r.label} · ${Math.round(L)} m`, s: r.label, brief: view.s < .6 && !sel && !hov, at, c: sel ? "#1f5a99" : "#4a2c0c", b: 1, pr: sel ? 1 : hov ? 3 : 8 });
  }
}
// roll jobs: each piece of the stretch as a band as wide as what is rolled, coloured by the passes it has had
function drawRolls() {
  for (const j of S.rolls || []) {
    if (!j.bays || !(j.active || j.done || j.got)) continue;
    cx.lineCap = "butt"; cx.lineJoin = "round";
    for (const b of j.bays) {
      const k = j.passes ? Math.min(1, b.done / j.passes) : 0;
      pathLine(b.pts); cx.lineWidth = Math.max(3, (j.W || 5) * view.s); cx.strokeStyle = k >= 1 ? "rgba(46,160,90,.45)" : k > 0 ? "rgba(123,111,208,.38)" : "rgba(123,111,208,.16)"; cx.stroke();
      if (b.now) { cx.setLineDash([6, 5]); cx.lineWidth = Math.max(1.5, Math.min(3, view.s * .5)); cx.strokeStyle = j.zone ? "#5a4fb0" : "rgba(90,79,176,.55)"; pathLine(b.pts); cx.stroke(); cx.setLineDash([]); }
    }
    cx.lineCap = "round";
    const mid = j.bays[Math.floor(j.bays.length / 2)], at = mid && mid.pts[Math.floor(mid.pts.length / 2)];
    if (at && (ui.labels || j.active)) { const [x, y] = toS(at[0], at[1]); mapLabels.push({ k: "roll" + j.id, t: `${j.name}: ${j.need ? Math.round(100 * j.got / j.need) : 0}% rolled`, s: j.name, at: [[x, y - 14]], c: "#4a3f9a", b: 1, pr: 4 }); }
  }
}
// a road's name, written along it where it fits
function roadName(r, L) {
  const font = "700 11px system-ui", tw = textW(font, r.label), len = L * view.s; if (tw + 18 > len) return;
  const n = len > 900 ? 2 : 1;   // a long road says it twice
  for (let k = 0; k < n; k++) {
    const mid = L * (n === 1 ? .5 : k ? .75 : .25), h = tw / 2 / view.s, [ax, ay] = toS(...roadPt(r.pts, mid - h)), [bx, by] = toS(...roadPt(r.pts, mid + h)), [mx, my] = toS(...roadPt(r.pts, mid));
    if (mx < -tw || my < -tw || mx > W + tw || my > H + tw || Math.hypot(bx - ax, by - ay) < tw * .8) continue;   // off the screen, or a bend too tight to read it on
    let ang = Math.atan2(by - ay, bx - ax); if (Math.cos(ang) < 0) ang += Math.PI;
    cx.save(); cx.translate(mx, my); cx.rotate(ang); cx.font = font; cx.textAlign = "center"; cx.textBaseline = "middle"; cx.lineJoin = "round";
    cx.strokeStyle = "rgba(255,246,214,.92)"; cx.lineWidth = 3.5; cx.strokeText(r.label, 0, .5); cx.fillStyle = "#4a2c0c"; cx.fillText(r.label, 0, .5); cx.restore();
  }
}
// a break: where one road ends and the next begins, a bar across the road
function drawRoadBreaks() {
  if (view.s < .45) return;
  for (const j of roadJoints()) {
    const r = j.a, n = r.pts.length, e = j.ae ? r.pts[n - 1] : r.pts[0], f = j.ae ? r.pts[n - 2] : r.pts[1], [sx, sy] = toS(...j.p), [ex, ey] = toS(...e), [fx, fy] = toS(...f);
    const l = Math.hypot(fx - ex, fy - ey) || 1, nx = -(fy - ey) / l, ny = (fx - ex) / l, h = Math.max(roadW(j.a), roadW(j.b)) / 2 + 4;
    cx.lineCap = "round"; cx.beginPath(); cx.moveTo(sx - nx * h, sy - ny * h); cx.lineTo(sx + nx * h, sy + ny * h);
    cx.strokeStyle = "#4a2c10"; cx.lineWidth = 5; cx.stroke(); cx.strokeStyle = "#fff"; cx.lineWidth = 2.2; cx.stroke();
  }
}
function alongRoad(pts, L) {   // points on the screen at a half, a third, two thirds... of a road's length
  const out = [], want = [.5, .34, .66, .18, .82]; let l = 0;
  for (let i = 1; i < pts.length; i++) { const a = pts[i - 1], b = pts[i], d = Math.hypot(b[0] - a[0], b[1] - a[1]); want.forEach((f, n) => { const t = (f * L - l) / (d || 1); if (t >= 0 && t <= 1 && !out[n]) out[n] = toS(a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t); }); l += d; }
  return out.filter(Boolean);
}
const isSell = (m) => m.name === "feeder";
function pill(x, y, text, bg, fg) {   // a map pin: a label with its tip on (x, y)
  cx.font = "800 12px system-ui"; const w = cx.measureText(text).width + 18, h = 22, t = y - 12 - h;
  cx.shadowColor = "rgba(0,0,0,.35)"; cx.shadowBlur = 6; cx.shadowOffsetY = 2; cx.fillStyle = bg; roundRect(x - w / 2, t, w, h, 7); cx.fill(); cx.beginPath(); cx.moveTo(x - 6, t + h - 1); cx.lineTo(x, y); cx.lineTo(x + 6, t + h - 1); cx.fill(); cx.shadowColor = "transparent"; cx.shadowBlur = cx.shadowOffsetY = 0;
  cx.strokeStyle = "rgba(255,255,255,.9)"; cx.lineWidth = 1.4; roundRect(x - w / 2, t, w, h, 7); cx.stroke();
  cx.fillStyle = fg; cx.textAlign = "center"; cx.textBaseline = "middle"; cx.fillText(text, x, t + h / 2 + .5); labelBoxes.push([x - w / 2, t, w, h + 12]);
}
let sellBox = null;   // where the sell site's pin is on the screen: it can be clicked like the machine
function drawSell() {
  sellBox = null; if (!layers.sell) return;
  for (const m of S.machines) if (isSell(m)) {
    const on = [ui.sel, ui.hover].some((q) => q && q.type === "machine" && q.id === m.name);
    pill(...toS(m.x, m.z), view.s < .5 ? "$ SELL" : "$ SELL ORE", on ? "#2f6fb3" : "#1d7a46", "#fff");
    const [x, y, w, h] = labelBoxes[labelBoxes.length - 1]; sellBox = { id: m.name, x, y, w, h };
  }
}
function oreLabels() {
  if (!layers.ore) return;
  for (const o of ground.ores) {
    if (o.area * view.s < 60) continue; const [x, y] = toS(o.x, o.z); if (x < -40 || y < -20 || x > W + 40 || y > H + 20) continue;
    mapLabels.push({ t: `${o.name} · ${o.area < 100 ? Math.round(o.area) : (Math.round(o.area / 10) * 10).toLocaleString("en")} m²`, s: o.name, k: "o" + o.name + o.x + "," + o.z, at: [[x, y - 7], [x, y + 12], [x, y - 26]], c: ORE_INK[o.name], b: 1, pr: 7 });
  }
}
// every name on the map is asked for in mapLabels and placed at the end, the one that matters most first: it takes the first
// free spot round its thing, a shorter text if only that fits, or is left out. Nothing is put over a machine or the buttons.
//   {t, x, y, c, b, pr}: a plain text under (x, y)    s: a shorter text    brief: only the shorter one    force: shown whatever is in the way
//   at: [[x, y], ...] spots instead of one    box: [x, y, half width, half height] of the thing, the spots are round it
//   k: what it belongs to, so it keeps its spot    chip: {bg, fg, line, dot} on a little plate    pr: 0 needs you, 1 selected, 2 a trip, 3 moving ... 8 roads
let mapLabels = [], labelBoxes = [], machineBoxes = [], hudBoxes = [], hudAt = 0, spotOf = new Map();
const textWs = new Map();
function textW(font, t) { const k = font + t; let w = textWs.get(k);)FBPAGE",
    R"FBPAGE( if (w == null) { if (textWs.size > 800) textWs.clear(); cx.font = font; w = cx.measureText(t).width; textWs.set(k, w); } return w; }
const boxHit = (b, list, m) => list.some((o) => b[0] < o[0] + o[2] + m && o[0] < b[0] + b[2] + m && b[1] < o[1] + o[3] + m && o[1] < b[1] + b[3] + m);
function placeNames() {
  const now = performance.now();
  if (now - hudAt > 500) {   // the cards and buttons that lie on the map
    hudAt = now; const o = cv.getBoundingClientRect(); hudBoxes = [];
    for (const el of document.querySelectorAll("#north, #layers, #hint, #log, #mapctl .grp, #scale")) { const r = el.getBoundingClientRect(); if (r.width && r.height && r.width * r.height < W * H * .4) hudBoxes.push([r.left - o.left, r.top - o.top, r.width, r.height]); }
  }
  const spots = new Map(), put = [];
  for (const l of mapLabels.sort((a, b) => a.pr - b.pr)) { const p = placeName(l); if (p) { put.push(p); if (l.k) spots.set(l.k, p.i); } }
  spotOf = spots;
  for (let i = put.length - 1; i >= 0; i--) (put[i].l.chip ? chipLabel : haloLabel)(put[i].l, put[i].t, put[i].b);
}
function placeName(l) {
  const font = l.chip ? (l.pr < 2 ? "700" : "600") + " 12.5px system-ui" : (l.b ? "700 12.5px" : "600 12px") + " system-ui", h = l.chip ? 20 : 16, was = l.k ? spotOf.get(l.k) : null; l.font = font;
  const [ax, ay] = l.box || [l.x, l.y]; if (!l.at && (ax < -30 || ay < -30 || ax > W + 30 || ay > H + 30)) return null;
  let first = null;
  for (const t of l.brief ? [l.s] : l.s && l.s !== l.t ? [l.t, l.s] : [l.t]) {
    const w = textW(font, t) + (l.chip ? (l.chip.dot ? 25 : 13) : 6); let at;
    if (l.box) { const [x, y, ex, ey] = l.box, g = 4; at = [[x - w / 2, y + ey + g], [x - w / 2, y - ey - g - h], [x + ex + g, y - h / 2], [x - ex - g - w, y - h / 2], [x + ex * .6 + g, y + ey * .7 + g], [x - ex * .6 - g - w, y + ey * .7 + g]]; }
    else at = (l.at || [[l.x, l.y]]).map(([x, y]) => [x - w / 2, y - 1]);
    const n = at.length, start = was != null && was < n ? was : 0;
    for (let q = 0; q < n; q++) {
      const i = (start + q) % n, b = [at[i][0], at[i][1], w, h], m = was === i ? -2 : 2;   // the spot it has may touch a little, so it does not flicker
      if (n > 1 && (b[0] < 2 || b[1] < 2 || b[0] + w > W - 2 || b[1] + h > H - 2)) continue;
      if (!first) first = { l, t, b, i };
      if (boxHit(b, labelBoxes, m) || boxHit(b, machineBoxes, m - 1) || boxHit(b, hudBoxes, m)) continue;
      labelBoxes.push(b); return { l, t, b, i };
    }
  }
  if (l.force && first) { labelBoxes.push(first.b); return first; }
  return null;
}
function haloLabel(l, t, b) {
  cx.font = l.font; cx.textAlign = "center"; cx.textBaseline = "top"; cx.lineJoin = "round"; const x = b[0] + b[2] / 2, y = b[1] + 1;
  cx.strokeStyle = "rgba(255,252,243,.92)"; cx.lineWidth = 3.6; cx.strokeText(t, x, y); cx.fillStyle = l.c; cx.fillText(t, x, y);
}
function chipLabel(l, t, b) {
  const c = l.chip, [x, y, w, h] = b;
  cx.fillStyle = "rgba(30,25,15,.28)"; roundRect(x, y + 1.5, w, h, 5); cx.fill();
  cx.fillStyle = c.bg; roundRect(x, y, w, h, 5); cx.fill(); cx.strokeStyle = c.line; cx.lineWidth = c.bar ? 1.5 : 1; cx.stroke();
  if (c.bar) { cx.save(); roundRect(x, y, w, h, 5); cx.clip(); cx.fillStyle = c.bar; cx.fillRect(x, y, 3.5, h); cx.restore(); }
  if (c.dot) { cx.fillStyle = c.dot; cx.beginPath(); cx.arc(x + 10, y + h / 2, 3.5, 0, 7); cx.fill(); }
  cx.font = l.font; cx.fillStyle = c.fg; cx.textAlign = "left"; cx.textBaseline = "middle"; cx.fillText(t, x + (c.dot ? 18 : 6.5), y + h / 2 + .5);
}
const nice = (n) => (n === "walker_you" ? "You" : n.replace(/^delivered_/, "").replace(/_/g, " ").replace(/^./, (c) => c.toUpperCase()));
// ---- road surface (roadcond.cpp): each road's stretches by roughness, and its bad spots, worst first
const RC_LEVEL = ["#3f9b4f", "#e0b83a", "#e57b2c", "#c92f1c"], RC_KIND = { pothole: ["Pothole", "#8a3b12"], rut: ["Rut", "#6b4a8f"], heap: ["Heap", "#c2701d"], ridge: ["Ridge", "#a0712c"], washboard: ["Washboard", "#2f6fb3"], cross: ["Side slope", "#4a6b7a"], edge: ["Edge", "#7a7a6a"] };
function surfaceSpots() {   // every road's spots, worst first, with the road they are on
  const out = []; if (!S.roadCond) return out;
  for (const r of S.roadCond.roads) for (const p of r.spots || []) if (p.sev >= .25 && p.kind !== "edge") out.push({ ...p, road: r.id, roadName: (allRoads().find((q) => q.id === r.id) || {}).label || r.name, key: r.id + ":" + p.i });
  return out.sort((a, b) => b.sev - a.sev);
}
function spotText(p) {
  const [k] = RC_KIND[p.kind] || [p.kind], cm = (v) => Math.round(Math.abs(v) * 100);
  const size = p.kind === "rut" || p.kind === "washboard" || p.kind === "cross" ? `${Math.round(p.len)} m long` : `${p.len.toFixed(1)} × ${p.wid.toFixed(1)} m`;
  const d = p.kind === "cross" ? `${cm(p.depth)}% side slope` : p.kind === "washboard" ? `${cm(p.depth)} cm waves` : `${cm(p.depth)} cm ${p.depth < 0 ? "deep" : "high"}`;
  return `${k} · ${d} · ${size}${p.vol >= .1 ? ` · ${p.vol.toFixed(1)} m³` : ""}`;
}
function surfaceList(all) {
  if (!S.roadCond) return `<div class="rclist"><div class="rcn">Waiting for the ground along the roads…</div></div>`;
  const coarse = S.roadCond.roads.some((r) => r.known && !r.seesRuts);
  let h = `<div class="rclist"><div class="stkey" style="padding:0 0 4px"><span><i style="background:${RC_LEVEL[0]}"></i>good</span><span><i style="background:${RC_LEVEL[2]}"></i>poor</span><span><i style="background:${RC_LEVEL[3]}"></i>bad</span></div>`;
  if (coarse) h += `<div class="rcn" title="Heights 1 m apart: ruts, small potholes and short washboard do not show">Some roads only from the 1 m ground: ruts may not show</div>`;
  if (!all.length) h += `<div class="rcn">No bad spots on the roads</div>`;
  all.slice(0, 8).forEach((p, n) => {
    const fix = p.kind === "heap" || p.kind === "cross" || (p.kind === "ridge" && p.depth > .15) ? "Regrade" : "Roll";
    h += `<div class="rcs${ui.rcSpot === p.key ? " on" : ""}" title="${esc(p.roadName)}, ${Math.round(p.s)} m along: ${esc(spotText(p))}"><i style="background:${(RC_KIND[p.kind] || [, "#888"])[1]}"></i><span>${esc((RC_KIND[p.kind] || [p.kind])[0])} ${p.kind === "cross" ? Math.round(Math.abs(p.depth) * 100) + "%" : Math.round(Math.abs(p.depth) * 100) + " cm"} · ${esc(p.roadName)}</span><button type="button" data-rcgo="${n}">Show</button><button type="button" data-rcfix="${n}" title="${fix} this stretch">${fix}</button></div>`;
  });
  if (all.length > 8) h += `<div class="rcn">and ${all.length - 8} more</div>`;
  return h + `</div>`;
}
function drawSurface() {
  if (!layers.surface || !S.roadCond) return;
  cx.lineCap = "butt"; cx.lineJoin = "round";
  for (const r of S.roadCond.roads) {
    if (!r.known) continue; const w = Math.max(3, Math.min(r.width * view.s * .55, 60));
    for (const t of r.stretches) { if (!t.pts || t.pts.length < 2) continue; pathLine(t.pts); cx.strokeStyle = RC_LEVEL[t.level] + (t.level ? "d0" : "90"); cx.lineWidth = w; cx.stroke(); }
  }
  cx.lineCap = "round";
  for (const p of surfaceSpots()) {
    const [a, b] = toS(p.x, p.z), on = ui.rcSpot === p.key, rad = Math.max(3.5, Math.min(14, Math.max(p.kind === "rut" || p.kind === "washboard" || p.kind === "cross" ? 1 : p.len, 1) * view.s * .5)) + (on ? 2 : 0);
    if (p.kind === "rut" || p.kind === "washboard" || p.kind === "cross") {   // a long one: a bar along the road from s0 to s1
      const road = S.roadCond.roads.find((q) => q.id === p.road), pts = [];
      if (road) for (const t of road.stretches) if (t.s1 >= p.s0 && t.s0 <= p.s1) pts.push(...t.pts);
      if (pts.length > 1) { pathLine(pts); cx.setLineDash(p.kind === "washboard" ? [3, 3] : []); cx.strokeStyle = (RC_KIND[p.kind] || [, "#888"])[1]; cx.lineWidth = on ? 4 : 2.2; cx.stroke(); cx.setLineDash([]); }
    }
    cx.beginPath(); cx.arc(a, b, rad, 0, 7); cx.fillStyle = (RC_KIND[p.kind] || [, "#888"])[1]; cx.fill(); cx.strokeStyle = on ? "#fff" : "rgba(255,255,255,.85)"; cx.lineWidth = on ? 3 : 1.4; cx.stroke();
    if (on || view.s > 4) mapLabels.push({ k: "rc" + p.key, t: spotText(p), s: (RC_KIND[p.kind] || [p.kind])[0], at: [[a, b + rad + 4]], c: "#4a2c0c", b: 1, pr: on ? 1 : 9 });
  }
}
// the layers card
const LAYERS = [["relief", "Relief"], ["contours", "Contours"], ["slope", "Steep ground"], ["trees", "Trees"], ["water", "Water"], ["ore", "Ore on the surface"], ["built", "Roads"], ["surface", "Road surface"], ["sell", "Sell site"], ["keepout", "Keep-out zones"], ["machines", "Other machines"], ["plans", "Plans and who waits"], ["routes", "Job routes"], ["grid", "Grid"]];
let legendHtml = "";
// what the colours and marks mean: machines, places, the marks over a machine, and the lines between them
function legendKey() {
  const kinds = [...new Set(S.machines.map((m) => m.kind))].filter((k) => k !== "person" && KIND_COLOR[k]);
  const NAME = { hauler: "Haulers", truck: "Trucks", loader: "Loaders", dozer: "Dozers", roller: "Rollers", excavator: "Excavators", other: "Other" }, PL = { dig: "Dig", load: "Load spot", dump: "Dump spot", fill: "Fill site", park: "Park" };
  let h = `<details class="lkey" ${localStorage.fbKey === "1" ? "open" : ""}><summary>What the marks mean</summary><div class="lk">`;
  if (kinds.length) h += `<b>Machines</b><span>${kinds.map((k) => `<i class="sq" style="background:${KIND_COLOR[k]}"></i>${NAME[k] || k}`).join(" ")}<br><span class="muted">each one a shade of its own</span></span>`;
  h += `<b>Places</b><span>${Object.entries(PL).map(([k, t]) => `<i class="sq" style="background:${PLACE_COLOR[k]}"></i>${t}`).join(" ")}</span>`;
  h += `<b>Over a machine</b><span><i class="mk" style="background:#c98a12">II</i>waits <i class="mk" style="background:#c0392b">!</i>stuck or can't go <i class="mk ring"></i>selected</span>`;
  h += `<b>Lines</b><span><i class="ln" style="border-top:3px solid #e8702a"></i>its way ahead <i class="ln" style="border-top:3px dotted #6b4a2a"></i>waits for <i class="ln band"></i>one lane it holds</span>`;
  return h + `</div></details>`;
}
function renderLegend() {
  const len = allRoads().reduce((a, r) => a + runLen(r.pts), 0), ore = {}; for (const o of ground.ores) ore[o.name] = (ore[o.name] || 0) + o.area;
  const sub = { built: len ? (len / 1000).toFixed(1) + " km" : "", trees: ground.trees ? (ground.trees.length / 2).toLocaleString("en") : "" };
  const rcAll = surfaceSpots(); sub.surface = S.roadCond ? (rcAll.length ? `${rcAll.length} bad spot${rcAll.length > 1 ? "s" : ""}` : "no bad spots") : "";
  const spots = viewSpots(); sub.contours = ground.ok && layers.contours ? `every ${contourStep()} m` : "";
  let h = `<div class="spots"><button type="button" data-spot="site">Whole site</button>${spots.map((v) => `<button type="button" data-spot="${v.k}" title="${v.tip}">${v.t}</button>`).join("")}</div>`;
  h += LAYERS.filter(([k]) => ground.ok || !/^(relief|contours|slope|trees|water|ore|grid)$/.test(k)).map(([k, t]) => `<label${k === "slope" ? ' title="Ground too steep for trucks"' : ""}><input type="checkbox" data-layer="${k}" ${layers[k] ? "checked" : ""}><i class="k k-${k}"></i>${t}<em>${sub[k] || ""}</em></label>${k === "slope" && layers.slope ? '<div class="stkey"><span><i class="s1"></i>over 18%</span><span><i class="s2"></i>over 32%</span></div>' : ""}${k === "surface" && layers.surface ? surfaceList(rcAll) : ""}`).join("");
  h += legendKey();
  if (ground.ok) {
    h += `<div class="ores">` + Object.entries(ore).map(([n, a]) => `<span><i style="background:${ORE_COLOR[n]}"></i>${n}<em>${Math.round(a).toLocaleString("en")} m²</em></span>`).join("") + `</div>`;
    h += `<div class="ramp"><i id="rampAt"></i></div><div class="rampt"><span>${Math.round(ground.lo)} m</span><span>height</span><span>${Math.round(ground.hi)} m</span></div>`;
  }
  if (h === legendHtml) return; legendHtml = h; const at = $("layerList").contains(document.activeElement) ? document.activeElement.dataset : {}; $("layerList").innerHTML = h;
  const back = at.layer ? `[data-layer=${at.layer}]` : at.spot ? `[data-spot=${at.spot}]` : ""; if (back && $("layerList").querySelector(back)) $("layerList").querySelector(back).focus({ preventScroll: true });
  $("layerList").querySelectorAll(".lkey").forEach((el) => (el.ontoggle = () => { localStorage.fbKey = el.open ? "1" : "0"; }));
  $("layerList").querySelectorAll("[data-spot]").forEach((el) => (el.onclick = () => { goSpot(el.dataset.spot); if (narrow.matches) $("layers").classList.add("shut"); }));
  $("layerList").querySelectorAll("[data-rcgo]").forEach((el) => (el.onclick = () => { const p = surfaceSpots()[+el.dataset.rcgo]; if (!p) return; ui.rcSpot = p.key; legendHtml = ""; renderLegend(); markDirty(); ui.follow = false; $("bFollow").classList.remove("on"); glideTo(p.x, p.z, Math.max(view.s, 5), 650); }));
  $("layerList").querySelectorAll("[data-rcfix]").forEach((el) => (el.onclick = () => { const p = surfaceSpots()[+el.dataset.rcfix]; if (p) api("road.fix", { road: p.road, spot: p.i }).then((r) => r.ok && toast(r.note || "Asked for")); }));
  $("layerList").querySelectorAll("[data-layer]").forEach((el) => (el.onchange = () => { layers[el.dataset.layer] = el.checked; layersRev++; localStorage.fbLayers = JSON.stringify(layers); legendHtml = ""; renderLegend(); markDirty(); }));
}
$("layerHead").onclick = () => { const s = $("layers").classList.toggle("shut"); $("layerHead").setAttribute("aria-expanded", !s); if (!narrow.matches) localStorage.fbLayersShut = s ? "1" : "0"; };
const narrow = matchMedia("(max-width: 860px)"), fitLayers = () => $("layerHead").setAttribute("aria-expanded", !$("layers").classList.toggle("shut", localStorage.fbLayersShut === "1" || narrow.matches));
narrow.addEventListener("change", fitLayers); fitLayers();
renderLegend();

// ======================================================================================================== drawing
// Demand-driven rendering: 0 FPS when idle or tab is hidden, immediate frames on camera motion or pointer interaction,
// and capped at 20 FPS during passive telemetry interpolation so the browser does not compete with Dirt Town on the GPU.
let mapDirty = true, animUntil = 0, lastDrawAt = 0, rafId = 0;
function markDirty(animateMs = 0) {
  mapDirty = true;
  if (animateMs > 0) animUntil = Math.max(animUntil, performance.now() + animateMs);
  if (!rafId && !document.hidden) rafId = requestAnimationFrame(drawFrame);
}
function drawFrame(now) {
  rafId = 0;
  if (document.hidden) return;
  const activeCamera = !!(glide || coast);
  const animating = now < animUntil;
  if (!mapDirty && !activeCamera && (!animating || now - lastDrawAt < 50)) {
    if (animating) rafId = requestAnimationFrame(drawFrame);
    return;
  }
  mapDirty = false; lastDrawAt = now;
  draw();
  if (glide || coast || now < animUntil || (ui.follow && ui.sel && ui.sel.type === "machine")) {
    rafId = requestAnimationFrame(drawFrame);
  }
}
// the map's paper, grid and quiet ink follow the theme (the rest of the map keeps its own colours: they mean something)
const pal = {};
function readPalette() { const)FBPAGE",
    R"FBPAGE( cs = getComputedStyle(document.documentElement); for (const k of ["map", "map-grid", "map-grid2", "ink", "ink2", "ink3", "accent", "surface", "rule"]) pal[k] = cs.getPropertyValue("--" + k).trim(); }
readPalette();
function draw() { withHidden(drawMap); }
function drawMap() {
  cx.setTransform(DPR, 0, 0, DPR, 0, 0);
  cx.clearRect(0, 0, W, H); if (!ground.ok || !G) { cx.fillStyle = pal.map || "#eceeef"; cx.fillRect(0, 0, W, H); }
  stepView();
  if (ui.follow && ui.sel && ui.sel.type === "machine") {
    const m = machine(ui.sel.id);
    if (m) {
      const p = drawnPose(m), dx = p.x - view.cx, dz = p.z - view.cz;
      if (Math.hypot(dx, dz) > 0.05) { view.cx += dx * 0.15; view.cz += dz * 0.15; animUntil = Math.max(animUntil, performance.now() + 100); }
    }
  }
  labelBoxes = []; mapLabels = []; machineBoxes = [];
  drawGround(); if (layers.grid || !ground.ok) drawGrid(); drawContourLabels(); drawRoads(); drawSurface(); drawRolls(); drawSites(); drawKeepOuts(); if (ui.trails) drawTrails(); drawPlaces(); manualDraw(); waitDraw(); drawBadSpots(); drawPaths(); drawLinks(); drawSell(); drawMachines(); drawDraft(); oreLabels();
  placeNames();   // names last, so none is hidden under a machine
  updateScale();
}
function drawGrid() {
  const steps = [5, 10, 25, 50, 100, 250, 500, 1000];
  let minor = steps.find((s) => s * view.s >= 18) || 1000, major = steps.find((s) => s >= minor * 5) || minor * 5;
  const [ax, az] = toW(0, H), [bx, bz] = toW(W, 0);
  const x0 = Math.min(ax, bx), x1 = Math.max(ax, bx), z0 = Math.min(az, bz), z1 = Math.max(az, bz);
  for (const [step, col, lw] of [[minor, pal["map-grid"] || "#e1e4e7", 1], [major, pal["map-grid2"] || "#cfd3d8", 1.2]]) {
    cx.strokeStyle = col; cx.lineWidth = lw; cx.beginPath();
    for (let x = Math.floor(x0 / step) * step; x <= x1; x += step) { const [sx] = toS(x, 0); cx.moveTo(Math.round(sx) + .5, 0); cx.lineTo(Math.round(sx) + .5, H); }
    for (let z = Math.floor(z0 / step) * step; z <= z1; z += step) { const [, sy] = toS(0, z); cx.moveTo(0, Math.round(sy) + .5); cx.lineTo(W, Math.round(sy) + .5); }
    cx.stroke();
  }
  cx.fillStyle = pal.ink3 || "#8a9099"; cx.font = "10px 'Segoe UI', system-ui"; cx.textBaseline = "top";
  for (let x = Math.floor(x0 / major) * major; x <= x1; x += major) { const [sx] = toS(x, 0); cx.fillText("x " + x, sx + 3, 4); }
  cx.textBaseline = "bottom";
  for (let z = Math.floor(z0 / major) * major; z <= z1; z += major) { const [, sy] = toS(0, z); cx.fillText("z " + z, 4, sy - 2); }
}
function pathLine(pts) { cx.beginPath(); pts.forEach(([x, z], i) => { const [a, b] = toS(x, z); i ? cx.lineTo(a, b) : cx.moveTo(a, b); }); }
function drawTrails() {   // where each machine has driven: a thin line in its colour, fainter the older it is
  cx.lineCap = cx.lineJoin = "round"; cx.lineWidth = view.s < 1.5 ? 1.4 : 2;
  for (const [name, pts] of Object.entries(trails)) {
    const m = machine(name); if (!m || pts.length < 2) continue;
    const col = shade(hueOf(m), -30), n = pts.length, part = Math.max(1, Math.ceil(n / 3));
    for (let i = 0, a = 0; i < n - 1; i += part, a++) { pathLine(pts.slice(i, i + part + 1)); cx.strokeStyle = col + (n - i <= part ? "a0" : a ? "66" : "38"); cx.stroke(); }
  }
}
// a truck's outline at a place: its front at (x, z), the body behind
function ghostTruck(x, z, h, color, dashed, label) {
  const [sx, sy] = toS(x, z), [dx, dy] = dirS(h), px = -dy, py = dx, s = view.s;
  const L = 10.5 * s, Wd = Math.max(2.9 * s, 6);
  cx.save(); cx.translate(sx, sy); cx.rotate(Math.atan2(dy, dx));
  const back = -Math.max(L - 1.5 * s, 10), len = Math.max(L, 14), cab = back + len - Math.max(2.6 * s, 4);
  cx.lineJoin = "round"; cx.fillStyle = color + "30"; cx.strokeStyle = "rgba(255,252,243,.85)"; cx.lineWidth = 4.5;
  roundRect(back, -Wd / 2, len, Wd, 3); cx.fill(); cx.stroke(); cx.fillStyle = color + "55"; cx.fillRect(cab, -Wd / 2, back + len - cab, Wd);   // where its front goes
  cx.setLineDash(dashed ? [5, 3.5] : []); cx.strokeStyle = color; cx.lineWidth = 2; roundRect(back, -Wd / 2, len, Wd, 3); cx.stroke(); cx.setLineDash([]);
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
const PLACE_FAR = 1.7;   // below this many pixels a metre a place is a badge, above it the spot itself
const SEL_CHIP = { bg: "#2f6fb3", fg: "#fff", line: "#fff" }, PLAIN_CHIP = { bg: "rgba(255,253,247,.94)", fg: "#33302a", line: "rgba(70,55,30,.45)" };
// a badge with a picture of the work, and a nose that shows which way a machine stands there
function placeBadge(kind, x, y, dx, dy, col, r) {
  const px = -dy, py = dx, nose = () => { cx.beginPath(); cx.moveTo(x + dx * r * 1.95, y + dy * r * 1.95); cx.lineTo(x + dx * r * .8 + px * r * .62, y + dy * r * .8 + py * r * .62); cx.lineTo(x + dx * r * .8 - px * r * .62, y + dy * r * .8 - py * r * .62); cx.closePath(); };
  cx.lineJoin = cx.lineCap = "round"; cx.strokeStyle = "rgba(255,252,243,.95)"; cx.lineWidth = 3; nose(); cx.stroke(); roundRect(x - r, y - r, 2 * r, 2 * r, 3.5); cx.stroke();
  cx.fillStyle = col; nose(); cx.fill(); roundRect(x - r, y - r, 2 * r, 2 * r, 3.5); cx.fill(); placeGlyph(kind, x, y, r);
}
function placeGlyph(kind, x, y, r) {
  cx.fillStyle = cx.strokeStyle = "#fff"; cx.lineWidth = Math.max(1.5, r * .22); cx.lineCap = cx.lineJoin = "round"; cx.beginPath();
  if (kind === "park") { cx.font = `800 ${Math.round(r * 1.5)}px system-ui`; cx.textAlign = "center"; cx.textBaseline = "middle"; cx.fillText("P", x, y + r * .08); }
  else if (kind === "load") {   // an arrow down into a truck
    cx.moveTo(x, y - r * .62); cx.lineTo(x, y - r * .1); cx.moveTo(x - r * .65, y + r * .2); cx.lineTo(x - r * .5, y + r * .58); cx.lineTo(x + r * .5, y + r * .58); cx.lineTo(x + r * .65, y + r * .2); cx.stroke();
    cx.beginPath(); cx.moveTo(x - r * .42, y - r * .16); cx.lineTo(x + r * .42, y - r * .16); cx.lineTo(x, y + r * .26); cx.fill();
  } else if (kind === "dump") { cx.moveTo(x - r * .72, y + r * .55); cx.lineTo(x, y - r * .5); cx.lineTo(x + r * .72, y + r * .55); cx.fill(); }   // a heap
  else { cx.moveTo(x - r * .6, y - r * .45); cx.lineTo(x - r * .5, y + r * .4); cx.lineTo(x + r * .65, y + r * .4); cx.lineTo(x + r * .2, y - r * .05); cx.closePath(); cx.fill(); }   // a bucket
}
// a small round mark that keeps its size: "!" for what needs the player, two bars for waiting
function mapMark(x, y, col, kind, r = 8) {
  cx.fillStyle = "#fff"; cx.beginPath(); cx.arc(x, y, r + 1.8, 0, 7); cx.fill(); cx.fillStyle = col; cx.beginPath(); cx.arc(x, y, r, 0, 7); cx.fill(); cx.fillStyle = "#fff";
  if (kind === "wait") { cx.fillRect(x - r * .42, y - r * .45, r * .3, r * .9); cx.fillRect(x + r * .12, y - r * .45, r * .3, r * .9); }
  else { cx.fillRect(x - r * .14, y - r * .58, r * .28, r * .72); cx.beginPath(); cx.arc(x, y + r * .46, r * .17, 0, 7); cx.fill(); }
}
// round whatever is selected: blue on white, so it shows on any ground
function selRing(x, y, r, thin) {
  cx.beginPath(); cx.arc(x, y, r, 0, 7); if (!thin) { cx.fillStyle = "rgba(47,111,179,.16)"; cx.fill(); }
  cx.strokeStyle = "rgba(255,255,255,.95)"; cx.lineWidth = thin ? 4 : 6.5; cx.stroke(); cx.strokeStyle = "#2f6fb3"; cx.lineWidth = thin ? 1.8 : 3.2; cx.stroke();
}
function drawPlaces() {
  for (const p of S.places) {
    const col = PLACE_COLOR[p.kind] || "#6b6f76", sel = ui.sel && ui.sel.type === "place" && ui.sel.id === p.id, hov = ui.hover && ui.hover.type === "place" && ui.hover.id === p.id;
    if (p.kind === "fill") { drawFill(p, sel, hov); continue; }
    const [sx, sy] = toS(p.x, p.z), [dx, dy] = dirS(p.h), far = view.s < PLACE_FAR; if (sx < -400 || sy < -400 || sx > W + 400 || sy > H + 400) continue;
    let box = [sx, sy, 10, 10];
    if (far) { if (sel) selRing(sx, sy, 19); placeBadge(p.kind, sx, sy, dx, dy, col, view.s < .6 ? 6.5 : 8); }
    else if (p.kind === "dig") {
      // the pile's face: a wedge pointing into the pile, the dig line behind it
      const r = Math.max(9, Math.min(34, 2.6 * view.s)), px = -dy, py = dx, an = Math.atan2(dy, dx);
      const line = () => { cx.beginPath(); cx.moveTo(sx, sy); cx.lineTo(sx - dx * 15 * view.s, sy - dy * 15 * view.s); cx.stroke(); };
      cx.lineCap = cx.lineJoin = "round"; cx.strokeStyle = "rgba(255,252,243,.6)"; cx.lineWidth = 4; line(); cx.setLineDash([3, 5]); cx.strokeStyle = col; cx.lineWidth = 2; line(); cx.setLineDash([]);
      // the pile, sketched
      const ring = (k) => { cx.beginPath(); cx.arc(sx + dx * (r * 1.6 + k * 4), sy + dy * (r * 1.6 + k * 4), r * (0.9 + k * .35), an - 0.9, an + 0.9); cx.stroke(); };
      for (let k = 1; k <= 3; k++) { cx.strokeStyle = "rgba(255,252,243,.6)"; cx.lineWidth = 3.4; ring(k); cx.strokeStyle = col; cx.lineWidth = 1.6; ring(k); }
      if (sel) selRing(sx, sy, r * 1.5 + 4);
      cx.beginPath(); cx.moveTo(sx + dx * r * 1.3, sy + dy * r * 1.3); cx.lineTo(sx + px * r - dx * r * .5, sy + py * r - dy * r * .5); cx.lineTo(sx - px * r - dx * r * .5, sy - py * r - dy * r * .5); cx.closePath(); cx.strokeStyle = "rgba(255,252,243,.95)"; cx.lineWidth = 3.5; cx.stroke(); cx.fillStyle = col; cx.fill();
      box = [sx, sy, r * 1.3, r * 1.3];
    } else if (p.kind === "park") {
      const r = Math.max(9, Math.min(40, 3 * view.s)); if (sel) selRing(sx, sy, r * 1.5 + 4); placeBadge("park", sx, sy, dx, dy, col, r); box = [sx, sy, r + 2, r + 2];
    } else {
      const L = 9 * view.s, w = Math.max(1.45 * view.s, 3), mx = sx - dx * L / 2, my = sy - dy * L / 2, bx = sx - dx * L, by = sy - dy * L; box = [mx, my, Math.abs(dx) * L / 2 + Math.abs(dy) * w + 4, Math.abs(dy) * L / 2 + Math.abs(dx) * w + 4];
      if (sel) selRing(mx, my, L / 2 + 10);
      if (p.kind === "dump") for (const [a, b, q] of [[2.2, 0, 1.5], [3.6, 1.3, 1], [3.4, -1.5, .9]]) { cx.fillStyle = col; cx.strokeStyle = "rgba(255,252,243,.8)"; cx.lineWidth = 1.5; cx.beginPath(); cx.arc(bx - (dx * a + dy * b) * view.s, by - (dy * a - dx * b) * view.s, Math.max(2.2, Math.min(12, q * view.s * .6)), 0, 7); cx.stroke(); cx.fill(); }   // the heap it tips behind it
      ghostTruck(p.x, p.z, p.h, col, true); arrow(sx, sy, dx, dy, 10, col, 2.5);
      if (view.s > 3) { const r = Math.min(12, 1.2 * view.s), gx = mx - dx * view.s, gy = my - dy * view.s; cx.fillStyle = col; cx.beginPath(); cx.arc(gx, gy, r * 1.15, 0, 7); cx.fill(); placeGlyph(p.kind, gx, gy, r * .85); }
    }
    const bad = p.ground && p.ground.level; if (bad) mapMark(sx + (far ? 9 : 12), sy - (far ? 9 : 12), bad > 1 ? "#c0392b" : "#c98a12", "bad", 6.5);   // the ground is bad there
    if (sel || hov) {   // the turn handle
      const L = handleLen(), [hx, hy] = [sx + dx * L, sy + dy * L], stem = () => { cx.beginPath(); cx.moveTo(sx, sy); cx.lineTo(hx, hy); cx.stroke(); };
      cx.strokeStyle = "rgba(255,255,255,.8)"; cx.lineWidth = 4; stem(); cx.strokeStyle = "#2f6fb3"; cx.lineWidth = 1.5; cx.setLineDash([3, 3]); stem(); cx.setLineDash([]);
      cx.lineWidth = 2; cx.fillStyle = "#fff"; cx.beginPath(); cx.arc(hx, hy, 6, 0, 7); cx.fill(); cx.stroke();
      if (!far) { cx.beginPath(); cx.arc(sx, sy, 5, 0, 7); cx.fillStyle = "#2f6fb3"; cx.fill(); }
    }
    if (ui.labels || sel || hov) mapLabels.push({ k: "p" + p.id, t: p.name + (p.kind === "dig" && p.grade != null ? ` · to ${p.grade} m` : "") + (p.kind === "dig" && (p.gradeGroup ?? -1) >= 0 ? ` · ${STICK_COLOURS[p.gradeGroup]} sticks` : p.kind === "dig" && p.onGrade ? " · on grade" : ""), s: p.name, brief: view.s < .9 && !sel && !hov, box, pr: sel ? 1 : hov ? 3 : 5, force: sel || hov, chip: sel ? SEL_CHIP : { bg: "rgba(255,253,247,.94)", fg: shade(col, -38), line: col } });
  }
}
// where a blocked truck got stuck (the board-wide "bad ground" circles were taken away, 18 Dec)
function drawBadSpots() {
  for (const m of S.machines) { const q = m.run && m.run.st === "blocked" && m.run.stuckAt; if (q) { const [sx, sy] = toS(q[0], q[1]); mapMark(sx, sy, "#c0392b", "bad", 9); } }
}
// a trip: a machine on its way to a point it was sent to (not a leg of a job)
const onTrip = (m) => !!(m && m.run && !m.run.job && m.run.st !== "idle" && m.run.st !== "parked" && (m.run.dest || m.run.path));
function wayLeft(m) { const p = m.run && m.run.path; return p && p.length > 1 ? runLen([[m.x, m.z], ...p.slice(1)]) : m.run && m.run.dest ? Math.hypot(m.run.dest.x - m.x, m.run.dest.z - m.z) : 0; }
function wayText(m) {
  const L = wayLeft(m), v = Math.max(Math.abs(m.v), (S.settings.maxSpeed || 20) / 3.6 * .65), t = L / v;
  return `${L < 1000 ? Math.round(L) + " m" : (L / 1000).toFixed(1) + " km"} to go · about ${t < 55 ? Math.max(5, Math.round(t / 5) * 5) + " s" : Math.round(t / 60) + " min"}`;
}
function flag(x, z, h, color, text, l) {   // l: more for its label
  const [sx, sy] = toS(x, z);
  if (h != null) { const [dx, dy] = dirS(h); arrow(sx, sy, dx, dy, 20, color, 2.5); }
  cx.lineCap = "round"; cx.strokeStyle = "rgba(255,255,255,.95)"; cx.lineWidth = 5; cx.beginPath(); cx.moveTo(sx, sy); cx.lineTo(sx, sy - 27); cx.stroke();
  cx.strokeStyle = "#26231d"; cx.lineWidth = 2.2; cx.beginPath(); cx.moveTo(sx, sy); cx.lineTo(sx, sy - 27); cx.stroke();
  cx.beginPath(); cx.moveTo(sx + 1, sy - 28); cx.lineTo(sx + 19, sy - 21.5); cx.lineTo(sx + 1, sy - 15); cx.closePath(); cx.lineJoin = "round"; cx.strokeStyle = "#fff"; cx.lineWidth = 3; cx.stroke(); cx.fillStyle = color; cx.fill();
  cx.fillStyle = "#fff"; cx.strokeStyle = "#26231d"; cx.lineWidth = 2; cx.beginPath(); cx.arc(sx, sy, 4, 0, 7); cx.fill(); cx.stroke();
  if (text) mapLabels.push({ t: text, x: sx, y: sy + 8, c: "#26231d", b: 1, pr: 2, ...l });
}
// the way each machine is going to drive: its colour on a dark edge, with arrowheads. Broken while it waits or is stuck.
function drawPaths() {
  const isSel = (m) => !!(ui.sel && ui.sel.type === "machine" && ui.sel.id === m.name), f = planFocus(), any = !!(f && f.run && f.run.path);
  for (const m of [...S.machines].sort((a, b) => (a === f) - (b === f) || isSel(a) - isSel(b))) {
    const trip = onTrip(m), sel = isSel(m) || m === f, col = hueOf(m), path = m.run && m.run.path;
    if (path && path.length > 1 && (layers.plans || sel || trip)) {
      const pose = drawnPose(m), pts = [[pose.x, pose.z], ...path.slice(1)], held = runColor(m) !== "#2e8b57", w = sel ? 4.6 : trip ? 3.6 : 3;
      c)FBPAGE",
    R"FBPAGE(x.globalAlpha = any && !sel ? .3 : 1; cx.lineCap = cx.lineJoin = "round"; pathLine(pts);
      cx.strokeStyle = sel ? "rgba(255,255,255,.95)" : "rgba(38,30,18,.72)"; cx.lineWidth = w + (sel ? 5 : 2.6); cx.stroke();
      if (sel) { cx.strokeStyle = "#26231d"; cx.lineWidth = w + 1.8; cx.stroke(); }
      if (held) { cx.setLineDash([7, 7]); cx.lineCap = "butt"; } cx.strokeStyle = col; cx.lineWidth = w; cx.stroke(); cx.setLineDash([]);
      pathArrows(pts, col, sel ? 8 : 6.5, sel ? 64 : 84);
      if (!trip) { const [a, b] = toS(...pts[pts.length - 1]); cx.fillStyle = "#fff"; cx.strokeStyle = "#26231d"; cx.lineWidth = 1.6; cx.beginPath(); cx.arc(a, b, sel ? 4.5 : 3.4, 0, 7); cx.fill(); cx.stroke(); }
      cx.globalAlpha = 1;
    }
    if (trip) { const e = path && path[path.length - 1], d = m.run.dest || { x: e[0], z: e[1] }; flag(d.x, d.z, d.h, col, sel || ui.labels ? `${nice(m.name)} goes ${d.name ? "to " + d.name : "here"}` : "", { s: nice(m.name), k: "f" + m.name, pr: sel ? 1 : 2, force: sel }); }
  }
}
// the machine whose plans stand out: the one pointed at, else the one selected
function planFocus() { const o = (ui.hover && ui.hover.type === "machine" && ui.hover) || (ui.sel && ui.sel.type === "machine" && ui.sel); const m = o && machine(o.id); return m && m.run ? m : null; }
// who waits for whom: a broken line from a machine that stands to what it stands for (another machine, or the point where it
// lets one by), in the waiting one's colour, with a small ring where it holds. Layer "Plans and who waits"
function drawLinks() {
  const f = planFocus(), dim = (a, b) => f && a !== f && b !== f;
  for (const m of S.machines) {
    if (!m.run || m.kind === "person") continue;
    const q = stateOf(m); if (!/^(held|queue|lane|yield)$/.test(q.code || "")) continue;
    const by = q.by && machine(q.by); if (!layers.plans && m !== f && by !== f) continue;
    const a = drawnPose(m), [ax, ay] = toS(a.x, a.z), col = hueOf(m), hold = m.run.holdAt, pts = [[ax, ay]];
    if (hold) pts.push(toS(hold[0], hold[1]));
    if (by) { const b = drawnPose(by); pts.push(toS(b.x, b.z)); }
    if (pts.length < 2) continue;
    cx.save(); cx.globalAlpha = dim(m, by) ? .25 : 1; cx.lineCap = "round"; cx.setLineDash([2, 6]);
    cx.beginPath(); pts.forEach(([x, y], i) => (i ? cx.lineTo(x, y) : cx.moveTo(x, y)));
    cx.strokeStyle = "rgba(255,255,255,.9)"; cx.lineWidth = 5; cx.stroke(); cx.strokeStyle = shade(col, -40); cx.lineWidth = 2.4; cx.stroke(); cx.setLineDash([]);
    const [ex, ey] = pts[pts.length - 1], [px, py] = pts[pts.length - 2], d = Math.hypot(ex - px, ey - py);
    if (d > 30) { const ux = (ex - px) / d, uy = (ey - py) / d, mx = px + ux * d * .55, my = py + uy * d * .55; cx.beginPath(); cx.moveTo(mx + ux * 6, my + uy * 6); cx.lineTo(mx - ux * 4 - uy * 5, my - uy * 4 + ux * 5); cx.lineTo(mx - ux * 4 + uy * 5, my - uy * 4 - ux * 5); cx.closePath(); cx.fillStyle = shade(col, -40); cx.fill(); }
    if (hold) { const [hx, hy] = toS(hold[0], hold[1]); cx.beginPath(); cx.arc(hx, hy, 6, 0, 7); cx.fillStyle = "#fff"; cx.fill(); cx.lineWidth = 2.5; cx.strokeStyle = col; cx.stroke(); cx.beginPath(); cx.moveTo(hx - 3, hy); cx.lineTo(hx + 3, hy); cx.strokeStyle = shade(col, -40); cx.lineWidth = 2; cx.stroke(); }
    cx.restore();
  }
}
// arrowheads along a way, counted from its end so they stand still on the ground while the machine drives on
function pathArrows(pts, col, r, every) {
  const q = pts.map((p) => toS(p[0], p[1])); let at = every * .6; cx.beginPath();
  for (let i = q.length - 1; i > 0; i--) {
    const a = q[i], b = q[i - 1], d = Math.hypot(a[0] - b[0], a[1] - b[1]); if (!d) continue;
    const dx = (a[0] - b[0]) / d, dy = (a[1] - b[1]) / d;
    for (; at < d; at += every) {
      const x = a[0] - dx * at, y = a[1] - dy * at; if (i === 1 && d - at < 14 || x < -10 || y < -10 || x > W + 10 || y > H + 10) continue;
      cx.moveTo(x + dx * r, y + dy * r); cx.lineTo(x - dx * r * .7 - dy * r * .85, y - dy * r * .7 + dx * r * .85); cx.lineTo(x - dx * r * .25, y - dy * r * .25); cx.lineTo(x - dx * r * .7 + dy * r * .85, y - dy * r * .7 - dx * r * .85); cx.closePath();
    }
    at -= d;
  }
  cx.lineJoin = "round"; cx.strokeStyle = "#26231d"; cx.lineWidth = 3; cx.stroke(); cx.fillStyle = shade(col, 70); cx.fill();
}
function runColor(m) {
  if (!m.run) return null;
  const st = m.run.st;
  if (st === "blocked") return "#c0392b";
  if (m.run.why && /waiting|giving way|you are driving|paused/.test(m.run.why) && !(Math.abs(m.v || 0) > 0.3 && !/you are driving/.test(m.run.why))) return "#c98a12";
  if (m.run.driving && st !== "idle") return "#2e8b57";
  return null;
}
const MACHINE_FAR = 2.4;   // below this many pixels a metre a machine is a symbol of a fixed size, above it the machine itself
// what is worth telling about a machine on the map: worked out once for each answer from the game
const tellOf = new WeakMap();
function mapTell(m) {
  let t = tellOf.get(m); if (t) return t;
  // the same account as the panel's (stateOf): its colour, the mark over it and its few words
  const q = m.kind === "person" ? {} : stateOf(m), { cls, need } = q, st = m.run && m.run.st !== "idle" ? m.run.st : "", COL = { go: "#2e8b57", wait: "#c98a12", bad: "#c0392b", you: "#2f6fb3" };
  const c = q.working ? COL[cls] || null : runColor(m);
  const mark = (need && need.bad) || (q.working && cls === "bad") ? "bad" : need ? "need" : q.working ? (cls === "wait" ? "wait" : "") : c === "#c98a12" ? "wait" : "";
  const stood = m.kind === "person" ? 0 : stoodFor(m, q), word = (S.seated === m.name ? "you drive it" : mark === "bad" && st !== "blocked" && !q.tag ? "can't go" : q.working && q.tag ? q.tag : mark ? "waiting" : st) + (stood >= 30 ? " " + fleetAgo(stood) : "");
  t = { c, mark, word, go: c === "#2e8b57", load: loadShown(m), known: m.h != null }; tellOf.set(m, t); return t;
}
// how full it is, 0 to 1: by weight if the game says it, else by what it is doing
function loadShown(m) {
  if (m.kind === "loader") return m.loaderRun && m.loaderRun.bucketKg > 200 ? 1 : 0;
  const j = jobOfTruck(m.name), r = m.run || {};
  if (m.kg != null) return m.kg < 300 ? 0 : Math.max(.35, Math.min(1, m.kg / ((j && j.truckKg) || Math.max(1, (j && j.buckets) || 2) * 5000)));
  return /^to dump|tipping|dumping/.test(r.st || "") ? 1 : r.st === "loading" && r.buckets ? Math.min(1, r.buckets / ((j && j.buckets) || 2)) : 0;
}
function drawMachines() {
  const is = (o, m) => !!(o && o.type === "machine" && o.id === m.name), list = [], s = view.s;
  for (const m of S.machines) {
    if (isSell(m) && layers.sell) continue;
    const sel = is(ui.sel, m), hov = is(ui.hover, m); if (!layers.machines && m.kind === "other" && !sel) continue;
    const pose = drawnPose(m), [sx, sy] = toS(pose.x, pose.z); if (sx < -450 || sy < -450 || sx > W + 450 || sy > H + 450) continue;
    const t = mapTell(m), pr = t.mark === "bad" || t.mark === "need" ? 0 : sel ? 1 : t.go || t.mark ? 3 : m.drivable || m.kind === "loader" ? 4 : 9;
    list.push({ m, pose, sx, sy, sel, hov, t, pr });
  }
  list.sort((a, b) => b.pr - a.pr);   // what matters most is drawn last, on top
  for (const o of list) {
    const { m, pose, sx, sy, sel, hov, t } = o, col = m.kind === "person" ? KIND_COLOR.person : hueOf(m);
    if (m.kind === "person") {
      if (sel || hov) selRing(sx, sy, 12, !sel);
      cx.fillStyle = "#fff"; cx.beginPath(); cx.arc(sx, sy, 6, 0, 7); cx.fill(); cx.fillStyle = col; cx.beginPath(); cx.arc(sx, sy, 4, 0, 7); cx.fill();
      machineBoxes.push([sx - 6, sy - 6, 12, 12]);
      if (sel || hov || ui.labels && s > 1.5) mapLabels.push({ k: "m" + m.name, t: nice(m.name), box: [sx, sy, 8, sel || hov ? 14 : 7], pr: sel ? 1 : 3, force: sel || hov, chip: sel ? SEL_CHIP : PLAIN_CHIP });
      continue;
    }
    const g = GEO[m.kind] || GEO.other, far = s < MACHINE_FAR || !t.known, f = dirS(pose.h || 0), r = dirS((pose.h || 0) - (pose.g || 0));
    // its middle, and half the room it takes on the screen
    let x, y, ex, ey, half, side, hx, hy, z;
    if (far) {
      z = t.known ? Math.max(.72, Math.min(1.1, .7 + s * .25)) : Math.max(.85, Math.min(1.5, .75 + s * .1)); half = (t.known ? 13 : 8.5) * z; side = (t.known ? 7 : 8.5) * z;
      x = sx - f[0] * (g.lf + g.lr) * s / 2; y = sy - f[1] * (g.lf + g.lr) * s / 2; if (!t.known) { x = sx; y = sy; }
      ex = Math.abs(f[0]) * half + Math.abs(f[1]) * side; ey = Math.abs(f[1]) * half + Math.abs(f[0]) * side; machineBoxes.push([x - ex, y - ey, 2 * ex, 2 * ey]);
    } else {
      const nose = (g.lf + g.nose) * s, tail = (g.lr + g.tail - (g.lr ? 1 : 0)) * s, w = g.w / 2 * s; hx = sx - f[0] * g.lf * s; hy = sy - f[1] * g.lf * s;
      const a = [hx + f[0] * nose, hy + f[1] * nose], b = [hx - r[0] * tail, hy - r[1] * tail]; x = (a[0] + b[0]) / 2; y = (a[1] + b[1]) / 2; half = Math.hypot(a[0] - b[0], a[1] - b[1]) / 2; side = w;
      ex = Math.abs(a[0] - b[0]) / 2 + Math.abs(f[1]) * w; ey = Math.abs(a[1] - b[1]) / 2 + Math.abs(f[0]) * w;
      for (const [px, py, u] of [[...a, .7], [(a[0] + hx) / 2, (a[1] + hy) / 2, 1], [hx, hy, 1], [(b[0] + hx) / 2, (b[1] + hy) / 2, 1], [...b, .7]]) machineBoxes.push([px - u * w, py - u * w, 2 * u * w, 2 * u * w]);
    }
    const urgent = t.mark === "bad" || t.mark === "need", R = Math.max(17, half + 6);
    if (urgent) { const c = t.mark === "bad" ? "192,57,43" : "201,138,18", p = .5 + .5 * Math.sin(performance.now() / 280); cx.beginPath(); cx.arc(x, y, R + 3 + 4 * p + (sel ? 4 : 0), 0, 7); cx.fillStyle = `rgba(${c},.14)`; cx.fill(); cx.strokeStyle = `rgba(${c},${(.9 - .45 * p).toFixed(2)})`; cx.lineWidth = 3.5; cx.stroke(); }
    if (sel || hov) selRing(x, y, R, !sel);
    if (far) machineFar(m, x, y, f, col, t, z); else machineNear(m, hx, hy, f, r, col, t, s, pose.bed || 0);
    // the mark stands beside the machine, on the side that is up
    const n = f[0] < 0 ? [f[1], -f[0]] : [-f[1], f[0]], q = n[1] > 0 ? -1 : 1, ux = q * n[0] * (side + 9), uy = q * n[1] * (side + 9);
    if (t.mark) { mapMark(x + ux, y + uy, t.mark === "bad" ? "#c0392b" : "#c98a12", t.mark, urgent ? 8 : 6.5); machineBoxes.push([x + ux - 8, y + uy - 8, 16, 16]); }
    if (m.rec) { cx.fillStyle = "#fff"; cx.beginPath(); cx.arc(x - ux, y - uy, 7, 0, 7); cx.fill(); cx.fillStyle = "#c0392b"; cx.beginPath(); cx.arc(x - ux, y - uy, 4 + Math.sin(performance.now() / 200) * 1.2, 0, 7); cx.fill(); }
    if (!ui.labels && !sel && !hov || o.pr === 9 && s < .9 && !sel && !hov) continue;   // plant the board cannot drive is not named on a map of the whole site
    const name = nice(m.name), big = sel || hov || urgent;
    const chip = t.mark === "bad" ? { bg: "#c0392b", fg: "#fff", line: "#fff" } : urgent ? { bg: "#ffdf8a", fg: "#4a3000", line: "#8a5a00" } : sel ? SEL_CHIP : { ...PLAIN_CHIP, line: col, bar: col, ...(t.c ? { dot: t.c } : {}) };
    mapLabels.push({ k: "m" + m.name, t: name + (t.word ? " · " + t.word : ""), s: name, brief: s < .9 && !big, box: far && big ? [x, y, R + 3, R + 3] : big ? [x, y, ex, R + 3] : [x, y, ex, ey], pr: hov && o.pr > 2 ? 2 : o.pr, force: big, chip });
  }
}
const INK = "#2a2318", DIRT = "#6d4526", CREAM = "rgba(255,252,243,.95)";
// a machine from far away: an arrow-shaped body in its colour, with what tells the kinds apart (a load, a bucket, a cab)
function machineFar(m, x, y, f, col, t, z) {
  cx.save(); cx.translate(x, y); cx.lineJoin = cx.lineCap = "round";
  const edge = (w) => { cx.strokeStyle = CREAM; cx.lineWidth = w + 2.6; cx.stroke(); cx.strokeStyle = INK; cx.lineWidth = w; cx.stroke(); cx.fillStyle = col; cx.fill(); };
  const body = (a, b, w, nose) => { cx.beginPath(); cx.moveTo(a, -w); cx.lineTo(b, -w); cx.lineTo(b + nose, 0); cx.lineTo(b, w); cx.lineTo(a, w); cx.closePath(); };
  const tool = (w, a, b, c, d) => { cx.beginPath(); cx.moveTo(a, b); cx.lineTo(c, d); cx.strokeStyle = CREAM; cx.lineWidth = w + 2.8; cx.stroke(); cx.strokeStyle = INK; cx.lineWidth = w; cx.stroke(); };
  if (!t.known) {   // the game does not say which way it points
    cx.beginPath(); cx.arc(0, 0, 7.5 * z, 0, 7); edge(1.8); cx.fillStyle = INK; cx.font = `800 ${Math.round(9.5 * z)}px system-ui`; cx.textAlign = "center"; cx.textBaseline = "middle"; cx.fillText(m.kind === "other" ? "•" : m.kind[0].toUpperCase(), 0, .5); cx.restore(); return;
  }
  cx.rotate(Math.atan2(f[1], f[0])); cx.scale(z, z);
  if (m.kind === "loader") {
    tool(5, 10, -6.5, 10, 6.5); if (t.load) { cx.strokeStyle = "#b5733f"; cx.lineWidth = 2.4; cx.stroke(); }
    body(-12, 2, 5.5, 5); edge(2); cx.fillStyle = INK; cx.fillRect(-6, -3, 4.5, 6);
  } else if (m.kind === "hauler" || m.kind === "truck") {
    body(-13, 5, 5.8, 8); edge(2); cx.fillStyle = INK; cx.fillRect(3, -5, 1.8, 10);
    if (m.kind === "hauler") { cx.fillStyle = t.load ? DIRT : "rgba(255,255,255,.65)"; cx.fillRect(-11, -3.6, m.bed > 2 ? 6 : 12.5, 7.2); }
  } else if (m.kind === "dozer") { tool(4, 9, -8, 9, 8); body(-9, 4, 6.5, 2); edge(2); }
  else if (m.kind === "excavator") { body(-9, 3, 6.5, 2); edge(2); tool(3.4, -2, 0, 13, 0); }
  else { body(-7, 5, 5, 3); edge(1.8); }
  cx.restore();
}
// a machine near by, in metres: (hx, hy) is its hinge on the screen (a stiff one has its turning point there), f and r where its front and rear half point
function machineNear(m, hx, hy, f, r, col, t, s, bed) {
  const dark = shade(col, -34), light = shade(col, 34), glass = "#33454d", g = GEO[m.kind] || GEO.other, lw = Math.max(1, Math.min(2.2, s * .12)) / s, fine = s > 5;
  const at = (d, fn) => { cx.save(); cx.translate(hx, hy); cx.rotate(Math.atan2(d[1], d[0])); cx.scale(s, s); cx.lineJoin = cx.lineCap = "round"; fn(); cx.restore(); };
  const poly = (pts, fill, line) => { cx.beginPath(); pts.forEach((p, i) => (i ? cx.lineTo(p[0], p[1]) : cx.moveTo(p[0], p[1]))); cx.closePath(); cx.fillStyle = fill; cx.fill(); if (line) { cx.strokeStyle = INK; cx.lineWidth = lw; cx.stroke(); } };
  const box = (a, b, w, q, fill, line, y = 0) => { roundRect(a, y - w / 2, b - a, w, Math.min(q, (b - a) / 2)); cx.fillStyle = fill; cx.fill(); if (line) { cx.strokeStyle = INK; cx.lineWidth = lw; cx.stroke(); } };
  const ribs = (list, w, across) => { if (!fine) return; cx.strokeStyle = "rgba(0,0,0,.24)"; cx.lineWidth = .1; cx.beginPath(); for (const v of list) { if (across) { cx.moveTo(v, -w); cx.lineTo(v, w); } else { cx.moveTo(w[0], v); cx.lineTo(w[1], v); } } cx.stroke(); };
  const wheels = (w, l, ...xs) => { for (const x of xs) for (const y of [-w / 2, w / 2]) box(x - l / 2, x + l / 2, .68, .2, "#26231d", 0, y); };
  const heap = (a, b, w) => {   // ore or dirt, lumpy
    const pts = [], mx = (a + b) / 2, rx = (b - a) / 2; for (let i = 0; i < 14; i++) { const an = i / 14 * 6.2832, q = 1 - .07 * ((i * 7) % 3), c = Math.cos(an), e = Math.sin(an); pts.push([mx + rx * q * Math.pow(Math.abs(c), .6) * Math.sign(c), w / 2 * q * Math.pow(Math.abs(e), .6) * Math.sign(e)]); }
    poly(pts, DIRT, true); cx.fillStyle = "#97663c"; for (const [u, v, q] of [[-.45, -.4, .11], [.1, .4, .14], [.5, -.35, .09], [-.15, -.1, .08]]) { cx.beginPat)FBPAGE",
    R"FBPAGE(h(); cx.arc(mx + u * rx, v * w / 2, q * w, 0, 7); cx.fill(); }
  };
  const hinged = g.lr > 0, tail = hinged ? -(g.lr + g.tail - 1) : -g.tail, nose = g.lf + g.nose, parts = hinged ? [[r, tail, .4], [f, .2, nose]] : [[f, tail, nose]];
  // its shadow, and a light edge that lifts it off the ground
  cx.save(); cx.translate(.4 * s, .5 * s); for (const [d, a, b] of parts) at(d, () => box(a, b, g.w, .5, "rgba(20,15,5,.3)")); cx.restore();
  for (const [d, a, b, w] of m.kind === "loader" ? [[r, tail, 0, 1.9], [f, nose - 1.3, nose, 3]] : parts) at(d, () => { roundRect(a, -(w || g.w) / 2, b - a, w || g.w, .5); cx.strokeStyle = "rgba(255,252,243,.85)"; cx.lineWidth = 4 / s; cx.stroke(); });
  if (m.kind === "hauler") {
    const tip = Math.min(80, Math.max(0, bed)), up = tip > 2, b0 = -6.6, b1 = b0 + 6.9 * Math.max(.3, Math.cos(tip * DEG));   // the body hinges at its tail: tipped, it looks shorter from above and bares the frame
    at(r, () => {
      wheels(2.7, 1.7, -2.1, -4.2); box(-5.6, .7, 1.1, .2, "#57524a", true); ribs([-.2, -1.1, -2, -2.9], .5, true);
      if (up) { if (t.load) heap(b0 - 2.6, b0 + .9, 2.8); box(b0 + .4, b1 + .9 * Math.sin(tip * DEG), 2.9, .3, "rgba(20,15,5,.3)"); }
      poly([[b0, -1.1], [b0 + 1.1, -1.45], [b1, -1.45], [b1, 1.45], [b0 + 1.1, 1.45], [b0, 1.1]], up ? light : col, true);
      poly([[b0 + .1, -.8], [b0 + 1.2, -1.12], [b1 - .35, -1.12], [b1 - .35, 1.12], [b0 + 1.2, 1.12], [b0 + .1, .8]], up ? col : dark);
      if (t.load && tip < 45) { const l = (b1 - b0 - 1.2) * (.6 + .4 * t.load), c = (b0 + b1 + .4) / 2; heap(c - l / 2, c + l / 2, 1.5 + .75 * t.load); }
      else ribs([1.4, 2.5, 3.6, 4.7, 5.8].map((v) => b0 + v).filter((v) => v < b1 - .5), 1.05, true);
    });
    at(f, () => {
      wheels(2.75, 1.7, 1.9); box(.6, nose, 2.5, .55, col, true); box(.85, 1.8, 2, .25, dark); poly([[1.7, -1.05], [2.25, -.88], [2.25, .88], [1.7, 1.05]], glass);
      ribs([-.35, 0, .35], [2.55, nose - .3]); if (fine) { cx.fillStyle = "#fff3c4"; for (const y of [-.9, .9]) { cx.beginPath(); cx.arc(nose - .2, y, .17, 0, 7); cx.fill(); } }
    });
  } else if (m.kind === "loader") {   // engine behind, cab at the hinge, two arms and the bucket in front
    at(r, () => { wheels(2.4, 1.75, -1.76); box(tail, -.1, 1.9, .4, col, true); ribs([-3.3, -2.95, -2.6], .65, true); });
    at(f, () => {
      wheels(2.4, 1.75, 1.76); box(.1, 2.7, 1.3, .25, dark, true); for (const y of [-.5, .5]) box(.9, nose - .9, .36, .1, col, true, y);
      poly([[nose - 1.35, -1.2], [nose - 1, -1.5], [nose, -1.5], [nose, 1.5], [nose - 1, 1.5], [nose - 1.35, 1.2]], "#4b4740", true);
      if (t.load) heap(nose - 1.2, nose - .05, 2.7); else box(nose - .9, nose - .15, 2.6, .1, "#7a7366"); ribs([-1.35, -.9, -.45, 0, .45, .9, 1.35], [nose, nose + .2]);
    });
    at(r, () => { box(-1.35, .35, 1.6, .25, glass, true); box(-1.1, .05, 1.2, .2, light); });
  } else at(f, () => {
    if (m.kind === "truck") {
      wheels(2.35, 1.1, g.lf, .2, -1.2); box(tail + .2, nose - .3, 1.1, .2, "#57524a", true); box(tail, nose - 2.6, g.w, .2, dark, true); box(tail + .25, nose - 2.85, g.w - .5, .15, col);
      ribs([1.2, 2.4, 3.6, 4.8].map((v) => tail + v), g.w / 2 - .25, true); box(nose - 2.35, nose, g.w * .96, .45, col, true); box(nose - .95, nose - .45, 1.9, .1, glass);
    } else if (m.kind === "dozer" || m.kind === "excavator") {
      for (const y of [-1, 1]) box(tail + .4, nose - .9, .8, .3, "#3a352c", true, y * (g.w / 2 - .4));
      box(tail + .7, nose - 1.2, g.w - 1.5, .35, col, true);
      if (m.kind === "dozer") { box(nose - .7, nose - .1, g.w + .3, .15, "#4b4740", true); box(-1.4, .5, 1.5, .25, glass); }
      else { box(.4, nose + 1.6, .5, .15, dark, true); box(nose + 1.2, nose + 2.1, 1.1, .2, "#4b4740", true); box(-.3, 1.1, .8, .2, glass, false, -.6); }
    } else { box(tail, nose, g.w, .4, col, true); box(tail + .5, nose - .5, g.w - 1, .25, light); }
  });
}
function shade(hex, amt) {
  const n = parseInt(hex.slice(1), 16), r = Math.max(0, Math.min(255, (n >> 16) + amt)), g = Math.max(0, Math.min(255, ((n >> 8) & 255) + amt)), b = Math.max(0, Math.min(255, (n & 255) + amt));
  return "#" + ((r << 16) | (g << 8) | b).toString(16).padStart(6, "0");
}
// how the ground is under the thing being placed, from the heights on the page. The limits are the ones the mod's own check
// uses (leans sideways: poor, bad; slopes along: poor, bad), so what is said here is what the place will say once it stands
const STAND3 = { load: [.10, .155, .15, .18], dump: [.07, .14, .12, .24], dig: [.10, .20, .15, .30], park: [.10, .20, .15, .30] };
function heightAt(x, z) {
  const u = (x - ground.x0) / ground.step, v = (z - ground.z0) / ground.step, i = Math.floor(u), j = Math.floor(v); if (!ground.ok || i < 0 || j < 0 || i + 1 >= ground.w || j + 1 >= ground.h) return null;
  const k = j * ground.w + i, a = u - i, b = v - j, H = ground.H; return (H[k] * (1 - a) + H[k + 1] * a) * (1 - b) + (H[k + ground.w] * (1 - a) + H[k + ground.w + 1] * a) * b;
}
const waterAt = (x, z) => { const i = groundIdx(x, z); return i < 0 ? 0 : ground.D[i] * .05; };
function standLook(kind, x, z, h) {   // {level 0 good, 1 poor, 2 bad, notes, slope} or null when the ground is not known
  if (!ground.ok) return null;
  const s0 = kind === "dig" ? -14 : -9, s1 = kind === "dig" ? -3 : 1, hw = kind === "dig" ? 3 : 2, fx = Math.sin(h * DEG), fz = Math.cos(h * DEG), mid = (s0 + s1) / 2, o = { level: 0, notes: [], slope: 0 };
  const note = (l, t) => { o.level = Math.max(o.level, l); o.notes.push(t); };
  let a = 0, aa = 0, c = 0, cc = 0, wet = 0;
  for (let s = s0; s <= s1; s++) for (let w = -hw; w <= hw; w++) {
    const px = x + fx * s + fz * w, pz = z + fz * s - fx * w, y = heightAt(px, pz); if (y == null) { note(2, "at the edge of the site"); return o; }
    a += (s - mid) * y; aa += (s - mid) ** 2; c += w * y; cc += w * w; wet = Math.max(wet, waterAt(px, pz));
  }
  const along = Math.abs(a / aa), cross = Math.abs(c / cc), [c1, c2, a1, a2] = STAND3[kind], pc = (v) => Math.round(v * 100) + "%"; o.slope = Math.hypot(along, cross);
  if (kind === "load" && (cross > c2 || along > a2)) note(2, `slopes ${pc(Math.max(cross, along))}: Steady Loader only fills a truck that stands about level`);
  else {
    if (cross > c1) note(cross > c2 ? 2 : 1, `leans ${pc(cross)} sideways${kind === "dump" && cross > c2 ? ": a truck can go over with its body up" : ""}`);
    if (along > a1) note(along > a2 ? 2 : 1, `on a ${pc(along)} slope`);
  }
  if (wet > .1) note(wet > .5 ? 2 : 1, `stands in ${wet.toFixed(1)} m of water`);
  let tree = 9; const T = ground.trees;
  if (T) for (let i = 0; i < T.length; i += 2) { const ex = T[i] - x, ez = T[i + 1] - z; if (Math.abs(ex) > 20 || Math.abs(ez) > 20) continue; const s = ex * fx + ez * fz, w = ex * fz - ez * fx; tree = Math.min(tree, Math.hypot(Math.max(s0 - s, 0, s - s1), Math.max(0, Math.abs(w) - hw))); }
  if (tree < 1.6) note(2, "a tree is in the way"); else if (tree < 2.6) note(1, `a tree stands ${tree.toFixed(1)} m away`);
  return o;
}
// one straight stretch of a road being drawn: its steepest climb, and the parts nothing can drive (the mod's limits for a road)
const stretchMemo = new Map();
function stretchLook(a, b) {
  const key = [a[0], a[1], b[0], b[1], ground.ver, ground.treeVer].join(); let o = stretchMemo.get(key); if (o) return o;
  const L = Math.hypot(b[0] - a[0], b[1] - a[1]) || .01, dx = (b[0] - a[0]) / L, dz = (b[1] - a[1]) / L, near = []; o = { steep: 0, bad: [], why: new Set() };
  if (ground.ok) {
    const T = ground.trees; if (T) for (let i = 0; i < T.length; i += 2) { const s = (T[i] - a[0]) * dx + (T[i + 1] - a[1]) * dz, w = (T[i] - a[0]) * dz - (T[i + 1] - a[1]) * dx; if (s > -2 && s < L + 2 && Math.abs(w) < 1.9) near.push(s); }
    const n = Math.min(400, Math.max(1, Math.round(L / 2)));
    for (let i = 0; i <= n; i++) {
      const s = L * i / n, x = a[0] + dx * s, z = a[1] + dz * s, p = heightAt(x - dx * 2, z - dz * 2), q = heightAt(x + dx * 2, z + dz * 2), up = p == null || q == null ? 0 : Math.abs(q - p) / 4;
      const why = up > .55 ? "too steep" : waterAt(x, z) > .7 ? "deep water" : near.some((t) => Math.abs(t - s) < 1.9) ? "trees in the way" : "";
      o.steep = Math.max(o.steep, up); if (!why) continue;
      o.why.add(why); const s2 = Math.min(L, s + L / n), e = o.bad[o.bad.length - 1]; if (e && s <= e[1] + .01) e[1] = s2; else o.bad.push([s, s2]);
    }
  }
  if (stretchMemo.size > 300) stretchMemo.clear(); stretchMemo.set(key, o); return o;
}
const FACES3 = ["south", "southeast", "east", "northeast", "north", "northwest", "west", "southwest"];
const facing = (h) => FACES3[((Math.round(h / 45) % 8) + 8) % 8];
const KIND3 = { dig: "Dig place", load: "Load spot", dump: "Dump spot", park: "Park place", fill: "Fill site" };
const lookLine = (o) => (!o ? "" : o.level ? o.notes.map((n) => `<span class="pil ${o.level > 1 ? "bad" : "wait"}">${esc(n)}</span>`).join("") : `<span class="pil go">good ground · slope ${Math.round(o.slope * 100)}%</span>`);
// the little card beside the pointer while something is being placed or drawn ("" puts it away)
function draftTip(html, left) {   // left: on the left of the pointer, clear of the truck
  let d = $("draftTip"); if (!d) { if (!html) return; d = document.createElement("div"); d.id = "draftTip"; $("mapwrap").appendChild(d); }
  if (d.last !== html) { d.last = html; d.innerHTML = html; d.style.display = html ? "block" : "none"; d.w = d.offsetWidth; d.h = d.offsetHeight; }
  if (html) $("tip").style.display = "none";
  if (html) d.style.transform = `translate(${Math.round(Math.max(4, left && mouse.x - 24 - d.w > 4 || mouse.x + 20 + d.w > W ? mouse.x - 24 - d.w : mouse.x + 20))}px, ${Math.round(Math.max(4, Math.min(mouse.y + 18, H - d.h - 6)))}px)`;
}
// the truck or loader that will stand there, true to size (never too small to read), which way it comes in, and the load behind a dump spot
function placeDraft(kind, x, z, h, held, look) {
  const col = PLACE_COLOR[kind], rim = look && look.level > 1 ? "#c0392b" : look && look.level ? "#b87908" : col, [sx, sy] = toS(x, z), [dx, dy] = dirS(h), s = Math.max(view.s, 2.2);
  cx.save(); cx.globalAlpha = held ? 1 : .8; cx.lineCap = cx.lineJoin = "round"; cx.translate(sx, sy); cx.rotate(Math.atan2(dy, dx));   // from here on +x is ahead
  const box = (a, b, w, fill) => { roundRect(a * s, -w / 2 * s, (b - a) * s, w * s, Math.min(4, s)); cx.fillStyle = fill; cx.fill(); };
  if (kind === "dig") {
    cx.strokeStyle = "#fff"; for (const [c, lw] of [["#fff", 4.5], [col, 2.2]]) { cx.strokeStyle = c; cx.lineWidth = lw; for (let k = 1; k <= 3; k++) { cx.beginPath(); cx.arc(0, 0, (1.4 + k * 1.5) * s + 3, -.75, .75); cx.stroke(); } }   // the pile
    box(-10, -1.2, 2.6, KIND_COLOR.loader); box(-1.4, 0, 3.1, "#3c372d"); roundRect(-10 * s, -1.55 * s, 10 * s, 3.1 * s, 4);
  } else {
    for (let k = 0; k < 3; k++) { const q = -(11 + (kind === "dump" ? 5 : 1) + k * 3.4) * s, r = 1.5 * s; cx.beginPath(); cx.moveTo(q - r, -r); cx.lineTo(q, 0); cx.lineTo(q - r, r); cx.strokeStyle = "#fff"; cx.lineWidth = 5; cx.stroke(); cx.strokeStyle = col; cx.lineWidth = 2.4; cx.stroke(); }   // the way in
    if (kind === "dump") { cx.fillStyle = "#8a5a2b"; cx.strokeStyle = "#fff"; cx.lineWidth = 1.5; for (const [a, b, r] of [[-12, 1, 1.2], [-12.2, -1, 1.2], [-11, 0, 1.5]]) { cx.beginPath(); cx.arc(a * s, b * s, r * s, 0, 7); cx.stroke(); cx.fill(); } }
    box(-9, 1.5, 2.9, "rgba(255,255,255,.82)"); box(-9, -1.9, 2.9, col + "66"); box(-1.6, 1.5, 2.5, col); roundRect(-9 * s, -1.45 * s, 10.5 * s, 2.9 * s, 4);
  }
  cx.strokeStyle = "#fff"; cx.lineWidth = 5; cx.stroke(); cx.strokeStyle = rim; cx.lineWidth = 2.4; cx.stroke();
  const f = (kind === "dig" ? 6.5 : 1.5) * s + 5; cx.restore(); cx.save(); cx.lineCap = "round";
  arrow(sx + dx * f, sy + dy * f, dx, dy, held ? 26 : 14, "#fff", 7); arrow(sx + dx * f, sy + dy * f, dx, dy, held ? 26 : 14, rim, 3.2); cx.restore();
}
// what is being drawn right now: a place being dragged out, a road being laid
let hintStep = "";
function drawDraft() {
  let tip = "", left = false; const step = ui.tool + (drag && drag.kind === "new" ? (drag.turned ? 2 : 1) : 0); if (step !== hintStep) { hintStep = step; if (STEPS3[ui.tool]) setHint(); }
  if (drag && drag.kind === "new" && ui.tool === "send") {
    const [x, z] = drag.w0, h = drag.h;
    if (ui.tool === "send") { const m = machine(ui.sendWho), c = KIND_COLOR[m ? m.kind : "other"]; if (drag.turned) ghostTruck(x, z, h, c, true); flag(x, z, drag.turned ? h : null, c, m ? nice(m.name) : ""); }
  }
  if (ui.tool === "send" && !drag && mouse.w && mouse.over) { const m = machine(ui.sendWho); if (m) { const [a, b] = toS(m.x, m.z), [c, d] = toS(...mouse.w); cx.setLineDash([3, 6]); cx.strokeStyle = "rgba(38,35,29,.55)"; cx.lineWidth = 1.6; cx.beginPath(); cx.moveTo(a, b); cx.lineTo(c, d); cx.stroke(); cx.setLineDash([]); flag(mouse.w[0], mouse.w[1], null, KIND_COLOR[m.kind], ""); } }
  const laying = STEPS3[ui.tool] && (drag ? drag.kind === "new" : mouse.w && mouse.over) && (ui.tool !== "dig" || ui.digLoader);
  if (laying) {
    const [x, z] = drag ? drag.w0 : mouse.w, h = drag ? drag.h : defaultHeading(mouse.w), look = standLook(ui.tool, x, z, h); let extra = "";
    if (ui.tool === "dig") {
      const j = jobOfLoader(ui.digLoader), was = j && placeById(j.dig);
      if (was) { cx.setLineDash([4, 6]); cx.strokeStyle = PLACE_COLOR.dig; cx.lineWidth = 2; pathLine([[was.x, was.z], [x, z]]); cx.stroke(); cx.setLineDash([]); extra = `<br>moves ${esc(was.name)} here`; }
      if (!(j && placeById(j.load))) { const lx = x - Math.sin(h * DEG) * 17 + Math.cos(h * DEG) * 4.8, lz = z - Math.cos(h * DEG) * 17 - Math.sin(h * DEG) * 4.8, [a, b] = toS(lx, lz); ghostTruck(lx, lz, h + 90, PLACE_COLOR.load, true); mapLabels.push({ t: "load spot beside it", x: a, y: b + 10, c: "#1f5a99", b: 1, pr: 0 }); }
    }
    placeDraft(ui.tool, x, z, h, !!drag, look); left = dirS(h)[0] < -.1;
    tip = `<b>${KIND3[ui.tool]}</b> facing ${facing(h)}${extra}${look ? (look.level ? "" : "<br>") + lookLine(look) : ""}`;
  }
  const on = !drag && ui.tool === "select" && ui.sel && ui.sel.type === "place" && placeById(ui.sel.id), bet = on && on.ground && on.ground.level && on.ground.better;
  if (bet) { const [a, b, dx, dy] = ghostTruck(bet.x, bet.z, bet.h, "#2e8b57", true); arrow(a, b, dx, dy, 16, "#2e8b57", 2.5); mapLabels.push({ t: "better here", x: a - dx * 11 * view.s, y: b - dy * 11 * view.s - 6, c: "#1d6b40", b: 1, pr: 0 }); }
  if (drag && drag.moved && (drag.kind === "move" || drag.kind === "turn")) { const p = placeById(drag.id), look = p && standLook(p.kind, p.x, p.z, p.h); if (p) tip = `<b>${esc(p.name)}</b> facing ${facing(p.h)}${look && !look.level ? "<br>" : ""}${lookLine(look)}`; }
  if (ui.tool === "road" && ui.roadPts.length) {
    const pts = [...ui.roadPts]; if (mouse.w && mouse.over) pts.push(snapPoint(mouse.w));
    if (pts.length > 1) { cx.lineCap = cx.lineJoin = "round"; smoothLine(pts); cx.strokeStyle = ")FBPAGE",
    R"FBPAGE(rgba(47,111,179,.9)"; cx.lineWidth = roadW(ui) + 4; cx.stroke(); cx.strokeStyle = "rgba(246,210,122,.95)"; cx.lineWidth = roadW(ui); cx.stroke(); if (!ui.oneLane) { cx.setLineDash([7, 7]); cx.lineCap = "butt"; cx.strokeStyle = "rgba(74,44,16,.6)"; cx.lineWidth = 1.2; cx.stroke(); cx.setLineDash([]); } }
    cx.lineCap = "butt"; cx.strokeStyle = "rgba(192,57,43,.85)"; cx.lineWidth = Math.max(3, roadW(ui) * .55);
    for (let i = 0; i + 1 < pts.length; i++) { const a = pts[i], b = pts[i + 1], L = Math.hypot(b[0] - a[0], b[1] - a[1]) || 1, at = (s) => [a[0] + (b[0] - a[0]) * s / L, a[1] + (b[1] - a[1]) * s / L]; for (const [s, e] of stretchLook(a, b).bad) { pathLine([at(s), at(e)]); cx.stroke(); } }
    ui.roadPts.forEach(([x, z], i) => { const [a, b] = toS(x, z), last = i === ui.roadPts.length - 1; cx.fillStyle = last ? "#2f6fb3" : "#fff"; cx.strokeStyle = last ? "#fff" : "#2f6fb3"; cx.lineWidth = 2; cx.beginPath(); cx.arc(a, b, last ? 6 : 4.5, 0, 7); cx.fill(); cx.stroke(); });
  }
  if (ui.split != null && mouse.w && mouse.over) {   // splitting: the break, where the click would put it
    const r = roadById(ui.split), n = r && roadNear(r, mouse.w), L = r ? runLen(r.pts) : 0;
    if (n && n.d <= Math.max(6, 16 / view.s)) {
      const ok = n.at >= SPLIT_END_M && L - n.at >= SPLIT_END_M, [sx, sy] = toS(...n.p), [ax, ay] = toS(...r.pts[n.i]), [bx, by] = toS(...r.pts[n.i + 1]), l = Math.hypot(bx - ax, by - ay) || 1, nx = -(by - ay) / l, ny = (bx - ax) / l, h = roadW(r) / 2 + 9;
      cx.lineCap = "round"; cx.beginPath(); cx.moveTo(sx - nx * h, sy - ny * h); cx.lineTo(sx + nx * h, sy + ny * h); cx.strokeStyle = "#fff"; cx.lineWidth = 7; cx.stroke(); cx.strokeStyle = ok ? "#2f6fb3" : "#b3402f"; cx.lineWidth = 3; cx.stroke();
      tip = ok ? `<b>Split here</b> ${Math.round(n.at)} m · ${Math.round(L - n.at)} m` : "Too near the end to split";
    }
  }
  const pull = drag && drag.kind === "roadpt" ? drag.id : null;
  if ((ui.tool === "road" || pull != null) && mouse.w && mouse.over) {
    const sp = snapPoint(mouse.w, pull), all = runLen(ui.roadPts), n = ui.roadPts.length; if (sp.snapped) { const [a, b] = toS(...sp); cx.strokeStyle = "#fff"; cx.lineWidth = 5; cx.beginPath(); cx.arc(a, b, 10, 0, 7); cx.stroke(); cx.strokeStyle = "#2f6fb3"; cx.lineWidth = 2.5; cx.stroke(); }
    const joins = sp.road ? `<span class="pil go">${pull == null && !n ? "starts on" : "joins"} ${esc(sp.road)}</span>` : "";
    if (pull != null) { const r = roadById(pull); if (r && drag.moved) tip = `<b>${esc(r.label)}</b> ${Math.round(runLen(r.pts))} m${joins}`; }
    else if (!n) { const wet = waterAt(...mouse.w); tip = joins || (wet > .1 ? `<span class="pil ${wet > .7 ? "bad" : "wait"}">${wet.toFixed(1)} m of water here</span>` : ""); }
    else {
      const a = ui.roadPts[n - 1], L = Math.hypot(sp[0] - a[0], sp[1] - a[1]);
      if (L < nearLast()) tip = `<b>${Math.round(all)} m</b> so far${n > 1 ? "<br>click here again to finish" : ""}`;
      else {
        const k = stretchLook(a, sp), pc = Math.round(k.steep * 100);
        tip = `<b>${Math.round(all + L)} m</b>${n > 1 ? ` · this stretch ${Math.round(L)} m` : ""}${k.bad.length ? `<span class="pil bad">nothing can drive the red part: ${[...k.why].join(", ")}</span>` : ground.ok ? `<span class="pil ${k.steep > .18 ? "wait" : "go"}">${k.steep > .18 ? "steep: " : "slope "}${pc}% at most</span>` : ""}${joins}`;
      }
    }
  }
  if (ui.tool === "fill") tip = fillDraft() || tip;
  if (ui.tool === "keepout") tip = koDraft() || tip;
  draftTip(tip, left);
}
let lastScaleS = -1;
function updateScale() {
  if (view.s === lastScaleS) return;
  lastScaleS = view.s;
  const target = 110 / view.s, steps = [1, 2, 5, 10, 20, 25, 50, 100, 200, 250, 500, 1000, 2000];
  const m = steps.reduce((a, b) => (Math.abs(b - target) < Math.abs(a - target) ? b : a));
  const el = $("scale"); const txt = `${m} m`;
  if (el.dataset.m !== txt) { el.dataset.m = txt; el.innerHTML = `<span style="display:inline-block;width:${Math.round(m * view.s)}px;border-bottom:2px solid #5d564a;border-left:2px solid #5d564a;border-right:2px solid #5d564a;height:6px;margin-right:6px"></span>${txt}`; }
  else el.firstChild.style.width = Math.round(m * view.s) + "px";
}
markDirty();

// ======================================================================================================== hit testing
// a road point near a road sits on it: on one of its points, or anywhere along it (out.on: the stretch it lands on)
function snapPoint(w, not) {
  let best = null, bd = 10 / view.s + 1.5, on = null, road = null;
  const roads = allRoads().filter((r) => r.id !== not);
  const pt = (q, r) => { const d = Math.hypot(q[0] - w[0], q[1] - w[1]); if (d < bd) { bd = d; best = q; road = r; } };
  for (const r of roads) r.pts.forEach((q) => pt(q, r));
  if (not == null) ui.roadPts.slice(0, -1).forEach((q) => pt(q, null));
  if (!best) for (const r of roads) for (let i = 0; i + 1 < r.pts.length; i++) {
    const a = r.pts[i], b = r.pts[i + 1], dx = b[0] - a[0], dz = b[1] - a[1], l2 = dx * dx + dz * dz || 1, t = Math.max(0, Math.min(1, ((w[0] - a[0]) * dx + (w[1] - a[1]) * dz) / l2));
    const q = [a[0] + dx * t, a[1] + dz * t], d = Math.hypot(q[0] - w[0], q[1] - w[1]); if (d < bd) { bd = d; best = q; on = { id: r.id, i }; road = r; }
  }
  const out = best ? [best[0], best[1]] : [w[0], w[1]]; out.snapped = !!best; out.on = on; out.road = road && road.label; return out;
}
// a drawn road that another one meets part-way along gets a point there, so the two share it
async function joinAt(p) {
  if (!p.on || p.on.id < 0) return;
  const r = S.roads.find((x) => x.id === p.on.id); if (!r || r.pts.some((q) => Math.hypot(q[0] - p[0], q[1] - p[1]) < 1)) return;
  let at = 0, bd = Infinity;
  for (let i = 0; i + 1 < r.pts.length; i++) { const a = r.pts[i], b = r.pts[i + 1], d = Math.hypot(a[0] - p[0], a[1] - p[1]) + Math.hypot(b[0] - p[0], b[1] - p[1]) - Math.hypot(a[0] - b[0], a[1] - b[1]); if (d < bd) { bd = d; at = i; } }
  r.pts.splice(at + 1, 0, [p[0], p[1]]); await api("road.set", { id: r.id, pts: r.pts.map((q) => [q[0], q[1]]) });
}
function segDistPx(px, py, a, b) {
  const [ax, ay] = toS(...a), [bx, by] = toS(...b), dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
  const t = l2 ? Math.max(0, Math.min(1, ((px - ax) * dx + (py - ay) * dy) / l2)) : 0;
  return Math.hypot(px - ax - dx * t, py - ay - dy * t);
}
function hitTest(px, py) { return withHidden(() => hitTestAll(px, py)); }
function hitTestAll(px, py) {
  // place handles first (the selected or hovered place), then machines, places, road points, roads
  for (const p of S.places) {
    if (!((ui.sel && ui.sel.type === "place" && ui.sel.id === p.id) || (ui.hover && ui.hover.type === "place" && ui.hover.id === p.id))) continue;
    const [sx, sy] = toS(p.x, p.z), [dx, dy] = dirS(p.h), L = handleLen();
    if (Math.hypot(px - sx - dx * L, py - sy - dy * L) < 10) return { type: "place", id: p.id, part: "turn" };
  }
  { const wh = waitHit(px, py, true); if (wh) return wh; }   // the selected place's waiting spots: their turn handles and bodies
  { const c = koHit(px, py, true); if (c) return c; }   // the selected keep-out zone's corners
  const b = sellBox;
  if (b && layers.sell && px > b.x && px < b.x + b.w && py > b.y && py < b.y + b.h) return { type: "machine", id: b.id };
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
    if (p.kind === "fill" && inPoly(fillArea(p), toW(px, py))) d = Math.min(d, 15);   // anywhere on its area (what stands on it comes first)
    if (d < bd) { bd = d; best = { type: "place", id: p.id, part: "body" }; }
  }
  if (best) return best;
  { const wh = waitHit(px, py, false); if (wh) return wh; }   // any waiting spot
  if (ui.sel && ui.sel.type === "road") {
    const r = roadById(ui.sel.id);
    if (r && !isStaked(r)) for (let i = 0; i < r.pts.length; i++) { const [sx, sy] = toS(...r.pts[i]); if (Math.hypot(px - sx, py - sy) < 9) return { type: "road", id: r.id, part: "pt", i }; }
  }
  if (roadsShown()) for (const r of allRoads()) {
    const w = roadW(r) / 2 + 4;
    for (let i = 0; i + 1 < r.pts.length; i++) if (segDistPx(px, py, r.pts[i], r.pts[i + 1]) < w) return { type: "road", id: r.id, part: "line" };
  }
  { const k = koHit(px, py, false); if (k) return k; }   // a keep-out zone: anywhere inside it
  for (const s of S.sites || []) if (inPoly(s.pts, toW(px, py))) return { type: "site", id: s.id };   // an ore site: anywhere inside it, last of all
  return null;
}

// ======================================================================================================== mouse and keys
const mouse = { x: 0, y: 0, w: null };
let drag = null;   // {kind:'pan'|'new'|'move'|'turn'|'roadpt', ...}
// moving the map with the mouse: a flick lets it run on a little
let flick = [];
addEventListener("pointerdown", (e) => { if (e.pointerType === "touch") fingersDown.add(e.pointerId); if (e.target !== cv) return; glide = coast = null; hideGroundTip(); if (narrow.matches && !$("layers").classList.contains("shut")) { $("layers").classList.add("shut"); $("layerHead").setAttribute("aria-expanded", false); } }, true);   // a small map: the open panel gives way to it
for (const t of ["pointerup", "pointercancel"]) addEventListener(t, (e) => fingersDown.delete(e.pointerId), true);
cv.addEventListener("pointerdown", () => { flick = []; });
cv.addEventListener("pointermove", (e) => { if (drag && drag.kind === "pan") { flick.push([performance.now(), e.clientX, e.clientY]); if (flick.length > 12) flick.shift(); } });
cv.addEventListener("pointerup", () => {
  const now = performance.now(), f = flick.filter((q) => now - q[0] < 110); flick = [];
  if (!drag || drag.kind !== "pan" || f.length < 2 || now - f[f.length - 1][0] > 50 || calmView.matches) return;
  const a = f[0], b = f[f.length - 1], dt = Math.max(.016, (b[0] - a[0]) / 1000), vx = (b[1] - a[1]) / dt, vy = (b[2] - a[2]) / dt, v = Math.hypot(vx, vy), k = Math.min(1, 2400 / v);
  if (v > 260) { coast = { vx: vx * k, vy: vy * k, at: now }; markDirty(); }
});
cv.addEventListener("contextmenu", (e) => e.preventDefault());
cv.addEventListener("pointerdown", (e) => {
  hideMenu(); cv.setPointerCapture(e.pointerId);
  const r = cv.getBoundingClientRect(), px = e.clientX - r.left, py = e.clientY - r.top, w = toW(px, py);
  if (e.button === 2) { openMapMenu(e.clientX, e.clientY, w); return; }
  if (e.button === 1 || spaceDown) { if (spaceDown) spaceUsed = true; drag = { kind: "pan", px, py, cx: view.cx, cz: view.cz }; return; }
  if (ui.pick && pickPress(px, py)) return;
  if (ui.tool === "road") { addRoadPoint(w, e.detail >= 2); return; }
  if (ui.split != null && ui.tool === "select") { splitRoad(ui.split, w, true); return; }
  if (ui.tool === "site") { sitePress(w, e, px, py); return; }
  if (ui.tool === "fill") { fillPress(w, px, py, e.detail >= 2); return; }
  if (ui.tool === "keepout") { koPress(w, px, py, e.detail >= 2); return; }
  if (ui.tool === "mpath") { mpPress(w, e.detail >= 2); return; }
  if (ui.tool === "jroute") { jrPress(w, e.detail >= 2); return; }
  if (ui.tool === "way") { drag = { kind: "mp-new", w0: w, px, py, h: null }; markDirty(); return; }
  if (ui.tool !== "select") {
    if (ui.tool === "send" && !machine(ui.sendWho)) { pickSender(e.clientX, e.clientY, (m) => startSend(m.name)); return; }
    if (ui.tool === "dig" && !ui.digLoader) { pickLoaderThen(e.clientX, e.clientY, () => {}); return; }
    drag = { kind: "new", w0: w, px, py, h: defaultHeading(w) }; markDirty(); return;
  }
  if (manualDown(px, py, w)) return;   // a waypoint, or a point of a place's drawn way
  const hit = hitTest(px, py);
  if (hit && (hit.type === "place" || (hit.type === "road" && hit.part === "pt")) && !iManage()) { select(hit); drag = { kind: "pan", px, py, cx: view.cx, cz: view.cz, moved: false }; return; }   // a watcher looks, and moves only the map
  if (hit && hit.type === "wait") { select({ type: "place", id: hit.id }); if (!iManage()) { drag = { kind: "pan", px, py, cx: view.cx, cz: view.cz, moved: false }; return; } const p = placeById(hit.id); drag = { kind: hit.part === "turn" ? "wturn" : "wmove", id: hit.id, i: hit.i, w0: w, was: (p.waits || []).map((q) => q.slice()), moved: false }; return; }
  if (hit && hit.type === "place") { select(hit); const p = placeById(hit.id); drag = { kind: hit.part === "turn" ? "turn" : "move", id: p.id, px, py, ox: p.x, oz: p.z, w0: w, moved: false }; return; }
  if (hit && hit.type === "keepout" && hit.part === "pt" && iManage()) { drag = { kind: "kopt", id: hit.id, i: hit.i, moved: false }; return; }
  if (hit && hit.type === "road" && hit.part === "pt") { drag = { kind: "roadpt", id: hit.id, i: hit.i, moved: false }; return; }
  if (hit) { select(hit); }
  else { if (!e.shiftKey) select(null); }
  drag = { kind: "pan", px, py, cx: view.cx, cz: view.cz, moved: false };
});
cv.addEventListener("pointermove", (e) => {
  const r = cv.getBoundingClientRect(), px = e.clientX - r.left, py = e.clientY - r.top;
  mouse.x = px; mouse.y = py; mouse.w = toW(px, py); mouse.over = true;
  showCoords(mouse.w);
  if (ui.split != null) markDirty();
  if (drag) {
    if (drag.kind === "pan") { if (Math.hypot(px - drag.px, py - drag.py) > 3) { drag.moved = true; ui.follow = false; $("bFollow").classList.remove("on"); } view.cx = drag.cx - MX() * (px - drag.px) / view.s; view.cz = drag.cz - (py - drag.py) / view.s; cv.className = "grabbing"; markDirty(); return; }
    if (drag.kind === "new") { if (Math.hypot(px - drag.px, py - drag.py) > 6) drag.turned = true; if (drag.turned) drag.h = headingFrom(mouse.w[0] - drag.w0[0], mouse.w[1] - drag.w0[1]); markDirty(); return; }
    if (drag.kind === "siterect") { drag.w1 = mouse.w; if (Math.hypot(px - drag.px, py - drag.py) > 6) drag.moved = true; markDirty(); return; }
    if (drag.kind.startsWith("mp-")) { manualMove(drag, e); return; }
    if (drag.kind === "kobox") { drag.w1 = mouse.w; if (Math.hypot(px - drag.px, py - drag.py) > 8) drag.moved = true; markDirty(); return; }
    if (drag.kind === "kopt") { koMovePt(drag); return; }
    if (drag.kind === "fillbox") { drag.w1 = mouse.w; if (Math.hypot(px - drag.px, py - drag.py) > 8) drag.moved = true; markDirty(); return; }
    if (drag.kind )FBPAGE",
    R"FBPAGE(=== "wturn" || drag.kind === "wmove") { waitDragMove(drag, e); return; }
    const p = placeById(drag.id);
    if (drag.kind === "move" && p) { drag.moved = true; p.x = drag.ox + mouse.w[0] - drag.w0[0]; p.z = drag.oz + mouse.w[1] - drag.w0[1]; markDirty(); return; }
    if (drag.kind === "turn" && p) { drag.moved = true; p.h = headingFrom(mouse.w[0] - p.x, mouse.w[1] - p.z); if (e.shiftKey) p.h = Math.round(p.h / 15) * 15; markDirty(); return; }
    if (drag.kind === "roadpt") { const rd = S.roads.find((x) => x.id === drag.id); if (rd) { drag.moved = true; const sp = snapPoint(mouse.w, rd.id); drag.sp = sp; rd.pts[drag.i] = [sp[0], sp[1]]; markDirty(); } return; }
  }
  const hit = ui.tool === "select" || ui.pick ? hitTest(px, py) : null;
  const hoverChanged = (hit?.type !== ui.hover?.type) || (hit?.id !== ui.hover?.id) || (hit?.part !== ui.hover?.part);
  ui.hover = hit;
  if (hoverChanged || ui.tool !== "select") markDirty();
  cv.className = ui.tool !== "select" ? "crosshair" : hit ? (hit.type === "place" || hit.type === "wait" ? "move" : "pointer") : "";
  showTip(hit, px, py); if (!hit) groundTip(px, py, e.pointerType);
});
cv.addEventListener("pointerup", async (e) => {
  const d = drag; drag = null; cv.className = ui.tool !== "select" ? "crosshair" : ""; markDirty();
  if (!d) return;
  if (d.kind === "siterect") { siteRelease(d); return; }
  if (d.kind.startsWith("mp-")) { await manualUp(d); return; }
  if (d.kind === "new" && ui.tool === "send") { const r = await sendTo(ui.sendWho, { x: d.w0[0], z: d.w0[1], ...(d.turned ? { h: d.h } : {}) }); if (r.ok) setTool("select"); return; }
  if (d.kind === "new" && ui.tool === "wait") { await waitDrop(d.w0, d.h); return; }   // a waiting spot of a place
  if (d.kind === "new") { await createPlace(ui.tool, d.w0, d.h); return; }
  if (d.kind === "kobox") { if (!d.moved) { ui.koPts.push([d.w0[0], d.w0[1]]); setHint(); return; } const [a, b] = [d.w0, d.w1]; await koCreate([[a[0], a[1]], [b[0], a[1]], [b[0], b[1]], [a[0], b[1]]]); return; }
  if (d.kind === "kopt") { await koDropPt(d); return; }
  if (d.kind === "fillbox") { if (!d.moved) { ui.fillPts.push([d.w0[0], d.w0[1]]); setHint(); return; } const [a, b] = [d.w0, d.w1]; await createFill([[a[0], a[1]], [b[0], a[1]], [b[0], b[1]], [a[0], b[1]]]); return; }
  if ((d.kind === "wturn" || d.kind === "wmove") && d.moved) { await waitDragUp(d); return; }
  if (d.kind === "move" && d.moved) { const p = placeById(d.id); await api("place.set", { id: d.id, x: p.x, z: p.z }); return; }
  if (d.kind === "turn" && d.moved) { const p = placeById(d.id); await api("place.set", { id: d.id, h: p.h }); return; }
  if (d.kind === "roadpt" && d.moved) { const rd = S.roads.find((x) => x.id === d.id); const pts = rd.pts; if (d.sp) await joinAt(d.sp); await api("road.set", { id: d.id, pts }); return; }
});
cv.addEventListener("pointerleave", () => { hideGroundTip(); $("coords").textContent = ""; if ($("rampAt")) $("rampAt").style.display = "none"; $("tip").style.display = "none"; if (ui.hover || ui.tool !== "select") markDirty(); ui.hover = null; mouse.over = false; });
cv.addEventListener("wheel", (e) => { e.preventDefault(); const r = cv.getBoundingClientRect(); const dy = e.deltaY * (e.deltaMode === 1 ? 33 : e.deltaMode === 2 ? 400 : 1), k = Math.exp(-Math.max(-400, Math.min(400, dy)) * (e.ctrlKey ? .01 : .0015)); hideGroundTip(); zoomAt(e.clientX - r.left, e.clientY - r.top, k, 150); }, { passive: false });
cv.addEventListener("dblclick", (e) => { if (ui.tool === "mpath" || ui.tool === "jroute") return;   // (its second press finishes it)
  if (ui.tool === "road") finishRoad(); if (ui.tool === "site") finishSite(); if (ui.tool === "fill") finishFill(); if (ui.tool === "keepout") koFinish(); });
let spaceDown = false, spaceUsed = false, spaceAt = 0;
// the machines in the order the Fleet list has them, for [ and ] and the arrow keys on the map
const machineOrder = () => { const { of } = fleetSort(); return [...of.need, ...of.work, ...of.idle, ...of.rest]; };
function cycleMachine(d) {
  const all = machineOrder(); if (!all.length) return;
  const i = all.findIndex((m) => ui.sel && ui.sel.type === "machine" && ui.sel.id === m.name), at = i < 0 ? (d > 0 ? 0 : all.length - 1) : (i + d + all.length) % all.length, m = all[at];
  select({ type: "machine", id: m.name }); if (!onScreen(m)) glideTo(m.x, m.z, view.s, 400); announce(`${nice(m.name)}: ${statusText(m, "short")}`);
}
const onScreen = (m) => { const [x, y] = toS(m.x, m.z); return x > 40 && y > 40 && x < W - 40 && y < H - 40; };
// N: the next machine that needs you (stuck, can't go, waiting for its load, left loaded), its card open and on the map
function nextNeed() {
  const all = machineOrder().filter((m) => stateOf(m).need); if (!all.length) { toast("Nothing needs you"); return; }
  const i = all.findIndex((m) => ui.sel && ui.sel.id === m.name), m = all[(i + 1) % all.length];
  if (ui.ws === "settings") setWs("run"); select({ type: "machine", id: m.name }); glideTo(m.x, m.z, Math.max(view.s, 3), 500);
}
// the job the selection belongs to: the machine's, a place's first, a waypoint's
function selJob() {
  const o = ui.sel; if (!o) return null;
  if (o.type === "machine") return jobOfTruck(o.id) || jobOfLoader(o.id);
  if (o.type === "place") return jobsAt(placeById(o.id))[0] || null;
  return null;
}
function spaceTap() {
  const j = selJob(); if (!j || !j.active || !fleetMine()) return;
  api(j.paused ? "job.resume" : "job.pause", { id: j.id }).then((r) => r.ok && toast(`${j.name} ${j.paused ? "goes on" : "paused"}`));
}
// a word for screen readers, when the keys change what is selected
function announce(t) { const a = $("sr"); if (a) a.textContent = t; }
document.addEventListener("keydown", (e) => {
  if (e.key === "Escape" && e.shiftKey) { e.preventDefault(); stopAll(); return; }   // first of all: it works while typing too
  if (e.target.matches("input, select, textarea")) { if (e.key === "Escape") e.target.blur(); return; }
  if (e.key === " " && e.target.closest("button, a, summary, label")) return;   // Space presses a focused button
  if (e.key === " ") { if (!spaceDown) { spaceUsed = false; spaceAt = performance.now(); } spaceDown = true; e.preventDefault(); return; }
  const k = e.key.toLowerCase();
  if (e.ctrlKey || e.metaKey || e.altKey) return;
  if (manualKey(k, e)) return;   // E, X, W and drawing a way (B, Enter, Backspace, Esc)
  if (k === "escape") { if (ui.tool === "road" && ui.roadPts.length) { ui.roadPts = []; setHint(); markDirty(); return; } if (ui.pick) { cancelPick(); return; } const idle = ui.tool === "select" && $("menu").style.display !== "block" && !$("modal").classList.contains("show"); hideMenu(); closeModal(); setTool("select"); if (idle && ui.sel) select(null); return; }
  if (k === "enter" && ui.tool === "road") { finishRoad(); return; }
  if (k === "enter" && ui.tool === "fill") { finishFill(); markDirty(); return; }
  if (k === "enter" && ui.tool === "keepout") { koFinish(); markDirty(); return; }
  if (k === "backspace" && ui.tool === "keepout" && ui.koPts.length) { ui.koPts.pop(); setHint(); markDirty(); e.preventDefault(); return; }
  if (k === "k") { setTool("keepout"); return; }
  if (k === "enter" && ui.tool === "site") { finishSite(); markDirty(); return; }
  if (k === "backspace" && ui.tool === "site" && ui.sitePts.length) { ui.sitePts.pop(); setHint(); e.preventDefault(); markDirty(); return; }
  if (k === "backspace" && ui.tool === "road" && ui.roadPts.length) { ui.roadPts.pop(); setHint(); markDirty(); e.preventDefault(); return; }
  if ((k === "delete" || k === "backspace") && ui.sel) { deleteSelected(); e.preventDefault(); return; }
  if (k === "g") { startSend(); return; }
  if (k === "s" && ui.sel && ui.sel.type === "machine" && fleetMine()) { const m = machine(ui.sel.id); if (m && ((m.run && m.run.st !== "idle" && m.run.st !== "parked") || jobOfLoader(m.name))) api("machine.stop", { name: m.name }).then((r) => r.ok && toast(`${nice(m.name)} stopped`)); else if (m) toast(`${nice(m.name)} is not moving`); return; }
  if (k === "[" || k === "]") { cycleMachine(k === "]" ? 1 : -1); return; }
  if (k === "/") { e.preventDefault(); focusFind(); return; }
  if (k === "n") { nextNeed(); return; }
  const tools = { v: "select", d: "dig", l: "load", u: "dump", p: "park", r: "road", a: "site", i: "fill" };
  if (tools[k]) { setTool(tools[k]); return; }
  if (k === "f") toggleFollow(); else if (k === "t") toggleTrails(); else if (k === "0") fit(); else if (k === "+" || k === "=") zoomAt(W / 2, H / 2, 1.3); else if (k === "-") zoomAt(W / 2, H / 2, 1 / 1.3);
  else if ((k === "arrowright" || k === "arrowdown" || k === "arrowleft" || k === "arrowup") && e.target === cv) { e.preventDefault(); cycleMachine(k === "arrowright" || k === "arrowdown" ? 1 : -1); }
  else if (k === "?") openHelp(); else if (k === "1") setWs("plan"); else if (k === "2") setWs("run"); else if (k === "3" || k === "4") setWs("settings");
});
document.addEventListener("keyup", (e) => { if (e.key === " " && spaceDown) { spaceDown = false; if (!spaceUsed && performance.now() - spaceAt < 350 && !e.target.matches?.("input, select, textarea, button, a, summary, label")) spaceTap(); } });

function roadSlope(r, px, py) {   // how the road climbs where the pointer is on it, along the road
  let i = -1, bd = 1e9; for (let k = 0; k + 1 < r.pts.length; k++) { const d = segDistPx(px, py, r.pts[k], r.pts[k + 1]); if (d < bd) { bd = d; i = k; } } if (i < 0) return "";
  const [a, b] = [r.pts[i], r.pts[i + 1]], w = toW(px, py), l = Math.hypot(b[0] - a[0], b[1] - a[1]) || 1, ux = (b[0] - a[0]) / l, uz = (b[1] - a[1]) / l, t = Math.max(0, Math.min(l, (w[0] - a[0]) * ux + (w[1] - a[1]) * uz));
  const g = [-4, 4].map((o) => groundAt(a[0] + ux * (t + o), a[1] + uz * (t + o))); return g[0] && g[1] ? `<br>climbs ${slopeHtml(Math.abs(g[1].hs - g[0].hs) / 8 * 100)} here` : "";
}
// what the ground is like at a point. Its slope is measured over a few metres, by the same sums as the Steep ground layer.
function groundAt(x, z) {
  const i = groundIdx(x, z); if (i < 0) return null;
  const m = (ground.mats[ground.M[i]] || {}).name || "", o = { h: ground.H[i], wet: ground.D[i] * .05, mat: ORE[m] ? ORE[m][0] : MAT_NAME[m] || m, slope: null, hs: ground.H[i] }, L = G && G.lev && G.lev[2];
  if (!L || !L.a) return o;
  const k = 4, at = (v) => { const q = (v + .5) / k - .5, f = Math.floor(q), t = q - f, s = 1 - t; return [f, [s * s * s / 6, (3 * t * t * t - 6 * t * t + 4) / 6, (3 * s * s * s - 6 * s * s + 4) / 6, t * t * t / 6], [-s * s / 2, (3 * t * t - 4 * t) / 2, (-3 * s * s + 4 * s) / 2, t * t / 2]]; };
  const [fx, wx, dx] = at((x - ground.x0) / ground.step), [fy, wy, dy] = at((z - ground.z0) / ground.step), lim = (v, n) => Math.max(0, Math.min(n - 1, v)); let h = 0, gx = 0, gy = 0;
  for (let b = 0; b < 4; b++) for (let a = 0; a < 4; a++) { const v = L.a[lim(fy + b - 1, L.h) * L.w + lim(fx + a - 1, L.w)]; h += v * wx[a] * wy[b]; gx += v * dx[a] * wy[b]; gy += v * wx[a] * dy[b]; }
  o.hs = h; o.slope = Math.hypot(gx, gy) / (k * ground.step) * 100; return o;
}
const steepOf = (p) => (p > 32 ? 2 : p > 18 ? 1 : 0), slopeHtml = (p) => `<span class="stp s${steepOf(p)}">${Math.round(p)}%</span>`;
function showCoords(w) {
  const g = groundAt(...w);
  $("coords").innerHTML = (g ? `height <b>${g.h.toFixed(1)} m</b>${g.wet ? ` · ${g.wet.toFixed(1)} m of water` : g.slope != null ? ` · slope ${slopeHtml(g.slope)}` : ""}${g.mat ? " · " + esc(g.mat) : ""} · ` : "") + `<span class="xz">x ${w[0].toFixed(0)}  z ${w[1].toFixed(0)}</span>`;
  const r = $("rampAt"); if (r) { r.style.display = g ? "block" : "none"; if (g) r.style.left = Math.max(0, Math.min(1, (g.h - ground.lo) / (ground.hi - ground.lo))) * 100 + "%"; }
}
// the same beside the pointer: at once while something is being placed, else when the pointer rests on open ground
let gtTimer = 0, gtAt = null;
function hideGroundTip() { clearTimeout(gtTimer); gtTimer = 0; if (gtAt) { gtAt = null; $("tip").style.display = "none"; } }
function groundTip(px, py, type) {
  const placing = ui.tool !== "select"; clearTimeout(gtTimer);
  if (drag || type === "touch" || !ground.ok) { hideGroundTip(); return; }
  if (placing || (gtAt && Math.hypot(px - gtAt[0], py - gtAt[1]) < 14)) drawGroundTip(px, py, placing);
  else { hideGroundTip(); gtTimer = setTimeout(() => { if (mouse.over && !drag && mouse.x === px && mouse.y === py && $("menu").style.display !== "block") drawGroundTip(px, py, false); }, 450); }
}
function drawGroundTip(px, py, placing) {
  const w = toW(px, py), g = groundAt(...w); if (!g) { hideGroundTip(); return; }
  const st = steepOf(g.slope || 0), n = ui.roadPts.length; let h = `Height <b>${g.h.toFixed(1)} m</b>${g.mat ? " · " + esc(g.mat) : ""}`;
  if (g.wet) h += `<br><span class="wet">${g.wet.toFixed(1)} m of water</span>`; else if (g.slope != null) h += `<br>Slope ${slopeHtml(g.slope)}${st === 2 ? " too steep for trucks" : st ? " steep for trucks" : ""}`;
  if (ui.tool === "road" && n) {   // the stretch about to be added: its length and how it climbs
    const a = ui.roadPts[n - 1], b = snapPoint(w), len = Math.hypot(b[0] - a[0], b[1] - a[1]), k = Math.ceil(len / 4), hs = []; for (let i = 0; i <= k; i++) { const q = groundAt(a[0] + (b[0] - a[0]) * i / (k || 1), a[1] + (b[1] - a[1]) * i / (k || 1)); if (q) hs.push(q.hs); }
    if (len > 4 && hs.length === k + 1) { const up = (hs[k] - hs[0]) / len * 100; let top = 0; for (let i = 1; i <= k; i++) top = Math.max(top, Math.abs(hs[i] - hs[i - 1]) / (len / k) * 100); h += `<br>This stretch: ${Math.round(len)} m, ${Math.abs(up) < 1 ? "level" : `${up > 0 ? "climbs" : "drops"} ${Math.round(Math.abs(up))}%`}, steepest ${slopeHtml(Math.max(top, Math.abs(up)))}`; }
  }
  const tip = $("tip"); gtAt = gtAt && !placing ? gtAt : [px, py]; tip.innerHTML = h; tip.style.display = "block"; putTip(px, py);
}
function putTip(px, py) {   // beside the pointer, on the side with room: never under it
  const tip = $("tip"), w = tip.offsetWidth, h = tip.offsetHeight;
  tip.style.left = Math.max(4, px + 14 + w > W - 6 ? px - w - 12 : px + 14) + "px"; tip.style.top = Math.max(4, py + 14 + h > H - 6 ? py - h - 12 : py + 14) + "px";
}
function showTip(hit, px, py) {
  const tip = $("tip");
  if (!hit && gtAt && !drag) return;   // the ground's own readout is up
  if (!hit || drag) { hideGroundTip(); tip.style.display = "none"; return; }
  clearTimeout(gtTimer); gtAt = null;
  let html = "";
  if (hit.type === "machine") {
    const m = machine(hit.id); if (!m) { tip.style.display = "none"; return; }
    if (isSell(m)) { tip.style.display = "none"; return; }
    html = `<b>${esc(nice(m.name))}</b> · ${m.kind}<br>${kmh(m.v)} km/h${m.kg != null ? " · " + Math.round(m.kg) + " kg" : ""}${m.bed != null && m.bed > 1 ? " · body " + m.bed.toFixed(0) + "°" : ""}`;
    const q = stateOf(m), stood = stoodFor(m, q);
    if (m.run || m.loaderRun) html += `<br>${esc(q.need ? q.need.title : fleetCap(q.full || q.text))}${stood >= 10 ?)FBPAGE",
    R"FBPAGE( ` · <b>${q.code === "loader" ? "waiting" : "stopped"} ${fleetAgo(stood)}</b>` : ""}`;
    if (onTrip(m) || (q.code === "drive" && m.run && m.run.path)) html += `<br>${wayText(m)}`;
  } else if (hit.type === "place") {
    const p = placeById(hit.id); if (!p) return;
    html = `<b>${esc(p.name)}</b> · ${p.kind === "fill" ? "fill site" : p.kind + " place"}<br>${p.kind === "fill" && p.fill ? `${p.fill.tipped} of ${(p.spots || []).length} spots tipped${p.fill.full ? " · full" : ""}<br>` : ""}${hit.part === "turn" ? "drag to turn it" : "drag to move it"}`;
    const users = S.jobs.filter((j) => j.dig === p.id || j.load === p.id || j.dump === p.id).map((j) => j.name);
    if (users.length) html += "<br>used by " + esc(users.join(", "));
  } else if (hit.type === "wait") {
    const p = placeById(hit.id), q = p && (p.waits || [])[hit.i]; if (!q) return;
    html = `<b>Waiting spot${p.waits.length > 1 ? " " + (hit.i + 1) : ""}</b> for ${esc(p.name)}<br>faces ${facing(q[2])}<br>${hit.part === "turn" ? "drag to turn it (Shift: 15° steps)" : "drag to move it; select its place for the turn handle"}`;
  } else if (hit.type === "keepout") {
    const k = koById(hit.id); if (!k) return; html = `<b>${esc(k.name)}</b> · keep-out zone${k.on === false ? " (off)" : ""}<br>${Math.round(polyArea(k.pts)).toLocaleString()} m²${hit.part === "pt" ? "<br>drag the corner to move it" : ""}`;
  } else if (hit.type === "site") {
    const s = siteById(hit.id); if (!s) return; html = siteTip(s);
  } else if (hit.type === "road") {
    const r = roadById(hit.id); if (!r) return;
    html = `<b>${esc(r.label)}</b> · ${Math.round(runLen(r.pts))} m<br>${r.exact ? "exact line, one lane: trucks take turns" : roadOne(r) ? "one lane: trucks take turns" : "two lanes: trucks pass"}${lanesOf(r) === "auto" ? " (auto, by its ground)" : ""}${roadSlope(r, px, py)}${hit.part === "pt" ? "<br>drag the point to move it" + (canEditRoad(r) ? ", right-click to delete it" : "") : ""}`;
  }
  tip.innerHTML = html; tip.style.display = "block";
  putTip(px, py);
}

// ======================================================================================================== actions
function setTool(t) {
  if (t !== "select" && ui.ws === "settings") setWs(localStorage.fbWs === "plan" ? "plan" : "run", true);
  if ((t === "road" || t === "way" || t === "keepout") && ui.ws === "run") setWs("plan", true);   // drawing tools of the plan: the Plan workspace has them
  if (ui.pick && t !== (ui.pick.field === "truck" ? "select" : ui.pick.field)) ui.pick = null;   // another tool: no longer picking for the job
  if (t !== "send") ui.sendWho = null;
  if ((t === "dig" || t === "site") && !ui.digLoader) {
    const sel = ui.sel && ui.sel.type === "machine" && machine(ui.sel.id);
    const loaders = S.machines.filter((m) => canLoad(m));
    if (sel && canLoad(sel)) ui.digLoader = sel.name;
    else if (loaders.length === 1) ui.digLoader = loaders[0].name;
  }
  if (t !== "road" && ui.roadPts.length > 1) { const pts = ui.roadPts; offerUndo("The road you were drawing is put away", () => { setTool("road"); ui.roadPts = pts; setHint(); }); }
  if (t !== "road") ui.roadPts = [];
  if (t !== "select") ui.split = null;
  if (t !== "site") ui.sitePts = [];
  if (t !== "fill") ui.fillPts = [];
  if (t !== "keepout") ui.koPts = [];
  if (t !== "mpath") ui.mp = null;
  if (t !== "jroute") ui.jr = null;
  if (t !== "wait") ui.wait = null;
  ui.tool = t;
  document.querySelectorAll(".tool[data-tool]").forEach((b) => { b.classList.toggle("on", b.dataset.tool === t); b.setAttribute("aria-pressed", b.dataset.tool === t); });
  const pt = $("placeMenu").querySelector(`[data-tool="${t}"]`); $("placesBtn").classList.toggle("on", !!pt);   // a place tool: the Places button says which
  $("placesLbl").textContent = pt ? pt.querySelector(".lbl").textContent : "Places"; $("placesSw").style.background = pt ? pt.querySelector(".sw").style.background : "var(--dump)";
  placeMenu(false); toolsSheet(false);
  cv.className = t === "select" ? "" : "crosshair";
  setHint(); markDirty();
}
// the steps of placing something: the one to do now is lit. Esc goes back one step at a time.
const STEPS3 = {
  dig: ["Press where the bucket meets the pile", "drag towards the pile, let go"],
  load: ["Press where the truck's front stops", "drag the way it drives in, let go"],
  dump: ["Press where the truck's front stops", "drag the way it drives in, let go"],
  park: ["Press where it parks", "drag the way it faces, let go"],
};
function stepHint(title, steps, at, note) {
  return `<div class="st3"><b>${title}</b>${steps.map((s, i) => `<span class="s ${i === at || i === 2 && at === 1 ? "on" : ""}"><i>${i + 1}</i>${s}</span>`).join("")}${note ? `<span>${note}</span>` : ""}</div>`;
}
function hintButtons(list) { return `<div class="hb3">${list.map((it) => typeof it === "string" ? it : (([id, text, key, cls, off]) => `<button data-h3="${id}" class="${cls || ""}" ${off ? "disabled" : ""}>${text}${key ? ` <kbd>${key}</kbd>` : ""}</button>`)(it)).join("")}</div>`; }
const laneHint = () => `<span class="sg3" role="radiogroup" aria-label="Lanes of the road being drawn" title="One lane: trucks take turns on it. Two lanes: they pass on it. Both are driven both ways. O switches">${["one", "two"].map((k) => `<button role="radio" data-h3="lane${k}" aria-checked="${ui.oneLane === (k === "one")}">${LANES[k][0]}</button>`).join("")}<kbd>O</kbd></span>`;
const HINT3 = {   // what the buttons in the hint do
  cancel: () => setTool("select"), splitoff: () => endSplit(), finish: () => finishRoad(), ffinish: () => finishFill(), fback: () => { ui.fillPts.pop(); setHint(); markDirty(); }, back: () => { ui.roadPts.pop(); setHint(); markDirty(); }, laneone: () => { ui.oneLane = true; setHint(); markDirty(); }, lanetwo: () => { ui.oneLane = false; setHint(); markDirty(); },
  loader: (e) => { const r = e.currentTarget.getBoundingClientRect(); pickLoaderThen(r.left, r.bottom + 4, () => {}); },
};
const SBHINT = { run: "Click a machine to see it. Right-click the map for more. G sends, Space pauses its job.", plan: "Pick a tool above, or right-click the map. Drag a place to move it; its round handle turns it.", settings: "" };
function setHint(extra) {
  const h = $("hint"); let s = "";
  const forJob = ui.pick && pickWants(ui.tool) ? ` for ${esc(jobById(ui.pick.job)?.name)}` : "";
  if (ui.pick && !forJob) {
    s = pickHint();
  } else if (ui.tool === "dig" && !ui.digLoader) s = "Pick the loader first: press anywhere on the map";
  else if (STEPS3[ui.tool]) {
    const held = drag && drag.kind === "new", more = ui.tool === "dig" && S.machines.filter((m) => canLoad(m)).length > 1 && !held;
    s = stepHint((ui.tool === "dig" ? `${esc(nice(ui.digLoader))} digs here` : KIND3[ui.tool]) + forJob, STEPS3[ui.tool], held ? 1 : 0, ui.tool === "dump" ? "The load goes out behind it." : "") + hintButtons([...(more ? [["loader", "Other loader"]] : []), ["cancel", "Cancel", "Esc"]]);
  }
  else if (ui.tool === "fill") s = fillHint(forJob);
  else if (ui.tool === "keepout") s = koHint();
  else if (ui.tool === "send") { const m = machine(ui.sendWho), j = m && jobOfTruck(m.name); s = m ? `Send <b>${esc(nice(m.name))}</b>: click where it should go, or press and drag to set the way it faces.${j ? ` This takes it off ${esc(j.name)}.` : ""} <a href="#" id="chgSend" style="color:#ffd479">other machine</a> · Esc to cancel` : "Pick the machine to send"; }
  else if (ui.tool === "road") {
    const n = ui.roadPts.length, lane = laneHint();
    s = stepHint(n ? `Road · ${n} point${n > 1 ? "s" : ""}` : "Road", ["Click where it starts", "click along it", "double-click the end"], n ? 1 : 0, n ? "" : "Start or end on another road, anywhere along it, to join them.")
      + hintButtons(n ? [lane, ["finish", "Finish", "Enter", "pri", n < 2], ["back", "Undo point", "Esc"]] : [lane, ["cancel", "Done", "Esc"]]);
  }
  else if (ui.tool === "site") s = siteHint();
  else if (ui.tool === "select" && ui.split != null && roadById(ui.split)) s = stepHint(`Split ${esc(roadById(ui.split).label)}`, ["Click on the road where it should break"], 0, "Each part then has its own name and lanes.") + hintButtons([["splitoff", "Cancel", "Esc"]]);
  else if (ui.tool === "mpath" || ui.tool === "way") s = manualHint();
  else if (ui.tool === "jroute") s = jrHint();
  if (extra) s = extra;
  if (s && !/^\s*<(div|span|p)\b/.test(s)) s = `<span>${s}</span>`;
  h.innerHTML = s; placeToasts();
  const st = h.querySelector(".st3 .s.on"), title = h.querySelector(".st3 > b");
  $("shint").textContent = s ? (title && st ? `${title.textContent}: ${st.textContent.replace(/^\d+/, "").trim()}` : h.textContent.split(/(?<=[.:])\s/)[0]) : SBHINT[ui.ws] || "";
  h.querySelectorAll("[data-h3]").forEach((el) => (el.onclick = HINT3[el.dataset.h3]));
  const b = document.getElementById("chgSend"); if (b) { b.style.pointerEvents = "auto"; b.onclick = (e) => { e.preventDefault(); const r = b.getBoundingClientRect(); pickSender(r.left, r.bottom + 4, (m) => startSend(m.name)); }; }
  const q = document.getElementById("pickEnd"); if (q) { q.style.pointerEvents = "auto"; q.onclick = (e) => { e.preventDefault(); cancelPick(); }; }
}
document.addEventListener("keydown", (e) => {   // before the other keys: Esc backs out one step while placing or drawing, Ctrl+Z takes back the last thing
  if (e.target.matches("input:not([type=radio]):not([type=checkbox]), select, textarea") || e.shiftKey || e.altKey) return;
  const undo = (e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "z", esc = e.key === "Escape", pts = ui.tool === "road" && ui.roadPts.length, fpts = ui.tool === "fill" && ui.fillPts.length; if (!undo && !esc) return;
  if (esc && ($("menu").style.display === "block" || $("modal").classList.contains("show"))) { hideMenu(); closeModal(); }
  else if (esc && drag && drag.kind !== "pan") { drag = null; needFull = true; setHint(); poll(); }   // let go of it where it was
  else if (pts) HINT3.back();
  else if (esc && ui.split != null) endSplit();
  else if (esc && ui.tool === "site" && ui.sitePts.length) HINT3.sback();
  else if (fpts) { ui.fillPts.pop(); setHint(); markDirty(); }
  else if (esc && ui.pick && ui.tool !== "select") setTool("select");
  else if (undo && undo3) runUndo(undo3);
  else return;
  e.preventDefault(); e.stopImmediatePropagation();
}, true);
document.addEventListener("keydown", (e) => {   // O: one lane or two, for the road being drawn or the selected one
  if (e.key.toLowerCase() !== "o" || e.ctrlKey || e.metaKey || e.altKey || e.target.matches("input:not([type=radio]),select,textarea")) return;
  const r = ui.sel && ui.sel.type === "road" && roadById(ui.sel.id);
  if (ui.tool === "road") { ui.oneLane = !ui.oneLane; setHint(); markDirty(); } else if (r && !r.old) setLanes(r, roadOne(r) ? "two" : "one");
});
function defaultHeading(w) {
  if (ui.tool === "dig" && ui.digLoader) { const m = machine(ui.digLoader); if (m) return headingFrom(w[0] - m.x, w[1] - m.z); }
  // along the nearest road
  let best = null, bd = 30;
  for (const r of allRoads()) for (let i = 0; i + 1 < r.pts.length; i++) {
    const [a, b] = [r.pts[i], r.pts[i + 1]], dx = b[0] - a[0], dz = b[1] - a[1], l2 = dx * dx + dz * dz || 1;
    const t = Math.max(0, Math.min(1, ((w[0] - a[0]) * dx + (w[1] - a[1]) * dz) / l2)), d = Math.hypot(w[0] - a[0] - dx * t, w[1] - a[1] - dz * t);
    if (d < bd) { bd = d; best = headingFrom(dx, dz); }
  }
  return best ?? 0;
}
async function createPlace(kind, w, h) {
  const forJob = ui.pick && pickWants(kind) ? jobById(ui.pick.job) : null;
  if (kind === "dig" && !(forJob && forJob.load)) {   // a job that has its load spot keeps it: then only the dig place is made
    const l = ui.digLoader, j = jobOfLoader(l), was = j && placeById(j.dig), old = was && { id: was.id, x: was.x, z: was.z, h: was.h }, had = new Set([...S.places, ...S.jobs].map((q) => q.id));
    const r = await api("dig.here", { loader: l, x: w[0], z: w[1], h });
    if (r.ok) {
      setTool("select"); select(r.job ? { type: "job", id: r.job } : { type: "place", id: r.dig });
      offerUndo(`${nice(l)} digs here`, async () => {
        if (old) { await api("place.set", old); return; }
        await api("place.del", { id: r.dig }); if (!had.has(r.load)) await api("place.del", { id: r.load });
        const q = jobById(r.job); if (!had.has(r.job) && !(q && (q.trucks.length || q.active))) await api("job.del", { id: r.job });
        ui.sel = null; renderSide(true);
      });
    }
    return;
  }
  const r = await api("place.set", { kind, x: w[0], z: w[1], h });
  if (!r.ok) return;
  const job = ui.pick && pickWants(kind) ? ui.pick.job : 0, slot = job && (jobById(job) || {})[kind] || 0;
  offerUndo(`${KIND3[kind]} placed. Drag it to move it, its round handle to turn it`, async () => { if (job) await api("job.set", { id: job, [kind]: slot }); await api("place.del", { id: r.id }); if (ui.sel && ui.sel.id === r.id) select(null); });
  if (job) { await finishPick(r.id); setTool("select"); return; }
  if (await fillJobGap(kind, r.id)) return;
  select({ type: "place", id: r.id }); setTool("select");
}
const nearLast = () => Math.max(1, 7 / view.s);   // a click this close to the last point is on it: it ends the road
function addRoadPoint(w, dbl) {
  if (dbl) { finishRoad(); return; }
  const sp = snapPoint(w), last = ui.roadPts[ui.roadPts.length - 1];
  if (last && Math.hypot(sp[0] - last[0], sp[1] - last[1]) < nearLast()) { if (ui.roadPts.length > 1) finishRoad(); return; }
  ui.roadPts.push(sp); setHint(); markDirty();
}
async function finishRoad() {
  if (!ui.roadPts.length) return;   // (the second click of a double click has finished it already)
  if (ui.roadPts.length < 2) { toast("A road needs two points or more: click where it goes"); return; }
  const pts = ui.roadPts; ui.roadPts = []; setHint(); markDirty();
  for (const p of pts) await joinAt(p);
  const r = await api("road.set", { pts: pts.map((p) => [p[0], p[1]]), oneLane: ui.oneLane });
  if (r.ok) { if (!ui.roadPts.length) select({ type: "road", id: r.id }); offerUndo(`Road added: ${Math.round(runLen(pts))} m, ${ui.oneLane ? "one lane" : "two lanes"}`, async () => { await api("road.del", { id: r.id }); if (ui.sel && ui.sel.id === r.id) select(null); }); }
  else if (ui.tool === "road" && !ui.roadPts.length) { ui.roadPts = pts; setHint(); }   // nothing is lost: try again
}
// ---- fill sites: an area the loads are spread over. The board lays tip spots over it about a body length apart (board_fill.cpp)
// and sends each truck to the next one; it backs up to it facing the arrow, the load goes out behind.
const FILL_STAND = 10;   // m from where a load lands to the truck's front (board_fill.cpp STAND)
const FILL_COL = ["#fffdf7", "#7a4d22", "#2e8b57", "#2f6fb3", "#b9b09f"];   // a spot: open, tipped, next, a truck on it, left out
function fillArea(p) { if (p.fx == null) { p.fx = p.x; p.fz = p.z; } const ox = p.x - p.fx, oz = p.z - p.fz; return (p.pts || []).map((q) => [q[0] +)FBPAGE",
    R"FBPAGE( ox, q[1] + oz]); }   // (follows the place while it is dragged)
function inPoly(a, w) { let k = false; for (let i = 0, j = a.length - 1; i < a.length; j = i++) if ((a[i][1] > w[1]) !== (a[j][1] > w[1]) && w[0] < a[j][0] + (a[i][0] - a[j][0]) * (w[1] - a[j][1]) / (a[i][1] - a[j][1])) k = !k; return k; }
function polyArea(a) { let s = 0; for (let i = 0, j = a.length - 1; i < a.length; j = i++) s += a[j][0] * a[i][1] - a[i][0] * a[j][1]; return Math.abs(s / 2); }
function drawFill(p, sel, hov) {
  const col = PLACE_COLOR.fill, a = fillArea(p), f = p.fill || {}, st = f.state || [], ox = p.x - p.fx, oz = p.z - p.fz; if (a.length < 3) return;
  pathLine(a); cx.closePath(); cx.fillStyle = col + (sel ? "38" : "22"); cx.fill(); cx.lineJoin = "round";
  cx.setLineDash([9, 6]); cx.strokeStyle = "rgba(255,252,243,.9)"; cx.lineWidth = sel ? 5.5 : 4; cx.stroke(); cx.strokeStyle = sel ? "#2f6fb3" : col; cx.lineWidth = sel ? 2.6 : 1.8; cx.stroke(); cx.setLineDash([]);
  const r = Math.max(2.2, Math.min(13, 1.6 * view.s)), spots = p.spots || [];
  if (view.s > .45) spots.forEach((q, i) => {
    const [sx, sy] = toS(q[0] + ox, q[1] + oz), k = st[i] ?? (q[2] ? 1 : 0);
    cx.beginPath(); cx.arc(sx, sy, k === 2 ? r * 1.25 : r, 0, 7); cx.fillStyle = FILL_COL[k]; cx.fill(); cx.strokeStyle = k ? "rgba(255,252,243,.95)" : col; cx.lineWidth = k === 2 ? 2.5 : 1.5; cx.stroke();
    if (k === 4) { cx.strokeStyle = "#6b6f76"; cx.lineWidth = 1.5; cx.beginPath(); cx.moveTo(sx - r * .6, sy - r * .6); cx.lineTo(sx + r * .6, sy + r * .6); cx.stroke(); }
    if (view.s > 3.5 && (sel || hov)) { cx.fillStyle = k === 1 || k === 3 || k === 2 ? "#fff" : "#5d564a"; cx.font = `700 ${Math.round(r * .95)}px system-ui`; cx.textAlign = "center"; cx.textBaseline = "middle"; cx.fillText(i + 1, sx, sy + .5); }
  });
  const nx = f.next >= 0 && spots[f.next];   // where the next truck stands
  if (nx && (sel || hov) && view.s > 1.2) { const fx = Math.sin(p.h * DEG), fz = Math.cos(p.h * DEG); ghostTruck(nx[0] + ox + fx * FILL_STAND, nx[1] + oz + fz * FILL_STAND, p.h, FILL_COL[2], true); }
  const [sx, sy] = toS(p.x, p.z), [dx, dy] = dirS(p.h);   // the arrow: the way trucks face at its spots, towards where they come from
  cx.lineCap = "round"; arrow(sx, sy, dx, dy, 22, "#fff", 6); arrow(sx, sy, dx, dy, 22, col, 2.6);
  if (sel) selRing(sx, sy, 9, true);
  if (sel || hov) {   // the turn handle
    const L = handleLen(), hx = sx + dx * L, hy = sy + dy * L, stem = () => { cx.beginPath(); cx.moveTo(sx, sy); cx.lineTo(hx, hy); cx.stroke(); };
    cx.strokeStyle = "rgba(255,255,255,.8)"; cx.lineWidth = 4; stem(); cx.strokeStyle = "#2f6fb3"; cx.lineWidth = 1.5; cx.setLineDash([3, 3]); stem(); cx.setLineDash([]);
    cx.lineWidth = 2; cx.fillStyle = "#fff"; cx.beginPath(); cx.arc(hx, hy, 6, 0, 7); cx.fill(); cx.stroke();
  }
  const done = f.tipped != null ? ` · ${f.tipped}/${spots.length}` : "";
  if (ui.labels || sel || hov) mapLabels.push({ k: "p" + p.id, t: p.name + done + (f.full ? " · full" : ""), s: p.name, brief: view.s < .9 && !sel && !hov, box: [sx, sy, 10, 10], pr: sel ? 1 : hov ? 3 : 5, force: sel || hov, chip: sel ? SEL_CHIP : { bg: "rgba(255,253,247,.94)", fg: shade(col, -38), line: col } });
}
function fillDraft() {   // the area being marked: its corners so far, or the box being dragged
  const box = drag && drag.kind === "fillbox" && drag.moved, w = mouse.w && mouse.over ? mouse.w : null;
  const pts = box ? [drag.w0, [drag.w1[0], drag.w0[1]], drag.w1, [drag.w0[0], drag.w1[1]]] : [...ui.fillPts, ...(w && ui.fillPts.length ? [w] : [])];
  if (pts.length < 2) return "";
  const col = PLACE_COLOR.fill; pathLine(pts); if (pts.length > 2) { cx.closePath(); cx.fillStyle = col + "33"; cx.fill(); }
  cx.lineJoin = "round"; cx.strokeStyle = "#fff"; cx.lineWidth = 4.5; cx.stroke(); cx.strokeStyle = col; cx.lineWidth = 2.2; cx.setLineDash([8, 5]); cx.stroke(); cx.setLineDash([]);
  if (!box) ui.fillPts.forEach(([x, z], i) => { const [a, b] = toS(x, z); cx.fillStyle = i ? "#fff" : col; cx.strokeStyle = i ? col : "#fff"; cx.lineWidth = 2; cx.beginPath(); cx.arc(a, b, i ? 4.5 : 6.5, 0, 7); cx.fill(); cx.stroke(); });
  const A = pts.length > 2 ? polyArea(pts) : 0, n = Math.max(1, Math.round(A / 100)), shut = !box && ui.fillPts.length > 2 && w && (() => { const [a, b] = toS(...ui.fillPts[0]); return Math.hypot(mouse.x - a, mouse.y - b) < 10; })();
  return A ? `<b>${Math.round(A).toLocaleString()} m²</b> · about ${n} tip spot${n > 1 ? "s" : ""}${shut ? "<br>click to close it" : !box && ui.fillPts.length > 2 ? "<br>double-click or Enter to finish" : ""}` : "";
}
function fillHint(forJob) {
  const n = ui.fillPts.length;
  return stepHint(`Fill site${forJob}${n ? ` · ${n} corner${n > 1 ? "s" : ""}` : ""}`, ["Drag a box, or click a corner", "click the other corners", "double-click the last one"], n ? 1 : 0, n ? "" : "Trucks tip over the whole area, a spot at a time, the far side first.")
    + hintButtons(n ? [["ffinish", "Finish", "Enter", "pri", n < 3], ["fback", "Undo corner", "Esc"]] : [["cancel", "Cancel", "Esc"]]);
}
function fillPress(w, px, py, dbl) {
  const n = ui.fillPts.length; if (dbl) { finishFill(); return; }
  if (n > 2) { const [a, b] = toS(...ui.fillPts[0]); if (Math.hypot(px - a, py - b) < 10) { finishFill(); return; } }   // back on the first corner: closed
  const last = ui.fillPts[n - 1]; if (last && Math.hypot(w[0] - last[0], w[1] - last[1]) < nearLast()) { if (n > 2) finishFill(); return; }
  if (!n) { drag = { kind: "fillbox", w0: w, w1: w, px, py, moved: false }; return; }
  ui.fillPts.push([w[0], w[1]]); setHint();
}
function finishFill() {
  if (!ui.fillPts.length) return;   // (the second click of a double click has finished it already)
  if (ui.fillPts.length < 3) { toast("A fill site needs three corners or more, or drag a box"); return; }
  const pts = ui.fillPts; ui.fillPts = []; setHint(); createFill(pts);
}
async function createFill(pts) {
  const job = ui.pick && ui.pick.field === "dump" ? ui.pick.job : 0, slot = job && (jobById(job) || {}).dump || 0;
  const r = await api("fill.set", { pts: pts.map((q) => [q[0], q[1]]) });
  if (!r.ok) { if (ui.tool === "fill" && pts.length > 2 && !ui.fillPts.length) { ui.fillPts = pts; setHint(); } return; }   // nothing is lost: try again
  offerUndo(`Fill site marked: ${r.spots} tip spot${r.spots > 1 ? "s" : ""}`, async () => { if (job) await api("job.set", { id: job, dump: slot }); await api("place.del", { id: r.id }); if (ui.sel && ui.sel.id === r.id) select(null); });
  if (job) { await finishPick(r.id); setTool("select"); return; }
  if (await fillJobGap("dump", r.id)) return;
  select({ type: "place", id: r.id }); setTool("select");
}
function fillCard(p) {
  const users = jobsAt(p), free = S.jobs.filter((j) => !users.includes(j)), f = p.fill || {}, n = (p.spots || []).length, nx = f.next >= 0 ? f.next + 1 : 0;
  let h = `<div class="card p3" data-key3="p${p.id}"><h4>${MARK3("fill")}<input value="${esc(p.name)}" data-pname="${p.id}" maxlength="40" aria-label="name of this fill site" title="Click to rename it"></h4>`;
  h += koWarn("place", p.id);
  h += `<div class="muted">Trucks back up to one spot after another and tip there, the far side first${S.groundKnown ? " and the lowest ground first" : ""}. <b style="color:${FILL_COL[2]}">Green</b>: the next one; <b style="color:${FILL_COL[1]}">brown</b>: it has its load.</div><div class="kv">`;
  h += `<span>Used by</span><span class="fx">${users.map((j) => `<a href="#" data-gojob="${j.id}">${esc(j.name)}</a>`).join(", ") || "<span class='muted'>no job</span>"}${!users.length && free.length ? `<select data-use3="1" aria-label="Use it in a job"><option value="0">use it in…</option>${free.map((j) => `<option value="${j.id}">${esc(j.name)}${j.dump && placeById(j.dump) ? ` (instead of ${esc(placeById(j.dump).name)})` : ""}</option>`).join("")}</select>` : ""}</span>`;
  h += `<span>Spots</span><span>${f.tipped ?? 0} of ${n} tipped · ${f.loads ?? 0} load${f.loads === 1 ? "" : "s"}${nx ? ` · next: ${nx}` : ""}${(f.busy || []).length ? ` · ${f.busy.map((b) => `${esc(nice(b.truck))} at ${b.i + 1}`).join(", ")}` : ""}</span>`;
  h += `<span>Apart</span><span class="field"><input type="number" min="4" max="40" step="1" value="${p.step}" data-fspace="${p.id}" style="width:62px" aria-label="metres between spots"> <span class="muted">m between spots</span></span>`;
  h += `<span>Fill to</span><span class="field"><input type="number" step="0.1" placeholder="once" value="${p.target ?? ""}" data-ftarget="${p.id}" style="width:84px" aria-label="height to fill to"> <span class="muted">m height; empty: one load on each spot${p.target != null && !S.groundKnown ? " (the ground is not known yet: one load each)" : ""}</span></span>`;
  h += `<span>Trucks face</span><span class="fx"><input type="number" step="5" value="${p.h.toFixed(0)}" data-ph="${p.id}" style="width:62px" aria-label="the way trucks face, degrees">° <span class="muted">${facing(p.h)}${p.autoH ? ", towards the load spot" : ""}</span>${p.autoH ? "" : `<button class="btn sm" data-fauto="${p.id}" title="Face the load spot of the job that uses it">Auto</button>`}</span>`;
  h += `<span>Area</span><span>${Math.round(polyArea(p.pts || [])).toLocaleString()} m² · x ${p.x.toFixed(0)} · z ${p.z.toFixed(0)}</span></div>`;
  if (f.full) h += `<div class="need"><b>${esc(f.full)}</b>Trucks that come with a load wait. Mark more area, set a higher target, or start it over.</div>`;
  h += `<div class="muted">Drag it on the map to move it, drag its round handle to turn the way trucks face. Changing the area or the spacing lays the spots again (what was tipped stays tipped).</div><div class="btns"><button class="btn sm" data-center="1">Show on the map</button><button class="btn sm" data-freset="${p.id}">Start over</button><button class="btn danger sm" data-del="1">Delete</button></div></div>`;
  return h;
}
// ---- keep-out zones: areas no machine the board drives (nor Steady Loader's loader) goes into. Drawn like a fill site: drag a
// box or click the corners, double-click or Enter to finish, Esc to cancel. Its card: name, on/off, its corners dragged on the map
const KO_COL = "#c62828";
ui.koPts = [];
const keepOuts = () => S.keepOuts || [];
const koById = (id) => keepOuts().find((k) => k.id === id);
const koShown = (k) => layers.keepout !== false || ui.tool === "keepout" || (ui.sel && ui.sel.type === "keepout" && ui.sel.id === k.id);
let koPat = null;
function koPattern() {   // red diagonal hatching, the same on screen whatever the zoom
  if (koPat) return koPat; const c = document.createElement("canvas"); c.width = c.height = 10; const g = c.getContext("2d");
  g.strokeStyle = KO_COL; g.lineWidth = 1.6; g.beginPath(); for (const o of [-10, 0, 10]) { g.moveTo(o, 10); g.lineTo(o + 10, 0); } g.stroke();
  return (koPat = cx.createPattern(c, "repeat"));
}
function koMid(a) { let x = 0, z = 0; for (const q of a) { x += q[0]; z += q[1]; } return [x / a.length, z / a.length]; }
function drawKeepOuts() {
  for (const k of keepOuts()) {
    const a = k.pts || []; if (a.length < 3 || !koShown(k)) continue;
    const sel = ui.sel && ui.sel.type === "keepout" && ui.sel.id === k.id, hov = ui.hover && ui.hover.type === "keepout" && ui.hover.id === k.id, on = k.on !== false;
    pathLine(a); cx.closePath(); cx.fillStyle = KO_COL + (on ? (sel ? "30" : "1c") : "0c"); cx.fill();
    cx.save(); cx.globalAlpha = on ? (sel || hov ? .75 : .5) : .2; cx.fillStyle = koPattern(); cx.fill(); cx.restore();
    cx.lineJoin = "round"; cx.strokeStyle = "rgba(255,252,243,.85)"; cx.lineWidth = sel ? 5 : 3.5; if (!on) cx.setLineDash([7, 6]); cx.stroke();
    cx.strokeStyle = sel ? "#2f6fb3" : on ? KO_COL : KO_COL + "99"; cx.lineWidth = sel ? 2.4 : 1.8; cx.stroke(); cx.setLineDash([]);
    if (sel && iManage()) a.forEach(([x, z]) => { const [sx, sy] = toS(x, z); cx.fillStyle = "#fff"; cx.strokeStyle = KO_COL; cx.lineWidth = 2; cx.beginPath(); cx.arc(sx, sy, 5, 0, 7); cx.fill(); cx.stroke(); });
    const [mx, mz] = koMid(a), [sx, sy] = toS(mx, mz);
    mapLabels.push({ k: "ko" + k.id, t: k.name + (on ? "" : " · off"), s: k.name, brief: view.s < .6 && !sel && !hov, box: [sx, sy, 6, 6], pr: sel ? 1 : hov ? 3 : 4, force: sel || hov, chip: sel ? SEL_CHIP : { bg: "rgba(255,253,247,.94)", fg: "#8e1c1c", line: KO_COL } });
  }
}
function koHit(px, py, corners) {   // corners: only the selected zone's points; else anywhere inside a zone
  if (corners) { const k = ui.sel && ui.sel.type === "keepout" && koById(ui.sel.id); if (k) for (let i = 0; i < k.pts.length; i++) { const [sx, sy] = toS(...k.pts[i]); if (Math.hypot(px - sx, py - sy) < 9) return { type: "keepout", id: k.id, part: "pt", i }; } return null; }
  const w = toW(px, py); for (const k of keepOuts()) if (koShown(k) && (k.pts || []).length > 2 && inPoly(k.pts, w)) return { type: "keepout", id: k.id, part: "body" };
  return null;
}
function koDraft() {   // the zone being drawn: its corners so far, or the box being dragged
  const box = drag && drag.kind === "kobox" && drag.moved, w = mouse.w && mouse.over ? mouse.w : null;
  const pts = box ? [drag.w0, [drag.w1[0], drag.w0[1]], drag.w1, [drag.w0[0], drag.w1[1]]] : [...ui.koPts, ...(w && ui.koPts.length ? [w] : [])];
  if (pts.length < 2) return "";
  pathLine(pts); if (pts.length > 2) { cx.closePath(); cx.fillStyle = KO_COL + "26"; cx.fill(); cx.save(); cx.globalAlpha = .5; cx.fillStyle = koPattern(); cx.fill(); cx.restore(); }
  cx.lineJoin = "round"; cx.strokeStyle = "#fff"; cx.lineWidth = 4.5; cx.stroke(); cx.strokeStyle = KO_COL; cx.lineWidth = 2.2; cx.setLineDash([8, 5]); cx.stroke(); cx.setLineDash([]);
  if (!box) ui.koPts.forEach(([x, z], i) => { const [a, b] = toS(x, z); cx.fillStyle = i ? "#fff" : KO_COL; cx.strokeStyle = i ? KO_COL : "#fff"; cx.lineWidth = 2; cx.beginPath(); cx.arc(a, b, i ? 4.5 : 6.5, 0, 7); cx.fill(); cx.stroke(); });
  const A = pts.length > 2 ? polyArea(pts) : 0, shut = !box && ui.koPts.length > 2 && w && (() => { const [a, b] = toS(...ui.koPts[0]); return Math.hypot(mouse.x - a, mouse.y - b) < 10; })();
  return A ? `<b>${Math.round(A).toLocaleString()} m²</b> kept out${shut ? "<br>click to close it" : !box && ui.koPts.length > 2 ? "<br>double-click or Enter to finish" : ""}` : "";
}
function koHint() {
  const n = ui.koPts.length;
  return stepHint(`Keep-out zone${n ? ` · ${n} corner${n > 1 ? "s" : ""}` : ""}`, ["Drag a box, or click a corner", "click the other corners", "double-click the last one"], n ? 1 : 0, n ? "" : "No machine the board drives goes in: trucks, rollers, graders, dozers and Steady Loader's loader.")
    + hintButtons(n ? [["kfinish", "Finish", "Enter", "pri", n < 3], ["cancel", "Cancel", "Esc"]] : [["cancel", "Cancel", "Esc"]]);
}
Object.assign(HINT3, { kfinish: () => koFinish() });
function koPress(w, px, py, dbl) {
  const n = ui.koPts.length; if (dbl) { koFinish(); return; }
  if (n > 2) { const [a, b] = toS(...ui.koPts[0]); if (Math.hypot(px - a, py - b) < 10) { koFinish(); r)FBPAGE",
    R"FBPAGE(eturn; } }   // back on the first corner: closed
  const last = ui.koPts[n - 1]; if (last && Math.hypot(w[0] - last[0], w[1] - last[1]) < nearLast()) { if (n > 2) koFinish(); return; }
  if (!n) { drag = { kind: "kobox", w0: w, w1: w, px, py, moved: false }; return; }
  ui.koPts.push([w[0], w[1]]); setHint();
}
function koFinish() {
  if (!ui.koPts.length) return;   // (the second click of a double click has finished it already)
  if (ui.koPts.length < 3) { toast("A keep-out zone needs three corners or more, or drag a box"); return; }
  const pts = ui.koPts; ui.koPts = []; setHint(); koCreate(pts);
}
async function koCreate(pts, name) {
  const r = await api("keepout.set", { pts: pts.map((q) => [q[0], q[1]]), ...(name ? { name } : {}) });
  if (!r.ok) { if (ui.tool === "keepout" && pts.length > 2 && !ui.koPts.length) { ui.koPts = pts; setHint(); } return; }   // nothing is lost: try again
  offerUndo(`Keep-out zone marked: ${Math.round(polyArea(pts)).toLocaleString()} m²`, async () => { await api("keepout.del", { id: r.id }); if (ui.sel && ui.sel.type === "keepout" && ui.sel.id === r.id) select(null); });
  select({ type: "keepout", id: r.id }); setTool("select");
}
function koSquare(w, half = 10) { koCreate([[w[0] - half, w[1] - half], [w[0] + half, w[1] - half], [w[0] + half, w[1] + half], [w[0] - half, w[1] + half]]); }
async function deleteKeepOut(id) {
  const k = koById(id); if (!k) return;
  const keep = { name: k.name, on: k.on !== false, pts: k.pts.map((q) => [q[0], q[1]]) };
  if (!(await api("keepout.del", { id }))?.ok) return;
  if (ui.sel && ui.sel.type === "keepout" && ui.sel.id === id) select(null);
  offerUndo(`${k.name} deleted`, async () => { const r = await api("keepout.set", keep); if (r.ok) { select({ type: "keepout", id: r.id }); toast(`${k.name} is back`); } });
}
// a warning on a place's or a road's card: it lies in a keep-out zone
function koWarn(kind, id) {
  const zs = keepOuts().filter((k) => k.on !== false && (k[kind === "place" ? "places" : "roads"] || []).includes(id)); if (!zs.length) return "";
  const names = zs.map((k) => esc(k.name)).join(", ");
  return `<div class="need" data-k="kow"><b>&#x26A0; ${kind === "place" ? "In or right by" : "Crosses or runs right by"} keep-out zone ${names}</b>${kind === "place" ? `No truck gets to a place in a zone or within ${S.keepMargin || 4.5} m of it: move it further off, or turn the zone off.` : "That stretch is not driven: trucks find another way, or none."}</div>`;
}
function koRow(k) {
  const warn = (k.places || []).length + (k.roads || []).length;
  return `<div class="row p3" tabindex="0" data-ko="${k.id}" title="Show it on the map"><span class="dot" style="background:${KO_COL}"></span><div class="grow"><div class="nm">${esc(k.name)}</div><div class="sub">${k.on === false ? "off" : "on: kept out"}${warn ? ` · <span class="pil wait">${warn} in it</span>` : ""}</div></div><div class="right">${Math.round(polyArea(k.pts || [])).toLocaleString()} m²</div></div>`;
}
function koCard(k) {
  const on = k.on !== false, mine = iManage();
  let h = `<div class="card p3" data-key3="ko${k.id}"><h4><span class="dot" style="background:${KO_COL}"></span><input value="${esc(k.name)}" data-koname="${k.id}" maxlength="40" aria-label="name of this keep-out zone" title="Click to rename it" ${mine ? "" : "disabled"}></h4>`;
  const mg = S.keepMargin || 4.5;
  h += `<div class="muted">No machine the board drives goes in here: trucks plan round it, rollers, graders and dozers do not work in it, Steady Loader's loader keeps out of it. Trucks also keep ${mg} m away from its edge (room for their body and a metre more), so a place or a road within ${mg} m of it cannot be used while it is on: those are listed below.</div><div class="kv">`;
  h += `<span>Kept out</span><span class="field"><label><input type="checkbox" data-koon="${k.id}" ${on ? "checked" : ""} ${mine ? "" : "disabled"}> ${on ? "on" : "off: machines may go in"}</label></span>`;
  h += `<span>Area</span><span>${Math.round(polyArea(k.pts || [])).toLocaleString()} m² · ${(k.pts || []).length} corners</span></div>`;
  const ps = (k.places || []).map(placeById).filter(Boolean), rs = (k.roads || []).map(roadById).filter(Boolean);
  if (on && !ps.length && !rs.length) h += `<div class="muted">No place or road is in it or within ${mg} m of it.</div>`;
  for (const p of ps) h += `<div class="need"><b>${esc(p.name)} is in this zone or within ${mg} m of it</b>${on ? "Trucks cannot get to it while the zone is on." : "The zone is off: nothing is kept out."}</div>`;
  for (const r of rs) h += `<div class="need"><b>${esc(r.label)} crosses this zone or runs within ${mg} m of it</b>${on ? "That stretch is not used: trucks find another way." : "The zone is off: nothing is kept out."}</div>`;
  h += `<div class="muted">${mine ? "Drag its corners on the map to reshape it; right-click a corner to take it away, an edge to add one." : ""}</div><div class="btns"><button class="btn sm" data-koshow="${k.id}">Show on the map</button>${mine ? `<button class="btn danger sm" data-del="1">Delete</button>` : ""}</div></div>`;
  return h;
}
function koShow(k) {
  const xs = k.pts.map((q) => q[0]), zs = k.pts.map((q) => q[1]), x0 = Math.min(...xs), x1 = Math.max(...xs), z0 = Math.min(...zs), z1 = Math.max(...zs);
  centerOn((x0 + x1) / 2, (z0 + z1) / 2); view.s = Math.max(.15, Math.min(Math.max(view.s, 2.5), 6, W * .55 / Math.max(10, x1 - x0), H * .65 / Math.max(10, z1 - z0)));
}
function bindKeepOuts(P) {
  P.querySelectorAll("[data-ko]").forEach((el) => (el.onclick = () => { const k = koById(+el.dataset.ko); if (!k) return; select({ type: "keepout", id: k.id }); koShow(k); }));
  P.querySelectorAll("[data-koshow]").forEach((el) => (el.onclick = () => { const k = koById(+el.dataset.koshow); if (k) koShow(k); }));
  P.querySelectorAll("[data-koname]").forEach((el) => (el.onchange = () => el.value.trim() && api("keepout.set", { id: +el.dataset.koname, name: el.value.trim() })));
  P.querySelectorAll("[data-koon]").forEach((el) => (el.onchange = () => api("keepout.set", { id: +el.dataset.koon, on: el.checked })));
}
// its corners: dragged (drag kind "kopt"), and from the right-click menu taken away or added on an edge
function koMovePt(d) { const k = koById(d.id); if (k) { d.moved = true; k.pts[d.i] = [mouse.w[0], mouse.w[1]]; markDirty(); } }
async function koDropPt(d) { const k = koById(d.id); if (k && d.moved) await api("keepout.set", { id: k.id, pts: k.pts }); }
function koMenuItems(k, w, px, py) {
  const items = [{ head: k.name }], c = koHit(px, py, true), mine = iManage();
  items.push({ text: "Open it", fn: () => select({ type: "keepout", id: k.id }) });
  if (mine) items.push({ text: k.on === false ? "Turn it on" : "Turn it off", fn: () => api("keepout.set", { id: k.id, on: k.on === false }) });
  if (mine && c && c.id === k.id && k.pts.length > 3) items.push({ text: "Take this corner away", fn: () => api("keepout.set", { id: k.id, pts: k.pts.filter((_, i) => i !== c.i) }) });
  else if (mine && ui.sel && ui.sel.type === "keepout" && ui.sel.id === k.id) {   // a corner on the nearest edge
    let bi = 0, bd = 1e9; for (let i = 0; i < k.pts.length; i++) { const d = segDistPx(px, py, k.pts[i], k.pts[(i + 1) % k.pts.length]); if (d < bd) { bd = d; bi = i; } }
    if (bd < 14) items.push({ text: "Add a corner here", fn: () => { const p = k.pts.slice(); p.splice(bi + 1, 0, [w[0], w[1]]); api("keepout.set", { id: k.id, pts: p }); } });
  }
  if (mine) items.push({ text: "Delete", fn: () => deleteKeepOut(k.id) });
  return items;
}
function select(hit) {   // its card opens in the Inspector, under whichever list is open; the list marks it, and brings its row into sight
  const was = inspKey(); ui.sel = hit ? { type: hit.type, id: hit.id } : null;
  if (ui.split != null && !(hit && hit.type === "road" && hit.id === ui.split)) { ui.split = null; setHint(); }   // splitting is of the road that is open
  if (hit && hit.type === "machine" && was !== inspKey()) ui.lab = null;
  if (hit && GROUP_OF[hit.type] && was !== inspKey()) { const g = GROUP_OF[hit.type]; if (treeFolds[ui.ws + g] === undefined) treeFolds[ui.ws + g] = true; }   // its group opens, unless it was folded on purpose
  if (hit && hit.type === "job" && treeFolds[ui.ws + "jobs"] === undefined) treeFolds[ui.ws + "jobs"] = true;
  if (narrow.matches) sheet(hit ? "insp" : "");
  renderSide(true); markDirty();
  const row = hit && $("pane").querySelector(hit.type === "machine" ? `[data-m="${CSS.escape(hit.id)}"]` : hit.type === "place" ? `[data-p="${hit.id}"]` : hit.type === "road" ? `[data-r="${hit.id}"]` : hit.type === "keepout" ? `[data-ko="${hit.id}"]` : hit.type === "job" ? `[data-tjob="${hit.id}"]` : hit.type === "site" ? `[data-s="${hit.id}"]` : `[data-s="${hit.id}"]`);
  if (row) row.scrollIntoView({ block: "nearest" });
}
function centerOn(x, z) { glideTo(x, z, view.s < 1.5 ? 2.5 : view.s); }
const STAKED = "Staked in the game: move its grade sticks there";
// the grade stick groups, in the game's order (its colour key steps through them)
const STICK_COLOURS = ["Red", "Blue", "Yellow", "Green", "Black", "Purple", "Pink", "Cyan"];
// deleting asks nothing and offers Undo, except when a running job would stop for it
async function deleteItem(s) {
  if (!s) return;
  const gone = () => { if (ui.sel && ui.sel.type === s.type && ui.sel.id === s.id) select(null); };
  if (s.type === "site") { await deleteSite(s.id); return; }
  if (s.type === "keepout") { await deleteKeepOut(s.id); return; }
  if (s.type === "place") {
    const p = placeById(s.id); if (!p) return;
    const links = []; for (const j of S.jobs) for (const f of ["dig", "load", "dump"]) if (j[f] === p.id) links.push({ id: j.id, name: j.name, f, ran: j.active });
    const ran = links.filter((l) => l.ran); if (ran.length && !confirm(`${ran.map((l) => l.name).join(", ")} is using ${p.name} and stops without it. Delete it?`)) return;
    const keep = { kind: p.kind, name: p.name, x: p.x, z: p.z, h: p.h, ...(p.grade != null ? { grade: p.grade } : {}), ...(p.kind === "fill" ? { pts: p.pts, step: p.step, target: p.target, h: p.autoH ? null : p.h } : {}), ...(p.entry ? { entry: p.entry, entryRev: p.entryRev } : {}), ...(p.exit ? { exit: p.exit, exitRev: p.exitRev } : {}), ...(p.waits ? { waits: p.waits } : {}) };
    if (!(await api("place.del", { id: p.id })).ok) return;
    gone();
    offerUndo(`${p.name} deleted${links.length ? ": " + links.map((l) => l.name).join(", ") + (links.length > 1 ? " need" : " needs") + " another" : ""}`, async () => {
      const r = await api("place.set", keep); if (!r.ok) return;
      let back = 0; for (const l of links) { const j = jobById(l.id); if (j && !j[l.f] && (await api("job.set", { id: l.id, [l.f]: r.id })).ok) back++; }   // (a job given another place meanwhile keeps that one)
      select({ type: "place", id: r.id }); toast(`${p.name} is back${back ? ` on ${links.map((l) => l.name).join(", ")}` : ""}${ran.length && back ? ". Press Start when you are ready" : ""}`);
    });
  } else if (s.type === "road") {
    const r = roadById(s.id); if (!r) return; if (isStaked(r)) { toast(STAKED); return; }
    const keep = { name: r.name, oneLane: r.oneLane, exact: !!r.exact, pts: r.pts.map((q) => [q[0], q[1]]), ...(r.from != null ? { from: r.from } : {}) }, label = r.label;
    if (!(await api("road.del", { id: r.id })).ok) return;
    gone(); offerUndo(`${label} deleted`, async () => { const q = await api("road.set", keep); if (q.ok) { select({ type: "road", id: q.id }); toast(`${label} is back`); } });
  }
}
const deleteSelected = () => deleteItem(ui.sel);

// sending a machine somewhere
const canGo = (m) => !!(m && m.drivable);
const whyNot = (m) => ((m && m.whyNot) || "the board does not know this machine's controls yet").replace(/\.$/, "");
const movable = (m) => !!m && m.kind !== "person" && !isSell(m);
async function sendTo(name, to) {
  const m = machine(name); if (!m) return { ok: false };
  if (!canGo(m)) { toast(`${nice(name)} can't be sent: ${whyNot(m)}`, true); return { ok: false }; }
  const r = await api("machine.goto", { name, ...to });
  if (r.ok) { select({ type: "machine", id: name }); toast(S.seated === name ? `${nice(name)} sets off once you get out` : `${nice(name)} is on its way`); }
  return r;
}
function startSend(name) {
  const sel = ui.sel && ui.sel.type === "machine" ? machine(ui.sel.id) : null, m = name ? machine(name) : movable(sel) ? sel : null;
  if (m && !canGo(m)) { toast(`${nice(m.name)} can't be sent: ${whyNot(m)}`, true); return; }
  const can = S.machines.filter(canGo), b = toolRect("send");
  if (!m && can.length !== 1) { pickSender(b.left, b.bottom + 8, (q) => startSend(q.name)); return; }
  setTool("select"); ui.sendWho = (m || can[0]).name; setTool("send");
}
function pickSender(x, y, then, to) {
  const far = (m) => (to ? Math.hypot(m.x - to[0], m.z - to[1]) : 0), can = S.machines.filter(canGo).sort((a, b) => far(a) - far(b) || a.name.localeCompare(b.name));
  if (!can.length) { toast("The board can't drive any machine on this site yet", true); return; }
  openMenu(x, y, [{ head: "Send which machine?" }, ...can.map((m) => ({ html: `<span class="dot" style="background:${hueOf(m)}"></span>${esc(nice(m.name))}<span class="r">${to ? Math.round(far(m)) + " m away" : jobOfTruck(m.name) ? esc(jobOfTruck(m.name).name) : ""}</span>`, fn: () => then(m) }))]);
}
// where to stand at the sell site: the dump spot beside it when there is one, else 15 m short of the hopper, facing it
function sellSpot(m) {
  const f = S.machines.find(isSell); if (!f) return null;
  const near = S.places.filter((p) => p.kind === "dump").map((p) => [Math.hypot(p.x - f.x, p.z - f.z), p]).sort((a, b) => a[0] - b[0])[0];
  if (near && near[0] < 30) return { place: near[1].id, x: near[1].x, z: near[1].z };
  let from = [m.x, m.z], bd = 70;
  for (const r of allRoads()) for (const q of r.pts) { const d = Math.hypot(q[0] - f.x, q[1] - f.z); if (d < bd && d > 8) { bd = d; from = q; } }
  const a0 = Math.atan2(from[0] - f.x, from[1] - f.z); let best = null;
  const at = (x, z) => { const i = groundIdx(x, z); return i < 0 ? null : [ground.H[i], ground.D[i]]; }, g0 = at(f.x, f.z);
  for (let k = 0; k < 24; k++) {
    const n = Math.ceil(k / 2), a = a0 + (k % 2 ? 1 : -1) * n * 15 * DEG, x = f.x + Math.sin(a) * 15, z = f.z + Math.cos(a) * 15; let c = n;
    const g = at(x, z), g2 = at(f.x + Math.sin(a) * 24, f.z + Math.cos(a) * 24); if (g && g0) c += Math.abs(g[0] - g0[0]) * 4 + (g[1] ? 50 : 0) + (g2 ? Math.abs(g2[0] - g[0]) * 3 : 30);
    if (ground.trees) for (let i = 0; i < ground.trees.length; i += 2) if (Math.hypot(ground.trees[i] - x, ground.trees[i + 1] - z) < 4) { c += 50; break; }
    for (const o of S.machines) if (o !== f && o !== m && Math.hypot(o.x - x, o.z - z) < 8) c += 30;
    if (!best || c < best.c) best = { c, x, z, h: headingFrom(f.x - x, f.z - z) };
  }
  return { x: best.x, z: best.z, h: best.h };
}
function sendSell(m) { const t = sellSpot(m); return t ? s)FBPAGE",
    R"FBPAGE(endTo(m.name, t) : null; }
function sendMenu(x, y, m) {
  const far = (p) => Math.hypot(p.x - m.x, p.z - m.z), km = (d) => `<span class="r">${d < 1000 ? Math.round(d) + " m" : (d / 1000).toFixed(1) + " km"}</span>`, f = S.machines.find(isSell);
  const items = [{ head: `Send ${nice(m.name)} to` }, { html: '&#x2691; A point on the map…<span class="r">G</span>', fn: () => startSend(m.name) }];
  if (f) items.push({ html: `<span class="dot" style="background:#1d7a46"></span>Sell site${km(far(f))}`, fn: () => sendSell(m) });
  for (const p of [...S.places].sort((a, b) => far(a) - far(b))) items.push({ html: `<span class="dot" style="background:${PLACE_COLOR[p.kind]}"></span>${esc(p.name)}${km(far(p))}`, fn: () => sendTo(m.name, { place: p.id, x: p.x, z: p.z }) });
  openMenu(x, y, items);
}
let stopAt = -1e9, stopRun = 0;   // when STOP ALL was last pressed
async function stopAll() {
  const run = ++stopRun, n = S.machines.filter((m) => m.run && m.run.driving).length, jobs = S.jobs.filter((j) => j.active).length, many = (k, w) => (k ? `${k} ${w}${k === 1 ? "" : "s"}` : "");
  const look = (cls, text) => { if (run === stopRun) { $("stopall").className = cls; $("stopText").textContent = text; } };
  stopAt = performance.now(); look("busy", "STOPPING…");
  let r = null;
  for (let i = 0; i < 2 && !r; i++) {   // no answer: once more at once, never later
    const c = new AbortController(), give = setTimeout(() => c.abort(), 3000);
    try { r = await (await fetch("/api/cmd", { method: "POST", headers: { "Content-Type": "application/json", "X-Fleet-Board": "1" }, body: JSON.stringify({ op: "stopall" }), signal: c.signal })).json(); } catch (e) {} finally { clearTimeout(give); }
  }
  if (run !== stopRun) return;   // pressed again meanwhile: that press answers
  needFull = true; poll();
  if (r && r.ok) {
    stopAt = performance.now(); look(S.host ? "done" : "", S.host ? "STOPPED" : "STOP ALL");
    toast(!S.host ? "Sent. But you are a guest: only the host's game drives machines" : n || jobs ? `Everything stopped: ${[many(jobs, "job"), many(n, "machine")].filter(Boolean).join(", ")}` : connected ? "Everything stopped. Nothing was driving" : "Everything stopped", false, { key: "stop", ok: S.host, ms: 5000 });
  } else {
    look("fail", "NOT STOPPED");
    toast(r ? "STOP ALL did not work: " + (r.error || "the game refused it") : "STOP ALL did not reach the game. Machines may still be driving", true, { key: "stop", ms: 0, act: { text: "Try again", fn: stopAll } });
  }
  setTimeout(() => look("", "STOP ALL"), r && r.ok ? 2500 : 6000);
}
$("stopall").onclick = stopAll;
document.querySelectorAll(".tool[data-tool]").forEach((b) => (b.onclick = () => (b.dataset.tool === "send" ? startSend() : setTool(b.dataset.tool))));
// Places: the six place tools under one button. Their keys work without it (D L U I P A)
function placeMenu(on) { const m = $("placeMenu"); if (on === undefined) on = !m.classList.contains("show"); m.classList.toggle("show", on); $("placesBtn").setAttribute("aria-expanded", on); if (on) (m.querySelector(".tool.on") || m.querySelector(".tool")).focus({ preventScroll: true }); }
$("placesBtn").onclick = (e) => { e.stopPropagation(); placeMenu(); };
$("placeMenu").onkeydown = (e) => {
  const b = [...$("placeMenu").querySelectorAll(".tool")], i = b.indexOf(document.activeElement), d = { ArrowDown: 1, ArrowUp: -1 }[e.key];
  if (d) { e.preventDefault(); b[(i + d + b.length) % b.length].focus(); } else if (e.key === "Escape") { e.stopPropagation(); placeMenu(false); $("placesBtn").focus(); }
};
document.addEventListener("pointerdown", (e) => { if (!e.target.closest("#placeGrp")) placeMenu(false); if (!e.target.closest("#tools, #toolsBtn")) toolsSheet(false); }, true);
// a phone: the tools in a sheet from the bottom, with their names
function toolsSheet(on) { const t = $("tools"); if (on === undefined) on = !t.classList.contains("sheet"); t.classList.toggle("sheet", on); $("toolsBtn").setAttribute("aria-expanded", on); }
$("toolsBtn").onclick = () => toolsSheet();
const toolRect = (t) => { const b = [...document.querySelectorAll(`[data-tool="${t}"]`)].find((q) => q.getBoundingClientRect().width), r = b && b.getBoundingClientRect(); return r && r.width ? r : $(narrow.matches ? "toolsBtn" : "placesBtn").getBoundingClientRect(); };
function toggleFollow() { ui.follow = !ui.follow; $("bFollow").classList.toggle("on", ui.follow); if (ui.follow && !(ui.sel && ui.sel.type === "machine")) toast("Select a machine to follow"); markDirty(150); }
function toggleTrails() { ui.trails = !ui.trails; localStorage.fbTrails = ui.trails ? "1" : "0"; $("bTrails").classList.toggle("on", ui.trails); if (ui.trails) pollTrails(); markDirty(); }
function toggleLabels() { ui.labels = !ui.labels; localStorage.fbLabels = ui.labels ? "1" : "0"; $("bLabels").classList.toggle("on", ui.labels); markDirty(); renderSettings(true); }
$("bFollow").onclick = toggleFollow; $("bTrails").onclick = toggleTrails; $("bTrails").classList.toggle("on", ui.trails); $("bLabels").onclick = toggleLabels; $("bLabels").classList.toggle("on", ui.labels);
$("zin").onclick = () => zoomAt(W / 2, H / 2, 1.3); $("zout").onclick = () => zoomAt(W / 2, H / 2, 1 / 1.3); $("zfit").onclick = fit;
$("bFollow").addEventListener("pointerenter", () => { const m = ui.sel && ui.sel.type === "machine" && machine(ui.sel.id); $("bFollow").title = m ? `${ui.follow ? "Stop following" : "Follow"} ${nice(m.name)} (F)` : "Follow: select a machine first (F)"; });
$("helpBtn").onclick = openHelp;
// ---- the workspaces: Plan (draw the site), Run (the jobs and the fleet), Settings. Keys 1, 2, 3 (4 still opens Settings)
function setWs(w, quiet) {
  if (!/^(plan|run|settings)$/.test(w)) w = "run";
  const was = ui.ws; ui.ws = w; if (w !== "settings") localStorage.fbWs = w;
  $("app").dataset.ws = w; document.querySelectorAll("#ws [data-ws]").forEach((b) => b.setAttribute("aria-selected", b.dataset.ws === w));
  if (w === "settings") { if (ui.tool !== "select") setTool("select"); setFind = $("setFind").value = ""; setDrawn = ""; renderSettings(true); }
  else if (was === "settings") requestAnimationFrame(resize);
  if (w === "plan" && ui.sel && ui.sel.type === "job" && !quiet) {}   // (a job stays open: its places are drawn in Plan)
  placeMenu(false); toolsSheet(false); renderSide(true); setHint(); markDirty();
}
document.querySelectorAll("#ws [data-ws]").forEach((b) => (b.onclick = () => setWs(b.dataset.ws)));
// the old tab names, as the rest of the page still says them
function setTab(t) { if (t === "settings") setWs("settings"); else if (t === "places") setWs("plan"); else { if (ui.ws === "settings") setWs("run"); else renderSide(true); } }
// ---- the dock under the map: the haul line, or the log
function setDock(tab, shut) {
  if (tab) { ui.dock = tab; localStorage.fbDock = tab; }
  if (shut !== undefined) { ui.dockShut = shut; localStorage.fbDockShut = shut ? "1" : "0"; }
  const d = $("dock"); d.dataset.tab = ui.dock; d.classList.toggle("shut", ui.dockShut); d.classList.toggle("open", !ui.dockShut);
  d.querySelectorAll("[data-dock]").forEach((b) => b.setAttribute("aria-selected", b.dataset.dock === ui.dock));
  $("logArrow").setAttribute("aria-expanded", !ui.dockShut); $("logArrow").setAttribute("aria-label", ui.dockShut ? "Open the bottom panel" : "Fold the bottom panel");
  ui.logOpen = ui.dock === "log" && !ui.dockShut; renderLog(true); renderHaul(); requestAnimationFrame(resize);
}
$("dock").querySelectorAll("[data-dock]").forEach((b) => (b.onclick = () => setDock(b.dataset.dock, ui.dock === b.dataset.dock && !ui.dockShut && narrow.matches ? true : false)));
$("logArrow").onclick = () => setDock(null, !ui.dockShut);
$("logLast").onclick = () => setDock("log", false);
$("logFilter").onclick = (e) => { const f = e.target.closest("[data-lf]"); if (f) setLogFilter(f.dataset.lf); };
// ---- light or dark: the button flips it and keeps the choice; Settings can put it back to the computer's
$("themeBtn").onclick = () => { setTheme(document.documentElement.dataset.theme === "dark" ? "light" : "dark"); themeChanged(); };
function themeChanged() { readPalette(); renderSettings(true); markDirty(); $("themeBtn").title = `${document.documentElement.dataset.theme === "dark" ? "Dark" : "Light"} now: click for ${document.documentElement.dataset.theme === "dark" ? "light" : "dark"}`; }
themeDark.addEventListener("change", () => themeChanged());
// ---- undo, in the application bar as well as on its toast
$("undoBtn").onclick = () => { if (undo3) runUndo(undo3); };
setInterval(() => { const b = $("undoBtn"), on = !!undo3; if (b.disabled === on) { b.disabled = !on; b.title = on ? `Undo: ${undo3.text || "the last change"} (Ctrl+Z)` : "Nothing to undo"; } }, 300);
// ---- the commands in the Run tools that are not map tools
const CMD = {
  newjob: () => newJob(),
  grade: () => worksNew(""), feed: () => worksNew("feed"), clear: () => worksNew("clear"), roll: () => newRoll(),
  startall: async () => {
    let n = 0; for (const j of S.jobs) { if (j.active && j.paused) { if ((await api("job.resume", { id: j.id })).ok) n++; } else if (!j.active && placeById(j.load) && placeById(j.dump) && (j.trucks.length || j.loader)) { if ((await api("job.start", { id: j.id })).ok) n++; } }
    toast(n ? `Started ${n} job${n === 1 ? "" : "s"}` : S.jobs.length ? "No job is ready to start: each needs a load spot, a dump spot and trucks" : "No haul job yet. Make one with Haul job");
  },
  pauseall: async () => { let n = 0; for (const j of S.jobs) if (j.active && !j.paused && (await api("job.pause", { id: j.id })).ok) n++; toast(n ? `Paused ${n} job${n === 1 ? "" : "s"}` : "No job is running"); },
};
$("tools").addEventListener("click", (e) => { const b = e.target.closest("[data-cmd]"); if (!b || !CMD[b.dataset.cmd]) return; if (!fleetMine()) { toast("Only someone who manages the board can do that", true); return; } toolsSheet(false); CMD[b.dataset.cmd](); });
$("planSave").addEventListener("click", () => { $("planSave").href = "/api/plan" + (team.token ? "?t=" + encodeURIComponent(team.token) : ""); toast("Saving a copy of the plan: fleet_plan.json"); });
$("tools").querySelectorAll("label[role=button]").forEach((el) => (el.onkeydown = (e) => { if (e.key === "Enter" || e.key === " ") { e.preventDefault(); el.click(); } }));
// a dozer job of road works: grading, feeding a dig face or clearing trees. It opens under Road works in the inspector
async function worksNew(kind) {
  const W = S.works || {}, d = S.machines.find((m) => m.kind === "dozer"), dig = S.places.find((p) => p.kind === "dig");
  if (!d) { toast("No dozer on this site: road works need one", true); return; }
  if (kind === "feed" && !dig) { toast("Feeding a face needs a dig place first: put one with Dig (D)", true); return; }
  const treed = kind === "clear" ? (W.roads || []).filter((r) => r.trees).sort((a, b) => b.trees - a.trees)[0] : null;
  const r = await api("grade.set", { dozer: d.name, ...(kind === "feed" ? { feed: true, dig: dig.id } : {}), ...(kind === "clear" ? { clear: true, ...(treed ? { road: treed.road } : {}) } : {}) });
  if (r.ok) { if (ui.ws === "settings") setWs("run"); select({ type: "works", id: "works" }); toast(kind === "feed" ? "Feeding job made: check its dig place, then Start" : kind === "clear" ? "Clearing job made: pick the road, then Start" : "Grading job made: pick the road, then Start"); }
}
// ---- the browser's find field: one for the whole tree
$("treeFind").oninput = () => { treeFind = $("treeFind").value; fleetFind = placeFind = treeFind; renderSide(true); };
$("treeFind").onkeydown = (e) => {
  if (e.key === "Escape" && $("treeFind").value) { e.stopPropagation(); $("treeFind").value = ""; $("treeFind").oninput(); }
  else if (e.key === "ArrowDown" || e.key === "Enter") { const rows = [...$("pane").querySelectorAll(".trow[tabindex]")]; if (rows.length) { e.preventDefault(); rows[0].focus(); if (e.key === "Enter" && rows.length === 1) rows[0].click(); } }
};
$("foldAll").onclick = () => { const anyOpen = TREE_GROUPS.some((g) => treeOpen(g)); for (const g of TREE_GROUPS) treeFolds[ui.ws + g] = !anyOpen; renderSide(true); };
// ---- a phone: the browser and the inspector are sheets from the bottom
$("treeBtn").onclick = () => sheet($("app").classList.contains("tree-open") ? "" : "tree");
document.querySelectorAll("[data-sheetx]").forEach((b) => (b.onclick = () => { if (b.dataset.sheetx === "insp" && ui.sel) select(null); sheet(""); }));
function sheet(which) { const a = $("app"); a.classList.toggle("tree-open", which === "tree"); a.classList.toggle("insp-open", which === "insp"); $("treeBtn").setAttribute("aria-expanded", which === "tree"); requestAnimationFrame(resize); }

// picking a place or truck for a job's field
function pickWants(kind) { return ui.pick && (ui.pick.field === kind || (ui.pick.field === "dump" && kind === "fill")); }   // (a fill site is a job's dump too)
const PICK_NAME = { dig: "dig place", load: "load spot", dump: "dump spot" };
function startPick(job, field) {
  const j = jobById(job); if (!j) return;
  if (field === "dig") ui.digLoader = j.loader;
  ui.pick = null; setTool(field === "truck" ? "select" : field); ui.pick = { job, field };
  pickLook(j, field); setHint(); renderSide(true);
}
function cancelPick() { ui.pick = null; setTool("select"); renderSide(true); }
function pickHint() {
  const j = jobById(ui.pick.job), f = ui.pick.field, name = `<b>${esc(j ? j.name : "the job")}</b>`, end = (t) => `<a href="#" id="pickEnd" style="color:#ffd479">${t}</a> (Esc)`;
  if (f === "truck") return `Click trucks to put them on ${name}, click again to take one off · ${j ? j.trucks.length : 0} on it · ${end("Done")}`;
  const how = { dig: "press where the bucket meets the pile, drag towards the pile", load: "press where the truck's front stops, drag the way it drives in", dump: "press where the truck's front stops, drag the way it drives in (the load goes out behind)" }[f];
  return `<b>${PICK_NAME[f][0].toUpperCase() + PICK_NAME[f].slice(1)}</b> for ${name}: ${how}.${S.places.some((p) => p.kind === f) ? ` Or click one that is there.` : ""} ${end("Cancel")}`;
}
// the part of the map the pick is about, when it is out of sight or too small to aim at
function pickLook(j, field) {
  if (field !== "dig" && field !== "load") return;
  const at = (field === "load" && placeById(j.dig)) || machine(j.loader); if (!at) return;
  const [x, y] = toS(at.x, at.z);
  if (view.s < 2.5 || x < 60 || y < 60 || x > W - 60 || y > H - 60) { view.s = Math.max(view.s, 5); centerOn(at.x, at.z); }
}
// a press on the map while a pick is on: true when it is dealt with here, false when it starts a new place
function pickPress(px, py) {
  const hit = hitTest(px, py);
  if (ui.pick.field === "truck") {
    if (hit && hit.type === "machine") finishPickTruck(hit.id); else drag = { kind: "pan", px, py, cx: view.cx, cz: view.cz, moved: false };
    return true;
  }
  const p = hit && hit.type === "place" && placeById(hit.id);
  if (p &&)FBPAGE",
    R"FBPAGE( pickWants(p.kind)) { finishPick(p.id); return true; }
  return false;
}
cv.addEventListener("pointermove", () => {   // say what a click would do while picking
  if (!ui.pick || drag) return; const hit = ui.hover, f = ui.pick.field; let s = "";
  if (f === "truck" && hit && hit.type === "machine" && isTruck(machine(hit.id))) { const j = jobOfTruck(hit.id); s = j && j.id === ui.pick.job ? "Click to take it off the job" : `Click to put it on the job${j ? " (takes it off " + esc(j.name) + ")" : ""}`; }
  else if (hit && hit.type === "place" && pickWants((placeById(hit.id) || {}).kind)) s = "Click to use this one";
  if (s) { cv.className = "pointer"; $("tip").insertAdjacentHTML("beforeend", `<br><b style="color:#ffd479">${s}</b>`); }
});
async function finishPick(placeId) {
  const p = ui.pick; if (!p) return; delete folds["jed" + p.job + p.field];
  ui.pick = null; setTool("select"); await api("job.set", { id: p.job, [p.field]: placeId });
}
async function finishPickTruck(name) {
  const m = machine(name), j = ui.pick && jobById(ui.pick.job);
  if (!isTruck(m)) { toast("That is not a truck", true); return; }
  if (j) await setJobTruck(j.id, name, !j.trucks.includes(name));   // the pick stays on: several trucks in a row
}
async function setJobTruck(id, name, on) {
  const r = await api("job.set", { id, [on ? "addTruck" : "removeTruck"]: name }); if (!r.ok) return r;
  for (const q of S.jobs) if (on || q.id === id) q.trucks = q.trucks.filter((t) => t !== name).concat(on && q.id === id ? [name] : []);
  if (ui.pick) setHint(); renderSide(); return r;
}
// a load or dump spot drawn with the tools while the Jobs tab is open goes to the one stopped job that still lacks it
async function fillJobGap(kind, placeId) {
  if (kind !== "load" && kind !== "dump") return false;   // the job that is open in the inspector, or the one stopped job that lacks it
  const sj = ui.sel && ui.sel.type === "job" ? jobById(ui.sel.id) : null, lacks = (j) => !j.active && !placeById(j[kind]);
  const want = sj ? [sj].filter(lacks) : ui.ws === "run" ? S.jobs.filter(lacks) : []; if (want.length !== 1) return false;
  const r = await api("job.set", { id: want[0].id, [kind]: placeId }); if (!r.ok) return false;
  setTool("select"); select({ type: "job", id: want[0].id }); toast(`It is the ${PICK_NAME[kind]} of ${want[0].name} now`); return true;
}

// menus
let menuAt = [0, 0];
function hideMenu() { $("menu").style.display = "none"; }
function openMenu(x, y, items) {
  const m = $("menu"); m.innerHTML = "";
  for (const it of items) {
    if (it === "-") { m.insertAdjacentHTML("beforeend", '<div class="sep"></div>'); continue; }
    if (it.head) { m.insertAdjacentHTML("beforeend", `<div class="mh">${esc(it.head)}</div>`); continue; }
    if (it.no) { m.insertAdjacentHTML("beforeend", `<div class="no">${esc(it.no)}</div>`); continue; }
    const d = document.createElement("div"); d.className = "mi" + (it.pri ? " pri" : ""); d.innerHTML = it.html || esc(it.text);
    d.onclick = () => { hideMenu(); it.fn(); }; m.appendChild(d);
  }
  m.style.display = "block";
  m.style.left = Math.min(x, innerWidth - m.offsetWidth - 8) + "px"; m.style.top = Math.max(8, Math.min(y, innerHeight - m.offsetHeight - 8)) + "px"; menuAt = [x, y];
}
document.addEventListener("pointerdown", (e) => { if (!$("menu").contains(e.target) && e.target !== cv) hideMenu(); });
function pickLoaderThen(x, y, then) {
  const loaders = S.machines.filter((m) => digsFor(m));
  if (!loaders.some(canLoad)) { toast(loaders.length ? `No loader on the site: ${nice(loaders[0].name)} can't load (${loaders[0].digger.cannot})` : "No loader on the site", true); setTool("select"); return; }
  openMenu(x, y, [{ head: "Which loader digs?" }, ...loaders.map((m) => (!canLoad(m) ? { no: `${nice(m.name)}: ${digSub(m)}` } : { html: `<span class="dot" style="background:${hueOf(m)}"></span><span class="lt"><b>${esc(nice(m.name))}</b><small>${esc((jobOfLoader(m.name) ? "on " + jobOfLoader(m.name).name : "free") + (m.digger ? " · " + digSub(m) : ""))}</small></span>`, fn: () => { ui.digLoader = m.name; setTool("dig"); then(); } }))]);
}
function openMapMenu(x, y, w) {
  if (manualMenu(x, y, w)) return;
  const loaders = S.machines.filter((m) => canLoad(m)), items = [];
  const hit = hitTest(x - cv.getBoundingClientRect().left, y - cv.getBoundingClientRect().top);
  const who = ui.sel && ui.sel.type === "machine" && movable(machine(ui.sel.id)) ? machine(ui.sel.id) : null;   // the machine a right-click sends
  const sendItem = (what, go, to) => {
    if (who && !canGo(who)) items.push({ no: `${nice(who.name)} can't be sent: ${whyNot(who)}` });
    else if (who) items.push({ pri: true, html: `&#x2691; Send ${esc(nice(who.name))} ${what}`, fn: () => go(who) });
    else if (S.machines.some(canGo)) items.push({ html: `&#x2691; Send a machine ${what}…`, fn: () => setTimeout(() => pickSender(x, y, go, to)) });
  };
  if (hit && hit.type === "machine") {
    const m = machine(hit.id);
    if (isSell(m)) { items.push({ head: "Sell site" }); sendItem("to the sell site", sendSell, [m.x, m.z]); items.push({ text: "Centre the map on it", fn: () => centerOn(m.x, m.z) }); openMenu(x, y, items); return; }
    select(hit); items.push({ head: nice(m.name) });
    if (movable(m) && !canGo(m)) items.push({ no: `Can't be sent: ${whyNot(m)}` });
    items.push(...machineActions(m).map((a) => ({ text: a.text, fn: a.fn, pri: a.pri })));
    openMenu(x, y, items); return;
  }
  if (hit && hit.type === "place") {
    const p = placeById(hit.id); items.push({ head: p.name });
    sendItem("to " + esc(p.name), (m) => sendTo(m.name, { place: p.id, x: p.x, z: p.z }), [p.x, p.z]);
    items.push("-", { text: "Open it", fn: () => select(hit) }, ...manualPlaceItems(p), ...waitPlaceItems(p), { text: "Delete", fn: () => deleteItem(hit) });
    openMenu(x, y, items); return;
  }
  const here = (m) => sendTo(m.name, { x: w[0], z: w[1] });
  if (hit && hit.type === "road") {
    const r = roadById(hit.id); items.push({ head: r.label }); sendItem("here", here, w);
    items.push("-", { text: "Open it", fn: () => select(hit) });
    if (!r.old && !r.exact) items.push({ text: roadOne(r) ? "Make it two lanes (trucks pass)" : "Make it one lane (trucks take turns)", fn: () => setLanes(r, roadOne(r) ? "two" : "one") });
    if (!r.old && !r.exact && roadOne(r)) items.push({ text: "Passing place here: two lanes for 36 m", fn: () => passingPlace(r, w) });
    if (!r.old && !isStaked(r)) items.push(manualRoadItem(r));
    items.push(...roadEditItems(r, w, hit));
    items.push({ text: "Start a road here", fn: () => roadFrom(w) });
    if (!r.old && fleetMine()) {   // road work: opens the road's card at its form, set to that work
      const at = Math.round(roadAt(r, w)), rw = (mode, more) => () => { Object.assign(rwOf(r), { mode }, more || {}); select(hit); requestAnimationFrame(() => { const f = $("insp").querySelector(".rw"); if (f) f.scrollIntoView({ block: "nearest" }); }); };
      items.push("-", { head: "Road work" }, { text: "Grade it…", fn: rw("grade") }, { text: `Regrade from here (${at} m)…`, fn: rw("regrade", { s0: at }) }, { text: "Clear the trees along it…", fn: rw("clear") }, { text: "Roll it…", fn: rw("roll") });
    }
    if (!isStaked(r)) items.push({ text: "Delete", fn: () => deleteItem(hit) });
    openMenu(x, y, items); return;
  }
  if (hit && hit.type === "site") {
    const s = siteById(hit.id); items.push({ head: s.name }); sendItem("here", here, w);
    items.push("-", { text: "Open it", fn: () => select(hit) }); if (s.job && s.cur >= 0 && s.cur < s.cells.length) items.push({ text: "Next point", fn: () => api("site.skip", { id: s.id }) });
    items.push({ text: "Delete", fn: () => deleteItem(hit) });
    openMenu(x, y, items); return;
  }
  if (hit && hit.type === "wait" && placeById(hit.id) && iManage()) {   // a waiting spot: turn, move or clear it
    const p = placeById(hit.id), i = hit.i; select({ type: "place", id: p.id });
    openMenu(x, y, [{ text: "Turn 15° left", fn: () => waitTurn(p, i, -15) }, { text: "Turn 15° right", fn: () => waitTurn(p, i, 15) }, { text: "Turn around", fn: () => waitTurn(p, i, 180) }, { text: "Move…", fn: () => waitStart(p, i) }, { text: "Clear this waiting spot", fn: () => waitClear(p, i) }]); return;
  }
  if (hit && hit.type === "keepout" && koById(hit.id)) { const cr = cv.getBoundingClientRect(); openMenu(x, y, koMenuItems(koById(hit.id), w, x - cr.left, y - cr.top)); return; }
  items.push({ head: `x ${w[0].toFixed(0)}  z ${w[1].toFixed(0)}` }); sendItem("here", here, w); if (items.length > 1) items.push("-");
  for (const l of loaders) items.push({ html: `<span class="dot" style="background:${PLACE_COLOR.dig}"></span>${esc(nice(l.name))} digs here`, fn: () => { ui.digLoader = l.name; ui.tool = "dig"; createPlace("dig", w, headingFrom(w[0] - l.x, w[1] - l.z)).then(() => setTool("select")); } });
  items.push({ html: `<span class="dot" style="background:${PLACE_COLOR.load}"></span>Load spot here`, fn: () => createPlace("load", w, defaultHeading(w)) });
  items.push({ html: `<span class="dot" style="background:${PLACE_COLOR.dump}"></span>Dump spot here`, fn: () => createPlace("dump", w, defaultHeading(w)) });
  items.push({ html: `<span class="dot" style="background:${PLACE_COLOR.fill}"></span>Fill site from here…`, fn: () => { setTool("fill"); ui.fillPts = [[w[0], w[1]]]; setHint(); } });
  items.push({ html: `<span class="dot" style="background:${PLACE_COLOR.park}"></span>Park place here`, fn: () => createPlace("park", w, defaultHeading(w)) });
  if (iManage()) items.push({ html: `<span class="dot" style="background:${KO_COL}"></span>Keep-out zone here<span class="r">20 m</span>`, fn: () => koSquare(w) });
  items.push("-", { text: "Start a road here", fn: () => roadFrom(w) }, { html: `<span class="dot" style="background:${MP.way}"></span>Waypoint here<span class="r">W</span>`, fn: () => api("way.set", { x: w[0], z: w[1] }) });
  openMenu(x, y, items);
}
// what the menu of a road offers for editing it, at the spot that was clicked
function roadEditItems(r, w, hit) {
  if (r.old) return [];
  if (isStaked(r)) return ["-", { text: "Make editable (copy to the board)", fn: () => adoptRoad(r.id) }, "-"];
  const items = ["-", { head: "Edit the road" }], n = roadNear(r, w), L = runLen(r.pts), [sx, sy] = toS(w[0], w[1]);
  let pt = hit && hit.part === "pt" ? hit.i : -1, bd = 10;
  if (pt < 0) r.pts.forEach((q, i) => { const [a, b] = toS(q[0], q[1]), d = Math.hypot(a - sx, b - sy); if (d < bd) { bd = d; pt = i; } });
  if (pt >= 0) items.push(r.pts.length > 2 ? { text: `Delete this point (${pt + 1} of ${r.pts.length})`, fn: () => delRoadPoint(r.id, pt) } : { no: "A road keeps its two points" });
  else items.push({ text: "Add a point here", fn: () => addRoadPoint2(r.id, w) });
  if (n.at < SPLIT_END_M || L - n.at < SPLIT_END_M) items.push({ no: "Too near its end to split here" });
  else items.push({ text: `Split here: ${Math.round(n.at)} m and ${Math.round(L - n.at)} m`, fn: () => splitRoad(r.id, w) });
  for (const m of roadMeets(r)) items.push({ text: `Join with ${m.other.label} at its ${m.end ? "end" : "start"}`, fn: () => joinRoads(r.id, m) });
  items.push("-");
  return items;
}
function roadFrom(w) { setTool("road"); ui.roadPts = [snapPoint(w)]; setHint(); }
// what can be done with a machine. id: what the card's buttons carry (data-act), so a button finds its action whatever it says.
// grp: main (on the card), more (under More), menu (only the map's right-click menu)
function machineActions(m) {
  const a = [], A = (id, text, fn, o = {}) => a.push({ id, text, fn, grp: "main", ...o });
  if (isSell(m)) { A("centre", "Centre the map on it", () => centerOn(m.x, m.z)); return a; }
  if (m.run && m.run.st === "loading") A("tip", "Loaded, go tip", () => api("truck.send", { name: m.name }), { pri: true });
  if (canGo(m)) { A("send", "Send… (pick the point)", () => startSend(m.name), { pri: true }); A("sendto", "Send to…", () => setTimeout(() => sendMenu(...menuAt, m))); }
  if (canLoad(m)) {
    const j = jobOfLoader(m.name);
    if (m.digger && !j && fleetMine()) A("loadtrucks", "Load trucks with it (makes the job)", () => excavatorJob(m), { pri: true });   // it never drives: it digs in front of it
    A("dig", m.digger ? "Dig here… (pick the spot in front of it)" : "Dig here… (pick the spot)", () => { ui.digLoader = m.name; setTool("dig"); });
    if (!m.digger) A("site", "Dig out an area… (ore site)", () => { ui.digLoader = m.name; setTool("site"); });
    if (j) A("job", `Open ${j.name}`, () => openJob(j.id));
  }
  if (m.kind === "dozer") { const w = (S.regrades || []).find((x) => x.machine === m.name && x.active) || ((S.works || {}).jobs || []).find((x) => x.dozer === m.name && (x.active || x.st !== "done")); if (w) A("work", w.active ? "Open its road work" : "Its road work", () => openRoadWork(w)); }
  if (isTruck(m)) {
    const j = jobOfTruck(m.name);
    for (const jb of S.jobs) if (jb !== j) A("add:" + jb.id, `Assign to ${jb.name}`, () => api("job.set", { id: jb.id, addTruck: m.name }), { grp: "more" });
    if (j) A("off", `Take off ${j.name}`, () => api("job.set", { id: j.id, removeTruck: m.name }), { grp: "more" });
  }
  if (m.kind === "person" && m.ignored) A("unignore", "Keep trucks away from it again", () => api("person.ignore", { name: m.name, on: false }), { pri: true });
  else if (m.kind === "person" && m.stale) A("ignore", "Ignore for 2 minutes", () => { if (confirm(`Let the trucks pass ${nice(m.name)} for 2 minutes? Only if you are sure nobody stands there: it has not moved at all for ${fleetAgo(m.still)}, so it may be a figure the game left behind. If it moves, the trucks keep away again at once.`)) api("person.ignore", { name: m.name }); });
  if (m.kind !== "person" && m.drivable !== false) {
    if (m.roller) A("roll", "Roll a road with it", () => newRoll(m.name));
    if (m.kind !== "roller") A("roller", m.roller ? "Not a roller" : "Count it as a roller", () => api("machine.mark", { name: m.name, roller: !m.roller }), { grp: "more" });
  }
  if (m.kind !== "person") {
    A("rec", m.rec ? "Stop recording: make it a road" : "Record a road as it drives", () => api(m.rec ? "record.stop" : "record.start", { name: m.name, oneLane: ui.oneLane }).then((r) => { if (!r.ok) return; if (!m.rec) { toast(`Recording ${nice(m.name)}: drive the road, then right-click it to stop. It will be ${ui.oneLane ? "one lane" : "two lanes"}`); return; } if (r.id) select({ type: "road", id: r.id }); toast("Road recorded: its lanes and name are on its card", false, { ok: true }); }), { grp: "more" });
    if ((m.run && m.run.st !== "idle") || jobOfLoader(m.name)) A("stop", "Stop", () => api("machine.stop", { name: m.name }), { grp: onTrip(m) ? "menu" : "main", ...(onTrip(m) ? { text: "Stop here" } : {}) });
  }
  A("centre", "Centre the map on it", () => centerOn(m.x, m.z), { grp: "more" });
  return a;
}

// ======================================================)FBPAGE",
    R"FBPAGE(================================================== side panel
// Three parts, top to bottom: the strip (how many need you, work, are ready; how the tipping goes), the list of the open
// tab (#pane, it scrolls) and, pinned under the list, the Inspector (#insp): the card of what is selected, wherever it was
// picked. Each is redrawn by changing in place what changed (sidePut): rows keep their element, a field keeps its focus.
let sideFrozenUntil = 0, sideHeld = false;
// a button pressed while the panel redraws itself would be swapped away under the finger: hold still until it is let go
$("side").addEventListener("pointerdown", () => { sideHeld = true; }); for (const ev of ["pointerup", "pointercancel"]) addEventListener(ev, () => setTimeout(() => { sideHeld = false; }, 0));
// while a field or list in the panel is in use, live updates would wipe it: hold them until it is done with (not the find field: the tree follows it)
const editing = (el) => el.matches && el.matches("input[type=text], input[type=number], input[type=search], input:not([type]), select");
$("side").addEventListener("focusin", (e) => { if (editing(e.target) && e.target.id !== "treeFind") sideFrozenUntil = Infinity; });
$("side").addEventListener("focusout", (e) => { if (editing(e.target) && e.target.id !== "treeFind") sideFrozenUntil = performance.now() + 300; });
$("side").addEventListener("change", (e) => { if (editing(e.target) && e.target.id !== "treeFind") { sideFrozenUntil = 0; setTimeout(() => e.target.blur(), 0); } }, true);
function renderSide(force) {
  renderStrip();
  if (!force && (sideHeld || performance.now() < sideFrozenUntil)) return;   // the user is typing in the panel: leave it be
  const P = $("pane"), I = $("insp"), card = inspHtml(), key = ui.sel ? inspKey() : "home:" + ui.ws;
  const a = sidePut(P, "tree:" + ui.ws, treeHtml(), force);
  const b = sidePut(I, key, card || homeHtml(), force);
  const head = { machine: "Machine", place: "Place", road: "Road", site: "Ore site", keepout: "Keep-out zone", job: "Haul job", works: "Road works", rolls: "Rolling roads" }[ui.sel && card ? ui.sel.type : ""] || { plan: "Plan", run: "Run", settings: "Settings" }[ui.ws];
  if ($("inspHead").textContent !== head) $("inspHead").textContent = head;
  if (a || b) bindSide();
  if (a) bindTree();
}

// ---- the browser: Jobs, Fleet, Places, Roads, Keep-out zones as a tree (Map layers are under it, in #layers)
const TREE_GROUPS = ["jobs", "fleet", "places", "roads", "keepout"];
let treeFind = "";
const treeFolds = JSON.parse(localStorage.fbTree || "{}");
function treeOpen(g) { if (treeFind.trim()) return true; const v = treeFolds[ui.ws + g]; if (v !== undefined) return v; return ui.ws === "plan" ? g !== "jobs" && g !== "fleet" : g !== "places" && g !== "roads" && g !== "keepout"; }
// hidden on the map: whole groups ("g:fleet") or single things ("m:<name>", "p:<id>", "r:<id>", "k:<id>", "s:<id>")
const hiddenOn = new Set(JSON.parse(localStorage.fbHidden || "[]"));
const GROUP_OF = { machine: "fleet", place: "places", site: "places", road: "roads", keepout: "keepout" }, KEY_OF = { machine: "m", place: "p", site: "s", road: "r", keepout: "k" };
function shown(type, id) { return !(hiddenOn.has("g:" + GROUP_OF[type]) || hiddenOn.has(KEY_OF[type] + ":" + id)); }
function toggleHidden(k) { hideRev++; toggleHidden2(k); }
function toggleHidden2(k) { if (k === "g:jobs") { layers.routes = !layers.routes; layersRev++; localStorage.fbLayers = JSON.stringify(layers); legendHtml = ""; renderLegend(); } else { hiddenOn.has(k) ? hiddenOn.delete(k) : hiddenOn.add(k); localStorage.fbHidden = JSON.stringify([...hiddenOn]); } renderSide(true); markDirty(); }
const EYE = (k, off, what) => `<button class="eye" data-teye="${esc(k)}" aria-pressed="${!off}" title="${off ? "Show" : "Hide"} ${esc(what)} on the map" aria-label="${off ? "Show" : "Hide"} ${esc(what)} on the map"><svg class="ic" aria-hidden="true"><use href="#i-${off ? "eyeoff" : "eye"}"/></svg></button>`;
const CHEV = `<svg viewBox="0 0 10 10" aria-hidden="true"><path d="M2 3.5l3 3 3-3"/></svg>`;
// a machine's state as the mockup draws it: five colour families, a glyph, hollow for an empty body, square when parked
function machState(m) {
  if (S.seated === m.name) return { c: "you", g: "", h: true, w: "You drive" };
  const q = stateOf(m), r = m.run;
  if (q.cannot) return { c: "idle", g: "z", h: true, sq: true, w: "Resting" };
  if ((q.need && q.need.bad) || q.code === "stuck" || q.cls === "bad") return { c: "stuck", g: "!", w: "Stuck" };
  if (q.code === "load") return { c: "work", g: "↓", w: "Loading" };
  if (q.code === "tip") return { c: "work", g: "↑", w: "Tipping" };
  if (q.code === "loader") return q.cls === "go" ? { c: "work", g: "↓", w: "Loading trucks" } : { c: "wait", g: "Ⅱ", w: q.need ? "Needs you" : "Waiting" };
  if (q.need || q.cls === "wait") return { c: "wait", g: "Ⅱ", w: q.need ? "Needs you" : q.code === "paused" ? "Paused" : "Waiting" };
  if (q.working && r) { const full = /^to dump/.test(r.st || "") || (r.st === "blocked" && /^to dump/.test(r.resume || "")) || m.kg > 300; return { c: "move", g: "›", h: !full, w: /^to dump/.test(r.st || "") ? "To dump" : /^to load/.test(r.st || "") ? "To load" : "Driving" }; }
  if (q.working) return { c: "work", g: "", w: "Working" };
  return { c: "idle", g: "", sq: true, w: "Ready" };
}
const sdHtml = (s) => `<i class="sd ${s.c}${s.h ? " hollow" : ""}${s.sq ? " sq" : ""}" aria-hidden="true">${s.g}</i>`;
function jobState(j) {
  const holds = j.active ? jobHolds(j) : [], bad = holds.some((o) => o.bad), run = j.active && !j.paused;
  if (run) return bad ? { c: "stuck", g: "!", w: "Held up" } : holds.length ? { c: "wait", g: "Ⅱ", w: "Held up" } : { c: "work", g: "›", w: "Running" };
  if (j.paused) return { c: "wait", g: "Ⅱ", h: true, w: "Paused" };
  if (j.settingUp) return { c: "wait", g: "", h: true, w: "Setting up" };
  return { c: "idle", g: "", sq: true, w: placeById(j.load) && placeById(j.dump) && (j.trucks.length || j.loader) ? (j.loads ? "Stopped" : "Ready") : "Setting up" };
}
// dumps an hour: the mod's own figure over the last 15 minutes, else what this page has watched
function jobPerHour(j) { const k = j.kpi, r = k && k.r ? (k.r[0] ?? k.r[1] ?? k.r[2]) : null; return r != null ? r : jobRate(j); }
const kpiNow = (a) => (Array.isArray(a) ? a[0] ?? a[1] ?? a[2] : a);   // the KPIs come as [15 min, 60 min, since start]
const fmtRate = (x) => (x == null ? "–" : x < 10 ? x.toFixed(1) : String(Math.round(x)));
function treeHtml() {
  const f = treeFind.trim().toLowerCase(), hit = (...t) => !f || t.some((x) => String(x || "").toLowerCase().includes(f)), sel = (type, id) => !!(ui.sel && ui.sel.type === type && ui.sel.id === id);
  let h = "";
  const group = (g, title, count, eyeKey, body) => {
    if (f && !body) return;
    const open = treeOpen(g), off = eyeKey && (eyeKey === "g:jobs" ? !layers.routes : hiddenOn.has(eyeKey));
    h += `<div class="trow grp ${off ? "off" : ""}" role="treeitem" aria-expanded="${open}" tabindex="0" data-k="g:${g}" data-tgrp="${g}"><span class="tw" aria-hidden="true">${CHEV}</span><span class="nm">${title}</span><span class="ct">${count || ""}</span>${eyeKey ? EYE(eyeKey, off, eyeKey === "g:jobs" ? "the job routes" : title.toLowerCase()) : `<span class="eye"></span>`}</div>`;
    if (open && body) h += body;
  };
  const row = (o) => `<div class="trow sub ${o.cls || ""} ${o.sel ? "sel" : ""} ${o.off ? "off" : ""}" role="treeitem" tabindex="0" aria-selected="${!!o.sel}" data-k="${esc(o.k)}" ${o.attrs || ""} title="${esc(o.title || "")}">${o.mark}<span class="nm">${o.name}</span><span class="q">${o.q || ""}</span>${o.eye || `<span class="eye"></span>`}</div>`;
  // jobs
  let b = "";
  const rank = (j) => (j.active ? (j.paused ? 1 : 0) : 2);
  for (const j of [...S.jobs].sort((a, c) => rank(a) - rank(c) || a.id - c.id)) {
    if (!hit(j.name)) continue; const s = jobState(j), r = j.active && !j.paused ? jobPerHour(j) : null;
    b += row({ k: "j:" + j.id, attrs: `data-tjob="${j.id}"`, sel: sel("job", j.id), mark: sdHtml(s), name: esc(j.name), q: r != null ? `${fmtRate(r)}/h` : s.w, title: `${j.name}: ${s.w}` });
  }
  const W = S.works || {}, wj = W.jobs || [], dozers = S.machines.some((m) => m.kind === "dozer"), rj = S.rolls || [];
  if ((dozers || wj.length || (W.roads || []).length) && hit("road works", "grading")) { const on = wj.filter((x) => x.active).length; b += row({ k: "works", attrs: `data-tworks="1"`, sel: !!(ui.sel && ui.sel.type === "works"), mark: `<i class="sd ${on ? "work" : "idle sq"}" aria-hidden="true"></i>`, name: "Road works", q: wj.length ? `${wj.length} job${wj.length === 1 ? "" : "s"}${on ? `, ${on} on` : ""}` : "no job" }); }
  if ((rollers().length || rj.length) && hit("rolling roads", "roller")) { const on = rj.filter((x) => x.active && !x.paused).length; b += row({ k: "rolls", attrs: `data-trolls="1"`, sel: !!(ui.sel && ui.sel.type === "rolls"), mark: `<i class="sd ${on ? "work" : "idle sq"}" aria-hidden="true"></i>`, name: "Rolling roads", q: rj.length ? `${rj.length} job${rj.length === 1 ? "" : "s"}` : "no job" }); }
  if (!b && !f) b = `<div class="tnone" data-k="nojob">No haul job yet. A haul job keeps trucks going between a load spot and a dump spot.${fleetMine() && (connected || everConnected) ? `<br><button class="btn sm" data-newjob="1">New haul job</button>` : ""}</div>`;
  group("jobs", "Jobs", S.jobs.length, "g:jobs", b);
  // fleet
  const { of, st } = fleetSort(), sell = S.machines.find(isSell), mrow = (m) => { const s = machState(m), job = isTruck(m) ? jobOfTruck(m.name) : jobOfLoader(m.name); return row({ k: "m:" + m.name, attrs: `data-m="${esc(m.name)}"`, sel: sel("machine", m.name), off: !shown("machine", m.name), mark: sdHtml(s), name: esc(nice(m.name)), q: esc(s.w), eye: EYE("m:" + m.name, hiddenOn.has("m:" + m.name), nice(m.name)), title: `${nice(m.name)}: ${(st.get(m) || {}).full || s.w}${job ? " · " + job.name : ""}` }); };
  const mhit = (m) => { const j = isTruck(m) ? jobOfTruck(m.name) : jobOfLoader(m.name); return hit(nice(m.name), m.name, m.kind, j && j.name); };
  b = "";
  if (fleetOnly) b += `<div class="tonly" data-k="only"><span>Only <b>${{ need: "what needs you", work: "working", idle: "ready" }[fleetOnly]}</b></span><button class="btn sm" data-fall="1">Show all</button></div>`;
  for (const k of ["need", "work", "idle"]) if (!fleetOnly || fleetOnly === k) for (const m of of[k]) if (mhit(m)) b += mrow(m);
  if (sell && !fleetOnly && hit("sell site")) b += row({ k: "sell", attrs: `data-m="${esc(sell.name)}"`, sel: sel("machine", sell.name), mark: `<i class="mk" style="--c:var(--ok)">$</i>`, name: "Sell site", q: "tip ore here" });
  const rest = fleetOnly ? [] : of.rest.filter(mhit);
  if (rest.length) {
    const open = f || folds.rest;
    b += `<div class="trow sub grp" role="treeitem" aria-expanded="${!!open}" tabindex="0" data-k="g:rest" data-fold="rest"><span class="tw" aria-hidden="true">${CHEV}</span><span class="nm">Can't be driven by the board</span><span class="ct">${rest.length}</span><span class="eye"></span></div>`;
    if (open) b += rest.map(mrow).join("").replace(/class="trow sub /g, 'class="trow sub2 ');
  }
  const people = S.machines.filter((m) => m.kind === "person").length;
  if (people && !fleetOnly && !f) b += `<div class="tnone" data-k="ppl">${people} ${people === 1 ? "person" : "people"} on foot. Machines on jobs keep ${(S.settings.keepDist || 8) + 4} m away.</div>`;
  if (!S.machines.length && !f) b = `<div class="tnone" data-k="none">${connected ? "No machines on this site yet." : "Waiting for the game…"}</div>`;
  else if (fleetOnly && !of[fleetOnly].length) b += `<div class="tnone" data-k="none">${{ need: "Nothing needs you right now.", work: "Nothing is working right now.", idle: "No machine is free right now." }[fleetOnly]}</div>`;
  group("fleet", "Fleet", S.machines.filter((m) => m.kind !== "person" && !isSell(m)).length, "g:fleet", b);
  // places: by kind, then ore sites and waypoints
  b = "";
  const KL = { dig: "D", load: "L", dump: "U", fill: "I", park: "P" };
  for (const [k] of GROUPS3) for (const p of S.places.filter((q) => q.kind === k).sort(byLabel((q) => q.name))) {
    if (!hit(p.name, KIND3[k])) continue; const jobs = jobsAt(p), g = p.ground && p.ground.level;
    b += row({ k: "p:" + p.id, attrs: `data-p="${p.id}"`, sel: sel("place", p.id), off: !shown("place", p.id), mark: `<i class="mk" style="--c:var(--${k})">${KL[k]}</i>`, name: esc(p.name), q: g ? (g > 1 ? "bad ground" : "poor ground") : esc(jobs.length ? jobs.map((j) => j.name).join(", ") : KIND3[k]), eye: EYE("p:" + p.id, hiddenOn.has("p:" + p.id), p.name) });
  }
  for (const x of [...(S.sites || [])].sort(byLabel((q) => q.name))) if (hit(x.name, "ore site")) b += row({ k: "s:" + x.id, attrs: `data-s="${x.id}"`, sel: sel("site", x.id), off: !shown("site", x.id), mark: `<i class="mk" style="--c:var(--ore)">A</i>`, name: esc(x.name), q: "Ore site", eye: EYE("s:" + x.id, hiddenOn.has("s:" + x.id), x.name) });
  for (const w of mpWays()) if (hit(w.name, "waypoint")) b += row({ k: "w:" + w.id, attrs: `data-mpwshow="${w.id}"`, mark: `<i class="mk dia" style="--c:var(--way)"></i>`, name: esc(w.name), q: w.bay ? "Passing place" : "Waypoint", title: "Show it on the map. Rename or delete it in Plan, with nothing selected" });
  if (!b && !f) b = `<div class="tnone" data-k="none">No places yet. Put one on the map with the Plan tools: Dig (D), Load (L), Dump (U).</div>`;
  group("places", "Places", S.places.length + (S.sites || []).length + mpWays().length, "g:places", b);
  // roads: drawn on the board, then staked in the game
  b = "";
  const roads = [...allRoads()].sort(byLabel((r) => r.label)), rrow = (r) => row({ k: "r:" + r.id, attrs: `data-r="${r.id}"`, sel: sel("road", r.id), off: !shown("road", r.id), mark: `<i class="mk line ${roadOne(r) ? "" : "two"}" style="--c:${r.exact ? "var(--accent)" : "var(--ink3)"}"></i>`, name: esc(r.label), q: r.old ? "shown only" : `${roadOne(r) ? "one lane" : "two lanes"}, ${Math.round(runLen(r.pts))} m`, eye: EYE("r:" + r.id, hiddenOn.has("r:" + r.id), r.label) });
  for (const r of roads.filter((q) => !isStaked(q))) if (hit(r.label)) b += rrow(r);
  const staked = roads.filter((q) => isStaked(q) && hit(q.label));
  if (staked.length) { const open = f || folds.tstaked !== false; b += `<div class="trow sub grp" role="treeitem" aria-expanded="${!!open}" tabindex="0" data-k="g:staked" data-fold="tstaked" data-foldon="1"><span class="tw" aria-hidden="true">${CHEV}</span><span class="nm">Staked in the game</span><span class="ct">${staked.length}</span><span class="eye"></span></div>`; if (open) b += staked.map(rrow).join("").replace(/class="trow sub /g, 'class="trow sub2 '); }
  if (!b && !f) b = `<div class="tnone" data-k="none">No roads yet. Draw one with Road (R) in Plan, or stake one in the game with grade sticks.</div>`;
  group("roads", "Roads", roads.length, "g:roads", b);
  // keep-out zones
)FBPAGE",
    R"FBPAGE(  b = "";
  for (const k of [...keepOuts()].sort(byLabel((q) => q.name))) if (hit(k.name, "keep out")) b += row({ k: "k:" + k.id, attrs: `data-ko="${k.id}"`, sel: sel("keepout", k.id), off: !shown("keepout", k.id), mark: `<i class="mk ko" style="--c:var(--keepout)"></i>`, name: esc(k.name), q: k.on === false ? "off" : `${Math.round(polyArea(k.pts || []))} m²`, eye: EYE("k:" + k.id, hiddenOn.has("k:" + k.id), k.name) });
  if (!b && !f) b = `<div class="tnone" data-k="none">None. Draw one with Keep out (K): no machine the board drives goes in.</div>`;
  group("keepout", "Keep-out zones", keepOuts().length, "g:keepout", b);
  if (f && !h) h = `<div class="tnone" data-k="nofind">Nothing matches “${esc(treeFind.trim())}”.</div>`;
  return h;
}
function bindTree() {
  const P = $("pane");
  P.querySelectorAll("[data-tgrp]").forEach((el) => (el.onclick = () => { const g = el.dataset.tgrp; treeFolds[ui.ws + g] = !treeOpen(g); localStorage.fbTree = JSON.stringify(treeFolds); renderSide(true); const b = $("pane").querySelector(`[data-tgrp="${g}"]`); if (b) b.focus({ preventScroll: true }); }));
  P.querySelectorAll(".trow[data-fold]").forEach((el) => (el.onclick = () => { const k = el.dataset.fold; folds[k] = el.dataset.foldon ? folds[k] === false : !folds[k]; renderSide(true); }));
  P.querySelectorAll("[data-teye]").forEach((el) => (el.onclick = (e) => { e.stopPropagation(); toggleHidden(el.dataset.teye); }));
  P.querySelectorAll("[data-tjob]").forEach((el) => (el.onclick = () => select({ type: "job", id: +el.dataset.tjob })));
  P.querySelectorAll("[data-tworks]").forEach((el) => (el.onclick = () => select({ type: "works", id: "works" })));
  P.querySelectorAll("[data-trolls]").forEach((el) => (el.onclick = () => select({ type: "rolls", id: "rolls" })));
  P.querySelectorAll("[data-s]").forEach((el) => (el.onclick = () => { const x = siteById(+el.dataset.s); if (x) { select({ type: "site", id: x.id }); showSite(x); } }));
  P.querySelectorAll("[data-ko]").forEach((el) => (el.onclick = () => { const k = koById(+el.dataset.ko); if (k) { select({ type: "keepout", id: k.id }); koShow(k); } }));
  P.querySelectorAll("[data-mpwshow]").forEach((el) => (el.onclick = () => { const w = mpWays().find((q) => q.id === +el.dataset.mpwshow); if (w) { centerOn(w.x, w.z); if (ui.ws !== "plan") setWs("plan"); } }));
  // the keys: up and down walk the rows, left and right fold a group, Enter opens
  const rows = [...P.querySelectorAll(".trow[tabindex]")];
  rows.forEach((el, i) => (el.onkeydown = (e) => {
    if (e.target !== el) return; const d = { ArrowDown: 1, ArrowUp: -1 }[e.key];
    if (d) { e.preventDefault(); const n = rows[i + d] || (d < 0 && $("treeFind")); if (n) n.focus(); }
    else if (e.key === "Enter" || (el.dataset.tgrp && ((e.key === "ArrowLeft" && el.getAttribute("aria-expanded") === "true") || (e.key === "ArrowRight" && el.getAttribute("aria-expanded") === "false")))) { e.preventDefault(); el.click(); }
  }));
}
// a list or card into its box: the whole of it when it is another one, else only what changed
function sidePut(el, key, html, force) {
  if (!force && el._html === html && el._key === key) return false;
  const focus = sideFocused(el), fresh = el._key !== key || !el.firstChild;
  if (fresh) { el.innerHTML = html; el.scrollTop = 0; }
  else { const t = document.createElement("template"); t.innerHTML = html; keyedPatch(el, t.content); }
  el._html = html; el._key = key;
  if (focus && !el.contains(document.activeElement)) {   // gone with a redraw: back to the same thing
    const f = el.contains(focus.el) ? focus.el : el.querySelector(focus.q);
    if (f) { f.focus({ preventScroll: true }); if (focus.at && f.setSelectionRange) try { f.setSelectionRange(...focus.at); } catch (e) {} }
  }
  return true;
}
function sideFocused(P) {
  const el = document.activeElement, d = el && el !== P && P.contains(el) && Object.entries(el.dataset).find(([k]) => k !== "k");
  return d ? { el, q: `[data-${d[0].replace(/[A-Z]/g, (c) => "-" + c.toLowerCase())}="${CSS.escape(d[1])}"]`, at: el.matches("input[type=text], input[type=search], input:not([type])") ? [el.selectionStart, el.selectionEnd] : null } : null;
}
// The panel changes four times a second. Swapping it whole each time would drop the keyboard focus, the typed search and a
// half-made click, so it is changed in place: nodes with the same data-k (or, without one, the same tag in the same spot) stay.
function keyedPatch(old, now) {
  const key = (n) => (n.nodeType === 1 && n.dataset.k) || "", mine = new Map(), want = new Set([...now.childNodes].map(key));
  for (const n of [...old.childNodes]) if (key(n)) { if (want.has(key(n))) mine.set(key(n), n); else n.remove(); }
  let at = old.firstChild;
  for (const n of [...now.childNodes]) {
    const k = key(n), o = k ? mine.get(k) : at && !key(at) && at.nodeName === n.nodeName ? at : null;
    if (!o) { old.insertBefore(n, at); continue; }
    if (o === at) at = at.nextSibling; else old.insertBefore(o, at);
    if (o.nodeType !== 1) { if (o.nodeValue !== n.nodeValue) o.nodeValue = n.nodeValue; continue; }
    for (const a of [...o.attributes]) if (!n.hasAttribute(a.name)) { o.removeAttribute(a.name); if (a.name.startsWith("data-")) o.onclick = o.onchange = null; }
    for (const a of n.attributes) if (o.getAttribute(a.name) !== a.value) o.setAttribute(a.name, a.value);
    keyedPatch(o, n);
    if (o !== document.activeElement) {   // a field shows what the board says, not what was typed into it before
      if (o.nodeName === "INPUT") { if (o.type === "checkbox" || o.type === "radio") o.checked = o.hasAttribute("checked"); else if (o.type !== "file" && o.value !== (o.getAttribute("value") ?? "")) o.value = o.getAttribute("value") ?? ""; }
      else if (o.nodeName === "SELECT") { const i = [...o.options].findIndex((q) => q.hasAttribute("selected")); o.selectedIndex = i < 0 ? 0 : i; }
    }
  }
  while (at) { const n = at.nextSibling; at.remove(); at = n; }
}
// the Inspector: the card of what is selected
const inspKey = () => (ui.sel ? ui.sel.type + ":" + ui.sel.id : "");
function inspHtml() {
  const s = ui.sel; if (!s) return "";
  let h = "";
  if (s.type === "machine") { const m = machine(s.id); h = m ? machineCard(m) : ""; }
  else if (s.type === "place") { const p = placeById(s.id); h = p ? placeCard(p) : ""; }
  else if (s.type === "road") { const r = roadById(s.id); h = r ? roadCard(r) : ""; }
  else if (s.type === "site") { const x = siteById(s.id); h = x ? siteCard(x) : ""; }
  else if (s.type === "keepout") { const k = koById(s.id); h = k ? koCard(k) : ""; }
  else if (s.type === "job") { const j = jobById(s.id); h = j ? jobCardHtml(j, S.machines.filter((m) => digsFor(m))) : ""; }
  else if (s.type === "works") h = `<div class="card" data-k="works"><h4>Road works</h4>${worksHtml() || `<div class="muted">No dozer on this site. Grading, feeding a dig face and clearing trees each need one.</div>`}</div>`;
  else if (s.type === "rolls") h = `<div class="card" data-k="rolls"><h4>Rolling roads</h4>${rollsHtml() || `<div class="muted">No roller on this site. Rolling a road needs one.</div>`}</div>`;
  return h && `<button class="insp-x" data-fclose="1" data-k="x" title="Close (Esc)" aria-label="Close">&times;</button>` + h;
}
// the inspector with nothing selected: what the workspace is for, and what to do next
function homeHtml() {
  if (!connected && !everConnected) return `<div class="empty" data-k="wait">Waiting for the game. Start Dirt Town and load a save: the board connects by itself.</div>`;
  let h = `<div class="ihome" data-k="home:${ui.ws}">`;
  if (ui.ws === "run") {
    const { of, st } = fleetSort();
    h += `<h5 class="sec" data-k="h:need">Needs you<span>${of.need.length || ""}</span></h5>`;
    h += of.need.length ? of.need.map((m) => fleetNeed(m, st.get(m).need)).join("") : `<div class="muted" data-k="noneed">Nothing needs you right now. When a machine is stuck or waits for you, it shows here and on the bell.</div>`;
    h += `<h5 class="sec" data-k="h:jobs">Haul jobs<span>${S.jobs.length ? `${S.jobs.filter((j) => j.active && !j.paused).length} of ${S.jobs.length} running` : ""}</span></h5>`;
    if (!S.jobs.length) h += `<div class="jfirst" data-k="first"><p>A haul job keeps trucks going round by themselves: loaded at a load spot, tipped at a dump spot.</p><ol><li style="--c:${PLACE_COLOR.dig}"><b>Dig</b> where the loader takes from the pile</li><li style="--c:${PLACE_COLOR.load}"><b>Load spot</b> where trucks stand to be loaded</li><li style="--c:${PLACE_COLOR.dump}"><b>Dump spot</b> where they tip</li><li style="--c:var(--ink3)"><b>Trucks</b> to go round</li></ol>${fleetMine() ? `<button class="btn pri" data-newjob="1">New haul job</button><div class="muted" style="margin-top:6px">It takes you through it step by step. Nothing drives until you press Start.</div>` : ""}</div>`;
    else {
      for (const j of [...S.jobs].sort((a, b) => (b.active - a.active) || a.id - b.id)) {
        const s = jobState(j), r = j.active && !j.paused ? jobPerHour(j) : null;
        h += `<div class="trow" role="button" tabindex="0" data-k="hj:${j.id}" data-gojob="${j.id}">${sdHtml(s)}<span class="nm">${esc(j.name)}</span><span class="q">${r != null ? `${fmtRate(r)} dumps/h` : s.w}${j.trucks.length ? `, ${j.trucks.length} truck${j.trucks.length === 1 ? "" : "s"}` : ""}</span></div>`;
      }
      if (fleetMine()) h += `<div class="btns" data-k="nj"><button class="btn" data-newjob="1">New haul job</button></div>`;
    }
    const tip = tipHealth(); if (tip) h += `<h5 class="sec" data-k="h:tip">Tipping</h5><div class="pil ${tip.cls}" data-k="tip" title="${esc(tip.title)}">${esc(tip.text)}</div>`;
    h += `<h5 class="sec" data-k="h:key">What the dots mean</h5><div class="stkeys" data-k="key">${[["move", "›", "Driving", true], ["move", "›", "Driving loaded"], ["work", "↓", "Loading or tipping"], ["wait", "Ⅱ", "Waiting"], ["stuck", "!", "Stuck"], ["idle", "", "Ready", false, true]].map(([c, g, w, ho, sq]) => `<span class="stchip" style="--c:var(--st-${c})">${sdHtml({ c, g, h: ho, sq })}${w}</span>`).join("")}</div>`;
    h += `<div class="muted" data-k="khint" style="margin-top:8px">A hollow dot is an empty body. Click a machine on the map or in the tree to see it here.</div>`;
  } else if (ui.ws === "plan") {
    const n = S.places.length, rd = allRoads().length, ko = keepOuts().length, si = (S.sites || []).length;
    h += `<h5 class="sec" data-k="h:plan">The plan</h5><div class="tiles" data-k="pt"><div><b>${n}</b>place${n === 1 ? "" : "s"}</div><div><b>${rd}</b>road${rd === 1 ? "" : "s"}</div><div><b>${ko}</b>keep-out</div><div><b>${si}</b>ore site${si === 1 ? "" : "s"}</div></div>`;
    h += `<h5 class="sec" data-k="h:add">Add to the map</h5><div class="muted" data-k="addh">Pick a tool above, or right-click the map where you want it.</div>`;
    const tools = [["dig", "Dig"], ["load", "Load"], ["dump", "Dump"], ["fill", "Fill"], ["park", "Park"], ["road", "Road"], ["site", "Ore site"]];
    h += `<div class="addrow3" data-k="add3" role="group" aria-label="Add to the map">${tools.map(([k, t]) => `<button data-add3="${k}" aria-label="Add: ${t}">${MARK3(k)}${t}</button>`).join("")}<button data-add3="keepout" aria-label="Add: Keep-out zone"><span class="dot" style="background:${KO_COL}"></span>Keep out</button></div>`;
    const mw = manualWaysHtml(); if (mw) h += `<h5 class="sec" data-k="h:way">Waypoints</h5>` + mw;
    if (rd) h += `<div class="muted" data-k="rdh" style="margin-top:8px">Trucks find their own way along the roads, and across gaps between them (the lighter stretches on the map). To close a gap your own way, draw a road (R) across it.</div>`;
  } else {
    h += `<h5 class="sec" data-k="h:set">Settings</h5><div class="muted" data-k="seth">How machines drive, tip and keep apart, and who can use the board. A change goes to the game at once and is kept with the plan. A blue dot marks a value you changed.</div>`;
    h += `<div class="btns" data-k="setb"><button class="btn" data-help="start">How it works</button><button class="btn" data-wsgo="run">Back to Run</button></div>`;
  }
  return h + `</div>`;
}
// the KPI strip over the map (Run): needs you, working, ready (each a filter of the tree), dumps an hour against the goal, tonnes an hour, the cycle
function renderStrip() {
  const el = $("strip"); if (!connected && !everConnected) { if (el._html !== "") { el.innerHTML = ""; el._html = ""; } return; }
  const { of } = fleetSort(), need = of.need.length;
  const tile = (k, n, text, c) => `<button class="kp ${k === "need" && n ? (of.need.some((m) => fleetSort().st.get(m).need.bad) ? "hot" : "warm") : ""}" data-fonly="${k}" aria-pressed="${fleetOnly === k}" title="${k === "need" ? "Open what needs you" : fleetOnly === k ? "Show every machine" : "Show only these in the tree"}"><b>${n}</b><span><i class="kd" style="--c:${c}"></i>${text}</span></button>`;
  let h = tile("need", need, need === 1 ? "needs you" : "need you", "var(--st-stuck)") + tile("work", of.work.length, "working", "var(--st-work)") + tile("idle", of.idle.length, "ready", "var(--st-idle)");
  // the numbers come from the jobs that run: the mod's KPIs where it sends them
  const run = S.jobs.filter((j) => j.active && !j.paused);
  if (run.length) {
    const rates = run.map(jobPerHour).filter((x) => x != null), goal = KPI_TARGET * run.length;
    if (rates.length) { const r = rates.reduce((a, b) => a + b, 0), top = Math.max(goal * 1.5, r); h += `<div class="kp rate" title="Dumps an hour over the last 15 minutes, all running jobs, against the goal of ${KPI_TARGET} a job"><b>${fmtRate(r)}<small>/ ${goal} goal</small></b><span>dumps an hour</span><div class="meter"><i style="width:${Math.min(100, (100 * r) / top).toFixed(1)}%"></i><u style="left:${((100 * goal) / top).toFixed(1)}%"></u></div></div>`; }
    const tph = run.map((j) => j.kpi && kpiNow(j.kpi.tph)).filter((x) => Number.isFinite(x));
    if (tph.length) h += `<div class="kp opt" title="Tonnes an hour, all running jobs"><b>${fmtRate(tph.reduce((a, b) => a + b, 0))}</b><span>t an hour</span></div>`;
    let cs = 0, cd = 0; for (const j of run) for (const t of (j.kpi && j.kpi.trucks) || []) if (t.d > 0 && t.ph) { cs += t.ph.reduce((a, b) => a + b, 0); cd += t.d; }
    if (cd >= 2) h += `<div class="kp opt" title="A truck's round, load to load, on average over its dumps"><b>${kpiMin(cs / cd)}</b><span>cycle</span></div>`;
  }
  if (el._html === h) return; el._html = h;
  const t = document.createElement("template"); t.innerHTML = h; if (el.childNodes.length && el.children.length === t.content.children.length) keyedPatch(el, t.content); else el.innerHTML = h;
}
$("strip").onclick = (e) => {
  const b = e.target.closest("[data-fonly]"); if (!b) return;
  const k = b.dataset.fonly; if (k === "need") { select(null); openAlerts(true); return; }
  fleetOnly = fleetOnly === k ? "" : k; if (fleetOnly) { treeFolds[ui.ws + "fleet"] = true; } renderSide(true);
};
// tips over all jobs: how)FBPAGE",
    R"FBPAGE( many, how many left load in the body; a truck that drove off still loaded counts at once
function tipHealth() {
  let n = 0, bad = 0; for (const j of S.jobs) if (j.tips) { n += j.tips.n || 0; bad += j.tips.flagged || 0; }
  const off = S.machines.filter(leftLoaded);
  if (!n && !off.length) return null;
  if (off.length) return { cls: "bad", text: `${off.length} left the dump loaded`, title: off.map((m) => `${nice(m.name)}: ${m.run.tipFlag}`).join("\n") };
  return bad ? { cls: "wait", text: `${bad} of ${n} tips left load`, title: "Tips where some of the load stayed in the body. Open the job, Performance, for more." } : { cls: "go", text: `${n} tip${n === 1 ? "" : "s"}, all clean`, title: "Every tip so far emptied the body" };
}
// a truck on its way back to load with a load still in its body (its last tip flagged it)
const leftLoaded = (m) => !!(m && m.run && m.run.tipFlag && /^to load|^loading|^blocked/.test(m.run.st || "") && legOf(m) !== 3);
const whyText = (run) => (/waiting for Send/.test(run.why || "") ? "load it, then press “Loaded, go tip”" : run.why || run.st);
const noLoaderMod = (st) => /not answer/.test(st || "");
const LOAD_YOURSELF = (who) => `<div class="note"><b>Steady Loader isn't answering:</b> it isn't installed, or it is switched off, so nothing drives ${who}. Load each hauler yourself when it stands at the load spot, then press <b>Loaded, go tip</b> on it.</div>`;
function statusChip(m) {
  if (m.loaderRun) { const st = m.loaderRun.status; const cls = /not answering|not answered|stopped|cannot/.test(st) ? "wait" : "go"; return `<span class="chip ${cls}">${esc(st)}</span>`; }
  if (!m.run) return "";
  const c = runColor(m), cls = c === "#c0392b" ? "bad" : c === "#c98a12" ? "wait" : c ? "go" : "";
  return `<span class="chip ${cls}">${esc(m.run.st)}</span>`;
}
// One account of what a machine on a run is doing, for the map, the Fleet list, its card and its job's row alike.
// From the run's own fields first (st, waitFor, givesWay, planning, dest, speed); the mod's words (why) only for the detail.
//   code: drive · queue · yield · lane · held · plan · load · handload · tip · paused · stuck · wait    tag: the map's few words
function runStatus(m) {
  const r = m.run, w = r.why || "", st = r.st || "", to = (r.dest && r.dest.name) || "", who = (n) => (n ? fleetWho(n) : ""), moving = Math.abs(m.v || 0) > 0.3;
  const o = (code, cls, short, full, tag, by) => ({ code, cls, short, full: full || short, tag: tag || short.toLowerCase(), by: by || null });
  if (st === "blocked") { const f = fleetStuck(m); return o("stuck", "bad", /can't get to/.test(f.title) ? f.title.replace(nice(m.name) + " ", "").replace(/^./, (c) => c.toUpperCase()) : "Stuck", f.why ? f.why.replace(/\.$/, "") : "", "stuck"); }
  if (/^paused/.test(w)) return o("paused", "wait", "Paused", `Paused${r.job && jobById(r.job) ? " with " + jobById(r.job).name : ""}`, "paused");
  if (st === "loading") {
    if (/waiting for Send/.test(w)) return o("handload", "wait", "Waiting for its load", fleetCap(whyText(r)), "load it");
    const b = /(\d+) of (\d+) buckets/.exec(w); return o("load", "go", b ? `Being loaded · ${b[1]} of ${b[2]}` : "Being loaded", fleetCap(fleetNames(w || "loading")), "loading");
  }
  if (st === "tipping" || st === "lowering") return o("tip", "go", st === "lowering" ? "Lowering the body" : `Tipping${to ? " at " + to : ""}`, fleetCap(fleetNames(w || st)), st === "lowering" ? "lowering" : "tipping");
  if (st === "idle" || st === "parked") return o("wait", "wait", fleetCap(fleetNames(w || st)), "", "waiting");
  // on its way: driving, or standing for something
  if (!moving) {
    if (r.givesWay) return o("yield", "wait", `Lets ${who(r.givesWay)} go first`, `Stands where its way crosses ${who(r.givesWay)}'s: that one goes first`, `lets ${who(r.givesWay)} by`, r.givesWay);
    let q;
    if ((q = w.match(/^waiting its turn at (.+?) \((.+?) is there\)/))) return o("queue", "wait", `In line at ${q[1]}`, `Waits its turn at ${q[1]}: ${who(q[2])} is there`, "in line", machine(q[2]) ? q[2] : null);
    if ((q = w.match(/^waiting its turn at (.+?) \((.+)\)/))) return o("queue", "wait", `In line at ${q[1]}`, `Waits its turn at ${q[1]} (${fleetNames(q[2])})`, "in line");
    if ((q = w.match(/^giving way on a one-lane road \((.+?) coming\)/))) return o("lane", "wait", `One-lane road: ${who(q[1].split(", ")[0])} is coming`, `Waits before a one-lane road: ${who(q[1].split(", ")[0])} is coming the other way`, "one-lane wait", q[1].split(", ")[0]);
    if ((q = w.match(/^in line for a one-lane road behind (.+)/))) return o("lane", "wait", `One-lane road: in line behind ${who(q[1])}`, `In line for a one-lane road, behind ${who(q[1])}`, "one-lane wait", q[1]);
    if (/one-lane road/.test(w)) return o("lane", "wait", "Waits for a one-lane road", fleetCap(fleetNames(w)), "one-lane wait");
    if ((q = w.match(/^giving way to (.+?) \(/))) return o("yield", "wait", `Lets ${who(q[1])} go first`, `Their ways cross: ${who(q[1])} goes first`, `lets ${who(q[1])} by`, q[1]);
    if (r.waitFor || /in the way|^waiting: /.test(w)) { const s = fleetSay(m); return o("held", "wait", s.short, s.full, "waiting", r.waitFor || personIn(w)); }
    if (r.planning || /^finding the way/.test(w)) return o("plan", "go", "Finding its way", fleetCap(fleetNames(w)) || "Finding its way", "planning");
    if (/^waiting|set off/.test(w)) return o("wait", "wait", fleetCap(fleetNames(w)), "", "waiting");
  }
  const left = wayLeft(m), dest = to ? `To ${to}` : r.dest ? "To the point it was sent to" : fleetCap(fleetNames(w || st));
  if (/^backing out/.test(w)) return o("drive", "go", "Backing out first", w.replace(/^backing out, to /, "Backing out, then to "), "backing out");
  return o("drive", "go", dest, left > 1 ? `${dest} · ${wayText(m)}` : dest, to ? "to " + to : st);
}
const statusText = (m, len) => { const q = stateOf(m); return len === "short" ? q.short || q.text : q.full || q.text; };
// what a machine is doing, in a few words: cls go / wait / bad / you / "", and what the player has to do about it, if anything
const folds = {};   // which folded parts of the panel are open
// once for each answer from the game and each second of the watchers: the strip, the list, the map and the alerts all ask
const stateMemo = new WeakMap(); let stateTick = 0;
function stateOf(m) { const k = S.t + "|" + stateTick + "|" + S.seated, c = stateMemo.get(m); if (c && c.k === k) return c.q; const q = stateNow(m); stateMemo.set(m, { k, q }); return q; }
function stateNow(m) {
  const r = m.run, j = jobOfTruck(m.name), jobOn = j && j.active && !j.paused;
  if (S.seated === m.name) return { cls: "you", text: "You are driving", tag: "you drive it", working: true };
  if (r && r.st === "loading" && (/waiting for Send/.test(r.why || "") || (j && !j.loader))) return { cls: "wait", code: "handload", text: "Waiting for its load", tag: "load it", working: true, need: { title: `${nice(m.name)} is at the load spot`, why: "Load it, then send it off to tip.", go: true } };
  if (jobOn && !canGo(m)) return { cls: "bad", text: "Can't be driven", working: true, need: { bad: true, job: j, title: `${nice(m.name)} can't work on ${j.name}`, why: fleetCap(whyNot(m)) + "." } };
  if (r && ((r.st !== "idle" && r.st !== "parked") || (jobOn && r.st === "idle" && /waiting/.test(r.why || "")))) {
    const k = runStatus(m), cls = k.cls, trip = onTrip(m), held = fleetHeld(m);
    const q = { cls, code: k.code, short: k.short, full: k.full, text: k.full, tag: k.tag, by: k.by, working: true, leg: !!(r.dest || r.path), need: null };
    if (cls === "bad") q.need = { bad: true, ...fleetStuck(m), retry: trip ? "trip" : j && fleetToLoad(m, j) ? "job" : null, stop: trip };
    else if (held) { q.cls = "wait"; q.short = held.short; q.need = { title: `${nice(m.name)} has not moved for ${fleetAgo(fleetWaited(m))}`, why: held.full + ".", stop: trip, send: trip }; }
    if (!q.need && leftLoaded(m)) q.need = { bad: true, title: `${nice(m.name)} left the dump still loaded`, why: fleetCap(m.run.tipFlag) + ". It goes on to be loaded again: check the dump spot, then the truck.", stop: trip };
    return q;
  }
  if (digsFor(m) && jobOfLoader(m.name)) {
    const q = jobOfLoader(m.name), on = q.active && !q.paused, st = m.loaderRun && m.loaderRun.status;
    if (noLoaderMod(st) || !m.loaderRun || /not installed/.test(st)) return { cls: on ? "go" : "", text: `On ${q.name} · you drive it`, working: on };
    return loaderState(m, q);
  }
  if (canGo(m)) return { cls: "", text: r && r.st === "parked" ? "Parked" : j ? `Ready · on ${j.name}` : "Ready" };
  return { cls: "", text: whyNot(m), cannot: true };
}
// the mod's own words about a run, made plain: machine names as the page writes them, the reason up front, the rest in `full`
const fleetCap = (t) => String(t || "").replace(/^./, (c) => c.toUpperCase());
const fleetNames = (t) => String(t || "").replace(/\b[a-z0-9]+(?:_[a-z0-9]+)+\b/gi, (n) => (machine(n) ? nice(n) : n));
const personIn = (w) => { const q = /^waiting: a person \(([^,)]+)/.exec(w || ""); return q ? q[1] : null; };   // the person a truck waits for
const fleetWho = (n) => (machine(n) ? nice(n) : fleetNames(n));
function fleetSay(m) {
  const r = m.run, w = r.why || "", to = (r.dest && r.dest.name) || ""; let q;
  const say = (short, full) => ({ short, full: full || short });
  if ((q = w.match(/^waiting: a person \(([^,)]+)(?:, not moved for (\d+) min)?\)(?: (.+))?$/))) return say(`A person (${fleetWho(q[1])})${q[3] ? " " + q[3] : ""}`, `Waiting: a person (${fleetWho(q[1])})${q[3] ? " " + q[3] : " in the way"}${q[2] ? `. Not moved at all for ${q[2]} min: it may be a figure left behind` : ""}`);
  if ((q = w.match(/^waiting: (.+?)( \(crossing\))? in the way(.*)$/))) {   // another player's machine: what the board makes of its news, and for how long it waits
    const more = q[3].replace(/^ \(another player's(?:; (.+?))?\)/, (_, b) => `. It is another player's machine${b ? ": " + b : ""}`).replace(/, waiting (\d+) s$/, (_, n) => `. Waiting for ${fleetAgo(+n)}`);
    return say(`${fleetCap(fleetWho(q[1]))} in the way`, `${fleetCap(fleetWho(q[1]))} is in the way${q[2] ? ", crossing" : ""}${more}`);
  }
  if ((q = w.match(/^giving way on a one-lane road \((.+?) coming\)/))) return say(`Giving way to ${fleetWho(q[1])}`, `Giving way on a one-lane road: ${fleetWho(q[1])} is coming`);
  if ((q = w.match(/^waiting its turn at (.+?) \((.+?) is there\)/))) return say(`In line behind ${fleetWho(q[2])}`, `Waiting its turn at ${q[1]}: ${fleetWho(q[2])} is there`);
  if ((q = w.match(/^waiting for (.+?) to clear the way/))) return say(`Waiting for ${fleetWho(q[1])}`, fleetCap(fleetNames(w)));
  if ((q = w.match(/^loading: (.+)/))) return say(`Being loaded: ${q[1]}`);
  if (/^you are driving/.test(w)) return say("You are driving it", "You are driving it: the board waits until you get out");
  if (/^backing out, to /.test(w)) return say("Backing out first", w.replace(/^backing out, to /, "Backing out, then to "));
  if (/waiting for Send/.test(w)) return say(fleetCap(whyText(r)));
  if (to && /^(to load |to dump |to park |driving to |loaded, to|empty, to)/.test(w)) return say(`To ${to}`);
  return say(fleetCap(fleetNames(w || r.st)));
}
function fleetStuck(m) {   // a blocked machine: what is wrong, and what to do about it
  const w = fleetNames(m.run.why || ""), q = w.match(/^cannot get to (.+?): (.+)$/), dots = (t) => fleetCap(t).replace(/: (drive|turn|move) /, (_, v) => `. ${fleetCap(v)} `).replace(/\.?$/, ".");
  if (q) return { title: `${nice(m.name)} can't get to ${q[1]}`, why: dots(q[2]) };
  const st = w.match(/^stuck at (-?\d+), (-?\d+): .*\(tries again in (\d+) s\)/);
  if (st) return { title: `${nice(m.name)} is stuck`, why: `It got stuck at x ${st[1]} · z ${st[2]} (the red mark on the map) and found no way on after three tries: backing up and going round did not help. Free it or move the job. The board tries again after ${st[3]} s.` };
  return { title: `${nice(m.name)} is stuck`, why: /^stuck: it does not move/.test(w) ? "It does not move. The board tries again after 30 s." : w === "could not back in" ? "It could not back in. The board tries again after 30 s." : w ? dots(w) : "" };
}
// an empty truck on its way to be loaded can be started afresh without harm: it only looks for the way again
const fleetToLoad = (m, j) => { const p = placeById(j.load), d = m.run && m.run.dest; return !!(p && d && m.run.st === "blocked" && Math.hypot(p.x - d.x, p.z - d.z) < 1); };
// how far along a leg is and how long a machine has stood: the mod only tells what is left, so the page keeps count (and keeps it over a reload)
let fleetLogs = {}; try { fleetLogs = JSON.parse(sessionStorage.fbFleetLogs || "{}") || {}; } catch (e) {}
function fleetWatch() {
  if (!connected) return;
  for (const m of S.machines) {
    const r = m.run; if (!r || r.st === "idle" || r.st === "parked") { delete fleetLogs[m.name]; continue; }
    const key = `${r.job}|${r.dest ? r.dest.x + "|" + r.dest.z : r.st}`; let g = fleetLogs[m.name];
    if (!g || g.key !== key || g.since > S.t) g = fleetLogs[m.name] = { key, driven: 0, pct: 0, x: m.x, z: m.z, ax: m.x, az: m.z, since: S.t };
    const d = Math.hypot(m.x - g.x, m.z - g.z); if (d > 0.15) { if (d < 80) g.driven += d; g.x = m.x; g.z = m.z; }
    if (Math.hypot(m.x - g.ax, m.z - g.az) > 3) { g.ax = m.x; g.az = m.z; g.since = S.t; }
    if (r.path && r.path.length > 1) { const left = wayLeft(m); g.pct = Math.max(0, Math.min(1, g.driven / (g.driven + left || 1))); }
    if (/in the way|to clear the way|^waiting: a person/.test(r.why || "")) { g.held = fleetSay(m); g.heldAt = S.t; }
  }
  try { sessionStorage.fbFleetLogs = JSON.stringify(fleetLogs); } catch (e) {}
}
setInterval(() => { fleetWatch(); stateTick++; }, 1000);
const fleetWaited = (m) => { const g = fleetLogs[m.name]; return g ? Math.max(0, S.t - g.since) : 0; };
// something has stood in its way for over a minute (it looks for another way now and then: that does not count as moving)
const fleetHeld = (m) => { const g = fleetLogs[m.name]; return g && g.held && fleetWaited(m) > 60 && S.t - g.heldAt < 20 ? g.held : null; };
const fleetAgo = (t) => (t < 60 ? `${Math.max(5, Math.floor(t / 5) * 5)} s` : t < 3600 ? `${Math.floor(t / 60)} min` : `${Math.floor(t / 3600)} h`);
const fleetBar = (m, cls) => { const g = fleetLogs[m.name], p = Math.round((g ? g.pct : 0) * 100); return `<div class="fl-bar ${cls}" role="progressbar" aria-label="way driven" aria-valuemin="0" aria-valuemax="100" aria-valuenow="${p}"><i style="width:${p}%"></i></div>`; };
const fleetMine = () => S.host !== false;   // a guest's board only watches
// ---- the loader: how full its bucket really is, how long it has waited, and what holds it up (Steady Loader's words, in its status)
// The bucket's size is not in the state (it is Steady Loader's setting, and an excavator's is another): the most this loader's
// bucket has held, kept in this browser, stands for it. U)FBPAGE",
    R"FBPAGE(nder 1.5 t (Steady Loader's least full bucket) it is not known yet.
let bucketPeaks = {}; try { bucketPeaks = JSON.parse(localStorage.fbBucketPeak || "{}") || {}; } catch (e) {}
function bucketOf(m) {   // {kg, cap (0: not known), pct (null: not known)}, or null: the game does not say
  const kg = m && m.loaderRun && m.loaderRun.bucketKg; if (kg == null || !isFinite(kg) || kg < 0 || kg > 1e5) return null;
  const cap = (bucketPeaks[m.name] || 0) >= 1500 ? bucketPeaks[m.name] : 0;
  return { kg, cap, pct: cap ? Math.min(1, kg / cap) : null };
}
const tons = (kg) => (kg < 950 ? Math.round(kg / 10) * 10 + " kg" : (kg / 1000).toFixed(1) + " t");
// "full" by Steady Loader, but it came up with far less than this bucket holds (a thin pile, or ground it cannot dig)
const bucketLight = (m, b = bucketOf(m)) => !!(b && /^full/.test(m.loaderRun.status || "") && (b.cap ? b.kg < 0.5 * b.cap : b.kg < 800));
// what Steady Loader (or the board) says keeps the loader from loading: [pattern, kind, seconds before it needs you]
const LOADER_SNAGS = [
  [/(\w+) leans (\d+) deg sideways, too much to load \((\d+) at most\)/, "lean", 20],
  [/(\w+) stands (\d+) deg nose up or down, too steep to load \((\d+) at most\)/, "nose", 20],
  [/(\w+) stands (\d+) m off, more than (\d+) m from the loader/, "far", 20],
  [/(\w+) is not seen within (\d+) m of the loader/, "unseen", 20],
  [/(\w+) has its body up (\d+) deg/, "body", 30],
  [/(\w+) stands at .+ with its body up (\d+) deg/, "body", 30],
  [/(\w+) has stood ready at .+ for \d+ s, but Steady Loader does not take it/, "untaken", 0],
  [/^waits: somebody or something is in the way/, "held", 60],
  [/^(?:stopped|cannot work)\b/, "stopped", 5],
];
function loaderSnag(m) {
  const st = (m.loaderRun && m.loaderRun.status) || ""; if (noLoaderMod(st)) return null;
  for (const [re, kind, wait] of LOADER_SNAGS) { const q = re.exec(st); if (q) return { kind, wait, truck: kind === "held" || kind === "stopped" ? "" : q[1], n: +q[2] || 0, max: +q[3] || 0 }; }
  return null;
}
const loaderLogs = {};   // name: {key, since}: the snag it has now and since when; {full}: since when it has waited, full
function loaderWatch() {
  if (!connected) return; let saved = false;
  for (const m of S.machines) {
    if (!m.loaderRun) { delete loaderLogs[m.name]; continue; }
    const g = loaderLogs[m.name] || (loaderLogs[m.name] = {}), sn = loaderSnag(m), key = sn ? sn.kind + "|" + sn.truck : "";
    if (g.key !== key || g.since > S.t) { g.key = key; g.since = S.t; }
    const full = /^full, waiting/.test(m.loaderRun.status || ""); if (!full) g.full = null; else if (g.full == null || g.full > S.t) g.full = S.t;
    const kg = m.loaderRun.bucketKg; if (kg > (bucketPeaks[m.name] || 0) && kg < 1e5) { bucketPeaks[m.name] = Math.round(kg); saved = true; }
  }
  if (saved) try { localStorage.fbBucketPeak = JSON.stringify(bucketPeaks); } catch (e) {}
}
setInterval(loaderWatch, 1000);
// what holds a loader on a running job, once it has lasted: a need, as a stuck truck's ({bad, title, why, job, place})
function loaderNeed(m, j) {
  const sn = loaderSnag(m), g = loaderLogs[m.name]; if (!sn || !g || g.key !== sn.kind + "|" + sn.truck || S.t - g.since < sn.wait) return null;
  const L = nice(m.name), T = sn.truck ? fleetWho(sn.truck) : "", lp = placeById(j.load), dp = placeById(j.dig), at = lp ? lp.name : "the load spot", dig = dp ? dp.name : "the dig";
  const n = (title, why, bad = true) => ({ bad, title, why, job: j, place: lp && /lean|nose|far|unseen/.test(sn.kind) ? lp.id : 0, since: g.since, loader: true });
  if (sn.kind === "lean") return n(`${L} won't load ${T}: it leans ${sn.n}°`, `${T} stands ${sn.n}° on its side at ${at}, and ${L} loads only up to ${sn.max}° of lean. Move ${at} onto flatter ground (drag it on the map), or drive ${T} so it stands level.`);
  if (sn.kind === "nose") return n(`${L} won't load ${T}: too steep`, `${T} stands ${sn.n}° nose up or down at ${at}, and ${L} loads ${sn.max}° at most. Move ${at} onto flatter ground (drag it on the map).`);
  if (sn.kind === "far") return n(`${T} stands too far from ${L}`, `It stands ${sn.n} m from the loader at ${at}, and ${L} reaches ${sn.max} m. Move ${at} closer to ${dig}.`);
  if (sn.kind === "unseen") return n(`${L} can't see ${T}`, `${T} is not within ${sn.n} m of the loader. Move ${at} closer to ${dig}.`);
  if (sn.kind === "body") return n(`${T}'s body is still up`, `${L} loads it once the body is down (it is up ${sn.n}°).`, false);
  if (sn.kind === "untaken") return n(`${L} doesn't take ${T}`, `${T} stands ready at ${at}, but Steady Loader does not go to it. Look at the loader in the game, or pause and resume ${j.name}.`);
  if (sn.kind === "held") return n(`${L} is held up`, "Somebody or something is in its way. It goes on once the way is clear.", false);
  return n(`${L} has stopped`, jobWords(fleetNames(m.loaderRun.status)).replace(/\.?$/, "."));
}
// the board's words for a loader that waits, made true to what is seen: "next is hauler_2, 670 m off (waiting its turn at ...)"
// says why that truck waits; once it drives again that is old news
function loaderWords(st) {
  return String(st || "").replace(/(next is (\w+)(?:, \d+ m off)?) \((.+)\)$/, (all, a, n, why) => (machine(n) && Math.abs(machine(n).v || 0) > 0.3 ? a : `${a} (${why})`));
}
// a loader on a job, as stateOf tells it
function loaderState(m, j) {
  const on = j.active && !j.paused, st = loaderWords(m.loaderRun.status), b = bucketOf(m), light = bucketLight(m, b), need = on ? loaderNeed(m, j) : null, g = loaderLogs[m.name];
  if (!on) return { cls: "", text: j.paused ? `Paused · on ${j.name}` : `Ready · on ${j.name}`, working: false };
  let short, full;
  const q = /^full, waiting for a truck(?:: (.+))?$/.exec(st);
  if (q) {
    const what = b ? (light ? `Bucket only ${tons(b.kg)}${b.cap ? ` of ${tons(b.cap)}` : ""}` : `Bucket full${b.kg > 200 ? ` (${tons(b.kg)})` : ""}`) : "Bucket full", rest = q[1] ? fleetNames(q[1]) : "";
    short = `${what} · waiting for a truck${rest && !need ? ": " + rest : ""}`; full = `${what}, waiting for a truck${rest ? ": " + rest : ""}`;
  } else short = full = fleetCap(fleetNames(st));
  if (need) short = need.title;
  return { cls: need ? (need.bad ? "bad" : "wait") : light || (g && g.full != null && S.t - g.full > 60) ? "wait" : "go", code: "loader", short, full, text: full, tag: need ? (need.bad ? "can't load" : "waiting") : q ? (light ? "light bucket" : "waits for a truck") : "", working: true, need, stood: g ? Math.max(0, S.t - Math.min(g.full ?? S.t, need ? need.since : S.t)) : 0, light, bucket: b };
}
// how long a working machine has stood still for something (0: it has not, or it is meant to stand: loading, tipping)
const stoodFor = (m, q) => (!q || !q.working ? 0 : q.code === "loader" ? q.stood || 0 : q.cls === "wait" || q.cls === "bad" ? fleetWaited(m) : 0);
const bucketBar = (b, light) => `<div class="fl-bar bucket ${light ? "wait" : ""}" role="progressbar" aria-label="bucket fill" aria-valuemin="0" aria-valuemax="100" aria-valuenow="${Math.round(b.pct * 100)}" title="${tons(b.kg)} in the bucket, of about ${tons(b.cap)}"><i style="width:${Math.round(b.pct * 100)}%"></i></div>`;
function machineRow(m, q0) {
  const sell = isSell(m), q = sell ? null : q0 || stateOf(m), j = isTruck(m) ? jobOfTruck(m.name) : jobOfLoader(m.name), moving = q && q.leg && q.code === "drive" && m.run && m.run.path, busy = q && q.working;
  const stood = stoodFor(m, q), left = stood && m.run && (m.run.path || m.run.dest) ? wayLeft(m) : 0, trip = !sell && onTrip(m), go = !sell && fleetMine() && S.seated !== m.name;
  const plain = !!q && !q.working && !q.cannot && !q.need, also = plain ? q.text.replace(/^Ready( · )?/, "") : "";   // ready, under "Ready": one line, with only what is more than that
  return `<div class="row fl-row ${plain ? "fl-c" : ""} ${q && q.cannot ? "dim" : ""} ${ui.sel && ui.sel.type === "machine" && ui.sel.id === m.name ? "sel" : ""}" tabindex="0" data-k="m:${esc(m.name)}" data-m="${esc(m.name)}" aria-current="${!!(ui.sel && ui.sel.id === m.name)}"><span class="dot" style="background:${sell ? "#1c7a4c" : hueOf(m)}"></span>
    <div class="grow"><div class="nm">${esc(sell ? "Sell site" : nice(m.name))}${busy && j ? `<span class="fl-tag">${esc(j.name)}</span>` : ""}${m.kg > 300 && !(q && q.bucket) ? `<span class="fl-tag">${(m.kg / 1000).toFixed(1)} t</span>` : ""}${also ? `<span class="fl-tag">${esc(also)}</span>` : ""}</div>${plain ? "" : `<div class="sub" title="${esc(sell ? "" : q.full || q.text)}">${sell ? "Tip ore into its hopper" : q.cannot ? esc(fleetCap(q.text)) : `<span class="pil ${q.cls}">${esc(q.short || q.text)}</span>`}</div>`}${moving ? fleetBar(m, q.cls) : q && q.bucket && q.bucket.cap ? bucketBar(q.bucket, q.light) : ""}</div>
    ${moving ? `<div class="right fl-way"><b>${wayText(m).split(" to go · about ").join("</b>")}</div>` : stood >= 10 ? `<div class="right fl-way fl-stood ${stood >= 60 ? "long" : ""}" title="Has stood still for ${fleetAgo(stood)}"><b>${fleetAgo(stood)}</b>${left > 30 ? `${Math.round(left / 10) * 10} m to go` : q.code === "loader" ? "waiting" : "stopped"}</div>` : ""}${trip && go ? `<button class="btn sm fl-stop" data-fstop="${esc(m.name)}" title="Stop it where it is" aria-label="Stop ${esc(nice(m.name))}">Stop</button>` : go && canGo(m) && !busy ? `<button class="btn sm fl-send" data-quick="${esc(m.name)}" title="Pick a point on the map for it">Send</button>` : ""}</div>`;
}
const fold = (key, text, right) => `<button class="fold" data-fold="${key}" data-k="fold:${key}" aria-expanded="${!!folds[key]}">${text}${right ? `<span class="r">${right}</span>` : ""}</button>`;
let fleetOnly = "", fleetFind = "";   // the filter (from the strip) and the search
// every machine the board lists, sorted, with its state, in four groups: needs you, working, ready, can't be driven
function fleetSort() {
  const order = ["hauler", "truck", "loader", "excavator", "dozer", "other"];
  const all = S.machines.filter((m) => m.kind !== "person" && !isSell(m)).sort((a, b) => order.indexOf(a.kind) - order.indexOf(b.kind) || a.name.localeCompare(b.name, "en", { numeric: true }));
  const st = new Map(all.map((m) => [m, stateOf(m)])), group = (m) => { const q = st.get(m); return q.need ? "need" : q.working ? "work" : q.cannot ? "rest" : "idle"; };
  const of = { need: [], work: [], idle: [], rest: [] }; for (const m of all) of[group(m)].push(m);
  of.need.sort((a, b) => fleetRank(st.get(a).need) - fleetRank(st.get(b).need));   // stuck first, then trucks to load, then the ones held up
  return { all, st, of };
}
function fleetHtml() {
  if (!S.machines.length) return `<div class="empty" data-k="empty">${connected ? "No machines on this site yet." : "Waiting for the game…"}</div>`;
  const { all, st, of } = fleetSort(), sell = S.machines.find(isSell), find = fleetFind.trim().toLowerCase();
  const job = (m) => (isTruck(m) ? jobOfTruck(m.name) : jobOfLoader(m.name)), hit = (m) => !find || [nice(m.name), m.name, m.kind, job(m) ? job(m).name : ""].some((t) => t.toLowerCase().includes(find));
  let h = "", head = "";
  if (all.length > 8 || find || findAsked) head += `<input type="search" class="fl-find" data-k="find" data-ffind="1" placeholder="Find a machine, kind or job" title="Find (/)" aria-label="Find a machine, kind or job" value="${esc(fleetFind)}" autocomplete="off" spellcheck="false">`;
  if (fleetOnly) head += `<div class="fl-only" data-k="only"><span>Showing only: <b>${{ need: "what needs you", work: "working", idle: "ready" }[fleetOnly]}</b></span><button class="btn sm" data-fall="1">Show all</button></div>`;
  if (head) h += `<div class="pane-head" data-k="head">${head}</div>`;
  const part = (k, title) => { const ms = fleetOnly && fleetOnly !== k ? [] : of[k].filter(hit); return ms.length ? `<h3 data-k="h:${k}">${title}<span class="hn">${ms.length}</span></h3>` + ms.map((m) => (k === "need" ? fleetNeed(m, st.get(m).need) : machineRow(m, st.get(m)))).join("") : ""; };
  let list = part("need", "Needs you") + part("work", "Working") + part("idle", "Ready");
  if (!of.need.length && !of.work.length && !of.idle.length && !fleetOnly && !find) list = `<div class="muted" data-k="none" style="padding:6px 4px">The board can't drive any machine here right now. Open the list below to see why.</div>`;
  const rest = fleetOnly ? [] : of.rest.filter(hit), open = folds.rest || (find && rest.length);
  if (sell && !fleetOnly && (!find || "sell site".includes(find))) list += `<h3 data-k="h:sell">Sell site</h3>` + machineRow(sell);
  if (rest.length) list += (find ? `<h3 data-k="h:rest">The board can't drive these</h3>` : fold("rest", "The board can't drive these", rest.length)) + (open ? rest.map((m) => machineRow(m, st.get(m))).join("") : "");
  if (!list) list = `<div class="empty" data-k="empty">${find ? `No machine matches “${esc(fleetFind.trim())}”.` : { need: "Nothing needs you right now.", work: "Nothing is working right now.", idle: "No machine is free right now." }[fleetOnly]}<br><button class="btn sm" data-fall="1" style="margin-top:10px">Show every machine</button></div>`;
  h += list;
  const people = S.machines.filter((m) => m.kind === "person").length;
  if (people && !fleetOnly && !find) h += `<div class="muted" data-k="ppl" style="padding:12px 4px 0">${people} ${people === 1 ? "person" : "people"} on foot. Machines on jobs keep ${(S.settings.keepDist || 8) + 4} m away.</div>`;
  return h;
}
const fleetRank = (n) => (n.bad ? 0 : n.go ? 1 : 2);
function fleetNeed(m, n) {   // a machine that needs you: its row, and under it what is wrong and what to do
  const a = esc(m.name), b = [];
  if (fleetMine()) {
    if (n.go) b.push(`<button class="btn sm pri" data-loaded="${a}">Loaded, go tip</button>`);
    if (n.retry) b.push(`<button class="btn sm pri" data-fretry="${a}" title="Let it look for the way again">Try again</button>`);
    if (n.stop) b.push(`<button class="btn sm danger" data-fstop="${a}">Stop</button>`);
    if (n.send) b.push(`<button class="btn sm" data-quick="${a}" title="Pick another point on the map for it">Send elsewhere</button>`);
  }
  const p = n.place && placeById(n.place); if (p) b.push(`<button class="btn sm ${fleetMine() ? "pri" : ""}" data-p="${p.id}" title="Select it on the map: drag it to move it">Show ${esc(p.name)}</button>`);
  if (n.job) b.push(`<button class="btn sm" data-gojob="${n.job.id}">Open ${esc(n.job.name)}</button>`);
  if (!(ui.sel && ui.sel.id === m.name)) b.push(`<button class="btn sm" data-show="${a}">Show on map</button>`);
  const t = n.since != null ? S.t - n.since : 0;
  return `<div class="need ${n.bad ? "bad" : ""} ${ui.sel && ui.sel.type === "machine" && ui.sel.id === m.name ? "sel" : ""}" data-k="n:${a}"><b>${esc(n.title)}${t >= 30 ? `<span class="for">for ${fleetAgo(t)}</span>` : ""}</b>${esc(n.why)}<div class="btns">${b.join("")}</div></div>`;
}
function fleetBind(P) {
  const on = (q, fn) => P.querySelectorAll(q).forEach((el) => (el.onclick = (e) => { e.st)FBPAGE",
    R"FBPAGE(opPropagation(); fn(el); }));
  on("[data-fall]", () => { fleetOnly = fleetFind = ""; renderSide(true); });
  on("[data-fstop]", (el) => api("machine.stop", { name: el.dataset.fstop }).then((r) => r.ok && toast(`${nice(el.dataset.fstop)} stopped`)));
  on("[data-fretry]", (el) => fleetRetry(el.dataset.fretry));
  on("[data-fforget]", (el) => { delete labSeen[el.dataset.fforget]; renderSide(true); });
  on("[data-fclose]", () => { const n = ui.sel && ui.sel.type === "machine" ? ui.sel.id : null; select(null); const r = n && $("pane").querySelector(`[data-m="${CSS.escape(n)}"]`); if (r) r.focus({ preventScroll: true }); });
  if (P.id !== "pane" || true) return;
  const rows = [...P.querySelectorAll(".fl-row")], go = (el, d) => { const n = rows[rows.indexOf(el) + d]; if (n) n.focus(); };
  rows.forEach((el) => (el.onkeydown = (e) => {   // Enter opens, up and down walk the list
    if (e.target !== el) return; const d = { ArrowDown: 1, ArrowUp: -1 }[e.key];
    if (d) { e.preventDefault(); go(el, d); } else if (e.key === "Enter") { e.preventDefault(); el.click(); }
  }));
  P.querySelectorAll("[data-ffind]").forEach((el) => (el.oninput = () => { fleetFind = el.value; sideFrozenUntil = 0; renderSide(); sideFrozenUntil = Infinity; }));
}
// the find field of the list that is open: / goes to it, Esc empties it, the down arrow goes on into the list
let placeFind = "", findAsked = false;
function focusFind() {
  if (ui.ws === "settings") { $("setFind").focus(); $("setFind").select(); return; }
  if (ui.tool !== "select" || ui.pick) return;   // (not while placing or picking on the map)
  findAsked = true; if (narrow.matches) sheet("tree"); const el = $("treeFind"); el.focus(); el.select();
}
function bindFind(P) {
  P.querySelectorAll("[data-pfind]").forEach((el) => (el.oninput = () => { placeFind = el.value; sideFrozenUntil = 0; renderSide(); sideFrozenUntil = Infinity; }));
  P.querySelectorAll("[data-ffind], [data-pfind]").forEach((el) => (el.onkeydown = (e) => {
    if (e.key === "Escape" && el.value) { e.stopPropagation(); el.value = ""; el.oninput(); }
    else if (e.key === "ArrowDown" || e.key === "Enter") { const r = P.querySelector(".row[tabindex]"); if (r) { e.preventDefault(); r.focus(); if (e.key === "Enter" && P.querySelectorAll(".row[tabindex]").length === 1) r.click(); } }
  }));
  // Enter opens a row, up and down walk the rows of whichever list is open
  const rows = [...P.querySelectorAll(".row[tabindex]")];
  rows.forEach((el, i) => (el.onkeydown = (e) => {
    if (e.target !== el) return; const d = { ArrowDown: 1, ArrowUp: -1 }[e.key];
    if (d) { e.preventDefault(); const n = rows[i + d] || (d < 0 && P.querySelector("[data-ffind], [data-pfind]")); if (n) n.focus(); } else if (e.key === "Enter") { e.preventDefault(); el.click(); }
  }));
}
async function fleetRetry(name) {
  const m = machine(name), r = m && m.run, j = jobOfTruck(name); if (!r) return;
  if (onTrip(m) && r.dest) { const p = S.places.find((q) => q.name === r.dest.name && Math.hypot(q.x - r.dest.x, q.z - r.dest.z) < 1), d = r.dest; await sendTo(name, p ? { place: p.id, x: p.x, z: p.z } : d.h == null ? { x: d.x, z: d.z } : { x: d.x, z: d.z, h: d.h }); return; }
  if (!j) return;   // off the job and on again: the board looks for its way from where it stands now
  const a = await api("job.set", { id: j.id, removeTruck: name }); if (!a.ok) return;
  if ((await api("job.set", { id: j.id, addTruck: name })).ok) toast(`${nice(name)} tries again`);
}
function machineCard(m) {
  const j = isTruck(m) ? jobOfTruck(m.name) : jobOfLoader(m.name), sell = isSell(m), q = sell ? null : stateOf(m), trip = onTrip(m);
  let h = `<div class="card fl-card" data-k="c:${esc(m.name)}"><h4><span class="dot" style="background:${sell ? "#1c7a4c" : hueOf(m)}"></span><span class="fl-name">${esc(sell ? "Sell site" : nice(m.name))} <span class="muted" style="font-weight:400">${sell ? "" : m.kind}</span></span></h4>`;
  if (!sell) h += `<h5 class="sec" data-k="s:now">Now</h5>`;
  if (sell) h += `<div class="say">Tip ore into its hopper</div>`;
  else if (q.need && !q.need.go) h += `<div class="say"><span class="pil ${q.need.bad ? "bad" : "wait"}">${esc(q.need.title)}</span></div>`;   // (what to do about it: in the list above, and in the alerts)
  else if (!q.cannot) h += `<div class="say"><span class="pil ${q.cls}">${esc(q.full || q.text)}</span></div>`;
  { const st = q ? stoodFor(m, q) : 0; if (st >= 10 && !q.leg) h += `<div class="small fl-stood ${st >= 60 ? "long" : ""}"><b>${q.code === "loader" ? "Waiting" : "Stopped"} for ${fleetAgo(st)}</b></div>`; }
  if (q && q.leg) { const d = m.run.dest, w = !(m.run.path || trip) ? "" : q.code === "drive" ? wayText(m) : `${Math.round(wayLeft(m))} m to go · ${esc(q.short.toLowerCase())}`; h += `<div class="trip"><div class="grow"><b>&#x2691; ${d && d.name ? "To " + esc(d.name) : d ? `To x ${d.x.toFixed(0)} · z ${d.z.toFixed(0)}` : "On its way"}</b>${w}${fleetBar(m, q.cls)}</div>${trip && fleetMine() ? `<button class="btn danger" data-stop="1">&#x25A0; Stop</button>` : ""}</div>`; }
  if (m.kind === "person") {   // who waits for them, and whether they may be a figure left behind
    const by = S.machines.filter((t) => t.run && personIn(t.run.why) === m.name).map((t) => nice(t.name));
    if (by.length) h += `<div class="small">${esc(by.join(", "))} ${by.length > 1 ? "wait" : "waits"} for this person</div>`;
    if (m.ignored) h += `<div class="note"><b>Trucks pass by it</b> for ${m.ignored} s more, as long as it does not move.</div>`;
    else if (m.stale) h += `<div class="note"><b>Has not moved at all for ${fleetAgo(m.still)}.</b> It may be a figure the game left behind (a player who got into a machine, or left). ${fleetMine() ? "If you are sure nobody stands there, you can let the trucks pass it for 2 minutes." : ""}</div>`;
  }
  if (movable(m) && !canGo(m)) h += `<div class="note"><b>Can't be sent:</b> ${esc(whyNot(m))}.</div>`;
  const t = []; if (!sell) t.push([kmh(m.v) + " <small>km/h</small>", "speed"]);
  const bk = q && q.bucket;
  if (bk) t.push([tons(bk.kg).replace(/ (\w+)$/, " <small>$1</small>"), bk.cap ? `in the bucket, of ${tons(bk.cap)}` : "in the bucket"]);
  else if (m.kg != null) t.push(m.kg > 50 ? [(m.kg / 1000).toFixed(1) + " <small>t</small>", "load"] : ["0 <small>t</small>", "empty"]);
  if (j && m.run) t.push([m.run.loads, "loads done"]); if (j && m.run && m.run.cycle) t.push([fmtT(m.run.cycle), "last round"]);
  if (t.length > 1 || (t.length && canGo(m))) h += `<div class="tiles">${t.map(([v, l]) => `<div><b>${v}</b>${l}</div>`).join("")}</div>`;
  if (j) h += `<h5 class="sec" data-k="s:job">Job</h5>`;
  { const tl = tipLine(m); if (tl) h += leftLoaded(m) ? `<div class="need bad"><b>Left the dump still loaded</b>${esc(fleetCap(m.run.tipFlag))}. Last tip: ${esc(tl.text)}</div>` : `<div class="tipl ${tl.cls}" data-k="tip"><b>Last tip</b> ${esc(tl.text)}${tl.ago != null ? ` <span class="muted">· ${fleetAgo(tl.ago)} ago</span>` : ""}</div>`; }
  if (j) h += `<div class="small">On <a href="#" data-gojob="${j.id}">${esc(j.name)}</a>${j.active ? (j.paused ? ", paused" : ", running") : ", stopped"}</div>`;
  if (m.loaderRun && noLoaderMod(m.loaderRun.status)) h += LOAD_YOURSELF("it for the job");
  else if (q && q.light && j) { const d = placeById(j.dig); h += `<div class="note"><b>Its bucket came up light</b> (${tons(q.bucket.kg)}${q.bucket.cap ? ` of about ${tons(q.bucket.cap)}` : ""}). The pile may be thin or used up at ${d ? esc(d.name) : "the dig"}: move the dig onto the pile, or dig out an area so it moves on by itself.</div>`; }
  const acts = machineActions(m).filter((a) => fleetMine() || /^(job|work|centre)$/.test(a.id)), more = (a) => a.grp === "more" && !sell;
  const tip = (a) => (!j || !/^(stop|send|sendto)$/.test(a.id) ? "" : isTruck(m) ? `This takes it off ${j.name}` : a.id === "stop" && j.active ? `This stops ${j.name} too` : ""), b = (a) => `<button class="btn sm ${a.pri ? "pri" : ""}" data-act="${esc(a.id)}" title="${esc(tip(a))}">${esc(a.text)}</button>`;
  h += `<h5 class="sec" data-k="s:do">Do</h5><div class="btns" style="margin-top:0">${acts.filter((a) => a.grp === "main" || (sell && a.grp !== "menu")).map(b).join("")}</div>`;
  const lab = `<button class="btn sm" data-lab="1">${ui.lab === m.name ? "Close the controls lab" : "Controls lab"}</button>`;
  if (ui.lab === m.name) h += `<div class="btns">${lab}</div>` + diggerHtml(m) + labHtml(m);
  else if (m.digger && m.digger.cannot) h += `<div class="note"><b>Can't be a job's loader:</b> ${esc(m.digger.cannot)}.</div>`;
  else if (m.digger && m.digger.state !== "done" && fleetMine()) h += `<div class="small">An excavator: press <b>Load trucks with it</b>, or choose it as a job's loader. ${m.digger.state === "asked" || m.digger.state === "running" ? "It is being set up now: " + esc(m.digger.note || "") : "The first Start sets it up by itself (about a minute: get out of it and stand 15 m clear)."}</div>`;
  if (m.kind === "dozer" && fleetMine()) h += regradeHtml(m);
  if (!sell) {
    h += fold("more", "More");
    if (folds.more) {
      h += `<div class="btns">${acts.filter(more).map(b).join("")}${ui.lab === m.name ? "" : lab}</div><div class="kv"><span>Where</span><span>x ${m.x.toFixed(1)} · z ${m.z.toFixed(1)}${m.y ? " · y " + m.y.toFixed(1) : ""}</span>`;
      h += `<span>Heading</span><span>${m.h == null ? "unknown" : m.h.toFixed(0) + "°" + (m.hKnown ? "" : " (from its tracks)")}${Math.abs(m.g) > 0.5 ? " · hinge " + m.g.toFixed(0) + "°" : ""}</span>`;
      if (m.bed != null) h += `<span>Body</span><span>${m.bed.toFixed(0)}° tipped</span>`;
      if (m.run) h += `<span>Board says</span><span>${esc(m.run.why || m.run.st)}</span>`;
      if (m.loaderRun) h += `<span>Loader</span><span>${esc(m.loaderRun.status)}</span>`;
      h += `</div>`;
    }
  }
  return h + `</div>`;
}
const labSeen = {};
// a machine offered as a job's loader: a wheel loader, or an excavator (board_digger.cpp). canLoad: one that can be chosen (an excavator
// Steady Loader cannot read, such as the game's own, is listed with the reason: m.digger.cannot)
function digsFor(m) { return m.kind === "loader" || !!m.digger; }
function canLoad(m) { return digsFor(m) && !(m.digger && m.digger.cannot); }
// its loader is an excavator that is not set up: Start sets it up first
function digNeedsSetup(j) { const m = j.loader && machine(j.loader); return !!(m && m.digger && !m.digger.cannot && m.digger.state !== "done"); }
// an excavator's setup in a few words: for the loader pickers
function digSub(m, short) {
  const d = m.digger; if (!d) return "";
  if (d.cannot) return short ? "can't load: why below" : "can't load: " + d.cannot;
  if (short) return { done: "set up", asked: "setting up", running: "setting up", failed: "setup failed" }[d.state] || "set up at Start";
  return { done: "excavator, set up", asked: "excavator, setting up", running: "excavator, setting up", failed: "excavator, its setup failed: Start tries again" }[d.state] || "excavator: sets itself up at Start (about 1 min)";
}
// "Excavator 2 loads the trucks": a job with it digging in front of it, and a load spot beside it, in one press
async function excavatorJob(m) {
  if (m.h == null) { ui.digLoader = m.name; setTool("dig"); toast(`The board can't tell which way ${nice(m.name)} faces: press on the map where its bucket should dig, a few metres in front of it, and drag away from it`); return; }
  const d = m.digger || {}, r0 = d.digFrom != null ? (d.digFrom + d.digTo) / 2 : 4.5, h = m.h, x = m.x + Math.sin(h * DEG) * r0, z = m.z + Math.cos(h * DEG) * r0;
  const r = await api("dig.here", { loader: m.name, x, z, h }); if (!r.ok) return;
  toast(`${nice(m.name)} digs in front of it and loads at the new load spot. Next: a dump spot and trucks, then Start`); folds["setup" + r.job] = true; openJob(r.job);
}
// a job whose loader is an excavator: its setup, as the card shows it (progress, why it waits, why it failed) with the one button it needs
function diggerJobHtml(j) {
  const m = j.loader && machine(j.loader), d = m && m.digger; if (!d) return "";
  const n = esc(nice(m.name));
  if (d.cannot) return `<div class="need bad"><b>${n} can't be this job's loader</b>${esc(fleetCap(d.cannot))}. Choose another loader in Setup.</div>`;
  const mine = fleetMine(), btn = (a, t, cls = "") => (mine ? `<button class="btn sm ${cls}" data-${a}="1">${t}</button>` : "");
  if (d.state === "asked" || d.state === "running" || j.settingUp) {
    const order = ["boom", "stick", "bucket", "swing"], k = d.state === "running" ? Math.max(0, order.findIndex((w) => (d.note || "").includes(w))) : -1;
    const steps = order.map((w, i) => `<i class="${i < k ? "past" : i === k ? "on wait" : ""}" title="${w}"></i>`).join("");
    return `<div class="need" data-k="digsetup"><b>Setting up ${n}${d.for != null ? ` · ${fmtT(d.for)}` : ""}</b>${d.state === "running" ? `<span class="legs" title="boom, stick, bucket, swing">${steps}</span> ` : ""}${esc(fleetCap(d.note || "asked for"))}.
      <div class="small">It moves each control a little to learn which one moves the boom, the stick, the bucket and the swing, and how far the arm reaches: about a minute. Get out of it and keep everybody 15 m away.${j.settingUp ? ` ${esc(j.name)} starts by itself when it is done.` : ""}</div><div class="btns">${btn("digcancel", "Cancel the setup")}</div></div>`;
  }
  if (d.state === "failed") return `<div class="need bad" data-k="digsetup"><b>${n}'s setup failed</b>${esc(fleetCap(d.note || "no reason given"))}. Park it on flat open ground, get out, stand 15 m clear, and try again. Its log in mods\modloader.log lists each control it tried.<div class="btns">${btn("digsetupj", "Try the setup again", "pri")}</div></div>`;
  if (d.state !== "done") return `<div class="need" data-k="digsetup"><b>${n} is not set up yet</b>Start sets it up first, then the job starts by itself. It takes about a minute: it stands on flat ground, nobody in it, everybody 15 m clear.<div class="btns">${btn("digsetupj", "Set up this excavator now: about 1 min, stand clear")}</div></div>`;
  return "";
}
function diggerHtml(m) {
  const d = m.digger; if (!d) return "";
  const j = jobOfLoader(m.name), busy = S.seated === m.name ? "Get out of it first." : j && j.active && !j.paused ? `It is running ${j.name}: pause or stop that first.` : "";
  const say = { none: "Not set up yet: its job's Start sets it up first.", asked: "Asked for: get out, stand 15 m clear, and wait.", running: "Running: keep clear, it moves each control.", done: "Set up.", failed: "The setup failed." }[d.state] || d.state;
  let h = `<div class="muted" style="margin-top:8px"><b>Excavator setup</b>. Steady Loader learns which control moves the boom, the stick, the bucket and the swing by moving each a little, and how far the arm reaches. A job's Start does this by itself the first time; here it can be run (or run again) by hand. Park it on flat open ground, get out, keep 15 m clear (it holds still while any)FBPAGE",
    R"FBPAGE(one is closer), and press the button. It takes a minute or two.</div>
    <div class="note"><b>${esc(say)}</b>${d.note ? " " + esc(d.note) : ""}</div>`;
  if (d.state === "done" && d.joints) h += `<div class="small">${d.joints.map((x) => `${esc(x.joint)}: input +${String(x.input).padStart(2, "0")}${x.sign < 0 ? " (reversed)" : ""}, ${x.degS}°/s`).join(" · ")} · reach ${(+d.reachMin).toFixed(1)} to ${(+d.reachMax).toFixed(1)} m${d.digFrom != null ? ` · it digs ${(+d.digFrom).toFixed(1)} to ${(+d.digTo).toFixed(1)} m out (Dig here puts the dig place there)` : ""}</div>`;
  if (fleetMine()) h += `<div class="btns"><button class="btn sm pri" data-digsetup="1" ${busy ? `disabled title="${esc(busy)}"` : ""}>${d.state === "done" ? "Set it up again" : "Set up the excavator"}</button>${d.state !== "none" ? `<button class="btn sm" data-digforget="1" ${busy ? "disabled" : ""}>Forget it</button>` : ""}</div>`;
  return h;
}
function labHtml(m) {
  if (!m.ctl) return `<div class="muted" style="margin-top:8px">Reading its control inputs…</div>`;
  const names = m.kind === "dozer" ? ["", "", "", "", "brake", "park", "", "", "", "", "", "", "left track", "right track"] : ["drive", "steer", "lift", "tilt", "brake", "park"];
  const dz = m.kind === "dozer";
  const j = isTruck(m) ? jobOfTruck(m.name) : jobOfLoader(m.name), no = S.seated === m.name ? "Get out of it first." : j && j.active ? `It is running ${j.name}: stop that first.` : "";   // the mod refuses these, so say it before the press
  let h = `<div class="muted" style="margin-top:8px"><b>Test the board's driving</b> (2 s, then the brakes; the log says what changed). Get out of it first, and keep 10 m clear.</div>
    <div class="btns">${[["creep", "Creep forward"], ["back", "Back up"], ["left", "Steer left"], ["right", "Steer right"]].concat(m.kind === "hauler" || m.kind === "truck" ? [["tip", "Tip body"], ["lower", "Lower body"]] : m.kind === "dozer" ? [["bladedown", "Blade down"], ["bladeup", "Blade up"]] : []).map(([w, t]) => `<button class="btn sm" data-test="${w}" ${no ? "disabled" : ""}>${t}</button>`).join("")}</div>${no ? `<div class="note">${esc(no)}</div>` : ""}
    ${dz ? `<div class="note">Regrading cuts the road with this blade, so it waits until you have checked it here: Blade up and Blade down must move the blade that way. ${S.settings && S.settings.bladeOk >= 0 ? `Checked: input +${S.settings.bladeOk.toString(16).toUpperCase().padStart(2, "0")}. <button class="btn sm" data-bladeok="0">Not right after all</button>` : `<button class="btn sm pri" data-bladeok="1" ${no ? "disabled" : ""}>The blade works: it went up and down as asked</button>`}</div>` : ""}
    <div class="muted" style="margin-top:8px">Its control inputs as the game holds them, live. Drive it yourself and see which line moves: ${dz ? "raise and lower the blade and note the line that changes, then set <b>dozer blade input = +XX</b> in mod_configs\\fleet_board.ini (<b>dozer blade reversed = true</b> if Blade up then lowers it), restart the game, and check it with Blade up and Blade down" : "tip the body and note the line that changes, then set <b>hauler tip input</b> in mod_configs\\fleet_board.ini"}. Lines that moved turn red. <button class="btn sm" data-fforget="${esc(m.name)}" title="Forget which lines moved so far">Start over</button></div><div class="lab">`;
  const seen = labSeen[m.name] || (labSeen[m.name] = m.ctl.map(() => ({ lo: Infinity, hi: -Infinity })));
  m.ctl.forEach((v, i) => {
    const s = seen[i] || (seen[i] = { lo: Infinity, hi: -Infinity }); s.lo = Math.min(s.lo, v); s.hi = Math.max(s.hi, v);
    const moved = s.hi - s.lo > 0.05, x = Math.max(-1, Math.min(1, v));
    h += `<span class="${moved ? "hot" : ""}">+${(i * 4).toString(16).toUpperCase().padStart(2, "0")}</span><span class="bar"><i style="left:${50 + Math.min(0, x) * 50}%;width:${Math.abs(x) * 50}%"></i></span><span>${v.toFixed(2)} ${names[i] ? "<span class='muted'>" + names[i] + "</span>" : ""}</span>`;
  });
  return h + `</div>`;
}
// a dozer regrading a road: the job for this dozer, or a form to make one
// a dozer's card: how its regrade goes. The form to start one is on the road's card (Road work), where the road and the stretch are
function regradeHtml(m) {
  const all = (S.regrades || []).filter((x) => x.machine === m.name), g = all.find((x) => x.active) || all[all.length - 1];
  const cm = (v) => (v * 100).toFixed(0) + " cm", road = g && roadById(g.road);
  let h = `<div class="rg" style="margin-top:10px">`;
  if (g) {
    h += `<div class="kv"><span>${esc(g.name)}</span><span>${esc(g.active ? g.why || g.phase : g.why || "stopped")}</span>`;
    if (g.cond != null) h += `<span>Road</span><span>${Math.round(g.cond)}% condition</span>`;
    if (g.hi != null) h += `<span>Off the target</span><span>${cm(g.hi)} high, ${cm(g.lo)} low at worst (was ${cm(g.firstHi)}, ${cm(g.firstLo)})${g.lowered > 0.004 ? ` · line lowered ${cm(g.lowered)} for earth` : ""}</span>`;
    if (g.balance) h += `<span>Earth</span><span>${esc(g.balance)}</span>`;
    h += `</div><div class="btns">${g.active ? `<button class="btn sm danger" data-rgstop="${g.id}">&#x25A0; Stop regrading</button>` : `<button class="btn sm" data-rgdel="${g.id}">Forget this regrade</button>`}${road ? `<button class="btn sm" data-rgroad="${road.id}">${g.active ? "Its road" : "Regrade again…"}</button>` : ""}</div>`;
  } else h += `<div class="muted">To grade, regrade, clear or roll a road, open the road (or right-click it): its card has <b>Road work</b>.</div>`;
  return h + `</div>`;
}
function placeOptions(kind, cur, from) {
  const ps = S.places.filter((p) => p.kind === kind || (kind === "dump" && p.kind === "fill"));
  return `<option value="0">${ps.length ? "— pick —" : "none yet"}</option>` + ps.map((p) => `<option value="${p.id}" ${p.id === cur ? "selected" : ""}>${esc(p.name)}${from && from.id !== p.id ? ` · ${Math.round(Math.hypot(p.x - from.x, p.z - from.z))} m from ${esc(from.name)}` : ""}</option>`).join("");
}
// What this page has seen the jobs do since it was opened. Times are the site's own clock, and only while the job runs.
const jobSeen = new Map(), truckSeen = new Map();
const JOB_LEGS = ["to load", "loading", "to dump", "tipping"];
function legOf(m) {   // 0 driving to load, 1 being loaded, 2 driving to tip, 3 tipping; null: not under way
  const r = m && m.run; if (!r) return null;
  const st = r.st || ""; if (/^loading/.test(st)) return 1; if (/tip|lower|dumping/.test(st)) return 3; if (/to dump|hauling/.test(st)) return 2; if (/to load/.test(st)) return 0;
  const w = truckSeen.get(m.name); return st === "blocked" || st === "stuck" ? (w && w.leg != null ? w.leg : m.kg > 500 ? 2 : 0) : null;
}
function watchJobs() {
  if (!connected) return;
  for (const j of S.jobs) {
    const on = j.active && !j.paused; let w = jobSeen.get(j.id);
    if (!w || S.t < w.t) jobSeen.set(j.id, w = { run: 0, t: S.t, loads: 0, last: j.loads, stir: 0, on });
    if (w.on && on) w.run += S.t - w.t;
    if (j.loads < w.last) w.last = j.loads;   // counted from nought again
    w.loads += j.loads - w.last; w.last = j.loads; if (on && !w.on) w.stir = w.run; w.on = on; w.t = S.t;
    for (const n of j.trucks) {
      const m = machine(n); if (!m || !m.run) continue;
      let q = truckSeen.get(n); if (!q || q.job !== j.id) truckSeen.set(n, q = { job: j.id, tips: [], loads: m.run.loads, leg: null, moved: w.run });
      const leg = legOf(m); if (m.run.st !== "blocked" && leg != null) q.leg = leg;
      if (m.run.loads > q.loads) q.tips.push(w.run); q.loads = m.run.loads; if (q.tips.length > 8) q.tips.shift();
      if (!on || Math.abs(m.v) > .3 || leg === 1 || leg === 3 || m.run.planning) { q.moved = w.run; if (leg != null && m.run.st !== "blocked") w.stir = w.run; }
    }
  }
}
setInterval(watchJobs, 1000);
// Loads an hour: each truck's own time from tip to tip, added up, so three trucks tipping in a row do not look like a rush.
function jobRate(j) {
  const w = jobSeen.get(j.id); if (!w) return null;
  const times = [], once = [];
  for (const n of j.trucks) {
    const q = truckSeen.get(n); if (!q || q.job !== j.id || !q.tips.length) continue;
    const k = q.tips.length, since = w.run - q.tips[k - 1]; const lap = (machine(n) || { run: {} }).run.cycle;   // its first round as the mod timed it, until this page has seen two tips
    if (k < 2) { if (lap) times.push(Math.max(lap, since)); else once.push(since); } else times.push(Math.max((q.tips[k - 1] - q.tips[0]) / (k - 1), since));
  }
  if (!times.length) return null;
  const slow = Math.max(...times); return 3600 * [...times, ...once.map((s) => Math.max(slow, s))].reduce((a, t) => a + 1 / Math.max(t, 20), 0);
}
const JOB_WHO = () => S.machines.map((m) => m.name).filter((n) => /[_\d]/.test(n)).sort((a, b) => b.length - a.length);
function jobWords(s) {   // the mod's words with the machines' shown names in them
  s = String(s || ""); for (const n of JOB_WHO()) s = s.replace(new RegExp(`(^|[^\\w])${n.replace(/[^\w]/g, "\\$&")}(?!\\w)`, "g"), (_, a) => a + nice(n));
  return s.charAt(0).toUpperCase() + s.slice(1);
}
const joinNames = (a) => (a.length < 2 ? a.join("") : a.slice(0, -1).join(", ") + " and " + a[a.length - 1]);
// what holds a running job up, in plain words: [{bad, title, why, trucks}]
function jobHolds(j) {
  const out = [], w = jobSeen.get(j.id), still = [];
  const put = (bad, names, what, why) => { const o = out.find((q) => q.what === what && q.why === why); if (o) o.trucks.push(...names); else out.push({ bad, trucks: [...names], what, why }); };
  if (j.active && !j.paused) for (const n of j.trucks) {
    const m = machine(n); if (!m) { put(true, [n], "not on the site", "The job goes on without it."); continue; }
    const r = m.run || {}, q = truckSeen.get(n);
    if (S.seated === n) put(false, [n], "driven by you", "The board takes it back when you get out.");
    else if (!canGo(m) && m.drivable === false) put(true, [n], "not able to work", jobWords(whyNot(m)) + ".");
    else if (runColor(m) === "#c0392b") put(true, [n], "stuck", jobWords(r.why) + ".");
    else if (q && w && w.run - q.moved > 45 && /waiting|giving way/.test(r.why || "") && !/waiting for Send|set off/.test(r.why)) still.push([n, m, w.run - q.moved, /its turn/.test(r.why)]);   // [name, machine, seconds, only queueing]
  }
  const dead = w && w.run - w.stir > 45;   // a queue is normal while some other truck of the job moves, loads or tips
  const long = still.filter((q) => dead || !q[3]), behind = (q) => long.find((o) => o !== q && machine(q[0]).run.why.includes(o[0])), roots = long.filter((q) => !behind(q));
  const words = (m) => jobWords(m.run.why.replace(/^waiting: /, "")), mins = (s) => (s < 60 ? "" : ` for ${Math.floor(s / 60)} min`);
  if (long.length && !roots.length && !out.length) out.push({ bad: true, trucks: long.map((q) => q[0]), title: `${joinNames(long.map((q) => nice(q[0])))} wait for each other`, why: long.map((q) => nice(q[0]) + ": " + words(q[1]).replace(/^./, (c) => c.toLowerCase())).join(". ") + ". Take one of them off the job, or drive it clear yourself.", what: "waiting" });
  for (const q of roots) { const n = long.filter((o) => behind(o) === q).map((o) => nice(o[0])); put(false, [q[0]], q[2] < 60 ? "standing still" : "stopped" + mins(q[2]), words(q[1]) + "." + (n.length ? ` ${joinNames(n)} wait${n.length > 1 ? "" : "s"} for it.` : "")); }
  const lm = j.active && !j.paused && j.loader && machine(j.loader), ln = lm && lm.loaderRun && loaderNeed(lm, j);
  if (ln) out.push({ bad: ln.bad, trucks: [], title: ln.title, why: ln.why, show: j.loader, place: ln.place });
  else if (j.active && !j.paused && j.loader && !noLoaderMod(j.loaderStatus) && /can ?not|can't|stuck|stopped|not installed/.test(j.loaderStatus || "")) out.push({ bad: true, trucks: [], title: `${nice(j.loader)} is held up`, why: jobWords(j.loaderStatus) + ".", show: j.loader });
  if (j.active && !j.paused && !j.trucks.length) out.push({ bad: false, trucks: [], title: "No trucks on this job", why: "Put one or more on it below.", add: true });
  for (const o of out) { if (!o.title) o.title = `${joinNames(o.trucks.map(nice))} ${/^stopped/.test(o.what) ? "has" : o.trucks.length > 1 ? "are" : "is"} ${o.what}`; }
  return out.sort((a, b) => b.bad - a.bad);
}
let freshJob = 0;   // the job made last on this page: first in the list while it is being set up
const handLoad = new Set();   // jobs where the player said: I load the trucks myself
async function newJob() {
  const ls = S.machines.filter((m) => canLoad(m)), free = ls.filter((m) => !jobOfLoader(m.name));
  const r = await api("job.set", ls.length === 1 && free.length === 1 ? { loader: free[0].name } : {}); if (!r.ok) return;
  freshJob = r.id; folds["setup" + r.id] = true; openJob(r.id);
}
async function jobAct(id, op) {
  const r = await api(op, { id }); if (!r.ok) return;
  if (op === "job.start" && r.settingUp) { const j = jobById(id); toast(`${j ? nice(j.loader) : "The excavator"} is being set up first (about a minute: get out of it and stand 15 m clear). The job starts by itself after`); return; }
  if (op === "job.start") { folds["setup" + id] = false; folds["trk" + id] = false; if (ui.pick && ui.pick.job === id) cancelPick(); }
}
// trucks as buttons that stay where they are: press to put one on the job, press again to take it off
function truckChips(j) {
  const on = (m) => j.trucks.includes(m.name), no = (m) => m.drivable === false, from = S.places.find((p) => p.id === j.load), full = j.trucks.length >= 8;
  const all = S.machines.filter(isTruck).sort((a, b) => no(a) - no(b) || (a.kind > b.kind) - (a.kind < b.kind) || a.name.localeCompare(b.name, "en", { numeric: true }));
  if (!all.length) return `<div class="muted">No trucks on this site yet.</div>`;
  const free = all.filter((m) => m.kind === "hauler" && !jobOfTruck(m.name) && !no(m)), picking = ui.pick && ui.pick.job === j.id && ui.pick.field === "truck";
  let h = `<div class="jchips">`;
  for (const m of all) {
    const o = jobOfTruck(m.name), sub = on(m) ? "on this job" : no(m) ? "can't be driven" : o ? "on " + o.name : from ? Math.round(Math.hypot(m.x - from.x, m.z - from.z) / 10) * 10 + " m away" : m.kind;
    h += `<button class="jchip ${no(m) ? "no" : ""}" data-jtruck="${esc(m.name)}" aria-pressed="${on(m)}" ${full && !on(m) ? "disabled" : ""} title="${esc(no(m) ? whyNot(m) : on(m) ? "Take it off the job" : o ? `Put it on this job (takes it off ${o.name})` : "Put it on this job")}"><span class="dot" style="background:${hueOf(m)}"></span><span class="t"><b>${esc(nice(m.name))}</b>${esc(sub)}</span></button>`;
  }
  h += `</div><div class="btns">${free.length > 1 && !full ? `<button class="btn sm" data-jall="1">+ All ${free.length} free haulers</button>` : ""}${picking ? `<button class="btn sm pri" data-jcancel="1">Done picking</button>` : `<button class="btn sm" data-pick="truck">&#x2316; Click them on the map</button>`}</div>`;
  return h + (full ? `<div class="muted" style="margin-top:4px">8 trucks is t)FBPAGE",
    R"FBPAGE(he most a job can have.</div>` : "");
}
// the way to a job that can start: loader, dig, load spot, dump spot, trucks, Start
function jobSteps(j, loaders) {
  const pl = (f) => S.places.find((p) => p.id === j[f]), hand = !j.loader && (handLoad.has(j.id) || !!pl("load") || j.trucks.length > 0 || j.active || !loaders.some(canLoad));
  return [
    { f: "loader", name: "Loader", done: !!j.loader || hand, val: j.loader ? nice(j.loader) : "none, you load by hand" },
    { f: "dig", name: "Dig", skip: !j.loader, done: !!pl("dig"), val: (pl("dig") || {}).name },
    { f: "load", name: "Load spot", done: !!pl("load"), val: (pl("load") || {}).name },
    { f: "dump", name: "Dump spot", done: !!pl("dump"), val: (pl("dump") || {}).name },
    { f: "truck", name: "Trucks", done: j.trucks.length > 0, val: j.trucks.length > 2 ? j.trucks.length + " trucks" : joinNames(j.trucks.map(nice)) },
  ].filter((s) => !s.skip);
}
const STEP_HELP = {
  loader: "Which loader digs and fills the trucks? An excavator works too: it digs in front of where it stands, and the first Start sets it up (about a minute).",
  dig: "Press where the bucket meets the pile, then drag towards the pile. The board puts a load spot beside it.",
  load: "Where a truck stands to be loaded: press at its front, drag the way it drives in.",
  dump: "Where a truck tips: press where its front stops, drag the way it drives in. The load goes out behind it.",
  truck: "Which trucks carry it? Press as many as you like.",
};
// a dump at a feeder, the sell site or a crusher: the board finds where the trucks stand to tip into it (place.toplant)
const isPlant = (m) => /feeder|crusher|screener/.test(m.name);
function plantButtons() {
  const ps = S.machines.filter(isPlant); if (!ps.length) return "";
  return `<div class="btns" style="margin-top:6px">${ps.map((m) => `<button class="btn sm" data-jplant="${esc(m.name)}" title="The board finds where a truck backs up to it and tips: the side with a level pad and a way in, lined up through its middle, the tail over the drop">Tip into ${isSell(m) ? "the sell site" : esc(nice(m.name))}</button>`).join("")}</div>`;
}
function jobSetupHtml(j, loaders, missing) {
  const steps = jobSteps(j, loaders), now = steps.find((s) => !s.done), pl = (f) => S.places.find((p) => p.id === j[f]);
  let h = `<ol class="jg">`;
  steps.forEach((s, i) => {
    const key = "jed" + j.id + s.f, picking = ui.pick && ui.pick.job === j.id && ui.pick.field === s.f;
    const open = picking || s === now || (folds[key] === undefined ? s.f === "truck" && !j.active && !now : folds[key]);
    h += `<li class="${s.done ? "done" : s === now ? "now" : ""} ${picking ? "picking" : ""}"><span class="n">${s.done ? "&#x2713;" : i + 1}</span><div class="b"><div class="hd"><b>${s.name}</b><span class="v">${s.done ? esc(s.val) : s === now ? "next" : ""}</span>${s === now || picking ? "" : `<button class="btn sm" data-jedit="${s.f}" aria-expanded="${!!open}" aria-label="${s.done ? "Change" : "Set"}: ${s.name}">${open ? "Close" : s.done ? "Change" : "Set"}</button>`}</div>`;
    if (open) {
      h += `<div class="bd">`;
      if (s.f === "loader") {
        const gone = j.loader && !loaders.some((m) => m.name === j.loader);
        h += `<div class="muted">${STEP_HELP.loader}</div><div class="jchips">${loaders.map((m) => { const o = jobOfLoader(m.name), no = !canLoad(m), sub = (m.name === j.loader ? "on this job" : o ? "on " + o.name : "free") + (m.digger ? " · " + digSub(m, true) : ""); return `<button class="jchip ${no ? "no" : ""}" data-jloader="${esc(m.name)}" aria-pressed="${m.name === j.loader}" ${no ? "disabled" : ""} title="${esc(no ? "Can't load: " + m.digger.cannot : m.digger ? "An excavator: it digs in front of it and swings to the truck beside it. The first Start sets it up (about a minute)" : "")}"><span class="dot" style="background:${hueOf(m)}"></span><span class="t"><b>${esc(nice(m.name))}</b>${esc(no ? digSub(m, true) : sub)}</span></button>`; }).join("")}${gone ? `<button class="jchip no" aria-pressed="true" disabled><span class="t"><b>${esc(nice(j.loader))}</b>not here now</span></button>` : ""}<button class="jchip" data-jloader="" aria-pressed="${!j.loader && s.done}"><span class="t"><b>No loader</b>I load them myself</span></button></div>${loaders.filter((m) => !canLoad(m)).map((m) => `<div class="muted small">${esc(nice(m.name))} can't load: ${esc(m.digger.cannot)}.</div>`).join("")}`;
      } else if (s.f === "truck") h += `<div class="muted">${STEP_HELP.truck}</div>` + truckChips(j);
      else {
        const from = s.f === "load" ? pl("dig") : s.f === "dump" ? pl("load") : null, have = S.places.filter((p) => p.kind === s.f || (s.f === "dump" && p.kind === "fill")).length, sell = s.f === "dump" && S.machines.some(isSell);
        h += `<div class="muted">${s.f === "dig" && pl("load") ? "Press where the bucket meets the pile, then drag towards the pile." : STEP_HELP[s.f]}</div>`;
        if (picking) h += `<div class="jpick"><b>Now on the map:</b> ${ui.tool === "fill" ? "drag a box, or click the corners of the area" : "press and drag"}${have ? ", or click a " + PICK_NAME[s.f] + " that is there" : ""}.<div class="btns"><button class="btn sm" data-jcancel="1">Cancel</button>${sell ? `<button class="btn sm" data-jsell="1">Show the sell site</button>` : ""}</div></div>`;
        else h += `<div class="btns"><button class="btn sm pri" data-pick="${s.f}">&#x2316; ${s.done ? "Pick another on the map" : "Place it on the map"}</button>${s.f === "dump" ? `<button class="btn sm" data-pickfill="1" title="An area: the loads are spread over it, a spot at a time">Mark a fill site</button>` : ""}${sell ? `<button class="btn sm" data-jsell="1">Show the sell site</button>` : ""}</div>${s.f === "dump" ? plantButtons() : ""}`;
        if (have) h += `<div class="field" style="margin-top:6px"><span class="muted">or use</span><select data-jf="${s.f}" aria-label="${s.name}">${placeOptions(s.f, j[s.f], from)}</select></div>`;
      }
      h += `</div>`;
    }
    if (pl(s.f)) h += groundNote(pl(s.f));
    h += `</div></li>`;
  });
  if (!j.active) h += `<li class="${missing.length ? "" : "now"}"><span class="n">${steps.length + 1}</span><div class="b"><div class="hd"><b>Start</b><span class="v">${missing.length ? (missing.length > 1 ? "once the steps above are done" : "needs " + missing[0]) : j.trucks.length ? "all set" : "trucks can come later"}</span></div>${missing.length || j.settingUp ? "" : `<div class="bd"><button class="btn go jstart" data-jact="job.start">&#x25B6; ${digNeedsSetup(j) ? "Set up " + esc(nice(j.loader)) + ", then start" : "Start " + esc(j.name)}</button></div>`}</div></li>`;
  h += `</ol>`;
  if (j.loader) h += `<div class="field small" style="margin-top:8px"><span>Fill each truck with</span><input type="number" min="1" max="20" value="${j.buckets}" data-jf="buckets" aria-label="Buckets per truck" style="width:56px"><span>buckets</span></div>`;
  h += manualJobHtml(j);
  return h + `<div class="btns"><button class="btn danger sm" data-jdel="1">Delete this job</button></div>`;
}
// dig, load, dump side by side, each with who is there or on the way
function jobFlowHtml(j) {
  const pl = (f) => S.places.find((p) => p.id === j[f]), run = j.active && !j.paused, at = [[], [], [], []];
  if (run) for (const n of j.trucks) { const l = legOf(machine(n)); if (l != null) at[l].push(n); }
  const who = (here, doing, way) => (here.length ? `<span class="pil go">${esc(joinNames(here.map(nice)))} ${doing}</span>` : way.length ? `${way.length} on the way` : run ? "no truck near" : "");
  const box = (f, none, sub) => { const p = pl(f); return `<${p ? `button data-jsee="${p.id}" title="Show it on the map"` : "div"} class="st ${p ? "" : "none"}" style="--c:${PLACE_COLOR[f]}"><b>${p ? esc(p.name) : none}</b>${sub}</${p ? "button" : "div"}>`; };
  const arr = `<div class="arr">&#x2192;</div>`;
  return `<div class="jflow ${j.loader ? "" : "two"}">${j.loader ? box("dig", "No dig place", esc(nice(j.loader)) + siteSub(j)) + arr : ""}${box("load", "No load spot", who(at[1], "loading", at[0]) || (j.loader ? "" : "you load the trucks"))}${arr}${box("dump", "No dump spot", who(at[3], "tipping", at[2]))}</div>`;
}
// its last tip in one line: what went out, what stayed in, how far off the mark's line, line-ups. cls: bad when load stayed in
function tipLine(m) {
  const k = m && m.run && m.run.tip; if (!k) return null;
  const t = (x) => (x / 1000).toFixed(1) + " t", a = [];
  if (k.carried != null) a.push((k.weighed ? "" : "about ") + t(k.carried) + " out");
  if (k.left != null && k.left > 150) a.push(t(k.left) + " stayed in");
  if (k.side != null) a.push(`${Math.abs(k.side).toFixed(2)} m off the line${k.turn ? `, ${Math.abs(k.turn).toFixed(1)}° crooked` : ""}`);
  if (k.lineups) a.push(`lined up ${k.lineups === 1 ? "once" : k.lineups + " times"}`);
  if (k.retries) a.push(`tipped ${k.retries + 1} times`);
  if (k.misses) a.push("off the mark");
  const bad = !!m.run.tipFlag || k.flagged;
  return { cls: bad ? "bad" : "go", text: (bad && m.run.tipFlag ? fleetCap(m.run.tipFlag) + " · " : "") + (a.join(" · ") || "done"), ago: k.ago };
}
function jobTruckRow(j, t, holds) {
  const m = machine(t), run = j.active && !j.paused, held = holds.find((o) => o.trucks.includes(t)), leg = run ? legOf(m) : null, r = (m && m.run) || {}, q = m ? stateOf(m) : { cls: "bad", text: "Not on the site" };
  let text = q.short || q.text, cls = q.cls;
  if (q.code === "drive" && run) { const d = wayLeft(m); if (d > 20) text += ` · ${Math.round(d / 10) * 10} m to go`; }
  if (held) { cls = held.bad ? "bad" : "wait"; text = q.working && q.short && !/^(stuck|not able|not on)/.test(held.what) ? `${q.short} · ${held.what}` : fleetCap(held.what); }
  const hue = m ? hueOf(m) : KIND_COLOR.hauler, tl = m && tipLine(m), off = leftLoaded(m);
  return `<div class="tr jt ${ui.sel && ui.sel.type === "machine" && ui.sel.id === t ? "sel" : ""}" data-k="t:${esc(t)}" style="--hue:${hue}"><button class="jgo" data-jshow="${esc(t)}" title="Show ${esc(nice(t))} on the map"><span class="dot" style="background:${hue}"></span><span class="grow"><b>${esc(nice(t))}</b>${leg == null ? "" : `<span class="legs" title="${JOB_LEGS[leg]}">${JOB_LEGS.map((_, i) => `<i class="${i === leg ? "on " + cls : i < leg ? "past" : ""}"></i>`).join("")}</span>`}<span class="sub"><span class="pil ${cls}">${esc(text)}</span></span>${off ? `<span class="sub tipl bad">Left the dump loaded: ${esc(r.tipFlag)}</span>` : tl && tl.cls === "bad" ? `<span class="sub tipl ${tl.cls}" title="Its last tip">Last tip: ${esc(tl.text)}</span>` : ""}</span>${r.loads ? `<span class="ld" title="${esc([r.cycle ? "Last round " + fmtT(r.cycle) : "", tl ? "Last tip: " + tl.text : ""].filter(Boolean).join(" · "))}"><b>${r.loads}</b> load${r.loads === 1 ? "" : "s"}</span>` : ""}</button>${r.st === "loading" ? `<button class="btn sm ${j.loader && !/waiting for Send/.test(r.why || "") ? "" : "pri"}" data-send="${esc(t)}" title="It is loaded: let it drive to the dump spot">Loaded, go tip</button>` : ""}<button class="x" data-rm="${esc(t)}" title="Take it off the job" aria-label="Take ${esc(nice(t))} off the job">&times;</button></div>`;
}
function jobsHtml() {
  const loaders = S.machines.filter((m) => digsFor(m));
  if (!S.jobs.length) return connected || everConnected ? `<div class="card jfirst"><h4>Set up your first job</h4><p>A job keeps trucks going round by themselves: loaded at one place, tipped at another.</p>
    <ol><li style="--c:${PLACE_COLOR.dig}"><b>Dig</b> where the loader takes from the pile</li><li style="--c:${PLACE_COLOR.load}"><b>Load spot</b> where trucks stand to be loaded</li><li style="--c:${PLACE_COLOR.dump}"><b>Dump spot</b> where they tip</li><li style="--c:var(--ink)"><b>Trucks</b> and then Start</li></ol>
    <button class="btn pri jstart" data-newjob="1">+ New job</button><div class="muted" style="margin-top:8px">It takes you through it step by step. Nothing drives until you press Start.</div></div>` : `<div class="empty">Waiting for the game…</div>`;
  let h = `<div class="btns" style="margin:2px 0 6px"><button class="btn pri" data-newjob="1">+ New job</button>${loaders.some(canLoad) ? `<button class="btn" data-digtool="1" title="Drag on the map towards the pile: the board makes the job and a load spot beside the dig">Dig here…</button>` : ""}</div>`;
  const rank = (j) => (j.active ? (j.paused ? 1 : 0) : j.id === freshJob ? -1 : 2);
  for (const j of [...S.jobs].sort((a, b) => rank(a) - rank(b) || a.id - b.id)) h += jobCardHtml(j, loaders);
  return h + jobsMoreHtml();
}
// one haul job, whole: its name and state, its buttons, the flow, its trucks, what holds it, Performance, trucks, Route, Setup
function jobCardHtml(j, loaders) {
  let h = "";
  const run = j.active && !j.paused, pl = (f) => S.places.find((p) => p.id === j[f]);
  const missing = [!pl("load") && "a load spot", !pl("dump") && "a dump spot", j.loader && !pl("dig") && "a dig place", !j.trucks.length && !j.loader && "a truck"].filter(Boolean);
  const key = "setup" + j.id; if (folds[key] === undefined && !j.active && (missing.length || !j.trucks.length)) folds[key] = true;   // and it stays open until Start, or until it is closed
  const setup = !!folds[key], holds = jobHolds(j), bad = holds.some((o) => o.bad), steps = jobSteps(j, loaders), left = steps.filter((s) => !s.done).length;
  const chip = `<span class="chip ${run ? (bad ? "bad" : holds.length ? "wait" : "go") : j.paused ? "wait" : ""}">${run ? (holds.length ? "held up" : "running") : j.settingUp ? "setting up the excavator" : j.paused ? "paused" : left ? "setting up" : j.loads ? "stopped" : "ready"}</span>`;
  // its buttons stay where they are: first the one that starts or pauses it, then Finish & park, then Stop
  const go = (a, t, cls = "", tt = "") => `<button class="btn sm ${cls}" data-jact="${a}" ${tt ? `title="${tt}"` : ""}>${t}</button>`, off = (t) => `<button class="btn sm" disabled>${t}</button>`;
  const acts = !j.active ? (j.settingUp ? go("job.stop", "&#x25A0; Don't start", "", "Cancel the excavator's setup; the job does not start") : missing.length ? "" : go("job.start", digNeedsSetup(j) ? "&#x25B6; Set up, then start" : "&#x25B6; Start", "go", digNeedsSetup(j) ? `${nice(j.loader)} is set up first (about a minute), then the job starts by itself` : ""))
    : j.paused ? go("job.resume", "&#x25B6; Go on", "go") + off("Finish &amp; park") + go("job.stop", "&#x25A0; Stop")
    : j.draining ? go("job.start", "&#x25B6; Keep going", "go", "Keep running instead of parking") + off("Parking…") + go("job.stop", "&#x25A0; Stop now")
    : go("job.pause", "&#x275A;&#x275A; Pause") + go("job.drain", "Finish &amp; park", "", "Let loaded trucks finish dumping, then park the fleet") + go("job.stop", "&#x25A0; Stop");
  h += `<div class="card jcard ${run ? "active" : ""}" data-job="${j.id}" data-k="j:${j.id}"><h4><input value="${esc(j.name)}" data-jname="${j.id}" aria-label="job name">${chip}</h4>${acts ? `<div cl)FBPAGE",
    R"FBPAGE(ass="btns jacts" data-k="acts">${acts}</div>` : ""}` + (j.active && !j.paused ? "" : diggerJobHtml(j));
  if (!setup || j.active) {
    h += jobFlowHtml(j);
    if (j.draining) h += `<div class="loaderline"><b>Finishing shift:</b> trucks are dumping their current loads and parking.</div>`;
    for (const o of holds) h += `<div class="need ${o.bad ? "bad" : ""}"><b>${esc(o.title)}</b>${esc(o.why)}${o.trucks.length || o.show || o.add ? `<div class="btns">${o.add ? `<button class="btn sm pri" data-jadd="1">Add trucks</button>` : ""}${o.place && placeById(o.place) ? `<button class="btn sm pri" data-p="${o.place}">Show ${esc(placeById(o.place).name)}</button>` : ""}${o.trucks.length || o.show ? `<button class="btn sm" data-jshow="${esc(o.show || o.trucks[0])}">Show it</button>` : ""}${o.trucks.length === 1 ? `<button class="btn sm" data-rm="${esc(o.trucks[0])}">Take it off the job</button>` : ""}</div>` : ""}</div>`;
    for (const t of j.trucks) h += jobTruckRow(j, t, holds);
    if (j.loader && j.active && noLoaderMod(j.loaderStatus)) h += LOAD_YOURSELF(esc(nice(j.loader)));
    else if (j.loader && j.active) { const lm = machine(j.loader), ls = lm && lm.loaderRun && digsFor(lm) ? stateOf(lm) : null, b = ls && ls.bucket; h += `<div class="loaderline ${ls && ls.light ? "light" : ""}"><b>${esc(nice(j.loader))}:</b> ${esc(ls && ls.full ? ls.full : jobWords(loaderWords(j.loaderStatus)))}${b && b.cap ? bucketBar(b, ls.light) : ""}</div>`; }
    if ((j.oreNote || j.digMoved) && j.loader) h += `<div class="loaderline"><b>Dig place:</b> ${esc([j.oreNote, j.digMoved].filter(Boolean).map(oreWords).join("; "))}</div>`;   // ore first, and nothing to dig there (board_site.cpp)
    if (!setup) for (const f of ["dig", "load", "dump"]) if (pl(f)) h += groundNote(pl(f));
    if (missing.length && !j.active) h += `<div class="muted" style="margin-top:6px">Needs ${missing.join(", ")} before it can start.</div>`;
    // how it goes: loads, the rate, where the time went, how the tips went, and the CSV
    const w = jobSeen.get(j.id), rate = jobRate(j), st = j.stats && j.stats.totalS >= 15 ? j.stats : null, tp = j.tips && j.tips.n ? j.tips : null, pk = "perf" + j.id;
    if (j.active || j.loads || st || tp) {
      h += fold(pk, "Performance", `${j.loads} load${j.loads === 1 ? "" : "s"}${rate ? ` · ${rate < 10 ? rate.toFixed(1) : Math.round(rate)} an hour` : ""}${tp && tp.flagged ? ` · ${tp.flagged} tip${tp.flagged === 1 ? "" : "s"} to check` : ""}`);
      if (folds[pk]) {
        h += `<div class="tiles"><div><b>${j.loads}</b>load${j.loads === 1 ? "" : "s"} done</div><div title="${w ? `This page has watched the job run for ${fmtT(w.run)} and seen ${w.loads} load${w.loads === 1 ? "" : "s"}.` : ""}"><b>${rate ? (rate < 10 ? rate.toFixed(1) : Math.round(rate)) : "&ndash;"}</b>${rate ? "loads an hour" : "loads an hour, once a truck has tipped"}</div></div>`;
        if (j.kpi) h += jobKpiHtml(j);
        else if (st) { h += `<div class="muted small" style="margin:6px 0">Moving ${st.drivePct}% · Load ${st.loadPct}% · Dump ${st.dumpPct}%${st.lanePct ? ` · One-lane ${st.lanePct}%` : ""}${st.blockedPct ? ` · Blocked ${st.blockedPct}%` : ""}</div>`; if (st.advice) h += `<div class="loaderline">${esc(st.advice)}</div>`; }
        if (tp) h += `<div class="kv jtips"><span>Tips</span><span>${tp.n}${tp.flagged ? ` · <b class="bad-t">${tp.flagged} to check</b>` : ""}${tp.retries ? ` · ${tp.retries} tipped again` : ""}${tp.misses ? ` · ${tp.misses} off the mark` : ""}</span>${tp.leftKg > 150 ? `<span>Stayed in</span><span>${(tp.leftKg / 1000).toFixed(1)} t in all</span>` : ""}${tp.sideAvg != null ? `<span>Off the line</span><span>${tp.sideAvg} m on average, ${tp.sideMax} m at most · ${tp.turnAvg}° crooked on average</span>` : ""}${tp.lineups ? `<span>Line-ups</span><span>${tp.lineups}</span>` : ""}</div>`;
        h += `<div class="btns"><a class="btn sm" href="/api/stats.csv${team.token ? "?t=" + encodeURIComponent(team.token) : ""}" download="fleet_stats.csv">Times as a spreadsheet (CSV)</a></div>`;
      }
    }
    if (!setup) { const tk = "trk" + j.id; h += fold(tk, "Add or take off trucks", `${j.trucks.length} on it`) + (folds[tk] ? truckChips(j) : ""); }
  }
  if ((pl("load") && pl("dump")) || (j.route && (j.route.toDump || j.route.toLoad))) { const rk = "route" + j.id, rt = j.route || {}; h += fold(rk, "Route", rt.toDump || rt.toLoad ? `drawn${(j.routeWarn || []).length ? " · check it" : ""}` : "the planner's way") + (folds[rk] ? jobRouteHtml(j) : ""); }
  h += fold(key, j.active || !left ? "Setup" : "Setting it up", left ? `${steps.length - left} of ${steps.length} done` : "");
  if (setup) h += jobSetupHtml(j, loaders, missing);
  h += `</div>`;
  return h;
}
// under the jobs: road works and rolling, each folded to one line until there is a job of its kind (or it is opened)
const moreSeen = {};
function jobsMoreHtml() {
  const W = S.works || {}, wj = (W.jobs || []).length, wr = W.roads || [], rj = (S.rolls || []).length, n = (k, w) => `${k} ${w}${k === 1 ? "" : "s"}`;
  const part = (key, title, count, right, html) => {
    if (!html) return "";
    if (count > (moreSeen[key] || 0)) folds[key] = true; moreSeen[key] = count;
    return fold(key, title, right).replace('class="fold"', 'class="fold more3"') + (folds[key] ? html : "");
  };
  const worst = wr.length ? Math.round(Math.min(...wr.map((r) => r.cond))) : null;
  return part("works", "Road works", wj, [wj ? n(wj, "job") : "no job", worst != null ? `worst road ${worst}%` : ""].filter(Boolean).join(" · "), worksHtml())
    + part("rolls", "Rolling roads", rj, rj ? n(rj, "job") : "no job", rollsHtml());
}
// ---- operator KPIs (board.cpp KpiJ): dumps an hour over 15 min, 60 min and since the start against the target, tonnes an hour, where
// each truck's cycle goes, what the loader does, and what holds the job back. Shown in a job's Performance
const KPI_TARGET = 12;
const KPI_PH = [["Loading", "--k1"], ["Waiting near load", "--k2"], ["Hauling loaded", "--k3"], ["At the dump", "--k4"], ["Coming back", "--k5"], ["Waiting elsewhere", "--k6"]];
const KPI_LO = [["Digging", "--k1"], ["At a truck", "--k2"], ["Waiting for a truck", "--k3"], ["Held up or stopped", "--k4"], ["Other", "--k5"]];
const kpiMin = (s) => (s < 90 ? `${Math.round(s)} s` : `${Math.round(s / 60)} min`);
function kpiStack(parts, names, tip) {   // a stacked bar of seconds, one colour a part, its share and time on hover
  const tot = parts.reduce((a, b) => a + b, 0); if (tot < 1) return `<div class="ks"></div>`;
  return `<div class="ks" title="${esc(tip || "")}">${parts.map((v, i) => (v / tot >= 0.005 ? `<i style="flex:${v} 0 0;background:var(${names[i][1]})" title="${esc(`${names[i][0]}: ${Math.round((100 * v) / tot)}% (${kpiMin(v)})`)}"></i>` : "")).join("")}</div>`;
}
const kpiLegend = (names, parts) => { const tot = parts ? parts.reduce((a, b) => a + b, 0) : 0; return `<div class="kl">${names.map(([n, c], i) => `<span style="--c:var(${c})">${n}${parts && tot ? ` ${Math.round((100 * parts[i]) / tot)}%` : ""}</span>`).join("")}</div>`; };
function jobKpiHtml(j) {
  const k = j.kpi; if (!k) return "";
  const fmt = (x) => (x == null ? "&ndash;" : x < 10 ? x.toFixed(1) : String(Math.round(x)));
  const top = Math.max(KPI_TARGET * 1.5, ...k.r.filter((x) => x != null)), at = (x) => `${Math.min(100, (100 * x) / top).toFixed(1)}%`;
  let h = `<div class="kpi"><h5>Dumps an hour <span style="text-transform:none;font-weight:500">(target ${KPI_TARGET}, the dashed line)</span></h5>`;
  ["Last 15 min", "Last 60 min", "Since start"].forEach((n, i) => {
    const r = k.r[i];
    h += `<div class="kr" title="${r == null ? "Not running long enough yet" : `${fmt(r)} dumps an hour ${i === 2 ? "since the job started" : `over the ${n.toLowerCase().slice(5)}`} (time paused not counted)`}"><span>${n}</span><span class="kt">${r != null ? `<i class="${r >= KPI_TARGET ? "met" : ""}" style="width:${at(r)}"></i>` : ""}<span class="kgoal" style="left:${at(KPI_TARGET)}"></span></span><span>${fmt(r)}${r != null && r >= KPI_TARGET ? " &#x2713;" : ""}</span></div>`;
  });
  if (k.tph && k.tph.some((x) => x != null)) h += `<div class="muted small" style="margin-top:4px" title="${k.est ? "Tonnes from the loader's bucket weights where the truck's body is not weighed" : "Tonnes out of the trucks' bodies, weighed"}">Tonnes an hour: ${fmt(k.tph[0])} (15 min) · ${fmt(k.tph[1])} (60 min) · ${fmt(k.tph[2])} (since start)${k.kg ? ` · ${(k.kg / 1000).toFixed(1)} t a load${k.est ? ", estimated from the buckets" : ""}` : ""}</div>`;
  const ts = (k.trucks || []).filter((t) => t.ph.some((v) => v > 0));
  if (ts.length) {
    h += `<h5>Where each truck's time goes</h5>`;
    for (const t of ts) {
      const tot = t.ph.reduce((a, b) => a + b, 0), cyc = t.d ? tot / t.d : null;
      h += `<div class="kr"><span class="kn" title="${esc(nice(t.n))}">${esc(nice(t.n))}</span>${kpiStack(t.ph, KPI_PH, `${nice(t.n)}: ${kpiMin(tot)} on the job, ${t.d} dump${t.d === 1 ? "" : "s"}`)}<span title="Time on the job for each dump">${cyc ? `${(cyc / 60).toFixed(1)} min` : "&ndash;"}</span>`;
      if (t.w && t.w.length) h += `<span></span><span class="kw">waits: ${t.w.map(([n, s]) => `${esc(n)} ${kpiMin(s)}`).join(" · ")}</span>`;
      h += `</div>`;
    }
    const all = KPI_PH.map((_, i) => ts.reduce((a, t) => a + t.ph[i], 0));
    h += kpiLegend(KPI_PH, all);
    if (k.waits && k.waits.length) h += `<div class="muted small">Top waits, all trucks: ${k.waits.map(([n, s]) => `${esc(n)} ${kpiMin(s)}`).join(" · ")}</div>`;
  }
  if (k.lo && k.lo.some((v) => v > 0)) h += `<h5>Loader ${esc(nice(j.loader))}</h5><div class="kr" style="grid-template-columns:1fr"><span>${kpiStack(k.lo, KPI_LO, "The loader's time while the job ran")}</span></div>` + kpiLegend(KPI_LO, k.lo);
  if (k.hint) h += `<div class="khint"><b>Bottleneck:</b> ${esc(k.hint)}</div>`;
  return h + `</div>`;
}
// ---- road works: dozers grading roads, and how worn each road is (board_works.cpp)
const condColor = (c) => (c >= 75 ? "var(--ok)" : c >= 50 ? "var(--warn)" : "var(--bad)");
function worksHtml() {
  const W = S.works; if (!W) return "";
  const dozers = S.machines.filter((m) => m.kind === "dozer"), roadsW = W.roads || [];
  if (!dozers.length && !W.jobs.length && !roadsW.length) return "";
  let h = `<div class="card" data-works="1">`;
  if (roadsW.length) {
    h += `<div class="muted" style="margin-bottom:4px">Road condition, from haul traffic, trucks' speed and the road's surface (potholes, ruts, heaps: map layer Road surface)</div>`;
    for (const r of [...roadsW].sort((a, b) => a.cond - b.cond)) {
      const c = Math.round(r.cond), ago = r.graded == null ? "never graded" : `graded ${fmtT(r.graded)} ago`;
      const why = [`${r.trips.toFixed(1)} trips`, r.slow != null ? `trucks at ${Math.round(r.slow * 100)}% of planned speed` : "", r.surface != null ? `surface ${Math.round(r.surface)} of 100 bad, ${r.spots} bad spot${r.spots === 1 ? "" : "s"} (map layer Road surface)` : r.rough != null ? `bumps ${(r.rough * 100).toFixed(0)} cm` : ""].filter(Boolean).join(" · ");
      h += `<div class="loaderline" title="${esc(why)}"><b>${esc(r.name)}</b> <span style="display:inline-block;width:70px;height:7px;border-radius:4px;background:var(--rule);vertical-align:1px"><span style="display:block;width:${c}%;height:100%;border-radius:4px;background:${condColor(c)}"></span></span> ${c}% <span class="muted">${esc(ago)}</span>${r.trees ? ` <span style="color:var(--warn)" title="Trees standing on the road: a dozer can clear them (+ Clear trees)">&#x1F332; ${r.trees}</span>` : ""}${r.wet >= 2 ? ` <span style="color:var(--warn)" title="Water or soft wet ground on the road: it needs fill brought in; a dozer cannot build it up alone">wet ${Math.round(r.wet)} m</span>` : ""}</div>`;
    }
  }
  for (const j of W.jobs) {
    const run = j.active, road = roadsW.find((r) => r.road === j.road), opts = (list, cur, none) => `<option value="">${none}</option>` + list.map(([v, t]) => `<option value="${esc(v)}" ${String(v) === String(cur) ? "selected" : ""}>${esc(t)}</option>`).join("");
    h += `<div class="card ${run ? "active" : ""}" data-gjob="${j.id}" style="margin-top:8px"><h4>${esc(j.name)}<span class="chip ${run ? "go" : ""}">${esc(run ? j.st || "starting" : j.st === "waiting for wear" ? "upkeep" : j.st === "done" ? "done" : "stopped")}</span></h4>`;
    if (j.why) h += `<div class="loaderline">${esc(j.why)}${run && j.passes ? (j.feed ? ` · ${j.pushes} push${j.pushes === 1 ? "" : "es"}` : ` · ${Math.round(j.metres)} m graded`) : ""}</div>`;
    h += `<div class="btns" style="flex-wrap:wrap;gap:6px">
      <label>Dozer <select data-gset="dozer" ${run ? "disabled" : ""}>${opts(dozers.map((m) => [m.name, nice(m.name)]), j.dozer, "pick one")}</select></label>
      ${j.feed ? `<label>Feed <select data-gset="dig" ${run ? "disabled" : ""}>${opts(S.places.filter((p) => p.kind === "dig").map((p) => [p.id, p.name]), j.dig || "", "pick a dig place")}</select></label>
      <label title="How far beyond the face each push starts">From <input data-gset="reach" type="number" min="8" max="80" step="1" value="${j.reach}" style="width:4em" ${run ? "disabled" : ""}> m back</label>` : `<label>Road <select data-gset="road" ${run ? "disabled" : ""}>${opts(allRoads().map((r) => [r.id, r.name || "Road " + r.id]), j.road || "", "pick one")}</select></label>`}
      <label>Width <input data-gset="width" type="number" min="1" max="40" step="0.5" value="${j.width}" style="width:4.5em" ${run ? "disabled" : ""}> m</label>
      ${j.feed ? (j.pile != null ? `<span class="muted">pile at the face ${j.pile.toFixed(1)} m</span>` : "") : j.clear ? `<label title="Trees this far beyond each edge of the width are cleared too (not past the road's ends)">Sides <input data-gset="side" type="number" min="0" max="15" step="1" value="${j.side ?? 0}" style="width:4em" ${run ? "disabled" : ""}> m each</label>` : `<label title="When the road's condition falls below this, the dozer comes back by itself"><input type="checkbox" data-gset="upkeep" ${j.upkeep ? "checked" : ""}> Keep it up below <input data-gset="below" type="number" min="5" max="95" step="5" value="${j.below}" style="width:3.8em">%</label>`}</div>`;
    h += `<div class="btns">${run ? `<button class="btn" data-gact="grade.stop">&#x25A0; Stop</button>` : `<button class="btn go" data-gact="grade.start" ${j.dozer && (j.feed ? j.dig : j.road) ? "" : "disabled"}>&#x25B6; ${j.feed ? "Feed the face" : (j.clear ? "Clear trees on" : "Grade") + (road ? " " + esc(road.name) : "")}</button><button class="btn" data-gact="grade.delete">Delete</button>`}</div></div>`;
  }
  const hasDig = S.places.some((p) => p.kind === "dig");
  h += `<div class="btns" style="margin-top:8px"><button class="btn" data-gnew="1" ${dozers.length ? "" : "disabled title='No dozer on the site'"}>+ Grading job</button><button class="btn" data-gnew="feed" ${dozers.length && hasDig ? `title="A dozer pushes material up to a loader's di)FBPAGE",
    R"FBPAGE(g face"` : `disabled title="Needs a dozer and a dig place"`}>+ Feed a dig face</button><button class="btn" data-gnew="clear" ${dozers.length ? `title="A dozer knocks down the trees standing on a road"` : `disabled title="No dozer on the site"`}>+ Clear trees</button></div>`;
  h += `<div class="muted" style="margin-top:4px">A dozer grades the road in passes side by side, blade down going along and up between passes. Check its blade first in the controls lab (select it, Controls lab, Blade down).</div></div>`;
  return h;
}
// ---- roll jobs: a roller goes back and forth along a road, in strips across it, N passes each
const rollers = () => S.machines.filter((m) => m.roller && m.kind !== "person");
async function newRoll(roller, road) {
  const r = await api("roll.set", { roller: roller || (rollers()[0] || {}).name || "", road: road || 0 });
  if (r.ok) { folds["roll" + r.id] = true; openWorks("r" + r.id); }
}
function rollsHtml() {
  const list = S.rolls || [], roads = allRoads().filter((r) => !r.old && r.pts.length > 1).sort(byLabel((r) => r.label));
  let h = "";
  if (!list.length) return h + `<div class="muted" style="padding:0 4px 6px">A roller drives a road slowly, forward and back, in strips that overlap, until every strip has had its passes. Trucks still get by: it pulls aside between passes.</div><div class="btns"><button class="btn" data-newroll="1">+ Roll a road</button></div>`;
  for (const j of list) {
    const m = machine(j.roller), road = roadById(j.road), run = j.active && !j.paused, pct = j.need ? Math.round(100 * j.got / j.need) : 0, open = folds["roll" + j.id] || !j.roller || !road;
    h += `<div class="card ${run ? "active" : ""}" data-roll="${j.id}"><h4><input value="${esc(j.name)}" data-rlname="1" aria-label="roll job name"><span class="chip ${run ? (/waiting|aside/.test(j.why || "") ? "wait" : "go") : j.paused ? "wait" : ""}">${run ? "rolling" : j.paused ? "paused" : j.done ? "done" : "ready"}</span></h4>`;
    if (j.active || j.done || j.got) h += `<div class="tiles"><div><b>${pct}%</b>rolled</div><div><b>${(j.bays || []).filter((b) => b.done >= j.passes).length} of ${(j.bays || []).length}</b>pieces done</div></div>`;
    if (j.active) h += `<div class="muted">${esc(nice(j.roller))}: ${esc(j.why || "")}${j.strips ? ` · ${j.strips} strips across ${(+j.W).toFixed(1)} m` : ""}</div>`;
    if (j.noRoom) h += `<div class="need"><b>No room to pull aside</b>Trucks wait until each piece is rolled.</div>`;
    h += `<div class="btns">`;
    if (!j.active) h += `<button class="btn go" data-ract="roll.start" ${j.roller && road ? "" : "disabled"}>&#x25B6; Roll</button>`;
    else if (j.paused) h += `<button class="btn go" data-ract="roll.resume">&#x25B6; Go on</button><button class="btn" data-ract="roll.stop">&#x25A0; Stop</button>`;
    else h += `<button class="btn" data-ract="roll.pause">&#x275A;&#x275A; Pause</button><button class="btn" data-ract="roll.stop">&#x25A0; Stop</button>`;
    if (m) h += `<button class="btn sm" data-jshow="${esc(j.roller)}">Show it</button>`;
    h += `</div>` + fold("roll" + j.id, "Setup", road ? esc(road.label) : "pick a road");
    if (open) {
      const opts = rollers().map((q) => q.name), other = S.machines.filter((q) => q.drivable !== false && q.kind !== "person" && !q.roller && !isSell(q)).map((q) => q.name);
      const sel = (list2) => list2.map((n) => `<option value="${esc(n)}" ${n === j.roller ? "selected" : ""}>${esc(nice(n))}</option>`).join("");
      const dis = j.active ? "disabled" : "", num = (k, v, step, lo, hi, w = 62) => `<input type="number" data-rf="${k}" value="${v}" step="${step}" min="${lo}" max="${hi}" style="width:${w}px" ${["passes", "speed"].includes(k) ? "" : dis}>`;
      h += `<div class="kv"><span>Roller</span><span class="field"><select data-rf="roller" ${dis}><option value="">pick one…</option>${opts.length ? `<optgroup label="Rollers">${sel(opts)}</optgroup>` : ""}${other.length ? `<optgroup label="Other machines the board drives">${sel(other)}</optgroup>` : ""}</select></span>`;
      h += `<span>Road</span><span class="field"><select data-rf="road" ${dis}><option value="0">pick one…</option>${roads.map((r) => `<option value="${r.id}" ${r.id === j.road ? "selected" : ""}>${esc(r.label)} (${Math.round(runLen(r.pts))} m, ${roadOne(r) ? "one lane" : "two lanes"})</option>`).join("")}</select></span>`;
      h += `<span>Stretch</span><span class="field">${num("from", j.from, 5, 0, 99999)} to ${j.to < 0 ? `<input type="number" data-rf="to" placeholder="end" step="5" style="width:62px" ${dis}>` : num("to", j.to, 5, 0, 99999)} <span class="muted">m along it; empty: to its end</span></span>`;
      h += `<span>Passes</span><span class="field">${num("passes", j.passes, 1, 1, 20, 50)} <span class="muted">over every strip</span></span>`;
      h += `<span>Speed</span><span class="field">${num("speed", j.speed, 0.5, 1, 12, 50)} <span class="muted">km/h</span></span>`;
      h += `<span>Width</span><span class="field">${num("width", j.width || "", 0.5, 0, 20, 50)} <span class="muted">m; empty: 4.5 one lane, 8 two</span></span>`;
      h += `<span>Drum</span><span class="field">${num("drum", j.drum, 0.1, 0.8, 4, 50)} <span class="muted">m wide; overlap</span> ${num("overlap", j.overlap, 0.1, 0, 1, 46)} <span class="muted">m</span></span>`;
      h += `<span>Pieces of</span><span class="field">${num("bayLen", j.bayLen, 5, 20, 300, 50)} <span class="muted">m: trucks wait one pass at most</span></span>`;
      const vib = (S.settings || {}).vibInput >= 0;
      h += `<span>Vibration</span><span class="field"><label><input type="checkbox" data-rf="vibrate" ${j.vibrate ? "checked" : ""} ${vib ? "" : "disabled"}> on during passes</label></span></div>`;
      if (!vib) h += `<div class="note">The drum vibration input of the game's compactor is <b>not known yet</b>, so nothing is written for it. Find it in the controls lab (sit in the compactor, switch vibration on and off, see which line turns red), then set it under Settings, Rollers.</div>`;
      h += `<div class="muted">The drum width of the game's compactor is not known yet: 2 m is a cautious guess. Strips overlap more rather than leave gaps.</div>`;
      h += `<div class="btns"><button class="btn danger sm" data-rdel="1">Delete</button></div>`;
    }
    h += `</div>`;
  }
  return h + `<div class="btns"><button class="btn" data-newroll="1">+ Roll another road</button></div>`;
}
function bindRolls(P) {
  P.querySelectorAll("[data-newroll]").forEach((el) => (el.onclick = () => newRoll()));
  P.querySelectorAll(".card[data-roll]").forEach((card) => {
    const id = +card.dataset.roll;
    card.querySelectorAll("[data-rlname]").forEach((el) => (el.onchange = () => api("roll.set", { id, name: el.value })));
    card.querySelectorAll("[data-ract]").forEach((el) => (el.onclick = () => api(el.dataset.ract, { id }).then((r) => r.ok && el.dataset.ract === "roll.start" && toast("Rolling: the roller drives to the start"))));
    card.querySelectorAll("[data-rdel]").forEach((el) => (el.onclick = () => { if (confirm("Delete this roll job?")) api("roll.del", { id }); }));
    card.querySelectorAll("[data-jshow]").forEach((el) => (el.onclick = () => { const m = machine(el.dataset.jshow); if (m) { ui.sel = { type: "machine", id: m.name }; centerOn(m.x, m.z); } }));
    card.querySelectorAll("[data-rf]").forEach((el) => (el.onchange = () => {
      const k = el.dataset.rf; let v = el.type === "checkbox" ? el.checked : el.value;
      if (k === "road") v = +v; else if (k === "to" || k === "width") v = v === "" ? (k === "to" ? -1 : 0) : +v; else if (el.type === "number") v = +v;
      api("roll.set", { id, [k]: v });
    }));
  });
}
function bindWorks(P) {
  P.querySelectorAll("[data-gnew]").forEach((el) => (el.onclick = () => {
    const d = S.machines.find((m) => m.kind === "dozer"), dig = S.places.find((p) => p.kind === "dig"), feed = el.dataset.gnew === "feed", clear = el.dataset.gnew === "clear";
    const treed = clear ? (S.works.roads || []).filter((r) => r.trees).sort((a, b) => b.trees - a.trees)[0] : null;
    api("grade.set", { ...(d ? { dozer: d.name } : {}), ...(feed ? { feed: true, ...(dig ? { dig: dig.id } : {}) } : {}), ...(clear ? { clear: true, ...(treed ? { road: treed.road } : {}) } : {}) });
  }));
  P.querySelectorAll("[data-gjob]").forEach((card) => {
    const id = +card.dataset.gjob, j = (S.works.jobs || []).find((x) => x.id === id);
    card.querySelectorAll("[data-gact]").forEach((el) => (el.onclick = () => api(el.dataset.gact, { id }).then((r) => r.ok && el.dataset.gact === "grade.start" && toast(j && j.feed ? "Feeding started" : j && j.clear ? "Clearing started" : "Grading started"))));
    card.querySelectorAll("[data-gset]").forEach((el) => (el.onchange = () => {
      const k = el.dataset.gset, v = el.type === "checkbox" ? el.checked : k === "dozer" ? el.value : +el.value;
      if ((k === "road" || k === "dozer" || k === "dig") && !el.value) return;
      api("grade.set", { id, [k]: v });
    }));
  });
}
function bindJobCard(card, id) {
  const on = (sel, fn) => card.querySelectorAll(sel).forEach((el) => (el.onclick = () => fn(el, jobById(id) || { trucks: [] })));
  bindManualJob(card, id); bindJobRoute(card, id);
  on("[data-pick]", (el) => startPick(id, el.dataset.pick));
  on("[data-pickfill]", () => { startPick(id, "dump"); setTool("fill"); ui.pick = { job: id, field: "dump" }; setHint(); renderSide(true); });
  on("[data-jcancel]", cancelPick);
  on("[data-jedit]", (el) => { folds["jed" + id + el.dataset.jedit] = el.getAttribute("aria-expanded") !== "true"; renderSide(true); });
  on("[data-jloader]", (el) => { const n = el.dataset.jloader; if (n) handLoad.delete(id); else handLoad.add(id); delete folds["jed" + id + "loader"]; if (ui.pick && ui.pick.field === "dig") cancelPick(); api("job.set", { id, loader: n }); });
  on("[data-digsetupj]", (el, j) => api("digger.setup", { name: j.loader }));
  on("[data-digcancel]", (el, j) => api("digger.cancel", { name: j.loader }));
  on("[data-jtruck]", (el, j) => setJobTruck(id, el.dataset.jtruck, !j.trucks.includes(el.dataset.jtruck)));
  on("[data-rm]", (el) => setJobTruck(id, el.dataset.rm, false));
  on("[data-jall]", async (el, j) => { let room = 8 - j.trucks.length; for (const m of S.machines.filter((q) => q.kind === "hauler" && q.drivable !== false && !jobOfTruck(q.name))) if (room-- > 0 && !(await setJobTruck(id, m.name, true)).ok) break; });
  on("[data-jadd]", () => { folds["trk" + id] = true; renderSide(true); });
  on("[data-jsee]", (el) => { const p = placeById(+el.dataset.jsee); if (p) { select({ type: "place", id: p.id }); centerOn(p.x, p.z); } });
  on("[data-jshow]", (el) => { const m = machine(el.dataset.jshow); if (m) { ui.sel = { type: "machine", id: m.name }; centerOn(m.x, m.z); } });   // the Jobs tab stays open
  on("[data-jplant]", async (el) => { const j = jobById(id), old = j ? j.dump : 0, r = await api("place.toplant", { plant: el.dataset.jplant, job: id }); if (r.ok) offerUndo(`Dump spot at ${isSell({ name: r.plant }) ? "the sell site" : nice(r.plant)}${r.wall ? ", tails over the drop" : ""}`, async () => { await api("job.set", { id, dump: old }); await api("place.del", { id: r.id }); }); });
  on("[data-jsell]", () => { const f = S.machines.find(isSell); if (f) { view.s = Math.max(view.s, 4); centerOn(f.x, f.z); } });
}
// every place and road, by kind. The selected one opens where it stands in the list
let listSel3 = "";
const GROUPS3 = [["dig", "Dig places"], ["load", "Load spots"], ["dump", "Dump spots"], ["fill", "Fill sites"], ["park", "Park places"]];
const jobsAt = (p) => S.jobs.filter((j) => j.dig === p.id || j.load === p.id || j.dump === p.id);
const byLabel = (f) => (a, b) => f(a).localeCompare(f(b), "en", { numeric: true });
const MARK3 = (k) => (k === "road" ? `<span class="rd"></span>` : `<span class="dot" style="background:${PLACE_COLOR[k]}"></span>`);
function placesHtml() {
  const sel = ui.sel && ui.sel.type !== "machine" ? ui.sel : null, isSel = (type, id) => sel && sel.type === type && sel.id === id, roads = [...allRoads()].sort(byLabel((r) => r.label));
  const tools = [["dig", "Dig", "A loader digs here"], ["load", "Load", "Trucks stand here to be loaded"], ["dump", "Dump", "Trucks tip here"], ["fill", "Fill", "An area the loads are spread over"], ["park", "Park", "A place to park machines"], ["road", "Road", "Trucks find their own way along the roads, and across gaps between them"], ["site", "Ore site", "A loader digs out a whole area, point by point"]];
  let h = "", found = 0; const pf = placeFind.trim().toLowerCase(), hit3 = (o) => String(o.name || o.label || "").toLowerCase().includes(pf);
  if (pf || findAsked || S.places.length + roads.length + (S.sites || []).length + keepOuts().length > 8) h += `<div class="pane-head" data-k="head"><input type="search" class="fl-find" data-k="find" data-pfind="1" placeholder="Find a place or road" title="Find (/)" aria-label="Find a place or road" value="${esc(placeFind)}" autocomplete="off" spellcheck="false"></div>`;
  if (!S.places.length) {
    h += `<h3>Put the first place on the map</h3>`;
    for (const [k, , say] of tools) if (k !== "dig" || S.machines.some((m) => canLoad(m))) h += `<button class="start3" data-add3="${k}">${MARK3(k)}<span><b>${k === "road" ? "Draw a road" : k === "dig" ? "Dig here" : KIND3[k]}</b><span class="t">${k === "dig" ? "The board makes the job and a load spot beside the dig" : say}</span></span></button>`;
    h += `<div class="muted" style="padding:2px 4px 6px">Or right-click the map where you want it.</div>`;
  } else h += `<div class="addrow3" role="group" aria-label="Add to the map">${tools.map(([k, t, say]) => `<button data-add3="${k}" title="${say}" aria-label="Add: ${t}">${MARK3(k)}+ ${t}</button>`).join("")}<button data-add3="keepout" title="No machine the board drives goes in" aria-label="Add: Keep-out zone"><span class="dot" style="background:${KO_COL}"></span>+ Keep out</button></div>`;
  const key = sel ? sel.type + sel.id : "", fresh = key !== listSel3; listSel3 = key;   // a fresh choice opens its group; after that the group can be folded again
  const group = (id, title, list, type, row, card, none) => {
    if (pf) { list = list.filter(hit3); found += list.length; none = ""; }
    if (!list.length && !none) return;
    const k = "pl3" + id; if (fresh && list.some((o) => isSel(type, o.id))) folds[k] = true;
    const open = pf ? true : folds[k] !== false; h += `<button class="fold grp3" data-fold="${k}" aria-expanded="${open}">${title}<span class="r">${list.length || ""}</span></button>`;
    if (open) h += list.length ? list.map((o) => row(o).replace('class="row p3"', `class="row p3 ${isSel(type, o.id) ? "sel" : ""}"`)).join("") : `<div class="muted" style="padding:0 4px 4px">${none}</div>`;
  };
  for (const [k, title] of GROUPS3) group(k, title, S.places.filter((p) => p.kind === k).sort(byLabel((p) => p.name)), "place", placeRow3, placeCard);
  group("sites", "Ore sites", [...(S.sit)FBPAGE",
    R"FBPAGE(es || [])].sort(byLabel((s) => s.name)), "site", siteRow3, siteCard);
  group("keepout", "Keep-out zones", [...keepOuts()].sort(byLabel((k) => k.name)), "keepout", koRow, koCard);
  group("drawn", "Roads on the board", roads.filter((r) => !isStaked(r)), "road", roadRow3, roadCard, "None yet. Draw one (R), record one by driving it (right-click a machine), or copy a staked one to edit it.");
  group("staked", "Roads staked in the game", roads.filter(isStaked), "road", roadRow3, roadCard, "None yet. Stake one in the game with grade sticks.");
  if (pf) return h + (found ? "" : `<div class="empty" data-k="empty">No place or road matches “${esc(placeFind.trim())}”.<br><button class="btn sm" data-pall="1" style="margin-top:10px">Show them all</button></div>`);
  h += manualWaysHtml();
  if (roads.length) h += `<div class="muted" style="padding:8px 4px 0">Trucks find their own way along these, and across gaps between them (the lighter stretches on the map). To close a gap your own way, draw a road (R) across it.</div>`;
  return h;
}
function placeRow3(p) {
  const jobs = jobsAt(p), l = jobs.length && p.kind === "dig" && jobs[0].loader, g = p.ground && p.ground.level;
  const what = jobs.length ? jobs.map((j) => j.name).join(", ") + (l ? " · " + nice(l) : "") : p.kind === "park" ? `faces ${facing(p.h)}` : "No job uses it";
  return `<div class="row p3" tabindex="0" data-p="${p.id}" title="Show it on the map">${MARK3(p.kind)}<div class="grow"><div class="nm">${esc(p.name)}</div><div class="sub">${g ? `<span class="pil ${g > 1 ? "bad" : "wait"}">${g > 1 ? "bad ground" : "poor ground"}</span> · ` : ""}${esc(what)}</div></div><button class="btn sm qs" data-ren3="p${p.id}" aria-label="Rename ${esc(p.name)}">Rename</button></div>`;
}
function roadRow3(r) {
  const bad = Math.round(r.bad || 0);
  return `<div class="row p3" tabindex="0" data-r="${r.id}" title="Show it on the map"><span class="rd ${r.exact ? "exact" : roadOne(r) ? "" : "two"}"></span><div class="grow"><div class="nm">${esc(r.label)}</div><div class="sub">${r.old ? "shown only" : `${roadBadge(r)} ${roadSrc(r)}`}${bad > 1 ? ` · <span class="pil wait">${bad} m can't be driven</span>` : ""}</div></div>${r.old ? "" : `<button class="btn sm qs" data-ren3="r${r.id}" aria-label="Rename ${esc(r.label)}">Rename</button>`}<div class="right">${Math.round(runLen(r.pts))} m</div></div>`;
}
// the whole of a road on the screen, beside the cards on the map
function showRoad(r) {
  const xs = r.pts.map((q) => q[0]), zs = r.pts.map((q) => q[1]), x0 = Math.min(...xs), x1 = Math.max(...xs), z0 = Math.min(...zs), z1 = Math.max(...zs);
  centerOn((x0 + x1) / 2, (z0 + z1) / 2); view.s = Math.max(.15, Math.min(Math.max(view.s, 2.5), 6, W * .55 / Math.max(10, x1 - x0), H * .65 / Math.max(10, z1 - z0)));
}
function addFrom3(k, el) {   // the same as the tool in the top bar
  if (k !== "dig") { setTool(k); return; }
  ui.digLoader = null; const r = el.getBoundingClientRect(), ls = S.machines.filter((m) => canLoad(m)); if (ls.length === 1) { ui.digLoader = ls[0].name; setTool("dig"); } else pickLoaderThen(r.left, r.bottom + 4, () => {});
}
function bindPlaces3(P) {
  bindManual(P); bindWait(P);
  P.querySelectorAll("[data-add3]").forEach((el) => (el.onclick = () => addFrom3(el.dataset.add3, el)));
  P.querySelectorAll("[data-pall]").forEach((el) => (el.onclick = () => { placeFind = ""; renderSide(true); }));
  P.querySelectorAll("[data-ren3]").forEach((el) => (el.onclick = (e) => { e.stopPropagation(); const road = el.dataset.ren3[0] === "r", id = +el.dataset.ren3.slice(1); select({ type: road ? "road" : "place", id }); const i = $("insp").querySelector(road ? `[data-rname="${id}"]` : `[data-pname="${id}"]`); if (i) { i.focus(); i.select(); } }));
  P.querySelectorAll("[data-turn3]").forEach((el) => (el.onclick = () => { const p = placeById(ui.sel.id); if (p) api("place.set", { id: p.id, h: p.h + +el.dataset.turn3 }); }));
  P.querySelectorAll("[data-use3]").forEach((el) => (el.onchange = () => { const p = placeById(ui.sel.id); if (p && +el.value) api("job.set", { id: +el.value, [p.kind === "fill" ? "dump" : p.kind]: p.id }); }));
  P.querySelectorAll("[data-fspace]").forEach((el) => (el.onchange = () => api("place.set", { id: +el.dataset.fspace, step: +el.value })));
  P.querySelectorAll("[data-ftarget]").forEach((el) => (el.onchange = () => api("place.set", { id: +el.dataset.ftarget, target: el.value === "" ? null : +el.value })));
  P.querySelectorAll("[data-freset]").forEach((el) => (el.onclick = () => { const p = placeById(+el.dataset.freset), was = p && (p.spots || []).map((q, i) => (q[2] ? i : -1)).filter((i) => i >= 0); api("fill.reset", { id: +el.dataset.freset }); if (was && was.length) offerUndo(`${p.name}: every spot is free again`, async () => { for (const i of was) await api("fill.spot", { id: p.id, i, used: true }); }); }));
  P.querySelectorAll("[data-fauto]").forEach((el) => (el.onclick = () => api("place.set", { id: +el.dataset.fauto, h: null })));
  if (ui.sel && ui.sel.type === "road" && P.querySelector(".rw")) { const r = roadById(ui.sel.id); if (r) bindRoadWork(P, r); }
  P.querySelectorAll("[data-showr3]").forEach((el) => (el.onclick = () => { const r = roadById(ui.sel.id); if (r) showRoad(r); }));
  P.querySelectorAll(".card.p3 h4 input").forEach((el) => (el.onkeydown = (e) => { if (e.key === "Enter") el.blur(); }));
}
// what the ground is like where a place stands (the mod looks: slope, water, trees, drops), and a button to a better spot
function groundNote(p) {
  const g = p.ground; if (!g || !g.level) return "";
  const b = g.better, far = b ? Math.hypot(b.x - p.x, b.z - p.z) : 0, turn = b ? Math.round(Math.abs(((b.h - p.h + 540) % 360 + 360) % 360 - 180)) : 0;
  return `<div class="need ${g.level > 1 ? "bad" : ""}"><b>${esc(p.name)}: ${g.level > 1 ? "bad ground" : "poor ground"}</b>${(g.notes || []).map(esc).join("<br>")}${b ? `<div class="btns"><button class="btn sm pri" data-better="${p.id}">${p.kind === "dig" ? "Dig from a better side" : far < 1 ? `Turn it ${turn}° to better ground` : `Move to better ground (${Math.round(far)} m)`}</button></div>` : ""}</div>`;
}
function placeCard(p) {
  if (p.kind === "fill") return fillCard(p);
  const users = jobsAt(p), free = p.kind === "park" ? [] : S.jobs.filter((j) => !users.includes(j));
  let h = `<div class="card p3" data-key3="p${p.id}"><h4>${MARK3(p.kind)}<input value="${esc(p.name)}" data-pname="${p.id}" maxlength="40" aria-label="name of this place" title="Click to rename it"></h4>`;
  h += koWarn("place", p.id);
  h += `<div class="muted">${{ dig: "The loader digs here, facing the pile.", load: "Trucks stand here to be loaded.", dump: "Trucks tip here: the load goes out behind.", park: "A place to park machines." }[p.kind]}</div><div class="kv">`;
  if (p.kind !== "park") h += `<span>Used by</span><span class="fx">${users.map((j) => `<a href="#" data-gojob="${j.id}">${esc(j.name)}</a>`).join(", ") || "<span class='muted'>no job</span>"}${!users.length && free.length ? `<select data-use3="1" aria-label="Use it in a job"><option value="0">use it in…</option>${free.map((j) => `<option value="${j.id}">${esc(j.name)}${j[p.kind] && placeById(j[p.kind]) ? ` (instead of ${esc(placeById(j[p.kind]).name)})` : ""}</option>`).join("")}</select>` : ""}</span>`;
  h += `<span>Facing</span><span class="fx"><input type="number" step="5" value="${p.h.toFixed(0)}" data-ph="${p.id}" style="width:62px" aria-label="facing, degrees">° <span class="muted">${facing(p.h)}</span><button class="btn sm" data-turn3="180" title="It faces the wrong way: turn it round">Turn round</button></span>`;
  if (p.kind === "dig") h += `<span>Cut to</span><span class="field"><input type="number" step="0.1" placeholder="ground" value="${p.grade ?? ""}" data-pgrade="${p.id}" style="width:76px"> <span class="muted">m height; empty: the ground there</span></span>`;
  if (p.kind === "dig") {
    const cnt = (a) => ((ground.built || []).find((r) => r.area === a)?.runs || []).reduce((n, run) => n + run.length, 0), g = p.gradeGroup ?? -1, sg = p.stickGrade;
    h += `<span>Grade sticks</span><span class="field"><select data-pgroup="${p.id}" aria-label="grade from these grade sticks"><option value="-1">none</option>${STICK_COLOURS.map((c, i) => `<option value="${i}" ${g === i ? "selected" : ""} ${cnt(i) || g === i ? "" : "disabled"}>${c} (${cnt(i)})</option>`).join("")}</select> <span class="muted">${g < 0 ? "dig to the sticks of this colour" : sg && sg.y != null ? `grade ${sg.y} m, ${sg.slope >= 0 ? "+" : ""}${sg.slope}% into the pile, from ${sg.sticks} stick${sg.sticks === 1 ? "" : "s"}` : "no sticks of that colour within 80 m"}</span></span>`;
  }
  if (p.kind === "dig" && (p.gradeGroup ?? -1) < 0) h += `<span>On grade</span><span class="field"><label><input type="checkbox" data-pongrade="${p.id}" ${p.onGrade ? "checked" : ""}> dig on grade</label> <input type="number" step="0.5" min="-12" max="12" value="${p.gradeSlope ?? 0}" data-pslope="${p.id}" style="width:60px" ${p.onGrade ? "" : "disabled"} aria-label="slope, percent"> <span class="muted">% slope into the pile</span></span><span></span><span class="muted">${p.onGrade ? "The bucket holds the cut height and slope: it takes high ground down 0.15 m a pass until it is on grade, and does not follow dips." : "Off: the bucket follows the ground where it digs."}</span>`;
  h += `<span>Where</span><span>x ${p.x.toFixed(0)} · z ${p.z.toFixed(0)}</span></div>`;
  h += groundNote(p);
  if (p.kind === "dump") h += dumpTipsHtml(p);
  h += manualPlaceHtml(p);
  h += waitPlaceHtml(p);
  h += `<div class="muted">Drag it on the map to move it, drag its round handle to turn it (Shift: 15° steps).</div><div class="btns"><button class="btn sm" data-center="1">Show on the map</button>${p.kind === "dump" ? `<button class="btn sm" data-lineup="${p.id}" title="Move it to the side so that its line runs through the feeder or crusher behind it (the way it faces is kept)">Line up with feeder</button>${S.machines.filter(isPlant).map((m) => `<button class="btn sm" data-toplant="${esc(m.name)}" data-pid="${p.id}" title="Move it to where a truck backs up to it and tips, found from the ground">Find the tip spot at ${isSell(m) ? "the sell site" : esc(nice(m.name))}</button>`).join("")}` : ""}<button class="btn danger sm" data-del="1">Delete</button></div></div>`;
  return h;
}
// a dump spot's last tips, as this page saw them: who, how much went out, how far off the mark's line, the line-ups
function dumpTipsHtml(p) {
  const list = tipLog.filter((t) => t.dump === p.id).slice(0, 6), users = jobsAt(p), tp = users.map((j) => j.tips).filter(Boolean), n = tp.reduce((a, t) => a + (t.n || 0), 0), bad = tp.reduce((a, t) => a + (t.flagged || 0), 0);
  const off = S.machines.filter((m) => leftLoaded(m) && users.some((j) => j.trucks.includes(m.name)));
  let h = `<div class="tips3" data-k="tips"><h5>Tips here${n ? ` <span class="muted">${n} in all${bad ? `, <b class="bad-t">${bad} to check</b>` : ""}</span>` : ""}</h5>`;
  for (const m of off) h += `<div class="need bad"><b>${esc(nice(m.name))} left still loaded</b>${esc(fleetCap(m.run.tipFlag))}.</div>`;
  if (!list.length) return h + `<div class="muted">${n ? "None since this page was opened." : "No truck has tipped here yet."} Each tip shows here: how much went out, what stayed in, and how far the truck stood off the mark's line.</div></div>`;
  const t = (x) => (x / 1000).toFixed(1) + " t";
  h += `<table class="tipt"><thead><tr><th>Truck</th><th>Out</th><th>Off the line</th><th>Line-ups</th><th></th></tr></thead><tbody>`;
  for (const k of list) h += `<tr class="${k.flag || k.flagged ? "bad" : ""}"><td><span class="dot" style="background:${hueOf(machine(k.name) || { kind: "hauler", name: k.name })}"></span>${esc(nice(k.name))}</td><td>${k.carried != null ? (k.weighed ? "" : "~") + t(k.carried) : "–"}${k.left > 150 ? ` <b class="bad-t">${t(k.left)} in</b>` : ""}</td><td>${k.side != null ? `${Math.abs(k.side).toFixed(2)} m${k.turn ? `, ${Math.abs(k.turn).toFixed(1)}°` : ""}` : "–"}</td><td>${k.lineups || 0}${k.retries ? ` · tipped ${k.retries + 1}×` : ""}</td><td class="muted">${fleetAgo((Date.now() - k.at) / 1000)} ago</td></tr>`;
  h += `</tbody></table>`;
  const s = S.settings || {}; if (s.lineSide != null) h += `<div class="muted small">A truck lines up again when it stands more than ${(s.lineSide * 2.5).toFixed(2)} m off the line here (${s.lineSide} m at a feeder) or ${s.lineDeg}° crooked. The next truck tips on the mark.</div>`;
  return h + `</div>`;
}
// ---- road work, from the road: grade it, regrade a stretch of it, clear the trees along it, or roll it. One form for the four,
// with only the fields the work takes; what is under way on the road stands above it, each with its way to the job's card
const RW_MODES = [["grade", "Grade", "A dozer grades the whole road in passes side by side."], ["regrade", "Regrade", "A dozer smooths a stretch to a line: it cuts the high spots and carries the earth to the low ones, then looks again."], ["clear", "Clear", "A dozer pushes over the trees on the road and beside it."], ["roll", "Roll", "A roller drives it slowly, forward and back, in strips across it."]];
const rwDraft = {};   // road id -> what is typed into its form, kept while the card is open
function rwOf(r) { return rwDraft[r.id] || (rwDraft[r.id] = { mode: "grade", who: "", s0: 0, s1: "", group: -1, depth: 0, crown: false, tol: 8, rounds: 5, side: 3, width: 7, passes: 4 }); }
function roadWorkList(r) {
  const out = [], W = S.works || {};
  for (const j of W.jobs || []) if (!j.feed && j.road === r.id) out.push({ kind: j.clear ? "clear" : "grade", name: j.name, on: j.active, what: j.active ? j.why || j.st || "starting" : j.st === "done" ? "done" : "stopped", who: j.dozer, stop: j.active ? ["grade.stop", j.id] : null, open: () => openWorks("g" + j.id) });
  for (const g of S.regrades || []) if (g.road === r.id) out.push({ kind: "regrade", name: g.name, on: g.active, what: g.active ? g.why || g.phase : g.why || "stopped", who: g.machine, stop: g.active ? ["regrade.stop", g.id] : null, open: () => select({ type: "machine", id: g.machine }) });
  for (const j of S.rolls || []) if (j.road === r.id) out.push({ kind: "roll", name: j.name, on: j.active, what: j.active ? (j.paused ? "paused" : j.why || "rolling") : j.done ? "done" : "stopped", who: j.roller, stop: j.active ? ["roll.stop", j.id] : null, open: () => { folds["roll" + j.id] = true; openWorks("r" + j.id); } });
  return out;
}
function roadWorkHtml(r) {
  if (r.old) return "";
  const list = roadWorkList(r), cond = ((S.works || {}).roads || []).find((x) => x.road === r.id), d = rwOf(r), mine = fleetMine();
  let h = `<div class="rw" data-k="rw"><h5>Road work${cond ? ` <span class="rw-c" title="From haul traffic, trucks' speed and the road's surface"><i style="--w:${Math.round(cond.cond)}%;--c:${condColor(Math.round(cond.cond))}"></i>${Math.round(cond.cond)}%${cond.trees ? ` · ${cond.trees} tree${cond.trees)FBPAGE",
    R"FBPAGE( === 1 ? "" : "s"}` : ""}</span>` : ""}</h5>`;
  list.forEach((w, i) => { h += `<div class="rw-j ${w.on ? "on" : ""}"><span class="dot" style="background:${w.who && machine(w.who) ? hueOf(machine(w.who)) : "var(--ink3)"}"></span><span class="grow"><b>${esc(w.name)}</b> <span class="muted">${esc(w.who ? nice(w.who) + " · " : "")}${esc(fleetNames(w.what))}</span></span><button class="btn sm" data-rwopen="${i}">Open</button>${w.stop && mine ? `<button class="btn sm" data-rwstop="${i}">&#x25A0; Stop</button>` : ""}</div>`; });
  if (!mine) return h + `</div>`;
  const dozers = S.machines.filter((m) => m.kind === "dozer"), roll = rollers(), who = d.mode === "roll" ? roll : dozers;
  if (!who.some((m) => m.name === d.who)) d.who = (who[0] || {}).name || "";
  const len = Math.round(runLen(r.pts)), num = (k, lo, hi, st, w = 5) => `<input type="number" data-rw="${k}" min="${lo}" max="${hi}" step="${st}" value="${d[k]}" style="width:${w}em">`;
  const sticks = (a) => ((ground.built || []).find((x) => x.area === a)?.runs || []).reduce((n, run) => n + run.length, 0), mode = RW_MODES.find((x) => x[0] === d.mode);
  h += `<div class="seg" role="radiogroup" aria-label="Which work">${RW_MODES.map(([k, t]) => `<button role="radio" aria-checked="${d.mode === k}" data-rwmode="${k}">${t}</button>`).join("")}</div><div class="muted">${mode[2]}</div><div class="fields">`;
  h += `<label>${d.mode === "roll" ? "Roller" : "Dozer"}<select data-rw="who">${who.length ? who.map((m) => `<option value="${esc(m.name)}" ${m.name === d.who ? "selected" : ""}>${esc(nice(m.name))}</option>`).join("") : `<option value="">${d.mode === "roll" ? "no roller on the site (a machine's card: More, Count it as a roller)" : "no dozer on the site"}</option>`}</select></label>`;
  if (d.mode === "grade" || d.mode === "clear") h += `<label>Width<span class="in">${num("width", 1, 40, 0.5)} m</span></label>`;
  if (d.mode === "clear") h += `<label>Sides<span class="in">${num("side", 0, 15, 1)} m each <span class="muted">trees this far beyond each edge too</span></span></label>`;
  if (d.mode === "regrade") {
    h += `<label>From, to<span class="in">${num("s0", 0, len, 1)} – <input type="number" data-rw="s1" min="0" max="${len}" step="1" value="${d.s1}" placeholder="its end" style="width:5em"> m along it (${len} m)</span></label>`;
    h += `<label>Grade to<select data-rw="group"><option value="-1">the road's own line</option>${STICK_COLOURS.map((c, i) => `<option value="${i}" ${+d.group === i ? "selected" : ""} ${sticks(i) || +d.group === i ? "" : "disabled"}>${c} grade sticks (${sticks(i)})</option>`).join("")}</select></label>`;
    h += `<label>Depth to grade<span class="in">${num("depth", -2, 3, 0.05)} m <span class="muted">below grade; negative: above it</span></span></label>`;
    h += `<label class="chk"><input type="checkbox" data-rw="crown" ${d.crown ? "checked" : ""}> Crowned, 2% to each side</label>`;
    h += `<label>Within<span class="in">${num("tol", 2, 50, 1, 4)} cm, at most ${num("rounds", 1, 20, 1, 3.5)} rounds</span></label>`;
  }
  if (d.mode === "roll") h += `<label>Passes<span class="in">${num("passes", 1, 20, 1, 4)} over each strip</span></label>`;
  h += `</div><div class="btns"><button class="btn sm pri" data-rwgo="1" ${d.who ? "" : "disabled"}>&#x25B6; ${mode[1]} ${esc(r.label)}</button></div>`;
  if (d.mode !== "roll") h += `<div class="muted small">The blade's input must be found in the dozer's Controls lab first: the board will not work with a blade it cannot move.</div>`;
  return h + `</div>`;
}
function bindRoadWork(P, r) {
  const d = rwOf(r), list = roadWorkList(r);
  P.querySelectorAll("[data-rwmode]").forEach((el) => (el.onclick = () => { d.mode = el.dataset.rwmode; renderSide(true); }));
  P.querySelectorAll("[data-rw]").forEach((el) => (el.onchange = () => { const k = el.dataset.rw; d[k] = el.type === "checkbox" ? el.checked : k === "who" || (k === "s1" && el.value === "") ? el.value : +el.value; }));
  P.querySelectorAll("[data-rwopen]").forEach((el) => (el.onclick = () => list[+el.dataset.rwopen].open()));
  P.querySelectorAll("[data-rwstop]").forEach((el) => (el.onclick = () => { const [op, id] = list[+el.dataset.rwstop].stop; api(op, { id }); }));
  P.querySelectorAll("[data-rwgo]").forEach((el) => (el.onclick = () => startRoadWork(r, d)));
}
// starts the work: a stopped job of the same kind on this road is used again, and one made here that cannot start is taken away
// again, so that refused tries leave nothing behind in the plan
async function startRoadWork(r, d) {
  const gone = (op, id) => api(op, { id });
  if (d.mode === "roll") {
    const old = (S.rolls || []).find((j) => j.road === r.id && !j.active), q = await api("roll.set", { ...(old ? { id: old.id } : {}), roller: d.who, road: r.id, passes: d.passes }); if (!q.ok) return;
    const id = old ? old.id : q.id; if ((await api("roll.start", { id })).ok) toast("Rolling: the roller drives the road in strips"); else if (!old) gone("roll.del", id); return;
  }
  if (d.mode === "regrade") {
    const old = (S.regrades || []).find((g) => g.road === r.id && g.machine === d.who && !g.active);
    const q = await api("regrade.set", { ...(old ? { id: old.id } : {}), machine: d.who, road: r.id, s0: d.s0 || 0, s1: d.s1 === "" ? -1 : +d.s1, gradeGroup: +d.group, depth: d.depth || 0, crown: !!d.crown, tol: (d.tol || 8) / 100, maxRounds: d.rounds || 5 }); if (!q.ok) return;
    const id = old ? old.id : q.id; if ((await api("regrade.start", { id })).ok) toast("Regrading… the log says how it goes"); else if (!old) gone("regrade.del", id); return;
  }
  const clear = d.mode === "clear", old = ((S.works || {}).jobs || []).find((j) => !j.feed && j.road === r.id && !!j.clear === clear && !j.active);
  const q = await api("grade.set", { ...(old ? { id: old.id } : {}), dozer: d.who, road: r.id, width: d.width, ...(clear ? { clear: true, side: d.side } : {}) }); if (!q.ok) return;
  const id = old ? old.id : q.id; if ((await api("grade.start", { id })).ok) toast(clear ? "Clearing started" : "Grading started"); else if (!old) gone("grade.delete", id);
}
// the road works' card in Jobs, opened at one of its jobs
function openWorks(key) { if (ui.ws !== "run") setWs("run"); select({ type: key[0] === "g" ? "works" : "rolls", id: key[0] === "g" ? "works" : "rolls" }); sheet("insp"); requestAnimationFrame(() => { const el = $("insp").querySelector(key[0] === "g" ? `[data-gjob="${key.slice(1)}"]` : `[data-roll="${key.slice(1)}"]`); if (el) { el.scrollIntoView({ block: "nearest" }); flashEl(el); } }); }
function openJob(id) { if (ui.ws === "settings") setWs("run"); select({ type: "job", id }); sheet("insp"); requestAnimationFrame(() => { const el = $("insp").querySelector(`[data-job="${id}"]`); if (el) { el.scrollIntoView({ block: "nearest" }); flashEl(el); } }); }
function openRoadWork(w) { if (w.road && roadById(w.road)) { const r = roadById(w.road); rwOf(r).mode = w.machine ? "regrade" : w.clear ? "clear" : "grade"; select({ type: "road", id: r.id }); } else openWorks("g" + w.id); }
const flashEl = (el) => { el.classList.remove("flash"); void el.offsetWidth; el.classList.add("flash"); };
function roadCard(r) {
  const staked = isStaked(r), bad = Math.round(r.bad || 0);
  let h = `<div class="card p3" data-key3="r${r.id}"><h4><span class="rd ${r.exact ? "exact" : roadOne(r) ? "" : "two"}"></span>${r.old ? esc(r.label) : `<input value="${esc(r.label)}" data-rname="${r.id}" maxlength="40" aria-label="road name" title="Click to rename it">`}</h4><div class="kv">`;
  h = h.replace(/<div class="kv">$/, koWarn("road", r.id) + (r.old ? "" : lanesHtml(r)) + '<div class="kv">');   // in a keep-out zone: says so; then its lanes, the setting changed most
  h += `<span>Length</span><span>${Math.round(runLen(r.pts))} m</span>`;
  h += `<span>From</span><span>${roadSrc(r)}</span></div>`;
  if (r.old) h += `<div class="note">The mod in the game is older than this page and only shows this road. Restart the game, and trucks will follow it.</div>`;
  h += manualRoadHtml(r);
  if (bad > 1) h += `<div class="need"><b>${bad} m of it can't be driven</b>It is too steep there, under water, or a tree or a drop is too close.</div>`;
  if (r.bayHint) { const b = r.bayHint; h += `<div class="need"><b>${b.len} m of one lane with nowhere to pass</b>Only one truck at a time can be on it, so it sets how many loads an hour the haul can make. A passing place beside ${Math.round(b.roadX)}, ${Math.round(b.roadZ)} would cut it into ${b.a} m and ${b.b} m: 30 m of level ground 4.5 m to one side of the road (a grading job makes it). ${r.lanes !== "auto" ? "This road's lanes are set by hand, so mark the place when it is made, or now if two trucks can pass there as it is." : "The board finds it by itself once the ground is there; if two trucks can pass there as it is, mark it."}<div class="btns"><button class="btn sm" data-bayshow="1">Show</button> <button class="btn sm" data-baymark="1">Mark a passing place there</button></div></div>`; }
  h += roadEditHtml(r);
  h += `<div class="muted" style="margin-top:6px">${staked ? STAKED + (r.old ? "." : ", or copy it to the board to reshape, split and join it here.") : "Drag its points to reshape it. Right-click the road to add a point, delete one, or split it there. Drop a point on another road, anywhere along it, to make them meet."}</div>`;
  h += `<div class="btns"><button class="btn sm" data-showr3="1">Show on the map</button>${staked ? "" : `<button class="btn danger sm" data-del="1">Delete</button>`}</div>`;
  return h + roadWorkHtml(r) + `</div>`;
}
// the card's lanes: every choice shown with what it means for the trucks, the one in use lit, and what it is doing now
function lanesHtml(r) {
  const now = lanesOf(r), opts = [...(isStaked(r) ? ["auto"] : []), "one", "two"], hold = S.settings.holdDist || 12;
  const say = r.exact ? "An exact line is always one lane. Trucks drive it both ways and take turns."
    : now === "auto" ? `The board reads the ground: two lanes where two trucks have room to pass, one lane elsewhere. Now it is <b>${roadMixed(r) ? "one lane with passing places" : roadOne(r) ? "one lane" : "two lanes"}</b>.`
    : now === "one" ? `Trucks use it both ways, one way at a time. Those coming the other way wait ${hold} m before it.`
    : "Trucks use it both ways. They keep right and pass each other on it.";
  const part = r.exact || !roadOne(r) ? "" : isStaked(r) ? " To let them pass part-way, right-click the road for a passing place." : " To let them pass part-way, right-click the road for a passing place, or split it and give one part two lanes.";
  return `<div class="ln3"><div class="lh3"><b>Lanes</b>${r.exact ? "" : `<span class="muted">O switches</span>`}</div><div class="seg n${opts.length}" role="radiogroup" aria-label="Lanes">${opts.map((k) => `<button role="radio" aria-checked="${now === k}" data-lanes="${k}" title="${LANES[k][2]}" ${r.exact ? "disabled" : ""}>${LANES[k][0]}<small>${LANES[k][1]}</small></button>`).join("")}</div><div class="muted">${say}${part}</div></div>`;
}
// the card's own buttons for editing a road: split it, join it with one it meets, or copy a staked one to the board
function roadEditHtml(r) {
  if (r.old) return "";
  if (isStaked(r)) return `<div class="btns" style="margin-top:6px"><button class="btn sm" data-radopt="${r.id}" title="Makes a copy on the board that you can reshape, split, join and set to an exact line. The copy stands for the staked road.">Make editable (copy to the board)</button></div>`;
  const on = ui.split === r.id, meets = roadMeets(r);
  let h = `<div class="btns" style="margin-top:6px"><button class="btn sm ${on ? "on3" : ""}" data-rsplit="${r.id}" aria-pressed="${on}" title="Break it into two roads, each with its own name and lanes: for a road that is one lane for part of its way and two for the rest">${on ? "Splitting: click the road…" : "Split…"}</button>`;
  for (const m of meets) h += `<button class="btn sm" data-rjoin="${m.other.id}" title="They meet end to end: make them one road, with this one's name and lanes">Join with ${esc(m.other.label)}</button>`;
  return h + `</div>`;
}
// the mod's own numbers (board.h, struct Settings; the ranges are those of Board::ReadSettings): [key, name, unit, step, from, to, normally, what it does]
const SETTING_GROUPS = [
  ["Speed", [
    ["maxSpeed", "Top speed", "km/h", 1, 3, 50, 20, "The fastest a machine drives on the board's routes. It slows down by itself in bends and for whatever is ahead."],
    ["laneSpeed", "On one-lane roads", "km/h", 1, 3, 50, 14, "The speed on roads marked one lane."]]],
  ["Keeping apart", [
    ["keepDist", "Gap to what is ahead", "m", 1, 3, 40, 8, "Room a machine keeps to anything in front of it. For people it keeps 4 m more."],
    ["waitDist", "Queue at a busy spot", "m", 1, 12, 120, 28, "How far before a load or dump spot a truck waits while another one has its turn there."],
    ["holdDist", "Wait before one lane", "m", 1, 6, 60, 12, "How far before a one-lane road a truck waits for those coming the other way."],
    ["laneOffset", "Keep right by", "m", 0.1, 0, 5, 2.2, "On two-lane roads: how far right of the road's line trucks drive, so that they can pass each other."],
    ["wander", "Vary the line by", "m", 0.1, 0, 1.5, 0.6, "Each trip drives a little to one side of the last where there is room, so that the wheels don't wear the same two ruts. Never on narrow one-lane roads, towards oncoming traffic, or in the last metres into a load or dump spot. 0: the same line every trip."]]],
  ["Tipping", [
    ["tipDeg", "Counts as tipped at", "°", 1, 10, 70, 48, "The body goes up to this angle, stays up a moment so that the load runs out, and comes down again."],
    ["lineSide", "Line up on a feeder within", "m", 0.05, 0.05, 1.5, 0.2, "Backed in to a feeder or crusher with its tail further than this from the mark's line, a truck pulls forward along the line and backs in again (three times at most). At a dump spot two and a half times this."],
    ["lineDeg", "…and straight within", "°", 0.5, 0.5, 15, 3, "The same for its back half being crooked against the way the dump place faces."],
    ["tipSeconds", "Tipping time", "s", 1, 2, 60, 9, "For machines whose body angle isn't known: how long to tip, and how long to lower."],
    ["tipLeftKg", "Empty below", "kg", 10, 10, 1000, 100, "A weighed body with less than this left in it counts as empty. Until then it shakes: rolls forward off its heap and stops hard, backs a little and stops hard."],
    ["tipRoll", "Shake roll", "m", 0.5, 0.5, 6, 4, "How far a truck rolls forward at most while it shakes its body empty, and lowers it rolling forward. Into a hopper or over an edge half a metre at most, so the tail stays over it."]]],
  ["Road works", [
    ["gradeSpeed", "Grading speed", "km/h", 0.5, 1, 12, 5, "A dozer's speed with its blade on the ground, grading or regrading."],
    ["bladeWidth", "Blade width", "m", 0.1, 1.5, 8, 3.6, "How wide one pass is. A wider road takes more p)FBPAGE",
    R"FBPAGE(asses, each overlapping the last a little."],
    ["bladeSeconds", "Blade up or down in", "s", 0.5, 0.5, 10, 2.5, "How long the blade input is held to lift it fully. Lowering takes a little longer, so that it reaches the ground."],
    ["gradeEveryTrips", "Worn out after", "trips", 5, 5, 500, 40, "Haul trips over a road's whole length before it counts as worn out. Upkeep jobs come back before that."],
    ["feedBelow", "Feed the face below", "m", 0.1, 0.3, 8, 1.5, "A dozer feeding a dig face waits while the pile there already stands this high over the loader's ground."],
    ["bladeRate", "Blade speed", "m/s", 0.05, 0.05, 2, 0.3, "How fast a dozer's blade goes up and down at full input. Used only where the game does not show where the blade is."]]],
  ["Rollers", [
    ["rollYield", "Stand aside at most", "s", 5, 10, 600, 60, "A roller pulls aside between passes for trucks that wait. After this long it takes its stretch back as soon as no truck is on it; trucks then wait one pass."],
    ["vibValue", "Vibration input on", "", 0.1, -1, 1, 1, "What the vibration input below is set to during a pass (0 between passes). Not checked in the game yet."]]],
];
const SETTING_LIST = SETTING_GROUPS.flatMap((g) => g[1]), SETTING_SEAT = false, SETTING_ORE = true;   // driveWhileSeated, oreFirst, normally
const settingOff = (k, def) => { const v = (S.settings || {})[k]; return v != null && (typeof def === "number" ? Math.abs(v - def) > 1e-6 : v !== def); };
let settingUndo = null;   // the numbers from before a reset
const settingsChanged = () => SETTING_LIST.filter((q) => settingOff(q[0], q[6])).length + (settingOff("driveWhileSeated", SETTING_SEAT) ? 1 : 0) + (settingOff("oreFirst", SETTING_ORE) ? 1 : 0);
async function setSetting(el) {
  const k = el.dataset.set, q = SETTING_LIST.find((x) => x[0] === k); let v = el.checked;
  if (q) {
    v = parseFloat(el.value);
    if (!isFinite(v)) { el.value = S.settings[k] ?? ""; toast(`${q[1]}: type a number from ${q[4]} to ${q[5]}`, true); return; }
    const c = Math.max(q[4], Math.min(q[5], v)); if (c !== v) { toast(`${q[1]} goes from ${q[4]} to ${q[5]} ${q[2]}: set to ${c}`, true); el.value = v = c; }
  }
  const r = await api("settings.set", { settings: { [k]: v } });
  if (r.ok) { settingUndo = null; S.settings[k] = v; }
  renderSettings(true);   // (refused: the field shows the real value again)
}
const settingNote = ([k, , , , lo, hi, def, text]) => `${text} <span class="rng">${lo} to ${hi}, normally ${def}.</span>${settingOff(k, def) ? ` <button class="lnk" data-setdef="${k}">Back to ${def}</button>` : ""}`;
const settingResetHtml = () => { const off = settingsChanged(); return settingUndo ? `<button class="btn" data-setundo="1">Undo the reset</button>` : `<button class="btn" data-setreset="1" ${off ? "" : "disabled"}>${off ? `Reset the driving settings (${off} changed)` : "The driving settings are as they normally are"}</button>`; };
async function resetSettings(only) {
  const now = S.settings || {}, to = Object.fromEntries([...SETTING_LIST.map((q) => [q[0], q[6]]), ["driveWhileSeated", SETTING_SEAT], ["oreFirst", SETTING_ORE]].filter(([k]) => now[k] != null && (!only || k === only)));
  const before = Object.fromEntries(Object.keys(to).map((k) => [k, now[k]])), r = await api("settings.set", { settings: to });
  if (r.ok) { Object.assign(S.settings, to); settingUndo = only ? null : before; if (!only) toast("The driving settings are back to normal"); renderSettings(true); }
}
async function undoReset() { const u = settingUndo; if (!u) return; const r = await api("settings.set", { settings: u }); if (r.ok) { Object.assign(S.settings, u); settingUndo = null; toast("Your own settings are back"); renderSettings(true); } }
// Settings: a window over the map, in groups that fold. What is open stays open while the numbers change underneath
const setOpen = { sharing: false, Speed: true };
function settingsHtml() {
  const s = S.settings || {}, known = SETTING_LIST.some((q) => s[q[0]] != null), t = teamOf();
  const grp = (id, title, sub, body) => `<details class="set-d" data-k="g:${id}" data-sgrp="${id}" ${setOpen[id] ? "open" : ""}><summary><b>${title}</b><span>${sub}</span></summary>${body}</details>`;
  let h = "";
  if (!known) h += `<div class="note" data-k="n1" style="margin:0 0 8px"><b>The driving settings live in the game.</b> They show here once it answers.</div>`;
  else if (!S.host) h += `<div class="note" data-k="n2" style="margin:0 0 8px"><b>You are a guest:</b> the host's game drives the machines, with the host's settings. These count when your own game drives.</div>`;
  if (t) { const here = t.people.filter((p) => !p.away).length; h += grp("sharing", "Sharing", `${here} here · ${t.me.host ? (t.pin ? "PIN set" : "no PIN") : t.me.manager ? "you manage" : "you watch"}`, `<div id="peopleSec">${peopleHtml()}</div>`); }
  if (known) {
    for (const [title, list] of SETTING_GROUPS) {
      const rows = list.filter((q) => s[q[0]] != null), off = rows.filter((q) => settingOff(q[0], q[6])).length; if (!rows.length) continue;
      let b = `<div class="set-g">`;
      for (const q of rows) {
        const [k, name, unit, step, lo, hi, def] = q;
        b += `<div class="set-r ${settingOff(k, def) ? "ch" : ""}" data-k="s:${k}"><div class="set-l"><label for="set-${k}">${name}</label><input type="number" id="set-${k}" step="${step}" min="${lo}" max="${hi}" value="${+(+s[k]).toFixed(2)}" data-set="${k}"><span class="u">${unit}</span></div><p>${settingNote(q)}</p></div>`;
      }
      if (title === "Rollers" && s.vibInput != null) b += `<div class="set-r" data-k="s:vib"><div class="set-l"><label for="set-vib">Drum vibration input</label><select id="set-vib" data-vibin="1"><option value="-1">not known: nothing written</option>${Array.from({ length: 16 }, (_, i) => i).filter((i) => ![0, 1, 4, 5, 12, 13].includes(i)).map((i) => `<option value="${i}" ${s.vibInput === i ? "selected" : ""}>+${(i * 4).toString(16).toUpperCase().padStart(2, "0")}</option>`).join("")}</select></div><p>The game's compactor switches its drum vibration with an input nobody has found yet. Find it in the controls lab: sit in the compactor, switch vibration on and off, and note the line that turns red. Then pick that line here. <span class="rng">Normally: not known.</span></p></div>`;
      h += grp(title, title, off ? `${off} changed` : rows.map((q) => q[1]).slice(0, 2).join(", ").toLowerCase() + (rows.length > 2 ? "…" : ""), b + `</div>`);
    }
    if (s.oreFirst != null) h += grp("ore", "Digging", s.oreFirst ? "ore first" : "where it is told", `<div class="set-g"><div class="set-r"><div class="set-l"><label for="set-ore">Dig ore first</label><input type="checkbox" id="set-ore" data-set="oreFirst" ${s.oreFirst ? "checked" : ""}></div><p>Where the map knows the ground's material: an ore site passes over the points with no ore on top and is done with a point once its ore is gone; a job's card says where the nearest ore within 25 m lies when its dig place is on dirt (the dig place is not moved: move it there yourself); and a grade is not cut below the bottom of the ore. The job card says what its dig place digs. <span class="rng">Normally on.</span></p></div></div>`);
    h += grp("seat", "When you get in", s.driveWhileSeated ? "the board keeps driving" : "the machine is yours", `<div class="set-g"><div class="set-r"><div class="set-l"><label for="set-seat">The board keeps driving it</label><input type="checkbox" id="set-seat" data-set="driveWhileSeated" ${s.driveWhileSeated ? "checked" : ""}></div><p>Off: a machine you sit in is yours, and the board waits until you get out. On: the board goes on driving it with you in it. <span class="rng">Normally off.</span></p></div>${s.honkSend != null ? `<div class="set-r"><div class="set-l"><label for="set-honk">Honk sends the truck off</label><input type="checkbox" id="set-honk" data-set="honkSend" ${s.honkSend ? "checked" : ""}></div><p>Loading by hand: sitting in the machine you load with (not a hauler), honk its horn or press H (the mod's <b>honk key</b> setting) and the job truck waiting at the load place nearest you, within 40 m, goes to tip, as <b>Loaded, go tip</b> does. One truck a honk. <span class="rng">Normally on.</span></p></div>` : ""}</div>`);
    h += `<div class="btns" id="setReset" data-k="reset">${settingResetHtml()}</div>`;
  }
  h += grp("look", "Map and look, in this browser", `${themePick() === "auto" ? "theme as the computer" : themePick() + " theme"}${ui.labels ? "" : " · no names"}`, `<div class="set-g"><div class="set-r"><div class="set-l"><label for="set-labels">Names on the map</label><input type="checkbox" id="set-labels" data-labels="1" ${ui.labels ? "checked" : ""}></div></div>
    <div class="set-r"><div class="set-l"><label for="set-flip">Flip east and west</label><input type="checkbox" id="set-flip" data-flip="1" ${ui.flip ? "checked" : ""}></div><p>North is up. The map is read live from the game; the card at its top right switches what it shows.</p></div>
    <div class="set-r"><div class="set-l"><label for="themeSel">Theme</label><select id="themeSel" data-theme-pick="1">${[["auto", "Same as the computer"], ["light", "Light"], ["dark", "Dark"]].map(([v, t]) => `<option value="${v}" ${themePick() === v ? "selected" : ""}>${t}</option>`).join("")}</select></div></div></div>`);
  h += grp("plan", "Plan", planCount() || "empty", `<div class="set-g"><div class="set-r"><p>Places, roads, jobs and the driving settings are kept in <code>mods\\fleet_board\\plan.json</code> and come back when the game starts. Jobs come back stopped.</p><div class="btns"><a class="btn" href="/api/plan${team.token ? "?t=" + encodeURIComponent(team.token) : ""}" download="fleet_plan.json">Save a copy…</a><label class="btn" tabindex="0" role="button">Load a plan…<input type="file" accept=".json" data-import="1" hidden></label><button class="btn danger" data-clear="1">Clear the plan</button></div></div></div>`);
  h += `<div class="set-foot" data-k="foot"><button class="btn" data-help="start">How it works</button><button class="btn" data-help="keys">Keyboard</button>${S.host ? `<button class="btn" data-guideshow="1">Getting started list</button>` : ""}<span class="muted">Fleet Board for Dirt Town, talking to the game at ${esc(location.host)}.</span></div>`;
  return h;
}
let setDrawn = "", setFind = "";
// only the settings that have the typed words (in their name or what is said about them), their groups open
function settingsFilter(B) {
  const f = setFind.trim().toLowerCase(); let n = 0; if (!f && !B._found) return; B._found = !!f;
  for (const d of B.querySelectorAll(".set-d")) {
    const rows = [...d.querySelectorAll(".set-r")], all = !f || d.querySelector("summary b").textContent.toLowerCase().includes(f); let hit = 0;
    for (const r of rows) { const ok = all || r.textContent.toLowerCase().includes(f); r.hidden = !ok; hit += ok; }
    if (!rows.length) hit = all || d.textContent.toLowerCase().includes(f) ? 1 : 0;
    d.hidden = !hit; d.open = f ? hit > 0 : !!setOpen[d.dataset.sgrp]; n += hit;
  }
  for (const el of B.children) if (!el.matches(".set-d, .set-none")) el.hidden = !!f;
  let none = B.querySelector(".set-none"); if (f && !n && !none) { none = document.createElement("div"); none.className = "set-none"; none.dataset.k = "none"; B.append(none); }
  if (none) { if (f && !n) none.textContent = `No setting matches “${setFind.trim()}”.`; else none.remove(); }
}
function openSettings(at) {   // Settings is a workspace now: key 3 (4 too, as before)
  setWs("settings");
  if (at === "people") { setOpen.sharing = true; renderSettings(true); const el = $("peopleSec"); if (el) el.scrollIntoView({ block: "start" }); }
}
$("setFind").oninput = (e) => { setFind = e.target.value; renderSettings(true); };
$("setFind").onkeydown = (e) => { if (e.key === "Escape" && e.target.value) { e.stopPropagation(); e.target.value = ""; setFind = ""; renderSettings(true); } };
function renderSettings(force) {
  const B = $("setBody"); if (ui.ws !== "settings" || !B) return;
  if (!force && B.contains(document.activeElement) && editing(document.activeElement)) return;   // a number being typed stays
  const h = settingsHtml(); if (!force && h === setDrawn) return; setDrawn = h;
  if (!B.firstChild) B.innerHTML = h; else { const t = document.createElement("template"); t.innerHTML = h; keyedPatch(B, t.content); }
  settingsFilter(B); bindSettings(B);
}
function bindSettings(P) {
  P.querySelectorAll("[data-set]").forEach((el) => (el.onchange = () => setSetting(el)));
  P.querySelectorAll("[data-vibin]").forEach((el) => (el.onchange = () => api("settings.set", { settings: { vibInput: +el.value } })));
  P.querySelectorAll("[data-setdef]").forEach((el) => (el.onclick = () => resetSettings(el.dataset.setdef)));
  P.querySelectorAll("[data-setreset]").forEach((el) => (el.onclick = () => resetSettings()));
  P.querySelectorAll("[data-setundo]").forEach((el) => (el.onclick = undoReset));
  P.querySelectorAll("[data-guideshow]").forEach((el) => (el.onclick = () => { setWs("run"); guideShow(); }));
  P.querySelectorAll("[data-sgrp]").forEach((el) => (el.ontoggle = () => { if (!setFind.trim()) setOpen[el.dataset.sgrp] = el.open; }));
  P.querySelectorAll("[data-theme-pick]").forEach((el) => (el.onchange = () => { setTheme(el.value); themeChanged(); }));
  P.querySelectorAll("[data-flip]").forEach((el) => (el.onchange = () => { ui.flip = el.checked; localStorage.fbFlip = ui.flip ? "1" : "0"; markDirty(); }));
  P.querySelectorAll("[data-labels]").forEach((el) => (el.onchange = () => { ui.labels = el.checked; localStorage.fbLabels = ui.labels ? "1" : "0"; $("bLabels").classList.toggle("on", ui.labels); markDirty(); }));
  P.querySelectorAll("[data-help]").forEach((el) => (el.onclick = (e) => { e.preventDefault(); openHelp(el.dataset.help); }));
  P.querySelectorAll("[data-wsgo]").forEach((el) => (el.onclick = () => setWs(el.dataset.wsgo)));
  P.querySelectorAll("[data-clear]").forEach((el) => (el.onclick = () => { const n = planCount(); if (!n) { toast("The plan is empty already"); return; } if (confirm(`Clear ${n}? Running jobs stop. This can't be undone: save a copy first if you may want it back.`)) api("plan.clear").then((r) => r.ok && toast("The plan is cleared")); }));
  P.querySelectorAll("[data-import]").forEach((el) => (el.onchange = async () => {
    const f = el.files[0]; if (!f) return;
    const n = planCount(), text = await f.text(); el.value = ""; let r;
    try { JSON.parse(text); } catch (e) { toast(`${f.name} is not a plan file`, true); return; }
    if (n && !confirm(`Load ${f.name}? It takes the place of the plan you have now (${n}) and of the driving settings.`)) return;
    try { r = await (await fetch("/api/plan", { method: "POST", headers: { "X-Fleet-Board": "1" }, body: text })).json(); } catch (e) { toast("Not connected to the game", true); return; }
    toast(r.ok ? "Plan loaded" : "Could not load it: " + r.error, !r.ok); needFull = true; if (r.ok) view.)FBPAGE",
    R"FBPAGE(fitted = false;
  }));
  P.querySelectorAll("label[role=button]").forEach((el) => (el.onkeydown = (e) => { if (e.key === "Enter" || e.key === " ") { e.preventDefault(); e.stopPropagation(); el.click(); } }));
  bindPeople(P);
}
const planCount = () => { const n = (k, w) => (k ? `${k} ${w}${k === 1 ? "" : "s"}` : ""), a = [n(S.places.length, "place"), n(allRoads().filter((r) => !isStaked(r)).length, "road"), n(S.jobs.length, "job")].filter(Boolean); return a.length > 1 ? a.slice(0, -1).join(", ") + " and " + a[a.length - 1] : a[0] || ""; };
function bindSide() { bindIn($("pane")); bindIn($("insp")); }
function bindIn(P) {
  bindWorks(P);
  P.querySelectorAll("[data-fold]").forEach((el) => (el.onclick = () => { const k = el.dataset.fold; folds[k] = el.getAttribute("aria-expanded") !== "true"; renderSide(true); const b = P.querySelector(`[data-fold="${k}"]`); if (b) b.focus(); }));
  P.querySelectorAll("[data-quick]").forEach((el) => (el.onclick = (e) => { e.stopPropagation(); startSend(el.dataset.quick); }));
  P.querySelectorAll("[data-loaded]").forEach((el) => (el.onclick = () => api("truck.send", { name: el.dataset.loaded })));
  P.querySelectorAll("[data-show]").forEach((el) => (el.onclick = () => { const m = machine(el.dataset.show); if (m) { select({ type: "machine", id: m.name }); centerOn(m.x, m.z); } }));
  P.querySelectorAll(".row").forEach((el) => (el.onkeydown = (e) => { if (e.target === el && e.key === "Enter") el.click(); }));
  P.querySelectorAll("[data-m]").forEach((el) => (el.onclick = () => { select({ type: "machine", id: el.dataset.m }); const m = machine(el.dataset.m); if (m) centerOn(m.x, m.z); }));
  P.querySelectorAll("[data-p]").forEach((el) => (el.onclick = () => { const p = placeById(+el.dataset.p); select({ type: "place", id: p.id }); centerOn(p.x, p.z); }));
  P.querySelectorAll("[data-r]").forEach((el) => (el.onclick = () => { const r = roadById(+el.dataset.r); select({ type: "road", id: r.id }); showRoad(r); }));
  P.querySelectorAll("[data-act]").forEach((el) => (el.onclick = () => { const m = machine(ui.sel.id), a = m && machineActions(m).find((q) => q.id === el.dataset.act), r = el.getBoundingClientRect(); menuAt = [r.left, r.bottom + 4]; if (a) a.fn(); }));
  P.querySelectorAll("[data-stop]").forEach((el) => (el.onclick = () => api("machine.stop", { name: ui.sel.id }).then((r) => r.ok && toast("Stopped"))));
  P.querySelectorAll("[data-lab]").forEach((el) => (el.onclick = () => { ui.lab = ui.lab === ui.sel.id ? null : ui.sel.id; api("lab.watch", { name: ui.lab || "" }); renderSide(true); }));
  P.querySelectorAll("[data-test]").forEach((el) => (el.onclick = () => api("machine.test", { name: ui.sel.id, what: el.dataset.test }).then((r) => r.ok && toast("Testing… watch the log"))));

  P.querySelectorAll("[data-digsetup]").forEach((el) => (el.onclick = () => api("digger.setup", { name: ui.sel.id })));
  P.querySelectorAll("[data-digforget]").forEach((el) => (el.onclick = () => api("digger.forget", { name: ui.sel.id })));
  P.querySelectorAll("[data-bladeok]").forEach((el) => (el.onclick = () => api("lab.bladeok", { name: ui.sel.id, ok: el.dataset.bladeok === "1" })));
  P.querySelectorAll("[data-rgroad]").forEach((el) => (el.onclick = () => { const r = roadById(+el.dataset.rgroad); if (!r) return; const g = (S.regrades || []).filter((x) => x.machine === ui.sel.id && x.road === r.id).pop() || {};
    Object.assign(rwOf(r), { mode: "regrade", who: ui.sel.id }, g.id ? { s0: g.s0 || 0, s1: g.s1 > 0 ? g.s1 : "", group: g.gradeGroup ?? -1, depth: g.depth || 0, crown: !!g.crown, tol: Math.round((g.tol || 0.08) * 100), rounds: g.maxRounds || 5 } : {}); select({ type: "road", id: r.id }); }));
  P.querySelectorAll("[data-rgstop]").forEach((el) => (el.onclick = () => api("regrade.stop", { id: +el.dataset.rgstop })));
  P.querySelectorAll("[data-rgdel]").forEach((el) => (el.onclick = () => api("regrade.del", { id: +el.dataset.rgdel })));
  P.querySelectorAll("[data-gojob]").forEach((el) => (el.onclick = (e) => { e.preventDefault(); openJob(+el.dataset.gojob); }));
  P.querySelectorAll("[data-newjob]").forEach((el) => (el.onclick = newJob));
  P.querySelectorAll("[data-digtool]").forEach((el) => (el.onclick = (e) => { ui.digLoader = null; const r = el.getBoundingClientRect(); const ls = S.machines.filter((m) => canLoad(m)); if (ls.length === 1) { ui.digLoader = ls[0].name; setTool("dig"); } else pickLoaderThen(r.left, r.bottom + 4, () => {}); }));
  P.querySelectorAll(".card[data-job]").forEach((card) => {
    const id = +card.dataset.job;
    card.querySelectorAll("[data-jname]").forEach((el) => (el.onchange = () => api("job.set", { id, name: el.value })));
    card.querySelectorAll("[data-jf]").forEach((el) => (el.onchange = () => { const f = el.dataset.jf; delete folds["jed" + id + f]; api("job.set", { id, [f]: +el.value }); }));
    bindJobCard(card, id);
    card.querySelectorAll("[data-send]").forEach((el) => (el.onclick = (e) => { e.preventDefault(); api("truck.send", { name: el.dataset.send }); }));
    card.querySelectorAll("[data-jact]").forEach((el) => (el.onclick = () => jobAct(id, el.dataset.jact)));
    card.querySelectorAll("[data-jdel]").forEach((el) => (el.onclick = () => { if (confirm("Delete this job? Its trucks stop; its places stay.")) api("job.del", { id }); }));
  });
  P.querySelectorAll("[data-pname]").forEach((el) => (el.onchange = () => api("place.set", { id: +el.dataset.pname, name: el.value })));
  P.querySelectorAll("[data-ph]").forEach((el) => (el.onchange = () => api("place.set", { id: +el.dataset.ph, h: +el.value })));
  bindPlaces3(P); bindSites(P);
  bindKeepOuts(P);   // keep-out zones' cards
  P.querySelectorAll("[data-better]").forEach((el) => (el.onclick = async () => { const p = placeById(+el.dataset.better), old = { id: p.id, x: p.x, z: p.z, h: p.h }, r = await api("place.better", { id: p.id }); if (r.ok) offerUndo(`${p.name} stands better now`, () => api("place.set", old)); }));
  P.querySelectorAll("[data-toplant]").forEach((el) => (el.onclick = async () => { const p = placeById(+el.dataset.pid), old = { id: p.id, x: p.x, z: p.z, h: p.h }, r = await api("place.toplant", { plant: el.dataset.toplant, id: p.id }); if (r.ok) offerUndo(`${p.name} moved to the tip spot at ${isSell({ name: r.plant }) ? "the sell site" : nice(r.plant)}`, () => api("place.set", old)); }));
  P.querySelectorAll("[data-lineup]").forEach((el) => (el.onclick = async () => { const p = placeById(+el.dataset.lineup), old = { id: p.id, x: p.x, z: p.z, h: p.h }, r = await api("place.lineup", { id: p.id }); if (r.ok) offerUndo(`${p.name} lined up with ${r.plant} (${Math.abs(r.moved).toFixed(2)} m)`, () => api("place.set", old)); }));
  P.querySelectorAll("[data-pgroup]").forEach((el) => (el.onchange = () => api("place.set", { id: +el.dataset.pgroup, gradeGroup: +el.value < 0 ? null : +el.value })));
  P.querySelectorAll("[data-pongrade]").forEach((el) => (el.onchange = () => api("place.set", { id: +el.dataset.pongrade, onGrade: el.checked })));
  P.querySelectorAll("[data-pslope]").forEach((el) => (el.onchange = () => api("place.set", { id: +el.dataset.pslope, gradeSlope: +el.value || 0 })));
  P.querySelectorAll("[data-pgrade]").forEach((el) => (el.onchange = () => api("place.set", { id: +el.dataset.pgrade, grade: el.value === "" ? null : +el.value })));
  P.querySelectorAll("[data-rname]").forEach((el) => (el.onchange = () => { const r = roadById(+el.dataset.rname), name = el.value.trim().slice(0, 40); if (!name) { el.value = r ? r.label : ""; toast("A road needs a name"); return; } if (r && name === r.label) { el.value = name; return; } api("road.set", { id: +el.dataset.rname, name }); }));
  { const rb = ui.sel && ui.sel.type === "road" ? allRoads().find((q) => q.id === ui.sel.id) : null, b = rb && rb.bayHint;   // a passing place proposed for this road
    P.querySelectorAll("[data-bayshow]").forEach((el) => (el.onclick = () => b && centerOn(b.x, b.z)));
    P.querySelectorAll("[data-baymark]").forEach((el) => (el.onclick = () => b && api("way.set", { x: b.roadX, z: b.roadZ, bay: true, name: "Passing place" }).then((q) => q.ok && toast("Passing place marked: two lanes for 36 m there", false, { ok: true })))); }
  P.querySelectorAll("[data-rsplit]").forEach((el) => (el.onclick = () => { const id = +el.dataset.rsplit; ui.split === id ? endSplit() : startSplit(id); }));
  P.querySelectorAll("[data-rjoin]").forEach((el) => (el.onclick = () => { const r = roadById(ui.sel.id), m = r && roadMeets(r).find((q) => q.other.id === +el.dataset.rjoin); if (m) joinRoads(r.id, m); }));
  P.querySelectorAll("[data-radopt]").forEach((el) => (el.onclick = () => adoptRoad(+el.dataset.radopt)));
  P.querySelectorAll(".ln3 [data-lanes]").forEach((el) => (el.onclick = () => setLanes(roadById(ui.sel.id), el.dataset.lanes)));
  P.querySelectorAll("[data-del]").forEach((el) => (el.onclick = deleteSelected));
  P.querySelectorAll("[data-center]").forEach((el) => (el.onclick = () => { const p = placeById(ui.sel.id); centerOn(p.x, p.z); }));
  bindRolls(P);
  fleetBind(P); if (P.id === "pane") bindFind(P);
}
let logShown = -1, logFilter = localStorage.fbLog === "bad" ? "bad" : "all", logHeld = false, logAged = 0;
const logProblem = (l) => !/^STOP:/.test(l.text) && (l.level >= 2 || /stuck|cannot|can't|no way|stopped: |not answer|stopped answering|in its way|something holds|retries/.test(l.text));
function setLogFilter(f) { logFilter = f; localStorage.fbLog = f; renderLog(true); }
// a line that says the same again about the same machine, with nothing else about it in between, joins the one before: ×3
function logGroups(L) {
  const out = [], last = new Map();
  for (const l of L) {
    const m = /^([^:]+): /.exec(l.text), who = m && machine(m[1]) ? m[1] : "", key = l.text.replace(/ \([^()]*\)$/, ""), g = who ? last.get(who) : out[out.length - 1];
    if (!who) last.clear();   // a job started or stopped, STOP ALL: nothing joins across it
    if (g && g.key === key) { out.splice(out.indexOf(g), 1); g.n++; g.l = l; out.push(g); }
    else { const q = { key, n: 1, l, t0: l.t }; out.push(q); if (who) last.set(who, q); }
  }
  return out;
}
// the text with every machine's name, and the job it starts with, as a link to it
function logText(text, names) {
  const link = (attr, id, show) => `<button class="who" data-${attr}="${esc(id)}" title="Show it">${esc(show)}</button>`, j = S.jobs.find((q) => q.name && text.startsWith(q.name + " "));
  const head = j ? link("lj", j.id, j.name) : "", rest = j ? text.slice(j.name.length) : text;
  return head + (names ? rest.split(names).map((s, i) => (i % 2 ? link("lm", s, nice(s)) : esc(s))).join("") : esc(rest));
}
const logNames = () => { const n = S.machines.filter((m) => m.kind !== "person").map((m) => m.name.replace(/[.*+?^${}()|[\]\\]/g, "\\$&")).sort((a, b) => b.length - a.length); return n.length ? new RegExp(`(?<![\\w])(${n.join("|")})(?![\\w])`) : null; };
const sayNames = (text) => { const names = logNames(); return names ? text.split(names).map((s, i) => (i % 2 ? nice(s) : s)).join("") : text; };   // hauler_3 -> Hauler 3
function renderLog(force) {
  const L = S.log || [], last = L[L.length - 1], now = performance.now();
  if (!ui.logOpen) {   // closed: its last line
    if (!last || (!force && S.logSeq === logShown && now - logAged < 1000)) return;
    const el = $("logLast"); logShown = S.logSeq; logAged = now; el.classList.toggle("prob", logProblem(last));
    el.textContent = `${sayNames(last.text)} · ${ago(Math.max(0, S.t - last.t))}`; return;
  }
  const el = $("logLines");
  if (now - logAged > 1000) { logAged = now; for (const t of el.querySelectorAll(".t")) t.textContent = ago(Math.max(0, S.t - t.dataset.t)); }
  if ((!force && S.logSeq === logShown) || (logHeld && !force)) return;
  logShown = S.logSeq;
  const sel = getSelection(); if (!force && sel && !sel.isCollapsed && el.contains(sel.anchorNode)) { logShown = -1; return; }   // text being copied stays
  const atBottom = el.scrollTop + el.clientHeight >= el.scrollHeight - 4, names = logNames(), bad = L.filter(logProblem), show = logGroups(logFilter === "bad" ? bad : L).slice(-120);
  el.innerHTML = show.map(({ l, n, t0 }) => `<div class="ln l${+l.level || 0} ${logProblem(l) ? "prob" : ""}"><span class="t" data-t="${+l.t}" title="${n > 1 ? `${n} times, first at ${fmtT(t0)}, last at` : "At"} ${fmtT(l.t)} site time">${ago(Math.max(0, S.t - l.t))}</span><span>${logText(l.text, names)}${l.who && !l.text.startsWith(l.who + " ") ? `<span class="by">${esc(l.who)}</span>` : ""}</span>${n > 1 ? `<span class="n" title="${n} times">×${n}</span>` : ""}</div>`).join("") || `<div class="muted" style="padding:6px 0">${logFilter === "bad" ? "No problems in the log." : "Nothing yet."}</div>`;
  for (const b of $("logFilter").children) { const on = b.dataset.lf === logFilter; b.setAttribute("aria-pressed", on); if (b.dataset.lf === "bad") b.textContent = bad.length ? `Problems ${bad.length}` : "Problems"; }
  if (atBottom || force) el.scrollTop = el.scrollHeight;
}
$("logLines").addEventListener("pointerdown", () => { logHeld = true; }); for (const ev of ["pointerup", "pointercancel"]) addEventListener(ev, () => setTimeout(() => { logHeld = false; }, 0));
$("logLines").onclick = (e) => { const b = e.target.closest(".who"); if (!b) return; if (b.dataset.lj) showAlert("j:" + b.dataset.lj); else showMachine(b.dataset.lm); };

// ======================================================================================================== help
const KEY = (...a) => a.map((k) => `<kbd>${k}</kbd>`).join(" + ");
// the keyboard and mouse, as the help lists them: [group, [[keys, what it does]]]
const HELP_KEYS = [
  ["Safety, works at any moment", [[KEY("Shift", "Esc"), "<b>STOP ALL</b>: stop every job and brake everything the board drives"]]],
  ["Tools", [[KEY("V"), "Select and move"], [KEY("G"), "Send a machine to a point"], [KEY("D"), "Dig here"], [KEY("L"), "Load spot"], [KEY("U"), "Dump spot"], [KEY("P"), "Park place"], [KEY("R"), "Draw a road"], [KEY("A"), "Ore site: a loader digs out an area"], [KEY("O"), "One lane or two, for the road you draw or have selected"], [KEY("W"), "Waypoint: a point a job's trucks pass"], [KEY("E") + " " + KEY("X"), "Draw the selected place's way in, way out (" + KEY("B") + ": forwards or backing)"],
    [KEY("Enter"), "Finish the road"], [KEY("Backspace"), "Take the road's last point back"], [KEY("Esc"), "Cancel; pressed again, let go of what is selected"], [KEY("Del"), "Delete the selected place or road"]]],
  ["Map", [["Drag, or " + KEY("Space") + " and drag", "Move the map"], ["Wheel, or " + KEY("+") + " " + KEY("−"), "Zoom"], [KEY("0"), "Show everything"], [KEY("F"), "Follow the selected machine"], [KEY("T"), "Show where machines have driven"], ["Right-click", "Everything you can do at that spot, or with that machine"], [KEY("Shift") + " while turning", "Turn a place in steps of 15°"]]],
  ["The selection", [[KEY("[") + " " + KEY("]"), "The machine before or after, as the Fleet list has)FBPAGE",
    R"FBPAGE( them (on the map: the arrow keys)"], [KEY("S"), "Stop the selected machine"], [KEY("Space") + ", tapped", "Pause its job, or let it go on"], [KEY("N"), "The next machine that needs you"]]],
  ["Workspaces and panels", [[["1", "2", "3"].map((k) => KEY(k)).join(" "), "Plan, Run, Settings"], [KEY("/"), "Find: a machine, place or road in the browser on the left, a setting in Settings"], [KEY("↑") + " " + KEY("↓"), "Walk the tree, " + KEY("Enter") + " opens the row, " + KEY("←") + " " + KEY("→") + " fold a group"], [KEY("?"), "This help"]]],
];
const HELP = [
  ["start", "The short version", () => `<p>A live map of the site. Send machines where you want them, or set up a job: where to dig, where trucks load and tip, and which trucks run it.</p>
    <h4>Move one machine</h4><p>Press ${KEY("G")}, pick the machine, click the spot.</p>
    <h4>Let trucks haul by themselves</h4><p><b>Dig here</b> ${KEY("D")}, then a <b>Dump spot</b> ${KEY("U")}, add trucks in <b>Jobs</b>, press <b>Start</b>.</p>
    <h4>Stop</h4><p><b>STOP ALL</b> at the top right, or ${KEY("Shift", "Esc")}, stops every job and brakes everything the board drives.</p>
    ${connected && S.host ? `<div class="btns"><button class="btn pri" data-hp="guide">Show me step by step</button><button class="btn" data-hp="welcome">Ways to start</button></div>` : ""}`],
  ["send", "Send a machine", () => `<p>Press ${KEY("G")} or the <b>Send</b> tool, pick the machine, and click the spot. Press and drag to set the way it faces when it gets there.</p>
    <p>Or select a machine first, then right-click the map and pick <b>Send … here</b>.</p>
    <p><b>Send to…</b> on a machine's card lists the sell site and every place you made.</p>
    <p>It finds its own way. <b>Stop</b> on its card stops it where it is. Sending a truck that is on a job takes it off that job.</p>`],
  ["job", "Run a job", () => `<ol><li><b>Dig here</b> ${KEY("D")}: drag from where the bucket should meet the pile, towards the pile. The board makes a job for that loader and a load spot beside the dig. Move it if you like.</li>
    <li><b>Dump spot</b> ${KEY("U")}: press where a truck's front should stop to tip, drag the way it drives in. The load goes out behind it. Choose it in the job's <b>Setup</b>.</li>
    <li>In <b>Jobs</b>, add trucks and press <b>Start</b>.</li></ol>
    <h4>A whole area: an ore site</h4><p><b>Ore site</b> ${KEY("A")}: press and drag a rectangle over the ore, or click round it and double-click. The loader digs it out point by point, the row nearest it first, and the load spot follows. A point is done when the ground there has come down (1.5 m, or to the height you set), or after 8 truckloads where the ground can't be read. Its card in <b>Places</b> shows how far it has got.</p>
    <h4>An excavator loads the trucks</h4><p>A mod excavator (such as the DRM EX-55 or the Long Reach Excavator) can be a job's loader: right-click it and press <b>Load trucks with it</b>, or choose it in a job's <b>Setup</b> like a wheel loader. It digs in front of where it stands and swings to a truck at the load spot beside it. The first time a job with it starts, the board sets it up (about a minute): it must stand on flat ground with nobody in it, and everybody 15 m away while it moves each control a little. The job card shows how far it has got, and starts the job when it is done. The setup is kept for that excavator. The game's own excavator can't be used: the pickers say why.</p>
    <h4>Who loads the trucks</h4><p><b>Steady Loader</b>, a separate mod, drives the loader. Without it, load each hauler yourself when it stands at the load spot, and press <b>Loaded, go tip</b> on it.</p>
    <h4>Change it later</h4><p>Drag a place on the map to move it, drag its round handle to turn it. <b>Setup</b> has the job's loader, its places and the number of buckets per truck. <b>Pause</b> holds the trucks where they are.</p>`],
  ["roads", "Roads", () => `<p>Trucks find their own way along every road on the map, whether you staked it in the game with grade sticks or drew it here ${KEY("R")}, and across gaps between roads.</p>
    <p>To draw one, click along it and double-click to finish. Start or end on any other road, anywhere along it, to join them. To close a gap your own way, draw a road over it.</p>
    <p>You can also record one: right-click a machine, pick <b>Record a road as it drives</b>, and drive it.</p>
    <p>Mark narrow roads <b>one lane</b> ${KEY("O")} and trucks take turns on them. On two lanes they keep right and pass each other.</p>
    <h4>Your own way</h4><p>Select a load, dump or park place and press ${KEY("E")} to draw its <b>way in</b>: click where trucks start on it and along it; it ends on the mark. ${KEY("X")} draws its <b>way out</b>, from the mark. ${KEY("B")} switches between driving it forwards and <b>backing</b> along it (the line is then the one the back of the truck takes, as into a feeder). Trucks find their own way to its start, then drive it as drawn. A bend too tight for a hauler is refused, saying why.</p>
    <p><b>Waypoints</b> ${KEY("W")}: points a job's trucks pass, in order, on the way to the load or the dump (set them in the job). Drag one to move it, drag its arrow to set the way trucks face there.</p>
    <p>A road marked <b>exact line</b> (its card, or right-click it) is driven exactly as drawn: no keeping right, no wandering. It is one lane.</p>`],
  ["safe", "Staying safe", () => `<p>Machines on jobs stop for people and for anything in their way.</p>
    <p>Getting into a machine takes it back from the board until you get out. (A setting lets the board go on driving it.)</p>
    <p><b>STOP ALL</b> ${KEY("Shift", "Esc")} stops every job and brakes everything the board drives. It works at any moment, also while you type or read this.</p>
    <p>Machines move only when you send them or start a job. After a restart of the game your jobs are back, but stopped.</p>`],
  ["keys", "Keyboard and mouse", () => `<table class="hp-keys">${HELP_KEYS.map(([g, l]) => `<tr><th colspan="2">${g}</th></tr>` + l.map(([k, t]) => `<tr><td>${k}</td><td>${t}</td></tr>`).join("")).join("")}</table>`],
  ["trouble", "If it doesn't work", () => `<dl><dt>A machine can't be sent</dt><dd>Select it: its card says why.</dd>
    <dt>Start is greyed out</dt><dd>The job still needs something: the line under the button says what.</dd>
    <dt>The loader doesn't dig</dt><dd>Steady Loader isn't installed, or it is switched off. Load the haulers yourself and press <b>Loaded, go tip</b>.</dd>
    <dt>A truck stands still</dt><dd>Point at it on the map to see what it waits for: its turn at a spot, something in its way, a one-lane road. The <b>Log</b> at the bottom of the map tells the story. A truck that is stuck tries again after 30 seconds.</dd>
    <dt>The mod in the game is older than this page</dt><dd>Restart the game to get the new one.</dd>
    <dt>Not connected</dt><dd>The game has to be running, with a site loaded. The page reconnects by itself.</dd></dl>`],
];
let helpAt = "", helpFrom = null;   // the page that is open ("welcome", or one of HELP), and what had the focus before
function helpShow(at, html, wide) {
  const box = $("modalBox"); if (!helpAt) helpFrom = document.activeElement;
  helpAt = at; hideMenu(); box.className = "box hp" + (wide ? "" : " wel"); box.innerHTML = html; box.tabIndex = -1; box.setAttribute("role", "dialog"); box.setAttribute("aria-labelledby", "hpTitle");
  $("modal").style.top = $("top").offsetHeight + "px";   // the top bar stays in reach: STOP ALL is one click, always
  for (const id of ["side", "mapwrap"]) $(id).inert = true;
  $("modal").classList.add("show"); (box.querySelector(".hp-nav .on") || box).focus({ preventScroll: true });
}
const helpTop = (title) => `<div class="hp-top"><h2 id="hpTitle">${title}</h2><button class="hp-x" data-hp="close" title="Close (Esc)" aria-label="Close">&times;</button></div>`;
function openHelp(at) {
  if (at instanceof Event) { if (helpAt && helpAt !== "welcome") { closeModal(); return; } at = ""; }   // the ? button: open, or away again
  const s = HELP.find((q) => q[0] === at) || HELP[0];
  helpShow(s[0], `${helpTop("How Fleet Board works")}<div class="hp-body"><nav class="hp-nav" aria-label="Help pages">${HELP.map((q) => `<button data-hppage="${q[0]}" ${q === s ? `class="on" aria-current="page"` : ""}>${q[1]}</button>`).join("")}</nav><div class="hp-main" tabindex="0"><h2>${s[1]}</h2>${s[2]()}</div></div>`, true);
  const on = $("modalBox").querySelector(".hp-nav .on"); on.scrollIntoView({ block: "nearest", inline: "center" });
}
function openWelcome() {
  const ms = S.machines.filter(movable), can = ms.filter(canGo).length, loaders = S.machines.some((m) => canLoad(m)), j = guideJob();
  const card = (id, icon, color, title, text, key, no) => `<button class="wel-c" data-hp="${id}" style="--wc:${color}" ${no ? "disabled" : ""}><span>${icon}</span><span><b>${title}</b><small>${no || text}</small></span>${key ? KEY(key) : ""}</button>`;
  helpShow("welcome", `${helpTop(S.host ? "Welcome to Fleet Board" : "Welcome: you are watching")}<div class="wel-in">
  <p>${S.host ? `This is your site, live.${can ? ` The board can drive ${can} of its ${ms.length} machine${ms.length === 1 ? "" : "s"}.` : ""} How would you like to start?` : "This is the site, live. Only the host's game drives machines, so here you look on."}</p>
  ${S.host ? card("send", "&#x2691;", "var(--hauler)", "Send a machine", "The quickest. Pick a machine, click where it should go, and it drives there by itself.", "G", can ? "" : "The board can't drive any machine on this site yet.")
    + card("dig", "&#x25E2;", "var(--dig)", "Dig here", "A loader digs, trucks haul the load away. Drag on the map towards the pile; a short list in the side panel takes you through the rest.", "D", loaders ? "" : "There is no loader on the site.") : ""}
  ${card("look", "&#x2922;", "var(--accent)", "Look around", "Drag to move the map, turn the wheel to zoom, click a machine to see what it does. Nothing moves by that.", "")}
  ${S.host && j ? `<div class="note">This site has a plan already: <b>${esc(j.name)}</b> ${j.active ? (j.paused ? "is paused" : "is running") : "is stopped"}. <a href="#" data-hp="jobs">Open Jobs</a></div>` : ""}
  <div class="wel-f"><span class="grow">${S.host ? "Machines move only when you send them or start a job. <b>STOP ALL</b> at the top right stops everything." : ""}</span><button class="btn" data-hp="help">How it works</button></div></div>`);
}
function closeModal() {
  $("modal").classList.remove("show"); if (!helpAt) return;
  helpAt = ""; for (const id of ["side", "mapwrap"]) $(id).inert = false;
  if (helpFrom && helpFrom.isConnected && helpFrom !== document.body) helpFrom.focus({ preventScroll: true }); else if (document.activeElement) document.activeElement.blur();
}
$("modal").onclick = (e) => {
  if (e.target === $("modal")) { closeModal(); return; }
  const p = e.target.closest("[data-hppage]"), b = e.target.closest("[data-hp]"); if (p) { openHelp(p.dataset.hppage); return; } if (!b) return;
  e.preventDefault(); const a = b.dataset.hp;
  if (a === "help") { openHelp("start"); return; } if (a === "welcome") { openWelcome(); return; }
  closeModal();
  if (a === "send") startSend(); else if (a === "dig") { guideOpen(); guideDig(); } else if (a === "look") fit(); else if (a === "jobs") setTab("jobs"); else if (a === "guide") guideShow();
};
$("tools").addEventListener("click", (e) => { if (helpAt && e.target.closest("[data-tool]")) closeModal(); }, true);   // a tool from the bar: away with the help, on with the tool
// with the help open: Esc closes it and nothing else, a shortcut closes it and goes on; Del and Backspace must not delete what lies under it
addEventListener("keydown", (e) => {
  if (!helpAt || (e.key === "Escape" && e.shiftKey) || e.target.closest?.("#whoami, #join")) return;   // (the name card stands above the help)
  if (e.key === "Escape") { e.preventDefault(); e.stopPropagation(); if (e.target.matches?.("input, select, textarea")) e.target.blur(); else closeModal(); return; }
  if (e.target.matches?.("input, select, textarea")) { e.stopPropagation(); return; }   // typed into a field of the window (Settings): only for the field
  if (e.ctrlKey || e.metaKey || e.altKey) return;
  if (e.key === "?") { e.stopPropagation(); if (helpAt === "welcome" || helpAt === "settings") openHelp(); else closeModal(); return; }
  if (e.target.closest && e.target.closest(".hp-nav") && /^Arrow/.test(e.key)) { const i = HELP.findIndex((q) => q[0] === helpAt), n = (i + (/Down|Right/.test(e.key) ? 1 : HELP.length - 1)) % HELP.length; e.preventDefault(); e.stopPropagation(); openHelp(HELP[n][0]); return; }
  if (e.key === "4" && helpAt === "settings") { e.stopPropagation(); closeModal(); return; }
  if (e.key === "/" && helpAt === "settings") { e.preventDefault(); e.stopPropagation(); const el = $("setFind"); if (el) { el.focus(); el.select(); } return; }
  if (/^[vgdluprftiaosn0123wex[\]]$/i.test(e.key)) { closeModal(); return; }
  e.stopPropagation();
}, true);

// ---- getting started: a short list under the side panel that ticks itself off from what is really there
const guide = (() => { try { const g = JSON.parse(localStorage.fbGuide || "null"); if (g) return g; } catch (e) {} return localStorage.fbSeenHelp ? { hidden: true } : { shut: narrow.matches }; })();   // hidden, shut, sent, started
const guideSave = () => { localStorage.fbGuide = JSON.stringify(guide); };
const guideEl = document.createElement("section"); guideEl.id = "guide"; guideEl.setAttribute("aria-label", "Getting started"); $("insp").after(guideEl);
let guideDrawn = "", guideHeld = false;
const jobHas = (j, f) => S.places.some((p) => p.id === j[f]);
function guideJob() {   // the job the list is about: the one that is furthest along
  const n = (j) => (jobHas(j, "load") ? 1 : 0) + (jobHas(j, "dump") ? 1 : 0) + (j.trucks.length ? 1 : 0) + (j.active ? 4 : 0);
  return [...S.jobs].sort((a, b) => n(b) - n(a) || b.id - a.id)[0] || null;
}
function guideTruck(j) {   // the nearest truck that is free
  const at = S.places.find((p) => p.id === j.load) || { x: 0, z: 0 }, far = (m) => Math.hypot(m.x - at.x, m.z - at.z);
  return S.machines.filter((m) => isTruck(m) && canGo(m) && !jobOfTruck(m.name) && S.seated !== m.name && !onTrip(m)).sort((a, b) => far(a) - far(b))[0] || null;
}
function guideSteps() {
  const j = guideJob(), jn = j ? esc(j.name) : "", free = j && guideTruck(j), dug = !!j && jobHas(j, "load") && (!j.loader || jobHas(j, "dig")), dump = !!j && jobHas(j, "dump"), crew = !!j && j.trucks.length > 0, ready = dug && dump && crew;
  const loader = S.machines.some((m) => canLoad(m)), btn = (a, t, cls = "pri") => `<button class="btn sm ${cls}" data-g="${a}">${t}</button>`;
  return [
    { ok: !!guide.sent, t: "Send a machine somewhere", d: "Pick a machine, then click where it should go.", b: btn("send", "Pick a machine") },
    { ok: dug, t: "Show a loader where to di)FBPAGE",
    R"FBPAGE(g", d: loader ? "Press where the bucket should meet the pile and drag towards the pile. The board adds a job and a load spot." : "There is no loader on the site. A job can do without: make a load spot, and choose it in a new job's Setup.", b: loader ? btn("dig", "Dig here") : btn("load", "Make a load spot") + btn("newjob", "+ New job", "") },
    { ok: dump, t: "Make a dump spot", d: j ? `Press where a truck's front should stop to tip, and drag the way it drives in. It goes into ${jn}.` : "Where trucks tip. First the dig: that makes the job it goes into.", b: j ? btn("dump", "Make the dump spot") : "" },
    { ok: crew, t: "Put trucks on the job", d: j ? `They go round between the load spot and the dump spot of ${jn}.` : "First the dig: that makes the job.", b: j ? (free ? btn("add", `Add ${esc(nice(free.name))}`) : "") + btn("pick", "Pick on the map", free ? "" : "pri") : "" },
    { ok: !!guide.started, t: "Start the job", d: ready ? `The trucks of ${jn} set off as soon as you press it. STOP ALL stops them.` : "It needs a load spot, a dump spot and a truck first.", b: ready ? btn("start", `&#x25B6; Start ${jn}`, "go") + btn("jobs", "Open Jobs", "") : "" },
  ];
}
function renderGuide() {
  if (connected) {   // seen once is enough for these two: a trip ends, and so does a job
    const was = guide.sent + "" + guide.started;
    if (S.machines.some(onTrip)) guide.sent = true;
    if (S.jobs.some((j) => j.trucks.length && (j.active || j.loads > 0))) guide.started = true;
    // it steps back by itself: folded once there is a job, put away once one has started (Settings brings it back)
    if (S.jobs.length && !guide.autoShut) { guide.autoShut = true; if (!guide.hidden) guide.shut = true; }
    if (guide.started && !guide.autoHid) { guide.autoHid = true; if (!guide.hidden) { guide.hidden = true; if (performance.now() > 8000) toast("Getting started is put away: Settings brings it back"); } }
    if (was !== guide.sent + "" + guide.started) guideSave();
  }
  const show = connected && S.host && !guide.hidden; let h = "";
  if (show) {
    const st = guideSteps(), n = st.filter((s) => s.ok).length, now = st.findIndex((s) => !s.ok), open = !guide.shut;
    h = `<div class="gh"><button class="gt" data-g="fold" aria-expanded="${open}">Getting started<span class="gn">${now < 0 ? "all done" : open ? `${n} of ${st.length}` : "next: " + st[now].t}</span></button><button class="gx" data-g="hide" title="Put the list away. You find it again in Settings and in the help (?)" aria-label="Put the list away">&times;</button></div><div class="gb"><i style="width:${(n / st.length) * 100}%"></i></div>`;
    if (open) h += `<ol>${st.map((s, i) => `<li class="${s.ok ? "ok" : i === now ? "now" : ""}"><i>${s.ok ? "&#x2713;" : i + 1}</i><div>${i === now ? `<b>${s.t}</b>${s.d}${s.b ? `<div class="btns">${s.b}</div>` : ""}` : s.t}</div></li>`).join("")}</ol>`;
    const j = guideJob(), held = open && now < 0 && j && j.active && j.trucks.map(machine).filter(Boolean).map((m) => stateOf(m).need).find((q) => q && q.bad);
    if (held) h += `<div class="note" style="margin:-4px 14px 14px"><b>${esc(held.title)}:</b> ${esc(held.why)}</div>`;
    if (open && now < 0) h += `<div class="btns" style="margin:-4px 14px 12px"><button class="btn sm pri" data-g="hide">Done, put it away</button><button class="btn sm" data-g="help">Open the help</button></div>`;
  }
  if (h === guideDrawn || guideHeld) return;
  const f = guideEl.contains(document.activeElement) && document.activeElement.dataset.g, top = guideEl.scrollTop;
  guideDrawn = h; guideEl.innerHTML = h; guideEl.classList.toggle("show", show); guideEl.scrollTop = top;
  if (f) { const b = guideEl.querySelector(`[data-g="${f}"]`); if (b) b.focus({ preventScroll: true }); }
}
function guideOpen() { guide.hidden = guide.shut = false; guideSave(); renderGuide(); }
function guideShow() { guideOpen(); if (!connected || !S.host) toast("The list shows once this game drives the site"); }
function guideDig() {
  const b = toolRect("dig"), ls = S.machines.filter((m) => canLoad(m));
  if (ls.length === 1) { ui.digLoader = ls[0].name; setTool("dig"); } else pickLoaderThen(b.left, b.bottom + 8, () => {});
}
guideEl.addEventListener("pointerdown", () => { guideHeld = true; }); for (const ev of ["pointerup", "pointercancel"]) addEventListener(ev, () => setTimeout(() => { guideHeld = false; }, 0));
guideEl.onclick = (e) => {
  const b = e.target.closest("[data-g]"); if (!b) return; const a = b.dataset.g, j = guideJob(); guideHeld = false;
  if (a === "fold") guide.shut = !guide.shut;
  else if (a === "hide") { guide.hidden = true; toast("Put away. It is in Settings and in the help (?)"); }
  else if (a === "help") openHelp("start"); else if (a === "send") startSend(); else if (a === "dig") guideDig(); else if (a === "load") setTool("load"); else if (a === "jobs") setTab("jobs");
  else if (a === "newjob") api("job.set", {}).then((r) => r.ok && setTab("jobs"));
  else if (j && a === "dump") { ui.pick = { job: j.id, field: "dump" }; setTool("dump"); setHint(`Press where the truck's front should stop to tip, drag the way it drives in. It goes into <b>${esc(j.name)}</b> · Esc to cancel`); }
  else if (j && a === "add") { const m = guideTruck(j); if (m) api("job.set", { id: j.id, addTruck: m.name }).then((r) => { if (r.ok) { toast(`${nice(m.name)} is on ${j.name}`); setTab("jobs"); } }); }
  else if (j && a === "pick") { setTab("jobs"); startPick(j.id, "truck"); }
  else if (j && a === "start") api("job.start", { id: j.id }).then((r) => { if (r.ok) { toast(`${j.name} is running`); setTab("jobs"); } });
  guideSave(); renderGuide();
};
setInterval(() => { if (!connected || document.hidden) renderGuide(); }, 1000);   // (with the game answering, each state renders it)
// the first visit: the welcome, once the site is there. Who came as a guest gets it again the first time as a host
const firstVisit = setInterval(() => {
  const seen = localStorage.fbSeenHelp; if (STRIP_ONLY || (seen && seen !== "guest")) { clearInterval(firstVisit); return; }
  if (!connected || (seen === "guest" && !S.host)) return;
  clearInterval(firstVisit); localStorage.fbSeenHelp = S.host ? "1" : "guest"; guideSave(); if (!helpAt) openWelcome();
}, 300);
// ======================================================================================================== ore sites
// An area a loader digs out point by point (src/board_site.cpp). The Ore site tool (A): click round its corners, or press
// and drag a rectangle. The board puts the dig points in, row by row from the edge nearest the loader, and moves the
// loader's dig place (and, once it has gone far, the load spot) from one to the next as each is dug.
PLACE_COLOR.site = "#7d4bb3"; KIND3.site = "Ore site"; ui.sitePts = [];
const siteById = (id) => (S.sites || []).find((s) => s.id === id);
const siteOfJob = (j) => (j && j.site ? siteById(j.site) : null);
const siteDug = (s) => [...(s.done || "")].filter((c) => c === "1").length;
function siteProgress(s) {
  const n = s.cells.length;
  if (s.cur >= n) return `dug out · all ${n} points`;
  if (s.cur < 0 || !s.job) return `${siteDug(s)} of ${n} points dug · no job digs it`;
  return `point ${s.cur + 1} of ${n} · ${siteDug(s)} dug`;
}
const siteSub = (j) => { const s = siteOfJob(j); return s ? ` · ${esc(s.name)}, ${s.cur >= s.cells.length ? "dug out" : `point ${s.cur + 1} of ${s.cells.length}`}` : ""; };
function drawSites() {
  const col = PLACE_COLOR.site;
  for (const s of S.sites || []) {
    if (!s.pts || s.pts.length < 3) continue;
    const sel = ui.sel && ui.sel.type === "site" && ui.sel.id === s.id, hov = ui.hover && ui.hover.type === "site" && ui.hover.id === s.id;
    cx.lineJoin = "round"; pathLine([...s.pts, s.pts[0]]); cx.fillStyle = sel ? "rgba(47,111,179,.10)" : "rgba(125,75,179,.10)"; cx.fill();
    cx.strokeStyle = "rgba(255,252,243,.8)"; cx.lineWidth = sel || hov ? 5.5 : 4; cx.stroke(); cx.setLineDash([8, 5]); cx.strokeStyle = sel ? "#2f6fb3" : col; cx.lineWidth = sel || hov ? 2.6 : 1.8; cx.stroke(); cx.setLineDash([]);
    // each point's cell lies ahead of it (the face it digs into): dug ones filled in, the one being dug outlined
    const h = s.h * DEG, u = [Math.sin(h), Math.cos(h)], v = [Math.cos(h), -Math.sin(h)], k = s.step / 2 * 0.88, big = s.step * view.s > 7;
    s.cells.forEach(([x, z], i) => {
      const done = s.done[i] === "1", now = i === s.cur; if (!big && !done && !now) return;
      const c = [x + u[0] * s.step / 2, z + u[1] * s.step / 2], q = [[1, 1], [1, -1], [-1, -1], [-1, 1]].map(([a, b]) => [c[0] + (u[0] * a + v[0] * b) * k, c[1] + (u[1] * a + v[1] * b) * k]);
      pathLine([...q, q[0]]);
      if (done) { cx.fillStyle = "rgba(125,75,179,.42)"; cx.fill(); }
      else if (now) { cx.strokeStyle = "#fff"; cx.lineWidth = 5; cx.stroke(); cx.strokeStyle = col; cx.lineWidth = 2.5; cx.stroke(); }
      else { cx.strokeStyle = "rgba(125,75,179,.4)"; cx.lineWidth = 1; cx.stroke(); }
    });
    const xs = s.pts.map((p) => p[0]), zs = s.pts.map((p) => p[1]), [sx, sy] = toS((Math.min(...xs) + Math.max(...xs)) / 2, (Math.min(...zs) + Math.max(...zs)) / 2);
    if (ui.labels || sel || hov) mapLabels.push({ k: "s" + s.id, t: `${s.name} · ${siteProgress(s).replace(/ · no job digs it$/, "")}`, s: s.name, brief: view.s < .9 && !sel && !hov, box: [sx, sy, 8, 8], pr: sel ? 1 : hov ? 3 : 6, force: sel || hov, chip: sel ? SEL_CHIP : { bg: "rgba(255,253,247,.94)", fg: shade(col, -38), line: col } });
  }
  // the one being drawn
  if (ui.tool !== "site") return;
  let pts = ui.sitePts.slice();
  if (drag && drag.kind === "siterect" && drag.moved && drag.w1) { const [a, b] = drag.w0, [c, d] = drag.w1; pts = [[a, b], [c, b], [c, d], [a, d]]; }
  else if (pts.length && mouse.w && mouse.over) pts.push(mouse.w);
  if (pts.length > 1) { pathLine(pts.length > 2 ? [...pts, pts[0]] : pts); if (pts.length > 2) { cx.fillStyle = "rgba(125,75,179,.16)"; cx.fill(); } cx.strokeStyle = "rgba(255,252,243,.9)"; cx.lineWidth = 4.5; cx.stroke(); cx.strokeStyle = col; cx.lineWidth = 2; cx.stroke(); }
  ui.sitePts.forEach(([x, z], i) => { const [a, b] = toS(x, z), first = i === 0 && ui.sitePts.length > 2; cx.fillStyle = first ? col : "#fff"; cx.strokeStyle = first ? "#fff" : col; cx.lineWidth = 2; cx.beginPath(); cx.arc(a, b, first ? 6.5 : 4.5, 0, 7); cx.fill(); cx.stroke(); });
  if (pts.length > 2) { const n = pts.length, c = pts.reduce((a, p) => [a[0] + p[0] / n, a[1] + p[1] / n], [0, 0]), [a, b] = toS(...c); mapLabels.push({ k: "sdraft", t: `${Math.round(polyArea(pts))} m²`, box: [a, b, 4, 4], pr: 0, force: true, chip: { bg: col, fg: "#fff", line: "#fff" } }); }
}
function sitePress(w, e, px, py) {
  if (!ui.digLoader) { pickLoaderThen(e.clientX, e.clientY, () => setTool("site")); return; }
  const pts = ui.sitePts;
  if (e.detail >= 2 && pts.length >= 3) { finishSite(); return; }
  if (pts.length >= 3) { const [a, b] = toS(...pts[0]); if (Math.hypot(px - a, py - b) < 10) { finishSite(); return; } }   // back on the first corner: closed
  if (!pts.length) { drag = { kind: "siterect", w0: w, px, py, moved: false }; return; }   // a click is the first corner; a drag, a rectangle
  const last = pts[pts.length - 1]; if (Math.hypot(w[0] - last[0], w[1] - last[1]) < nearLast()) return;
  pts.push(w); setHint();
}
function siteRelease(d) {
  if (d.moved && d.w1) { const [a, b] = d.w0, [c, e] = d.w1; ui.sitePts = [[a, b], [c, b], [c, e], [a, e]]; finishSite(); }
  else { ui.sitePts.push(d.w0); setHint(); }
}
async function finishSite() {
  const pts = ui.sitePts; if (!pts.length) return;
  if (pts.length < 3) { toast("An ore site needs three corners or more: click round it, or press and drag a rectangle"); return; }
  ui.sitePts = []; setHint();
  const r = await api("site.set", { pts: pts.map((p) => [p[0], p[1]]), ...(ui.digLoader ? { loader: ui.digLoader } : {}) });
  if (!r.ok) { if (ui.tool === "site") { ui.sitePts = pts; setHint(); } return; }
  setTool("select"); select({ type: "site", id: r.id });
  offerUndo(`Ore site added: ${Math.round(polyArea(pts))} m²${ui.digLoader ? `, ${nice(ui.digLoader)} digs it` : ""}`, async () => { await api("site.del", { id: r.id }); if (ui.sel && ui.sel.type === "site" && ui.sel.id === r.id) select(null); });
}
Object.assign(HINT3, {
  sfinish: () => finishSite(), sback: () => { ui.sitePts.pop(); setHint(); },
  sloader: (e) => { const r = e.currentTarget.getBoundingClientRect(); pickLoaderThen(r.left, r.bottom + 4, () => setTool("site")); },
});
function siteHint() {
  if (!ui.digLoader) return "Pick the loader that digs it: press anywhere on the map";
  const n = ui.sitePts.length, more = S.machines.filter((m) => canLoad(m)).length > 1 && !n;
  return stepHint(`${esc(nice(ui.digLoader))} digs out an ore site${n ? ` · ${n} corner${n > 1 ? "s" : ""}` : ""}`, ["Click a corner, or press and drag a rectangle", "click round it", "double-click the last corner"], n ? 1 : 0, n ? "" : "It is dug point by point, from the edge nearest the loader.")
    + hintButtons(n ? [["sfinish", "Finish", "Enter", "pri", n < 3], ["sback", "Undo corner", "Esc"]] : [...(more ? [["sloader", "Other loader"]] : []), ["cancel", "Cancel", "Esc"]]);
}
function siteTip(s) { return `<b>${esc(s.name)}</b> · ore site<br>${esc(siteProgress(s))}${s.job && jobById(s.job) ? "<br>dug by " + esc(jobById(s.job).name) : ""}`; }
function siteRow3(s) { return `<div class="row p3" tabindex="0" data-s="${s.id}" title="Show it on the map">${MARK3("site")}<div class="grow"><div class="nm">${esc(s.name)}</div><div class="sub">${esc(siteProgress(s))}</div></div><div class="right">${Math.round(polyArea(s.pts))} m²</div></div>`; }
function siteCard(s) {
  const j = s.job && jobById(s.job), loaders = S.machines.filter((m) => canLoad(m) && !jobOfLoader(m.name));
  let h = `<div class="card p3" data-key3="s${s.id}"><h4>${MARK3("site")}<input value="${esc(s.name)}" data-sname="${s.id}" maxlength="40" aria-label="name of this ore site" title="Click to rename it"></h4>`;
  h += `<div class="muted">The loader digs this area out point by point, the row nearest it first. A point is done when the ground over it has come down ${s.grade != null ? `to ${s.grade} m` : `${s.depth} m`}, or after ${s.loads} truckload${s.loads === 1 ? "" : "s"} from it.</div><div class="kv">`;
  h += `<span>Dug by</span><span class="fx"><select data-sjob="${s.id}" aria-label="the job that digs it" style="max-width:100%"><option value="0">no job</option>${S.jobs.map((q) => `<option value="j${q.id}" ${j && q.id === j.id ? "selected" : ""}>${esc(q.name)}${q.loader ? " · " + esc(nice(q.loader)) : ""}</option>`).join("")}${loaders.map((m) => `<option value="l${esc(m.name)}">${esc(nice(m.name))} (a new job)</option>`).join("")}</select></span>`;
  h += `<span>Progress</span><span>${esc(siteProgress(s))}${s.down != null && s.cur >= 0 && s.cur < s.cells.length ? ` · ground ${s.down.toFixed(1)} m down` : ""}${s.cur >= 0 && s.cur < s.cells.length && s.loadsAt ? ` · ${s.loadsAt} load${s.loadsAt ===)FBPAGE",
    R"FBPAGE( 1 ? "" : "s"} from it` : ""}</span>`;
  h += `<span>Digs facing</span><span class="fx"><input type="number" step="5" value="${s.h.toFixed(0)}" data-sh="${s.id}" style="width:62px" aria-label="digs facing, degrees">° <span class="muted">${facing(s.h)}</span><button class="btn sm" data-sturn="90" title="Dig it the other way across">Turn 90°</button></span>`;
  h += `<span>Points</span><span class="field"><input type="number" min="2" max="50" step="1" value="${+s.step.toFixed(1)}" data-sf="step" style="width:62px" aria-label="metres between dig points"> <span class="muted">m apart · ${s.cells.length} points</span></span>`;
  h += `<span>Dig down</span><span class="field"><input type="number" min="0.2" max="20" step="0.1" value="${s.depth}" data-sf="depth" style="width:62px" aria-label="metres to dig down at each point"> <span class="muted">m at each point</span></span>`;
  h += `<span>Cut to</span><span class="field"><input type="number" step="0.1" placeholder="no grade" value="${s.grade ?? ""}" data-sgrade="${s.id}" style="width:90px" aria-label="grade height"> <span class="muted">m height (instead)</span></span>`;
  h += `<span>Or after</span><span class="field"><input type="number" min="1" max="200" step="1" value="${s.loads}" data-sf="loads" style="width:62px" aria-label="truckloads per point"> <span class="muted">truckloads</span></span></div>`;
  h += `<div class="muted">Where the board can't read the ground, the truckloads decide. Change the outline by drawing it again.</div>`;
  h += `<div class="btns"><button class="btn sm" data-sshow="1">Show on the map</button>${s.cur >= 0 && s.cur < s.cells.length && j ? `<button class="btn sm" data-sskip="1" title="This point is done, or can't be dug: on to the next">Next point</button>` : ""}<button class="btn sm" data-sreset="1" title="Dig every point again">Start over</button><button class="btn danger sm" data-del="1">Delete</button></div></div>`;
  return h;
}
function showSite(s) { const xs = s.pts.map((q) => q[0]), zs = s.pts.map((q) => q[1]); showRoad({ pts: [[Math.min(...xs), Math.min(...zs)], [Math.max(...xs), Math.max(...zs)]] }); }
function bindSites(P) {
  const sid = () => ui.sel && ui.sel.type === "site" ? ui.sel.id : 0;
  P.querySelectorAll("[data-s]").forEach((el) => (el.onclick = () => { const s = siteById(+el.dataset.s); if (s) { select({ type: "site", id: s.id }); showSite(s); } }));
  P.querySelectorAll("[data-sname]").forEach((el) => (el.onchange = () => api("site.set", { id: +el.dataset.sname, name: el.value })));
  P.querySelectorAll("[data-sh]").forEach((el) => (el.onchange = () => api("site.set", { id: +el.dataset.sh, h: +el.value })));
  P.querySelectorAll("[data-sturn]").forEach((el) => (el.onclick = () => { const s = siteById(sid()); if (s) api("site.set", { id: s.id, h: s.h + 90 }); }));
  P.querySelectorAll("[data-sf]").forEach((el) => (el.onchange = () => { if (el.value !== "" && +el.value > 0) api("site.set", { id: sid(), [el.dataset.sf]: +el.value }); }));
  P.querySelectorAll("[data-sgrade]").forEach((el) => (el.onchange = () => api("site.set", { id: +el.dataset.sgrade, grade: el.value === "" ? null : +el.value })));
  P.querySelectorAll("[data-sjob]").forEach((el) => (el.onchange = () => {
    const s = siteById(+el.dataset.sjob), v = el.value; if (!s) return;
    if (v === "0") { if (s.job) api("job.set", { id: s.job, site: 0 }); }
    else api("site.set", v[0] === "j" ? { id: s.id, job: +v.slice(1) } : { id: s.id, loader: v.slice(1) });
  }));
  P.querySelectorAll("[data-sshow]").forEach((el) => (el.onclick = () => { const s = siteById(sid()); if (s) showSite(s); }));
  P.querySelectorAll("[data-sskip]").forEach((el) => (el.onclick = () => api("site.skip", { id: sid() })));
  P.querySelectorAll("[data-sreset]").forEach((el) => (el.onclick = () => { const s = siteById(sid()); if (s && confirm(`Dig all of ${s.name} again, from the first point?`)) api("site.reset", { id: s.id }); }));
}
async function deleteSite(id) {
  const s = siteById(id); if (!s) return;
  const keep = { name: s.name, pts: s.pts, h: s.h, step: s.step, depth: s.depth, loads: s.loads, grade: s.grade ?? null, ...(s.job ? { job: s.job } : {}) };
  if (!(await api("site.del", { id })).ok) return;
  if (ui.sel && ui.sel.type === "site" && ui.sel.id === id) select(null);
  offerUndo(`${s.name} deleted`, async () => { const r = await api("site.set", keep); if (r.ok) { select({ type: "site", id: r.id }); toast(`${s.name} is back, not yet dug`); } });
}

// ======================================================================================================== waiting spots (board_wait.cpp)
// Where trucks wait their turn for a load or dump place: up to three spots on the place, the first one used first. Set from the
// place's card or its right-click menu, placed like a dump spot (press where the truck's front stops, drag the way it faces).
// Self-contained: the rest of the page calls in through waitDraw, waitPlaceHtml, bindWait, waitPlaceItems and waitDrop.
const WAIT_MAX = 3, waitOk = (p) => p && (p.kind === "load" || p.kind === "dump");
STEPS3.wait = ["Press where the truck's front stops to wait", "drag the way it faces, let go"]; KIND3.wait = "Waiting spot"; PLACE_COLOR.wait = PLACE_COLOR.load; ui.wait = null;
function waitStart(p, slot) {   // slot: the one to move; none: a new one
  if (!waitOk(p)) { toast("Waiting spots are for load and dump places: select one first", true); return; }
  if (!iManage()) return;
  const n = (p.waits || []).length; if (slot == null) slot = n;
  if (slot >= WAIT_MAX) { toast("A place has three waiting spots at most", true); return; }
  select({ type: "place", id: p.id }); setTool("wait");
  ui.wait = { place: p.id, slot }; PLACE_COLOR.wait = PLACE_COLOR[p.kind]; KIND3.wait = `Waiting spot${slot ? " " + (slot + 1) : ""} for ${esc(p.name)}`;
  setHint(); markDirty();
}
async function waitSet(p, waits, say) {
  const was = p.waits || null, r = await api("place.set", { id: p.id, waits: waits.length ? waits : null });
  if (!r.ok) return r;
  (r.warnings || []).forEach((t) => toast(t, true));
  if (say) offerUndo(say, () => api("place.set", { id: p.id, waits: was }));
  return r;
}
async function waitDrop(w, h) {   // let go on the map: the spot is set
  const ws = ui.wait, p = ws && placeById(ws.place); setTool("select"); if (!p) return;
  const l = (p.waits || []).map((q) => q.slice()), moved = ws.slot < l.length; l[ws.slot] = [Math.round(w[0] * 10) / 10, Math.round(w[1] * 10) / 10, Math.round(h)];
  await waitSet(p, l, moved ? "Waiting spot moved" : `Trucks wait their turn for ${p.name} here`);
}
// on the map: a spot's body moves it, the handle in front of it turns it (shown while its place is selected)
function waitHit(px, py, selOnly) {
  if (ui.tool !== "select") return null;
  for (const p of S.places || []) {
    if (!waitOk(p) || !(p.waits || []).length) continue;
    const sel = ui.sel && ui.sel.type === "place" && ui.sel.id === p.id; if (selOnly !== sel) continue;
    for (let i = p.waits.length - 1; i >= 0; i--) {
      const [x, z, h] = p.waits[i], [sx, sy] = toS(x, z), [dx, dy] = dirS(h);
      if (sel && view.s >= PLACE_FAR) { const L = handleLen(); if (Math.hypot(px - sx - dx * L, py - sy - dy * L) < 10) return { type: "wait", id: p.id, i, part: "turn" }; }
      const a = (px - sx) * dx + (py - sy) * dy, b = Math.abs((px - sx) * -dy + (py - sy) * dx), len = Math.max(10.5 * view.s, 14), wd = Math.max(1.6 * view.s, 7);
      if (view.s < PLACE_FAR ? Math.hypot(px - sx, py - sy) < 8 : a > -len && a < Math.max(1.5 * view.s, 4) && b < wd) return { type: "wait", id: p.id, i, part: "move" };
    }
  }
  return null;
}
function waitDragMove(d, e) {
  const p = placeById(d.id), q = p && p.waits && p.waits[d.i]; if (!q) return; d.moved = true;
  if (d.kind === "wturn") { let h = headingFrom(mouse.w[0] - q[0], mouse.w[1] - q[1]); if (e.shiftKey) h = Math.round(h / 15) * 15; q[2] = Math.round(h); }
  else { const o = d.was[d.i]; q[0] = Math.round((o[0] + mouse.w[0] - d.w0[0]) * 10) / 10; q[1] = Math.round((o[1] + mouse.w[1] - d.w0[1]) * 10) / 10; }
  markDirty();
}
async function waitDragUp(d) {
  const p = placeById(d.id); if (!p) return;
  const r = await api("place.set", { id: p.id, waits: p.waits.map((q) => q.slice()) });
  if (!r.ok) { p.waits = d.was; markDirty(); return; }
  (r.warnings || []).forEach((t) => toast(t, true));
  offerUndo(d.kind === "wturn" ? "Waiting spot turned" : "Waiting spot moved", () => api("place.set", { id: p.id, waits: d.was }));
}
const waitTurn = (p, i, by) => { const l = (p.waits || []).map((q) => q.slice()); if (!l[i]) return; l[i][2] = ((Math.round(l[i][2] + by) % 360) + 360) % 360; return waitSet(p, l, by === 180 ? "Waiting spot turned around" : "Waiting spot turned"); };
const waitClear = (p, i) => waitSet(p, (p.waits || []).filter((_, k) => k !== i), "Waiting spot cleared");
function waitDraw() {
  const placing = ui.tool === "wait" && ui.wait ? ui.wait : null;
  for (const p of S.places || []) {
    if (!waitOk(p) || !(p.waits || []).length && !(placing && placing.place === p.id)) continue;
    const col = PLACE_COLOR[p.kind], sel = ui.sel && ui.sel.type === "place" && ui.sel.id === p.id, [px, py] = toS(p.x, p.z);
    const link = (x, z, c) => { const [a, b] = toS(x, z); cx.save(); cx.setLineDash([2, 6]); cx.lineCap = "round"; cx.strokeStyle = c; cx.globalAlpha = sel ? .9 : .55; cx.lineWidth = sel ? 2 : 1.5; cx.beginPath(); cx.moveTo(a, b); cx.lineTo(px, py); cx.stroke(); cx.restore(); };
    (p.waits || []).forEach(([x, z, h], i) => {
      if (placing && placing.place === p.id && placing.slot === i) return;   // (the one being moved: its draft is drawn instead)
      const bad = (p.waitBad || [])[i], c = bad ? "#c0392b" : col, [sx, sy] = toS(x, z); if (sx < -400 || sy < -400 || sx > W + 400 || sy > H + 400) return;
      link(x, z, c);
      if (view.s < PLACE_FAR) { cx.beginPath(); cx.arc(sx, sy, 4, 0, 7); cx.fillStyle = "rgba(255,252,243,.95)"; cx.fill(); cx.setLineDash([2, 2]); cx.strokeStyle = c; cx.lineWidth = 1.8; cx.stroke(); cx.setLineDash([]); return; }
      const [, , dx, dy] = ghostTruck(x, z, h, c, true); arrow(sx, sy, dx, dy, 8, c, 2);
      if (sel && iManage()) {   // its turn handle, as a place has
        const L = handleLen(), hx = sx + dx * L, hy = sy + dy * L, stem = () => { cx.beginPath(); cx.moveTo(sx, sy); cx.lineTo(hx, hy); cx.stroke(); };
        cx.strokeStyle = "rgba(255,255,255,.8)"; cx.lineWidth = 4; stem(); cx.strokeStyle = "#2f6fb3"; cx.lineWidth = 1.5; cx.setLineDash([3, 3]); stem(); cx.setLineDash([]);
        cx.lineWidth = 2; cx.fillStyle = "#fff"; cx.beginPath(); cx.arc(hx, hy, 6, 0, 7); cx.fill(); cx.stroke();
      }
      const who = (p.waitWho || [])[i], n = p.waits.length > 1 ? " " + (i + 1) : "";
      mapLabels.push({ k: "w" + p.id + "." + i, t: bad ? `wait${n}: not used` : sel || who ? `wait${n} · ${sel ? p.name : nice(who)}` : `wait${n}`, s: "wait" + n, x: sx - dx * 5 * view.s, y: sy - dy * 5 * view.s - Math.max(8, 2.2 * view.s), c: bad ? "#a02c20" : "#3b3f45", b: 1, pr: sel ? 2 : 7 });
    });
    if (placing && placing.place === p.id && (drag && drag.kind === "new" ? drag.w0 : mouse.over && mouse.w)) { const at = drag && drag.kind === "new" ? drag.w0 : mouse.w; link(at[0], at[1], col); }
  }
}
function waitPlaceItems(p) {   // more lines for a place's right-click menu
  if (!waitOk(p) || !iManage()) return [];
  const n = (p.waits || []).length, dot = `<span class="dot" style="background:${PLACE_COLOR[p.kind]};opacity:.6"></span>`;
  const a = [n < WAIT_MAX ? { html: `${dot}${n ? "Add another waiting spot…" : "Set waiting spot…"}`, fn: () => waitStart(p) } : null, n === 1 ? { text: "Move its waiting spot…", fn: () => waitStart(p, 0) } : null, n ? { text: n > 1 ? "Clear its waiting spots" : "Clear its waiting spot", fn: () => waitSet(p, [], n > 1 ? "Waiting spots cleared" : "Waiting spot cleared") } : null];
  return a.filter(Boolean);
}
function waitPlaceHtml(p) {
  if (!waitOk(p)) return "";
  const ws = p.waits || [], can = iManage(), col = PLACE_COLOR[p.kind];
  let h = `<div class="kv" style="margin-top:6px">`;
  if (!ws.length) h += `<span title="Where trucks wait their turn for this place">Waiting spot</span><span class="fx"><span class="muted">on the road behind</span> ${can ? `<button class="btn sm" data-wset="-1" title="Say where trucks wait their turn for ${esc(p.name)}: press where the truck's front stops, drag the way it faces">Set</button>` : ""}</span>`;
  ws.forEach(([x, z, hd], i) => {
    const who = (p.waitWho || [])[i], bad = (p.waitBad || [])[i];
    h += `<span${i ? ' class="muted"' : ' title="Where trucks wait their turn for this place"'}>${i ? "then spot " + (i + 1) : "Waiting spot"}</span><span class="fx"><span style="color:${bad ? "#c0392b" : col}">&#x25A2;</span> x ${x.toFixed(0)} · z ${z.toFixed(0)}, faces ${facing(hd)}${who ? ` <span class="pil wait">${esc(nice(who))}</span>` : ""}${bad ? ` <span class="pil bad">not used</span>` : ""} <button class="btn sm" data-wshow="${i}" title="Show it on the map">Show</button>${can ? `<button class="btn sm" data-wrot="${i}:-15" title="Turn it 15° to the left (or drag the round handle in front of it on the map)" aria-label="Turn left 15 degrees">&#x27F2;</button><button class="btn sm" data-wrot="${i}:15" title="Turn it 15° to the right" aria-label="Turn right 15 degrees">&#x27F3;</button><button class="btn sm" data-wrot="${i}:180" title="Turn it around">Turn around</button><button class="btn sm" data-wset="${i}" title="Put it somewhere else (or drag it on the map)">Move</button><button class="btn sm" data-wclr="${i}">Clear</button>` : ""}</span>`;
  });
  if (ws.length && ws.length < WAIT_MAX && can) h += `<span></span><span class="fx"><button class="btn sm" data-wset="-1" title="A second truck waits there while the first spot is taken">Add another</button></span>`;
  h += `</div>`;
  if (ws.length) h += `<div class="muted">A truck whose turn it is not yet waits ${ws.length > 1 ? "at the first free spot" : "there"} instead of on the road${ws.length > 1 ? "" : "; a second one waits on the road"}, and drives on to ${esc(p.name)} when it is free.</div>`;
  for (const t of p.waitWarn || []) h += `<div class="need" style="margin-top:4px">${esc(t)}</div>`;
  return h;
}
function bindWait(P) {
  const sel = () => ui.sel && ui.sel.type === "place" && placeById(ui.sel.id);
  P.querySelectorAll("[data-wset]").forEach((el) => (el.onclick = () => { const p = sel(), i = +el.dataset.wset; if (p) waitStart(p, i < 0 ? null : i); }));
  P.querySelectorAll("[data-wrot]").forEach((el) => (el.onclick = () => { const p = sel(), [i, by] = el.dataset.wrot.split(":").map(Number); if (p) waitTurn(p, i, by); }));
  P.querySelectorAll("[data-wclr]").forEach((el) => (el.onclick = () => { const p = sel(); if (p) waitClear(p, +el.dataset.wclr); }));
  P.querySelectorAll("[data-wshow]").forEach((el) => (el.onclick = () => { const p = sel(), q = p && (p.waits || [])[+el.dataset.wshow]; if (q) cent)FBPAGE",
    R"FBPAGE(erOn(q[0], q[1]); }));
}

// ======================================================================================================== drawn ways (manual.cpp)
// Entry and exit paths of places, waypoints a job's legs pass, exact roads. Self-contained: the rest of the page calls in through
// manualDraw, manualHit/Down/Move/Up, manualKey, manualMenu, manualHint and the …Html/bind… functions below.
//   E: draw the selected place's entry path (from where it starts, towards the place; it ends on the mark by itself)
//   X: draw its exit path (from the mark on). B while drawing: forwards / backing. Enter or double-click: done. Esc: a point back.
//   W: put a waypoint (drag to set the way it faces). Drag waypoints and path points to move them; right-click them for more.
const MP = { entry: "#0b8a74", exit: "#8a4fd0", way: "#c2306f", exact: "#1d1a16", bad: "#d33" };
const mpWays = () => S.waypoints || [];
const mpWay = (id) => mpWays().find((w) => w.id === id);
const mpPlaceOk = (p) => p && p.kind !== "fill" && p.kind !== "dig";
async function mpCheck(pts, rev) {   // can it be driven? (the board's own check: turns a hauler makes, ground)
  try { const r = await fetch("/api/cmd", { method: "POST", headers: { "Content-Type": "application/json", "X-Fleet-Board": "1" }, body: JSON.stringify({ op: "path.check", pts, rev }) }); return await r.json(); } catch (e) { return null; }
}
function mpFull(mp) {   // the line as it will be saved: an entry ends on the mark, an exit starts on it
  const p = placeById(mp.place); if (!p) return mp.pts;
  const pts = mp.pts.map((q) => [q[0], q[1]]), at = [p.x, p.z], far = (q) => Math.hypot(q[0] - at[0], q[1] - at[1]) > 1;
  if (mp.kind === "entry") { if (!pts.length || far(pts[pts.length - 1])) pts.push(at); else pts[pts.length - 1] = at; }
  else if (!pts.length || far(pts[0])) pts.unshift(at); else pts[0] = at;
  return pts;
}
function mpStart(kind, p) {
  if (!mpPlaceOk(p)) { toast("Entry and exit paths are for load, dump and park places: select one first (click it), then press " + (kind === "entry" ? "E" : "X"), true); return; }
  if (!iManage()) return;
  setTool("mpath"); ui.mp = { kind, place: p.id, rev: kind === "entry" ? p.kind === "dump" : false, pts: [], check: null };
  select({ type: "place", id: p.id }); setHint(); markDirty();
}
async function mpRecheck() {
  const mp = ui.mp; if (!mp) return; const pts = mpFull(mp); if (pts.length < 2) { mp.check = null; setHint(); return; }
  const r = await mpCheck(pts, mp.rev); if (ui.mp === mp) { mp.check = r; setHint(); markDirty(); }
}
function mpPress(w, dbl) {
  const mp = ui.mp; if (!mp) return;
  if (dbl) { mpFinish(); return; }
  mp.pts.push([w[0], w[1]]); mpRecheck(); setHint(); markDirty();
}
async function mpFinish() {
  const mp = ui.mp; if (!mp) return; const pts = mpFull(mp);
  if (pts.length < 2) { toast("Click at least one point first", true); return; }
  const r = await api("place.set", { id: mp.place, [mp.kind]: pts, [mp.kind + "Rev"]: mp.rev });
  if (!r.ok) return;   // (the reason is shown; the line stays to be put right)
  ui.mp = null; setTool("select"); select({ type: "place", id: mp.place });
  (r.warnings || []).forEach((t) => toast(t, true));
}
function mpPop() { const mp = ui.mp; if (!mp) return false; if (!mp.pts.length) { setTool("select"); return true; } mp.pts.pop(); mpRecheck(); setHint(); markDirty(); return true; }
function manualHint() {
  if (ui.tool === "way") return stepHint("Waypoint", ["Press where trucks must pass", "drag the way they face there (or just click), let go"], drag && drag.kind === "mp-new" ? 1 : 0, "Then add it to a job's way to the load or the dump, in Jobs.") + hintButtons([["cancel", "Done", "Esc"]]);
  const mp = ui.mp, p = mp && placeById(mp.place); if (!p) return "";
  const n = mp.pts.length, c = mp.check, say = c ? (c.good ? `<span style="color:#7fd99b">can be driven</span>` : `<span style="color:#ff9a8a">${esc(c.why || (c.warnings || [])[0] || "")}</span>`) : "";
  const title = `${mp.kind === "entry" ? "Way in to" : "Way out of"} ${esc(p.name)} · ${mp.rev ? "backing" : "forwards"}`;
  const steps = mp.kind === "entry" ? ["Click where the truck starts on it", "click along it", "Enter: it ends on the mark"] : ["It starts on the mark", "click along it", "Enter or double-click the end"];
  return stepHint(title, steps, n ? 1 : 0, (mp.rev ? "The line is the one the <b>back</b> of the truck goes along. " : "") + say)
    + hintButtons([["mpfin", "Finish", "Enter", "pri", !n && mp.kind === "exit"], ["mprev", mp.rev ? "Forwards" : "Backing", "B"], ["cancel", "Cancel", "Esc"]]);
}
HINT3.mpfin = () => mpFinish(); HINT3.mprev = () => { if (ui.mp) { ui.mp.rev = !ui.mp.rev; mpRecheck(); setHint(); markDirty(); } };
function manualKey(k, e) {   // true: taken
  if (jrKey(k, e)) return true;
  if (ui.tool === "mpath" && ui.mp) {
    if (k === "enter") { mpFinish(); return true; }
    if (k === "backspace" || k === "escape") { e.preventDefault(); return mpPop(); }
    if (k === "b") { HINT3.mprev(); return true; }
  }
  if (k === "w") { if (iManage()) setTool("way"); return true; }
  if (k === "e" || k === "x") { const p = ui.sel && ui.sel.type === "place" && placeById(ui.sel.id); mpStart(k === "e" ? "entry" : "exit", p); return true; }
  return false;
}
// ---- on the map
function mpArrowsAlong(pts, col) {   // which way it is driven, every 40 px or so
  const q = pts.map((p) => toS(p[0], p[1])); let at = 20;
  for (let i = 1; i < q.length; i++) {
    const [ax, ay] = q[i - 1], [bx, by] = q[i], d = Math.hypot(bx - ax, by - ay); if (!d) continue;
    for (; at < d; at += 46) { const x = ax + (bx - ax) * at / d, y = ay + (by - ay) * at / d, dx = (bx - ax) / d, dy = (by - ay) / d; cx.beginPath(); cx.moveTo(x + dx * 5, y + dy * 5); cx.lineTo(x - dx * 4 - dy * 4, y - dy * 4 + dx * 4); cx.lineTo(x - dx * 4 + dy * 4, y - dy * 4 - dx * 4); cx.closePath(); cx.fillStyle = col; cx.fill(); }
    at -= d;
  }
}
function mpLine(pts, col, rev, lw, bad) {
  cx.save(); cx.lineJoin = cx.lineCap = "round";
  pathLine(pts); cx.strokeStyle = "rgba(255,255,255,.85)"; cx.lineWidth = lw + 3; cx.setLineDash([]); cx.stroke();
  pathLine(pts); cx.strokeStyle = bad ? MP.bad : col; cx.lineWidth = lw; cx.setLineDash(rev ? [8, 5] : []); cx.stroke(); cx.setLineDash([]);
  mpArrowsAlong(pts, bad ? MP.bad : col); cx.restore();
}
function mpDot(x, z, col, r = 4.5) { const [a, b] = toS(x, z); cx.beginPath(); cx.arc(a, b, r, 0, 7); cx.fillStyle = "#fff"; cx.fill(); cx.lineWidth = 2; cx.strokeStyle = col; cx.stroke(); }
function manualDraw() {
  jrDraw();
  for (const r of S.roads || []) if (r.exact && r.pts && r.pts.length > 1) {   // an exact road: a thin black line down its middle, dashed white
    cx.save(); pathLine(r.pts); cx.strokeStyle = MP.exact; cx.lineWidth = 2.5; cx.stroke(); pathLine(r.pts); cx.strokeStyle = "#fff"; cx.lineWidth = 1; cx.setLineDash([4, 4]); cx.stroke(); cx.restore();
  }
  const selP = ui.sel && ui.sel.type === "place" ? ui.sel.id : null, drawing = ui.mp ? ui.mp.place : null;
  for (const p of S.places) for (const k of ["entry", "exit"]) {
    const pts = p[k]; if (!pts || pts.length < 2 || (drawing === p.id && ui.mp.kind === k)) continue;
    const bad = (p.pathWarn || []).some((t) => t.startsWith(k + " path") && /too tight|turns back|nothing can drive|off the map/.test(t));
    mpLine(pts, MP[k], p[k + "Rev"], selP === p.id ? 3.2 : 2.2, bad);
    if (selP === p.id) pts.forEach((q, i) => { if ((k === "entry" && i === pts.length - 1) || (k === "exit" && i === 0)) return; mpDot(q[0], q[1], MP[k]); });
  }
  for (const w of mpWays()) {   // waypoints: a diamond, its name, and the way it faces
    const [a, b] = toS(w.x, w.z), s = 7; cx.save();
    if (w.h != null) { const [dx, dy] = dirS(w.h); arrow(a, b, dx, dy, 22, MP.way, 2); }
    cx.beginPath(); cx.moveTo(a, b - s); cx.lineTo(a + s, b); cx.lineTo(a, b + s); cx.lineTo(a - s, b); cx.closePath(); cx.fillStyle = MP.way; cx.fill(); cx.lineWidth = 2; cx.strokeStyle = "#fff"; cx.stroke();
    cx.font = "600 11px system-ui, sans-serif"; cx.fillStyle = "#26231d"; cx.strokeStyle = "rgba(255,255,255,.9)"; cx.lineWidth = 3; cx.strokeText(w.name, a + 10, b - 8); cx.fillText(w.name, a + 10, b - 8); cx.restore();
  }
  const mp = ui.mp; if (ui.tool === "mpath" && mp) {   // the line being drawn, the pointer's point on the end
    let pts = mp.pts.slice(); if (mouse.w && mouse.over) pts.push([mouse.w[0], mouse.w[1]]);
    pts = mpFull({ ...mp, pts }); const bad = mp.check && !mp.check.good;
    if (pts.length > 1) mpLine(pts, MP[mp.kind], mp.rev, 3, bad);
    mp.pts.forEach((q) => mpDot(q[0], q[1], MP[mp.kind]));
  }
  if (ui.tool === "way" && drag && drag.kind === "mp-new") { const [a, b] = toS(drag.w0[0], drag.w0[1]); if (drag.h != null) { const [dx, dy] = dirS(drag.h); arrow(a, b, dx, dy, 22, MP.way, 2); } mpDot(drag.w0[0], drag.w0[1], MP.way, 6); }
}
function manualHit(px, py) {   // a waypoint (or its heading handle), or a point of the selected place's paths
  for (const w of mpWays()) {
    const [a, b] = toS(w.x, w.z); if (w.h != null) { const [dx, dy] = dirS(w.h); if (Math.hypot(px - a - dx * 22, py - b - dy * 22) < 8) return { type: "way", id: w.id, part: "turn" }; }
    if (Math.hypot(px - a, py - b) < 10) return { type: "way", id: w.id, part: "body" };
  }
  const p = ui.sel && ui.sel.type === "place" && placeById(ui.sel.id);
  if (p) for (const k of ["entry", "exit"]) (p[k] || []).forEach((q, i) => { if ((k === "entry" && i === p[k].length - 1) || (k === "exit" && i === 0)) return; const [a, b] = toS(q[0], q[1]); if (Math.hypot(px - a, py - b) < 8) p._hit = { type: "mpt", place: p.id, which: k, i }; });
  if (p && p._hit) { const h = p._hit; delete p._hit; return h; }
  return null;
}
function manualDown(px, py, w) {   // the select tool: true when it grabbed one of ours
  const jh = iManage() && jrHit(px, py); if (jh) { const pts = jobById(jh.job).route[jh.leg].map((q) => [q[0], q[1]]); ui.jrDrag = { job: jh.job, leg: jh.leg, pts }; drag = { kind: "mp-jr", ...jh, moved: false }; return true; }
  const h = manualHit(px, py); if (!h || !iManage()) return false;
  if (h.type === "way") { const x = mpWay(h.id); drag = { kind: h.part === "turn" ? "mp-turn" : "mp-way", id: h.id, w0: w, ox: x.x, oz: x.z, moved: false }; return true; }
  drag = { kind: "mp-pt", place: h.place, which: h.which, i: h.i, moved: false }; return true;
}
function manualMove(d, e) {
  if (d.kind === "mp-new") { if (Math.hypot(mouse.x - d.px, mouse.y - d.py) > 6) d.h = headingFrom(mouse.w[0] - d.w0[0], mouse.w[1] - d.w0[1]); setHint(); markDirty(); return; }
  if (d.kind === "mp-way") { const x = mpWay(d.id); if (x) { d.moved = true; x.x = d.ox + mouse.w[0] - d.w0[0]; x.z = d.oz + mouse.w[1] - d.w0[1]; } }
  if (d.kind === "mp-turn") { const x = mpWay(d.id); if (x) { d.moved = true; x.h = headingFrom(mouse.w[0] - x.x, mouse.w[1] - x.z); if (e.shiftKey) x.h = Math.round(x.h / 15) * 15; } }
  if (d.kind === "mp-pt") { const p = placeById(d.place); if (p && p[d.which]) { d.moved = true; p[d.which][d.i] = [mouse.w[0], mouse.w[1]]; } }
  if (d.kind === "mp-jr" && ui.jrDrag) { d.moved = true; const j = jobById(d.job), n = ui.jrDrag.pts.length; ui.jrDrag.pts[d.i] = j && (d.i === 0 || d.i === n - 1) ? jrSnap(mouse.w, j, d.leg, d.i === 0) : [mouse.w[0], mouse.w[1]]; }
  markDirty();
}
async function manualUp(d) {
  if (d.kind === "mp-new") { const r = await api("way.set", { x: d.w0[0], z: d.w0[1], ...(d.h != null ? { h: d.h } : {}) }); if (r.ok) toast("Waypoint placed: add it to a job's way in the job's Route", false, { ok: true }); return; }
  if (d.kind === "mp-jr") { const g = ui.jrDrag; if (d.moved && g) await jrSet(g.job, g.leg, g.pts); ui.jrDrag = null; markDirty(); return; }
  if (!d.moved) return;
  if (d.kind === "mp-way") { const x = mpWay(d.id); await api("way.set", { id: d.id, x: x.x, z: x.z }); return; }
  if (d.kind === "mp-turn") { const x = mpWay(d.id); await api("way.set", { id: d.id, h: x.h }); return; }
  if (d.kind === "mp-pt") { const p = placeById(d.place); const r = await api("place.set", { id: p.id, [d.which]: p[d.which] }); (r.warnings || []).forEach((t) => toast(t, true)); }
}
function manualMenu(x, y, w) {   // right-click on a waypoint or a path point: true when it opened a menu
  const r = cv.getBoundingClientRect(), jh = iManage() && jrHit(x - r.left, y - r.top); if (jh) { openMenu(x, y, jrMenuItems(jh)); return true; }
  const h = manualHit(x - r.left, y - r.top); if (!h) return false;
  const items = [];
  if (h.type === "way") {
    const wp = mpWay(h.id); items.push({ head: `Waypoint ${wp.name}` });
    items.push({ text: "Rename…", fn: () => { const n = prompt("Name of this waypoint", wp.name); if (n) api("way.set", { id: wp.id, name: n }); } });
    if (wp.h != null) items.push({ text: "Any way it faces there", fn: () => api("way.set", { id: wp.id, h: null }) });
    else items.push({ text: "Give it a way to face (then drag its arrow)", fn: () => api("way.set", { id: wp.id, h: 0 }) });
    items.push({ text: wp.bay ? "No longer a passing place" : "A passing place: two lanes for 36 m of the road here", fn: () => api("way.set", { id: wp.id, bay: !wp.bay }) });
    items.push("-", { text: "Delete", fn: () => api("way.del", { id: wp.id }) });
  } else {
    const p = placeById(h.place), pts = p[h.which]; items.push({ head: `${p.name}: ${h.which} path, point ${h.i + 1}` });
    items.push({ text: "Delete this point", fn: () => { const n = pts.filter((_, i) => i !== h.i); api("place.set", { id: p.id, [h.which]: n.length >= 2 ? n : null }); } });
    if (h.i + 1 < pts.length) items.push({ text: "Add a point after it", fn: () => { const n = pts.slice(); const a = n[h.i], b = n[h.i + 1]; n.splice(h.i + 1, 0, [(a[0] + b[0]) / 2, (a[1] + b[1]) / 2]); api("place.set", { id: p.id, [h.which]: n }); } });
  }
  openMenu(x, y, items); return true;
}
function manualPlaceItems(p) {   // more lines for a place's right-click menu
  if (!mpPlaceOk(p) || !iManage()) return [];
  const a = [{ html: `<span class="dot" style="background:${MP.entry}"></span>${p.entry ? "Draw its way in again" : "Draw its way in…"}<span class="r">E</span>`, fn: () => mpStart("entry", p) },
    { html: `<span class="dot" style="background:${MP.exit}"></span>${p.exit ? "Draw its way out again" : "Draw its way out…"}<span class="r">X</span>`, fn: () => mpStart("exit", p) }];
  if (p.entry) a.push({ text: p.entryRev ? "Way in: drive it forwards" : "Way in: back along it", fn: () => api("place.set", { id: p.id, entryRev: !p.entryRev, entry: p.entry }) }, { text: "Remove its way in", fn: () => api("place.set", { id: p.id, entry: null }) });
  if (p.exit) a.push({ text: "Remove its way out", fn: () => api("place.set", { id: p.id, exit: null }) });
  return a;
}
function manualRoadItem(r) { return { text: r.exact ? "Let trucks keep right on it again" : "Drive it exactly on its line", fn: () => api("road.set", { id: r.id, exact: !r.exact }) }; }
// ---- the side panel
function manualPlaceHtm)FBPAGE",
    R"FBPAGE(l(p) {
  if (!mpPlaceOk(p)) return "";
  const line = (k, label, key) => { const pts = p[k]; const len = pts ? Math.round(runLen(pts)) : 0;
    return `<span>${label}</span><span class="fx">${pts ? `<span style="color:${MP[k]}">&#x25CF;</span> ${len} m, ${p[k + "Rev"] ? "backing" : "forwards"} <button class="btn sm" data-mpre="${k}">Redraw</button><button class="btn sm" data-mprev="${k}" title="Forwards, or backing along it (the line is then the one the back of the truck goes along)">${p[k + "Rev"] ? "Forwards" : "Backing"}</button><button class="btn sm" data-mpclr="${k}">Remove</button>` : `<span class="muted">its own way</span> <button class="btn sm" data-mpre="${k}">Draw <kbd>${key}</kbd></button>`}</span>`; };
  let h = `<div class="kv" style="margin-top:6px">${line("entry", "Way in", "E")}${line("exit", "Way out", "X")}</div>`;
  for (const t of p.pathWarn || []) h += `<div class="need" style="margin-top:4px">${esc(t)}</div>`;
  return h;
}
function manualRoadHtml(r) {
  if (r.old || isStaked(r)) return "";
  return `<div class="field" style="margin-top:6px"><label title="Trucks drive its line as drawn: no keeping right, no wandering. It is then one lane: trucks take turns on it."><input type="checkbox" data-mpexact="${r.id}" ${r.exact ? "checked" : ""}> exact line: drive it as drawn</label></div>`;
}
function manualWaysHtml() {
  const ws = mpWays(); if (!ws.length) return `<div class="muted" style="padding:8px 4px 0">Waypoints (W): points a job's trucks must pass on their way, set in the job.</div>`;
  const k = "pl3ways", open = folds[k] !== false;
  let h = `<button class="fold grp3" data-fold="${k}" aria-expanded="${open}">Waypoints<span class="r">${ws.length}</span></button>`;
  if (open) h += ws.map((w) => `<div class="row p3"><span style="color:${MP.way}">&#x25C6;</span> <input value="${esc(w.name)}" data-mpwname="${w.id}" maxlength="40" style="width:90px" aria-label="waypoint name"> <span class="muted">${w.bay ? "passing place" : w.h != null ? "faces " + Math.round(w.h) + "°" : "any way"}</span> <button class="btn sm" data-mpwshow="${w.id}">Show</button><button class="btn danger sm" data-mpwdel="${w.id}">Delete</button></div>`).join("");
  return h;
}
function bindManual(P) {
  const sel = () => ui.sel && ui.sel.type === "place" && placeById(ui.sel.id);
  P.querySelectorAll("[data-mpre]").forEach((el) => (el.onclick = () => mpStart(el.dataset.mpre, sel())));
  P.querySelectorAll("[data-mprev]").forEach((el) => (el.onclick = () => { const p = sel(), k = el.dataset.mprev; if (p) api("place.set", { id: p.id, [k + "Rev"]: !p[k + "Rev"], [k]: p[k] }); }));
  P.querySelectorAll("[data-mpclr]").forEach((el) => (el.onclick = () => { const p = sel(); if (p) api("place.set", { id: p.id, [el.dataset.mpclr]: null }); }));
  P.querySelectorAll("[data-mpexact]").forEach((el) => (el.onchange = () => api("road.set", { id: +el.dataset.mpexact, exact: el.checked })));
  P.querySelectorAll("[data-mpwname]").forEach((el) => { el.onchange = () => api("way.set", { id: +el.dataset.mpwname, name: el.value }); el.onkeydown = (e) => { if (e.key === "Enter") el.blur(); }; });
  P.querySelectorAll("[data-mpwshow]").forEach((el) => (el.onclick = () => { const w = mpWay(+el.dataset.mpwshow); if (w) centerOn(w.x, w.z); }));
  P.querySelectorAll("[data-mpwdel]").forEach((el) => (el.onclick = () => api("way.del", { id: +el.dataset.mpwdel })));
}
function manualJobHtml(j) {   // the waypoints on its way to the load and to the dump
  const ws = mpWays(); if (!ws.length && !(j.viaLoad || j.viaDump)) return `<div class="muted small" style="margin-top:8px">To make its trucks pass certain points, put waypoints on the map (W).</div>`;
  const row = (f, label) => { const ids = j[f] || [];
    return `<div class="field small" style="margin-top:6px;flex-wrap:wrap"><span>${label}</span>${ids.map((id, i) => `<span class="jchip" style="padding:1px 6px">${esc(mpWay(id)?.name || "?")}<button class="btn sm" data-mpvrm="${f}:${i}" aria-label="take it out" style="padding:0 4px">&times;</button></span>`).join(" &rarr; ") || "<span class='muted'>its own way</span>"}
      <select data-mpvadd="${f}" aria-label="${label}: add a waypoint"><option value="">+ waypoint…</option>${ws.map((w) => `<option value="${w.id}">${esc(w.name)}</option>`).join("")}</select></div>`; };
  return row("viaLoad", "To the load via") + row("viaDump", "To the dump via");
}
function bindManualJob(card, id) {
  card.querySelectorAll("[data-mpvadd]").forEach((el) => (el.onchange = () => { const j = jobById(id), f = el.dataset.mpvadd; if (j && el.value) api("job.set", { id, [f]: [...(j[f] || []), +el.value] }); }));
  card.querySelectorAll("[data-mpvrm]").forEach((el) => (el.onclick = () => { const j = jobById(id), [f, i] = el.dataset.mpvrm.split(":"); if (j) api("job.set", { id, [f]: (j[f] || []).filter((_, k) => k !== +i) }); }));
}

// ======================================================================================================== a job's route, drawn whole (manual.cpp)
// Each job may have its legs drawn from end to end: to the dump (loaded) and back to the load (empty), or one line both ways. Its
// trucks drive the line as drawn; the planner takes them from near its ends into the places (their ways in, backing in to a tip).
// One lane unless marked two-lane. The tool: click along the way, double-click or Enter to finish, Backspace a point back, Esc
// cancels. Its points: drag them, right-click one to delete it. The routes show on the map in the job's colour (layer Job routes).
const JR_HUE = ["#d9480f", "#1c7ed6", "#2b8a3e", "#ae3ec9", "#c2255c", "#0c8599", "#5f3dc4", "#e67700"];
const jrHue = (j) => JR_HUE[((j && j.id) || 0) % JR_HUE.length];
const jrLegName = { toDump: "to the dump", toLoad: "back to the load" };
function jrEnds(j, leg) {   // the places a leg goes from and to
  const load = placeById(j.load), dump = placeById(j.dump);
  return leg === "toDump" ? { from: load, to: dump } : { from: dump, to: load };
}
function jrSnap(w, j, leg, first) {   // onto the end of the way out of the place it leaves, or the start of the way into the one it goes to
  const { from, to } = jrEnds(j, leg), near = (q) => q && Math.hypot(q[0] - w[0], q[1] - w[1]) < Math.max(6, 14 / view.s);
  const out = from && from.exit && from.exit.length > 1 ? from.exit[from.exit.length - 1] : null, inn = to && to.entry && to.entry.length > 1 ? to.entry[0] : null;
  if (first && near(out)) return [out[0], out[1]];
  if (!first && near(inn)) return [inn[0], inn[1]];
  return [w[0], w[1]];
}
function jrStart(id, leg) {
  const j = jobById(id); if (!j || !iManage()) return;
  if (!placeById(j.load) || !placeById(j.dump)) { toast("Set its load spot and its dump spot first: the route runs between them", true); return; }
  setTool("jroute"); ui.jr = { job: id, leg, pts: [], check: null }; ui.jrSel = id;
  const { from, to } = jrEnds(j, leg); if (from && to) { const cx2 = (from.x + to.x) / 2, cz2 = (from.z + to.z) / 2; if (Math.hypot(view.cx - cx2, view.cz - cz2) * view.s > Math.min(W, H) / 2) centerOn(cx2, cz2); }
  setHint(); markDirty();
}
async function jrRecheck() {
  const jr = ui.jr; if (!jr) return; if (jr.pts.length < 2) { jr.check = null; setHint(); return; }
  const r = await mpCheck(jr.pts, false); if (ui.jr === jr) { jr.check = r; setHint(); markDirty(); }
}
function jrPress(w, dbl) {
  const jr = ui.jr, j = jr && jobById(jr.job); if (!j) return;
  if (dbl) { jrFinish(); return; }
  jr.pts.push(jrSnap(w, j, jr.leg, !jr.pts.length)); jrRecheck(); setHint(); markDirty();
}
async function jrFinish() {
  const jr = ui.jr; if (!jr) return;
  if (jr.pts.length < 2) { toast("Click two points or more along the way first", true); return; }
  const r = await api("job.set", { id: jr.job, route: { [jr.leg]: jr.pts } });
  if (!r.ok) return;   // (the reason is shown; the line stays to be put right)
  ui.jr = null; setTool("select"); toast(`${jobById(jr.job)?.name || "The job"}: its trucks take this route ${jrLegName[jr.leg]} from their next trip`, false, { ok: true });
}
function jrBack() { const jr = ui.jr; if (!jr || !jr.pts.length) return false; jr.pts.pop(); jrRecheck(); setHint(); markDirty(); return true; }
function jrHint() {
  const jr = ui.jr, j = jr && jobById(jr.job); if (!j) return "";
  const { from, to } = jrEnds(j, jr.leg), n = jr.pts.length, c = jr.check;
  const say = c ? (c.good ? `<span style="color:#7fd99b">can be driven</span>` : `<span style="color:#ff9a8a">${esc(c.why || (c.warnings || [])[0] || "")}</span>`) : "";
  return stepHint(`${esc(j.name)}: route ${jrLegName[jr.leg]}${from && to ? ` (${esc(from.name)} &rarr; ${esc(to.name)})` : ""}`, ["Click by " + esc(from ? from.name : "where it leaves"), "click along the way", "double-click or Enter at " + esc(to ? to.name : "the end")], n ? 1 : 0,
    "The ends snap to the places' ways out and in. The trucks drive in (or back in) from its end as they always do. " + say)
    + hintButtons([["jrfin", "Finish", "Enter", "pri", n < 2], ["jrback", "Undo point", "Backspace", "", !n], ["cancel", "Cancel", "Esc"]]);
}
HINT3.jrfin = () => jrFinish(); HINT3.jrback = () => jrBack();
function jrKey(k, e) {   // true: taken
  if (ui.tool !== "jroute" || !ui.jr) return false;
  if (k === "enter") { jrFinish(); return true; }
  if (k === "backspace") { e.preventDefault(); jrBack(); return true; }
  if (k === "escape") { e.preventDefault(); setTool("select"); return true; }
  return false;
}
// the job whose route is in front: the one being drawn, the selection's, or the one whose route was last looked at
const jrFocus = () => (ui.jr && ui.jr.job) || (selJob() || {}).id || ui.jrSel || 0;
function jrLines(j) {   // [leg, pts, both ways?]
  const r = j.route; if (!r) return [];
  const a = []; if (r.toDump && r.toDump.length > 1) a.push(["toDump", r.toDump, !!r.both]);
  if (!r.both && r.toLoad && r.toLoad.length > 1) a.push(["toLoad", r.toLoad, false]);
  return a;
}
function jrDraw() {
  const focus = jrFocus();
  for (const j of S.jobs || []) {
    const hot = j.id === focus; if (!hot && !layers.routes) continue;
    const col = jrHue(j);
    for (const [leg, pts0, both] of jrLines(j)) {
      if (ui.jr && ui.jr.job === j.id && ui.jr.leg === leg) continue;
      const pts = (ui.jrDrag && ui.jrDrag.job === j.id && ui.jrDrag.leg === leg && ui.jrDrag.pts) || pts0;
      cx.save(); cx.globalAlpha = hot ? 1 : 0.45; cx.lineJoin = cx.lineCap = "round";
      pathLine(pts); cx.strokeStyle = "rgba(255,255,255,.8)"; cx.lineWidth = hot ? 7 : 5; cx.stroke();
      pathLine(pts); cx.strokeStyle = col; cx.lineWidth = hot ? 4 : 2.5; cx.setLineDash(leg === "toLoad" ? [10, 6] : []); cx.stroke(); cx.setLineDash([]);
      mpArrowsAlong(pts, col); if (both) mpArrowsAlong(pts.slice().reverse(), col);
      cx.restore();
      if (hot && iManage()) pts.forEach((q) => mpDot(q[0], q[1], col));
    }
  }
  const jr = ui.jr; if (ui.tool === "jroute" && jr) {   // the line being drawn, the pointer's point on the end
    const j = jobById(jr.job); let pts = jr.pts.slice(); if (mouse.w && mouse.over && j) pts.push(jrSnap(mouse.w, j, jr.leg, !pts.length));
    const bad = jr.check && !jr.check.good, col = bad ? MP.bad : jrHue(j);
    if (pts.length > 1) { cx.save(); pathLine(pts); cx.strokeStyle = "rgba(255,255,255,.85)"; cx.lineWidth = 7; cx.lineJoin = cx.lineCap = "round"; cx.stroke(); pathLine(pts); cx.strokeStyle = col; cx.lineWidth = 4; cx.stroke(); mpArrowsAlong(pts, col); cx.restore(); }
    jr.pts.forEach((q) => mpDot(q[0], q[1], col));
    if (j) { const { from, to } = jrEnds(j, jr.leg); for (const [p, k] of [[from, "exit"], [to, "entry"]]) { const l = p && p[k]; if (l && l.length > 1) { const q = k === "exit" ? l[l.length - 1] : l[0]; mpDot(q[0], q[1], MP[k], 7); } } }
  }
}
function jrHit(px, py) {   // a point of the route in front
  const j = jobById(jrFocus()); if (!j || ui.tool !== "select") return null;
  for (const [leg, pts] of jrLines(j)) for (let i = 0; i < pts.length; i++) { const [a, b] = toS(pts[i][0], pts[i][1]); if (Math.hypot(px - a, py - b) < 8) return { type: "jrpt", job: j.id, leg, i }; }
  return null;
}
async function jrSet(id, leg, pts) {
  const r = await api("job.set", { id, route: { [leg]: pts && pts.length > 1 ? pts : null } }); (r.warnings || []).forEach((t) => toast(t, true)); return r;
}
function jrMenuItems(h) {
  const j = jobById(h.job), pts = (j.route || {})[h.leg] || []; const items = [{ head: `${j.name}: route ${jrLegName[h.leg]}, point ${h.i + 1}` }];
  items.push({ text: "Delete this point", fn: () => jrSet(j.id, h.leg, pts.filter((_, i) => i !== h.i)) });
  if (h.i + 1 < pts.length) items.push({ text: "Add a point after it", fn: () => { const n = pts.slice(), a = n[h.i], b = n[h.i + 1]; n.splice(h.i + 1, 0, [(a[0] + b[0]) / 2, (a[1] + b[1]) / 2]); jrSet(j.id, h.leg, n); } });
  items.push("-", { text: "Draw it again", fn: () => jrStart(j.id, h.leg) }, { text: "Clear this route", fn: () => jrSet(j.id, h.leg, null) });
  return items;
}
// ---- the job's card
function jobRouteHtml(j) {
  const r = j.route || {}, load = placeById(j.load), dump = placeById(j.dump), col = jrHue(j), ready = load && dump;
  const len = (l) => (l && l.length > 1 ? Math.round(runLen(l)) : 0);
  const row = (leg, label) => {
    const l = r[leg], same = leg === "toLoad" && r.both;
    return `<span>${label}</span><span class="fx">${same ? `<span class="muted">the same route, the other way</span>` : l && l.length > 1 ? `<span style="color:${col}">&#x25CF;</span> drawn, ${len(l)} m <button class="btn sm" data-jrdraw="${leg}">Redraw</button><button class="btn sm" data-jrclr="${leg}">Clear</button>` : `<span class="muted">the planner's way</span> <button class="btn sm" data-jrdraw="${leg}" ${ready ? "" : "disabled"}>Draw the route</button>`}</span>`;
  };
  let h = `<div class="muted small" style="margin:4px 0">Draw the whole way its trucks take, if you want it so: they drive it as drawn, and from near its end into the place as ever.${(j.viaLoad || j.viaDump) ? " A drawn route takes the place of the leg's waypoints." : ""}</div>`;
  h += `<div class="kv">${row("toDump", "To the dump")}${row("toLoad", "Back to the load")}</div>`;
  if (r.toDump || r.toLoad) h += `<div class="field small" style="margin-top:4px;flex-wrap:wrap;gap:10px"><label title="The trucks come back along the route to the dump"><input type="checkbox" data-jrboth="1" ${r.both ? "checked" : ""}> same way both ways</label><label title="One lane: one way at a time on it, the others wait at its ends. Two lanes: each way keeps right of the line, and they pass on it"><input type="checkbox" data-jrtwo="1" ${r.twoLane ? "checked" : ""}> two lanes (they pass on it)</label><button class="btn sm" data-jrshow="1">Show it</button></div>`;
  for (const t of j.routeWarn || []) h += `<div class="need" style="margin-top:4px">${esc(t)}</div>`;
  // the ends: the places' own ways in and out (E, X on a place)
  const pb = (p, k, label) => (p && mpPlaceOk(p) ? `<button class="btn sm" data-jrpath="${p.id)FBPAGE",
    R"FBPAGE(}:${k}" title="${p[k] ? "Draw it again" : "Draw it"} (select the place, then ${k === "entry" ? "E" : "X"})"><span style="color:${MP[k]}">&#x25CF;</span> ${label} ${esc(p.name)}${p[k] ? " &#x2713;" : ""}</button>` : "");
  const ends = [pb(load, "exit", "Way out of"), pb(dump, "entry", "Way in at"), pb(dump, "exit", "Way out of"), pb(load, "entry", "Way in at")].filter(Boolean).join("");
  if (ends) h += `<div class="btns" style="margin-top:6px">${ends}</div>`;
  return h;
}
function bindJobRoute(card, id) {
  const j = () => jobById(id);
  card.querySelectorAll("[data-jrdraw]").forEach((el) => (el.onclick = () => jrStart(id, el.dataset.jrdraw)));
  card.querySelectorAll("[data-jrclr]").forEach((el) => (el.onclick = () => jrSet(id, el.dataset.jrclr, null)));
  card.querySelectorAll("[data-jrboth]").forEach((el) => (el.onchange = () => api("job.set", { id, route: { both: el.checked } })));
  card.querySelectorAll("[data-jrtwo]").forEach((el) => (el.onchange = () => api("job.set", { id, route: { twoLane: el.checked } })));
  card.querySelectorAll("[data-jrshow]").forEach((el) => (el.onclick = () => { const x = j(); ui.jrSel = id; const l = x && jrLines(x)[0]; if (l) { const p = l[1][Math.floor(l[1].length / 2)]; centerOn(p[0], p[1]); } markDirty(); }));
  card.querySelectorAll("[data-jrpath]").forEach((el) => (el.onclick = () => { const [pid, k] = el.dataset.jrpath.split(":"), p = placeById(+pid); ui.jrSel = id; mpStart(k, p); }));
}

// ======================================================================================================== the haul line
// Each running job on one line: its load at the left end, its tip at the right. A truck sits as far along as it has got
// on the way it drives now (run.s of run.len): loaded ones (filled) go right towards the tip, empty ones (outlined) come
// back left. Paused marks: waiting (the why in its tooltip); red: stuck. /?strip=1 shows only this, for a small window over the game.
const haulLeg = new Map();   // truck -> { key: the leg it is on, L: the longest route seen for that leg, f: where it was put last }
let haulKey = "";
const hlClamp = (x) => Math.max(0, Math.min(1, x));
const haulShort = (n) => { const m = machine(n), d = /(\d+)\D*$/.exec(n); return ((m && m.kind) || n).charAt(0).toUpperCase() + (d ? d[1] : ""); };
function haulPos(m) {   // { f: 0 load .. 1 tip, full, idle, toDump, L, len }
  const r = m.run, h = haulLeg.get(m.name); if (!r) return null;
  const st = r.st || "", leg = st === "blocked" ? r.resume || "" : st;
  let q;
  if (st === "loading") q = { f: 0, full: !!r.buckets };
  else if (st === "tipping" || st === "lowering") q = { f: 1, full: st === "tipping" };
  else if (leg === "to dump" || leg === "to load") {
    const toDump = leg === "to dump", key = leg + "|" + ((r.dest && r.dest.name) || "");
    let g = h && h.key === key ? h : { key, L: 0, f: h ? h.f : toDump ? 0 : 1 };
    if (r.len > 0) { g.L = Math.max(g.L, r.len); const a = hlClamp(1 - Math.max(0, r.len - (r.s || 0)) / g.L); g.f = toDump ? a : 1 - a; }
    haulLeg.set(m.name, g); return { f: g.f, full: toDump, toDump, L: g.L, len: r.len };
  } else q = { f: h ? h.f : 0, full: !!r.loaded, idle: true };
  haulLeg.set(m.name, { key: st, L: 0, f: q.f }); return q;
}
function haulEnds(j, ms) {
  const pn = (id) => { const p = S.places.find((x) => x.id === id); return p ? p.name : ""; };
  const ld = j.loader && machine(j.loader), ls = ld ? stateOf(ld) : null;
  const atLoad = ms.filter((m) => m.run.st === "loading"), atTip = ms.filter((m) => m.run.st === "tipping" || m.run.st === "lowering");
  const queued = ms.filter((m) => m.run.st === "to load" && Math.abs(m.v || 0) < 0.3 && (haulLeg.get(m.name) || {}).f < 0.12).length;
  let l2, l2c = "", l2t = "";
  if (atLoad.length) {
    const m = atLoad[0], b = /(\d+) of (\d+) buckets/.exec(m.run.why || ""), n = b ? `${b[1]} of ${b[2]} buckets in` : j.buckets ? `${m.run.buckets || 0} of ${j.buckets} buckets in` : "loading";
    l2 = `${nice(m.name)} · ${n}`; l2t = fleetCap(fleetNames(m.run.why || "loading"));
  } else if (ls) { l2 = ls.short || ls.text || ""; l2t = ls.full || ls.text || ""; l2c = ls.cls === "bad" || ls.cls === "wait" ? ls.cls : ""; }
  else l2 = j.loader ? "" : "loaded by hand";
  if (queued) l2 += ` · ${queued} in line`;
  const tipN = (j.tips && j.tips.n) || 0, act = (j.stats && j.stats.activeS) || 0, rate = act >= 60 ? (tipN * 3600) / act : null;
  const r2 = atTip.length ? atTip.map((m) => `${nice(m.name)} ${m.run.st}`).join(", ") : `${tipN} tipped`;
  const lName = pn(j.load) || pn(j.dig) || "Load", dName = pn(j.dump) || "Tip";
  return `<div class="hl-end" title="${esc(j.name + (ld ? " · loader " + nice(ld.name) + (l2t ? ": " + l2t : "") : ""))}"><span class="hl-a"><i style="background:var(--load)">LOAD</i><b>${esc(lName)}</b></span><span class="hl-k ${l2c}">${esc(l2)}</span></div>`
    + `<div class="hl-track"><span class="hl-cap l"></span><span class="hl-cap r"></span></div>`
    + `<div class="hl-end r" title="${esc(j.name)}: ${tipN} tipped${rate != null ? `, ${rate.toFixed(1)} an hour` : ""}${j.paused ? " (paused)" : ""}"><span class="hl-a"><b>${esc(dName)}</b><i style="background:var(--dump)">TIP</i></span><span class="hl-k">${esc(r2)} · <span class="hl-rate">${rate != null ? rate.toFixed(1) : "–"}</span>/h${j.paused ? " · paused" : ""}</span></div>`;
}
$("haul").addEventListener("click", (e) => { if (e.target.closest("[data-newjob]")) newJob(); else if (e.target.closest("[data-hlopen]")) { const j = S.jobs[0]; if (j) openJob(j.id); } });
function renderHaul() {
  const box = $("haul"); if (!box) return;
  if (!connected) { if (STRIP_ONLY) { haulKey = ""; box.innerHTML = `<div class="hl-none">${everConnected ? "Lost the board: trying again…" : "Connecting to the board…"}</div>`; } return; }
  const jobs = S.jobs.filter((j) => j.active && j.trucks && j.trucks.length);
  const key = jobs.map((j) => j.id + ":" + j.trucks.join(",")).join("|") + "|" + (S.jobs.length ? 1 : 0);
  if (key !== haulKey) {
    haulKey = key;
    box.innerHTML = jobs.length ? jobs.map((j) => `<div class="hl-row" data-hl="${j.id}"></div>`).join("") : STRIP_ONLY ? `<div class="hl-none">No haul job running</div>`
      : `<div class="hl-none">${S.jobs.length ? "No haul job is running. Each running job gets a line here: its trucks between the load and the tip." : "No haul job yet. A haul job keeps trucks going between a load spot and a dump spot; its trucks show here as they go round."}${fleetMine() ? S.jobs.length ? `<button class="btn sm" data-hlopen="1">Open the jobs</button>` : `<button class="btn sm" data-newjob="1">New haul job</button>` : ""}</div>`;
  }
  for (const j of jobs) {
    const row = box.querySelector(`[data-hl="${j.id}"]`); if (!row) continue;
    const ms = j.trucks.map(machine).filter((m) => m && m.run && m.run.job === j.id);
    const ends = haulEnds(j, ms);
    // the ends are text: written afresh; the track keeps its icons, so that they glide from one place to the next
    if (!row.firstChild) row.innerHTML = ends;
    else { const t = document.createElement("div"); t.innerHTML = ends; const [a, , b] = t.children; row.replaceChild(a, row.children[0]); row.replaceChild(b, row.children[2]); }
    const tr = row.children[1], w = tr.clientWidth || 600, seen = new Set(), lanes = [], lanes2 = [];
    const put = [];
    for (const m of ms) {
      const p = haulPos(m); if (!p) continue; seen.add(m.name);
      const s = stateOf(m), r = m.run;
      let el = tr.querySelector(`[data-n="${CSS.escape(m.name)}"]`);
      if (!el) { el = document.createElement("span"); el.className = "hl-t"; el.dataset.n = m.name; el.style.left = (p.f * w - 15) + "px"; el.addEventListener("click", () => { if (!STRIP_ONLY) showMachine(m.name); }); el.tabIndex = STRIP_ONLY ? -1 : 0; el.setAttribute("role", "button"); el.onkeydown = (e) => { if (e.key === "Enter" || e.key === " ") { e.preventDefault(); el.click(); } }; tr.appendChild(el); }
      const bad = s.cls === "bad", wait = !bad && (s.cls === "wait" || (r.st !== "loading" && r.st !== "tipping" && r.st !== "lowering" && !p.idle && Math.abs(m.v || 0) < 0.3));
      const ms3 = machState(m), cls = "hl-t " + (p.full ? "full up" : "dn") + (bad ? " bad" : wait ? " wait" : "") + (p.idle ? " idle" : "") + (ui.sel && ui.sel.type === "machine" && ui.sel.id === m.name ? " sel" : "");
      if (el.className !== cls) el.className = cls;
      const inner = sdHtml(bad ? { c: "stuck", g: "!" } : wait ? { c: "wait", g: "Ⅱ", h: !p.full } : { ...ms3, h: !p.full }) + esc(haulShort(m.name));
      if (el._in !== inner) { el._in = inner; el.innerHTML = inner; }
      el.title = `${nice(m.name)} · ${p.full ? "loaded" : "empty"} · ${s.full || s.text || r.st}${(r.why && !(s.full || "").includes(r.why)) ? "\n" + fleetCap(fleetNames(r.why)) : ""}`;
      put.push({ el, x: p.f * w, up: p.full });
      if (r.lanes && p.L > 0) for (const [a, b] of r.lanes) {   // one-lane stretches of its route, placed the same way the truck is
        const fa = hlClamp(1 - (p.len - a) / p.L), fb = hlClamp(1 - (p.len - b) / p.L);
        (p.toDump ? lanes : lanes2).push(p.toDump ? [fa, fb] : [1 - fb, 1 - fa]);
      }
    }
    // trucks at the same spot: side by side, not on top of each other (the ends hold a line of them)
    for (const up of [true, false]) {
      const g = put.filter((q) => q.up === up).sort((a, b) => a.x - b.x); let last = -1e9;
      for (const q of g) { q.x = Math.max(q.x, last + 34); last = q.x; }
      const over = last - w; if (over > 0) for (const q of g) q.x -= over * (q.x / Math.max(1, last));
      for (const q of g) q.el.style.left = Math.round(q.x - 15) + "px";
    }
    for (const el of [...tr.querySelectorAll(".hl-t")]) if (!seen.has(el.dataset.n)) el.remove();
    const spans = (lanes.length ? lanes : lanes2).filter(([a, b]) => b - a > 0.002).sort((a, b) => a[0] - b[0]), merged = [];
    for (const sp of spans) { const l = merged[merged.length - 1]; if (l && sp[0] <= l[1] + 0.01) l[1] = Math.max(l[1], sp[1]); else merged.push([...sp]); }
    const lk = merged.slice(0, 10).map(([a, b]) => `${(a * 100).toFixed(1)}:${((b - a) * 100).toFixed(1)}`).join(",");
    if (tr.dataset.lanes !== lk) {
      tr.dataset.lanes = lk; for (const el of [...tr.querySelectorAll(".hl-lane")]) el.remove();
      for (const [a, b] of merged.slice(0, 10)) { const el = document.createElement("span"); el.className = "hl-lane"; el.title = "One-lane road"; el.style.left = a * 100 + "%"; el.style.width = (b - a) * 100 + "%"; tr.insertBefore(el, tr.firstChild); }
    }
  }
}
new ResizeObserver(resize).observe(cv); resize();
setDock(); setWs(ui.ws, true); setTool("select"); renderSide(true); themeChanged();
</script>
</body>
</html>
)FBPAGE",
};
const char* BuiltInPage() {
    static const std::string page = [] {
        std::string s; for (const char* p : kParts) s += p; return s;
    }();
    return page.c_str();
}
}  // namespace fb
