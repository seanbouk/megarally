# Mega CD rally game: design

Working title "Mega rally". Nothing of the game is built yet. This merges the notes from a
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
- **Frame rate:** 60fps is the goal, 30 acceptable. Performance matters. Sean has asked to be
  pushed back on (see "Pushback" below).
- **Two players** is required, but not at the expense of one player.

## Sean's calls so far

From the first chat:
- Slightly high camera, not behind or inside the car (Art of Rally's camera is the model).
- A canopy seen from above instead of tunnels, thick enough that trunks aren't needed, with
  only a few gaps. The gap varies (wide in places, both sides almost touching in others) and
  opens like a zip, wider further up the course. The canopy stretches a little vertically as
  it nears the camera.
- Cornering has to feel 3D.
- If cars are polygons, they are always polygons. Boxy is fine.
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
- **Two-player mode can be track only** (no canopy/top layer plane), if that's what the
  window-masked vertical split needs. Sean finds that acceptable (27 December).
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
- Camera yaw lags behind the car's heading. The camera pivots around the car, so the road
  swings beneath it.
- Handling outputs yaw, pitch and roll from day one, so the car drawing method can change
  without touching the feel.

One model for every car, with a few numbers each: weight balance, resistance to rotation,
front/rear drive split, grip per surface, throttle lag. Good test: the same gravel hairpin
should need three different techniques for the first three cars.

## Drawing the cars
- Preferred (first chat): real flat-shaded polygons, around 30 per car, drawn by the Mega CD's
  68000 into a 64x64 buffer. Full yaw, pitch and roll, including rollovers.
  Estimate from Ascent's measured unit costs (not measured for a car): projection about 930
  cycles a vertex, polygon edge setup about 780 cycles, about 62 a span, about 14 a pixel. A
  64x64 car with about 15 visible faces comes to roughly 100-150k cycles, 8-12ms on the sub
  CPU. That's one car at 60fps or two at 30 on paper. Time it on the harness first.
- Also possible: about six textured quads, skewed into place by the graphics chip. Ascent
  proved the chip's transparent-surround and underwrite tricks (`docs/lessons-from-ascent.md`).
- Fallback: Blender renders at many headings and pitches, streamed from the CD.

## Pushback and open questions (from the Claude that set this folder up)
1. **60fps is plausible for the Mega Drive side, and the budget is DMA, not CPU.** At 60fps
   NTSC there's roughly 7KB of vblank DMA a frame (PAL more, and blanking unused border lines
   adds more). Scroll tables, sprite table and palette changes eat into it, leaving perhaps
   4-5KB for swapped tiles: about two 64x64 car frames (2KB each) and a little trackside art
   per frame. Every "swap the asset as it gets closer" idea draws on that one budget. 30fps
   doubles it. Measure the real number on a disc early.
2. **Per-scanline vertical scroll costs the main CPU a line interrupt on every line** (the
   hardware has no per-line vertical scroll table). That's the floor technique's tax: roughly
   100+ cycles each on a 128k-cycle frame at 60fps, and it has to coexist with vblank DMA.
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
   sprites, 320 sprite pixels a line in H40). Tilt still works per player (column mode is per
   plane). The window behaviour is from memory: test it on a disc early. Horizontal split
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
8. **NTSC or PAL?** 60fps implies NTSC (PAL tops out at 50). Sean's console and MegaSD are
   PAL. EU/PAL is the build default for now.
9. **Real car names:** fine in a free fan game, but keep liveries original and avoid
   manufacturer logos.

## Where to start (Sean's order)
1. Floor-layer experiments: hills and crests by row picking, banks by column tilt at different
   amounts along a track, Outrun-style changes of what's either side of the road. Find the
   tilt limit by eye.
2. Top-layer experiments: canopy and its unzip, sparse pines, buildings from angle sets.
3. Handling: 037 and long Quattro on the same gravel corner; then the Metro.
4. Car drawing: time a 30-polygon car on the harness, then on disc.
5. Stage effects, one at a time.
6. Two-player modes: test the window-masked vertical split early, since it decides
   whether the top layer can be a plane in every stage or only in one-player stages.

A JS sandbox that strictly models the VDP (two planes, per-line hscroll, per-column vscroll,
line interrupts, priorities, shadow/highlight, 4x16 palettes) makes experiments fast, but
everything that looks good must then be proven on a disc in the emulator: Ascent's lesson was
that estimates were 4-5x optimistic until measured.
