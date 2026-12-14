# Fleet Board

A live map of your Dirt Town site in your web browser. You can:

- tell a loader **"dig here"**,
- set a **load spot** and a **dump spot**,
- put **haulers** on the job.

The board drives the haulers: it keeps them right, makes them take turns on one-lane roads, queues them at busy spots and stops them for people. **Steady Loader** drives the loader.

![The board, running a job with four haulers (the simulator)](docs/board.png)

It is a code mod for the Dirt Town Mod Loader, in its own folder (`mods\fleet_board\`). It uses none of AutoDump's code, and it changes nothing of AutoDump or its settings.

> **Don't put the same truck on an AutoDump route and a board job at the same time.** Both would write its controls.

## Install

1. Close the game.
2. Double-click `build.bat` (or run it from "x64 Native Tools Command Prompt for VS 2022"). It builds `fleet_board.dll` and copies these into `...\Dirt Town\mods\fleet_board\`:
   - `fleet_board.dll`
   - `mod.toml`
   - `web\index.html`

   If your game is installed somewhere else, run `build.bat "D:\path\to\Dirt Town\mods"`.
3. Start the game and load a site. A note at the top shows the board's address. Press **F5**, or open <http://127.0.0.1:8787/>.

The mod is made for game build **5c25db8fe242**. On any other build the loader will not load it, because `mod.toml` names that build.

## Use

1. **Dig here** (D): press on the map where the bucket should meet the pile, drag towards the pile, and let go. The board makes a job for that loader. It also adds a load spot 17 m back and 4.8 m to the side, which you can drag somewhere better.
2. **Dump spot** (U): press where a hauler's front should stop to tip, and drag the way it drives in. The load goes out behind it.
3. **Jobs** tab: add trucks (or right-click a hauler on the map), then press **Start**.
4. Optional: **roads** (R). Click points, then double-click to finish. Points snap onto other roads' points to join them, and O switches between one lane and two.
   - You can also record a road by driving it: right-click a machine and choose "Record a road as it drives".
   - Without roads, trucks drive straight across.
   - Mark narrow roads **one lane**: trucks take turns on them and wait 12 m before the end that is in use.

Each place can be dragged to move it, and turned by its round handle (Shift snaps to 15° steps). Right-click the map for more. Press **?** for the keys.

### Safety

- **STOP ALL** (top right, or **Ctrl+End** in the game) stops every job and brakes every machine the board drives.
- **Getting into a machine** takes it back from the board until you get out. You can change this in Settings.
- **People:** machines on jobs keep 12 m from a person ahead, and do not move at all while someone stands within 4 m of them.
- **Multiplayer:** only the host's game drives machines, and only machines its game simulates. A guest's board just watches.

## The map

The ground is read live from the game: relief, contours (the closer you zoom, the finer: 5, 2, 1 and 0.5 m), water, every standing tree, ore lying open on the surface, the roads you staked out with grade sticks, and the sell site (the load-out's feeder). Dig somewhere and the map follows a few seconds later. The card at the top right switches each of these on and off. Point at the ground to read its height and what it is made of.

- Only ore that lies open shows, not ore still buried.
- A road's line runs through its grade sticks, so it sits where you put the sticks: beside the road if you staked its edge.
- The survey (`src/survey.cpp`) only reads, on a thread of its own, and only while a page is open.
- `tools/live_preview` shows the page under work on the running game without installing anything.

## First time in the game: check the driving (5 minutes)

Some things could not be checked without the game. The board has a **controls lab** for checking them. Select a hauler, open **Controls lab**, get out of the hauler and keep 10 m clear around it. Then press:

| Button | What should happen | If not |
|---|---|---|
| **Creep forward** | The log says it moved about a metre **forward**. | If it did not move at all: the game does not take inputs written to an empty machine this way. Set `drive machines = false` and tell me. |
| **Steer left** | The hinge angle goes **up** (left is +). | Same as above. |
| **Tip body** | The body goes up. | Drive the hauler yourself and tip it. In the lab, note the line that turns red when the body moves, for example `+08`. Set `hauler tip input` to that, or set `hauler tip reversed = true` if the body went down. |

Each test lasts 2–3 seconds and then puts the brakes on. A test refuses to run for the machine you sit in, a truck running a job, or a machine with anything else within 10 m.

## Settings (`mod_configs\fleet_board.ini`)

| Setting | Default | |
|---|---|---|
| open the board | F5 | opens the page in your browser (behind the game when that is full screen: Alt+Tab to it) |
| stop everything | Ctrl+End | same as STOP ALL |
| port | 8787 | the page is at `http://127.0.0.1:<port>/` |
| allow other devices | false | `true`: a phone or tablet on your home network can open `http://<PC's IP>:<port>/` |
| drive machines | true | `false`: watch only |
| hauler tip input | +08 | the control input that tips a hauler's body (see above) |
| hauler tip reversed | false | |
| hauler load | none | offset of a hauler's load in kg, if you find it; until then the board counts buckets |

The page's own settings (speeds, gaps, tipping, keep-right) are in its **Settings** tab. Places, roads, jobs and those settings are saved in `mods\fleet_board\plan.json`. Use **Save a copy** / **Load a plan** there to keep one plan per site.

## How the trucks are driven

- **Routes:** routes follow your roads, shortest first. A truck that would arrive facing the wrong way makes a turn-round on the way in. Trucks keep right by 2.2 m on two-lane roads and on open ground.
- **One-lane roads:** a one-lane road is split into sections. Trucks going one way hold a section; trucks the other way wait before it, and after 45 s the other way gets its turn. Two sections closer than 30 m are taken together, so nobody gets stuck between them.
- **Load and dump spots:** only one truck at a time turns in at a spot. The others queue 28 m short. A truck leaving keeps the spot until it is 30 m clear.
- **Trucks near each other:** trucks keep 8 m to anything ahead. Where two routes cross, the truck that gets there later gives way. Two trucks that each wait for the other are sorted out by name.
- **Steering:** the board steers like an articulated machine (pure pursuit through the hinge) and slows for bends and stops.

## Steady Loader

The board tells Steady Loader where to dig, where the trucks stand, and which truck is ready. Steady Loader says when a truck is full. `steady_loader_link\board_link.h` holds that side of the link, and the comment at its top shows the few lines Steady Loader needs.

Without the board, Steady Loader runs as before. Without Steady Loader, the job shows "not answering" for the loader. You can also run a job with no loader, and load each truck yourself: press **send** on its chip.

## What has been checked, and what has not

**Checked here (Linux, no game):**

- 59 simulator checks with 1 to 6 haulers on a one-lane road: no contacts and no deadlocks. With 3 trucks, 30 loads in 40 minutes.
- The page in Chromium, driven through dig here, dump spot, road drawing, dragging, jobs and STOP ALL.
- The game glue (`src/game.cpp`) run against a fake site laid out like build 5c25 (Windows itself could not run here):
  - it reads positions, headings, hinges, body angle and the loader's bucket;
  - it drives haulers through their control inputs;
  - it does the load hand-over through the Steady Loader link;
  - it tips and brings the trucks back.

**Measured in your game earlier:** the site and machine offsets, the control inputs (drive, steer, brake, park), and the loader's and hauler's frames.

**Not checked:**

- That the game obeys inputs written to a machine nobody sits in. The lab's **Creep** test shows this.
- Which input tips the body.
- Where a hauler keeps its load.
- The MSVC build. It was compiled here with MinGW only.
- Nothing is left to check about the map's direction: north is up (the game's -z) and east is +x, as the game's own mission texts name the ore and the pillars. *Settings → flip it* is there if it ever looks mirrored.

**Known limits:**

- There is one plan for every site.
- The mod is not made for the loader's hot reload. Restart the game after replacing the DLL.

## For developers (Linux)

```
make test                 # the simulator checks (make && ./build/tests quick: without the long haul runs)
./build/fleet_sim         # the board on a simulated quarry: http://127.0.0.1:8787/ (--trucks N, --speed X, --nojob)
make dll                  # cross-build fleet_board.dll with MinGW
```

`src/web_page.cpp` is made from `web/index.html` by `tools/embed.py` (make does it). The DLL serves `web\index.html` from disk when it is there, so you can edit the page while the game runs.
