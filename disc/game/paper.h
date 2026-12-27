/* Sub CPU: draws the printed paper-craft car with the graphics chip. Included by sub.c.
   Each visible panel is one job: a flat picture, stretched and skewed into a 64x64 buffer. The
   camera is far enough away that a panel needs no perspective of its own, so a job is two
   directions and a start point. Jobs queue up, and the chip's "finished" interrupt starts the next.
   The car's middle (0.6m above the ground) lands on the middle of the buffer.

   Word RAM, from the sub CPU's side: */
#define WR         0x080000
#define TRACES     (WR + 0x1800)      /* 8 bytes a line for every job, up to the buffers */
#define CAR_BUFS   (WR + CARBUF)      /* two of 2KB, tiles running down each column */

typedef struct { s16 x, y, z, vy, vz, w, h; u16 map; } Panel;
typedef struct { s16 x, y, z, w, h; u16 map; } Side;
#include "panels.h"

#define GA(r) (*(volatile u16 *)(0xFF8000 + (r)))

typedef struct { u16 map, start, off, w, h, trace; } Job;
Job jobs[32], *volatile job_next, *volatile job_end;           /* chip_done in sub_crt.s runs these */
volatile u16 chip_idle = 1, chip_stopped;                      /* chip_stopped: stopwatch when the last one ended */
void chip_done(void);
void chip_kick(void);                                          /* start the next job if the chip is idle */
void clear_buf(void *end);                                     /* 2KB, from the end down */
void trace_lines(void *t, s32 *p, u16 n);                      /* p: u, v, step along (two words), u and v steps down */

static u8 *trace_at;
static u16 buf_at, njobs;
static u16 chip_t0;

typedef struct { s16 x, y; } Dir;                              /* on screen, y down, 1/4096 pixel a texel */
typedef struct { Dir x, y, z; } Axes;                          /* where the car's own axes point on screen */

static Dir mix(Dir a, s16 p, Dir b, s16 q) {
    Dir r = { (muls(a.x, p) + muls(b.x, q)) >> 14, (muls(a.y, p) + muls(b.y, q)) >> 14 };
    return r;
}

/* one picture: its top left corner (1/16 pixel from the buffer's middle), directions along and down */
static inline s16 facing(Dir a, Dir b) { return (muls(a.x, b.y) - muls(a.y, b.x)) >> 12; }    /* its size on screen; under 16: not towards us */
static void panel(s16 det, s16 ox, s16 oy, Dir a, Dir b, s16 w, s16 h, u16 map) {
    s16 lim = det * 15;                                         /* nearly edge on: too squashed for the chip's steps */
    if (det < 2000 && (a.x > lim || a.x < -lim || a.y > lim || a.y < -lim || b.x > lim || b.x < -lim || b.y > lim || b.y < -lim)) return;

    s16 x0 = ox + 512, x1 = x0, y0 = oy + 512, y1 = y0, t;
    ox = x0; oy = y0;
    t = muls(a.x, w) >> 8; if (t < 0) x0 += t; else x1 += t;
    t = muls(b.x, h) >> 8; if (t < 0) x0 += t; else x1 += t;
    t = muls(a.y, w) >> 8; if (t < 0) y0 += t; else y1 += t;
    t = muls(b.y, h) >> 8; if (t < 0) y0 += t; else y1 += t;
    x0 = (x0 + 7) >> 4; x1 = (x1 + 7) >> 4; y0 = (y0 + 7) >> 4; y1 = (y1 + 7) >> 4;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > 64) x1 = 64;
    if (y1 > 64) y1 = 64;
    if (x1 <= x0 || y1 <= y0) return;

    /* the other way round: how far to move in the picture for a pixel along and a pixel down, 1/2048 */
    s16 ux = divs((s32)b.y << 11, det), uy = divs(-((s32)b.x << 11), det);
    s16 vx = divs(-((s32)a.y << 11), det), vy = divs((s32)a.x << 11, det);
    s16 rx = (x0 << 4) + 8 - ox, ry = (y0 << 4) + 8 - oy;
    s32 p[5];
    p[0] = ((muls(ux, rx) + muls(uy, ry)) << 4) + (32L << 19);  /* pictures start at (32, 32) in their map */
    p[1] = ((muls(vx, rx) + muls(vy, ry)) << 4) + (32L << 19);
    p[2] = ((s32)ux << 16) | (u16)vx;
    p[3] = (s32)uy << 8;
    p[4] = (s32)vy << 8;
    u16 n = y1 - y0;
    if (trace_at + n * 8 > (u8 *)CAR_BUFS) return;
    trace_lines(trace_at, p, n);

    Job *j = job_end;
    j->map = map;
    j->start = (buf_at + (y0 >> 3) * 32 + (x0 >> 3) * 256) >> 2;
    j->off = (y0 & 7) << 3 | (x0 & 7);
    j->w = x1 - x0;
    j->h = n;
    j->trace = (u32)(trace_at - (u8 *)WR) >> 2;
    trace_at += n * 8;
    if (!njobs++) chip_t0 = STOPWATCH;
    job_end = j + 1;
    chip_kick();
}

static inline s16 at_x(const Axes *m, s16 x, s16 y, s16 z) { return (muls(m->x.x, x) + muls(m->y.x, y) + muls(m->z.x, z)) >> 12; }
static inline s16 at_y(const Axes *m, s16 x, s16 y, s16 z) { return (muls(m->x.y, x) + muls(m->y.y, y) + muls(m->z.y, z)) >> 12; }

/* Angles: 65536 = a full turn. yaw: turned right, pitch: nose up, roll: right side down, all from the
   camera's direction; cam: how far down the camera looks. size: pixels a metre, 1/256 (4096 = 16). */
typedef struct { u16 yaw, pitch, roll, cam, spin, steer; s16 size; } Pose;

static void draw_car(const Pose *p, u16 buf) {
    s16 sy = sn(p->yaw) >> 2, cy = cs(p->yaw) >> 2, st = sn(p->cam), ct = cs(p->cam);
    Axes m, g;
    buf_at = CARBUF + buf * 2048;
    clear_buf((u8 *)WR + buf_at + 2048);

    /* flat on the ground first, for the shadow; then with the car's own pitch and roll */
    g.x.x = cy; g.x.y = muls(sy, st) >> 14;
    g.z.x = sy; g.z.y = -(muls(cy, st) >> 14);
    g.y.x = 0;  g.y.y = -(ct >> 2);
    m = g;
    if (p->pitch) { m.y = mix(g.y, cs(p->pitch), g.z, -sn(p->pitch)); m.z = mix(g.z, cs(p->pitch), g.y, sn(p->pitch)); }
    if (p->roll) { Dir x = m.x; m.x = mix(x, cs(p->roll), m.y, -sn(p->roll)); m.y = mix(m.y, cs(p->roll), x, sn(p->roll)); }
    if (p->size != 4096) {
        s16 *v = (s16 *)&m;
        for (u16 i = 0; i < 6; i++) v[i] = muls(v[i], p->size) >> 12;
        v = (s16 *)&g;
        for (u16 i = 0; i < 6; i++) v[i] = muls(v[i], p->size) >> 12;
    }
    Dir back = { -g.z.x, -g.z.y };
    panel(facing(g.x, back), at_x(&g, SHADOW_X, -MIDDLE, SHADOW_Z), at_y(&g, SHADOW_X, -MIDDLE, SHADOW_Z), g.x, back, SHADOW_W, SHADOW_H, SHADOW_MAP);

    Dir flip = { -m.x.x, -m.x.y };
    s16 lx = muls(m.x.x, across[0].x) >> 12, ly = muls(m.x.y, across[0].x) >> 12;      /* they all start at the same x */
    for (const Panel *q = across; q < across + sizeof across / sizeof *across; q++) {
        Dir d = mix(m.y, q->vy, m.z, q->vz), a = q->x > 0 ? flip : m.x;
        s16 det = facing(a, d);
        if (det < 16) continue;
        s16 x = (muls(m.y.x, q->y) + muls(m.z.x, q->z)) >> 12, y = (muls(m.y.y, q->y) + muls(m.z.y, q->z)) >> 12;
        if (q->x > 0) { x -= lx; y -= ly; } else { x += lx; y += ly; }
        panel(det, x, y, a, d, q->w, q->h, q->map);
    }

    /* the side that shows, and its wheels: in the car's own side view, right means forwards on its right side */
    u16 right = muls(m.y.x, m.z.y) - muls(m.y.y, m.z.x) > 0;
    const Side *s = &sides[right];
    Dir a = m.z, down = { -m.y.x, -m.y.y };
    if (!right) { a.x = -a.x; a.y = -a.y; }
    s16 det = facing(a, down);
    if (det >= 16) panel(det, at_x(&m, s->x, s->y, s->z), at_y(&m, s->x, s->y, s->z), a, down, s->w, s->h, s->map);
    s16 wx = right ? WHEEL_X : -WHEEL_X;
    u16 spin = right ? p->spin : -p->spin;
    s16 c = cs(spin) >> 1, k = sn(spin) >> 1;                   /* the wheel's picture has twice the detail */
    for (u16 i = 0; i < 2; i++) {
        s16 z = i ? WHEEL_FRONT : WHEEL_REAR;
        if (i && p->steer) {
            a = mix(m.z, cs(p->steer), m.x, sn(p->steer));
            if (!right) { a.x = -a.x; a.y = -a.y; }
        }
        Dir u = mix(a, c, down, k), v = mix(down, c, a, -k);
        det = facing(u, v);
        if (det >= 16) panel(det, at_x(&m, wx, WHEEL_Y, z) - (muls(u.x + v.x, WHEEL_SIZE) >> 9), at_y(&m, wx, WHEEL_Y, z) - (muls(u.y + v.y, WHEEL_SIZE) >> 9),
              u, v, WHEEL_SIZE, WHEEL_SIZE, WHEEL_MAP);
    }
}

static void chip_setup(void) {
    *(volatile u16 *)0x5F76 = 0x4EF9;                           /* the BIOS's jump for the chip's interrupt */
    *(volatile u32 *)0x5F78 = (u32)chip_done;
    GA(0x58) = 2;                                               /* 32x32 stamps, small map, no repeat */
    GA(0x5C) = 7;                                               /* the buffer is 8 cells tall */
    GA(0x32) |= 2;
}
static void chip_begin(void) {                                  /* once a frame, when we have Word RAM */
    MEMMODE = (MEMMODE & ~0x18) | 0x10;                         /* overwrite, except where the picture is empty */
    job_next = job_end = jobs; njobs = 0; trace_at = (u8 *)TRACES;
}
