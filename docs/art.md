# The art, and how to swap it

Everything on screen is placeholder art made by two scripts. Any of it can be replaced with a PNG:

1. Run a build (`run.bat`). It saves every picture it used in `private/art/`.
2. Copy the one you want to change into `art/` in the repo root, keep its name, and paint over it.
3. Run again. The build says `art/road.png used`, or says what's wrong and stops.

Keep the size the same. Save as an indexed PNG or as plain RGB/RGBA. Clear pixels are see-through.
Colours are rounded to the Mega Drive's (8 levels each of red, green and blue). Delete a file from
`art/` to go back to the placeholder.

| File | Size | What it is | Colours |
|---|---|---|---|
| `road.png` | 512x512 | the road and everything beside it | 15 of its own |
| `backdrop.png` | 512x512 | sky, mountains, far ground | 15 of its own |
| `dirt.png` | 64x48 | what the wheels throw up: dirt, grass, snow down it; four ages across | the road's |
| `car-colours.png` | 12x3 | the paint: one row per car, one pixel per colour | |
| `car-bonnet.png`, `-boot`, `-screen`, `-rearwin`, `-roof`, `-nose`, `-tail`, `-under`, `-left`, `-right`, `-wheel` | 31x9 to 65x65 | the panels, 16 pixels a metre (the wheel is 32) | the first row of `car-colours.png` |

Not swappable yet: the lettering, the shadow, the tyres seen end on.

## The road picture
It isn't a picture of a road, it's a **catalogue of road widths**. It has four sets of 128 rows: grass
light, grass dark, cliff and water light, cliff and water dark. Within a set each row is one line of road,
seen straight on, a little wider than the row above: 2 pixels either side of the middle at row 4, 204 at
row 126. Rows 0-3 are sky (see-through). Row 127 is road right across. For every line on the
screen, the game picks the row with the right width and slides it sideways.

What follows from that:
- **Nothing on the ground is scaled while the game runs.** Each width was drawn in advance, so each can be
  cleaned up by hand: soften an edge with an in-between colour, drop a detail when it gets too thin.
- Anything drawn on the road runs along it: ruts, lines, verges. Something that changes *along* the
  road can only come from swapping light and dark sets, every 4 metres.
- Neighbouring rows should look alike, or things shimmer as they come closer.
- Paint a 1D strip at the widest row, then make the narrower ones from it. That's what `road_px` in
  `gen_game.py` does, and a script can do it from your strip.

## Limits
- 15 colours each for road and backdrop. The car has 12.
- The road and backdrop are cut into 8x8 tiles and repeats are stored once. The whole game has 1,344 and
  we use about 900, so about 440 are free. The build stops if a picture needs too many.
- The road's rows don't repeat much, so noise and texture there use tiles up quickly.

## What makes the distance look noisy
Measured on the hilly course, over 58 frames, by counting pixels that change and change straight back. The first build:
- **About half was the sky**: checkerboard dithering crawls when the backdrop moves up or down a line.
  Don't dither the backdrop. (Removed.)
- **Almost all the rest was the art on the ground.** Taking away the light and dark bands, ruts, painted edges and
  grass flecks removed about three quarters of it 16-32 lines below the horizon, and over nine tenths
  nearer than that. The bands were the worst: far away, a 4m band is thinner than a line, so it blinks.
  Fading them out sooner (`FAR`, now a 32 pixel half width) halved the ground's share.
- **What's left is the system**: lines and sideways slides are whole pixels, so far-off road moves in
  steps, and a crest pops things in and out a line at a time. Plain, low-contrast colours far away hide it.

So it's mostly fixable by drawing. Big flat shapes with little contrast near the horizon will look calm.
The car is different: the graphics chip does scale and turn its panels, picking the nearest pixel, so
single-pixel details on it do sparkle. Two pixels is the thinnest safe line there.
