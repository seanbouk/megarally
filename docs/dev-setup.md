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
A game is a folder in `Mega CD` on the card, holding a `.bin` and `.cue` with the folder's name. The `.cue` names the `.bin`
inside it, so renaming the files by hand breaks it. `python tools/megasd.py`, after a build, writes the folder
`private/megasd/Mega Rally N (E)`: full 2352-byte sectors, padded to a minute. N is the build number in
`disc/version.txt`, also shown on screen while loading. Raise it for every disc that goes on the card, so there is no doubt which is running.

A disc carries one region's security code, and a console BIOS from another region refuses it. For a US BIOS, build in WSL with
`REGION=US WORK=~/mr-us OUT=~/v-us bash tools/build.sh`, then `python tools/megasd.py ISO "Mega Rally (U)"`. We have no US BIOS, so
the US disc has never been seen to boot. Sean's setup takes the European one. Until 30 December the header claimed all three regions with only the European code.

**Not working yet (30 December).** Build 4's report, from the hardware: every file loads first time with no failed reads, and the sub CPU's game program
starts, but the main CPU never gets Word RAM (its register stays at `2A02`: DMNA set, RET clear). So reading was never the problem; the grey and
red screens were the game's own step 8 taken for an error. We set RET once and assumed it took. Sega's BIOS keeps setting it until it reads back,
and from build 5 so do we, both ways, at boot and every frame. Why one write gets lost there isn't known. A Genesis Plus GX changed to lose two RET writes in
three gives the same report with build 4, and build 5 plays normally on it. Waiting for Sean to try build 5.

### If it won't start
The screen shows MEGA RALLY BUILD N, on one colour while loading. **Red with no writing means a disc from before build 3.**

| Colour | Doing |
|---|---|
| black, no change | our boot code never ran: the BIOS or cartridge didn't accept the disc |
| blue | the sub CPU hasn't started our code |
| purple | it has, and is getting ready |
| orange | reading the file list |
| light blue | reading SUB.BIN |
| yellow | reading GAME.BIN (about 2 seconds in the emulator) |
| green | loaded, starting |
| grey | a read failed or the sub CPU crashed |

"LOADING PROBLEM" and lines A-T, in hex, come up if anything fails or it takes over 6 seconds, and are read again every second. If loading works in the
end, they stay 5 seconds and the game starts. The main CPU stops the sub CPU and reads its memory itself, so this works even if that is dead.

Causes: 1 no sector came, 2 the BIOS said it wasn't ready, 3 a later sector than ours, 4 no data, 5 the BIOS's copy failed, 6 not the disc's volume
sector, 7 file not found. Ways, added up: 1 one sector at a time, 2 copying by hand, 4 not checking sector numbers.

| Line | |
|---|---|
| A | 0xA12000; Word RAM register; stopwatch; flags; vblanks (main); 1 if we could stop the sub CPU; sum of the first 1KB of its code at 0x6000 |
| B, C | COMSTAT 0-6 (the second is the step, `A00n`, or `A10n` after a failure); COMCMD 0-6 |
| D | the BIOS's drive status now, from 0x5E80 |
| E | our sub CPU code's header: `4D41 494E 2020...` if it was loaded |
| F | a crash on the sub CPU: which (2 is an illegal instruction), then the stack |
| G | goes that failed; the last one's cause; its way; sectors read; sector asked for; vblanks (sub); times we started the drive |
| H | how many failed from causes 1-7 |
| I | sectors skipped as too early; CDC mode; Word RAM register; the header wanted (minutes, seconds, frames, mode), and got |
| J | the first failure's cause, header, sector and way; vblanks at the last; the drive's status after we last started it |
| K | the BIOS's drive status at the last failure |
| L | the header that came with the data; the start of the buffer (`0143 4430 3031` for the volume sector) |
| M | giving Word RAM to the main CPU: goes; the last one's way (0 set RET, 1 write the whole register, 2 off and on, 3 by way of 1M mode); the sub CPU's side of the register before, after the first go, and after the last |
| N | the sub CPU's memory from 0: the top of its stack is the first two words |
| O-T | the last 42 words of its stack, for return addresses |

After that, a dark red screen saying THE GAME HAS STOPPED means a crash, or the sub CPU not answering for 8 seconds. KIND: 0 odd or bad address,
1 illegal instruction, others in the order of the BIOS's jumps; for "not answering" it's the same as STEP. AT: where, to look up
in `build/*.sym`. STEP: 5 sub program started, 6 graphics chip, 7 backup RAM, 8 running. MEMORY: the Word RAM register's low byte.

`tools/emu/strict_core.sh` builds a stricter emulator core: memory starts full of rubbish, and odd addresses crash the sub CPU too
(the normal core we test with lets those by). All eight courses ran clean on it. To test saving with the autopilot,
turn off `helped` in `sub.c`: races it drives aren't kept.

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
