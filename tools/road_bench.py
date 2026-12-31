#!/usr/bin/env python3
"""Time the road code on the cycle-exact 68000 harness and check its output hasn't changed.
Drives the autopilot round every course, and calls the real road() from build/sub.elf every 20 steps.

  python3 tools/road_bench.py [save]     (in WSL, after tools/build.sh and harness/build.sh)
    save: keep this build's scroll values as the reference; otherwise compare against them
Zero wait states assumed, so real time is a little longer.
"""
import os, subprocess, sys
W = os.path.expanduser(os.environ.get('WORK', '~/megarally-build') + '/gen/')
TOOL = os.path.expanduser('~/ascent-harness/bin/m68kcall')
REF = os.path.expanduser('~/megarally-road.ref')
sym = {l.split()[2]: int(l.split()[0], 16) for l in open(W + 'sub.sym')}
names = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../disc/game/shared.h')).read().split('enum { T_TURN')[1].split('}')[0]
AUTO = names.split(', ').index('T_AUTO') * 2        # where that setting is in val[]
ARG = 0x7FFF0
def run(c):
    calls = ['0 @%x=0000%04x !start' % (ARG, c << 4 | c % 3), '0 @%x=0001 !step' % (sym['val'] + AUTO)]
    n = 0
    for i in range(100):
        # look about a bit too, off the racing line
        calls += ['0 @%x=00000000 !step' % ARG] * 20
        if i % 5 == 4:
            calls.append('0 @%x=%04x !step' % (sym['heading'], (i * 2621) & 0xFFFF))
        calls += ['0 !view', '0 !road']
    out = subprocess.run([TOOL, '--load-addr', '0x10000', '--out', '%x:%x' % (sym['lvs'] + 64, 352), '--out', '%x:%x' % (sym['lhs'] + 128, 704), '--out', '%x:%x' % (sym['avs'] + 64, 352),
                          W + 'sub.bin', W + 'sub.sym', 'road'], input='\n'.join(calls) + '\n', capture_output=True, text=True)
    if out.returncode:
        sys.exit(out.stderr)
    rows = out.stdout.strip().split('\n')
    pick = [r for r, k in zip(rows, calls) if k.endswith('!road')]
    cyc = [int(r.split()[0]) for r in pick]
    print('course %d: road %.2fms average, %.2fms worst' % (c, sum(cyc) / len(cyc) / 12500, max(cyc) / 12500))
    return [r.split('|', 1)[1] for r in pick]
from concurrent.futures import ThreadPoolExecutor
# 8 and 9 have a canopy
got = [r for x in ThreadPoolExecutor(6).map(run, (0, 1, 2, 3, 4, 8, 9)) for r in x]
if sys.argv[1:] == ['save']:
    open(REF, 'w').write('\n'.join(got))
    print('saved', len(got), 'frames')
else:
    ref = open(REF).read().split('\n')
    bad = [i for i, (a, b) in enumerate(zip(ref, got)) if a != b]
    print('%d of %d frames differ' % (len(bad), len(ref)), bad[:10])
    w = lambda h: [int(h[i:i + 4], 16) for i in range(0, len(h), 4)]
    sg = lambda v: (v + 32768) % 65536 - 32768
    worst, lines = 0, 0
    for i in bad:
        a, b = ref[i].split(), got[i].split()
        for l in range(176):
            ra, rb = (sg(w(v[2])[l]) for v in (a, b))         # the canopy: its row, and across
            xa, xb = (sg(w(v[1])[l * 2]) for v in (a, b))
            if ra != rb or xa != xb:
                lines += 1
                print('frame', i, 'line', l + 32, 'canopy row', ra + l + 32, 'now', rb + l + 32, 'across', xa, 'now', xb) if lines < 30 else 0
            dv, dh = sg(w(b[0])[l] - w(a[0])[l]), sg(w(b[1])[l * 2 + 1] - w(a[1])[l * 2 + 1])
            row = (sg(w(a[0])[l]) + l + 32) & 127
            if row == 127 and not dv:
                continue                    # road right across: sideways scroll can't be seen
            if dv or dh:
                lines += 1
                if max(abs(dv), abs(dh)) > worst:
                    worst = max(abs(dv), abs(dh)); print('frame', i, 'line', l + 32, 'row off by', dv, 'across by', dh, 'was row', row, 'across', sg(w(a[1])[l * 2 + 1]))
    print(lines, 'lines look different')
