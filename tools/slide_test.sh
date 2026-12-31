#!/bin/bash
# Throw a car about by hand (scripted pad) and save a frame every 20: private/shots/s<course>_<frame>.png
# Usage: MSYS_NO_PATHCONV=1 wsl -d Ubuntu-24.04 -u dev -- bash tools/slide_test.sh COURSE   (0-4)
set -euo pipefail
cd "$(dirname "$0")/.."
c=$1; P=(); for ((i=0;i<c;i++)); do P+=(--press $((1400+i*6)):down:3); done
P+=(--press 1460:start:4 --press 1480:b:1100)
t=1600; for s in right:40 left:45 right:70 left:60 left:80 right:100 left:50 right:45 right:90 left:120; do
  P+=(--press $t:$s); t=$((t + ${s#*:} + 25)); done
for ((f=1600;f<=2560;f+=20)); do P+=(--shot "$f:private/shots/s${c}_$f.png"); done
C=$(grep ' cost$' build/main.sym | cut -c5-8)
bash tools/shoot.sh 2580 "${P[@]}" --ram 2580:$C:A | grep ram
