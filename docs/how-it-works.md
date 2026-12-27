# How the current build works

For whoever picks this up next. `docs/design.md` says what we want and what was measured;
this says how the code is arranged. Correct as of 27 December 2026, end of step 1.

## One frame
1. Vblank: the main CPU sees the sub CPU has returned Word RAM. It reads the pad, puts the inputs
   in the command registers and adds one to word 4. That tells the sub CPU to start the next frame.
2. The main CPU copies the scroll tables to work RAM, copies the line scroll table and the car
   picture to VRAM, then hands Word RAM back. Timers and sprites come after that.
3. Meanwhile the sub CPU moves the car (`step`) and works out the road (`road`) in its own memory.
   It then waits for Word RAM, writes the tables (`tilt`, `copy_hs`) and returns it.
4. During the view (lines 32-207) line interrupts in `hot.s` own the VDP. **The main CPU must not
   touch the VDP then**: the flat-road interrupt relies on the scroll address staying put.

The screen is switched off outside lines 16-207. That blank time isn't used for copying yet: the
work starts at the vblank interrupt (line 224), not at line 208.

## The road
- The road plane (B, 512x512) holds four sets of 128 rows: roadside look x light/dark band. Each
  row is a road of one width (`row_width` in `gen_game.py`, `rowtab` in the sub CPU). Row 127 is
  all road; rows 0 and 1 of set 0 are see-through, for the sky.
- `road` walks the course in 4m pieces from 5 behind the car, projects each, and fills the lines
  between with straight steps in centre and width. Piece number parity picks light or dark.
- `fill_lines` does ordinary lines fast. `odd_line` handles lines too wide or too far over.
- Tilt: each 16-pixel column shows the line above or below, by an amount that grows from the middle.
- The backdrop is plane A. The timers and the grid are on the window plane.

## Memory
| Where | What |
|---|---|
| Word RAM 0x200000 (sub: 0x080000) | the frame (`Frame` in `shared.h`), under 5KB. Holds the main program while loading |
| Word RAM +0x10000 | art, only needed while loading, so 64KB is free afterwards |
| Word RAM +0x20000 to +0x38600 | the 65 car pictures |
| Sub CPU 0x6000 | boot program and file loader. The game starts at 0x10000, stack at 0x7FFF0 |
| Main work RAM 0xFF8000 | main program and tables. 0xFF1000-0xFF7FFF is free |
| VRAM 0x0000-0xA7FF | tiles (1,344; `gen_game.py` prints how many are used) |
| VRAM 0xA800 / 0xAC00 / 0xB000 / 0xC000 / 0xE000 | line scroll / sprites / window / plane A / plane B |

Palettes: 0 road, 1 backdrop, 2 car, 3 text.

## Testing without a screen
- The grid is up by about frame 1400 after boot. Test scripts choose with the D-pad from there and
  press Start at 1460.
- In `retro_run.py` the Mega Drive pad's A, B, C are `y`, `b`, `a`.
- The autopilot is: hold C, left once (wraps to AUTO), up once.
- `--ram FRAME:ADDR:LEN` prints main CPU memory. The `cost` symbol in `build/main.sym` holds the
  sub CPU's times (30.72us units), main CPU % busy and dropped frames.
- `retro_run.py` also runs under Windows Python with RetroArch's own core
  (`C:/RetroArch-Win64/cores/genesis_plus_gx_libretro.dll`), to check exactly what Sean sees.
- `cost.sh` with the autopilot never drives wildly. Use `slide_test.sh` as well.

## Step 2, in detail
1. **Copying per frame:** find how many KB fit between line 208 and line 15 of the next frame, from
   Word RAM and from work RAM. Start at line 208 to use the blank rows.
2. **Printed car on the graphics chip:** time 8 skewed panels into a 64x64 buffer, then two cars. It
   needs Word RAM in 2M mode and owned by the sub CPU, which is also when the tables are written,
   so check how long the chip can run before the main CPU needs it back. Genesis Plus GX doesn't
   slow the chip when the sub CPU uses Word RAM, so real hardware may be up to about 2x slower.
3. **Two-player split:** player 1 on plane A, player 2 on plane B, the window hiding plane A on the
   right. The timers use the window now and the backdrop uses plane A, so both must move. Needs two
   vertical scroll values a line, and two roads worked out per frame: at about 10ms each that's the
   whole sub CPU frame, so 25fps or much faster road code. Untested: how the window behaves.
4. **Line interrupt cost** is only known as part of the main CPU totals (32% flat, 61% tilted).
