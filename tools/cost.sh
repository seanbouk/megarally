#!/bin/bash
# Measure every test course headless with the autopilot, all at once (emulator figures, not hardware;
# they count emulated time, so running side by side doesn't change them).
# Prints, per course: sub CPU ms for the handling, road, scroll tables and car set-up, the graphics
# chip's ms and how long the sub CPU stood waiting for it, main CPU % busy, dropped frames.
# Usage: MSYS_NO_PATHCONV=1 wsl -d Ubuntu-24.04 -u dev -- bash tools/cost.sh [extra retro_run args]
# CARS=2 adds the rivals (the game's default; here it's 1), WIDE=13 changes the road width, COURSES="2 4" picks courses.
set -euo pipefail
cd "$(dirname "$0")/.."
A=ffff$(grep -i ' cost$' build/main.sym | cut -c5-8)
one() {
  c=$1; shift
  P=(); for ((i=0;i<c;i++)); do P+=(--press $((1400+i*6)):down:3); done
  P+=(--press 1460:start:4 --press 1480:up:40 --press 1484:l:3 --press 1492:r:3)
  P+=(--press 1500:l:3); if [ "${CARS:-1}" = 1 ]; then P+=(--press 1508:x:3); fi      # CARS is before AUTO, and starts at 2
  # WIDE is the eighth setting: on from CARS, by way of AUTO
  if [ "${WIDE:-10}" != 10 ]; then
    n=9; at=1520
    for ((i=0;i<n;i++)); do P+=(--press $at:l:3); at=$((at+6)); done
    d=$((WIDE-10)); b=r; if [ $d -lt 0 ]; then b=x; d=$((-d)); fi
    for ((i=0;i<d;i++)); do P+=(--press $at:$b:3); at=$((at+6)); done
  fi
  R=(); for ((f=1600;f<=3000;f+=20)); do R+=(--ram $f:${A:2}:14); done
  LAST=c$c-last bash tools/shoot.sh 3000 "${P[@]}" "${R[@]}" --shot "2000:private/shots/c$c.png" --shot "2400:private/shots/d$c.png" "$@" | C=$c python3 -c "
import sys, os
v=[[int(l.split()[3][i:i+4],16) for i in range(0,40,4)] for l in sys.stdin if l.startswith('ram')]
f=lambda k:'%.1f/%.1f'%(sum(x[k] for x in v)/len(v)*.03072, max(x[k] for x in v)*.03072)
t=[(x[0]+x[1]+x[2]+x[5])*.03072 for x in v]
print('course',os.environ['C'],'ms avg/max: handling',f(0),'| road',f(1),'| tables',f(2),'| car',f(5),'| chip',f(6),'| wait',f(7),'| all %.1f/%.1f'%(sum(t)/len(t),max(t)),'| main %d/%d%%'%(sum(x[3] for x in v)/len(v),max(x[3] for x in v)),'| ready by line',v[-1][9],'(103 is the limit) | drops',v[-1][4])"
}
for c in ${COURSES:-0 1 2 3 4 5 6 7 8 9}; do one $c "$@" & done | sort
wait
