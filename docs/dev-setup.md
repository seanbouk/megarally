# Development setup

Same toolchain as Ascent, already installed on Sean's machine. Everything builds in WSL
(Ubuntu-24.04, user `dev`). From Git Bash, prefix WSL calls with `MSYS_NO_PATHCONV=1`.

## Day to day
- Double-click `run.bat` (or `run.bat nobuild`): builds `disc/` and opens it in RetroArch
  (`C:\RetroArch-Win64`, Genesis Plus GX core) with `bios/` as the system folder.
- Headless: `tools/shoot.sh [frames]` boots `build/megarally.iso` in a Genesis Plus GX libretro
  core (`~/src/Genesis-Plus-GX/genesis_plus_gx_libretro.so`) via `tools/emu/retro_run.py` and
  writes `private/shots/last.png`. `retro_run.py` takes `--shot FRAME:file.png` and
  `--press FRAME:button[:frames]` (pad presses work; it answers the core's bitmask query).
- Browser: `python tools/web/serve.py`, then http://localhost:8642/tools/web/ (EmulatorJS).
- Harness: `harness/README.md`.


## Mega SD
`python tools/megasd.py`, after a build, writes `private/megasd/megarally.bin` and `.cue` with full 2352-byte sectors.

## Toolchain
- Ubuntu `gcc-m68k-linux-gnu` + binutils (GCC 13.3), `genisoimage`.
- Megadev (MIT) at `~/src/megadev`, pinned in `tools/build.sh`. Megadev project IDs are at
  most 11 characters. The stock compiler's libgcc isn't linked, so C has no 32-bit multiply or
  divide helpers: use inline `muls.w`/`divs.w` or write them.
- The repo path contains a space; make can't handle that, so `tools/build.sh` mirrors `disc/`
  into `~/megarally-build` and builds there. It always builds clean.
- `disc/src/` is the boot sector. It loads two files from the disc: `SUB.BIN` (sub CPU program,
  to 0x10000) and `GAME.BIN` (main CPU program and art, through Word RAM). `disc/game/` is the
  game itself. `tools/build.sh` compiles both programs and runs `tools/gen_game.py` and `tools/gen_car.py`. It also
  marks the disc header as supporting six-button pads; without that, emulators plug in a three-button one.
- GCC turns some C multiplies into library calls that aren't linked. Use `muls`/`mulu`/`divs`/
  `divu` from `disc/game/shared.h`.

## Test build controls
- Grid: D-pad to choose, Start to drive.
- Driving: left/right steer, B go, A brake, C handbrake, Start back to the grid.
- Settings, on a six-button pad: X next (up and X for the previous one), Y less, Z more. They are TURN, BODY, GRIP,
  KEEP, PUSH, GRAV, NOSE (how fast the nose drops in the air), WIDE (road width, metres), CAM (height, half
  metres), HILL (quarters), TILT (quarter pixels a column), SIDE (roadside), ROLL, LAG, GAS, LIFT (each car's own, as
  are TURN to PUSH, NOSE and MASS), PACE (the rivals'
  speed, in 32nds), MASS and KNOK (contact), CARS (1: no rivals) and AUTO. `val` in `sub.c` says what the handling ones do.
- Grid, C: tests. PRINTED CAR (D-pad, A and B turn it over, C for two), TWO PLAYERS (you on the left,
  the autopilot on the right), COPYING SPEED.
- Tilt only shows in the corners of BANKS and MIX; the other courses have no banking to scale.
- RetroArch's default keys: arrows, Z = B, A = A, X = C, Q = X, S = Y, W = Z, Enter = Start (from memory, not checked).
- `tools/slide_test.sh COURSE` throws the car about and saves frames, to look for drawing faults.
- `tools/cost.sh` measures CPU time and dropped frames on every course;
  `python tools/sheet.py a b c` tiles screenshots from `private/shots`.

## BIOS
Sean's own dumps are in the git-ignored `bios/`: his console's EU Model 1 v1.00, plus
`bios_CD_E.bin` (the same file under the name emulators want). Never commit or distribute
them. A public browser build needs a way to boot without a Sega BIOS (see Ascent's notes: a
Mode 1 cartridge build that boots the sub CPU itself is the untested favourite).
