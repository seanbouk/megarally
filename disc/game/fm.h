/* Main CPU: menu and race sounds on the FM chip, from tools/sound/fm by way of tools/sound/bake.js. Included by main.c.
   The patches and tunes (fm.bin) are in the Z80's memory, as the Z80 has nothing to do and we're short. It can only be read a byte at a time.
   fm_step() has to run 50 times a second. In the menu and while a race loads the vblank interrupt does that (fm_auto). In a race that time is
   for copying, so race() does it once the picture has started. */
#include "fm_songs.h"
#define Z80   ((volatile u8 *)0xA00000)
#define YM    ((volatile u8 *)0xA04000)
volatile u16 fm_auto;
static const volatile u8 *volatile fm_at;     /* the next step of the tune; 0: none */
static const volatile u8 *fm_patch;
static u16 fm_left, fm_held, fm_seen;         /* fiftieths left of this step; notes that are on; the vblank we're up to */
static u8 fm_has[6];                          /* which patch each channel has: + 1 */
static const u8 fm_order[5] = { 5, 3, 2, 1, 4 };      /* as the page has them */

static __attribute__((noinline)) void ym(u16 c, u16 reg, u16 v) {       /* c: the channel, 0-5 */
    volatile u8 *p = YM;
    if (c > 2) { p += 2; reg += c - 3; } else reg += c;
    for (u16 i = 30; i && *YM & 0x80; i--) ;                     /* busy. Not for ever, in case it never says it isn't */
    p[0] = reg; __asm__ volatile("nop\n nop\n nop"); p[1] = v;
}
static SMALL void fm_key(u16 c, u16 on) { ym(0, 0x28, on | (c > 2 ? c + 1 : c)); }
static SMALL void fm_rest(void) { while (fm_held) fm_key(fm_order[--fm_held], 0); }
static SMALL void fm_hush(void) { fm_at = 0; fm_rest(); }
static SMALL void fm_play(u16 what) {
    fm_at = 0;                                                   /* first, as the interrupt may come at any time */
    fm_rest();
    const volatile u8 *p = Z80 + fm_songs[what];
    fm_patch = Z80 + p[0] * 25;
    fm_left = 0;
    for (u16 i = 0; i < p[1]; i++) {
        u16 c = fm_order[i];
        if (fm_has[c] == p[0] + 1) continue;
        fm_has[c] = p[0] + 1;
        const volatile u8 *q = fm_patch;
        ym(c, 0xB0, *q++);
        for (u16 r = 0x30; r < 0x90; r += 4) ym(c, r, *q++);
    }
    fm_at = p + 2;
}
SMALL void fm_step(void) {
    const volatile u8 *p = fm_at;
    if (!p) return;
    if (fm_left && --fm_left) { if (fm_left == 1) fm_rest(); return; }       /* notes stop one before the next */
    u16 what = *p++;
    if (what == 255) { fm_at = 0; return; }
    u16 n = what & 7, join = what & 8;
    fm_left = *p++;
    if (!join) fm_rest();
    for (u16 i = 0; i < n; i++) {
        u16 c = fm_order[i];
        if (!join && (fm_patch[0] & 7) == 4) {                    /* chords are turned down a bit: the two parts we hear */
            ym(c, 0x48, fm_patch[7] + (what >> 4)); ym(c, 0x4C, fm_patch[8] + (what >> 4));
        }
        ym(c, 0xA4, *p++); ym(c, 0xA0, *p++);
        if (!join) fm_key(c, 0xF0);
    }
    fm_held = n;
    fm_at = p;
}
static void fm_keep_up(void) {                                   /* as many steps as there have been vblanks */
    u16 now = vblanks, n = now - fm_seen;
    fm_seen = now;
    if (n > 4) n = 4;
    while (n--) fm_step();
}
static SMALL void fm_setup(const u8 *from) {
    volatile u16 *bus = (volatile u16 *)0xA11100, *reset = (volatile u16 *)0xA11200;
    *bus = 0x100; *reset = 0;                                    /* stops the Z80 for good, and clears the FM chip of anything the BIOS left in it */
    for (u16 i = 0; i < 100; i++) __asm__ volatile("nop");
    *reset = 0x100;
    for (u16 i = 1000; i && *bus & 0x100; i--) ;
    for (u16 i = 0; i < 0x1000; i++) Z80[i] = from[i];
    for (u16 v = 0x9F; v < 0x100; v += 0x20) *(volatile u8 *)0xC00011 = v;        /* and the PSG */
    ym(0, 0x22, 0); ym(0, 0x27, 0); ym(0, 0x2B, 0);
    for (u16 c = 0; c < 6; c++) {
        fm_key(c, 0); ym(c, 0xB4, 0xC0);
        for (u16 r = 0x90; r < 0xA0; r += 4) ym(c, r, 0);
    }
}
