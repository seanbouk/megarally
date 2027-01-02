/* Main CPU: the arcade grid, and showing the frames the sub CPU builds.
   It only touches the VDP between line 208 and line 15 of the next frame; during the view the
   line interrupts in hot.s own it. */
#include "shared.h"
#include "art.h"
#include "courses_main.h"
#include "trackside.h"

#define WORDRAM ((u8 *)0x200000)
#define ART     (WORDRAM + 0x10000)
#define VCTRL   (*(volatile u16 *)0xC00004)
#define VCTRL32 (*(volatile u32 *)0xC00004)
#define HV      (*(volatile u16 *)0xC00008)
#define VDATA   (*(volatile u16 *)0xC00000)
#define VDATA32 (*(volatile u32 *)0xC00000)
#define MEMMODE (*(volatile u8 *)0xA12003)
#define HVEC    (*(volatile u16 *)0xA12006)
#define COMCMD  ((volatile u16 *)0xA12010)

/* VRAM */
/* CAR_TILE: two cars of 64 tiles, each running down 8 columns */
#define MASK_TILE (CAR_TILE + 128)    /* 8 black tiles */
#define CLEAR_TILE (MASK_TILE + 8)
#define SHADE_TILE (CLEAR_TILE + 1)   /* the two cars' shadows, 32 tiles each */
#define PUFF_TILE (SHADE_TILE + 64)   /* dirt in the air: 24 tiles of 16x8, then 12 small ones. 12 spare */
#define MEDAL_TILE (PUFF_TILE + 48)   /* gold, silver, bronze, none: 4 tiles each */
                                      /* then ROOF_TILE, the canopy */
#define HALO_TILE (ROOF_TILE + 112)   /* at night, after the beam: the glare of our headlights, 32x32 */
#define PROP_TILE (ROOF_TILE + 129)   /* beside the road: two sets of PROP_TILES after the banner's, then the tyres */
#define FOG_TILE  1335                /* solid fog, where there's no snow or rain: the last one before the third big letter's */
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
extern volatile u32 hint_split_ptr;
extern u8 hint_flat[], hint_tilt[], hint_split[];
void copy_longs(void *dst, const void *src, u16 longs);
u16 idle_wait(void);

/* what's only used in menus and while loading is made small, not fast: work RAM is nearly full */
#define SMALL __attribute__((noinline, optimize("Os")))
static u16 idle_max, busy, drops;
static Saved bests __attribute__((aligned(4)));                  /* only good on the grid, which fetches it each time: a race uses the space for rival_pals */
u16 cost[10];                      /* for headless runs: see tools/cost.sh */
static u16 spr[80 * 4];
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

/* For fog: the far rows of the road are one flat shade of each colour (the bands would flicker), so make them a chequer of the light and dark shades.
   They reach each step of the fog on different lines, which breaks up the joins. New tiles: after the banner's, or where the backdrop's were if boxes need that */
static SMALL void dither(u16 picture, u16 map, u16 tiles, u16 next) {
    static const u8 swap[2][16] = DITHER;
    u16 *made = (u16 *)vst_table;                                /* borrowed: nothing's being shown. 3.5KB */
    u32 len; const u16 *m = (const u16 *)blob(map, &len); const u8 *t = blob(tiles, &len);
    for (u16 i = 0; i < ROAD_TILES; i++) made[i] = 0;
    for (u16 set = 0; set < 64; set += 16) for (u16 y = set; y < set + 4; y++) for (u16 x = 0; x < 64; x++) {
        u16 v = m[y * 64 + x], n = (v & 0x7FF) - ROAD_BASE;
        if (!made[n]) {
            made[n] = next;
            VCTRL32 = VRAM((u32)next * 32); next++;
            const u8 *p = t + n * 32;
            for (u16 r = 0; r < 8; r++) for (u16 k = 0; k < 2; k++) {
                u16 a = *p++, b = *p++;
                if (r & 1) VDATA = (a & 0xF0) << 8 | swap[picture][a & 15] << 8 | (b & 0xF0) | swap[picture][b & 15];
                else VDATA = swap[picture][a >> 4] << 12 | (a & 15) << 8 | swap[picture][b >> 4] << 4 | (b & 15);
            }
        }
        VCTRL32 = VRAM((u32)V_B + (y * 64 + x) * 2); VDATA = (v & 0xF800) | made[n];
    }
}

static u16 road_now, roof_now;       /* which road picture is loaded; which canopy plane A has on it, 0 for none */
/* The road normally has priority, and the cars too. On a course with a canopy the canopy has it instead, so it's in front of the cars */
static SMALL void load_road(u16 picture, u16 roof, u16 line) {
    static const u8 tiles[2] = { 1, 5 }, map[2] = { 2, 6 }, dirt[2] = { 9, 12 };
    if (roof_now == FOG_ONLY) put(VRAM((u32)BACK_BASE * 32), 3);           /* the backdrop's tiles, which dither() used */
    road_now = picture | line << 8; roof_now = roof;
    put(VRAM((u32)ROAD_BASE * 32), tiles[picture]);
    u32 len; const u16 *p = (const u16 *)blob(map[picture], &len);
    VCTRL32 = VRAM((u32)V_B);
    for (len >>= 1; len; len--) VDATA = roof && !FOGGY(roof) ? *p++ & 0x7FFF : *p++;
    if (line) {                      /* it only uses the first of the road's two looks: the other one is the start line */
        p = (const u16 *)(WORDRAM + EXTRA_AT);
        VCTRL32 = VRAM((u32)V_B + 32 * 128);
        for (u16 i = 0; i < 32 * 64; i++) VDATA = roof && !FOGGY(roof) ? *p++ & 0x7FFF : *p++;
        VCTRL32 = VRAM((u32)LINE_TILE * 32);
        for (u16 i = 0; i < LINE_TILES * 16; i++) VDATA = *p++;
    }
    if (FOGGY(roof)) {           /* the backdrop is nothing but fog: one tile. Then the snow and rain's tiles, two bits a pixel */
        u16 fog_tile = roof == WEATHER ? ROOF_TILE : FOG_TILE;
        VCTRL32 = VRAM((u32)fog_tile * 32);
        for (u16 i = 0; i < 8; i++) VDATA32 = 0x99999999;
        p = (const u16 *)(WORDRAM + FLAKES_AT);
        if (roof == WEATHER) for (u16 i = 0; i < FLAKE_TILES * 8; i++) {
            u16 v = *p++;
            for (u16 half = 0; half < 2; half++) { u16 o = 0; for (u16 k = 0; k < 4; k++, v <<= 2) o = o << 4 | (v >> 14 ? (v >> 14) + 9 : 0); VDATA = o; }
        }
        VCTRL32 = VRAM((u32)V_A);
        for (u16 i = 0; i < 64 * 64; i++) VDATA = 0x2000 | fog_tile;
        dither(picture, map[picture], tiles[picture], roof == WEATHER ? DITHER_TILE : BACK_BASE);
    } else if (roof == NIGHT) {      /* the beam, a row of cells for each distance: how many cells are all lit and their tile, then those at its edge. Its left half is the same, flipped */
        const u16 *back = (const u16 *)blob(4, &len) + 24 * 64;
        const u8 *b = WORDRAM + BEAM_AT;
        VCTRL32 = VRAM((u32)ROOF_TILE * 32);
        for (u16 i = 0; i < BEAM_TILES * 8; i++) for (u16 k = 0, v = b[(i >> 3) * 4 + (i & 3)]; k < 2; k++, v <<= 4) VDATA = (v >> 7 & 1) << 12 | (v >> 6 & 1) << 8 | (v >> 5 & 1) << 4 | (v >> 4 & 1);
        b += BEAM_TILES * 4;
        VCTRL32 = VRAM((u32)HALO_TILE * 32);
        for (u16 i = 0; i < 128; i++) for (u16 k = 0, v = *b++; k < 2; k++, v <<= 4) VDATA = ((v >> 7 & 1) << 12 | (v >> 6 & 1) << 8 | (v >> 5 & 1) << 4 | (v >> 4 & 1)) * 14;
        for (u16 y = 0; y < 64; y++) {
            VCTRL32 = VRAM((u32)V_A + y * 128);
            if (y >= 24 && y < 40) { for (u16 x = 0; x < 64; x++) VDATA = *back++ & 0x7FFF; continue; }
            u16 row[32];
            u16 same = *b++, t = *b++;
            for (u16 x = 0; x < 32; x++) {
                if (x >= same && x) t = t & 128 ? 255 : *b++;    /* the last has bit 7 */
                row[x] = (t & 127) == 127 ? CLEAR_TILE : 0xE000 | (ROOF_TILE + (t & 127));
            }
            for (u16 x = 32; x; ) VDATA = row[--x] ^ 0x800;
            for (u16 x = 0; x < 32; x++) VDATA = row[x];
        }
    } else if (roof) {
        /* the plane: its lower half at rows 0-191, the backdrop round its horizon at 192-319, then its upper half.
           We have the right half of it; the left is the same, flipped */
        static const u16 offs[] = ROOF_OFFS, sizes[] = ROOF_SIZES;
        const u16 *art = (const u16 *)(WORDRAM + ROOF_AT + offs[roof - 1]), *back = (const u16 *)blob(4, &len) + 24 * 64;
        VCTRL32 = VRAM((u32)V_A);
        for (u16 y = 24; y < 24 + 64; y++) {
            if (y >= 48 && y < 64) { for (u16 x = 0; x < 64; x++) VDATA = *back++ | 0x8000; continue; }
            p = art + (y < 48 ? y : y - 64) * 32;
            for (u16 x = 32; x; ) VDATA = p[--x] ^ 0x800;
            for (u16 x = 0; x < 32; x++) VDATA = p[x];
        }
        p = art + 48 * 32;
        VCTRL32 = VRAM((u32)ROOF_TILE * 32);
        for (u16 i = 0; i < sizes[roof - 1] * 16; i++) VDATA = *p++;
    } else put(VRAM((u32)V_A), 4);
    put(VRAM((u32)PUFF_TILE * 32), dirt[picture]);
    static const u32 lamps[48] = {
        0, 0, 0, 0x00088000, 0x00088000, 0, 0, 0,   0, 0, 0x00888000, 0x08898800, 0x08898800, 0x00888000, 0, 0,      /* the rival's tail lights, far and near */
        0x00080808, 0x00808888, 0x08088999, 0x80889999, 0x08889999, 0x80088999, 0x00808888, 0x00080808,                  /* ours */
        0x08080800, 0x88880080, 0x99988008, 0x99998880, 0x99998808, 0x99988080, 0x88880800, 0x08080800,
        0, 0, 0x00099000, 0x00999900, 0x00999900, 0x00099000, 0, 0,   0x00999900, 0x09999990, 0x99999999, 0x99999999, 0x99999999, 0x99999999, 0x09999990, 0x00999900 };      /* headlights */
    for (u16 i = 0; i < 48; i++) VDATA32 = lamps[i];
}

static SMALL void setup(void) {
    static const u16 regs[] = { 0x8004, 0x8134, 0x8230, 0x832C, 0x8407, 0x8556, 0x8700, 0x8AFF, 0x8B03, 0x8C81,
                                0x8D2A, 0x8F02, 0x9011, 0x9100, 0x921C };
    for (u16 i = 0; i < sizeof regs / 2; i++) VCTRL = regs[i];
    VCTRL32 = VRAM(0L);
    for (u16 i = 0; i < 0x4000; i++) VDATA32 = 0;
    VCTRL32 = VSRAM(0);
    for (u16 i = 0; i < 40; i++) VDATA = 0;
    put(VRAM(0L), 0);
    load_road(0, 0, 0);
    put(VRAM((u32)BACK_BASE * 32), 3);
    put(CRAM(96), 8);
    put(VRAM((u32)MEDAL_TILE * 32), 10);
    VCTRL32 = VRAM((u32)MASK_TILE * 32);
    for (u16 i = 0; i < 64; i++) VDATA32 = 0x11111111;
    clear_window();
}

static u16 car_pals[NCARS][16], medal_pal[12], course_pals[NCOURSES][32];
static void grab_pals(void) {
    u32 len; const u8 *p = blob(7, &len); copy_longs(car_pals, p, len >> 2);
    p = blob(11, &len); copy_longs(medal_pal, p, len >> 2);
    p = blob(13, &len); copy_longs(course_pals, p, len >> 2);
}

/* ---- arcade grid */
static void page(void) {            /* a blank text page */
    VCTRL = 0x8004; VCTRL = 0x8134;
    VCTRL = 0x8F02; VCTRL = 0x8B03; VCTRL = 0x921C; VCTRL = 0x8C81;
    VCTRL32 = VRAM((u32)V_SPR); VDATA32 = 0; VDATA32 = 0;
    VCTRL32 = CRAM(0); VDATA = 0;       /* the border: the loader and the courses leave their own colour in it */
    clear_window();
}

/* Something has gone wrong: say what, and stay there. who: 0 the main CPU has crashed, 1 the sub CPU has,
   2 it's not answering. kind: 0 address, 1 illegal... (hot.s), or how far it had got starting up */
#define SUBSTAT ((volatile u16 *)0xA12020)
void stopped(u32 who, u32 kind, u32 where) {
    static const char *const names[] = { "MAIN CPU CRASHED", "SUB CPU CRASHED", "SUB CPU NOT ANSWERING" };
    __asm__ volatile("move.w #0x2700,%sr");
    page();
    VCTRL32 = CRAM(96 + 2); VDATA = 0x006; VCTRL32 = CRAM(96 + 30); VDATA = 0xEEE; VCTRL32 = CRAM(0); VDATA = 0x006;
    at(3, 5); str("SORRY, THE GAME HAS STOPPED");
    at(3, 8); str(names[who]);
    at(3, 10); str("KIND "); num(kind, 2, '0'); str("  AT ");
    for (s16 i = 28; i >= 0; i -= 4) { u16 d = where >> i & 15; ch(d < 10 ? '0' + d : 'A' + d - 10); }
    at(3, 12); str("STEP "); num(SUBSTAT[1], 5, '0'); str("  MEMORY "); num(MEMMODE, 3, '0');
    at(3, 15); str("A PHOTO OF THIS WOULD HELP");
    VCTRL = 0x8174;
    for (;;) ;
}
/* waiting for the sub CPU: since is the vblank we started at */
static void check_sub(u16 since) {
    if (SUBSTAT[0] == 0xDEAD) stopped(1, SUBSTAT[2], (u32)SUBSTAT[3] << 16 | SUBSTAT[4]);
    if ((u16)(vblanks - since) > 400) stopped(2, SUBSTAT[1], 0);
}

/* To the sub CPU. Until it takes: on the Mega SD, setting the bit once wasn't always enough. No interrupts, or a quick
   sub CPU could have given it back before we look, and we'd give it away again */
static void give_wordram(void) {
    u16 sr;
    __asm__ volatile("move.w %%sr,%0\n move.w #0x2700,%%sr" : "=d"(sr));
    do MEMMODE |= 2; while (!(MEMMODE & 2));
    __asm__ volatile("move.w %0,%%sr" : : "d"(sr) : "cc");
}

static void get_bests(void) {       /* from the sub CPU, which looks after them */
    u16 since = vblanks;
    while ((u16)(SUBSTAT[1] - 6) > 2) check_sub(since);       /* until it has started, and is watching COMCMD */
    COMCMD[0] = CMD_BESTS; COMCMD[4]++;
    give_wordram();
    while (!(MEMMODE & 1)) check_sub(since);
    copy_longs(&bests, WORDRAM, sizeof bests / 4);
}

/* The grid: a column for each car. The chosen one is wide enough for its times, the others just for a medal,
   which leaves room for nine cars. */
#define GRID_X 11
#define GRID_Y 5                    /* ten courses just fit */
#define WIDE_COL 11                 /* > medal time */
#define MOST_NARROW ((39 - GRID_X - WIDE_COL) / (NCARS - 1))
#define NARROW_COL (MOST_NARROW > 3 ? 3 : MOST_NARROW)
#define WHITE 0xE000
#define GREY  0xC000

static void medal(u16 x, u16 y, u16 m) {
    u16 t = 0xE000 | (MEDAL_TILE + (m ? m - 1 : 3) * 4);
    at(x, y); VDATA = t; VDATA = t + 2;
    at(x, y + 1); VDATA = t + 1; VDATA = t + 3;
}

static SMALL void grid(void) {
    for (u16 y = GRID_Y - 3; y < GRID_Y + NCOURSES * 2; y++) { at(GRID_X, y); for (u16 x = GRID_X; x < 40; x++) VDATA = WHITE; }
    for (u16 r = 0; r < NCOURSES; r++) {
        ink = r == sel_course ? WHITE : GREY;
        at(1, GRID_Y + r * 2); str(course_names[r]);
    }
    for (u16 c = 0, x = GRID_X, low = 0; c < NCARS; c++) {
        u16 on = c == sel_car;
        ink = on ? WHITE : GREY;
        at(x + on, GRID_Y - 2 - (on ? 0 : low)); str(on ? car_names[c] : car_codes[c]);        /* up and down, or they'd run together */
        if (!on) low ^= 1;
        for (u16 r = 0; r < NCOURSES; r++) {
            const Best *b = &bests.best[c][r];
            u16 y = GRID_Y + r * 2;
            medal(x + on, y, b->medal);
            if (!on) continue;
            ink = r == sel_course ? WHITE : GREY;
            at(x, y); ch(r == sel_course ? '>' : ' ');
            at(x + 3, y); time(b->race);
        }
        x += on ? WIDE_COL : NARROW_COL;
    }
    ink = WHITE;
    at(GRID_X - 7, GRID_Y + NCOURSES * 2); str("BEST LAP  "); time(bests.best[sel_car][sel_course].lap);
}

static u16 menu(void) {             /* 1: tests wanted */
    page();
    put(VRAM((u32)MEDAL_TILE * 32), 10);            /* the race puts big letters there */
    get_bests();
    VCTRL32 = CRAM(96 + 4); for (u16 i = 0; i < 12; i++) VDATA = medal_pal[i];       /* race() puts the cars' colours back */
    VCTRL32 = CRAM(64 + 2); VDATA = 0;
    VCTRL32 = CRAM(64 + 30); VDATA = 0x888;
    if (!bests.state) { at(6, 1); str("MEGA RALLY   ARCADE - 3 LAPS"); }
    else {
        at(1, 1); str(bests.state == SAVE_FULL ? "NOT SAVING: THE BACKUP RAM IS FULL" :
                      bests.state == SAVE_NONE ? "NOT SAVING: NO BACKUP RAM" : "NOT SAVING: BACKUP RAM NOT FORMATTED");
    }
    at(1, 26); str("START DRIVE AND BACK   C TESTS");
    at(1, 27); str("B GO  A BRAKE  C HANDBRAKE  XYZ TUNE");
    grid();
    VCTRL = 0x8174;
    for (;;) {
        u16 v = vblanks; while (v == vblanks) ;
        u16 hit = pad_hit; pad_hit = 0;
        if (hit & P_UP && sel_course) sel_course--;
        if (hit & P_DOWN && sel_course < NCOURSES - 1) sel_course++;
        if (hit & P_LEFT && sel_car) sel_car--;
        if (hit & P_RIGHT && sel_car < NCARS - 1) sel_car++;
        if (hit & (P_UP | P_DOWN | P_LEFT | P_RIGHT)) grid();
        if (hit & P_C) return 1;
        if (hit & (P_START | P_A | P_B)) return 0;
    }
}

/* ---- timers and readouts, in the two rows above the view */
static u16 pct(u16 ticks) { return divu(mulu(ticks, 100), 651); }     /* 651 x 30.72us = one PAL frame */

static void nth(u16 p) {                         /* 3 letters */
    if (!p) { str("   "); return; }
    ch('0' + p); str(p == 1 ? "ST" : p == 2 ? "ND" : p == 3 ? "RD" : "TH");
}

/* The banner's tiles go where this course has room: after the start line's in the road's, or where the canopy would be. 117 for the board, then 3 widths of post */
static u16 banner_tile, banner_attr;
#define POST_TILE (banner_tile + BANNER_WIDE / 8 * 3)
static SMALL void banner_setup(u16 roof) {
    static const u32 posts[3] = { 0x000E0000, 0x00EF1000, 0x0EEFF100 };
    banner_tile = roof == WEATHER ? ROOF_TILE + 1 + FLAKE_TILES : roof && roof != FOG_ONLY ? LINE_TILE + LINE_TILES : ROOF_TILE;
    banner_attr = FOGGY(roof) ? 0xA000 : 0xC000;             /* in fog it has the backdrop's palette, which is free, to fade with */
    VCTRL32 = VRAM((u32)POST_TILE * 32);
    for (u16 i = 0; i < 3; i++) for (u16 k = 0; k < 32; k++) VDATA32 = posts[i];
}

static void hud(const Info *f) {
    static const char *const names[T_COUNT] = { "TURN", "BODY", "GRIP", "KEEP", "PUSH", "GRAV", "NOSE", "WIDE", "CAM ", "HILL", "TILT", "SIDE", "ROLL", "LAG ", "GAS ", "LIFT", "TARM", "SNOW", "PULL", "PACE", "MASS", "KNOK", "ROOF", "GAP ", "SPIN", "FALL", "FOG ", "RUSH", "BITS", "CARS", "AUTO" };
    /* tilted views are short of time: a quarter each frame in turn */
    static u16 turn;
    turn++;
    u16 all = f->mode != M_TILT, part = turn & 3;
    if (all || part == 0) { at(0, 2); str("RACE "); time(f->race); if (f->record) str("  NEW BEST  "); else { str(" LAP "); time(f->laptime); } }
    if (all || part == 1) {
        at(24, 2); str(" TOP "); time(f->best); ch(' ');
        if (f->finished) str("END"); else { ch('0' + f->lap); ch('/'); ch('0' + LAPS); }
    }
    if (f->finished && f->place) {
        if (!all && part != 2) return;
        at(0, 3); str("FINISHED "); nth(f->place);
        str(f->place == 1 ? "  GOLD MEDAL  " : f->place == 2 ? "  SILVER MEDAL" : f->place == 3 ? "  BRONZE MEDAL" : "  NO MEDAL    "); str("  PRESS START ");
        return;
    }
    if (all || part == 2) {
        at(0, 3); num(f->speed, 3, ' '); str("KMH "); nth(f->place); ch(' ');
        str(names[f->tun]); ch(' '); num(f->tunval, 2, ' ');
    }
    if (all || part == 3) {
        at(18, 3); str(" SUB"); num(pct(f->ticks_sim + f->ticks_road + f->ticks_tilt + f->ticks_cars), 3, ' ');
        str(" MAIN"); num(busy, 3, ' '); str(" DR"); num(drops, 3, ' ');
    }
}

static void ms(u16 ticks) {         /* 30.72us each -> n.n ms */
    u16 t = divu(mulu(ticks, 315), 1024);
    num(divu(t, 10), 2, ' '); ch('.'); ch('0' + modu(t, 10));
}
static void hud_show(const Info *f) {
    at(0, 2); str("PANELS "); num(f->jobs, 2, ' '); str("  SET UP"); ms(f->ticks_cars); str("MS  CHIP"); ms(f->ticks_chip); str("MS");
    at(0, 3); str("D-PAD A B TURN   C 1-2 CARS   DROP"); num(drops, 4, ' ');
}

static void picture(const u8 *from, u16 to, u16 words) {
    dma((u32)from + 2, to, words);
    VCTRL32 = VRAM((u32)to); VDATA = *(const u16 *)from;            /* the first word is stale on Word RAM DMA */
}

/* Big letters: 16x32 each, up to three. Tiles: the medals' (only the grid needs those), then the last 8 there are. Ours is the
   palette with colours to spare: 14 is the letters', 15 their lower half's. Their edge is 1 */
static u16 big_now, big_tile[3], big_x;
static void big_letters(u16 what) {
    static const u8 text[][4] = { "", "1", "2", "3", "GO", "1ST", "2ND", "3RD", "4TH", "5TH", "6TH", "7TH", "8TH" };
    static const u16 colours[4][2] = { { 0xEEE, 0xAAA }, { 0x4CE, 0x08C }, { 0xEEE, 0xCAA }, { 0x48C, 0x24A } };       /* white, gold, silver, bronze */
    big_now = what;
    u16 n = 0, place = what > BIG_PLACE ? what - BIG_PLACE : 0;
    for (; n < 3 && text[what][n]; n++) {
        u16 k = 0; while (BIG_LETTERS[k] != text[what][n]) k++;
        big_tile[n] = n == 2 ? 1336 : MEDAL_TILE + n * 8;
        picture(WORDRAM + BIG_AT + k * 256, big_tile[n] * 32, 128);
    }
    big_x = 160 - n * 9 + 1;
    for (; n < 3; n++) big_tile[n] = 0;
    if (place > 3) place = 0;
    VCTRL32 = CRAM(64 + 28); VDATA = colours[place][0]; VDATA = colours[place][1];
}

#include "flakes.h"

/* beside the road: the stacks of tyres from one number to another, and the box or board */
static Bits bits;
static u16 by_road, night, side_attr;
static u16 *tyre_sprites(u16 *s, u16 *n, u16 from, u16 to) {
    for (; from < to; from++) {
        u16 k = bits.tyre[from].size;
        *s++ = bits.tyre[from].y - tyre_high[k] + 128; *s++ = tyre_size[k] << 8 | (*n)++; *s++ = side_attr + PROP_TILE + 2 * PROP_TILES + tyre_at[k]; *s++ = bits.tyre[from].x - tyre_wide[k] + 128;
    }
    return s;
}
static u16 *prop_sprites(u16 *s, u16 *n);
static u16 *beside_sprites(u16 *s, u16 *n, u16 from, u16 to, u16 rank) {      /* the tyres, and the box in its place among them */
    if (!bits.cols || bits.rank != rank) return tyre_sprites(s, n, from, to);
    u16 at = bits.at < from ? from : bits.at > to ? to : bits.at;
    return tyre_sprites(prop_sprites(tyre_sprites(s, n, from, at), n), n, at, to);
}
static u16 *prop_sprites(u16 *s, u16 *n) {
    u16 t = side_attr + PROP_TILE + (bits.set ? PROP_TILES : 0), y = bits.y + 128;
    for (s16 rows = bits.rows; rows > 0; rows -= 4, y += 32) {
        u16 tall = rows > 4 ? 4 : rows, x = bits.x + 128;
        for (s16 cols = bits.cols; cols > 0; cols -= 4, x += 32) {
            u16 wide = cols > 4 ? 4 : cols;
            *s++ = y; *s++ = (wide - 1) << 10 | (tall - 1) << 8 | (*n)++; *s++ = t; *s++ = x;
            t += wide * tall;
        }
    }
    return s;
}

/* the sprite table: the mask first (it must win), then 16 strips of 8 pixels a car */
static void sprites(const Info *f) {
    u16 *s = spr, n = 1, front = f->mode == M_ROOF ? 0 : 0x8000;       /* under the canopy, or in front of everything */
    if (f->mode == M_TILT) for (u16 i = 0; i < 6; i++) {        /* column scrolling garbles the left 16 pixels: hide them */
        *s++ = 128 + VIEW_TOP + i * 32; *s++ = 7 << 8 | n++; *s++ = 0xE000 | MASK_TILE; *s++ = 128;
    }
    if (f->big) for (u16 i = 0; i < 3; i++) if (big_tile[i]) {   /* the countdown, or where we finished */
        *s++ = 128 + 72; *s++ = 7 << 8 | n++; *s++ = 0xC000 | big_tile[i]; *s++ = 128 + big_x + i * 18;
    }
    /* the banner comes before the cars: where there are more than 20 sprites on a line the last go missing, and a shadow is missed least */
    for (u16 i = 0, x = f->banner.x + 128, t = banner_attr + banner_tile; i < f->banner.cols; i += 4, x += 32, t += 12) {
        u16 more = f->banner.cols - i;
        s16 lean = f->tilt_now ? muls(f->tilt_now, x - 128 - 144) >> 8 : 0;
        lean += f->banner.y; if (lean < VIEW_TOP) lean = VIEW_TOP;      /* not over the timers */
        *s++ = lean + 128; *s++ = (more > 3 ? 3 : more - 1) << 10 | 2 << 8 | n++; *s++ = t; *s++ = x;
    }
    for (u16 i = 0; i < 2; i++) if (f->banner.post[i].wide) {
        s16 y = f->banner.post[i].top, foot = f->banner.post[i].foot;
        for (; y < foot; y += 32) {                              /* the last one overlaps the one above */
            u16 tall = foot - y >= 32 ? 4 : (foot - y + 7) >> 3;
            s16 at_y = foot - y >= 32 ? y : foot - tall * 8;
            *s++ = at_y + 128; *s++ = (tall - 1) << 8 | n++; *s++ = banner_attr + POST_TILE + (f->banner.post[i].wide - 1) * 4; *s++ = f->banner.post[i].x + 128;
        }
    }
#define PUFFS_IN(c, from, to, most) { \
        const u32 *p = (const u32 *)&f->puff[c][from]; \
        for (u16 i = (to) - (from); i && n < most; i--, s += 4) { ((u32 *)s)[0] = *p++ | n++; ((u32 *)s)[1] = *p++ + ((u32)PUFF_TILE << 16); } }
    for (u16 j = 0; j < 2; j++) {                                /* ours first, so it covers the rival, unless that's nearer */
        if (by_road) {
            s = beside_sprites(s, &n, j ? bits.cut[0] : 0, bits.cut[j], j);
        }
        u16 c = j ^ f->car[1].over, tall = f->car[c].tall;
        if (f->mode != M_SPLIT) PUFFS_IN(c, 0, f->puffs[c], 36)      /* all from wheels we can see, so in front of it. At most, so there's always room for the cars, 16 each */
        if (!f->car[c].show) continue;
        u16 y = f->car[c].y + 128, x = f->car[c].x + 128, t = (night && !c ? 0x8000 : front) + (c ? 0x6000 : 0x4000) + CAR_TILE + c * 64;
        for (u16 i = 0; i < 8; i++, x += 8, t += 8) {
            *s++ = y;      *s++ = (tall < 4 ? tall - 1 : 3) << 8 | n++; *s++ = t;     *s++ = x;
            if (tall < 5) continue;
            *s++ = y + 32; *s++ = (tall - 5) << 8 | n++; *s++ = t + 4; *s++ = x;
        }
    }
    if (by_road) {
        s = beside_sprites(s, &n, bits.cut[1], bits.tyres, 2);
    }
    for (u16 c = 0; c < 2; c++) if (f->car[c].show == 1 && f->car[c].tall == 8) for (u16 i = 0; i < 2; i++) {        /* the shadows, behind both */
        *s++ = f->car[c].shade_y + 128; *s++ = 15 << 8 | n++; *s++ = front + 0x6000 + SHADE_TILE + c * 32 + i * 16; *s++ = f->car[c].x + 128 + i * 32;
    }
    if (night) for (u16 i = 0; i < f->halos; i++) { *s++ = f->halo[i].y + 128; *s++ = 15 << 8 | n++; *s++ = 0xE000 + HALO_TILE; *s++ = f->halo[i].x + 128; }
    if (f->mode == M_SPLIT) for (u16 c = 0; c < 2; c++) PUFFS_IN(c, 0, f->puffs[c], 80)                          /* last: the cars and shadows already fill the 20 sprites a line can have */
    if (n == 1) { spr[0] = spr[1] = 0; s += 4; } else s[-3] &= 0xFF00;
    if (falling && f->fall && n > 1 && n < 80) {                 /* the snow, ready since the last frame: as much as there's room for */
        u16 from = n > FIRST_FLAKE ? n : FIRST_FLAKE;
        s[-3] |= from;
        dma((u32)(flake_spr + (from - FIRST_FLAKE) * 4) & 0xFFFFFF, V_SPR + from * 8, (80 - from) * 4);
    }
    dma((u32)spr & 0xFFFFFF, V_SPR, s - spr);
}

/* a colour, n fifteenths of the way to another */
static u16 blend(u16 a, u16 b, u16 n) {
    u16 o = 0;
    for (u16 k = 1; k < 13; k += 4) { s16 x = a >> k & 7, y = b >> k & 7; o |= (x + (s16)((muls(y - x, n) * 17 + 128) >> 8)) << k; }
    return o;
}
#define prop_fade ((u16 (*)[6])flake_scale)     /* there's no snow where there are boxes */
#define rival_pals ((u16 (*)[16][12])&bests)                     /* at each step of the fog */
_Static_assert(sizeof bests >= 2 * 16 * 12 * 2, "rival_pals needs the room");
static u16 banner_pals[16][5];
extern u32 fog_table[], fog_where[];
extern u8 hint_fog[];
void fog_ready(void);

static __attribute__((noinline)) void race(u16 kind) {        /* kind: 0, CMD_SPLIT or CMD_SHOW */
    static u16 mode, look;
    const Frame *w = (const Frame *)WORDRAM;
    static Info info; const Info *f = &info;
    u16 first = 1, last_v, moved = 0;
    VCTRL = 0x8C89;                                 /* shadow mode: colour 15 of palette 3 darkens what's behind a sprite */
    VCTRL = 0x8134; VCTRL = 0x9204;                 /* window: top 4 rows only */
    clear_window();
    u16 roof = kind ? 0 : course_roof[sel_course];
    u16 line = course_line[sel_course];
    if ((course_picture[sel_course] | line << 8) != road_now || roof != roof_now) load_road(course_picture[sel_course], roof, line);
    VCTRL32 = CRAM(0); for (u16 i = 0; i < 32; i++) VDATA = course_pals[sel_course][i];
    u16 rival = sel_car == NCARS - 1 ? 0 : sel_car + 1, other = rival == NCARS - 1 ? 0 : rival + 1;
    look = 0;
    u16 fog = FOGGY(roof), fog_is = course_pals[sel_course][31], rival_mist = 0, banner_mist = 99, prop_mist = 99;
    falling = roof == WEATHER; night = roof == NIGHT; side_attr = night ? 0x2000 : 0xA000;
    for (u16 l = 0; l < (fog ? 16 : 1); l++) {
        for (u16 i = 0; i < 12; i++) { rival_pals[0][l][i] = blend(car_pals[rival][i + 2], fog_is, l); rival_pals[1][l][i] = blend(car_pals[other][i + 2], fog_is, l); }
        for (u16 i = 0; i < 5; i++) banner_pals[l][i] = blend(i == 0 ? 0 : i == 3 ? 0xEEE : i == 4 ? 0xAAA : car_pals[sel_car][i + 11], fog_is, l);
    }
    if (fog) {
        if (falling) { flakes_setup(); flake_tile = ROOF_TILE + 1; }
        for (u16 i = 0; i < FOG_LINES; i++) fog_where[i] = CRAM((i & 7) * 4);
        VCTRL32 = CRAM(34); for (u16 i = 1; i < 16; i++) VDATA = i == 10 ? course_pals[sel_course][30] : i == 11 ? course_pals[sel_course][29] : fog_is;
    }
    VCTRL32 = CRAM(64); for (u16 i = 0; i < 16; i++) VDATA = night && i > 1 && i != 8 && i < 14 ? blend(car_pals[sel_car][i], 0x200, 6) : car_pals[sel_car][i];        /* ours isn't dimmed, so its tail lights shine: the rest of it has to be darker */
    VCTRL32 = CRAM(96 + 4); for (u16 i = 2; i < 14; i++) VDATA = car_pals[rival][i];     /* shares the timers' palette */
    VCTRL32 = CRAM(64 + 28); VDATA = 0xEEE; VDATA = 0xAAA;         /* the banner and big letters */
    if (!kind) banner_setup(roof);
    by_road = !kind && course_props[sel_course];
    if (by_road) {
        VCTRL32 = CRAM(32 + 20); for (u16 i = 0; i < 6; i++) VDATA = prop_pal[i];
        put(VRAM((u32)(PROP_TILE + 2 * PROP_TILES) * 32), 14);
        if (fog) {                                  /* each size of tyre in the colours it has at that distance; and the box's, for each step of the fog */
            u32 len; const u16 *p = (const u16 *)blob(14, &len);
            VCTRL32 = VRAM((u32)(PROP_TILE + 2 * PROP_TILES) * 32);
            for (u16 k = 0; k < 10; k++) for (u16 i = mulu((tyre_size[k] >> 2) + 1, ((tyre_size[k] & 3) + 1) * 16); i; i--) {
                u16 v = *p++, o = 0;
                for (u16 j = 0; j < 4; j++, v <<= 4) o = o << 4 | (v >> 12 ? tyre_fog[k][(v >> 12) - 10] : 0);
                VDATA = o;
            }
            VCTRL32 = CRAM(32 + 4); for (u16 i = 0; i < 6; i++) VDATA = tyre_fog_pal[i];
            for (u16 l = 0; l < 16; l++) for (u16 i = 0; i < 6; i++) prop_fade[l][i] = blend(prop_pal[i], fog_is, l);
        }
        bits.cols = bits.tyres = 0;
    }
    if (kind == CMD_SPLIT) {
        VCTRL = 0x918A;                             /* the window also covers the right half, below the timers... */
        VCTRL = 0x8238;                             /* ...and both planes show the road map: A left, B right */
        for (u16 y = 4; y < 28; y++) { at(20, y); for (u16 x = 0; x < 20; x++) VDATA = CLEAR_TILE; }
    }
    mode = 0; drops = 0; pad_hit = 0; busy = 0; big_now = 0;
    last_v = vblanks;
    COMCMD[0] = CMD_START | kind | sel_course << 4 | sel_car; COMCMD[1] = COMCMD[2] = 0; COMCMD[3] = 1; COMCMD[4]++;
    give_wordram();
    for (;;) {
        u16 idle = idle_wait();                     /* to the next vblank */
        VCTRL = 0x8F02;
        if (MEMMODE & 1) {                          /* a new frame is ready */
            u16 now = vblanks, passed = now - last_v; last_v = now;
            if (!first) drops += passed - 1;
            moved = passed;
            u16 hit = pad_hit; pad_hit = 0;
            if (hit & P_START) return;
            COMCMD[0] = 0; COMCMD[1] = pad_held; COMCMD[2] = hit; COMCMD[3] = passed;
            COMCMD[4]++;                            /* the sub CPU can start on the next frame */
            copy_longs(&info, &w->i, sizeof info / 4);
            mode = info.mode;
            if (info.look != look || info.mist[0] != rival_mist) {                /* the next rival, in its own colours; or it's come out of the fog a bit */
                look = info.look; rival_mist = info.mist[0]; const u32 *p = (const u32 *)rival_pals[look][rival_mist];
                VCTRL32 = CRAM(96 + 4); for (u16 i = 0; i < 6; i++) VDATA32 = *p++;
            }
            if (fog && info.mist[1] != banner_mist && (!by_road || info.banner.cols || info.banner.post[0].wide || info.banner.post[1].wide)) {
                prop_mist = 99;
                banner_mist = info.mist[1]; const u16 *p = banner_pals[banner_mist];
                VCTRL32 = CRAM(34); VDATA = *p++;
                VCTRL32 = CRAM(32 + 24); for (u16 i = 0; i < 4; i++) VDATA = *p++;
            }
            if (fog) copy_longs(fog_table, w->vst, FOG_LINES + 8);
            if (mode >= M_SPLIT) copy_longs(vst_table, w->vst, VS_N);
            else if (mode == M_TILT) copy_longs(vst_table, w->vst, TILT_N * 10);
            else copy_longs(vs_table, w->vs, VS_N / 2);
            dma((u32)w->hs + 2, V_HS, 448);         /* first word is stale on Word RAM DMA: line 0, unseen */
            for (u16 c = 0; c < 2; c++) {
                if (info.car[c].fresh & 1) picture(WORDRAM + CARBUF + c * 2048, (CAR_TILE + c * 64) * 32, 1024);
                if (info.car[c].fresh & 2) picture(WORDRAM + SHADEBUF + c * 1024, (SHADE_TILE + c * 32) * 32, 512);
            }
            if (info.banner.fresh) picture(WORDRAM + 0x7000, banner_tile * 32, info.banner.cols * 48);
            if (by_road) {
                copy_longs(&bits, &w->b, sizeof bits / 4);
                if (fog && bits.cols && bits.mist != prop_mist) {
                    prop_mist = bits.mist; banner_mist = 99; const u32 *p = (const u32 *)prop_fade[prop_mist];
                    VCTRL32 = CRAM(32 + 20); VDATA32 = *p++; VDATA32 = *p++; VDATA32 = *p;
                }
                if (bits.copy) picture(WORDRAM + PROPBUF + bits.from * 32, (PROP_TILE + (bits.to ? PROP_TILES : 0) + bits.from) * 32, bits.copy * 16);
            }
            if (info.big != big_now) big_letters(info.big);
            give_wordram();                         /* hand Word RAM back */
            first = 0;
            if (mode < M_SPLIT) {
                VCTRL = 0x8F04;                     /* registers first: writing one loses the address */
                VCTRL32 = VSRAM(0);
                if (mode == M_TILT) for (u16 c = 0; c < 20; c++) VDATA = f->sky[c];
                else VDATA = f->sky[0];
                VCTRL = 0x8F02;
            }
            sprites(f);
            if (kind == CMD_SHOW) hud_show(f); else hud(f);
            cost[0] = f->ticks_sim; cost[1] = f->ticks_road; cost[2] = f->ticks_tilt; cost[3] = busy; cost[4] = drops;
            cost[5] = f->ticks_cars; cost[6] = f->ticks_chip; cost[7] = f->ticks_wait; cost[8] = f->jobs;
            first = 0;
            busy = idle >= idle_max ? 0 : 100 - divu(mulu(idle, 100), idle_max);
        }
        else check_sub(last_v);
        if (first) continue;
        /* arm the line interrupts for this frame */
        VCTRL = mode == M_TILT ? 0x8B07 : 0x8B03;
        if (fog) {                                  /* the road's colours, as they are at its far end */
            const u32 *p = fog_table + FOG_LINES;
            VCTRL = 0x8F02; VCTRL32 = CRAM(0); for (u16 i = 0; i < 8; i++) VDATA32 = *p++;
            fog_ready();
        }
        VCTRL = fog ? 0x8F02 : mode == M_TILT ? 0x8F04 : mode >= M_SPLIT ? 0x8F02 : 0x8F00;        /* flat: every write goes to the same scroll value */
        hint_ptr = (u16)(u32)vs_table; hint_tilt_ptr = (u16)(u32)vst_table; hint_split_ptr = (u32)vst_table;
        hint_next = (u16)(u32)(fog ? hint_fog : mode == M_TILT ? hint_tilt : mode >= M_SPLIT ? hint_split : hint_flat);
        hint_rate = mode == M_TILT ? 0x8A01 : 0x8A00;
        {   /* the line we were ready by, counting on from 224; the picture starts at line 16, which is 105 */
            u16 v = HV >> 8;
            u16 at_line = v >= 224 ? 0 : v < 202 ? v + 89 : v - 202 + 35;
            if (!first && at_line > cost[9]) cost[9] = at_line;
        }
        HVEC = (u16)(u32)hint_none;                 /* swallow any interrupt left pending */
        VCTRL = 0x8A0F;
        VCTRL = 0x8014;
        __asm__ volatile("nop\n nop\n nop");
        HVEC = (u16)(u32)hint_top;
        if (falling && moved) { flakes(f, moved); moved = 0; }       /* for the next frame, while this one's being shown */
    }
}

/* ---- tests */
/* How much can be copied into video memory with the screen off from 'line' to line 15? One copy a
   frame, a little bigger each time, until one is still going when the picture should start. */
static u16 copy_limit(u16 line, u32 src) {
    /* The line counter goes 0-258, then 202-255 (seen as a byte). The VDP's own 'in the border' flag
       is no use here: it's always set while the screen is off. */
    u16 words = 4096;
    for (;; words += 64) {
        while ((HV >> 8) != 100) ;
        while ((HV >> 8) < line) ;
        VCTRL = 0x8134;
        dma(src, 0x2000, words);
        u16 v = HV >> 8;
        while ((HV >> 8) < 16 || (HV >> 8) >= 202) ;
        VCTRL = 0x8174;
        if (v > 15 && v < 202) return words - 64;
    }
}
static SMALL void copy_test(void) {
    static const struct { const char *name; u16 line; u32 src; } t[4] = {
        { "WORK RAM  FROM LINE 224", 224, 0xFF1000 }, { "WORD RAM  FROM LINE 224", 224, 0x210000 },
        { "WORK RAM  FROM LINE 208", 208, 0xFF1000 }, { "WORD RAM  FROM LINE 208", 208, 0x210000 } };
    page();
    at(3, 3); str("COPYING INTO VIDEO MEMORY PER FRAME");
    at(3, 5); str("SCREEN OFF UNTIL LINE 16");
    VCTRL = 0x8174;
    for (u16 i = 0; i < 4; i++) {
        at(3, 8 + i * 2); str(t[i].name); str("  ...");
        __asm__ volatile("move.w #0x2700,%sr");
        u16 words = copy_limit(t[i].line, t[i].src);
        __asm__ volatile("move.w #0x2000,%sr");
        cost[i] = words;
        at(27, 8 + i * 2); num(words * 2, 5, ' '); str(" BYTES");
    }
    at(3, 18); str("ONE CAR PICTURE IS 2048 BYTES");
    at(3, 24); str("START GO BACK");
    pad_hit = 0;
    while (!(pad_hit & P_START)) ;
    pad_hit = 0;
    page();
    setup();                                        /* the test copied rubbish over the pictures */
}

static u16 tests(void) {
    static const char *const names[3] = { "PRINTED CAR", "TWO PLAYERS", "COPYING SPEED" };
    static u16 sel;
    for (;;) {
        page();
        at(15, 3); str("TESTS");
        at(3, 20); str("TWO PLAYERS USES THE CAR AND COURSE");
        at(3, 21); str("PICKED ON THE GRID. YOU ARE ON THE LEFT");
        at(3, 24); str("UP DOWN CHOOSE   START GO   C BACK");
        VCTRL = 0x8174;
        for (;;) {
            for (u16 i = 0; i < 3; i++) { at(12, 8 + i * 3); ch(i == sel ? '>' : ' '); ch(' '); str(names[i]); }
            u16 v = vblanks; while (v == vblanks) ;
            u16 hit = pad_hit; pad_hit = 0;
            if (hit & P_UP && sel) sel--;
            if (hit & P_DOWN && sel < 2) sel++;
            if (hit & P_C) return 0;
            if (hit & (P_START | P_A | P_B)) break;
        }
        if (sel == 0) return CMD_SHOW;
        if (sel == 1) return CMD_SPLIT;
        copy_test();
    }
}

__attribute__((optimize("Os"))) int main(void) {
    setup(); grab_pals();
    idle_wait(); idle_max = idle_wait();            /* a whole frame with nothing to do */
    for (;;) {
        u16 kind = 0;
        if (menu()) { kind = tests(); if (!kind) continue; }
        VCTRL = 0x8134;
        race(kind);
        VCTRL = 0x8004; VCTRL = 0x8AFF; VCTRL = 0x9100; VCTRL = 0x8230;
    }
}
