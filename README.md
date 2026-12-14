# Fleet Board

A live map of your Dirt Town site in your web browser. You can:

- **send a machine** to any point, any place you made, or the sell site,
- tell a loader **"dig here"**,
- set a **load spot** and a **dump spot**,
- put **haulers** on the job.

The board drives the machines you send and the haulers on jobs. They find their own way along your roads. On jobs the board keeps trucks right, makes them take turns on one-lane roads, queues them at busy spots and stops them for people. **Steady Loader** drives the loader.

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

### Send a machine somewhere

Select a machine, then do one of these:

- **Right-click the map** and pick **Send … here**. It also works on a place, a road or the sell site.
- Press **Send** (G) and click the spot. Press and drag instead to set the way it faces when it gets there.
- Press **Send to…** on its card and pick from the list: the sell site and every place you made.

The map shows its route and a flag where it is going. Its card shows the distance, the time left and a **Stop** button. Sending a truck takes it off its job. A machine that the board can't drive says why on its card.

Sending only drives the machine there: it doesn't load or tip.

### Run a job

1. **Dig here** (D): press on the map where the bucket should meet the pile, drag towards the pile, and let go. The board makes a job for that loader. It also adds a load spot 17 m back and 4.8 m to the side, which you can drag somewhere better.
2. **Dump spot** (U): press where a hauler's front should stop to tip, and drag the way it drives in. The load goes out behind it.
3. **Jobs** tab: add trucks (or right-click a hauler on the map), then press **Start**.

### Roads

There is one kind of road. The ones you staked in the game with grade sticks and the ones you draw on the map look the same, are in the same list, and are used in the same way. You don't have to draw anything: trucks find their own way along the roads that are there, and cross the gaps between them (the lighter stretches on the map).

- **Draw a road** (R): click along it, then double-click or press Enter to finish. Start or end on another road, anywhere along it, to join the two. To choose the way across a gap yourself, draw a road over it.
- **Record a road** by driving it: right-click a machine and choose "Record a road as it drives".
- **One lane or two:** press O, or use the road's card. On **one-lane** roads trucks take turns, and wait 12 m before the end that is in use.
- **Change a road:** drag the points of a road you drew. A road staked in the game can be switched between one and two lanes here, but to move or remove it, move its grade sticks in the game.

Each place can be dragged to move it, and turned by its round handle (Shift snaps to 15° steps). Right-click the map for more. Press **?** for the keys.

### Grade a road with a dozer

In the **Jobs** tab, under **Road works**:

1. Press **+ Grading job**, pick the dozer and the road (a road drawn on the board, or one staked out in the game), and set how wide a strip to grade.
2. Press **Grade**. The dozer lifts its blade and drives to the road. Then it grades it in passes side by side: blade down going along, blade up between passes, turning on the spot at each end.
3. Tick **Keep it up below N%** to send the dozer back by itself whenever the road wears below that mark.

**Road condition** is shown for every road. It is worked out from three things:
- how much haul traffic has gone over the road since it was last graded (loaded trucks count double; **Settings → gradeEveryTrips** sets what "worn out" means);
- how much slower trucks run on it than their route planned;
- what its surface is like: the potholes, ruts, heaps, washboard and side slope found in the ground along it (see **Road surface** below). Without that, the bumps in the 1 m ground along it.

### Road surface

The map layer **Road surface** colours each road by how rough it is, in 10 m stretches (green good, yellow fair, orange poor, red bad), and marks its bad spots:
- **potholes** (dips in the road), **ruts** (long grooves along the wheel tracks), **heaps** (spilled load), **ridges**, **washboard** (regular little waves along the road) and too much **side slope** (over 6%);
- each with how deep or high it is, its size, and for potholes and heaps how many m³ it takes to fill or clear.

The layer's card lists the worst spots. **Show** goes there. **Regrade** starts the road's grading job, if it has one (see above). **Roll** is a placeholder: there is no roller job yet. The same results feed the road's condition under **Road works**.

How fine it can see: the game holds a height every 0.25 m. For each road (drawn or staked), the board reads that full resolution in a 12 m strip along the road, so ruts from 0.5 m wide, potholes of half a metre and washboard with waves of 0.5 m or more show. A road the strips do not cover yet falls back to the 1 m map heights. Then ruts that run between two samples do not show at all, and washboard shows with the wrong wavelength. The card says when that happens. Spots shallower or lower than 5 cm are left out. For staked roads, each stretch also says how far its middle lies above or below the grade sticks.

The dozer follows the same safety rules as the trucks. It keeps its distance from anything ahead. While someone stands within 6 m of it, nothing moves, not even the blade. STOP ALL stops it too.

### Safety

- **STOP ALL** (top right, or **Ctrl+End** in the game) stops every job and brakes every machine the board drives.
- **Getting into a machine** takes it back from the board until you get out. You can change this in Settings.
- **People:** machines on jobs keep 12 m from a person ahead, and do not move at all while someone stands within 4 m of them.
- **Multiplayer:** only the host's game drives machines, and only machines its game simulates. A guest's board just watches.

## The map

The ground is read live from the game: relief, contours (the closer you zoom, the finer: 5, 2, 1 and 0.5 m), water, every standing tree, ore lying open on the surface, your roads, and the sell site (the load-out's feeder). Dig somewhere and the map follows a few seconds later. The card at the top right switches each of these on and off. Point at the ground to read its height and what it is made of.

- Only ore that lies open shows, not ore still buried.
- A staked road's line runs through its grade sticks, so it sits where you put the sticks: beside the road if you staked its edge.
- The survey (`src/survey.cpp`) only reads, on a thread of its own, and only while a page is open (and, for the roads' full-resolution strips, while the board is running).
- `tools/live_preview` shows the page under work on the running game without installing anything.

## First time in the game: check the driving (5 minutes)

Some things could not be checked without the game. The board has a **controls lab** for checking them. Select a hauler, open **Controls lab**, get out of the hauler and keep 10 m clear around it. Then press:

| Button | What should happen | If not |
|---|---|---|
| **Creep forward** | The log says it moved about a metre **forward**. | If it did not move at all: the game does not take inputs written to an empty machine this way. Set `drive machines = false` and tell me. |
| **Steer left** | The hinge angle goes **up** (left is +). | Same as above. |
| **Tip body** | The body goes up. | Drive the hauler yourself and tip it. In the lab, note the line that turns red when the body moves, for example `+08`. Set `hauler tip input` to that, or set `hauler tip reversed = true` if the body went down. |

Each test lasts 2–3 seconds and then puts the brakes on. A test refuses to run for the machine you sit in, a truck running a job, or a machine with anything else within 10 m.

Dozers: select one, open **Controls lab**, and press **Blade down**. The blade should go down. If it doesn't, find the input that moves it as for the tip (above) and set `dozer blade input`. If it went up instead, set `dozer blade reversed = true`.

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
| dozer blade input | +08 | the control input that moves a dozer's blade (not checked in the game yet: see above) |
| dozer blade reversed | false | |
| hauler load | none | offset of a hauler's load in kg, if you find it; until then the board counts buckets |

The page's own settings (speeds, gaps, tipping, keep-right) are in its **Settings** tab. Places, roads, jobs and those settings are saved in `mods\fleet_board\plan.json`. Use **Save a copy** / **Load a plan** there to keep one plan per site.

## How the trucks are driven

- **Routes:** routes follow your roads, staked and drawn alike, shortest first, and cross the gaps between them. A truck that would arrive facing the wrong way makes a turn-round on the way in. Trucks keep right by 2.2 m on two-lane roads and on open ground.
- **One-lane roads:** a one-lane road is split into sections. Trucks going one way hold a section; trucks the other way wait before it, and after 45 s the other way gets its turn. Two sections closer than 30 m are taken together, so nobody gets stuck between them.
  - The first and last metres of a one-lane road count as part of it, even where a route joins it a little way along and drives them as open ground.
  - Trucks for the same end of a one-lane road line up one behind the other, a truck's length and the gap apart, rather than arrive side by side.
  - A truck that has just come off a one-lane road keeps it until it is past the trucks waiting to go on at that end. If one of them stands in its way, it goes round it after 3 s, and the waiting truck stays where it is.
  - A truck that leaves a load or dump spot and stops to wait a little way off, for a one-lane road or anything else, gives the spot up straight away.
  - Between two one-lane stretches, no more trucks go on than fit in the passing place where they really wait.
- **Load and dump spots:** only one truck at a time turns in at a spot. The others queue 28 m short. A truck leaving keeps the spot until it is 30 m clear.
- **Trucks near each other:** trucks keep 8 m to anything ahead. Where two routes cross, the truck that gets there later gives way. Two trucks that each wait for the other are sorted out by name.
- **Steering:** the board steers like an articulated machine (pure pursuit through the hinge) and slows for bends and stops.

## Steady Loader

The board tells Steady Loader where to dig, where the trucks stand, and which truck is ready. Steady Loader says when a truck is full. `steady_loader_link\board_link.h` holds that side of the link, and the comment at its top shows the few lines Steady Loader needs.

Without the board, Steady Loader runs as before.

**Without Steady Loader, nothing drives the loader.** The job says that Steady Loader isn't answering. The haulers still drive: each one stops at the load spot and waits. Load it yourself, then press **Loaded, go tip** on its card or its chip in the job. It drives to the dump spot, tips and comes back.

**Loaded, go tip** and **Send** are two different things: the first carries on with the job, the second takes the truck off the job and drives it wherever you point.

## What has been checked, and what has not

**Checked here (Linux, no game):**

- 59 simulator checks with 1 to 6 haulers on a one-lane road: no contacts and no deadlocks. With 3 trucks, 30 loads in 40 minutes.
- Long one-lane roads, an hour each in the simulator over surveyed ground, 2 to 4 haulers: 300 m drawn on the board, 600 m and 1 km of grade sticks, 1 km drawn, and 1 km with two passing bays. In every case no hauler stood still longer than 12 s and none touched another. Each hauler made at least 3 loads, and the 300 m road with 4 trucks made 27 loads an hour. With unsurveyed ground, trucks coming back from the dump "straight across" can still drive onto a one-lane road without taking their turn.
- The page in Chromium, driven through dig here, dump spot, road drawing, dragging, jobs and STOP ALL.
- The page's sending, the one road list and joining roads part-way along, with a real mouse in a browser, at widths from 375 to 1440 px. That was against a stand-in for the mod with real ground from your site, so it checks the page and not the driving.
- The game glue (`src/game.cpp`) run against a fake site laid out like build 5c25 (Windows itself could not run here):
  - it reads positions, headings, hinges, body angle and the loader's bucket;
  - it drives haulers through their control inputs;
  - it does the load hand-over through the Steady Loader link;
  - it tips and brings the trucks back.

**Measured in your game earlier:** the site and machine offsets, the control inputs (drive, steer, brake, park), and the loader's and hauler's frames.

- Road surface: potholes, ruts, a heap, washboard and side slope on synthetic ground are each found, and nothing is found on a smooth road (`FLEET_ONLY=roadcond`). Reading the full-resolution strips is checked only against a stand-in for the game's memory.

**Not checked:**

- The road strips read from the game's height field (`gSurface`, the offsets the map already uses). Whether ruts that trucks wear into Dirt Town's ground are deep enough, and whether the 5 cm threshold suits real roads.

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
./build/fleet_sim         # the board on a simulated quarry: http://127.0.0.1:8787/ (--trucks N, --speed X, --nojob, --surface: a damaged Pit road)
make dll                  # cross-build fleet_board.dll with MinGW
```

`src/web_page.cpp` is made from `web/index.html` by `tools/embed.py` (make does it). The DLL serves `web\index.html` from disk when it is there, so you can edit the page while the game runs.
