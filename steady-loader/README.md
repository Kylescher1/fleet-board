# Steady Loader

A Dirt Town code mod: the game's large loader digs a pile and loads haulers with nobody in it. Written from scratch; it uses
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
