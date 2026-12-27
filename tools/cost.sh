#!/bin/bash
# Measure each test course headless with the autopilot (emulator figures, not hardware).
# Prints, per course: sub CPU ms for the car, the road and the tilt, main CPU % busy, dropped frames.
# Usage: MSYS_NO_PATHCONV=1 wsl -d Ubuntu-24.04 -u dev -- bash tools/cost.sh [extra retro_run args]
set -euo pipefail
cd "$(dirname "$0")/.."
A=ffff$(grep -i ' cost$' build/main.sym | cut -c5-8)
for c in 0 1 2 3 4; do
  P=(); for ((i=0;i<c;i++)); do P+=(--press $((1400+i*8)):down:3); done
  P+=(--press 1460:start:4 --press 1480:a:3 --press 1490:a:3 --press 1500:a:3 --press 1510:a:3 --press 1520:up:3)
  R=(); for ((f=1600;f<=3000;f+=20)); do R+=(--ram $f:${A:2}:A); done
  bash tools/shoot.sh 3000 "${P[@]}" "${R[@]}" --shot "2000:private/shots/c$c.png" --shot "2400:private/shots/d$c.png" "$@" | C=$c python3 -c "
import sys, os
v=[[int(l.split()[3][i:i+4],16) for i in range(0,20,4)] for l in sys.stdin if l.startswith('ram')]
f=lambda k:'%.1f avg %.1f max'%(sum(x[k] for x in v)/len(v)*.03072, max(x[k] for x in v)*.03072)
t=[(x[0]+x[1]+x[2])*.03072 for x in v]
print('course',os.environ['C'],'| car',f(0),'| road',f(1),'| tilt',f(2),'| all %.1f avg %.1f max ms'%(sum(t)/len(t),max(t)),'| main %d%% avg %d%% max'%(sum(x[3] for x in v)/len(v),max(x[3] for x in v)),'| drops',v[-1][4])"
done
