# Mega CD rally game: design

Working title "Mega rally". Step 1 of the plan (the grid and the floor) is built. This merges the notes from a
chat on 25 December 2026 (the original `README.md` of `mega-cd-rally-notes.zip`) with Sean's
direction from 27 December, and what the Ascent spike taught us about the hardware.

## The pitch

"It's Sega Rally for Mega CD. Obviously it's a super scaler, but it feels like a 3D rally
game." People who know Art of Rally should see where the camera and some of the graphics
came from; people who don't should just think of Sega Rally.

- **References:** Sega Rally (the obvious comparison), Art of Rally (camera position, certain
  graphical elements), Outrun (changing what's left and right of the course), Batman Returns
  on Mega CD (fast, responsive driving levels, but cornering feels like strafing; we want
  cars that face a direction on a real track model). References for feel only: no assets,
  names, logos or levels from any of them.
- **How the hardware is used:** the Mega CD is a sprite manipulation engine for the Mega
  Drive. The Mega Drive's planes and scrolling draw the world; the Mega CD's graphics chip
  (and/or its 68000) draws the cars, maybe some trackside work. PCM audio is likely. The CD
  is a "massive cartridge at zero cost": lots of pre-rendered frames (Blender renders from
  many angles are cheap), swapped in as needed.
- **Lots of effects, probably one per level,** plus a lot of play with the palette and with
  how the ground feels against the car.
- **Frame rate:** PAL only, 50fps target (Sean's call, 27 December), 25 acceptable. Performance
  matters. Sean has asked to be pushed back on (see "Pushback" below).
- **Two players** is required, but not at the expense of one player.

## Sean's calls so far

From the first chat:
- Slightly high camera, not behind or inside the car (Art of Rally's camera is the model).
- A canopy seen from above instead of tunnels, thick enough that trunks aren't needed, with
  only a few gaps. The gap varies (wide in places, both sides almost touching in others) and
  opens like a zip, wider further up the course. The canopy stretches a little vertically as
  it nears the camera.
- Cornering has to feel 3D.
- The player's car is always the same 3D model, never swapped for another method. Boxy is fine.
- The cars are a personal collection, not an accurate series (`docs/cars.md`). First three:
  037, Quattro, Metro 6R4.

From 27 December:
- **Floor experiments first:** the look of hills and banks. Try changing the tilt of the
  plane (column scrolling) by different amounts along the track, to find how far it can go
  before the screen edges distort too much. Try changing what's left and right of the
  course, like Outrun.
- **Top layer alternatives:** maybe canopy, maybe vertical things (sparse pine trees,
  buildings) with tiles swapped as they get closer and change perspective.
- **Stage effects to try** (roughly one per stage):
  - dusty or snowy stages with fog, and maybe "particles" (some sort of screen-layer noise)
  - a sunset stage with long shadows
  - night with headlights using shadow/highlight mode: a triangle in front of the car up to
    the brow of the next hill at full brightness, maybe a highlighted section where the two
    beams overlap
  - a dusty stage where the car kicks dust up, or a wet one where it splashes
  - maybe a car reflection on a stage that runs past fjords
- **Arcade mode is the one-player game:** a grid of cars against courses, where the player
  tries to get gold with every combination. Build it early, because it doubles as the debug
  launcher. A championship (seasons, leagues, upgrades) might come later, then some sort of
  two-player.
- **You get gold by winning.** There are CPU rivals, met one at a time on a sort of schedule as
  long as you keep overtaking, like Sega Rally (see "Rivals" below).
- **Cars are printed paper craft:** flat panels with a picture on each (windows, lights, livery),
  not flat-coloured polygons. This was always the intention. The pieces are two sides, back, boot top, rear window, roof, windscreen,
  bonnet, grille, underside, and four wheels that spin. That's 14 pieces, of which about 8
  normally show (one side, back, boot, rear window, roof, bonnet, two wheels).
- **No browser sandbox.** Experiments go straight onto a disc, launched with `run.bat`.
- **Handling comes before the top layer.**
- **First verdict on the floor (27 December, before the turning changes):** the course reads as a
  real 3D plane and turning feels like changing direction, not strafing. Hills and roadside
  changes work. Camera height about 12-13 on the CAM setting (6-6.5m).
- **The car must be free to turn as far as the player likes.** Rallying is close to racing a
  hovercraft: sometimes turning far beats slowing down. A limit on turning is what makes a game
  feel like an old superscaler.
- **Second verdict (27 December, with free turning):** the visual feedback from cars and cornering
  is right, and that's what matters for now. The game feel isn't there yet (step 3).
- **Tilt is a per-course option, not a standard effect** (Sean's call). About 5 on the TILT
  setting looks right (up to about 4.5 degrees). A course that uses it must save about 5ms of sub
  CPU time elsewhere. The cost is the same at any angle, and is only paid while the view leans.
- **The camera's direction is limited, the car's isn't** (Sean's call): the camera stays within 35
  degrees of the way the course runs. Past that the near road doesn't fit the plane and breaks up.
  What matters is that the car moves like 3D.
- **Leftover jank is solved by level design** (Sean's call): it only shows when a turn is too tight
  or the car gets too far from the course. So course rules: avoid very tight bends, or hide where
  they turn away (a crest, trees, buildings), and keep the car near the road with barriers, banks
  or scenery. The test courses' tightest bends are 27m radius on the rings and 13-14m on ROADSIDE
  and MIX. The exact limit isn't settled.
- Each tilted course picks its own amount, and can have its artwork adjusted to suit.
- Camera height is probably 12 (6m). Sean suggests offering it in an options screen.
- The front wheels should visibly turn when steering (done with the printed car, step 2).
- **Two-player mode can be track only** (no canopy/top layer plane), if that's what the
  window-masked vertical split needs. Sean finds that acceptable (27 December).
- **Third verdict (27 December, printed car and split):** two-player looks great, and the car turning in
  any direction feels much nicer. Asked for and built: depth on the car (the far end is smaller), slower
  turning at speed so braking helps you turn, a turning bonus while braking, the body pitching on its
  springs, air over humps (steering turns the car but not its path, wheels hang down), and a
  half-bright shadow.
- **Fourth verdict (27 December): step 2 is finished.** The suspension and wheels are a big win and part
  of the game's own feel. Jumps felt like being sprung off a crest, not driving off it (changed since).
- **Handling, Sean's model for step 3:** a particle with a rudder that you turn and push. Turning is
  steering times distance, so it's faster at speed until inertia takes over. The car's travel is a blend
  of where it points and where it was going. The aim is a 4x4 on loose dirt: round a tight bend, losing
  momentum, then off in the right direction as the wheels find grip. Get one car right first; then
  the same numbers make different cars and surfaces.
- **Stretch goal: a chase mode,** player against CPU: a short track where the player tries to catch the
  CPU driver's car.
- **Two-player options,** in order of preference: vertical split (seeing far matters more
  than seeing wide in a racer), horizontal split, or a chase mode with one screen and two
  cars until one gets too far ahead.

## Suggested, not settled
- Forest rally over Wipeout-style or bikes: sliding shows off rotated cars, organic edges hide
  scroll steps, and the canopy belongs there.
- Track on plane B, canopy/top layer on plane A, the Mega CD side spent on cars, furniture
  and projectiles.
- Staggered starts, so the player is mostly alone and one car gets most of the drawing budget.
- Long Quattro in the first three, short S1 later.

## Road
1. Draw the road down the plane at every width it needs.
2. For each scanline, work out the depth and the road width there, then use vertical scroll
   to pick the matching source row.
3. Use that line's horizontal scroll to place it.
4. On sharp bends, pick a wider row so the road doesn't pinch.

Limit: each scanline shows one slice of road. Bends can run off the side of the screen, but a
hairpin can't be seen doubling back, and the camera can't spin right round. The top layer can
hide some of this.

Hills: changing which source row each scanline picks (and skipping or repeating rows) gives
crests and dips, Outrun-style. Banks: column tilt (below). Roadside variety: the road art can
carry different verges, and the roadside can switch between drawn variants as the track goes
(Outrun swaps scenery sets along the course).

## Canopy / top layer
**Built 30 December as FOREST, not the way the notes below say.** Third version: a carpet of overlapping treetops, with the skew reversed in the art as Sean
asked (how-it-works.md, "The canopy"), and trunks and branches showing between them. Sean: "this is the system". Measured (Genesis Plus GX, about 1,500 frames): the road and canopy take 10.3ms of sub CPU, main CPU 44%, no dropped
frames on autopilot alone or with rivals, 63 when thrown about (MIX: 143). No tilt on the same course.
**31 December: PINES and solid trees.** PINES is the same system with a side-on pine (a stand-in, drawn by Claude) on snow: a new tree is only a picture and a line
of settings. The trees are now solid, and a hard hit knocks the car into a flat spin (Sean's idea; how-it-works.md, "Hitting the trees"). Emulator, with rivals:
PINES 17.2ms average and 19.3 worst of sub CPU, no dropped frames on autopilot. A spin there runs at 25fps on purpose; FOREST's spins stay at 50.

**Buildings: not this way** (Sean, 31 December). The carpet won't work for them. Instead, later: flat panels, and boxes showing three sides, drawn by the graphics chip like the
cars' panels, as an occasional trackside feature. Build a test and measure it: it competes with the two cars for sub CPU time, video memory (a car is 64 tiles;
FOREST leaves 13) and copying (2KB a picture). A box is at most three panels, against about eight for a car.

The first ideas:
- A normal scrolling map, with new rows written in at the far end. Each row carries its own
  gap width.
- Unzip: draw the gap wider further up the course. Scrolling alone then makes it open at every
  point on screen, with no extra work. Closing is easier, because narrowing into the distance
  is what perspective does anyway.
- Avoid widening in place by a pixel per frame. Both sides share one scroll value per line, so
  that means redrawing edge tiles. Skewing moves the gap but doesn't widen it.
- Scroll it faster than the track, so it reads as higher up. Keep the vertical stretch under
  about 2x.
- Optional: a few overhanging branch sprites at the gap edges, scaled by the Mega CD chip.
- Alternatives to try: sparse pines or buildings as sprites or tiles from pre-rendered angle
  sets, swapped as they approach.

## Tilt
Column scrolling can lean the track in turns. One pixel per 16-pixel column is about 3.5
degrees, two is about 7. The first chat suggested stopping around there; Sean wants to find
the real limit by experiment, and to vary the amount along the track. Sprites need the same
offset so they stay on the road.

## Handling and camera
Strafing comes from locking the camera to the track direction. Instead:
- The track is a centreline with position and heading.
- The car has its own world position, heading and velocity. Heading and velocity can differ,
  and that difference is the slide.
- The camera follows the direction of travel, not the car's nose, leaning up to about 27 degrees
  towards where the car points, and swings in late. (The first build followed the nose, which
  meant the car could never look more than about 17 degrees turned.) It pivots around the car, so
  the road swings beneath it.
- Tyres push sideways only up to a limit, so a car turned across its travel slides until grip
  and engine pull it round. That limit, engine power and turning rate are the three numbers per
  car so far.
- Handling outputs yaw, pitch and roll from day one, so the car drawing method can change
  without touching the feel.

One model for every car, with a few numbers each: weight balance, resistance to rotation,
front/rear drive split, grip per surface, throttle lag. Good test: the same gravel hairpin
should need three different techniques for the first three cars.

## Drawing the cars
- A printed paper-craft car: 10 body panels and 4 wheels, about 8 visible at once. Each panel is
  a small picture that the graphics chip skews into place in a 64x64 buffer, with full yaw,
  pitch and roll, including rollovers. A wheel spins by rotating its picture.
- The chip draws affine lines, which suits flat panels this small. Ascent proved the
  transparent-surround and underwrite tricks (`docs/lessons-from-ascent.md`). It needs 2M Word
  RAM. The sub CPU works out the panel corners and the chip's line tables.
- Cost: see "Step 2 results".
- Fallback: Blender renders at many headings and pitches, streamed from the CD.

## Rivals
- **Sega Rally, for comparison:** three stages in a row, each starting in the position you
  finished the last, with checkpoints against a time limit. One source says first place can't be
  reached on the first stage. How it paces its cars wasn't found. Our grid squares are single
  races, so each must be winnable on its own.
- **Suggested:** the player starts last, with rivals already spread out along the course. Each
  rival is just a distance, a sideways offset and a pace until it's near enough to draw.
- Rivals keep their order and stay further apart than the player can see, so at most one is
  drawn. Drive well and they arrive on a schedule; drive badly and they pull away or re-pass.
- Fixed paces, no rubber banding at first. The leader's pace then sets how hard gold is, and
  can be tuned for each car and course pair.
- Agreed 27 December: eight cars to start with, then judge by feel. It's close to Wipeout's
  system (spaced-out overtaking), but strictly one rival at a time. Wipeout's front-runners
  also get a very fast start, so the grid looks like a real race before it spreads out.
- Agreed 29 December: silver for second, bronze for third. On contact both cars are pushed apart. Sean may want
  ours to act heavier, or rivals to turn more when knocked: the MASS and KNOK settings.
- Built 29 December: best race, best lap and medal are saved for each car and course. On the grid only the chosen
  car's column shows times; the others show just medals, so nine cars fit (Sean's idea).
- Built 29 December: at the default PACE the leader's race takes 86s (FLAT RING, BANKS), 96s (CRESTS), 125s
  (ROADSIDE) and 135s (MIX). The autopilot comes 4th to 6th.

## The first finished stage (agreed 31 December)
In order: 1. start line, countdown and finish (built 31 December); 2. a banner over the line, the first test of trackside panels (built 31 December, and kept: see below); 3. a proper course;
4. final art; 5. sound, with CD music and each stage loaded up front. All the test maps will be replaced (Sean), so don't tune them.
**What the banner cost** (emulator, whole autopilot races with rivals, about 6,000-8,000 frames; dropped frames with it / without it): FOREST 11/2, PINES 27/19, SNOW 3/3, CRESTS 6/6, BANKS 35/1,
MIX 94/84. So about 3 a lap in FOREST, 11 on BANKS, where the view is tilted. One flat panel facing us is affordable; the limit is copying to video memory, not drawing. A box
beside the road would need its tiles (up to 128) and copying at the same time as two cars.
**Order changed (Sean, 31 December):** no proper courses yet. Finish the development first, tweak until it's fun, then make courses, cars and final art together. Now: the alternatives to canopies.
Snow, rain and fog, second go (build 16; Sean: "looks great", "we can call weather done"). The first put them on plane A; Sean: fog should be the palette changed line by line, with dither in the maps, the sky all fog colour and rivals fading too, and
snow a starfield, "neither of these should be like a canopy". Built that way. Emulator, whole autopilot races, dropped frames now / first go: rain 6/10, fog 8/7, snow 1/4. The main CPU is about 75% busy with snow or rain, 53% with fog alone.

Boxes, boards and tyres beside the road (build 17, 1 January 2027, waiting for a verdict): on FLAT RING and CRESTS, in several sizes. Emulator, autopilot, several whole races each:

| | Dropped frames, FLAT RING / CRESTS | Sub CPU, to work out where it is | New pictures a second: our car | the rival |
|---|---|---|---|---|
| nothing | 1-3 / 4-6 | | 36 / 29 | 19 / 24 |
| a box or board | 1-2 / 2-3 | 0.7ms, and its drawing | 26 / 22 | 14 / 20 |
| tyres round a bend | 3-5 / 6-8 | 1.8ms | 24 / 19 | 13 / 15 |
| both at once | 0-3 / 4-6 | 2.5ms, and its drawing | 16 / 13 | 9 / 10 |

(The pictures are over the stretches where both can be seen. The box itself gets 16-18.) So one or the other on a stretch, not both, above all where there's a rival to pass. Memory for their pictures is used up: more needs loading per course.

Build 18 (1 January 2027, waiting for a verdict). Sean on 17: "looks good", with far things drawn over near ones when off the course: fixed. Boxes and tyres in fog (CHANGING), and new dust for both cars. Emulator, autopilot, dropped frames in about a minute and a half of racing
with nothing / boxes / tyres / both: FLAT RING 3/1/3/3, CRESTS 7/9/3/13, CHANGING 6/13/29/79. So in fog, one or the other. BANKS now drops 29 and FOREST 19 (were 0 and 1), from the extra dust.

Build 19 (1 January 2027, waiting for a verdict). Sean on 18's dust: "a lot better", but too much, above all on tarmac; it should go from nearly none there to the most on the loosest. Done: puffs in the air on average (emulator, autopilot) gravel 3.0, snow 2.7, tarmac 0.4.
Night with headlights is in, as the course NIGHT. Emulator, about a minute and a half: 21 dropped frames with nothing beside the road, 32 with boxes and boards. Tyres as well dropped 137, so it has none.

Build 20 (2 January 2027, waiting for a verdict). Sean on 19's night: "looking good". Asked for hills, the light cut off at crests, the beam to swing right round in a spin, and rear lights that look on. All in, with a glare when the headlights face us.
NIGHT has hills now. Emulator, about a minute and a half: 36 dropped frames with nothing beside the road, 100 with boxes and boards (19, without hills: 21 and 32).

Build 21 (2 January 2027). Sean: the hard, stepped edges are fine, the light over crests "works really well", and the rear lights look good. Night is done. Sean on 20: the lamp sprites slid about, no air on the hills, the light flickered at crests, and the black dither on the beam's edges didn't work. Now the red is brighter in the car's own colours, NIGHT has three jumps
(2 to 2.8m up at two of them; harness, autopilot), the cut-off slides, and the edges are hard. Emulator, about a minute and a half: 57 dropped frames with nothing beside the road, 96 with boxes and boards.

### Sound and loading (talked about 1 January 2027; car, menu and race sounds are in build 22)
- Sean wants music from the CD, realistic car noises from the Mega CD's sample chip, and the PSG for menus and the like. Those don't get in each other's way: the chip has its own 64KB and eight voices.
- The chip: eight voices, 8 bit, each with its own pitch, volume and left/right, up to about 32.5kHz. 64KB is 2 seconds at that rate, 4 at 16kHz, so engines are short loops. The menus can use it too, as nothing's racing then.
- Menus: Sean wants a 90s Sega arcade feel, perhaps from the FM chip; Virtua Fighter is the reference. Its arcade board played samples (two MultiPCM chips), and used its FM chip, a relative of ours, only as a timer.
- The one clash: the disc can't be read while it plays music. So each course loads everything first, then the music starts. That suits loading art per course too.
- Sound workbenches (2 January 2027; both rounds accepted), private artifacts with their source in `tools/sound/`:
  [engines and tyres](https://claude.ai/artifact/GDxWwi2hkSLPPrSLz9KitG), with a 64KB counter, and [FM menu sounds](https://claude.ai/artifact/U69ZHxC9yoX8p1Mc8hYyzg).
  Their chip models match Genesis Plus GX sample for sample (`tools/sound/check.sh`).
- Sean's calls on round one: the made engines and tyres beat the recordings ("sound fine and loop better"), so the recordings are gone and nothing needs a credit. Music will probably be CD audio, but he loves the FM tune ("genuinely an option"), so there are now five.
  Menu sounds all lean on the brass stab: chord-like, a hint of noise, a bit brighter but not whiny or tinny; choosing ends up. Countdown longer, and go is the same sound higher. Lap is New record's instrument, less triumphant.
- Sean's calls on round two (2 January): "menu and race fm sounds are spot on now"; "engines sound great too", all nine fit their cars, so none are merged; Choose A. "The music sounds great", but probably not for this game.
- In build 22: all nine engines, tyres on every surface, knocks, gear changes, turbo and supercharger, the rival with distance, side and doppler, and the FM sounds. How it works: how-it-works.md, "Sound".
  Cost (emulator, `cost.sh` with rivals, 1,400 frames a course): dropped frames over the ten courses went from 108 to 149. NIGHT is the worst, 27 to 44. Thrown about by hand (`slide_test.sh`, about 1,050 frames): FLAT RING 0 and 0, NIGHT 64 to 99, MIX 37 to 44.
  Sean on build 22 in the game: no sound when the grid first appears, left and right the same as up and down (both done in build 23), "rest was fine".
  The page's Title, Change, Not allowed, Car picked and Pause sounds are on the disc, with nothing using them. Music isn't in.
- Stereo costs no voices: each voice has its own left and right level, 0 to 15. Nothing else but pitch and loudness, so filters and the like have to be in the loop, or faked by fading between two.
- Engines: seven of the nine cars are fours, the Quattro a five, the 6R4 a V6 (its uneven firing is a guess). None is a straight six. Each car has an on-power and an off-power loop, 4 to 5KB the pair.
  All nine cars, every surface and every knock come to 57.75KB of the chip's 64, loaded together (the page's count); merged to five engines 39.5KB. One race alone is about 18KB.
- Freesound and OpenGameArt don't allow Claude's tools in their robots.txt: Sean would have to fetch from those by hand.
- What's full is video memory and Word RAM. Program RAM has about 320KB free, for art and sounds waiting to be used.
Others offered: rock walls (the canopy's method), night with headlights, long shadows, wet road reflections, dust behind rivals, small roadside signs and people, a helicopter and its shadow.

Other stages' effects, one each, as first planned: fog painted into the road's narrow (far) rows; falling snow or dust on plane A, in place of a canopy; night, the same;
sunset colours with long shadows on the road; a wet road or fjord with the car upside down below it.

## Screen layout and timers
- Race time and lap time are always on screen (Sean's call: racing games are sports games, and
  sports need stats). So courses are circuits with laps. Whether there's also a countdown clock
  with checkpoints is still open.
- Of the 28 tile rows: 2 blank at the top, 2 for the timers, 22 for the view, 2 blank at the
  bottom. The blank rows are switched off, which adds 32 lines of fast VRAM copying per frame.

## Pushback and open questions (from the Claude that set this folder up)
1. **50fps is plausible for the Mega Drive side, and the budget is DMA, not CPU.** Ascent
   measured about 10.9KB in one PAL vblank in H32 (emulator); H40 should manage about 13KB
   (estimate, scaled by line rate). Scroll tables, sprite table and palette changes take about
   1.5KB. A 64x64 car frame is 2KB. Every "swap the asset as it gets closer" idea draws on
   that one budget. Measure the real number on a disc early.
2. **Per-scanline vertical scroll costs the main CPU a line interrupt on every line** (the
   hardware has no per-line vertical scroll table). That's the floor technique's tax: roughly
   100+ cycles each (estimate) on a 152k-cycle frame at 50fps, and it has to coexist with vblank DMA.
   Let the sub CPU compute the scroll tables and hand them over; the main CPU just plays them.
3. **Vertical split-screen: one plane per player, masked by the window.** Horizontal scroll is
   per line (or per 8-pixel row) across the whole screen width, so one plane can't curve its
   left and right halves differently. But each player can have a plane: player 1's road on
   plane A, player 2's on plane B, each with its own per-line horizontal scroll and one
   vertical scroll value per line (two writes a line, cheaper than column mode). The window
   plane, which is screen-fixed and replaces plane A in a region set at 16-pixel boundaries,
   covers the right half with transparent tiles, so only plane B shows there; on the left,
   plane A's opaque road covers plane B. Because both players are on the same course, both
   planes share the road tiles, and the two plane map addresses may be able to point at the
   same map while both cars are within the course span it holds (separate maps once they're
   further apart). Costs: no plane is left for the canopy/top layer in two-player mode (use
   sprites, or stages without it), and both halves share the per-line sprite limit (20
   sprites, 320 sprite pixels a line in H40). Column mode is one setting shared by both planes (only the scroll
   values are separate), so tilt would put both players in column mode together: test it. The window behaviour is from memory: test it on a disc early. Horizontal split
   (each half owns its lines) and chase mode remain the simpler fallbacks.
4. **"Massive cartridge" is per stage, not random access.** RAM holds about 830KB at once
   (program RAM 512KB, Word RAM 256KB, main RAM 64KB) plus 64KB VRAM and 64KB PCM RAM. The CD
   reads at about 150KB/s with slow seeks. CD audio music is free on the CPU but blocks data
   reads while it plays. So: either load each stage up front and play CD audio, or stream
   during a stage and make the music PCM/FM. Decide before designing stage sizes.
5. **Night headlights:** in shadow/highlight mode, a pixel is shadowed when both planes are
   low priority there, and a blank high-priority tile on plane A cancels the shadow. So a
   screen-fixed beam could be a triangle of blank high-priority tiles on plane A (8x8-stepped
   edges), with highlight/shadow operator sprites (palette 3 colours 14 and 15) softening the
   edges or making the overlap brighter. Operator sprites count against the sprite limits. On
   the road plane itself the priority bits scroll with the art, which doesn't suit a beam.
6. **Fog and dust:** per-line palette changes (in hblank) can grade colours with distance;
   CRAM writes mid-screen can show dots on real hardware. "Particles" fit as sprites or a
   scrolling noise layer.
7. **Reflection:** a vertically flipped car sprite with a darker palette is nearly free.
8. **PAL only, 50Hz** (settled 27 December). Sean's console isn't switched.
9. **Real car names:** fine in a free fan game, but keep liveries original and avoid
   manufacturer logos.
10. **Roadside variety is limited by plane height, not VRAM.** Four full sets of road rows took
    only 354 tiles (11KB) with the simple placeholder art, far less than first estimated. But a
    512-pixel-tall plane holds just four sets, and light/dark speed bands use two of them, so
    there are two roadside looks at once. More detailed art will use more tiles.
11. **Tilt works at 50fps, at a price** (measured, see "Step 1 results"). It also needs the left
    16 pixels hidden, because column scrolling garbles them.
12. **Difficulty belongs to each car and course pair,** not to the course, or the wrong car for
    a surface can never win gold. The leader's pace is the number to tune.

## Step 1 results (measured 27 December, Genesis Plus GX, PAL, autopilot)
| | Flat or hilly road | Tilted road |
|---|---|---|
| Sub CPU, per 20ms frame | about 11.5ms, worst 13.5 | about 16.5ms, worst 18 |
| Main CPU busy | 32% | 61% |
| Dropped frames | 0 | 0 |

- Wild driving on the hilly, tilted course (`tools/slide_test.sh 4`) dropped 1 frame in about
  1,100. The two flat-view courses tested the same way dropped none.
- **What that leaves for the car:** about 6ms of sub CPU time on a flat road, but only about 2ms
  on a tilted one. The road code must get faster before step 4 (most of it is still C).
- The sub CPU starts each frame while the main CPU is still copying the last one out of Word RAM.
- **Different left and right roadsides leak on sharp bends.** The plane is 512 pixels wide and
  repeats, so when the far road swings well to one side, the opposite roadside shows at the
  screen's edge (water beyond the cliff). Same look both sides, or matching far colours, hides it.
- **A 4m car needs 64 pixels** once it turns side-on, which limits it to 16 pixels a metre: about
  28 pixels wide from behind. A bigger car needs a bigger buffer.
- The plane is too narrow for a road that's close, wide and off to one side. Each such line keeps
  its visible edge exact and moves the unseen edge out of the way (`odd_line` in `sub.c`).
- An earlier version drew the road from any angle, even side-on and backwards. It broke up near
  the camera, so the camera limit replaced it (it's in git, commit 2ee1843, if ever needed).
- Going more than 24m off the road puts the car back on it. That's a stand-in: it's abrupt.
- A distant hairpin can show as a small mound, because each line can only show one slice of road.
- The road tiles are high priority so they cover the sky, which means cars must be high priority
  too. A canopy stage will need this rearranged, and so will shadow/highlight stages.
- On a Mega SD (30 December) Sean saw nothing wrong in races. Colour dots, column scroll timing and frame drops have not been checked there specifically.

## Step 2 results (measured 27 December, Genesis Plus GX, PAL)
**Copying into video memory, per frame:** 21,120 bytes from the vblank (line 224) to line 15, or
24,320 if it starts at line 208. Work RAM and Word RAM are the same. We use about 3.5KB with one car
and 5.5KB with two, so there's plenty for trackside art.

**The printed car** (9 or 10 panels: shadow, body, wheels), one picture a frame:
- Set-up on the sub CPU: about 4.9ms, worst 5.8. Drawing on the graphics chip: about 4ms, worst 4.8.
- The chip draws while the sub CPU works out the road in its own memory, so the sub CPU never waited.
  Emulators don't slow the chip when both use Word RAM; this order mostly avoids that anyway.

**The road** went from about 10ms to about 7ms by hand-writing its loop (`road.s`). Its output is
identical to the C version's on 500 test frames.

| Sub CPU per 20ms frame, average / worst | One car | With a rival |
|---|---|---|
| Untilted courses | 13ms / 15, no drops | 17ms / 20, no drops (ROADSIDE: 23 in 1,500 frames) |
| BANKS (tilted corners) | 18ms / 19.4, no drops | 23ms / 25.5, half the frames drop |
| MIX (tilt and hills) | 18ms / 20.4, 21 drops in 1,500 | 23ms / 26.5, half drop |

- So: **keep rivals out of tilted corners** (already the plan), or draw the two cars in turn at 25fps.
- Next saving, if needed: the car set-up is still mostly C.

**Two players** works: player 1's road on plane A, player 2's on plane B, the window hiding plane A on
the right half and also holding the timers. Each half is redrawn at 25fps, in turn, on a 50fps
screen; both cars move at 50. About 14ms of sub CPU and 41% of the main CPU. Costs and gaps:
- No mountains, just a sky colour, because both planes are roads. No tilt.
- Each player sees only their own car so far. Drawing the other one needs more time.
- A car near the middle could poke into the other half: sprites aren't cut off by the window.

**After Sean's third verdict (27 December, same emulator).** Perspective, a sprung body, separate
wheels and a real shadow raised one car's set-up to about 6.1ms (7.1 worst). Car pictures now share
whatever time a frame has left: when it's tight a picture is drawn in two parts over two frames, while
the car's position still moves every frame. Dropped frames in about 1,500, autopilot:

| | One car | With a rival |
|---|---|---|
| Untilted courses | 0 | 2 to 13 |
| BANKS and MIX (tilt) | 0 | 0, but pictures redraw less often |

So tilt and rivals can now mix. This replaces the "keep rivals out of tilted corners" rule above.
Tilt costs about 4.5ms a frame (20 columns x 88 values) and a longer road, and a second car about 6ms.
In a tilted corner with a rival, each car's picture changes about 12 to 25 times a second (estimated).

**What effects cost** (sub CPU, of 20ms; emulator). Add new effects here as they're measured:

| | ms |
|---|---|
| Road, one view | 6.2-7 (up to 9 on MIX) |
| Handling, one car, with left and right wheels on their own ground and the dirt they throw up | 1.5 (it was 1.1 without) |
| One printed car, every frame | 6.1 (half that at 25fps) |
| Tilt | 4 more for its tables, 0.5 more road; main CPU goes from 36% to 60% |
| Seven rivals, contact, and placing the one in sight | 1.0 |

(The brown dashes down the left of tilted views are fixed: `CLEAR` in `gen_game.py`.)

## Step 3 results so far (measured 28 December, Genesis Plus GX, PAL)
- **Dropped frames in about 1,500, autopilot:** one car 0 on every course. With the real rivals 1, 2, 0, 5
  and 42 (MIX, tilt and hills together). Average sub CPU 14.5-15.8ms of 20 with one car, 15.8-16.8 with a rival (29 December).
- **Smeared road under the horizon** (Sean's video, 29 December): a road going sideways up or down a hill was
  drawn far too wide. Fixed and checked against true perspective with `tools/road_truth.py`.
- **Rolling over** (Sean's idea, 29 December): turn too hard over a big jump, land sideways, and the car rolls once
  and drives off the way it faces, a little slower. It shows off the 3D car and gets people back on course. It
  draws no more panels than an upright car. On MIX, rolling again and again, it dropped 11 frames in about 1,500
  alone and 42 with the rival. The autopilot never rolls.
- **Dirt from the wheels** says how loose the grip is: more when sliding, spinning up, braking, on the
  handbrake, landing or on grass. Eight bits a player, 16x16, four frames, thrown from each wheel in turn and
  left where they fell, so the trail shows where the car is really going. Copying nothing each frame, it costs
  about 0.4ms with the wheel surfaces. The limit is sprites on a line (20): car and shadow use 10.
- **Wheels on different ground:** left and right only. Grip and drag are averaged, and the side
  on the grass drags the nose round to it. Which wheels are driven, and limited slip or open, can come later as
  a number per car.
- **Road width** is a live setting (WIDE, metres). Now 10; it was 8. Dropped frames on BANKS and MIX with one car:
  10m 0 and 8, 12m 2 and 38, 13m 68 and 38; none on untilted courses at any width. (Measured before the last
  small changes; MIX is now 3 at 10m.) So 10m everywhere, wider where there's no tilt.

- **Surfaces** (30 December): full right for 1.5s from 80km/h, on power, slides up to 22-70 degrees on gravel, 13-28 on
  tarmac, and on snow 31-48 with four- or front-wheel drive, 49-75 with rear. Gravel is unchanged. A course has two looks at
  most, so two surfaces (Sean: fine, courses will be designed around it), and its own palette (Sean likes different maps to
  have different ones). Dropped frames in about 1,500 with rivals: 0, 2, 0, 1, 50, and 5, 2, 4 on the three new courses.
  Sean: "the different surfaces feel tight. good work". It runs on Sean's Mega SD too, after a fix to the start-up (dev-setup.md, "Mega SD").

## Where to start (agreed order, 27 December)
Everything runs on a disc from the start, launched with `run.bat`.
1. (Done.) Arcade grid and floor: a plain cars x courses grid that starts any pair, with test courses
   for hills, tilt and roadsides. Pad controls change the settings live, and an on-screen
   readout shows the cost. Find the tilt limit by eye.
2. (Done.) Measurements on the same disc: line interrupt cost, DMA per frame, the window-masked
   two-player split, and the graphics chip drawing 8 printed panels, for one car and for two.
3. Handling and rivals: 037 and long Quattro on the same gravel corner; then the Metro. CPU
   rivals to overtake, finishing positions, medals, and saving to the Mega CD's backup RAM.
4. Printed paper-craft car: a first version is in (spinning wheels, steering front wheels, any
   angle). Left: a proper model and livery for each car.
5. Top layer: (done) forest and pines, solid. Trackside panels, boxes and tyres, measured (build 17).
6. One finished stage with one effect and sound, then more stages and cars.
7. Later: two-player, and maybe a championship.
