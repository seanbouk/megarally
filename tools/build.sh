#!/bin/bash
# Build the disc into build/megarally.iso + .cue, in WSL.
# The repo path contains a space, which make can't handle, so the disc sources are mirrored
# into ~/megarally-build and built there. Always builds clean (make doesn't track #include).
#   disc/game/  the game: main.c + hot.s (main CPU), sub.c + sub_crt.s (sub CPU)
#   disc/src/   the boot sector, which loads the game's files
#   tools/gen_game.py  placeholder art and the test courses
# From Windows: run.bat. From Git Bash: MSYS_NO_PATHCONV=1 wsl -d Ubuntu-24.04 -u dev -- bash tools/build.sh
set -euo pipefail
MEGADEV_COMMIT=7a7246c
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="${WORK:-$HOME/megarally-build}"      # WORK and OUT: to build a second version beside this one
if [ ! -d "$HOME/src/megadev" ]; then
  git clone -q https://github.com/drojaazu/megadev "$HOME/src/megadev"
  git -C "$HOME/src/megadev" checkout -q "$MEGADEV_COMMIT"
fi
rm -rf "$WORK"; mkdir -p "$WORK/gen" "$WORK/disc_root"
cp -r "$ROOT/disc/." "$WORK/"
cd "$WORK"
sed -i "s/@BUILD@/$(tr -d '\r\n ' < version.txt)/" src/ip.s     # shown while loading, and in the Mega SD folder's name
export ART="$ROOT/art"     # the pictures: docs/art.md
python3 "$ROOT/tools/gen_game.py" gen
python3 "$ROOT/tools/gen_car.py" gen

P=m68k-linux-gnu-
CC="${P}gcc -m68000 -O2 -fomit-frame-pointer -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns -fno-pic -nostdlib -Wall -Wextra -Igame -Igen"
$CC -c game/main.c -o gen/main.o
$CC -c game/hot.s -o gen/hot.o
$CC -c game/sub.c -o gen/sub.o
$CC -Wa,-Igame -c game/sub_crt.s -o gen/sub_crt.o
$CC -c game/road.s -o gen/road.o
$CC -c game/road.s -Wa,--defsym,CANOPY=1 -o gen/road_roofed.o
for x in main:hot sub:sub_crt; do
  n=${x%%:*}
  ${P}ld -z noexecstack -T game/$n.ld -o gen/$n.elf gen/${x##*:}.o gen/$n.o $([ $n = sub ] && echo gen/road.o gen/road_roofed.o)
  ${P}objcopy -O binary gen/$n.elf gen/$n.bin
  ${P}nm -n gen/$n.elf > gen/$n.sym
  echo "$n.bin: $(stat -c %s gen/$n.bin) bytes"
done
# GAME.BIN, loaded to Word RAM: the main program in the first 32KB (then reused for each frame's data), the maps
# of the cars' printed panels, the art from 64KB, then the panels' pictures from 128KB (they stay for the graphics chip)
python3 - <<'PY'
m = open('gen/main.bin', 'rb').read()
assert len(m) <= 0x7000, 'main program too big'
a = open('gen/art.bin', 'rb').read()
assert len(a) <= 0x10000, 'art too big'
extra = open('gen/extra.bin', 'rb').read()        # the start line and the big letters
maps = open('gen/maps.bin', 'rb').read()
assert len(maps) + len(extra) <= 0x8000, "the maps of the cars' panels run into the start line's pictures"
fm = open('game/fm.bin', 'rb').read()             # the FM chip's sounds: fm.h moves them to the Z80's memory. The top 4KB of the program's 32 isn't copied, so they go there
assert len(fm) <= 0x1000
g = m.ljust(0x7000, b'\0') + fm.ljust(0x1000, b'\0') + maps.ljust(0x8000 - len(extra), b'\0') + extra + a.ljust(0x10000, b'\0') + open('gen/stamps.bin', 'rb').read()
roof = open('gen/roof.bin', 'rb').read()          # the canopy, at the end: ROOF_AT in art.h
at = int(open('gen/art.h').read().split('ROOF_AT ')[1].split()[0], 16)
assert len(g) <= at, "the cars' pictures run into the canopy's: %d bytes over" % (len(g) - at)
g = g.ljust(at, b'\0') + roof
open('disc_root/GAME.BIN', 'wb').write(g)
PY
cp gen/sub.bin disc_root/SUB.BIN

make "$@" LD_FLAGS=--defsym=SP_LENGTH=0x7000 all
printf 6 | dd of=megarally.iso bs=1 seek=$((0x191)) conv=notrunc status=none     # the header: J, three-button pad; 6, six-button too
# the size of the sub CPU's boot code: the whole 28KB, as is usual. Megadev gives the exact size, less than a sector
printf '\0\0\160\0' | dd of=megarally.iso bs=1 seek=$((0x44)) conv=notrunc status=none
mkdir -p "${OUT:=$ROOT/build}"
cp megarally.iso gen/*.sym "$OUT/"
printf 'FILE "megarally.iso" BINARY\n  TRACK 01 MODE1/2048\n    INDEX 01 00:00:00\n' > "$OUT/megarally.cue"
echo "built build/megarally.iso and build/megarally.cue"
