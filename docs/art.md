# The art

**The pictures in `art/` are the game's art.** Open one, change it, save it over itself and run
`run.bat`. If something's wrong with it, the build says what and stops.

Keep the size the same. Save as an indexed PNG or as plain RGB/RGBA. Clear pixels are see-through.
Colours are rounded to the Mega Drive's (8 levels each of red, green and blue).

`python tools/art_sheet.py` puts them all, enlarged and labelled, in `private/art-sheet.png`.

They're all placeholders so far, first drawn by `tools/gen_game.py` and `tools/gen_car.py`. Delete one and
the next build draws the placeholder again. Changing the drawing code does nothing while the PNG is there.

| File | Size | What it is | Colours |
|---|---|---|---|
| `road.png` | 512x512 | the road and everything beside it | 15 of its own |
| `road-tarmac.png` | 512x512 | the second road picture: the same gravel in the top half, tarmac in the bottom | 15 of its own |
| `backdrop.png` | 512x512 | sky, mountains, far ground | 15 of its own |
| `canopy.png` | 512x384 | FOREST's treetops: 34 rows of overlapping crowns, furthest first, each with a gap in the middle for the road. **Made from `trees/side.png` by `python tools/canopy.py`**, which draws over it: change the tree or that file, or edit this and don't run it again. Only the right half is used: the left is its mirror image. The layout is at the top of `canopy.py`. 409 of 422 tiles are used, so there's little room for more detail | 10-15 of the backdrop's palette, 6 of its own: 10 is bark |
| `canopy-pine.png` | 512x384 | the same for PINES, from `trees/pine.png`. 206 of 422 tiles. The upper parts of each tree become snow | 10-15, 6 of its own: 14 and 15 are the snow |
| `trees/side.png` | any | one tree from the side, on white, with its trunk and branches (Sean's). Its top half makes the crowns, its lower half the trunks between them. Brown parts turn into bark | any |
| `trees/pine.png` | any | a stand-in pine, plain green (no snow: the tool adds it) on white. Only its top 60% shows | any |
| `course-colours.png` | 30x10 | each course's own palette, a row each in the grid's order: colours 1-15 of its road picture, then 1-15 of the backdrop. A clear pixel keeps the picture's colour. Save it as RGBA | |
| `dirt.png` | 96x24 | what the wheels throw up: dirt, grass, smoke down it, each 8 high; four ages 16 wide, then the same four 8 wide for a car further off. It stands on the bottom of its cell | the road's |
| `weather.png` | 320x96 | 32x32 cells, ten across: 10 sizes of snow cluster, then 6 lengths of rain, straight, slanting and slanting more. Drawn from each cell's top left, as small as 8x8 (sizes in `gen_game.py`, `SNOW_WIDE` and `RAIN_HIGH`) | 13-15 of the backdrop's: far flake, flake, fog |
| `trackside.png` | 256x32 | eight 32x32 pictures: container side, end and roof; hut side and end; the sign (two); the hoarding (top half only). Sides and roofs repeat | black, grey, white, dark red, red, yellow (`PAL` in `tools/trackside.py`) |
| `tyres.png` | 240x32 | a stack of tyres at ten sizes, 24x32 cells, each standing on the bottom of its cell | the same six |
| `banner.png` | 192x64 | the board over the start line, 12m wide: START, LAP 2, LAP 3, FINISH, 16 high each | our car's palette: black, white, grey, and its stripes. White and grey turn gold, silver or bronze with the place |
| `big-letters.png` | 256x32 | the countdown and places: 1-8, then G O S T N D R H, 16x32 each | black edge, two shades of face. The game recolours the shades for gold, silver and bronze |
| `medals.png` | 64x16 | the grid's gold, silver, bronze and none, 16x16 each; the top 11 rows line up with the text | 12 of its own |
| `car-colours.png` | 12x9 | the paint: one row per car, one pixel per colour (colours 2-13) | |
| `car-wheel.png` | 24x24 | every car's wheel, 32 pixels a metre | the first row of `car-colours.png` |
| `cars/NAME/`: `bonnet`, `boot`, `screen`, `rearwin`, `roof`, `nose`, `tail`, `under`, `left`, `right` | varies | each car's panels, 16 pixels a metre. Sizes come from its outline in `car.json`; the car tool keeps them in step | its row of `car-colours.png`. To repaint a car, change its row *and* its pictures: they're matched by colour |

A course uses one road picture, whose top and bottom halves are its two looks (each light, then dark). `LOOKS` in `gen_game.py`
says which picture, and what surface each look is. `art.bin` is 62KB of 64: a third road picture needs loading from the CD
for each course instead.

Not in `art/` yet: the lettering, the shadow, the tyres seen end on.


## The car tool
`car-tool.bat` opens a page for making cars (`tools/car_tool.py` and `tools/car_tool/index.html`; needs only Windows Python).
A car is its side outline pulled out to its width: eight folds, each edge a flat panel, and the two sides.
1. **Photo**: a side-on photo. Set the wheelbase, then put the markers on the wheel centres: that gives the scale, angle and place.
2. **Shape**: drag the folds over the photo. The pictures follow. The underside and roof stay level.
3. **Paint**: every panel, a pixel at a time. The other panels can come from a photo too, by their four corners.

A car has twelve colours for all its panels, and "Pick colours" chooses them from a photo, leaving the ones marked kept. The
preview follows the game's drawing (M3 at eight angles: 96-97% of its outline the same as the emulator's; wheels don't
steer or spin). Save writes `art/cars/NAME/`, the car's row of `car-colours.png`, and `car-wheel.png` for the first car
(it's stored in that car's colours), then checks that the cars still build. The old files go to `private/car-tool-backups/`.
It changes the nine cars; adding a tenth still needs its handling in `sub.c`.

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
- Paint a 1D strip at the widest row, then make the narrower ones from it. That's how the
  placeholder was made (`road_px` in `gen_game.py`), and a script can do it from your strip.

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
