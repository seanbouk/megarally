# Mega rally: a rally game for the Mega CD

"It's Sega Rally for Mega CD. Obviously it's a super scaler, but it feels like a 3D rally
game." The Mega Drive's planes and scrolling draw the world; the Mega CD is used as a sprite
manipulation engine for the cars (and maybe trackside work), plus PCM audio and the CD as a
"massive cartridge". "Mega rally" is a working title.

Sean prefers plain, direct prose, and wants to be pushed back on where an idea fights the
hardware.

## Read first
- `docs/design.md`: the game, Sean's calls, the experiment plan, and open pushback points.
- `docs/hardware.md`: layers, scrolling, bandwidth, and facts confirmed in Ascent.
- `docs/lessons-from-ascent.md`: what the previous Mega CD spike (a Descent demake) measured.
- `docs/cars.md`: the car collection and how each should drive.
- `docs/dev-setup.md`: build, run and test.
- `docs/how-it-works.md`: how the code, memory and frame timing are arranged, and how to test it.
- `docs/art.md`: the pictures in `art/`, which are the source (Sean edits them), and their limits.

## State (1 January 2027)
- Step 1 of the plan is built: `run.bat` boots to the arcade grid (9 cars x 10 test courses),
  with a driveable road, hills, tilt, roadside changes, race and lap timers, live settings and
  an autopilot. They hold 50fps in Genesis Plus GX.
- `disc/game/` is the game: `sub.c` (car, road and tilt tables), `main.c` (grid, timers, VDP),
  `hot.s` (line interrupts), `road.s` (the road loop), `paper.h` (the printed car on the graphics
  chip), `rivals.h`, `save.h` (best times), `shared.h` (the frame passed between the CPUs). `tools/gen_game.py` makes the placeholder
  art and the courses, `tools/gen_car.py` the car's panels.
- `car-tool.bat` is Sean's tool for car shapes and pictures (`docs/art.md`, "The car tool"). Its files in `art/cars/` are the source.
- `tools/cost.sh` measures every course headless with the autopilot. Run it after any change to
  the road or tilt code.
- `harness/` runs 68000 routines on a cycle-exact core (Moira); `kernels/example.s` works.
- Step 1 is accepted: Sean is happy with the look of the road, cornering and free turning. Game
  feel waits for step 3.
- Step 2 is finished and Sean is happy with it (printed car, suspension, shadow, two-player split;
  results in design.md, "Step 2 results").
- Step 3 is under way: Sean likes the handling ("it feels great"; how-it-works.md, "Handling"). Handbrake, grass
  for left and right wheels, and dirt from the wheels and rolling over are in and liked. Rivals, contact, finishing
  places, medals, saving and the medal grid are in and liked. Nine cars with their own size and handling are in (`docs/cars.md`;
  Sean: "feels fine", and is sitting on it). Surfaces (gravel, tarmac, snow) and a palette per course are in and liked.
- Step 5 (top layer): FOREST and PINES have trees the car drives under (`roof.h`; how-it-works.md, "The canopy"). Sean likes the carpet of
  treetops with trunks and branches ("looks great"). The trees are solid, and a hard hit is a flat spin (Sean: "feels okay"; its direction and framerate were then fixed: "feels fine"). PINES: "fine". Buildings won't work this way;
  boxes, boards and tyres beside the road do that (`props.h`, `tools/trackside.py`; design.md has the costs).
- The first finished stage is next (design.md has the agreed order). Its start line, countdown, finish (the car keeps lapping, rivals drop away) and banner are built, and Sean likes the banner (now lower, with START, LAP 2, LAP 3, FINISH).
- Sean's order now: no proper courses until all the development is done and it's fun. Working on alternatives to the canopy: fog by palette changes and a starfield of snow and rain are done (`weather.h`, `flakes.h`). Boxes, boards and tyres are in and liked ("looks good"). They work in fog too, and the dust is redone for both cars ("a lot better"; cut down by surface in build 19). Night with headlights is in (`night.h`; "looking good"; done and liked in build 21: hard stepped edges are fine, the light over crests "works really well", rear lights "look good"). Sound: CD music, cars on the sample chip (design.md, "Sound and loading"). Engines (one per car), tyres, knocks and the FM menu and race sounds are accepted from the workbench pages (`tools/sound/`) and in build 22 (`sound.h`, `fm.h`; how-it-works.md, "Sound"); "rest was fine" in the game, after two menu changes in build 23. Main CPU work RAM is nearly full. Then small roadside bits, rock walls, and a tuning session.
- It runs on Sean's Mega SD (build 5, 30 December: races and saving work, "all good"). Frame drops haven't been measured there.
  See `docs/dev-setup.md`, "Mega SD". Raise `disc/version.txt` for every disc
  that goes on the card: the number is in the file names and on screen.

## Rules
- **Measure before believing.** In Ascent every speed estimate was 4-5x optimistic until it
  was measured, on the harness or on a disc. Label every figure as measured (and where:
  harness, emulator, hardware) or estimated.
- **Targets:** PAL only, 50fps goal, 25 acceptable. Two-player mode is required, but not at the expense
  of one player.
- **References for feel only:** Sega Rally, Art of Rally, Outrun, Batman Returns. No assets,
  names, logos or levels from them. Sean makes all art and sound (Blender renders are fine
  and cheap). Real car names are fine; keep liveries original, no manufacturer logos.
- **Never commit or distribute a Sega BIOS.** Sean's dumps live in the git-ignored `bios/`.
- **Files Sean will open** (screenshots, renders, videos, previews) go in the git-ignored
  `private/`, never the scratchpad. To capture RetroArch, use `tools/shoot.sh` headless, or
  PrintWindow on RetroArch's own window; never screenshot the whole desktop (it captures
  Sean's private tabs).
- **Git:** commit as Sean's Dubit identity (the global git config on this machine). No licence
  file: the repo stays at GitHub's default. End commit messages with the Co-Authored-By line
  the harness gives.
- **Line endings:** `.gitattributes` keeps LF except `.bat` (CRLF). Shell scripts written
  from Windows tools must not get CRLF, or bash fails.
- **Toolchain gotchas:** the repo path has a space (make can't cope, so builds run in a WSL
  copy); Megadev project IDs are at most 11 characters; make doesn't track `#include`d files,
  so builds are always clean; no 32-bit multiply/divide helpers in C.
- **Costs to keep low:** the expensive things here are DMA (swapping assets into VRAM) and
  per-line interrupts on the main CPU, more than raw CPU.
