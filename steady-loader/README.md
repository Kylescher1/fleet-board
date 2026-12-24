# Steady Loader

A Dirt Town code mod: the game's large loader, or a mod's wheel loader (the Volvo L350H), digs a pile and loads haulers with nobody in it. Written from scratch; it uses
nothing of AutoDump and does not change AutoDump's files or settings.

**It works only on game build 5c25db8fe242.** The game has since been updated to 3c3449b46d64. On that build, and on any other
it does not know, the mod does nothing at all. It needs a row for the new build in `src\builds.h` first.

**It has not driven a loader in the real game yet.** So far it has been tested in a simulator and in a stand-in for the game.

## What it does
Goes to the pile's foot, lowers the bucket, pushes in, rolls it full, backs out, plans a way to the truck's side, checks that it
is lined up with the bed before it leaves the turn, raises the bucket, dumps, backs away, and starts again.

- Loads only the game's own `hauler`, standing still with its body down.
- Drives only the game's own `large_loader`.
- Counts buckets: where a hauler keeps its load is not known.

## With Fleet Board
Nothing to set up. A loader with a job in Fleet Board digs at the job's dig place, loads the truck that stands ready, and tells
the board when it is full. It looks for the pile's foot on the dig line by itself. A paused or stopped job makes it stand still.
As the face is dug back, the dig place follows it: once the pile's foot has been more than 3 m along the dig line for three digs
in a row, the board moves the dig place along its own line to 1 m short of the face (its log says "moves Dig 1 ... m along its
line to the face"), and the loader goes on without stopping. It stays where it is on poor ground, where the ore ends (ore first),
or more than 8 m further from the load spot than where it was put (move the load spot along then); once the face is out of
reach it says there is nothing along the dig line and the job card asks you to move the dig place (the board does not move
it anywhere else by itself). It never comes back toward the loader, even when the pile has spilled toward it. With its own keys
the dig place follows the face the same way, 8 m at most.

## With its own keys
| Key | What it does |
|---|---|
| Alt+F6 | Sets the dig place. Sit in the loader with the bucket at the pile's foot, facing in |
| F6 | Starts the loader you sit in or stand near (20 m). Press again to stop |
| Alt+End | Stops every loader this mod drives |

Then park a hauler within 45 m of the loader. Keys and the other settings are in `mod_configs\steady_loader.ini`.

## When it stands still
- You sit in it. If you started it with its own key, getting in stops it for good.
- Somebody is within about a metre of it, or in its way.
- It cannot tell where you stand.
- You stopped it. It stays stopped until you press F6, or pause and resume its job in Fleet Board.
- Something else drives it, or a machine boxes it in. It waits up to two minutes for room, then says so and stops.

Don't let AutoDump and this mod run the same loader: AutoDump writes its controls later in the step and would win.

## Excavators (not yet tried in the game)
A job in Fleet Board may have an excavator as its loader. Steady Loader digs at the job's dig place, lifts clear, swings to the
truck at the load place, empties the bucket over the middle of its body, swings back and counts the buckets. It goes round the way
that keeps the bucket off the truck's cab, and lifts higher when it must. Anyone within its reach (plus 2.5 m) holds it still.

It works the excavators that are mods built from parts, such as the DRM EX-55 and the Long Reach Excavator. Before it can work
one, it learns which control moves the boom, the stick, the bucket and the swing, and how far the arm reaches. That is a setup run,
which Fleet Board asks for the first time a job with it starts, once for each excavator. The board keeps the result with its plan (clearing the plan keeps it), and a job with
an excavator that is not set up does not start.

Whether it can work the game's own excavator is not known yet. If it cannot, `modloader.log` has a line from Steady Loader
saying so, and a setup asked for it fails with that reason.

What to do once in the game:
1. Install both mods (Fleet Board and Steady Loader) and start the game.
2. Place the mod excavator on flat open ground, with no truck near it. Get out of it.
3. In Fleet Board, right-click the excavator and press **Load trucks with it**. That makes a job with the dig place in front of it
   and the load place beside it. Add a dump place and trucks, then press **Set up, then start** and stand at least 15 m away.
   The board asks for the setup first. Steady Loader moves each control a little, then opens and curls the bucket. That takes about a
   minute, and the job card shows how far it has got. Once the setup is done, the board fits the dig place to the band it digs (about
   3.7 to 4.3 m out for a mini excavator) and the load place to its reach, then starts the job. If the setup fails, the card says why.
   `modloader.log` lists every control it tried. (The controls lab's **Set up the excavator** runs the setup without a job.)
4. Watch it during the setup. If any part moves the wrong way, or something other than the arm moves, press **Cancel the setup**
   (or STOP ALL, or Alt+End), then **Forget it** in the controls lab, and say so.
5. Watch the first loads from outside its reach. Pause the job if the bucket comes near a cab.

Things it takes as given, which only the game can show:
- The mod's bodies are named like the excavator's parts (boom, stick or arm, bucket, house or upper).
- Writing a control works as a lever pushed that far.
- A truck's cab stands at most 1.5 m above its body's rails.

## Building
`build.bat none` builds `build\steady_loader.dll` (Visual Studio 2022). `build.bat` alone also installs it into the game's mods
folder; close the game first.

| File | What is in it |
|---|---|
| `src\core.h` | the control: planning, steering, digging, dumping, safety. Knows nothing of the game's memory |
| `src\game.cpp` | reads the game, writes the control inputs, the keys, the link to Fleet Board |
| `src\builds.h` | every number that belongs to one build of the game |
| `src\board_link.h`, `src\fleet_link.h` | Fleet Board's side of the link, unchanged |
| `test\sim.cpp` | the simulator: `cl /O2 /EHsc /std:c++20 /I..\src sim.cpp`, then `sim.exe 100` or `sim.exe 100 -1 people` |
