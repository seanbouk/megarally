#!/bin/bash
# Build a stricter copy of the Genesis Plus GX core, to find what a console would trip over and the normal core lets by:
#   bash tools/emu/strict_core.sh       (in WSL) makes ~/gpgx-strict/genesis_plus_gx_libretro.so
# Memory starts full of rubbish instead of zeros (NASTY=n in the environment picks which rubbish), a word access at an odd
# address always crashes, on either CPU, and accesses to nothing are reported on stderr in lines starting NASTY.
# Use it with retro_run.py --core. The original in ~/src/Genesis-Plus-GX isn't touched.
set -e
OUT=$HOME/gpgx-strict
rm -rf "$OUT"; cp -r ~/src/Genesis-Plus-GX "$OUT"; cd "$OUT"
python3 - <<'P'
import re
def ed(p, f):
    s = open(p).read(); t = f(s); assert s != t, p; open(p, 'w').write(t)
def after(s, x):
    i = s.index('#include "shared.h"') + len('#include "shared.h"'); return s[:i] + x + s[i:]
rnd = '''
#include <stdlib.h>
#include <stdio.h>
static void nasty(void *p, int n) { static int s; unsigned char *b = p; if (!s) { s = 1; srand(getenv("NASTY") ? atoi(getenv("NASTY")) : 1); } while (n--) *b++ = rand() >> 7; }
'''
ed('core/genesis.c', lambda s: re.sub(r'memset\((work_ram|zram), 0x00, sizeof\(\w+\)\)', r'nasty(\1, sizeof(\1))', after(s, rnd)))
ed('core/vdp_ctrl.c', lambda s: re.sub(r'memset\(\(char \*\)(vram|cram|vsram), 0, sizeof\(\w+\)\)', r'nasty(\1, sizeof(\1))', after(s, rnd)))
def report(s):
    s, n = re.subn(r'(\n(?:static )?(?:unsigned int|void) ([ms]68k_(?:read_bus|unused|lockup)\w*)\s*\(unsigned int address[^)]*\)\s*\{)',
        r'\1\n  { static int c; if (c++ < 12) fprintf(stderr, "NASTY \2 %06x main pc %06x sub pc %06x\\n", address, m68k.pc, s68k.pc); }', s)
    assert n; return s
ed('core/mem68k.c', lambda s: report(after(s, '\n#include <stdio.h>\n')))
ed('core/cd_hw/scd.c', lambda s: report(re.sub(r'memset\(scd\.(prg_ram|word_ram|word_ram_2M|bram), 0x00, sizeof\(scd\.\w+\)\)', r'nasty(scd.\1, sizeof(scd.\1))', after(s, rnd))))
def odd(s):
    a = '      if (m68ki_cpu.aerr_enabled) \\\n'; assert s.count(a) == 1
    return '#include <stdio.h>\n' + s.replace(a, '      { static int c; if (c++ < 12) fprintf(stderr, "NASTY odd address %06x pc %06x\\n", (unsigned)(ADDR), REG_PC); } \\\n      if (1) \\\n')
ed('core/m68k/m68kcpu.h', odd)
ed('core/m68k/s68kcpu.c', lambda s: '#define ENABLE_SUB_68K_ADDRESS_ERROR_EXCEPTIONS\n' + s)      # off by default
P
find core -name '*.o' -delete
make -f Makefile.libretro -j6 > build.log 2>&1 || { tail -20 build.log; exit 1; }
ls -la "$OUT"/*.so
