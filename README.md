# Fleet Board

A live map of your Dirt Town site in your web browser. You can:

- **send a machine** to any point, any place you made, or the sell site,
- tell a loader **"dig here"**,
- set a **load spot** and a **dump spot**, or a **fill site** to spread the loads over an area,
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

The supported Dirt Town builds are `5c25db8fe242`, `3c3449b46d64` and `25c710534b58`. The list in `mod/mod.toml` must match the builds in `src/builds.h`.

### Multiplayer performance

The host runs the fleet and plans its routes. Guests can join without installing Fleet Board. To update the board everyone uses, update the host's DLL and web page together while the game is closed.

If the game slows down around a busy dig face, compare the same camera view with the board visible and then minimized. The hidden page skips terrain downloads and map drawing. If the slowdown persists, check the game's `dirttown.log`. Compare `fps` in the `tick cost` lines with `all_ms`, `grains_ms` and `scene_ms` in the following `gpu cost` lines. A guest's log measures that guest's rendering and simulation. Use the host's log to check the host.

With Python 3, run `python3 tools/game_perf.py dirttown.log` on a local copy of the log. Pass two log files to compare runs. The table shows medians of reporting intervals, so a short stall can disappear in the average. Use the same site, workload and camera view for both runs.

## Use

### The side panel

- **Fleet, Jobs, Places & Roads** (1, 2, 3) are its lists. The card of what you select opens under the list, and its buttons stay at the card's bottom edge while the card scrolls.
- **Find** (/): type part of a name. Fleet finds a machine, its kind or its job. Places & Roads finds a place or a road. Esc empties the field. Fleet shows the field by itself above 8 machines, Places & Roads above 8 places and roads.
- **Up and down arrows** walk the rows of the list, and Enter opens one. From the find field, the down arrow goes into the list.
- **Fleet:** machines that need you come first, then the ones working, with what each does or waits for. A machine that is only ready takes one line.
- **Jobs:** under the jobs, **Road works** and **Rolling roads** are folded to one line each until there is a job of that kind. Click the line to open it.
- **Settings** (4) has its own find field (/): type a word, such as *lane* or *tip*, and only the settings with it stay.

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

### A modded wheel loader

A mod's wheel loader can be a job's loader like the game's own (made for the Volvo L350H, on game build 8bc760ee0dcf). Pin a bucket on it first, then choose it as the job's loader and press **Start**. Stand clear: the first time it checks its arm, bucket, steering and drive. The job's buckets per truck are set to fit its bigger bucket (2 become 1 for the Volvo); change the number if you like. A loader it cannot work says why. Tracked loaders and skid steers are not worked yet. It has not been seen digging in the game yet.

### An excavator loads the trucks

A mod excavator (built from parts, such as the DRM EX-55 or the Long Reach Excavator) can be a job's loader, as a wheel loader can. Steady Loader works it: it digs in front of where it stands (it never drives), lifts, swings to the truck at the load spot beside it and empties the bucket over the middle of the body.

1. Right-click the excavator (or select it) and press **Load trucks with it**. The board makes a job with the dig place in front of it and a load spot beside it, the truck's front pointing away from the dig. (Or choose it in any job's **Setup → Loader**, or use **Dig here** with it.)
2. Add a **Dump spot** and trucks, as for any job.
3. Press **Set up, then start**. The first time, the board sets the excavator up before the job starts. Steady Loader moves each control a little to learn which one moves the boom, the stick, the bucket and the swing, and how far the arm reaches. This takes about a minute. The job card shows how far it has got, then the job starts by itself. The board moves the dig place and the load spot into the arm's reach if they are outside it.
   - The excavator must stand on flat ground (the board refuses a slope over 12°).
   - Nobody may sit in it. The setup does not begin while anyone stands within 15 m, and stops if someone comes closer. The card names who is too close.
   - **Don't start** (or **Cancel the setup**, Stop, or STOP ALL) takes the setup back. Steady Loader lets go of the levers, and the job stays stopped.
   - If the setup fails, the card says why, and **Try the setup again** (or Start) runs it again. A setup that doesn't begin within 10 minutes is given up.
   - **Set up this excavator now** on the job card runs the setup without starting the job.
4. The setup is kept for that excavator with the plan. Later starts begin at once. The controls lab still has **Set it up again** and **Forget it**.

The pickers list every excavator on the site. One that can't load says why, for example the game's own excavator: Steady Loader can't read its arm. Nothing of this has been tried in the game yet: see `steady-loader/README.md`.

### Dig out an ore site

Instead of one dig point, give the loader a whole area to dig out.

1. **Ore site** (A): pick the loader if there is more than one, then press and drag a rectangle over the ore, or click round it corner by corner and double-click (or press Enter) to finish. The board makes the loader's job if it has none.
2. The board lays dig points over the area, 6 m apart, in rows across the way the loader faces. It starts with the row at the edge nearest the loader and works each row from one end to the other, then the next row back the other way. Steady Loader is given one point at a time, as if you had pressed **Dig here** there.
3. A point is done when the ground over it has come down 1.5 m since it was started (or down to the **Cut to** height, if you set one), as the map reads it from the game. Where the ground isn't read, or doesn't come down, a point is done after 8 truckloads from it. The board then moves on to the next one.
4. The load spot keeps its place next to the dig point. It moves with the dig only once the loader has gone more than 12 m, so the trucks aren't sent somewhere new every few metres. A truck already driving to it is sent to the new spot, but not while it is on a one-lane road.
5. Add a dump spot and trucks, and press **Start**, as for any job. When the last point is dug, the job stops.

The map shows the area, the point being dug (outlined) and the points that are done (filled in). The site's card in **Places** lets you change the spacing, the depth, the cut-to height, the number of truckloads, and the way it is dug (**Turn 90°**). **Next point** skips a point that can't be dug. **Start over** digs it all again. The **Dug by** list moves the site to another job or loader. To change the outline, draw the site again.

Ore sites are saved in `plan.json` with how far they have got. Plans saved before ore sites still load.

### Fill sites: spread the loads over an area

A dump spot puts every load on the same heap. A **fill site** (I) spreads them over an area instead:

- **Mark it:** press and drag a box, or click its corners one by one and double-click the last (Enter also finishes, Esc takes back a corner). In a job's **Dump spot** step, press **Mark a fill site**, or pick a fill site that is there.
- The board lays **tip spots** over the area, 10 m apart (*Apart* on its card, 4 to 40 m). Each truck gets the next free spot. It backs up to the spot facing the arrow, which points towards the job's load spot, so the load goes out behind it. Drag the round handle to turn the arrow yourself, or press *Auto* to go back to the load spot.
- **Order:** the far side first, so no truck drives over a fresh heap. Where the ground is surveyed, the lowest ground goes first.
- **Fill to** a height: a spot takes loads until the surveyed ground there is up to that height. It takes another load only after the survey has seen the last one. Leave it empty for one load on each spot.
- **On the map:** the next spot is green, spots with a load are brown, spots a truck is going to or tipping at are blue, and spots it could not reach (twice) are grey. When the site is selected, the truck outline shows where the next truck will stand.
- **Several trucks at once:** two trucks only tip at the same site when their spots are at least 25 m apart (2.5 times the spacing if that is more). The next truck waits its turn otherwise.
- **Full:** when every spot has had its load, or is up to the height, a loaded truck waits and the log says so. Mark more area, set a higher target, or press **Start over** on the card. The plan file keeps which spots have had a load.
- **Keep it clear of the end of a one-lane road.** Trucks wait for their spot on the site itself. On ground that has not been surveyed, a truck coming off the road can get stuck behind one that waits to go onto it.
- Moving the site moves its spots with it. Changing the area, the spacing or the way trucks face lays the spots again. Spots that already had a load keep it.

### Roads

There is one kind of road. The ones you staked in the game with grade sticks and the ones you draw on the map look the same, are in the same list, and are used in the same way. You don't have to draw anything: trucks find their own way along the roads that are there, and cross the gaps between them (the lighter stretches on the map).

- **Draw a road** (R): click along it, then double-click or press Enter to finish. Start or end on another road, anywhere along it, to join the two. To choose the way across a gap yourself, draw a road over it.
- **Record a road** by driving it: right-click a machine and choose "Record a road as it drives".
- **One lane or two:** every road is driven both ways. On a **one-lane** road trucks take turns: those coming the other way wait 12 m before the end that is in use. On a **two-lane** road they keep right and pass each other. Choose it under **Lanes** on the road's card, press O with the road selected, or right-click the road. While you draw a road, the hint shows both choices and O switches. Each change can be undone from its message (Ctrl+Z). There are no roads for one direction only.
- **Part of a road:** right-click a one-lane road and choose **Passing place here**: the road is two lanes for 36 m there, and the map shows it. Or split the road and give one part two lanes.
- **Change a road:** drag the points of a road you drew. A road staked in the game can be set to **Auto** (the board reads the ground: two lanes where two trucks have room to pass, one lane elsewhere), one lane or two lanes here, but to move it, move its grade sticks in the game. Copying it to the board (**Make editable**) keeps its lanes as one setting for the whole road: passing places the board had found are not copied.
- **Delete a road:** press **Delete** on its card, or right-click it. This works for the roads the board makes by itself from grade sticks too: trucks stop using it, and the sticks stay in the game. It stays deleted after a restart. To have it back, open **Deleted roads** at the end of the Roads list and click it. The board knows such a road by its oldest stick: pull that one up, and what is left of the row counts as a new road.

### Your own way: ways in and out, waypoints, a job's whole route, exact roads

Where the trucks' own way is not what you want, draw it:

- **Way in to a place** (E, with a load, dump or park place selected; or right-click the place): click where trucks start on it and along it; it ends on the place's mark by itself (Enter or double-click). Trucks find their own way to its start, then drive it as drawn. **B** switches between driving it forwards and **backing** along it: the line is then the one the back of the truck takes, as into a feeder or over an edge, and it is used instead of the board's own way of backing in. The place turns to face the way its last stretch comes in.
- **Way out** (X): the same, from the mark on, for leaving the place.
- **Waypoints** (W): points a job's trucks pass in order, on the way to the load or to the dump. Put them on the map (drag to set the way trucks face there, or just click), then add them to the job's "To the load via" / "To the dump via". A new way found half way (stuck, the ground changed) goes on from the next one.
- **A job's whole route**: open the job's card in **Jobs**, then **Route**. **Draw the route** for *To the dump* (loaded) and *Back to the load* (empty), or tick **same way both ways** to use one line for both. Click by the place it leaves, along the way, and double-click or press Enter by the place it goes to (Backspace takes the last point back, Esc cancels). Its ends snap to the places' ways out and in when you click near them. The job's trucks then drive the line as drawn, and from near its end into the place as they always do (along the place's way in, or backing in to a tip). A drawn route is **one lane** (trucks wait at its ends for the one coming the other way, as on any one-lane road) unless you tick **two lanes**: then each way keeps right of the line and they pass on it. The card warns where the line crosses steep, soft or impassable ground. A truck that cannot keep to the route (impassable ground on it, stuck on it, held up on it a long time) takes the planner's way for the rest of that trip, and the log says why. The same buttons draw the places' **ways in and out** for the job. The routes show on the map in the job's colour with arrows: the selected job's is drawn bold with its points (drag them; right-click one to delete it or add one after it), the others are faint (map layer **Job routes**). A drawn route takes the place of that leg's waypoints. Over the API: `job.set {"id": 1, "route": {"toDump": [[x, z], ...], "toLoad": [...] or null, "both": false, "twoLane": false}}` (the keys given are set, the rest kept; `"route": null` clears it).
- **Exact line**: tick it on a drawn road's card (or right-click it). Trucks drive it exactly as drawn: no keeping right, no wandering, no moving over for ruts. It is always one lane.

Drag the points of a way to change it, right-click a point to delete it or add one after it. Each line is checked against a hauler's tightest turn and the ground while you draw it: a bend too tight is refused, saying where and by how much; the card shows other warnings (water, a drop, little room beside it). A truck that turns wider than a hauler is stopped with the same reason rather than driven off the line.

Each place can be dragged to move it, and turned by its round handle (Shift snaps to 15° steps). Right-click the map for more. Press **?** for the keys.

### Grade a road with a dozer

In the **Jobs** tab, under **Road works** (click the line to open it):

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

### Clear trees off a road with a dozer

Road works lists each road's condition, plus warnings read from the survey:
- **🌲 N:** trees standing on the road.
- **wet N m:** water or soft wet ground on it. That needs fill brought in, since a dozer can't build it up on its own.

**+ Clear trees** sets a dozer on the road with the most trees:
- It drives through each stand of trees along the road with its blade down, from 8 m before the stand to 4 m past it.
- Once it has been over them all, it reads the survey again and goes back over anything still standing, up to twice more. Anything left after that is reported.

### Feed a loader's dig face with a dozer

**+ Feed a dig face** (Road works) keeps a loader supplied:
- The dozer starts on the far side of the pile, a set distance back (**From … m back**, default 25 m). It pushes material towards the dig face with its blade down, and stops 11 m short of the face, so it never enters the loader's room. Then it lifts the blade, turns round, goes back, and does the next lane over, round and round.
- With the ground known, it waits while the pile at the face already stands 1.5 m or more over the loader's ground (**Settings → feedBelow**), and starts again when the loader has dug it down.

### Roll a road

A roller drives a road slowly, forward one pass and backwards the next (it never turns round), in strips across the road that overlap a little, until every strip has had its passes. The game's own roller is the **compactor**: the board knows it as a roller. Any other machine the board drives can be marked as one (right-click it: "Count it as a roller").

1. Right-click the roller and choose **Roll a road with it**, or press **Roll this road** on a road's card.
2. In the **Jobs** tab, under **Road works**, **Rolling roads**: pick the road, and if you want only part of it, the stretch (metres along it). Set the passes, the speed (4 km/h), and the width if it is not the usual (4.5 m for one lane, 8 m for two).
3. Press **Roll**. The roller drives to the nearer end and works along the road a piece at a time (40 m). The map shows each piece, paler until it has had all its passes, and green when it has.

Trucks still use the road. While the roller works on a piece, trucks wait short of it; on a one-lane road the roller holds the road as a truck would. At the end of each pass, if a truck is waiting, the roller pulls aside off the road's edge and lets the trucks by. So a truck waits for one pass at most. After 60 s aside (Settings, Rollers) it takes its piece back as soon as no truck is on it. Where there is no room beside the road (a cutting), trucks wait until each piece is done. The roller stops for people and machines like anything else the board drives.

- **Drum width:** not known for the game's compactor. 2 m is a cautious guess, so strips overlap more rather than leave gaps. Set it on the job once you have measured it.
- **Vibration:** the compactor's vibration input is not known, so the board writes nothing for it. Find it in the controls lab (sit in the compactor, switch vibration on and off, see which line turns red), then pick that line under Settings, Rollers. The job's **Vibration** box then sets it during passes.
- "Done" means every strip has had its passes. The game's compaction is not read.
- It is a road works job, as grading is (src/board_roll.cpp on the hooks of src/board_works.cpp): its strips are laid out as the dozer's passes are, STOP ALL, **Stop**, sending the roller elsewhere or loading a plan end it, and the plan keeps it. Unlike the dozer, it never turns round: it backs up along every other pass.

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
- **People:** machines on jobs keep 12 m from a person ahead, and do not move at all while someone stands within 4 m of them. Someone who has stood still on a truck's way for a few seconds is driven round, 5 m clear. A truck that waits for someone says who and how far: "waiting: a person (walker_2) 6 m ahead". The person's card lists the trucks that wait for them.
  - "Ahead" is anyone within 4.3 m of the route, so a truck stops 12 m short rather than driving up beside someone and freezing there.
  - Someone walking towards or across the route counts where they will be over the next 4 s as well as where they are: the truck slows early and stops well short.
  - Once stopped for a person it does not creep up to them. It waits until they are clear of the route, or walking away and more than 4 m off, and then a moment longer.
  - It also waits while someone walks about within 6.5 m of the truck, unless they are walking away from it.
- **Players in machines:** in multiplayer, a player who gets into a machine leaves their figure standing where they got in. On the host's game the board does not count that figure while the player drives, unless it moves. A figure the game says has left the site is not counted either.
- **A figure that never moves:** if someone has not moved at all for a minute, the truck's line and the person's card say "not moved for 1 min". It may be a figure the game left behind. On the host's board, that person's card has **Ignore for 2 minutes**, but only if you are sure nobody stands there. The trucks then pass it by. If it moves even a little, they keep away from it again at once. People who walk about, or who moved in the last minute, can't be ignored.
- **Multiplayer:** only the host's game drives machines, and only machines its game simulates. A guest's own board just watches. To manage the site together, guests open the host's board (see below).
  Machines other players drive reach the host late, in steps, or not at all, so the board keeps more room from them
  and, while one moves, also from where it is heading. If news of a moving one stops, the board keeps clear of where
  it may have got to for 8 s; after that it counts it as standing where it was last seen, and trucks go round it. A
  sudden leap is logged and is not taken for speed. A machine that leaves the site holds nobody up after a second.
  A truck held up by one says so on its card, with how long it has waited and how long there has been no news.

### Several people on one board

Anyone who can open the board's page is a person on it: a page asks for a name once (kept in that browser), and the button at the top shows who is here. Everything shows live on every page, and the log says who did what: *Ana moved Dump 2*, *STOP: every job stopped … (Bea)*.

- **The host** is the browser on the game's own computer (`127.0.0.1`). It always manages.
- **Others** watch or manage, as the host sets it in **Settings → People**: *Others can: watch / manage*, and per person if you like. Watchers see everything but change nothing: the board itself refuses their changes, whatever their page does.
- **Join PIN** (optional, in the same place): other devices then see nothing until they type it. Five wrong tries in a row wait half a minute.
- **STOP ALL** works for everyone who can see the board, watchers too, unless the host sets *STOP ALL works for: managers only*.
- **Two people editing the same thing:** each change is checked against the version the editor saw. If someone else changed that place, road or job in between, the later edit is refused with a message (*Ana changed Dump 2 while you were at it: your change was not made*), and the page shows Ana's version. A place you are dragging stays in your hand while others change things; the others see *Ana · moving Dump 2* in People.
- **Guests in a multiplayer game:** a guest's own mod only watches; nothing is sent over the game's network. To manage, the host sets `allow other devices = true` in `mod_configs\fleet_board.ini` and restarts the game; **Settings → People** on the host's board then shows the address to share, such as `http://192.168.1.20:8787/`. The guest opens it in a browser. That works on the same home network, or across the internet over a VPN such as Tailscale or ZeroTier. Use the IP address, not a computer name: the board answers only to addresses. The first time, Windows may ask whether to let the game through its firewall: allow it on private networks.
- Who may do what is kept in `mods\fleet_board\team.json`, beside the plan. Loading a plan does not change it.

### The haul line: every truck between load and tip

Under the top bar of the board page there is a line for each running haul job: the load place on the left, the tip on the right. Each truck sits on it by how far along its trip it is. A loaded truck is filled in and moves right; an empty one is outlined and moves left. A pause badge means it is waiting (point at it to read why), red with `!` means it is stuck. The ends show who is being loaded and how many are in line, and who is tipping and the dumps per hour. One-lane stretches are marked on the line. Click a truck to find it on the map.

<http://127.0.0.1:8787/?strip=1> shows the line on its own, dark, sized for a small window.

### The haul line over the game (Windows)

The game can't draw the line itself, so a helper lays it over the top of the Dirt Town window, always on top. The two files are in the repo's `tools\` folder (`build.bat` doesn't copy them anywhere).

1. Start the game (windowed or borderless: nothing shows over exclusive full screen) and load a site.
2. Double-click `tools\strip-overlay.bat`. It opens the line in a Chrome (or Edge) window of its own, without borders, centred along the top of the game's picture, and keeps it there when the game window moves. It hides while the game is minimised and closes when the game closes. Your own board tab is not touched.
3. While it runs: **Ctrl+Alt+T** click-through on or off (clicks go to the game), **Ctrl+Alt+H** hide or show, **Ctrl+Alt+Q** close. Closing its console window closes it too.

Options go after the name, for example `strip-overlay.bat -ClickThrough -Opacity 0.7 -Width 900 -Top 40`. `-Width`/`-Height` are page pixels (1080 x 70 by default, scaled for the screen), `-Top` moves it down, `-Opacity` is 0.2 to 1 (0.85 by default), `-Browser` gives the path to `chrome.exe` or `msedge.exe`.

### Digging ore with a wheel loader

- **Ore first** (Settings → Digging, on by default). Where the map knows what the ground is made of, an ore site skips points with no ore on top and is done with a point once its ore is gone, and a grade is never cut below the bottom of the ore. The job card says what the loader is digging ("digging ironstone (1.5 m of it)"). The board never moves a plain job's dig place by itself, except forward along its own line as the face is dug back. When the dig place is on dirt, the card says where the nearest ore within 25 m is. When Steady Loader reports there is nothing to dig, the card asks you to move the dig place and the loader waits.
- **The dig place follows the face.** As the loader digs the face back, the dig place moves along its own line, never sideways: once the pile's foot has been more than 3 m further along for three digs in a row, it moves to 1 m short of the face and the loader goes on without stopping. It moves at most 8 m in all from where you put it, and it stays put on poor ground, where the ore ends, or where the load spot would be more than 8 m further away. After 8 m, move the dig place (and perhaps the load spot) yourself. The log says `moves Dig 1 N m along its line to the face`.
- **Fuller buckets.** On a bed of ore the loader keeps pushing while the bucket fills, up to 92% or 9 m, and cuts a little deeper next time if a long push still came up short. A bucket under 85% gets another bite in the same lane (up to 4). A pile that keeps giving light buckets is reported as "the bucket comes up empty: move the dig place".
- **The load place moves to level ground.** Steady Loader won't load a truck that leans more than 9°. A truck refused for its lean first moves on to a flatter stand nearby. If there is none, the board moves the load place itself, up to 40 m, behind the dig face and no further from it, and sends the trucks there. The log says `moves Load 1 N m to level ground (truck leaned N°)`. It also moves it before the next truck arrives when a fresh map shows the stand has become too steep.

### Trucks at busy places and at the tip

- A truck waiting its turn at a load or dump place stands clear of the way out of that place, and backs up out of it if needed, so the truck leaving is never stuck behind it. Where the place is at the end of a one-lane road, the next truck can wait at a stand beside the place instead of out on the lane. The loaded truck leaving always goes first.
- Trucks wait their turn near the place, not hundreds of metres back, and they don't back out into a waiting truck.
- **Waiting spots: you say where they wait.** Select a load or dump place and press **Set** beside **Waiting spot** on its card (or right-click the place → **Set waiting spot…**). Press on the map where the truck's front should stop and drag the way it should face. The map shows the spot as a dashed truck outline labelled **wait**, with a dotted line to its place. A truck whose turn it is not yet drives there and waits; when the place is free it drives on from the spot. **Add another** gives more, up to twelve (the first free one is filled first, one truck each; the truck that has stood at a spot longest is next at the place); with every spot taken, the next truck waits on the road as before. A truck that cannot make the last metres to its spot (a bank, a heap) waits where it stands, which counts as at the spot. The place's card lists **Whose turn**: who is there and who comes next. **Move** puts a spot somewhere else, **Clear** removes it. Put a spot beside the way in, short of the place, so trucks drive on forwards from it. A spot on another place's mark, in a loader's working ground, on a fill site or in a keep-out zone is not used, and the card says why. A spot at the far end of a long one-lane road holds trucks there until the place is free, so the loader waits while each one drives up: use it where that is what you want (for example to keep trucks off the dump spot).
- Backing in to tip is planned over the flattest ground near the mark.
- Trucks the board can't weigh tip for longer: 8 s at full raise (was 4), two shakes and a second raise (about 15 s more). Trucks it can weigh still tip until the weight says empty.
- Loaded trucks go faster on haul roads: they take bends and sloped or rough ground faster than before.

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
| allow other devices | false | `true`: a phone, a tablet or another player on your network can open `http://<PC's IP>:<port>/` (Settings → People shows the address). Off, the board listens on this computer only |
| drive machines | true | `false`: watch only |
| hauler tip input | +08 | the control input that tips a hauler's body (see above) |
| hauler tip reversed | false | |
| dozer blade input | +08 | the control input that moves a dozer's blade (not checked in the game yet: see above) |
| dozer blade reversed | false | |
| hauler load | none | offset of a hauler's load in kg, if you find it; until then the board counts buckets |
| mod truck load | true | weigh a mod's dump truck by the game's own figure for its body (believed once it has been seen to change); false: tipped by time and loaded by the bucket |

The page's own settings (speeds, gaps, tipping, keep-right) are in its **Settings** tab. Places, roads, jobs and those settings are saved in `mods\fleet_board\plan.json`. Use **Save a copy** / **Load a plan** there to keep one plan per site.

## The log file

`mods\fleet_board\fleet_board.log` is the mod's own log: one file, holding the last two hours and no more. Open it in any
text editor to look back at what happened.

- Lines with no mark are what the board said (the same lines as in the page's Log tab and `mods\modloader.log`).
- `>` is a command the board was given, and by whom.
- `?` is a machine asking for a route: from where, facing which way, to where.
- `=` is a truck being sent to another load point of its job, and how many trucks were there.
- `!` is why a truck's route changed under it: the ground ahead (how far, and where), the roads, or a keep-out zone.
- `.` is written every five seconds for each machine the board drives: where it is, its heading and speed, what it is doing
  and why, how far along its route it is, its waiting spot, and whether it has the turn.

Each line starts with the time on your clock; `t` is the site's own clock, as in the page's state.

## How the trucks are driven

- **Routes:** routes follow your roads, staked and drawn alike, shortest first, and cross the gaps between them. A truck that would arrive facing the wrong way makes a turn-round on the way in. Trucks keep right by 2.2 m on two-lane roads and on open ground.
- **Taking the other road:** where two roads lead to the same place, a truck's way keeps off a one-lane road that another truck will be on the other way when it gets there, if the other road costs less than the wait (Settings: *Take the other road*; 1 counts the wait as it is, more takes a longer way round rather than wait, 0 always takes the shortest road). With two one-lane roads between a pit and a dump the full trucks end up going one way round and the empty ones the other. It only chooses between roads: it is never a reason to drive over open ground, and a truck that gets to the road first still goes first. The log says when a truck does it.
- **Varying the line:** on every trip a truck drives up to 0.6 m (Settings: *Vary the line by*; 0 turns it off) to one side of its usual line, a different amount each trip, so that in soft ground the wheels don't all wear the same two ruts. It does so only where the ground has room for the truck and 0.6 m more and is about as level as under the usual line: within its lane on two-lane roads (never closer to oncoming traffic than 0.3 m from the road's line), on open ground and in yards, and on one-lane roads only where they are wide enough for any of those lines. It never does on a narrow one-lane road, near machines standing about, in the first metres of a trip, or in the last 25 m into a load or dump spot, and it moves over at most 6 cm a metre. Only routes made over the surveyed ground wander (not the simple routes used when the map is not known). Whether the game's ground actually ruts under wheels is not known yet: Fleet Board only reads the ground, and it has never been measured. In the simulator, with a made-up wear model (2 mm per tyre per pass, twice that loaded), two trucks for 40 minutes left ruts 0.28 m deep with it instead of 0.49 m without.
- **One-lane roads:** a one-lane road is split into sections. Trucks going one way hold a section; trucks the other way wait before it, and after 45 s the other way gets its turn. Two sections with less than 26 m between them are taken together, so nobody gets stuck between them. A passing place shorter than that has no room to wait in clear of both ends.
- **Passing places:** on a road whose lanes are left to the board (*auto*), a stretch with level, dry ground for two trucks side by side (8 m across, cross-fall up to 12%) and at least 26 m long is two lanes. The room may all lie on one side of the road (a lay-by): the board moves the road's line over, up to 4 m, so that one truck stands in the lay-by and the other goes by on the road. A one-lane section longer than 250 m with no passing place gets a proposal on the road's card and in the log: where, near its middle, the ground beside the road is nearest the road's level, and how long the two parts would be. Level 30 m of ground 4.5 m to one side there (a grading job) and the board finds it. Or mark it yourself: right-click a waypoint and choose *A passing place*, or press *Mark a passing place there* on the road's card. The road is two lanes for 36 m there, whatever the ground looks like, also on roads set to one lane.
  - The first and last metres of a one-lane road count as part of it, even where a route joins it a little way along and drives them as open ground.
  - Where the ground is not surveyed, a truck takes a road that joins both ends unless it is much the longer way, rather than drive straight across. A route over open ground that still runs along or over a one-lane road holds that road for those metres, like any truck on it. Such a truck still goes round one that stands in its way, but never on or into the one-lane road.
  - Trucks for the same end of a one-lane road line up one behind the other, a truck's length and the gap apart, rather than arrive side by side.
  - A truck that has just come off a one-lane road keeps it until it is past the trucks waiting to go on at that end. If one of them stands in its way, it goes round it after 3 s, and the waiting truck stays where it is.
  - A truck that leaves a load or dump spot and stops to wait a little way off, for a one-lane road or anything else, gives the spot up straight away.
  - Between two one-lane stretches, no more trucks go on than fit in the passing place where they really wait.
  - A truck that waits its turn at a load or dump spot past a one-lane road waits before the road, out of the way of trucks coming off it. If it is in the way all the same, the truck coming off goes round it after 3 s, and the waiting truck stays where it is.
  - Only trucks going in at an end of a one-lane road line up there. A route that joins it in the middle, going round a truck say, does not.
- **Load and dump spots:** only one truck at a time turns in at a spot. The others queue 28 m short. A truck leaving keeps the spot until it is 30 m clear.
- **Things that stand in the way:** routes keep clear of machines that stand still (parked, broken down, or yours), of plant such as feeders and crushers, of people who have stood still for a few seconds, and of the patch of ground a machine keeps working on (a loader digging beside the road). A machine counts with its whole body, nose to tail, and routes keep about 4 m from its middle line. People and plant get 5 m. Trees are kept clear of from the ground survey, as before.
  - While it drives, a truck looks up to 80 m along its route twice a second. When something has stood on it for 3 s or more, the truck works out a way round from a little further on and keeps driving meanwhile. It takes the new way only if that is clear and not much longer: up to 50 m more, or 40% of what is left, and never more than 150 m.
  - On a road it goes round on the ground beside the road. Where there is no room beside it (a cutting, a narrow ramp), it keeps its route, stops behind it, and its line says "no room to go round it".
  - Trucks the board drives are never planned round. They move off by themselves: queued at a spot, waiting for a one-lane road, or stopped for something else. A truck that has stopped behind a machine nobody drives, and that stood there before the truck came, goes round it after 3 s instead of 8.
- **Trucks near each other:** trucks keep 8 m to anything ahead. Where two routes cross, the truck that gets there later gives way. Two trucks that each wait for the other are sorted out by name.
- **Stuck:** the survey does not show everything: a stump, a bank, a rut, mud, a wet climb the wheels spin on. A truck counts as stuck when it pushes hard and does not move for 4 s, or makes no headway along its way for 10 s of trying (rocking to and fro, or rolling back, is no headway). Then, in order:
  1. it stops pushing;
  2. it backs up the track it has just driven, 8 m (12 m the second time). It never backs towards a person or machine: it waits up to 8 s for them, then looks for a way from where it stands;
  3. the spot goes on the board's list of **bad ground**, shown on the map as a red dashed ring. Every truck's routes keep clear of it, and it asks for another way;
  4. stuck again on the same leg: the careful way, planned as if loaded (gentle climbs, firm ground), with a wider berth round every bad spot;
  5. the fourth time it stands braked, its card says where it got stuck (a red mark on the map), and it tries again after 30 s, then 1, 2, 4 and 8 minutes.

  Bad ground is forgotten after 30 minutes (an hour if trucks got stuck there twice), or as soon as a new survey shows the ground there changed. `{"op":"stuck.clear"}` clears it all, `{"op":"stuck.clear","id":N}` one spot.
- **No headway behind a machine:** a truck held up by another machine for 45 s (60 s for the first in name order) without getting 5 m on goes round it. Waiting for a turn at a spot, for a one-lane road or for its own loader does not count.
- **Things that move:** a truck looks at where moving machines will be over the next few seconds, not only where they are now.
  - A truck the board drives is predicted along its own route at the speed it is going.
  - Any other machine is predicted straight on, turning as it turns now. That covers a loader backing up or swinging round.
  - The truck slows in good time to arrive after the other machine has gone. If it will be well past the crossing before the machine gets there (1.5 s to spare, 2.5 s for machines the board does not drive), it keeps going.
  - Machines the board does not drive (players, or a machine you sit in) get more room while they move and for 10 s after they stop: 12 m ahead instead of 8 m, and 3.8 m to the side instead of 3 m.
  - Trucks meeting head-on keep right and pass: two-lane roads have a lane each way, and routes over open ground keep right away from their ends. A truck coming down the same line is stopped for well short. If two board trucks both end up waiting, the rule above sorts them out by name.
- **Tight places:** where there is no room to loop round (a dead-end cutting, a narrow bench, a load bay with its wall ahead, the end of a road), a truck turns in several goes: forward on full lock, back on the other lock, and again, as few times as the room allows, keeping its whole body off walls, drops and trees. It stops at each change of direction, and if it ends a go well off the plan, or its body gets close to a wall or a drop, it stops and works out the rest again from where it stands. After 6 of those, or 4 minutes of turning, it gives up and its card says "can't turn round here"; like any blocked truck it tries again 30 s later. Machines that turn on their tracks don't need this. Where backing out along the road is shorter, it does that instead.
- **Steering:** the board steers like an articulated machine (pure pursuit through the hinge) and slows for bends and stops.
- **Rough roads:** the board reads potholes, ruts, bumps and sharp changes of grade from the surveyed heights under both wheel tracks: how sharply the ground bends over a tyre's length and over the wheelbase.
  - A truck slows down before a rough spot and stays slow until its back wheels are over it. A loaded truck slows down more than an empty one, so it doesn't spill or stall.
  - If there is room beside a pothole or rut, the truck's line moves up to 1.2 m so the wheels straddle it or pass it. On a two-lane road the line stays in the truck's own lane; elsewhere it can use a verge that carries the truck.
  - Routes count a rough stretch as the time it costs to drive it slowly. If a smooth road isn't much longer, a loaded truck takes it.
  - The survey samples every metre, so holes smaller than about 1.5 m don't show. A road-condition survey can add what it finds through `RoadBend` in `src/nav.h`.

## Steady Loader

The board tells Steady Loader where to dig, where the trucks stand, and which truck is ready. Steady Loader says when a truck is full. `steady_loader_link\board_link.h` holds that side of the link, and the comment at its top shows the few lines Steady Loader needs.

Without the board, Steady Loader runs as before.

**Without Steady Loader, nothing drives the loader.** The job says that Steady Loader isn't answering. The haulers still drive: each one stops at the load spot and waits. Load it yourself, then press **Loaded, go tip** on its card or its chip in the job. It drives to the dump spot, tips and comes back.

**Honk to send it off.** Sitting in the machine you load with (an excavator, the wheel loader, a mod's shovel: anything but a hauler), honk its horn or press **H** once the truck is loaded. The job truck waiting at the load place nearest you, within 40 m, goes to tip, just as **Loaded, go tip** does. One truck a honk; honks within 3 s of the last are ignored. The log says *honk: hauler_2 loaded, goes to tip* (or *honk: no truck waiting near you*) and the page shows it. The horn is read from a mod's machine whose controls include one named horn; the game's own machines go by the key only. The key is the mod's **honk key** setting (`none` turns the key off); *Honk sends the truck off* in the board's settings (under *When you get in*) turns the whole thing off.

**Loaded, go tip** and **Send** are two different things: the first carries on with the job, the second takes the truck off the job and drives it wherever you point.

## What has been checked, and what has not

**Checked here (Linux, no game):**

- 59 simulator checks with 1 to 6 haulers on a one-lane road: no contacts and no deadlocks. With 3 trucks, 27 loads in 40 minutes.
- Long one-lane roads, an hour each in the simulator over surveyed ground, 2 to 4 haulers: 300 m drawn on the board, 600 m and 1 km of grade sticks, 1 km drawn, and 1 km with two passing bays. In every case no hauler stood still longer than 12 s and none touched another. Each hauler made at least 3 loads, and the 300 m road with 4 trucks made 26 loads an hour. With unsurveyed ground (600 m drawn, 4 trucks), trucks now come back from the dump by the road, taking their turn: 23 loads an hour, no hauler nose to nose with another.
- Getting stuck on what the survey does not show (`FLEET_ONLY=stuck`): a stump, a 6 m bank, a wet 30% ramp, mud, a truck wedged between two rocks, and a person behind a truck that wants to back out. Every truck gets there, pushes at a standstill for 4 s at most at a time, and does not get stuck a second time at a stump it has learned; the wedged one stands blocked and pushed for 64 s in half an hour (746 s before). Two trucks that only twitched in each other's way for 448 s (`FLEET_ONLY=twitch`) now get past within 67 s.
- Things standing in the way (`FLEET_ONLY=standing`), each one there from the start and put there while the truck drives: a broken-down hauler on a two-lane haul road, a dozer parked across a yard, a person standing on the road and a feeder at the roadside. The truck drives round each without stopping, losing 1 to 5 s on 55 s drives and keeping 2.3 m or more from a machine's body and 5 m from the person. Before, it lost 14 to 20 s behind the dozer and the feeder, waited without end behind the person and behind a hauler that broke down after it set off, and came within 0.6 m of the hauler. A hauler in a cutting with no room beside it: the truck waits behind it and says so. A loader working beside the way loses it 0 to 2 s.
- Rolling (`FLEET_ONLY=roller`), in the quarry while 3 haulers keep hauling over the same road: the two-lane Dump road (72 m, articulated roller, 2 passes) was done in 28 minutes, 20 of 20 strip passes, with 19 loads hauled meanwhile; the one-lane Narrow cut (143 m) in 53 minutes with 2 passes (24 of 24, 34 loads), and in 18 minutes with 1 pass and a front-wheel roller over known ground (12 of 12, 15 loads). No contacts (closest 1.0 m), never two trucks both ways in the cut, no truck stood longer than 125 s.
- Turning in tight places (`FLEET_ONLY=turns`). All ten machines reached the goal without crossing the walls in the simulator. In the 9 m cutting the dozer backed out 120 m to turn, taking 114 s in all. A blocked exit or an intervening road prevents that reverse.
- The page in Chromium, driven through dig here, dump spot, road drawing, dragging, jobs and STOP ALL.
- Two people at once in Chromium against the simulator, one on its own computer and one over the network address: each sees the other's changes within a second, the watcher's changes are refused by the board, STOP ALL works for the watcher, an edit made on an old view is refused with a message, and a place being dragged is not pulled away by someone else's change. The server's side of it (roles, PIN, refused commands, versions, who did what) has its own checks: `FLEET_ONLY=team ./build/tests`.
- Ore sites in the simulator: a job on a site goes on to the next point after its truckloads and when the ground (a changed survey) has come down, passes over points already down to the cut-to height, moves its load spot along, and its trucks keep hauling. The page's ore site tool (rectangle and corners), card, right-click menu and Undo were checked in Chromium.
- Fill sites in the simulator (`FLEET_ONLY=fill ./build/tests`): a job that tips over a fill site with 2 and 3 haulers, over surveyed and unsurveyed ground, 25 minutes each: 25 to 33 loads, every load on a spot of its own, no hauler stuck, and none touching another (closest 0.4 m over unsurveyed ground). A small site with 3 haulers fills every spot, and then the trucks wait. Also the commands, their checks, and saving and loading the plan.
- **Page smoke test** (`tools/page_smoke.js`): starts `build/fleet_sim` on an empty site, opens the page in a real browser and, with the mouse, draws a road, digs, places a dump spot, puts two haulers on the job and starts it. It then checks that both trucks move on the page, that STOP ALL stops the job, and that the page logged no console errors. Run it with `make build/fleet_sim && node tools/page_smoke.js`. It needs Node and Playwright, and uses Playwright's Chromium or else Chrome.
- **Soak test** (`FLEET_ONLY=soak ./build/tests`, not part of `make test`): a simulated hour on a mixed site. The ground is surveyed, hilly and has trees. Two jobs (3 and 4 haulers) share a two-lane staked trunk, with a 260 m one-lane staked road and a one-lane cutting. On the same site the player drives a truck of their own, an excavator is parked on a verge, and people walk about and across the roads. During the hour a road is switched between one and two lanes, a dump spot and a road point are dragged, a job is paused and resumed, and STOP ALL is pressed and the jobs started again. It reports loads per job per hour, the longest standstill, Blocked trucks, the closest truck-truck and truck-person approaches against the gaps under *Safety*, one-lane "both ways at once" moments and a timestamped list of the worst events. Knobs: `FLEET_SOAK_MIN` (minutes, default 60), `FLEET_SOAK_SEED` (default 1), `FLEET_SOAK_TOP`, `FLEET_SOAK_THREAD=1` (routes on their own thread, as in the game), `FLEET_SOAK_LOG=1`. An hour takes 2–3 minutes of CPU. The same seed does not always give the same run: the planner gives up a back-out search after 2 s of wall-clock time (`src/nav.cpp`), so a busy computer changes the routes. On this version it still fails, and the failures are known: jams at the dump spots and at the junction where the spurs meet the trunk, and a few trucks that drive on past someone walking within 4 m.
- The page's sending, the one road list and joining roads part-way along, with a real mouse in a browser, at widths from 375 to 1440 px. That was against a stand-in for the mod with real ground from your site, so it checks the page and not the driving.
- The game glue (`src/game.cpp`) run against a fake site laid out like build 5c25 (Windows itself could not run here):
  - it reads positions, headings, hinges, body angle and the loader's bucket;
  - it drives haulers through their control inputs;
  - it does the load hand-over through the Steady Loader link;
  - it tips and brings the trucks back;
  - in a multiplayer game (`tools/glue_test/ghost.sh`), a guest gets into a dozer and leaves their figure 7 m in front of a hauler. Before this fix the hauler waited the whole 57 s until the guest got out. Now it drives off within 4 s, and the figure counts again once the guest is out and walking.

**Measured in your game earlier:** the site and machine offsets, the control inputs (drive, steer, brake, park), and the loader's and hauler's frames.

- Road surface: potholes, ruts, a heap, washboard and side slope on synthetic ground are each found, and nothing is found on a smooth road (`FLEET_ONLY=roadcond`). Reading the full-resolution strips is checked only against a stand-in for the game's memory.

- Rough roads in the simulator (`FLEET_ONLY=rough`): a full truck runs over washboard, a hump, a field of holes, a dip and a step. Before this change it spilt 7 times (5.4 t) in 54 s. Now it spills nothing, worst jolt 3.6 m/s² against 11.7, in 72 s; the same trip on smooth ground takes 56 s. On a two-lane road with holes in its lane, the line moves 1 m and it loses 2 s, with no spills (before: 4 spills). With washboard on the shorter of two roads, a full truck now takes the smooth one, 12% longer. The simulator's jolt is the ground's bend times speed squared; a full truck spills above 4 m/s² and stalls above 9.

**Not checked:**

- The road strips read from the game's height field (`gSurface`, the offsets the map already uses). Whether ruts that trucks wear into Dirt Town's ground are deep enough, and whether the 5 cm threshold suits real roads.

- How hard a jolt the game's haulers take before they spill or stall. The limits here are guesses, so check them on a rough road.

- That the game obeys inputs written to a machine nobody sits in. The lab's **Creep** test shows this.
- Which input tips the body.
- Ore sites in the game: whether the survey's ground over a point comes down as Steady Loader digs there (by about the depth the site asks), and whether 6 m between points and 1.5 m down suit a large loader. Until that is seen, the truckloads decide.
- Where a hauler keeps its load.
- **Regrading:**
  - which input moves a dozer's blade, and which way;
  - whether the game lists the blade as a `<dozer>_blade` part with a height. If it does not, the board counts the blade's height from how long it holds the input, at **Blade speed** (Settings, 0.3 m/s);
  - that the blade cuts and carries earth as the simulator's simple model does;
  - that a survey of the ground notices a few centimetres of change. It does now for 4 samples that changed by 4 cm or more; before, it needed 25 cm.
- Rolling with the game's compactor: that it takes the board's inputs, backs up straight along its strip, and how wide its drum is. Its vibration input is not known.
- The MSVC build. It was compiled here with MinGW only. (The several-people code in `src/web.cpp` was not compiled for Windows at all here.)
- A guest of a real multiplayer game opening the host's board over the network, and the Windows firewall's question.
- Nothing is left to check about the map's direction: north is up (the game's -z) and east is +x, as the game's own mission texts name the ore and the pillars. *Settings → flip it* is there if it ever looks mirrored.

**Known limits:**

- There is one plan for every site.
- The mod is not made for the loader's hot reload. Restart the game after replacing the DLL.

## For developers (Linux)

```
make test                 # the simulator checks (make && ./build/tests quick: without the long haul runs)
./build/fleet_sim         # the board on a simulated quarry: http://127.0.0.1:8787/ (--trucks N, --speed X, --nojob, --surface: a damaged Pit road, --lan: others on the network too)
FLEET_ONLY=team ./build/tests   # several people: roles, PIN, refused commands, versions, who did what
FLEET_ONLY=soak ./build/tests   # an hour on a mixed site (FLEET_SOAK_MIN, FLEET_SOAK_SEED): see "What has been checked"
FLEET_ONLY=goal ./build/tests   # the goal benchmark: NE-ORE live, 3 haulers + loader, dumps/h and where the time goes (below)
node tools/page_smoke.js  # the page in a browser against build/fleet_sim (Node + Playwright)
make dll                  # cross-build fleet_board.dll with MinGW
# Dashboard smoke test with Chrome installed and fleet_sim running on --port 18919
npm install --prefix build --ignore-scripts playwright-core@1.66.0
NODE_PATH="$PWD/build/node_modules" node tools/page_test.cjs
```

### The goal benchmark (`FLEET_ONLY=goal`)

The owner's goal is 3 haulers and 1 wheel loader on NE-ORE making at least 12 dumps an hour, each a full 3-bucket load. `FLEET_ONLY=goal ./build/tests` puts that site in the simulator as closely as it can (`sim/tests_goal.inl`):

- the roads from the game, with the board's own roads one-lane as in the live plan;
- Load 1 on the pit floor at about (380, -534), facing 90; Dig 1 at (405.1, -542.9), facing 128;
- Dump 1 at (314.4, 204.4), facing 93.4, lined up with a feeder that the trucks back in to;
- lanes at 22 km/h and roads at 30 km/h;
- `hauler_2`, the stock hauler, which is weighed;
- two mod trucks that are not weighed: 1.7 + 4.0 m and 1.8 + 4.3 m, with bodies that tip to 56 degrees;
- the stand-in loader, which waits full, makes way and judges the truck's stance. It loads 3 buckets of 5.2 t, and each bucket takes 70 to 100 s.

At the end it prints a table:

- dumps/h over the whole run, and at steady state (from the first dump to the last);
- full loads and t/h;
- the loader's ceiling: 3 buckets back to back, as dumps/h;
- loader idle %;
- for each truck: dumps, cycle time and the share of its time spent loading, waiting at or near the load, hauling, tipping, returning and waiting elsewhere;
- the waits by reason, and each truck's longest stop;
- deadlocks: over 2 minutes with no truck moving, no bucket going in and no body up.

The run fails only on a smoke threshold: under 4 dumps/h, or a deadlock. The numbers are for comparing one change against another.

These knobs change the run:

- `BENCH_MIN`: simulated minutes (default 60; the first dump comes after about 12 minutes).
- `BENCH_BUCKET=lo,hi`: seconds a bucket.
- `BENCH_FIRST`: seconds for the first bucket into a truck when the loader is already full.
- `BENCH_SEED`.
- `BENCH_LOAD=x,z,h` and `BENCH_DIG=x,z,h`: move the places.
- `FLEET_LOG=1`: the board's log.


`src/web_page.cpp` is made from `web/index.html` by `tools/embed.py` (make does it). The DLL serves `web\index.html` from disk when it is there, so you can edit the page while the game runs.
