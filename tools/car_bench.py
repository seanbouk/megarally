#!/usr/bin/env python3
"""Time the printed car's set-up (draw_car, in disc/game/paper.h) on the cycle-exact 68000 harness,
from every direction. Sub CPU only: the graphics chip isn't there.

  python3 tools/car_bench.py [save]      (in WSL, after tools/build.sh and harness/build.sh)
    save: keep this build's chip jobs as the reference; otherwise compare against them
Zero wait states assumed, so real time is a little longer.
"""
import os, subprocess, sys
W = os.path.expanduser('~/megarally-build/gen/')
TOOL = os.path.expanduser('~/ascent-harness/bin/m68kcall')
sym = {l.split()[2]: int(l.split()[0], 16) for l in open(W + 'sub.sym')}
calls = []
for i in range(120):
    pose = [i * 65536 // 120, (i * 7919) % 1500, 0, 3735, i * 3000 & 0xFFFF, 0, 3776, (i * 311) % 900, (i * 13) % 56, i % 9]
    calls.append('0 @ff8003=02 @%x=0000 @%x=0003 @%x=0001 @%x=%s !cars_when_ready' % (
        sym['drawn'], sym['parts'], sym['shades'], sym['pose'], ''.join('%04x' % (v & 0xFFFF) for v in pose)))
out = subprocess.run([TOOL, '--profile', '--load-addr', '0x10000', '--out', '%x:2' % sym['njobs'], '--out', '%x:%x' % (sym['jobs'], 11 * 14), '--out', '81800:a00', W + 'sub.bin', W + 'sub.sym', 'cars_when_ready'],
                     input='\n'.join(calls) + '\n', capture_output=True, text=True)
if out.returncode:
    sys.exit(out.stderr)
rows = out.stdout.strip().split('\n')
ms = [int(r.split()[0]) / 12500 for r in rows]
jobs = [int(r.split('|')[1].split()[0], 16) for r in rows]
print('one car: %.2fms average, %.2fms worst; %.1f panels, %d at most' % (sum(ms) / len(ms), max(ms), sum(jobs) / len(jobs), max(jobs)))
REF = os.path.expanduser('~/megarally-car.ref')
got = []
for r, n in zip(rows, jobs):
    o = r.split('|')[1].split()
    lines = sum(int(o[1][i * 28 + 20:i * 28 + 24], 16) for i in range(n))      # only what this car used
    got.append(o[1][:n * 28] + ' ' + o[2][:min(lines * 16, 0x1400)])
if sys.argv[1:] == ['save']:
    open(REF, 'w').write('\n'.join(got))
elif os.path.exists(REF):
    bad = [i for i, (a, b) in enumerate(zip(open(REF).read().split('\n'), got)) if a != b]
    print('%d of %d cars differ from the reference' % (len(bad), len(got)), bad[:10])
for l in out.stderr.strip().split('\n')[:12]:       # cycles by routine, all the cars together
    print('   ', l)
