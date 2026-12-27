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

## Toolchain
- Ubuntu `gcc-m68k-linux-gnu` + binutils (GCC 13.3), `genisoimage`.
- Megadev (MIT) at `~/src/megadev`, pinned in `tools/build.sh`. Megadev project IDs are at
  most 11 characters. The stock compiler's libgcc isn't linked, so C has no 32-bit multiply or
  divide helpers: use inline `muls.w`/`divs.w` or write them.
- The repo path contains a space; make can't handle that, so `tools/build.sh` mirrors `disc/`
  into `~/megarally-build` and builds there. It always builds clean.
- `disc/` is a working template from Ascent: both CPUs running, the sub CPU drawing a tilemap
  into 2M Word RAM, the main CPU copying it to plane A each vblank, with counters. Replace it
  as the game grows.

## BIOS
Sean's own dumps are in the git-ignored `bios/`: his console's EU Model 1 v1.00, plus
`bios_CD_E.bin` (the same file under the name emulators want). Never commit or distribute
them. A public browser build needs a way to boot without a Sega BIOS (see Ascent's notes: a
Mode 1 cartridge build that boots the sub CPU itself is the untested favourite).
