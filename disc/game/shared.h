/* Shared by both CPUs: the frame the sub CPU builds in Word RAM each frame, and types. */
#ifndef SHARED_H
#define SHARED_H
typedef unsigned char u8; typedef signed char s8;
typedef unsigned short u16; typedef signed short s16;
typedef unsigned int u32; typedef signed int s32;

#define VIEW_TOP   32         /* first line of the view: 2 blank rows and 2 timer rows above */
#define VIEW_END   208        /* line after the view: 2 blank rows below */
#define VS_N       (VIEW_END - VIEW_TOP)
#define TILT_N     ((VIEW_END - VIEW_TOP) / 2)        /* tilted: 20 columns every 2 lines */
#define LAPS       3

/* settings, changed with X (next; previous with up held), Y (less) and Z (more) */
enum { T_TURN, T_BODY, T_GRIP, T_KEEP, T_PUSH, T_GRAV, T_NOSE, T_WIDE, T_CAM, T_HILL, T_TILT, T_SIDE, T_ROLL, T_LAG, T_GAS, T_LIFT, T_TARM, T_SNOW, T_PULL, T_PACE, T_MASS, T_KNOK, T_ROOF, T_GAP, T_SPIN, T_FALL, T_FOG, T_RUSH, T_BITS, T_CARS, T_AUTO, T_COUNT };

#define PUFFS      10         /* bits of dirt in the air, for each car */
#define CARBUF     0x5000     /* the two 64x64 car pictures, from the start of Word RAM */

#define SHADEBUF   0x6000     /* and their two 64x32 shadows */

typedef struct {
    u16 mode;                 /* how the view is scrolled: */
#define M_FLAT 0              /*   one value a line, from vs */
#define M_TILT 1              /*   20 columns every second line, from vst */
#define M_SPLIT 2             /*   two players: a value for each plane every line, at the start of vst */
#define M_ROOF 3              /*   the canopy: like M_SPLIT, but the backdrop's plane is the canopy's too */
    s16 tilt_now;             /* 1/16 pixel per column */
    s16 sky[20];              /* backdrop vertical scroll per column (only [0] when flat) */
    struct { s16 x, y, shade_y; u16 show, fresh, tall, over; } car[2];     /* top left of each 64x64 car and its 64x32 shadow; fresh: redrawn this frame, bit 0 the car, bit 1 the shadow;
                                 show: 0 hidden, 1 shown, 2 shown but its shadow isn't ready;
                                 tall: rows of tiles that show, from the top (8 is all of it); over: it's in front of our car */
    u16 puffs[2];             /* how many bits of dirt each car has thrown up */
    struct { s16 x, y; u16 cols, fresh;                          /* the board over the line: its top left, and how many columns of tiles; 0: not in sight. fresh: redrawn this frame */
             struct { s16 x, top, foot; u16 wide; } post[2]; } banner;     /* wide: 0 not in sight, or which picture, 1-3 */
#define BANNER_WIDE 312       /* pixels, at most: 39 columns of 3 tiles */
#define WEATHER 3             /* a course's roof: 1 or 2 is a kind of tree, this is snow or rain with fog (weather.h) */
#define FOG_ONLY 4            /* and this is just fog, which leaves room for boxes and tyres */
#define NIGHT 5               /* dark, with headlights (night.h) */
#define FOGGY(roof) ((roof) == WEATHER || (roof) == FOG_ONLY)
    u16 mist[2];              /* how fogged the rival and the banner are, 0-15 */
    u16 fall;                 /* 1 snow, 2 rain */
    s16 go, slide, swing, horizon, spare;                        /* how the camera has moved since the last frame, for the snow and rain: forwards and right, 1/128 m; turned right; the horizon's line */
#define FOG_LINES 112         /* from the top of the view. Two colours of the road's palette for each: at the start of vst */
    struct { s16 y; u16 size, tile; s16 x; } puff[2][PUFFS + 2]; /* and its lamps at night. Just as the sprite table has them, but for the link, and PUFF_TILE to add. 16x8, or 8x8 from PUFF_SMALL on */
#define PUFF_SMALL 24
    u16 halos, pad2; struct { s16 x, y; } halo[2];      /* the glare of our headlights, when they face us */
    u16 speed;                /* km/h */
    u16 lap;                  /* 1..LAPS */
    u16 race, laptime, last, best;     /* in 50ths of a second; 0 = none yet */
    u16 finished;
    u16 place, look;          /* 1-8, or 0 with no rivals; which of the other two liveries the rival in sight has */
    u16 record;               /* finished, with the best time yet */
    u16 tun, tunval;          /* the setting being changed */
    u16 ticks_sim, ticks_road, ticks_tilt, ticks_cars;   /* sub CPU stopwatch, 30.72us each */
    u16 ticks_chip, ticks_wait, jobs, big;        /* chip: first job to last; wait: time we stood waiting for it.
                                 big: what to show in big letters: 1-3 the countdown, BIG_GO, BIG_PLACE + 1-8, 0 nothing */
#define BIG_GO 4
#define BIG_PLACE 4
} Info;                       /* a whole number of longs: change pad to suit */
_Static_assert(sizeof(Info) % 4 == 0, "pad Info to a whole number of longs");

/* beside the road (props.h). Only sent on a course that has any */
#define PROPBUF    0x7000     /* where the graphics chip draws it; the banner's, as they're never both there */
#define PROP_TILES 120        /* the biggest picture. There's room for two in video memory: one showing, one being copied */
#define MOST_TYRES 16
typedef struct {
    s16 x, y;                 /* the box or board: its top left. In bands 4 tiles high, each made of tiles running down its columns */
    u16 cols, rows, set, rank;        /* cols: 0, nothing to show. rank: how many cars are in front of it */
    u16 from, copy, to;       /* tiles to copy this frame: the first, how many, which set */
    u16 tyres, cut[2];        /* stacks, nearest first; how many are in front of the first car, and of the second */
    u16 at, mist;             /* how many stacks are in front of the box; how fogged the box is, 0-15 */
    struct { s16 y; u16 size; s16 x; } tyre[MOST_TYRES];
} Bits;
_Static_assert(sizeof(Bits) % 4 == 0, "pad Bits to a whole number of longs");

typedef struct {
    Info i;
    s16 hs[448];              /* line scroll table: backdrop, road, for each of 224 lines */
    s16 vs[VS_N];
    s16 vst[TILT_N * 20];
    Bits b;
} Frame;
_Static_assert(sizeof(Frame) <= 0x1800, "Frame runs into the traces");

/* the best results so far, as saved: see save.h. Change SAVE_VERSION if the courses change enough that old
   times mean nothing, or if this does: saved times start again */
#define SAVE_CARS 12
#define SAVE_COURSES 10
#define SAVE_MAGIC 0x4D52
#define SAVE_VERSION 2
typedef struct { u16 race, lap; u16 medal; } Best;               /* in 50ths of a second, 0 = none; medal: 1 gold, 2 silver, 3 bronze */
typedef struct {
    u16 magic, version, sum, state;                              /* state: only for telling the main CPU */
#define SAVE_OK 0
#define SAVE_NONE 1            /* there's no backup RAM */
#define SAVE_UNREADY 2         /* not formatted, or not in the usual way */
#define SAVE_FULL 3            /* no room, or it couldn't be written */
    Best best[SAVE_CARS][SAVE_COURSES];
    u16 spare[20];
} Saved;                       /* a whole number of 64-byte blocks */
_Static_assert(sizeof(Saved) % 64 == 0, "pad Saved to whole blocks");

/* main -> sub, in the command registers. Word 4 counts up when the others are ready: the sub CPU
   starts on the next frame then, before the main CPU has finished with Word RAM. */
#define CMD_START 0x8000      /* word 0: start a race: | course << 4 | car */
#define CMD_SPLIT 0x4000      /* with CMD_START: two players */
#define CMD_SHOW  0x2000      /* with CMD_START: no race, just the car to look at */
#define CMD_BESTS 0x1000      /* no race: put the best results (Saved) at the start of Word RAM */
/* word 1: pad held, word 2: pad newly pressed, word 3: vblanks since the last frame */
enum { P_UP = 1, P_DOWN = 2, P_LEFT = 4, P_RIGHT = 8, P_B = 16, P_C = 32, P_A = 64, P_START = 128,
       P_Z = 256, P_Y = 512, P_X = 1024 };

#ifdef __m68k__
/* in assembler because GCC likes to turn C multiplies into 32-bit library calls */
static inline s32 muls(s16 a, s16 b) { s32 r; __asm__("muls.w %2,%0" : "=d"(r) : "0"(a), "dmi"(b) : "cc"); return r; }
static inline u32 mulu(u16 a, u16 b) { u32 r; __asm__("mulu.w %2,%0" : "=d"(r) : "0"(a), "dmi"(b) : "cc"); return r; }
static inline s16 divs(s32 a, s16 b) { __asm__("divs.w %1,%0" : "+d"(a) : "d"(b) : "cc"); return (s16)a; }
static inline u16 divu(u32 a, u16 b) { __asm__("divu.w %1,%0" : "+d"(a) : "d"(b) : "cc"); return (u16)a; }
static inline u16 modu(u32 a, u16 b) { __asm__("divu.w %1,%0" : "+d"(a) : "d"(b) : "cc"); return (u16)(a >> 16); }
/* the top half of a long: far quicker than a shift */
static inline s16 hi(s32 a) { __asm__("swap %0" : "+d"(a) : : "cc"); return (s16)a; }
#else                         /* on the PC, for tools/drive_test.c */
static inline s32 muls(s16 a, s16 b) { return (s32)a * b; }
static inline u32 mulu(u16 a, u16 b) { return (u32)a * b; }
static inline s16 hi(s32 a) { return a >> 16; }
static inline s16 divs(s32 a, s16 b) { return (s16)(a / b); }
static inline u16 divu(u32 a, u16 b) { return (u16)(a / b); }
static inline u16 modu(u32 a, u16 b) { return (u16)(a % b); }
#endif
#endif
