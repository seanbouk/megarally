#!/bin/bash
# Handling figures from the game's own code, run on the PC (tools/drive_test.c).
# Usage: MSYS_NO_PATHCONV=1 wsl -d Ubuntu-24.04 -u dev -- bash tools/drive_test.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
python3 "$ROOT/tools/gen_game.py" "$W" > /dev/null & python3 "$ROOT/tools/gen_car.py" "$W" > /dev/null; wait
gcc -O1 -w -fno-strict-aliasing -I"$ROOT/disc/game" -I"$W" "$ROOT/tools/drive_test.c" -o "$W/t" -lm
for i in 0 1 2 3 4 5 6 8 9; do timeout 20 "$W/t" $i > "$W/$i.txt" & done; wait
cat "$W"/[0-689].txt
echo "the surfaces (about 20 seconds)"
for c in 0 1 2 3 4 5 6 7 8; do timeout 100 "$W/t" 7 $c > "$W/s$c.txt" & done; wait
cat "$W"/s?.txt
