# How the current build works

For whoever picks this up next. `docs/design.md` says what we want and what was measured;
this says how the code is arranged. Correct as of 28 December 2026, during step 3.

## One frame
1. Vblank: the main CPU sees the sub CPU has returned Word RAM. It reads the pad, puts the inputs
   in the command registers and adds one to word 4. That tells the sub CPU to start the next frame.
2. The main CPU copies the scroll tables to work RAM, copies the line scroll table and the car
   pictures to VRAM, then hands Word RAM back. Timers and sprites come after that.
3. Meanwhile the sub CPU moves the car (`step`) and works out the road (`road`) in its own memory.
   The road loop checks for Word RAM on every piece; when it arrives, `cars_when_ready` sets up the
   car's panels and starts the graphics chip, then the road carries on while the chip draws. At the
   end it writes the tables (`tilt`, `copy_hs`), waits for the chip if need be, and returns Word RAM.
4. During the view (lines 32-207) line interrupts in `hot.s` own the VDP. **The main CPU must not
   touch the VDP then**: the flat-road interrupt relies on the scroll address staying put.

The screen is switched off outside lines 16-207. That blank time isn't used for copying yet: the
work starts at the vblank interrupt (line 224), not at line 208.

## The road
- The road plane (B, 512x512) holds four sets of 128 rows: roadside look x light/dark band. Each
  row is a road of one width (`row_width` in `gen_game.py`, `rowtab` in the sub CPU). Row 127 is
  all road; rows 0-3 of set 0 are see-through. The sky uses 2 and 3; 0 and 1 are spare, because on a tilted road the
  leftmost column can get the next lines' scroll early. `docs/art.md` explains the picture.
- **The road's width on a line** is 1/cos of its angle to us only on level ground. Where it's well turned, 16m or
  more off and not level, `by_slope` in `road.s` works it out from which way the road runs on the screen. Pieces
  are 4m, then 8m from about 28m past the car and 16m from about 90m; those are always the light shade, or the
  whole distance would flash between light and dark.
- `road` walks the course in 4m pieces from 5 behind the car, projects each, and fills the lines
  between with straight steps in centre and width. Piece number parity picks light or dark.
- `fill_lines` does ordinary lines fast. `odd_line` handles lines too wide or too far over.
- Tilt: each 16-pixel column shows the line above or below, by an amount that grows from the middle.
- The backdrop is plane A. The timers and the grid are on the window plane.

## Start and finish
- **The line** is two pieces of the course (1 and 2; the race starts at piece 0) that use the road's second look, whose picture is swapped for the first look with a chequered
  road (`line_px` in `gen_game.py`, `load_road`). The light and dark pieces are each other's opposite, so it's two rows of squares, 4m long. Only for courses that never use
  the second look, on the first road picture: FLAT RING, CRESTS, BANKS, FOREST, PINES. It takes over road colours 11 and 12 there (white and black).
- Laps count at `LINE`, not at the seam where the course's pieces start again. `rounds` counts seams, for places.
- **Countdown:** `waiting`, 45 steps a number. The clocks and rivals start at GO. Steering works, the pedals don't. Touching X, Y or Z skips it (the test scripts do).
- **Finish:** the autopilot takes over and keeps lapping until START. Only the rival in sight is left: it moves over, drops back and is gone (`drive_rivals`).
- **Rivals' start:** the last one is 104m ahead, just out of sight (`FIRST` in `rivals.h`), then one every 106m. The leader starts where it always has, so gold is as hard as before.
- **The banner** (`banner.h`, `art/banner.png`), on every course, one player only. The board is one flat picture, always drawn square on, scaled by the graphics chip into a 320x24 buffer
  at Word RAM +0x7000. The posts are plain sprites (`banner_setup` in `main.c`). They aren't solid. It says START, LAP 2, LAP 3 or FINISH (`word`, chosen while it's out of sight). Its tiles (129) go after the start line's in the road's, or where the canopy would be on courses without one.
  The board is redrawn only when its size changes, and at most every second frame in tilted views.
- **Copying is what it costs.** The board is up to 3.7KB, a car 2KB, a shadow 1KB. Together they made the main CPU miss the start of the picture (line 103), which also corrupted the big letters
  as they loaded. So `afford` has a budget in bytes (`room`), and a car's picture waits a frame if there's no room.
- **Big letters** (`big_letters` in `main.c`, `art/big-letters.png`): three at most, 16x32 sprites, in the grid's medals' tiles and the last 8 tiles there are, so FOREST has
  5 tiles left. Colours 14 and 15 of our car's palette: white, or gold, silver or bronze. The line's pictures and the letters are in Word RAM just before 0x10000
  (`EXTRA_AT`), after the panels' maps: about 4KB is left there.

## Snow, rain and fog (SNOW, TARMAC and CHANGING)
`WEATHER` in `gen_game.py` says what each course starts with; FALL, FOG and RUSH change it while driving. One player only, and not with a canopy or tilt.
- **Fog is the road's palette, changed line by line.** `ramp()` makes the palette at 16 steps from clear to fog, choosing colours that don't tint. The sub CPU (`weather.h`) works out which step each line
  is at, by real distance, so a crest close by is clear. `hint_fog` writes two colours a line, taking the eight pairs in turn, so a colour can lag its line by up to 8. The frame starts with the palette of the road's far end.
- **Dither:** the far rows of the road are one flat shade each. `dither()` in `main.c` remakes those tiles as a chequer of each colour's light and dark shades; the two change on different lines.
- **The sky** is a plane of one fog-coloured tile. Rivals and the banner have a palette for each step (`rival_pals`, `banner_pals`), picked by how far off they are. The banner borrows the backdrop's palette.
- **Snow and rain are a starfield of 32 sprites** (`flakes.h`), on the main CPU while the picture's being shown. Each is a point in front of the camera; it moves by how far the camera did, and is thrown back when it leaves. A snow
  sprite is a cluster of three flakes, a rain sprite one or two streaks. They come last in the sprite list, so if a line has too many sprites the snow goes, not the cars.
- **Not checked on hardware:** by the instruction timings the colour writes land a little way into the next line, and a real console draws a dot where that happens. Look for specks near the left edge.
- Art: `art/weather.png`. Backdrop colours 13-15, per course (`SHADES`, or the last three columns of `art/course-colours.png`): a far flake, a flake, the fog.

## Beside the road (FLAT RING, CRESTS and CHANGING)
What there is and where it stands: `tools/trackside.py`. BITS turns it on and off while driving: 0 nothing, 1 boxes and boards, 2 tyres, 3 both. One player only, and not with a canopy, snow, rain or a tilted road, which use the same
video memory or colours. Fog alone is fine (`FOG_ONLY`). Colours: 10-15 of the backdrop's palette.
- **Boxes and boards** (`props.h`): the graphics chip draws the nearest one, up to three sides. A board is a box with no length. Walls are strips between two upright edges (in two halves if one end's much nearer); the roof goes line by line, as
  each line of it is all at one distance. Only one at a time, so they're at least 20 pieces apart, and not within 30 pieces before the line: the banner has the same buffer.
- **Its picture** is at most 120 tiles (96x80 pixels, say), in bands four tiles high so that sprites can be 32 wide. It's copied 60 tiles a frame into one of two sets in video memory and shown when it's all there. Between pictures the last one moves with the road.
  If it's bigger than that, the side leaving the screen is lost. Further from the road it can be bigger, as it's off the screen sooner: 2.5m high at 8m from the middle, 3.5m at 10.5m, a 5.5m sign at 12m all fit.
- **Tyres** are sprites at ten ready-made sizes, 15 on a bend. Each 4m row has three, evenly spaced between its ends. The sub CPU says where (`place_tyres`), nearest first, and how many are in front of each car.
- **Order:** everything goes by distance from us: cars, stacks, and the box's place among the stacks (`at`). The course gives the order; it's sorted only if that isn't nearest first.
- **In fog:** the box has a palette for each of 16 steps (`prop_fade`), picked by distance. A stack's size says how far off it is, so each size is recoloured once, when the course loads (`in_fog` in `trackside.py`). The fog is one tile, so the far road's
  dithered tiles go where the backdrop's were, and `load_road` puts those back afterwards. CHANGING's road takes longer, so its bends get 9 stacks, not 15.
- **Hitting them** (`solid.h`): boxes and boards bounce the car, and a hard hit along one is a flat spin. Tyres are soft. `tools/drive_test.sh` part 9 drives into all of them.
- **Cost:** in design.md. It comes out of how often the cars are redrawn (`afford`), not the frame rate.

## Night (NIGHT)
- The rule: a pixel is at full brightness if either plane has a high priority cell (8x8) there, even a see-through one, and half if neither has; a low priority sprite is the same as what's round it, and a high priority one is never dimmed. At night the road, sky
  and roadside things are all low. Plane A (`night.h`) is see-through, with the beam on it in high priority cells. So boxes and dust light up by themselves as they come into it.
- Each line of the plane slides by itself, so the beam's edges can be at any pixel, but its width goes in eights: that's the small teeth on its edges. Dithering them with black looked wrong (black isn't the shadow's colour).
  A sprite could do it properly: colour 15 of palette 3 puts what's behind it in shadow, and 14 makes it brighter. Behind the cars in the sprite list it can't cut into them. It would take about 16 of the 80 sprites, and 2 to 4 of a line's 20.
- The beam is a wedge on the ground with its point under the car, so it works whichever way the car faces. `stretches()` turns the road into a few straight pieces; for each, `beam()` works out where the wedge's two sides
  cross it, which is a straight line on screen. Its far end is rounded (`beam_rows`, made in gen_game.py).
- It stops at the first crest the lamps (0.6m up) can't see over. Worked out each frame that jumps about, so `move_cut()` keeps it as a place on the road: it slides in quickly, and out again only after a few frames.
- A row is 352 pixels of light at most on a 512 pixel plane, so when one side is off the screen the width is picked so that it can't come round into the other.
- The cars are high priority, or their tail lights would be dimmed, so the rest of each is made darker by its colours (`night_paint()` in main.c). A rival goes between lit and unlit as a whole (`unlit()`), in 16 steps. Lights as separate sprites were no good: they slid about when a car's picture was late.
- A canopy can't be used with this: it's on the same plane.
- Cost: `NIGHT_TIME` holds car redraws back sooner than on other courses.
- Colours: row 4 of `art/course-colours.png`, which are the lit ones. One player only: two players get it without headlights. It replaced ROADSIDE.

## The canopy (FOREST and PINES)
- **A carpet of treetops, with the skew reversed in the art.** Every piece of the course (4m) has a row of overlapping crowns across it, with a gap for the
  road. Its top is where ROOF is above the ground there, and it goes down the screen to the top of the row in front. Far off, `road.s` skips
  pieces, so rows are 8m and then 16m apart.
- Plane A holds 34 strips, each a row of crowns drawn as they look from the car, one for every 4 pixels of gap (8 for the nearest). Trees grow
  with the gap. `roof.h` picks the nearest strip for each row and stretches it up and down only, so nothing slants and the next strip is never far off.
  A strip has a most it stretches (`most`), so the nearest row doesn't grow as it leaves the screen. Below that it repeats one row of just trunks (`stem`).
- Each row has a few spaces (`ROW` in `canopy.py`) where the trunk and branches of a tree behind show, with the ground between them. Bark is colour 10 of the
  backdrop's palette, so the backdrop can't use 10 (the build checks).
- Strips start on multiples of 8 rows where they can, or they can't share tiles: it saved 60.
- Each piece of the course says how far its trees are from the middle of the road, left and right (`gap` in `Seg`, quarter metres, 255 for none; `CANOPY`
  in `gen_game.py`). Keep it about 3 to 6.5m: tree size goes with it. Some rows stand a little further back, so trees don't line up.
- When the gap's too wide for a strip, or would come round the plane to the other side, the edge we can see is kept where it is.
- Two earlier versions: treetops painted flat like the road (commit edb0256; looked like carpet), then separate upright trees at seven sizes with
  few gap widths (f6c4ebc; whole rows jumped sideways when they changed strip).
- `road_loop_roofed` is `road.s` built a second time so it also notes where each piece is (`spots`), for `roof.h`.
- **Layers are swapped on these courses:** the canopy has priority everywhere (even its clear parts, which is what keeps the screen at full brightness)
  and the road, cars, shadows and dirt don't. So cars go under the trees. `load_road` changes over.
- The backdrop shares plane A: rows 192-319, for lines above the road's top. Where the canopy stands above that, its gap shows the
  road plane's sky-coloured rows (colour 13 of the road's palette), so keep that colour close to the far hills'.
- Both planes' scroll changes every line, with two-player's interrupt (`hint_split`). So no tilt, and no canopy in two-player.
- **Two kinds of tree** (`KINDS` in `canopy.py`), with the same strips. `ROOFS` in `gen_game.py` says which a course has. Only one is in video memory.
- Their art is the last 26KB of Word RAM (`ROOF_AT`), after the cars' pictures: about 8KB is left between them. Each keeps only the right half of its map, as the left
  is its mirror image (`load_road` flips it). A third kind, or a tenth car, will need loading from the CD for each course.

## Hitting the trees
- `trees` in `sub.c`: solid 1m in from the edge that's drawn (`TREES_IN`), so the car's side goes under the leaves first. A touch bounces it off and turns the nose
  along the road.
- **Flat spin:** hitting at more than SPIN (a live setting, half metres a second sideways; 4 to start with) and over 31km/h along the course. One whole turn in 70 steps, slowing all
  the way, ending facing along the course. It can't be steered.
- The front of a wood, from a clearing, is `front_of_trees`. Rows are drawn level across the screen, so it's judged along the camera's view: far off the road
  that can be 8m from where the course says.
- Rivals keep out of the trees too, and bounce if knocked into them. `drive_test.sh` part 8 drives into them from everywhere.
- **Which way:** the trees drag on the side that touches them, so it turns towards them: trees on the left, spin to the left (Sean).
- **How smooth:** a spin needs a new picture of the car every second frame. At 6-12 a second against a 50fps road it looked broken (Sean: "super low framerate?"). `afford` gives a
  spinning car two thirds of its picture one frame and the rest the next, or if that won't fit (PINES) draws all of it every time and lets the whole game run at 25fps till it's over.
- **Sharing out the cars' drawing** (`afford`): a car is drawn in three parts (about 2ms each), as time allows. The next turn goes to the car whose picture is most out of date
  (`stale`), not to each in turn. The time used so far is this frame's own, not last frame's: a dropped frame means two steps to catch up, and not
  counting that kept the game stuck at 25fps. In hard driving with a rival in sight ours is redrawn 15-20 times a second on the heavy courses, 41 on SNOW.

## The printed car
- `gen_car.py` draws one picture per panel (as 32x32 stamps, one map each) and `panels.h`, which
  says where each sits on the car. See-through surrounds cut out the shapes.
- `draw_car` in `paper.h` turns yaw, pitch, roll, size and wheel angles into screen directions. Each
  panel facing us becomes a job: a rectangle of the 64x64 buffer and, per line, a start point and
  step through its picture. The fixed panel order is right from every angle.
- Perspective: each panel's middle and directions are worked out in perspective, then drawn flat. Only
  the side, which is long, also shrinks along its length (`CURVE`, `trace_curve`).
- The body has its own pitch (`dive`), and the wheels their own height (`hang`), set by `springs` in
  `sub.c`. The tyres seen end on are a separate panel behind the body.
- The shadow has its own 64x32 buffer and sprites, so it stays on the ground in a jump. It's colour 15
  of palette 3 in the VDP's shadow mode. The road map has priority everywhere, which is what keeps the
  rest of the screen at full brightness: don't remove that.
- `afford` in `sub.c` decides which pictures are drawn each frame, from last frame's timings (`BUDGET`).
- Jobs queue. The chip's interrupt (`chip_done`) starts the next one.
- Colours 2-13 only: the rival shares palette 3 with the timers.
- On screen a car is 16 sprites, 8 pixels wide each, because the buffer's tiles run down columns.

## Handling
- The car is a particle with a rudder (`step` in `sub.c`). Steering turns the wheels; turning is steering
  times distance covered; the body follows with inertia; and each step the travel comes round part of the
  way to where the car points. The last two take the same time at any speed, so they show more the faster
  it goes. That's what makes it slide, not a special case.
- In a big slide the grip halves, and comes back as the car straightens. Some of the sideways speed is
  carried round into forward speed and the rest is lost.
- The left and right wheels each check whether they're on the road (`edge`). Grass has about a third of the grip,
  a little drag and less push. With one side on it, the car gets the average and is pulled round to that side.
- With no pedal pressed the car slows, harder the slower it goes, then stops dead and stays there, on any hill.
- **Surfaces** (`surfaces` in `sub.c`): gravel, tarmac, and snow or mud. The road's look says which (`side` in each piece of the
  course, then `surf` in `Course`). Each sets which of the car's grips is used, how fast grip goes in a slide, the brakes
  and the handbrake. Tarmac throws up smoke, only when the tyres are working hard. The verge is never better than gravel.
  `set_surfaces` works it out once a race: looking it up every step cost BANKS 26 dropped frames.
- The handbrake halves the grip and turns the car half as much again.
- **Rolling over** (`roll_over`, `tumble`): it goes over once if it lands hard (`ROLL_HIT`), at least 40 degrees
  sideways and faster sideways than the ROLL setting (in 5km/h; 0 is never). It lasts 44 steps. Its travel swings
  round to where it points, for about 15% of its speed. The roll doesn't turn the car itself
  (it used to, towards the road; Sean found that odd). `my_car` lifts it so its corners roll on the ground. In the air or
  rolling it can be 50m from the road before it's put back, not 24, and after a roll too until it's been near the road.
- **Each car** has its own size, outline and pictures (`models` in `panels.h`, made from `art/cars/`) and its own
  numbers (`cars` in `sub.c`). LAG, GAS and LIFT are the turbo and what the pedal does to its turning. Changing one of a
  car's own settings while driving changes that car only, until the game is restarted. Its real length, width and axles
  are used for contact, dirt and which wheels are on the grass. Cars too long for their 64 pixels when turned past
  about 45 degrees shrink a little there, up to 10% (`car_size`).
- **Rivals** (`rivals.h`): seven, each a distance round the course, a place across it and a speed that drops for
  bends. They start 120m apart (Sean: 80m made it obvious that one had gone and another come on) and queue rather than close up, so only the nearest is drawn. The ones near us move
  every step, the rest four steps at once in turn. `touch` treats both cars as boxes: they swap speed by weight
  (MASS), and a push away from a car's middle turns it (KNOK for the rival). `show_rival` drops the rows of tiles
  hidden by a crest, to the nearest 8 pixels.
  A new rival stays hidden for a frame or two until its own picture is ready (`afford`), or the last one's would
  flash up in its place.
- **Saving** (`save.h`): the sub CPU keeps the best race, best lap and medal for each car and course (room for 12 x
  10), and writes them to the Mega CD's backup RAM on the finish line: 768 bytes, through the BIOS. The grid asks for
  them with `CMD_BESTS`. A checksum catches damage. We never format the backup RAM, as that would wipe other games'
  saves; the grid says if it can't save. Races where the autopilot was on aren't kept. Change `SAVE_VERSION`
  (`shared.h`) when old times stop meaning anything. In the emulator they're in `build/Genesis Plus GX/scd_E.brm`,
  written when RetroArch closes. Headless runs start with none, unless `--save FOLDER` is given.
- `throw_dirt`: dust comes from the driven wheels (`drives`) that we can see (`wheels_seen`, three at most), by how hard the tyres push: speeding up, slowing down or turning. A landing or a knock puffs from every wheel in sight.
  Each surface lets through a share of that (`dust` in `surfaces`, of 16): tarmac 1, gravel 7, snow 11, grass 16. No landing puff on tarmac.
  It's kept in pixels from the car, with the ground's movement worked out once for each car (`ground_by`); full 3D for every puff took 1.5ms a frame more. Rivals have thinner dust (`its_dust`), from smaller pictures past 25m.
- The numbers are `val` in `sub.c`: TURN, BODY, GRIP, KEEP, PUSH, GRAV, NOSE. They can be changed live (X, Y, Z).
  One car for now: all three on the grid drive the same.
- Handling always runs in fixed steps of 1/50 second. If the picture takes two frames, it takes two steps
  (up to four), so the car drives the same at any frame rate. Two players each get every step too.
- `springs`: the car always falls, and the ground pushes it back up, so it leaves the road wherever that
  drops away fast enough. The joints between the 4m pieces are rounded off, or each would kick it.
  The camera follows the car's height, not the ground's, so in a jump the road drops away.
- `tools/drive_test.sh` runs this code on the PC in about a second: turning at each speed with power,
  coasting and braking, and the autopilot's laps and jumps. It also drives off every
  course and checks the car isn't thrown up when it's put back. Use it for any handling change.

## Two players
- `swap()` exchanges everything marked `ME` in `sub.c` with the other player's copy. Both cars move
  every frame; roads and car pictures are done for one player a frame, in turn.
- `half_lines` writes one plane's scroll values and leaves the other's, so each half keeps its last view.

## Sound
- Car sounds (`sound.h`, sub CPU) are on the Mega CD's sample chip. `sounds.bin` (57.75KB of its 64) is copied there once, at boot, and holds every car and surface.
  Voices: engine on power, engine off power, turbo or supercharger (also the turbo's sneeze), the rival, rolling, sliding, squeal, knocks. In two-player each has four: two engine, one for
  whichever tyre noise is loudest, one for knocks, and sits to their own side.
- The gears are only heard: `rev()` makes up five from the speed. Nothing in the handling knows about them. The turbo follows the handling's own `boost`. On the start line B revs the engine.
- `rev()` and `put_voices()` are in `sub_crt.s`. In C the sound took 1.3ms a frame, now about 0.35 and 0.08 for the rival (stopwatch, emulator; `hear()` is 4,170 cycles on the harness).
  The engine's done every frame, its turbo and the tyres in turns, a rival more than 32m off every fourth frame. `rev()` knows the order of `ear` in `sub.c` and `engines` in `sounds.h`.
- That time comes out of the frame, so `NO_TIME` and `NIGHT_TIME` (`afford` in `sub.c`) came down: a car's picture waits a little more often, for the same longest wait.
- Menu and race sounds (`fm.h`, main CPU) are on the FM chip. The Z80 is stopped for good and its memory holds `fm.bin`. `fm_step()` runs 50 times a second: from the vblank interrupt in menus
  (`fm_auto`), and from `race()` once the picture has started.
- Both come from the workbench pages: change a sound in `tools/sound/`, run `node tools/sound/bake.js` (on Windows; WSL has no Node), then build. The baked files are in the repo.
- To record the game's sound: `tools/shoot.sh 3000 --wav private/x.wav`.
- Autopilot races can't set records or win medals, so those two tunes never play in a headless run unless `sub.c` is changed for it.

## Memory
| Where | What |
|---|---|
| Word RAM 0x200000 (sub: 0x080000) | the frame (`Frame` in `shared.h`), under 5KB. Holds the main program while loading |
| Word RAM +0x1800 / +0x5000 | the chip's line tables / the two car buffers |
| Word RAM +0x6000 / +0x7000 | the two shadow buffers / the banner's, and a box's beside the road |
| Word RAM +0x8000 | maps of the cars' panel pictures (15 of 32KB used) |
| Word RAM +0x10000 | art, needed for loading and after the copying test. |
| Word RAM +0x20000 | the cars' panel pictures, 94 of 128KB used by nine cars |
| Sub CPU 0x6000 | boot program and file loader. The game starts at 0x10000, stack at 0x7FFF0 |
| Word RAM +0x7000, at boot only | `fm.bin`, on its way to the Z80's memory |
| Main work RAM 0xFF8000 | main program and tables. **Nearly full**: `__bss_end` must stay below 0xFFFFF800 and is at 0xFFFFF6F8 (264 bytes). Mark anything that isn't in a hurry `SMALL`. 0xFF1000-0xFF7FFF is free |
| VRAM 0x0000-0xA7FF | tiles (1,344; `gen_game.py` prints how many are used) |
| VRAM 0xA800 / 0xAC00 / 0xB000 / 0xC000 / 0xE000 | line scroll / sprites / window / plane A / plane B |

Palettes: 0 road, 1 backdrop, 2 car, 3 text.

## Testing without a screen
- The grid is up by about frame 1400 after boot. Test scripts choose with the D-pad from there and
  press Start at 1460.
- In `retro_run.py` the Mega Drive pad's A, B, C are `y`, `b`, `a`.
- The autopilot is: hold up and press X once (back round to AUTO), then Z. X, Y, Z are `l`, `x`, `r`.
- `--ram FRAME:ADDR:LEN` prints main CPU memory. The `cost` symbol in `build/main.sym` holds the
  sub CPU's times (30.72us units), main CPU % busy and dropped frames.
- `retro_run.py` also runs under Windows Python with RetroArch's own core
  (`C:/RetroArch-Win64/cores/genesis_plus_gx_libretro.dll`), to check exactly what Sean sees.
- `cost.sh` runs the courses side by side; `CARS=2` adds the rivals (the game's default; `cost.sh`'s is 1) and `WIDE=12` widens the road (from Windows set `WSLENV=CARS:WIDE`).
- `tools/road_truth.py` compares the road with true perspective from the same cameras and saves the worst
  frames as pictures. Use it for anything that looks odd in the distance: it shows what should be there.
- `tools/road_bench.py` times the road on the 68000 harness and checks its output against a saved
  reference. Save one before changing `road.s` or `roof.h`.
- `tools/car_bench.py` times the car's set-up by routine on the harness, and can check its jobs against
  a saved reference.
- The tests page: press C on the grid (about frame 1410), then down and Start.
- `cost.sh` with the autopilot never drives wildly. Use `slide_test.sh` as well.

## Traps found in step 2
- The VDP loads its line-interrupt counter at line 0, so the setting for the first interrupt must be
  written before then, not just before that interrupt. `view_end` does it.
- The VDP's "in the border" flag is always set while the screen is off. Use the line counter.
- In tilted views the main CPU is short of time between frames, so the timer rows are redrawn in turn.
  `cost.sh` prints the line it was ready by.
