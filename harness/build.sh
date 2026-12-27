#!/usr/bin/env bash
# Build the Moira core, the m68kcall tool, and every harness/kernels/*.s into a flat binary.
# Run inside WSL: bash harness/build.sh   (works from a path with spaces: no make involved)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="${HARNESS_WORK:-$HOME/ascent-harness}"   # shared with Ascent's harness: same pinned Moira
MOIRA_REV=a029fe02f748ada12db04375f336a6c195825e0f
mkdir -p "$WORK" "$HERE/build"
if [ ! -d "$WORK/Moira" ]; then git clone -q https://github.com/dirkwhoffmann/Moira.git "$WORK/Moira"; fi
git -C "$WORK/Moira" checkout -q "$MOIRA_REV"
if [ ! -f "$WORK/moira-build/libmoira.a" ]; then
  cmake -S "$WORK/Moira/Moira" -B "$WORK/moira-build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_STANDARD=20 >/dev/null
  cmake --build "$WORK/moira-build" -j"$(nproc)" >/dev/null
fi
mkdir -p "$WORK/bin"
g++ -std=c++20 -O2 -I"$WORK/Moira/Moira" -Wno-unused-parameter "$HERE/src/m68kcall.cpp" "$WORK/moira-build/libmoira.a" -o "$WORK/bin/m68kcall"
for k in "$HERE"/kernels/*.s; do
  n="$(basename "$k" .s)"
  m68k-linux-gnu-as -m68000 -o "$HERE/build/$n.o" "$k"
  m68k-linux-gnu-ld -T "$HERE/kernels/link.ld" -o "$HERE/build/$n.elf" "$HERE/build/$n.o"
  m68k-linux-gnu-objcopy -O binary "$HERE/build/$n.elf" "$HERE/build/$n.bin"
  m68k-linux-gnu-nm "$HERE/build/$n.elf" > "$HERE/build/$n.sym"
done
echo "built $WORK/bin/m68kcall and harness/build/*.bin"
