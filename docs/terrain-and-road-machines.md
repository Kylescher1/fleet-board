# Terrain, rollers, graders and dozer blades: what Fleet Board can see and do

Research note for the road-condition survey, the roller job and the regrade job (Fleet Board 1.5, base f9f76e9).
Every claim cites file:line in this repository. **UNKNOWN** marks things nothing in the repo establishes.
"Web (unverified)" marks third-party guide snippets from a web search. Those pages could not be fetched from
this session, so only the search summaries were seen.

## 1. Short answer

- **Read:** the ground height per cell, four material layers per cell (id and thickness), water depth, the site's
  material list (name, price), standing trees, and grade sticks (x, z, grade height). All of it is in
  `src/survey.cpp`.
- **Not read, and not found:** compaction or density, wetness, and damage records (ruts or potholes as objects).
  A rut or pothole is visible only as a dip in the height field. 12 of the 32 bytes in each ground cell are never
  read (`src/survey.cpp:23`), and the grid has unread space between its known arrays. Either could hold
  compaction, but this is **UNKNOWN**.
- **Write terrain directly:** technically possible, because the mod has raw memory writes (`src/game.cpp:75-78`).
  It is **not appropriate**. Nobody knows what else must be kept in step (render mesh, physics collider,
  layer/surface consistency, the save file), and in multiplayer it breaks the host-owns-the-world rule
  (`sdk/modloader.h:151-154`). The project rule is to read the ground and only write control inputs and run flags
  (`src/survey.h:4`, `src/game.cpp:229-231`). The way to change the ground is to **drive the game's own machines**.
- **Machines:** the code knows a stock `compactor` (articulated; drum in front, cab on the rear half) and a stock
  `dozer` (tracks). Both have pose frames and are drivable by the board (`src/game.cpp:58,61`). **No grader appears
  anywhere in the code.** Blade and ripper show up only as parts named `*_blade` and `*_ripper`
  (`src/board.cpp:32`).
- **Implements:** only drive, steer, brake, park and the dozer's two track levers are known to be wired. Blade
  height and tilt are probably the generic lift `+08` and tilt `+0C`, but that was only measured on the large
  loader. Blade angle, ripper, roller vibration, the range/gear and auto-level are **UNKNOWN**. The controls lab
  can find most of these, after one small change (section 6).

## 2. Terrain: what can be read

All offsets below are build 5c25db8fe242 unless noted; the other two builds are in the same table.

| Data | Where | Notes |
|---|---|---|
| Grid header | `site + grid` (0x3990); width `+gW`, height `+gH`, cell size `+gCell` (float), origin cells `+gOX/+gOZ` (int32) (`src/builds.h:27,38`; 3c34/25c7: `src/builds.h:47,56`) | Checked: 64..16384 cells, cell 0.05..4 m (`src/survey.cpp:102`). The comment "one sample every 2nd cell (0.5 m)" implies a 0.25 m cell (`src/survey.cpp:28`). Treat as measured on Kyle's site only. |
| Surface height | `grid + gSurface`: a vector of float, one per cell, row after row along x (`src/survey.cpp:105,121`; Steady Loader indexes it the same way: `steady-loader/src/game.cpp:111-114`) | The value tracks digging: "Dig somewhere and the map follows a few seconds later" (`README.md:71`). |
| Cells | `grid + gCells`: 32 bytes per cell (`src/survey.cpp:23,105`) | `+0x0C`: 4 bytes, the material id of layers 0..3 (low 5 bits); `+0x10`: 4 floats, the thickness of layers 0..3. The top layer is the highest one with thickness > 0 (`src/survey.cpp:23,124-131`). **Bytes +0x00..+0x0B: UNKNOWN, never read.** |
| Water depth | `grid + gWater`: float per cell, optional (`src/survey.cpp:106,127-129`) | Depth in metres; the map ignores < 0.02 m. |
| Materials | `site + materials` (0x31D8): records of 0x170 bytes, name string at +0, price float at +0xC4 (`src/survey.cpp:24,165-170`) | The page names these: rock, gravel, asphalt, concrete, roadmix, sand, ice, snow, dirt, duff (`web/index.html:756-757`); ores rusty_ore(_2), blue_ore_2, quartz, quartz_gravel (`web/index.html:754`). The id in a cell indexes this list (`web/index.html:851`). |
| Grade sticks | `site + sticks` (0x1610): 10 areas of 0x20 bytes; per area a `mode` int32 at +0 and a vector of 24-byte sticks at +8 (`src/survey.cpp:25,172-177`) | Per stick, 6 floats: x = [0], z = [1], **grade height = [3]** (`src/survey.cpp:176,189`). Floats [2], [4], [5] and the meaning of `mode` are **UNKNOWN**. Sticks are chained into roads by nearest neighbour (`src/survey.cpp:37-60,181-187`). |
| Trees | `site + trees`: 736-byte records, state +0xA4 (0 = standing), x +192, z +208 (`src/survey.cpp:26,149-160`) | |

How it is read: on the survey's own thread, with `ReadProcessMemory`, only while a page or the board asks
(`src/survey.h:1-9`, `src/survey.cpp:81-97`). It is sampled every 2nd cell into 64x64 tiles. Height is quantised
to 0.01 m from -300 m, and water to 0.05 m (`src/survey.cpp:28-30,130-132`). The board's path-finding grid is
resampled again to about 1 m (`src/survey.cpp:199-206`).
Ore first: the board also gets the top layer's material and the ore from the surface down (contiguous layers whose
material `IsOre` names ore, `src/board_site.cpp`), at the same ~1 m samples, as `NavData::ore` (`OreGrid`). It has
**not been checked against the game** that layer 3 is the top, that a layer's thickness goes down as it is dug, or that
loosened ore keeps its material id.

What a live run at NE-ORE showed (16 December 2026, sales in `dirttown.log` against two map snapshots 18 minutes apart):
- **The ore there is a body, not a skin.** Loads dug from the bank at (404, -546) facing 120 sold as 98% ore
  (`rusty_ore_2 23.73 t dirt 0.37 t`). Samples with ore on top that were cut 0.5 to 2 m still had ore on top (88%).
- **The ore's depth was never a measurement.** It is read in 5 cm steps into one byte, so "12.7 m of it" was the cap:
  12.7 m or more. The card now says "over 12 m", and the ore's bottom is not taken from a capped depth.
- **The top material follows the digging** (it is not stale): cut samples change material, and the floor where the bank
  stood shows dirt.
- **Loads can be dirt where the dig line is ore.** At (404.1, -542.5) facing 128 the loads sold 95% dirt while half the
  samples along the next 8 m had ore on top: the loader cuts to its grade from where the ground first stands above
  it (its "foot", logged 2 to 5 m short of the dig point), through the dirt floor in front of the bank. By the top
  material alone, what came down there between the snapshots was 44% ore, and it sold at about 13%: the ore on top of
  the floor at a bank's toe is likely a thin layer over dirt. That needs the layers themselves: `GET
  /api/layers?x=&z=&h=&n=` gives the four ids and thicknesses and the surface at points along a line.
- The board therefore goes by the ore's share by volume of what the loader cuts first (`Board::CutOre`), from three
  runs per sample (ore on top, what is not ore under it, ore under that: `OreGrid::ore/gap/under`), and estimates
  what the last bites took from the ground that came down between two surveys (`Board::OreBites`, "last bites ~x% ore"
  on the job's card). The estimate is advice: the board moves no dig place for it.

**Consequence for a road-condition survey:** ruts and potholes at the 0.25 m cell scale are lost by the survey's
2-cell sampling and by the 1 m nav grid. A survey that looks for ruts must read `gSurface` at full resolution
along the road, either with its own reader or with an `EVERY = 1` path. The existing code already treats wheel
ruts and bumps only as obstacles to route around or warn about (`src/board_route.cpp:127`; "bumps of %.1f m:
level it first", `src/nav.cpp:822`).

### Rocks (boulders): not readable yet (December 2026)
- **They are objects, not ground.** The game's log (`dirttown.log`) says a site feature scatters them
  (`rocks: feature:1 throws 6348 rocks over 9860 blocks`), and its diagnostic dumps list each one with an id, a centre
  and half sizes (`needle: rock 8353 pos -76.714 3.776 -190.766 half 1.452 0.762 0.604 dynamic 0 awake 0 ...`).
  Moved rocks are synced between players (`rocks: rock <hash> rested by player 1 ... at (x, y, z)`). A job counts them
  (`mission: task 10, boulder, 1 rock(s) of the site's at least 2.00 m half count for it`).
- **The "rock" material is not them.** `top rock` in the same dumps is a layer 3-5 m thick where no rock object is
  listed: bedrock under the dirt. A blade does not push it.
- **The heights run under them, not over them.** In the dump at (-76.6, -190.4) the cells under rocks 8353 and 8358
  read `surface 2.433 ... ceil 2.433 ... rocks 8353|8358`: the surface is the rock's underside (8358's centre 3.054 less
  its half 0.636 = 2.418), while its top stands at 3.69. So a boulder is not a bump in `gSurface`.
- **Nothing reads them.** No rock list offset is in `src/builds.h`, and the loader's Luau has no rocks reader
  (`terrain.material` gives ground layers only; `world.*` lists machines). Wanted: the site's rock list, per build (its
  offset in the site and the record's layout: id, centre, half sizes, state), found with the loader's inspector ("view
  the site", pointer mode) by matching a rock's logged `pos`/`half` floats; or a `world.rocks()` in the loader.

### What is NOT known about the ground
- **Compaction / density / "firm"**: no field is known. Candidates to probe: cell bytes +0x00..+0x0B
  (`src/survey.cpp:23`), and the unread grid space between the surface vector (5c25 +0x118, 24 bytes) and the
  water vector (+0x1A0) (`src/builds.h:38`). This is a guess from the layout and is **UNKNOWN**. A web guide
  says the compactor is run over gravel "until it's firm and smooth" (web, unverified). That suggests the game
  models compaction, but how and where is **UNKNOWN**.
- **Damage objects (ruts, potholes, wear):** none known. Only the height field.
- Whether `gSurface` is derived from the layer thicknesses or stored on its own: **UNKNOWN**. This matters for
  anyone tempted to write it.

## 3. Can a mod modify terrain directly?

What the API gives (`sdk/modloader.h`):
- Events: tick, frame, draw_item, trailer_item, trailer_mask (a trailer's **soil mask**, not the ground),
  physics_step, machine_panel, cab_screen, camera (`sdk/modloader.h:43-58`). **No terrain event or terrain call.**
- `HookCall` can redirect any 5-byte call in the game's code (`sdk/modloader.h:119-126`). No terrain function
  address is known in this repo.
- Luau: a mod can add functions to the game's mod scripts (`sdk/modloader.h:142-147`). Whether the game's own
  script globals can touch terrain is **UNKNOWN**.
- Raw memory writes: the glue has `WriteRaw` (`src/game.cpp:75-78,99`). Steady Loader has the same
  (`steady-loader/src/game.cpp:47-50`).

Why Fleet Board should not write the ground:
1. **Multiplayer.** Only the host's game owns the site. Ground written on a guest's game "stay[s] on that game
   alone and the players' worlds drift apart", so a world-changing mod acts only when it is not a guest
   (`sdk/modloader.h:151-154`). Whether a host's direct memory write would even reach the guests is **UNKNOWN**.
   The ground probably syncs through the game's own dig and deposit path, not through raw memory.
2. **Consistency.** The surface, the layer thicknesses, the render mesh, the physics collider, and probably dirty
   flags and saves would all have to agree. None of that is mapped (`src/survey.cpp:23` reads only what the map
   needs).
3. **Project rules.** "It only READS" (`src/survey.h:4`). The only writes are control inputs and the run flag
   (`src/game.cpp:229-231`). "Never add a row by guessing: a wrong one moves the wrong thing" (`src/builds.h:3`).
4. **Game economy.** Material has a price (`src/survey.cpp:24,170`). Creating or flattening ground for free
   bypasses the game. Driving machines keeps fuel, time and wear real (whether the game models those is
   **UNKNOWN**).

**Recommendation:** treat terrain as read-only. A roller job and a regrade job drive the game's machines, the way
the haul jobs and Steady Loader already do.

## 4. Machines that exist (from names and kinds in the code)

| Machine | Evidence | Board status |
|---|---|---|
| `compactor` (stock) | Spec: hinge steer, lf 1.51, lr 1.48, max 36°, length 6.0, "the drum leads; the cab is on the rear half" (`src/game.cpp:58`). Frames: 5c25 {0x1020, 0x1080}; 3c34/25c7 {0x1040, 0x10A0} (`src/builds.h:35,44,53`) | **Drivable** (drive/steer/brake/park), position and hinge read like a hauler's (`src/game.cpp:341-363`). Its `Kind` is `Other`: `KindFromName` has no compactor or roller case (`src/board.cpp:20-30`), so the page draws it as "other". |
| `dozer` (stock) | Spec: tracks, length 5.5 (`src/game.cpp:61`). Frame 5c25 {0x1380}; 3c34/25c7 {0x1400} (`src/builds.h:35,44,53`). Track levers +0x30 left, +0x34 right (`src/game.cpp:10,49`) | **Drivable**: drive and steer are mixed into the two levers (`src/game.cpp:407-409`); no reversing in routes (`src/board_route.cpp:162`). Kind Dozer (`src/board.cpp:26`). |
| `*_blade`, `*_ripper` | Listed as parts, not machines (`src/board.cpp:32`) | Hidden from the board. By analogy with `large_loader_2_bucket`, a separate entry in the machine list (`tools/glue_test/fake_game.cpp:99`; Steady Loader skips `<loader>_…`: `steady-loader/src/game.cpp:306`), the blade is **probably its own entry with its own position** (vtable slot 23, `src/game.cpp:79-84`). **To verify.** |
| a mod's "D11" (dozer) | "A mod's machines (hauler_l60d, a maz, the D11) are shown on the map but not driven" (`src/game.cpp:18`) | Mod machines list their controls **by name** (record +0x7F0, 0xB0 each; values at machine row +0x50 + 4·k) (`src/mod_truck.inl:4-8,23-25`). A mod dozer's blade control names could be read the same way. |
| **grader** | **Not found anywhere in the repository.** | **UNKNOWN** whether the game has one. Web search found no grader page. |
| roller naming | Web (unverified): a wiki lists a "single drum roller" in a Compactor category, "with drum vibration toggled on and off". A guide calls it "Road Compactor". | The stock machine-list name seen by the code is `compactor` (`src/game.cpp:58`). |
| others | excavator, medium_loader, bandvagn "not mapped yet"; hooklift bodies, claws and buckets, stations, crushers, screeners, feeders, trailers, dirtbike, snowmobile (`src/game.cpp:158-167`) | |

## 5. How implements are controlled

The control row: one per machine, **0xE4 bytes = 57 floats**, at `site + ctl`, indexed like the machine list
(`src/game.cpp:47,282-285`; `src/builds.h:33`).

| Offset | Meaning | Known how |
|---|---|---|
| +00 | drive (-1..1) | measured (`src/game.cpp:9-10`, `README.md:142`) |
| +04 | steer, positive right | measured (`src/game.cpp:10`; `steady-loader/src/game.cpp:10`) |
| +08 | lift, positive up | measured **on the large loader** (`steady-loader/src/game.cpp:9-12`). On the hauler it is the default tip input, unverified (`README.md:86,147`, `mod/mod.toml:39-42`) |
| +0C | tilt, positive rolls the bucket in | measured **on the large loader** (`steady-loader/src/game.cpp:10`) |
| +10 | brake 0..1 | measured (`src/game.cpp:10`) |
| +14 | park 0..1 | measured (`src/game.cpp:10`) |
| +30 / +34 | dozer left / right track | from the game (`src/game.cpp:10,49`) |
| +38 | labelled "range" in the board's log line | label only (`src/game.cpp:251-252`); its meaning is **UNKNOWN** |
| +3C | labelled "speed"; the fake game sets it to 1 every frame, "the game clears the inputs each frame" | `src/game.cpp:251-252`, `tools/glue_test/fake_game.cpp:115`. Basis **UNKNOWN** |
| +18..+2C, +40..+E0 | **UNKNOWN** | |

Engine gating: the game drops drive, **lift and tilt** for a machine whose engine is not running. An empty
machine runs only while its byte at `site + run` (0x15E60) is set each step, right after the reset at
exe+0xEE84C0 (`src/game.cpp:13-16,232-244`). A blade or vibration job must keep the machine in `run`, just as
`drives` does (`src/game.cpp:414-417`). Whether vibration, if it is an input, is gated the same way is
**UNKNOWN**.

Per implement:
- **Dozer blade raise/lower:** probably +08 by analogy with the loader's lift: **UNKNOWN for the dozer**.
- **Dozer blade tilt/pitch:** probably +0C: **UNKNOWN**.
- **Blade angle (yaw), ripper:** **UNKNOWN** (maybe in +18..+2C or past +3C).
- **Range/gear:** web (unverified) says use "range 1" for blade work. +38 is labelled "range"
  (`src/game.cpp:251`), so it is a candidate.
- **Auto-level:** web (unverified): press J in the dozer for automatic blade height control, with grade sticks
  as the target. If a mod can switch it on, the dozer follows the sticks' grade (`src/survey.cpp:189` reads the
  same heights) and the board only has to drive passes. Whether it is an input, a machine state byte or a key
  handler only, and whether it works with nobody in the cab: **UNKNOWN**.
- **Roller vibration:** web (unverified) says it toggles on and off. As an input float or a machine byte:
  **UNKNOWN**.
- **Reading the implement back:** the dozer's blade pose is not mapped. Options: (a) the `*_blade` machine
  entry's position via slot 23, if it is a separate entry (`src/game.cpp:79-84,328`), or (b) a body frame in the
  dozer like the loader's bucket frame (`steady-loader/src/builds.h:20`, `steady-loader/src/game.cpp:162-167`).
  Steady Loader already does closed-loop grade cutting with a bucket edge against the ground and the ordered
  grade (`steady-loader/src/core.h:247-263,382-393`), which is the pattern a blade controller would reuse.

What the board's `Controls` can express today: drive, steer, brake, park and tip only (`src/board.h:60-66`).
Fleet Board writes tip only to stock haulers (`src/game.cpp:412`). Blade, tilt and vibration need new fields
and a new write path.

## 6. The controls lab and what it can find

The lab shows a machine's raw inputs live and turns a line red once it moves more than 0.05
(`web/index.html:2399-2414`). The player drives the machine and watches which line moves. The lab's test buttons
are creep, back, left, right, plus tip and lower for haulers and trucks (`web/index.html:2405`,
`src/board.cpp:165-186`).

**Limit: it shows only the first 16 floats (+00..+3C)** (`src/board.h:36`, `src/game.cpp:370`). The row is 57
floats (`src/game.cpp:47`). An input at +40 or beyond would never show. Before the in-game session, the lab
should be widened to all 57 floats (raise `Obs::ctl` to 57 and copy `CTL_STRIDE` bytes). It should also show a
diff of a machine byte range (for example the dozer's +0x1300..+0x1500 or the compactor's frames area) to catch
toggles held in the machine rather than in the row.

How to find each item:
- **Blade height and tilt:** sit in the dozer, raise and lower the blade, then tilt it, and note the red lines.
  Expect +08 and +0C. Also log the `*_blade` entry's slot-23 position while doing it, to confirm it gives the
  blade's height.
- **Blade angle and ripper:** use each control alone, one at a time.
- **Range:** change range and see whether +38 steps (1, 2, 3?).
- **Roller vibration:** toggle it in the compactor. If no row float changes, the toggle lives elsewhere. Diff the
  machine's memory before and after (outside the lab; see section 8).
- **Auto-level (J):** the same approach as vibration.

## 7. What Fleet Board needs for each job

### Roller job (compactor along a road)
Have now: the compactor is drivable with pose and hinge (`src/game.cpp:58,341-363`); road centrelines from
grade sticks and drawn roads (`src/survey.cpp:181-187`, `README.md:51-58`); path following for articulated
machines (`README.md:116`).

Need:
1. Pass planning: lanes offset across the road's width (drum width **UNKNOWN**; take it from compactor.toml) and
   back-and-forth passes. Articulated machines can reverse (only tracks cannot: `src/board_route.cpp:162`).
2. Vibration on and off: offset or byte **UNKNOWN** (section 6).
3. A "done" criterion. Without a compaction field: pass count only. With one found: per-cell target.
4. Kind: map `compactor` to its own kind, or at least make sure jobs accept `Kind::Other` with `Hinge` steer
   (`src/board.cpp:20-30`).

### Regrade job (dozer, or grader if it exists)
Have now: the dozer is drivable on tracks (`src/game.cpp:61,407-409`); target heights from grade sticks
(`src/survey.cpp:189`); the ground height under the machine (`steady-loader/src/game.cpp:104-115`); a proven
grade-cut control pattern (`steady-loader/src/core.h:247-263`).

Need:
1. The blade inputs (raise/lower, tilt) confirmed, their sign checked on the machine first. Steady Loader's
   `Prove` step is the model (`steady-loader/src/game.cpp:238-266`).
2. The blade's pose read back (`*_blade` entry or a dozer frame).
3. Either auto-level switched on from the mod (then the board only drives passes at range 1), or a blade
   controller: blade edge to target grade, as in Steady Loader.
4. Cut/fill logic: a dozer pushes material, so passes must end where spoil can go. Reading surface minus grade
   along the road gives the cut and fill map (read-only).
5. Engine `run` kept on during blade work (`src/game.cpp:13-16`).

### Road-condition survey
Read-only. Full-resolution `gSurface` along roads (not the 0.5 m / 1 m resampled grids). Profile across the road
for ruts, along the road for potholes and bumps, against the grade-stick height where staked. Top material per
cell (gravel/roadmix/asphalt versus dirt) from `+0x0C/+0x10`. Compaction only once a field is found.

## 8. To verify in the real game (checklist)

1. **Widen the lab to 57 floats** (`src/board.h:36`, `src/game.cpp:370`) before the session.
2. Dozer: which inputs move for blade up/down, tilt, angle and ripper, with their signs and ranges.
3. Dozer: does +38 change with range? What does +3C hold?
4. Dozer: does auto-level (J) change any row float or machine byte? Does it hold with nobody in the cab and the
   run flag set?
5. Dozer: is there a `dozer_N_blade` (or `_ripper`) entry in the machine list, and does its slot-23 position
   follow the blade's height?
6. Compactor: which input or byte toggles vibration? Is it dropped when the engine is not running?
7. Compactor: does the board's "Creep forward" test move it with nobody in it (same as the hauler test,
   `README.md:84`)?
8. Is there a grader? Note its machine-list name and its control lines.
9. Ground: roll a patch of gravel N passes and diff, per cell, bytes +0x00..+0x0B of `gCells` and the grid area
   between `gSurface` and `gWater` (5c25 grid +0x130..+0x1A0) before and after. Something that rises with passes
   is a compaction candidate.
10. Ground: after a dozer cut, do `gSurface` and the sum of layer thicknesses change together? This tells
    whether the surface is derived or stored.
11. Grade sticks: what do floats [2], [4], [5] and the area's `mode` hold (`src/survey.cpp:174-176`)? For
    example the stick's ground height, slope or a road type.
12. Ruts: drive a loaded hauler over soft ground. Does `gSurface` dip under the wheels (ruts as height), and at
    what cell size (`gCell`)?
13. Multiplayer: the blade and vibration inputs written on the host must show on guests, which is expected
    because inputs, unlike memory writes to the ground, go through the machine's simulation
    (`sdk/modloader.h:157-161`).

## 9. Inconsistency noticed
`README.md:29` says the mod is made for build 5c25 only, but `mod/mod.toml:12` and `src/builds.h:36-57` know
three builds (5c25db8fe242, 3c3449b46d64, 25c710534b58). Steady Loader's README says 5c25 only
(`steady-loader/README.md:6-7`), while its `builds.h` also has three rows (`steady-loader/src/builds.h:36-64`).
