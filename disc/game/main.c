/* Main CPU: the arcade grid, and showing the frames the sub CPU builds.
   It only touches the VDP between line 208 and line 15 of the next frame; during the view the
   line interrupts in hot.s own it. */
#include "shared.h"
#include "art.h"
#include "courses_main.h"

#define WORDRAM ((u8 *)0x200000)
#define ART     (WORDRAM + 0x10000)
#define CARS    (WORDRAM + 0x20000)       /* 65 frames of 1536 bytes; they stay here */
#define VCTRL   (*(volatile u16 *)0xC00004)
#define VCTRL32 (*(volatile u32 *)0xC00004)
#define VDATA   (*(volatile u16 *)0xC00000)
#define VDATA32 (*(volatile u32 *)0xC00000)
#define MEMMODE (*(volatile u8 *)0xA12003)
#define HVEC    (*(volatile u16 *)0xA12006)
#define COMCMD  ((volatile u16 *)0xA12010)

/* VRAM */
#define MASK_TILE (CAR_TILE + 48)     /* 8 black tiles */
#define V_HS    0xA800
#define V_SPR   0xAC00
#define V_WIN   0xB000
#define V_A     0xC000
#define V_B     0xE000
#define VRAM(a) (0x40000000 | (u32)((a) & 0x3FFF) << 16 | (a) >> 14)
#define CRAM(a) (0xC0000000 | (u32)(a) << 16)
#define VSRAM(a) (0x40000010 | (u32)(a) << 16)

extern volatile u16 vblanks, pad_held, pad_hit;
extern u8 hint_top[], hint_none[];
extern s16 vs_table[], vst_table[];
extern volatile u16 hint_ptr, hint_tilt_ptr, hint_next, hint_rate;
extern u8 hint_flat[], hint_tilt[];
void copy_longs(void *dst, const void *src, u16 longs);
u16 idle_wait(void);

static u16 idle_max, busy, drops;
static u16 best_race[NCARS][NCOURSES];
u16 cost[5];                       /* for headless runs: see tools/cost.sh */
static u16 sel_car, sel_course;

static void dma(u32 src, u16 dst, u16 words) {
    src >>= 1;
    VCTRL = 0x9300 | (words & 255); VCTRL = 0x9400 | words >> 8;
    VCTRL = 0x9500 | (src & 255); VCTRL = 0x9600 | (src >> 8 & 255); VCTRL = 0x9700 | (src >> 16 & 127);
    static volatile u16 cmd[2];       /* the DMA must start from a word write out of work RAM */
    cmd[0] = 0x4000 | (dst & 0x3FFF); cmd[1] = 0x80 | dst >> 14;
    VCTRL = cmd[0];
    VCTRL = cmd[1];
}

static const u8 *blob(u16 i, u32 *len) {
    const u32 *t = (const u32 *)ART + i * 2;
    *len = t[1];
    return ART + t[0];
}
static void put(u32 cmd, u16 i) {
    u32 len; const u16 *p = (const u16 *)blob(i, &len);
    VCTRL32 = cmd;
    for (len >>= 1; len; len--) VDATA = *p++;
}

/* ---- text: on the window plane, palette 3, high priority */
static void at(u16 x, u16 y) { VCTRL32 = VRAM((u32)(V_WIN + y * 128 + x * 2)); }
static u16 ink = 0xE000;
static void ch(u8 c) { VDATA = ink | (c - 32); }
static void str(const char *s) { while (*s) ch(*s++); }
static void num(u16 v, u16 digits, u8 pad) {
    u8 b[5]; u16 i = digits;
    while (i) { b[--i] = '0' + modu(v, 10); v = divu(v, 10); if (!v) break; }
    while (i) b[--i] = pad;
    for (i = 0; i < digits; i++) ch(b[i]);
}
static void time(u16 t) {           /* 50ths -> m:ss.cc */
    if (!t) { str("-:--.--"); return; }
    u16 s = divu(t, 50), c = modu(t, 50) * 2;
    ch('0' + divu(s, 60)); ch(':'); num(modu(s, 60), 2, '0'); ch('.'); num(c, 2, '0');
}
static void clear_window(void) {
    VCTRL32 = VRAM((u32)V_WIN);
    for (u16 i = 0; i < 64 * 28; i++) VDATA = 0xE000;
}

static void setup(void) {
    static const u16 regs[] = { 0x8004, 0x8134, 0x8230, 0x832C, 0x8407, 0x8556, 0x8700, 0x8AFF, 0x8B03, 0x8C81,
                                0x8D2A, 0x8F02, 0x9011, 0x9100, 0x921C };
    for (u16 i = 0; i < sizeof regs / 2; i++) VCTRL = regs[i];
    VCTRL32 = VRAM(0L);
    for (u16 i = 0; i < 0x4000; i++) VDATA32 = 0;
    VCTRL32 = VSRAM(0);
    for (u16 i = 0; i < 40; i++) VDATA = 0;
    put(VRAM(0L), 0);
    put(VRAM((u32)ROAD_BASE * 32), 1);
    put(VRAM((u32)V_B), 2);
    put(VRAM((u32)BACK_BASE * 32), 3);
    put(VRAM((u32)V_A), 4);
    put(CRAM(0), 5); put(CRAM(32), 6); put(CRAM(96), 8);
    VCTRL32 = VRAM((u32)MASK_TILE * 32);
    for (u16 i = 0; i < 64; i++) VDATA32 = 0x11111111;
    clear_window();
}

static u16 car_pals[NCARS][16];
static void grab_pals(void) { u32 len; const u8 *p = blob(7, &len); copy_longs(car_pals, p, len >> 2); }

/* ---- arcade grid */
static void menu(void) {
    VCTRL = 0x8004; VCTRL = 0x8134;
    VCTRL = 0x8F02; VCTRL = 0x8B03; VCTRL = 0x921C;
    VCTRL32 = VRAM((u32)V_SPR); VDATA32 = 0; VDATA32 = 0;
    clear_window();
    at(15, 3); str("MEGA RALLY");
    at(12, 5); str("ARCADE - 3 LAPS");
    for (u16 c = 0; c < NCARS; c++) { at(13 + c * 9, 8); str(car_names[c]); }
    at(3, 22); str("D-PAD CHOOSE   START DRIVE");
    at(3, 24); str("B GO   A BRAKE   START BACK HERE");
    at(3, 25); str("HOLD C AND D-PAD: SETTINGS");
    VCTRL = 0x8174;
    for (;;) {
        for (u16 r = 0; r < NCOURSES; r++) {
            ink = 0xE000;
            at(1, 10 + r * 2); str(course_names[r]);
            for (u16 c = 0; c < NCARS; c++) {
                u8 on = r == sel_course && c == sel_car;
                at(11 + c * 9, 10 + r * 2); ch(on ? '>' : ' '); ch(' '); time(best_race[c][r]);
            }
        }
        u16 v = vblanks; while (v == vblanks) ;
        u16 hit = pad_hit; pad_hit = 0;
        if (hit & P_UP && sel_course) sel_course--;
        if (hit & P_DOWN && sel_course < NCOURSES - 1) sel_course++;
        if (hit & P_LEFT && sel_car) sel_car--;
        if (hit & P_RIGHT && sel_car < NCARS - 1) sel_car++;
        if (hit & (P_START | P_A | P_B)) break;
    }
}

/* ---- timers and readouts, in the two rows above the view */
static u16 pct(u16 ticks) { return divu(mulu(ticks, 100), 651); }     /* 651 x 30.72us = one PAL frame */

static void hud(const Info *f) {
    static const char *const names[T_COUNT] = { "CAM ", "HILL", "TILT", "SIDE", "AUTO" };
    at(0, 2); str("RACE "); time(f->race); str(" LAP "); time(f->laptime);
    str(" TOP "); time(f->best); ch(' ');
    if (f->finished) str("END"); else { ch('0' + f->lap); ch('/'); ch('0' + LAPS); }
    at(0, 3); num(f->speed, 3, ' '); str("KMH ");
    str(names[f->tun]); ch(' '); num(f->tunval[f->tun], 2, ' ');
    str(" SUB"); num(pct(f->ticks_sim + f->ticks_road + f->ticks_tilt), 3, ' ');
    str("% MAIN"); num(busy, 3, ' '); str("% DROP"); num(drops, 3, ' ');
}

static void race(void) {
    static u16 tilted;
    const Frame *w = (const Frame *)WORDRAM;
    static Info info; const Info *f = &info;
    u16 first = 1, last_v;
    VCTRL = 0x8134; VCTRL = 0x9204;                 /* window: top 4 rows only */
    clear_window();
    VCTRL32 = CRAM(64); for (u16 i = 0; i < 16; i++) VDATA = car_pals[sel_car][i];
    tilted = 0; drops = 0; pad_hit = 0; busy = 0;
    last_v = vblanks;
    COMCMD[0] = CMD_START | sel_course << 4 | sel_car; COMCMD[1] = COMCMD[2] = 0; COMCMD[3] = 1; COMCMD[4]++;
    MEMMODE |= 2; while (!(MEMMODE & 2)) ;
    for (;;) {
        u16 idle = idle_wait();                     /* to the next vblank */
        VCTRL = 0x8F02;
        if (MEMMODE & 1) {                          /* a new frame is ready */
            u16 now = vblanks, passed = now - last_v; last_v = now;
            if (!first) drops += passed - 1;
            u16 hit = pad_hit; pad_hit = 0;
            if (hit & P_START) return;
            COMCMD[0] = 0; COMCMD[1] = pad_held; COMCMD[2] = hit; COMCMD[3] = passed;
            COMCMD[4]++;                            /* the sub CPU can start on the next frame */
            tilted = w->i.tilted;
            copy_longs(&info, &w->i, sizeof info / 4);
            if (tilted) copy_longs(vst_table, w->vst, TILT_N * 10);
            else copy_longs(vs_table, w->vs, VS_N / 2);
            dma((u32)w->hs + 2, V_HS, 448);         /* first word is stale on Word RAM DMA: line 0, unseen */
            dma((u32)CARS + mulu(info.car_frame, 1536) + 2, CAR_TILE * 32, 768);
            VCTRL32 = VRAM((u32)CAR_TILE * 32); VDATA = 0;      /* stale here too: always an empty corner */
            MEMMODE |= 2;                           /* hand Word RAM back */
            first = 0;
            VCTRL = 0x8F04;                         /* registers first: writing one loses the address */
            VCTRL32 = VSRAM(0);
            if (tilted) for (u16 c = 0; c < 20; c++) VDATA = f->sky[c];
            else VDATA = f->sky[0];
            VCTRL = 0x8F02;
            {   /* the car: four sprites, high priority, palette 2 */
                static const u8 sx[4] = { 0, 32, 0, 32 }, sy[4] = { 0, 0, 32, 32 }, sz[4] = { 15, 15, 13, 13 }, st[4] = { 0, 16, 32, 40 };
                u16 attr = 0xC000 | CAR_TILE, flip = f->car_flip;
                VCTRL32 = VRAM((u32)V_SPR);
                for (u16 i = 0; i < 4; i++) {
                    VDATA = f->car_y + sy[i] + 128;
                    VDATA = sz[i] << 8 | (i + 1);
                    VDATA = (attr + st[i]) | (flip ? 0x800 : 0);
                    VDATA = f->car_x + (flip ? 32 - sx[i] : sx[i]) + 128;
                }
                /* column scrolling garbles the left 16 pixels: hide them with black sprites */
                for (u16 i = 0; i < 6; i++) {
                    VDATA = tilted ? 128 + VIEW_TOP + i * 32 : 0;
                    VDATA = 7 << 8 | (i < 5 ? i + 5 : 0);
                    VDATA = 0xE000 | MASK_TILE;
                    VDATA = 128;
                }
            }
            hud(f);
            cost[0] = f->ticks_sim; cost[1] = f->ticks_road; cost[2] = f->ticks_tilt; cost[3] = busy; cost[4] = drops;
            if (f->finished && (!best_race[sel_car][sel_course] || f->race < best_race[sel_car][sel_course]))
                best_race[sel_car][sel_course] = f->race;
            first = 0;
            busy = idle >= idle_max ? 0 : 100 - divu(mulu(idle, 100), idle_max);
        }
        if (first) continue;
        /* arm the line interrupts for this frame */
        VCTRL = tilted ? 0x8B07 : 0x8B03;
        VCTRL = 0x8F00;                             /* flat: every write goes to the same scroll value */
        if (tilted) VCTRL = 0x8F04;
        hint_ptr = (u16)(u32)vs_table; hint_tilt_ptr = (u16)(u32)vst_table;
        hint_next = (u16)(u32)(tilted ? hint_tilt : hint_flat);
        hint_rate = tilted ? 0x8A01 : 0x8A00;
        HVEC = (u16)(u32)hint_none;                 /* swallow any interrupt left pending */
        VCTRL = 0x8A0F;
        VCTRL = 0x8014;
        __asm__ volatile("nop\n nop\n nop");
        HVEC = (u16)(u32)hint_top;
    }
}

int main(void) {
    setup(); grab_pals();
    idle_wait(); idle_max = idle_wait();            /* a whole frame with nothing to do */
    for (;;) {
        menu();
        VCTRL = 0x8134;
        race();
        VCTRL = 0x8004; VCTRL = 0x8AFF;
    }
}
