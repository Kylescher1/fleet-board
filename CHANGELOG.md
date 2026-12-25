# Changelog

## Unreleased

## 1.10.5 (25 December 2026)

- **A truck parked at a waiting spot no longer shuts in the one behind it.** With the free spot past the one that was taken, in a cut with no room to pass, the second truck stood behind the first, still holding the one-lane road, and the loaded truck gave way to it: three trucks, each waiting for the next, for good. The two now change spots: the first drives on to the free one.
- **A truck standing at its waiting spot keeps no claim on a one-lane road.** With the spot at or just past the road's end, the truck loaded at the place could wait for ever for one that was itself waiting for that place.
- **For testing: a real site can be played without the game.** `tools/snapshot.py` copies the running game's site (it only reads), `build/scenario` plays it and reports loads, how long trucks stood, and trucks that wait for each other in a ring.

  A jam recorded in the running game, played again from the same positions: the old version never got out of it, this one does. **Not yet seen in the game.** Still open: two trucks that meet nose to nose on the way to the dump can stand for good, in this version as in the last.

## 1.10.4 (24 December 2026), Steady Loader 1.7.4

- **The Volvo empties its bucket nearer.** It was placed by where its bucket's edge ends up. That edge is long and comes back 1.4 m as it tips, so it began 1.1 m past the truck's middle, 0.2 m from the far side. It now stands about half a metre further back.
- **New Steady Loader setting: *dump nearer*.** Moves where every loader empties its bucket across the truck, by eye and while the game runs.
- A mod's loader no longer shakes its bucket over a heaped truck; what stays in goes back to the pile with it.

  Worked out from the Volvo's measured sizes; the dirt itself was not recorded landing. **Not yet seen in the game.**

## 1.10.3 (24 December 2026), Steady Loader 1.7.3

- **The Volvo L350H no longer swings to and fro as it drives.** Its hinge answers late and the tyres spring back against it; steered by the angle alone it swung 5 to 10 degrees about 45 times a minute, ran off its way and planned again and again. The lever now eases off by how fast the hinge turns.
- **It no longer stands turning its hinge left and right for good.** Standing still, two angles could look about as good, and it went from one to the other without ever driving off.
- **A "cut to" height far over the ground is left out.** A dig with *cut to* 0 at a site 31 m below 0 made loaders dig 0.6 m over the ground, with the bucket not down and not full. The log says when it is left out.
- **Changing a job's loader never sets many more tonnes a truck than before.** 3 buckets of the game's own loader became 2 of the Volvo's (20 t, 0.6 t of it beside the truck); now 1.

  The hinge was recorded with its lever in the running game, and the simulator now has it: the old steering swings 39 times a minute there too and touches trucks. **The new steering is not yet seen in the game.**

## 1.10.2 (24 December 2026), Steady Loader 1.7.2

- **The Volvo L350H was refused with "its bucket does not reach the ground lying flat".** Steady Loader measured the bucket at the moment it was pinned on, before it sat on its pins, and kept that. It now waits until the bucket sits still for half a second, and measures again if it ever sits elsewhere.

  In the running game the bucket, once settled, sits exactly on its pins, and with those numbers the loader is accepted. **Not yet seen digging in the game.**

## 1.10.1 (24 December 2026), Steady Loader 1.7.1

- **No more shaking dirt over the far side.** On a heaped truck the last of a bucket stays in, held by the heap, and shaking it threw dirt over the truck's far side, where it piled up under the next trucks' wheels. On a truck with 9 t or more on it, the loader now lifts and draws back up to half a metre instead, so the rest runs out over the near half. New Steady Loader setting: *draw back over a heap* (0 turns it off).
- **The loader stays lined up with the truck while it empties its bucket.** It lined up well, then its hinge straightened as it stood there and swung the bucket up to half a metre along the body. The hinge now stays as it was.
- **The last of three or more buckets goes in the middle of the body**, on top of the others. It used to go to the back.
- Steady Loader's log says how much of each bucket ended up on the truck and how much beside it (the game's own haulers).

  Measured in the running game on 1.9.0: third buckets lost about 450 and 500 kg, on the one recorded closely nearly all of it once the shaking began; one loader stopped 0.1 degrees off square and stood 5.8 degrees off while it tipped. Simulator: the last bucket within 0.2 m of the middle, 900 of 900 jobs finished, no truck touched. **Not yet seen in the game.**

## 1.10.0 (24 December 2026), Steady Loader 1.7.0

- **Modded wheel loaders.** A mod's loader can be a job's loader like the game's own: Fleet Board shows it as a loader and drives it to its dig, Steady Loader digs and loads with it. Made for and measured on the Volvo L350H (with its smooth, rock or screen bucket).
  - Pin a bucket on first. Without one the job says so. Put another on and its controls are checked again.
  - Its bucket holds about 10 t, twice the game's own loader's. When it becomes a job's loader the job's buckets per truck are set to give as much as before (2 become 1). Change the number as you like after.
  - It is longer, so it needs more room: a new load place is put 2 m further back, and it does not load a truck that stands under 15 m from the pile's foot (the job says to move the load place).
  - Another mod's loader works if it is built the same way: hinged midway between two axles, its bucket keeping its slant as the arm goes up. If not, it is refused with the reason, or the controls check stops it. Tracked loaders and skid steers (the Cat 285XE) are not worked yet.
  - Only on the newest game build (8bc760ee0dcf).

  Read from the Volvo in the running game: its joints, levers, bucket and load. Simulator, with its own sizes: 160 jobs of 8 buckets, 160 finished, no truck touched, 65 s a bucket. **Not yet seen digging in the game.**

## 1.9.3 (24 December 2026), Steady Loader 1.6.16

- **Up to twelve waiting spots** on a load or dump place (three before). A row of any length is one line, also past 60 m and round a bend: trucks move up it in turn.
- **More modded trucks are loaded.** The board drove these, but Steady Loader did not find how big their bodies are and left them empty:
  - trucks whose file is not named after the machine (the Mudiron TCL 350 and 600: `loader.toml`), found through the mod's own list now;
  - trucks whose body floor slopes all the way to the tail (the Haul R40);
  - for trucks on tracks, the height of the body is counted from the ground under the tracks.

  Read from the installed mods' files and checked against them; not yet seen in the game.

## 1.9.2 (24 December 2026)

- **A truck stays at its waiting spot until the one before it is clear.** It sets off when the truck that was at the load or dump place is 40 m away and its way no longer goes near the waiting truck or its way in. Before, it was called up as soon as the turn was given up: at 30 m, or at once when the one leaving was held up.

  Live 24 Dec, Load 1, spots 35 m off: called up with the one before 22, 30 and 35 m from the mark, and once 7 m off; those two and a third then blocked each other. Simulator, 4 trucks, 15 minutes: the one before at least 40 m off (30 m before); 9 loads both ways with spots at the load place, 18 against 19 with spots at the dump.

  Not waited for: a truck the board no longer drives, one held up by the waiting truck itself, and one standing over 15 s more than 30 m off.

## 1.9.1 (24 December 2026)

- **Roads made by themselves can be deleted.** The board makes a road of every row of grade sticks, also of sticks set only for levelling. Such a road now has **Delete** on its card and in its right-click menu, as a drawn one has. No truck uses it any more, road work on it stops, and the sticks stay in the game. It stays deleted after a restart.
- **And put back:** with Undo, or later from **Deleted roads** at the end of the Roads list, with the name and lanes it had.
- Deleting the board's copy of such a road (Make editable) deletes the road under it too. Before, that one came up again in its place.

## 1.9.0 (23 December 2026)

- **Several load points for one dump.** A job can be given more load points: each is a job of its own, with its loader, dig place, load place, waiting spots and way in, and they share one dump and their trucks. Each time a truck sets off empty (after tipping, or at the start) it goes to the load point with the fewest trucks on the way to it, waiting at it or being loaded; between equals the nearer. A point that is paused or stopped gets no more trucks, and empty trucks on their way to it turn to one that runs. In a job's Setup: **Add a load point** (then give the new one a loader, a dig place and a load place, and Start it) and **Stop sharing trucks**. Simulator, 4 trucks, 30 minutes: 34 loads with two load points against 19 with one. A truck's card moves to the load point it goes to. A truck taken off one load point is off them all; a loaded truck of a point that is paused goes on and tips as another point's; **Finish & park** on one point sends its trucks on to the others. One loader per load point; a plan written by 1.9.0 opens in older builds as separate jobs.
- **The waiting line is a line.** Waiting spots in a row (each ahead of the next, facing the same way) now behave as one:
  - when the spot in front comes free, the trucks behind move up to it and keep their place in the line;
  - a truck that comes later gets the spot at the end, never one in front of a truck already waiting;
  - the turn goes to the truck in front, not to one behind it that has stood longer.

  Simulator, 5 trucks, three spots 15 m apart, 20 minutes: a truck was put or called ahead of one waiting in front of it 5 times before and never now; 10 loads both ways, the bay empty about 6 s longer between trucks while the line moves up. Spots 12 m apart or less are too close to move up between and behave as before.

  Live 23 Dec, Load 1, three spots in a row: those at spots 2 and 3 stayed where they were, the next truck was sent to spot 1 past both ("could only back onto waiting spot 1 from where it is", six times in ten minutes), and then drove on to the load place itself. Spots that are side by side are filled as before.

## 1.8.5 (23 December 2026)

- **No turn in several goes because a truck stands by to let it pass.** A truck working its way out afresh from a standstill steers round whatever has stood within 40 m for three seconds. That took in a truck that had stopped only to give way to it. Live: a truck doing 18 km/h was stopped twice for a way that had changed; each time one giving way to it stood within 20 m, and its way on began with a turn in 2 goes that left it facing as before. The second turn was stopped and worked out again four times in a minute. A truck that waits for this very truck is no longer steered round: it has stopped clear, and goes when this one has passed.
- **The log file says more:** why a truck's way changed (`!`: the ground how far ahead and where, the roads under it, or a keep-out zone), and what stood by to steer round each time a way was asked for.

## 1.8.4 (23 December 2026)

From the live run on 23 December.

- **Waiting spots fill in the order trucks get there.** Spot 2 at Load 1 was promised to a truck 573 m away; a truck that came by two minutes later was sent to spot 3, on the way in to spot 2, and the first one had to find a way round it. Now a truck that will plainly get there first takes the lower spot, and the one still on its way goes on to the next: its new way is joined on ahead of it, so it does not stop for this.
- **Onto a drawn way in from beside it, forwards.** A truck that stands by a place's drawn way in, facing along it, but beside its first point or a little past it (called from a waiting spot set just past where the line starts), drives onto the line further along. Before, it had to reach the first point itself: it backed up or turned round in several goes, or gave the drawn way up ("41 m, turns round in 5 goes" for a mark 21 m ahead).
- **The mod's own log: `fleet_board.log`,** beside the DLL in `mods\fleet_board`. One file, the last two hours and no more. In it: everything the board says, each command it is given and by whom, each route a machine asks for (from where, facing which way, to where), and every five seconds where each machine the board drives is, how fast, what it is doing, its waiting spot and whether it has the turn.

## 1.8.3 (23 December 2026)

- **From the live run on 22 December (1.8.2):**
  - **A turn stays with one truck.** A truck given its turn at a load or dump place while on its way to a waiting spot asked for a new way there, and while that was worked out it counted as nowhere near: the next truck took the turn, asked for its own way, and lost it to a third. Three trucks left their waiting spots at once for one turn at Load 1. A truck now counts as far off as it last was while its way is worked out.
  - **Waiting spots: the one that has waited longest is next.** It was the first spot first, so with trucks coming to spot 1 one after another those at spots 2 and 3 were never loaded (13 minutes in the simulator with 5 trucks). Now the truck that has stood at a spot longest goes next; the first free spot is still the one filled first.
  - **A truck that cannot make the last metres to its waiting spot waits where it stands.** 20 of the 33 "stuck" that day were trucks a metre or two short of a waiting spot: each backed up its track, went another way and came back to the same spot. Within 6 m of where it only waits, one that pushes and does not move now stops, counts as at its spot, and when its turn comes drives on clear of what stopped it. Its card says "just short of its waiting spot".
  - **Take the other road.** Where two roads lead to the same place, a truck's way keeps off a one-lane road that another truck will be on the other way when it gets there, if the other road costs less than the wait. Full trucks then go one way round and empty ones the other without anyone saying so; the log says "takes another road: … comes the other way on the one-lane road". In the simulator, two one-lane roads from pit to dump: 14 loads in 30 minutes against 12 with 4 trucks, 16 against 15 with 6. It never leaves the roads for open ground because of it. **Settings → Keeping apart → Take the other road** (1: by how long it would wait; 0: always the shortest road).
  - **No standing for good before a one-lane road.** Dump 1 stood empty for 9 minutes: the truck with the turn waited 186 m off before a one-lane road for room at its far end, and the truck in that room waited for the turn. The turn now passes to a truck that is past the road and nearer; a truck at a waiting spot does not take the turn from one nearer the place than its spot; trucks that stand and wait, at a spot or by the place, go by how long they have stood.
  - **After a stuck, no "the way changed" over and over.** A truck backing off where it stuck is left to it. A truck that cannot get onto a load place's drawn way in from where it stands comes its own way that time, and the log says so once.
  - **Take the other road keeps to roads.** With one road only it does nothing: it never comes onto a road further along, or leaves it sooner, to keep off a one-lane stretch.
  - **Whose turn:** a load or dump place's card lists who is at the place and who comes next, in the order the board gives the turn, where each one waits and for how long. Click a name to see that truck.
- **Why a truck stands, and where:**
  - A truck's card says its place in line: "3rd in line at Load 1, after Hauler 2 and Hauler 5". Each name is a link to that truck or place.
  - A truck that can't get somewhere, or waits for something, has a **Show …** button for what its reason names: the keep-out zone, the place, the road, the machine in the way. It selects it and brings it into view.
  - A stuck truck has **Show where it stuck** instead of coordinates in the text.
  - **Whose turn** on a place's card is a numbered line: who has the turn, who is next, where each waits and for how long, also for trucks queued on the road.
- **Lanes of a road, made plainer:** a road's card now shows its lanes as buttons that say what each does (**One lane**: trucks take turns; **Two lanes**: trucks pass), with a line on what the road is doing now. A road staked in the game also has **Auto** (by its ground), so it can go back to being left to the board. The drawing hint shows both choices with the one in use lit, always in the same place. O, the card and the right-click menu all give a message with **Undo**. Right-click a one-lane road for **Passing place here** (two lanes for 36 m); marked passing places are drawn on the map. An exact line shows as the one lane it is. Copying a staked road to the board says what became of its lanes. Roads are still driven both ways: there is no one-direction road.
- **The side panel is easier to use:**
  - **Find** (/) in Fleet, in Places & Roads and in Settings. The find field and the filter stay at the top while the list scrolls, and so do the group names on a tall screen. Esc empties the field.
  - **Up and down arrows** walk the rows of every list, and Enter opens one.
  - **Fleet:** a machine that is only ready takes one line, so more machines fit.
  - **Jobs:** Road works and Rolling roads are folded to one line each until there is a job of that kind. A truck's row shows its last tip only when the tip needs a look, and the row of the selected truck is marked. A new job shows Route once it has a load spot and a dump spot.
  - **Places & Roads:** the add buttons are two even rows, with **+ Keep out** among them. The group names look like Fleet's.
  - **Cards:** the buttons at the end of a card (Show on the map, Delete) stay in reach while the card scrolls.
- **Waiting spots: say where trucks wait their turn.** A load or dump place's card has **Waiting spot → Set** (also in the place's right-click menu): press on the map where the truck's front should stop and drag the way it should face, like placing a dump spot. A truck on that job whose turn it is not yet drives to the spot and waits there, braked, instead of on the road behind. When the place is free it drives on from the spot (and backs in, at a dump; a drawn way in is joined at its start). **Add another** gives up to three spots; the first is used first, one truck to a spot, and any more trucks wait on the road as before. The truck that has waited longest gets a spot that comes free, and a truck at a spot is next at the place. A spot on another place's mark, in a loader's working ground, on a fill site or in a keep-out zone is never used: the card says why and the map shows it in red. A place without a waiting spot works as before. Use it where trucks waited in a bad place, such as on the dump spot at the start of a one-lane road. Put it beside the way in, short of the place, where a truck can drive on forwards. The spots are saved with the plan (`waits` on the place; `place.set` takes `"waits": [[x, z, h], …]` or `null`).
- **Dump at a feeder or the sell site, found for you:** in a job's Dump step, press **Tip into the sell site** (or into a crusher). The board works out where a truck backs up to it from the ground around it: the side with a level pad and a way in, lined up through its middle, square to the drop, the rear axle just before the edge. A dump place's card has **Find the tip spot at…** to move an existing one there.
- **A shake is now a short sequence:** the body pulsed down and up three times, then the truck rocked forward and back to where it tipped from, then a pause for the load to slide. At a feeder the rock is short (0.4 m) so the tail stays over the hopper; on the flat it is 1 m.

## 1.7.6 (18 December 2026)

From live runs on 18 December.

- **Buckets per truck** is now the number you set, for every truck. Before, it was scaled by the size of each truck's body, so a big mod truck still got 3 when you set 2. A change takes effect at once, including for the truck being loaded.
- **Tipping until empty:** a weighed truck shakes up to 3 times each raise (on flat ground, a pull ahead and then quick drops of the body). It raises again and again until the body is empty. It gives up only after 2 raises in a row get nothing out, or after 8 raises or 5 minutes. Before, it shook once and raised at most 3 times, and trucks left with most of the load still in. A truck the board can't weigh now shakes twice.
- **Steady Loader never backs up onto a pile of dirt:** backing out from the pile or the truck, it stops before its tail goes up onto a heap. Its planned paths reverse onto one only when there is no other way out.

## 1.7.4 (16 December 2026)

Loading and hauling ore, from a day of live runs on an ore pit.

**Digging**
- Ore first (Settings → Digging, on by default): ore sites skip points with no ore and stop at the ore's bottom. A plain job's dig place on dirt moves onto ore within 25 m. When the loader reports nothing to dig, its dig place moves to the nearest face (#47). Changed in #60: the dig place moves by itself only forward along its line. Otherwise the card says where the ore is, or asks you to move the dig place.
- The dig place follows the face as it is dug back, along its own line only, 8 m at most (#54).
- Steady Loader: a bucket under 85% gets another bite; no false faces; it stops and says so on an empty pile (#41). Longer pushes and a slightly deeper cut on a bed of ore, about one bite a bucket instead of three; no rocking back and forth on its way to the truck (#49).
- Excavators: choose one, press **Load trucks with it**, then **Set up, then start**. It sets itself up (#44).

**Loading**
- A truck that leans too far to be loaded moves on to a flatter stand (#43). If there is none, the load place moves itself to level ground up to 40 m away (#53).

**Hauling and tipping**
- Faster loaded hauls: higher speed caps in bends and on sloped or rough ground (#48).
- Trucks wait their turn near the place and never back out into a waiting truck (#46). Waiting trucks keep a place's way out clear and make way for the truck leaving (#51). At a load place at the end of a one-lane road, the next truck waits at a stand beside it, and the loaded truck leaving always goes first (#56).
- Backing in to tip prefers flat ground. A stuck spot near the mark no longer closes the tip (#45).
- Trucks the board can't weigh tip longer: 8 s up, two shakes, a second raise (#52).

**Board page**
- The haul line: each truck between load and tip, with waits and stuck trucks marked; `/?strip=1` shows only the line (#50).
- `tools/strip-overlay.bat` lays the haul line over the top of the game window, always on top, with optional click-through.
- The loader's bucket fill, loud loader refusals, and who has stood still and for how long (#42).
