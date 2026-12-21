---
name: run-fleet-board
description: Build, run and drive the Fleet Board page against the simulator, headless. Use when asked to run or start Fleet Board, start fleet_sim, screenshot the board/dashboard UI, click through the page, check a UI change in a browser, or run the board's tests.
---

Fleet Board is a Dirt Town mod (a Windows DLL) that serves a web page. On Linux you run the **simulator**,
`build/fleet_sim`: the same board and web server over a simulated quarry. Drive it with
`.claude/skills/run-fleet-board/driver.mjs`, which starts fleet_sim on a free port, opens the page in headless Chromium
and runs the commands you pipe in.
All paths are relative to the repo root.

## Prerequisites

g++ (C++17), make, python3, Node 22. Chromium comes from Playwright's cache (`~/.cache/ms-playwright`).

## Build

```bash
make -j8 build/fleet_sim                     # ~20 s; also regenerates src/web_page.cpp from web/index.html
npm install --prefix build --ignore-scripts playwright-core@1.66.0
```

## Run (agent path)

```bash
node .claude/skills/run-fleet-board/driver.mjs <<'EOF2'
open
key Escape
shot overview
click [data-m=dozer_2]
key g
mouse 961 401
sleep 1500
state machines
shot dozer-sent
errors
EOF2
```

That opens the quarry, closes the welcome dialog, selects Dozer 2 in the browser tree (Fleet group), presses **G**
(Send), clicks the Yard on the map (at 1440×900, Run workspace), then prints the machines. Dozer 2's `run` reads `"st":"to park","why":"driving to the point you
picked"`. Screenshots land in `/tmp/fleet-board-shots/NAME.png` (change it with `SHOTS=`). The exit code is 1 if any
command failed or the page logged an unexpected console error.

Driver flags: `--empty` (no roads, no plan), `--staked` (staked roads), `--nojob`, `--excavator`, `--surface`,
`--trucks N`, `--speed X`, `--size 1280x800` (viewport, default 1440x900), `--url http://...` (attach to a board that
is already running instead of starting fleet_sim; `cmd` is refused then).

| command | does |
|---|---|
| `open [#hash]` | load the page, wait until it shows content |
| `shot NAME` | screenshot to `$SHOTS/NAME.png` |
| `click SEL` | Playwright selector: `[data-m=hauler_3]` (a tree row), `#ws [data-ws=plan]`, `[data-cmd=newjob]`, `button:has-text("Start")` |
| `key K` / `type TEXT` | keyboard: `Escape`, `r` (Road tool), `g` (Send), `Control+z` |
| `mouse X Y` / `mouse dbl X Y` | click / double-click at page coordinates (the map is a canvas: use this) |
| `wait-text T` / `sleep MS` | wait for text (15 s) / wait |
| `eval JS` | run JS in the page, print the result |
| `state [KEY]` | `GET /api/state?full=1` (or one key: `machines`, `jobs`, `places`, `roads`) |
| `cmd {JSON}` | `POST /api/cmd`, e.g. `cmd {"op":"stopall"}` (sim only) |
| `size WxH` | resize the viewport (phone: `size 390x844`) |
| `errors` | print console errors since the last call |

## Run (human path)

```bash
./build/fleet_sim --port 18970      # then open http://127.0.0.1:18970/ ; Ctrl-C stops it
```

## Test

```bash
make -j8 build/tests
FLEET_ONLY=goal ./build/tests       # one group: "13 checks, 0 failed" in ~20 s
```

`./build/tests quick` runs every group but the long hauls: 12.5 minutes here, "3461 checks, 8 failed". Those 8
fail on main too; compare against main before blaming a change. Groups for `FLEET_ONLY`
are in the README's developer section (team, soak, goal, fill, stuck, roller, ...).

## Gotchas

- **Never use port 8787.** The real game's board listens there when Dirt Town runs on this machine, and a POST would
  move real machines. The driver always picks a free port; `--url` attaches read-only.
- **A welcome dialog covers the page on every fresh load.** Send `key Escape` after `open`.
- **The simulator sends no ground.** The page shows a yellow "No ground on the map" banner and its `/api/features`,
  `/api/terrain` and `/api/trees` calls 404. The driver counts those console errors as expected. Relief, contours,
  water and ore layers can't be checked on the sim.
- **playwright-core 1.66 wants Chromium build 1259**; the cache had 1217. The driver falls back to any Chromium in
  `~/.cache/ms-playwright` (or `CHROME=/path/to/chrome`).
- **The map is a canvas**: machines and places on it are not DOM elements. Use `mouse X Y` at their screen position (take
  a `shot` first to find it, or `eval toS(x, z)` plus the map's offset), or select from the browser tree on the left,
  where rows carry `data-m=<machine>`, `data-p=<place id>`, `data-r=<road id>`, `data-tjob=<job id>`; then press `g`
  to send. Workspaces: keys `1` Plan, `2` Run, `3` Settings.
- **`web/index.html` is the page source**; `src/web_page.cpp` is generated from it by `make` (tools/embed.py). Edit
  the HTML, then rebuild fleet_sim.

## Troubleshooting

- **`browserType.launch: Executable doesn't exist at .../chromium_headless_shell-1259/...`**: playwright-core's own
  browser isn't downloaded. The driver falls back to the cached one; with none cached, point `CHROME=` at a Chromium.
- **`tools/page_smoke.js` fails with `Cannot find module 'playwright'`**: it needs the full `playwright` package, not
  playwright-core. Use this driver instead.
