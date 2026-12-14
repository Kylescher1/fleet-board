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
- the bumps in the ground along it, when the ground is known.

The dozer follows the same safety rules as the trucks. It keeps its distance from anything ahead. While someone stands within 6 m of it, nothing moves, not even the blade. STOP ALL stops it too.

### Regrade a road

A dozer can smooth a road: it cuts heaps and ridges down, carries the earth on its blade to the potholes and ruts, and fills them.

This is not the same as **Grade a road** above. Grading drives the blade down for a set time and holds it there. Regrading measures the road and cuts and fills it to a target line.

1. **First, once:** check the dozer's blade in the controls lab (see *Check the driving* below) and press **The blade works** there. Until then the board will not start a regrade, and says why. Changing `dozer blade input` asks for the check again.
2. Select the dozer. Under **Regrade a road**, pick the road and, if you want, the stretch along it (metres from its start; empty: to its end). Tick **crowned** for a road that falls 2% to each side; otherwise it is graded flat across. Set the tolerance (8 cm) and how many rounds it may take (5).
3. Press **Regrade it**.

What it does:

- **The target** is the road's surveyed line, smoothed along its length. A median over 17 m takes out the potholes, ruts and heaps, and a mean over 21 m then smooths it. Hills stay. The line is lowered only as far as is needed for the cuts to give the holes enough earth, and never more than 15 cm. If even that is not enough, the log says how much earth is short.
- **Lanes:** passes side by side as for grading: blade widths (**bladeWidth**, 3.6 m) overlapping by 15% at least. That makes 2 lanes on a one-lane road (4.5 m) and 3 on a two-lane road (8 m). The width can be set in the plan.
- **A round** is one pass along each lane that is still out of tolerance. The direction turns about on every pass, so earth goes both ways. Before each pass the dozer sets its blade down on the ground where it stands. Where the blade's height can be read, this sets the reading once, on flat ground; where it can only be counted from time, this finds it again before every pass. It then drives the lane at grading speed (**Grading speed** in Settings, 5 km/h) and holds the cutting edge at the target under it. It starts and ends 4 m outside the stretch, and lifts the blade gently at the end so that what is left on it is spread thin. Where its blade's height is read and the ground under its tracks steps up or down, it slows down and moves the blade against the step as it comes.
- **After each round** it waits for the survey (a few seconds) and looks again. It is done when every point across the road is within the tolerance. Otherwise it does another round, up to the limit.
- **Traffic:** on a pass the dozer is driven like a truck. It takes its turn on one-lane roads, stops for whatever is ahead of it, and does not move while a person is within 4 m. Trucks treat it the same way. If it stands in the way of a truck that it is itself waiting for, it drives 6 m off the side of the road, waits 20 s, and goes back to its pass.
- **Another way:** the game's dozer may have its own automatic blade that follows grade sticks (unconfirmed). Staking the road and letting the game cut it is an alternative the board does not use.

- **The road's wear:** when it is done, the road's wear as the grading jobs count it starts again from nothing, as after a grading job, and its card shows the road's condition.

### Safety

- **STOP ALL** (top right, or **Ctrl+End** in the game) stops every job and brakes every machine the board drives.
- **Getting into a machine** takes it back from the board until you get out. You can change this in Settings.
- **People:** machines on jobs keep 12 m from a person ahead, and do not move at all while someone stands within 4 m of them.
- **Multiplayer:** only the host's game drives machines, and only machines its game simulates. A guest's board just watches.

## The map

The ground is read live from the game: relief, contours (the closer you zoom, the finer: 5, 2, 1 and 0.5 m), water, every standing tree, ore lying open on the surface, your roads, and the sell site (the load-out's feeder). Dig somewhere and the map follows a few seconds later. The card at the top right switches each of these on and off. Point at the ground to read its height and what it is made of.

- Only ore that lies open shows, not ore still buried.
- A staked road's line runs through its grade sticks, so it sits where you put the sticks: beside the road if you staked its edge.
- The survey (`src/survey.cpp`) only reads, on a thread of its own, and only while a page is open.
- `tools/live_preview` shows the page under work on the running game without installing anything.

## First time in the game: check the driving (5 minutes)

Some things could not be checked without the game. The board has a **controls lab** for checking them. Select a hauler, open **Controls lab**, get out of the hauler and keep 10 m clear around it. Then press:

| Button | What should happen | If not |
|---|---|---|
| **Creep forward** | The log says it moved about a metre **forward**. | If it did not move at all: the game does not take inputs written to an empty machine this way. Set `drive machines = false` and tell me. |
| **Steer left** | The hinge angle goes **up** (left is +). | Same as above. |
| **Tip body** | The body goes up. | Drive the hauler yourself and tip it. In the lab, note the line that turns red when the body moves, for example `+08`. Set `hauler tip input` to that, or set `hauler tip reversed = true` if the body went down. |

**A dozer's blade** (needed before it can regrade). None of its inputs except the tracks are known. `dozer blade input` defaults to `+08`, the large loader's lift, which is only a guess for the dozer.

1. Select the dozer and open **Controls lab**. It shows all 57 of the machine's control inputs, live.
2. Get in, press **Start over**, then raise and lower the blade a few times with the game's own keys. Touch nothing else. Note the line that turned red, for example `+08`.
3. If that line is not `+08`, set `dozer blade input` to it in `mod_configs\fleet_board.ini` and restart the game.
4. Get out, keep 10 m clear, and press **Blade up**, then **Blade down**. Watch the blade.
   - The log says which input the board moved.
   - If the game lists the blade as a part of its own, the log also gives its height before and after, and says whether it went the right way.
   - If **Blade up** lowers it, set `dozer blade reversed = true`.
5. When the blade goes up on **Blade up** and down on **Blade down**, press **The blade works**. The board remembers that input with the plan; regrading may now start.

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

**Not checked:**

- That the game obeys inputs written to a machine nobody sits in. The lab's **Creep** test shows this.
- Which input tips the body.
- Where a hauler keeps its load.
- **Regrading:**
  - which input moves a dozer's blade, and which way;
  - whether the game lists the blade as a `<dozer>_blade` part with a height. If it does not, the board counts the blade's height from how long it holds the input, at **Blade speed** (Settings, 0.3 m/s);
  - that the blade cuts and carries earth as the simulator's simple model does;
  - that a survey of the ground notices a few centimetres of change. It does now for 4 samples that changed by 4 cm or more; before, it needed 25 cm.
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
