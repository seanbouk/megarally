/* Sub CPU: draws the printed paper-craft car with the graphics chip. Included by sub.c.
   Each visible panel is one job: a flat picture, stretched and skewed into a 64x64 buffer. The
   directions and position are worked out in perspective at its middle; the long side also gets
   smaller along its length ('curve'). Jobs queue up, and the chip's "finished" interrupt starts the next.
   The car's middle (0.6m above the ground) lands on the middle of the buffer. Its shadow has its own
   64x32 buffer, because it stays on the ground when the car jumps, and it's a see-through sprite.

   Word RAM, from the sub CPU's side: */
#define WR         0x080000
#define TRACES     (WR + 0x1800)      /* 8 bytes a line for every job, up to the buffers */
#define SHADE_BUFS (WR + SHADEBUF)    /* two of 1KB */
#define CAR_BUFS   (WR + CARBUF)      /* two of 2KB, tiles running down each column */

typedef struct { s32 u, v; s16 w, h; u16 map; } Pic;           /* its middle, 1/2^19 texel; half its size, 1/256 texel; its map */
typedef struct { s16 flip, y, z, vy, vz; Pic pic; } Panel;     /* full width: middle, 1/1024 m, and the way down it, 1/16384 */
typedef struct { s16 x, y, z; Pic pic; } Side;
typedef struct {
    Panel across[8];
    Side sides[4];
    Pic tyres, shadow;
    s16 wheel_x, wheel_z[2], tyres_z;                          /* wheel_z: rear, front */
    s16 half_l, half_w, track, axle[2];                        /* for the handling, 1/128 m: half its length, width and track; rear and front axles */
} Model;
typedef struct { u16 map; s16 w, h, across, down; } Face;     /* a box's (props.h): size in texels; texels a metre, 1/1024 */
typedef struct { s16 l, w, h; Face end, side, top; } Kind;     /* half its length and width, and its height, 1/128 m */
#include "panels.h"

#define GA(r) (*(volatile u16 *)(0xFF8000 + (r)))

typedef struct { u16 map, cells, start, off, w, h, trace; } Job;
Job jobs[48], *volatile job_next, *volatile job_end;           /* chip_done in sub_crt.s runs these */
volatile u16 chip_idle = 1, chip_stopped;                      /* chip_stopped: stopwatch when the last one ended */
void chip_done(void);
void chip_kick(void);                                          /* start the next job if the chip is idle */
void clear_buf(void *end, u16 kb);                             /* from the end down */
void trace_lines(void *t, s32 *p, u16 n);                      /* p: u, v, step along (two words), u and v steps down */

void trace_curve(void *t, s32 *p, u16 n);                      /* the same, then how the last three change each line */

static u8 *trace_at;
static u16 buf_at, njobs;
static u16 chip_t0;

/* Directions are 1/16384 (of 16 pixels a metre), then 1/4096 pixel a texel for a picture's; points
   are 1/16 pixel, which is 1/256 m. x right, y down, z away from us. */
typedef struct { s16 x, y, z; } Dir;
typedef struct { Dir x, y, z; } Axes;                          /* where the car's own axes point */

static inline Dir mix(Dir a, s16 p, Dir b, s16 q) {            /* a * p + b * q */
    Dir r = { hi((muls(a.x, p) + muls(b.x, q)) << 2), hi((muls(a.y, p) + muls(b.y, q)) << 2), hi((muls(a.z, p) + muls(b.z, q)) << 2) };
    return r;
}
static inline Dir minus(Dir a) { Dir r = { -a.x, -a.y, -a.z }; return r; }
static inline Dir texel(Dir a) { Dir r = { a.x >> 2, a.y >> 2, a.z >> 2 }; return r; }
/* points on the car, 1/1024 m */
static inline Dir at(const Axes *m, s16 x, s16 y, s16 z) {
    Dir r = { hi(muls(m->x.x, x) + muls(m->y.x, y) + muls(m->z.x, z)), hi(muls(m->x.y, x) + muls(m->y.y, y) + muls(m->z.y, z)),
              hi(muls(m->x.z, x) + muls(m->y.z, y) + muls(m->z.z, z)) };
    return r;
}
static inline Dir at_middle(const Axes *m, s16 y, s16 z) {
    Dir r = { hi(muls(m->y.x, y) + muls(m->z.x, z)), hi(muls(m->y.y, y) + muls(m->z.y, z)), hi(muls(m->y.z, y) + muls(m->z.z, z)) };
    return r;
}
static inline s16 size(s16 a) { return a < 0 ? -a : a; }

/* One picture: its middle, and directions along and down it.
   The car is 16m away, so a point's depth in 1/256 m is also how much smaller it looks, in 1/4096.
   Returns whether it faces us. Always inlined, so each kind of panel only has the work it needs. */
enum { PLAIN, CURVE, WHEEL };
static inline __attribute__((always_inline)) u16 panel(const Pic *pic, Dir o, Dir a, Dir b, u16 kind, u16 buf_h) {
    s16 inv = 16384 - (o.z << 2) + (hi(muls(o.z, o.z << 5)) << 1);
    s16 xc = hi(muls(o.x << 2, inv)), yc = hi(muls(o.y << 2, inv));
    if (kind != WHEEL) {
        /* how a texel along and down it moves on screen there: things further back draw in towards the middle */
        s16 x16 = xc << 4, y16 = yc << 4;
        a.x = hi(muls((a.x - hi(muls(x16, a.z))) << 2, inv)); a.y = hi(muls((a.y - hi(muls(y16, a.z))) << 2, inv));
        b.x = hi(muls((b.x - hi(muls(x16, b.z))) << 2, inv)); b.y = hi(muls((b.y - hi(muls(y16, b.z))) << 2, inv));
    }
    s16 det = hi((muls(a.x, b.y) - muls(a.y, b.x)) << 4);       /* its size on screen */
    if (det < 16) return 0;
    if (det < 2000) {                                           /* nearly edge on: too squashed for the chip's steps */
        s16 lim = (det << 4) - det;
        if (a.x > lim || a.x < -lim || a.y > lim || a.y < -lim || b.x > lim || b.x < -lim || b.y > lim || b.y < -lim) return 0;
    }
    s16 hx, hy;
    if (kind == WHEEL) { hx = hi(muls(size(a.x) + size(b.x), pic->w)); hy = hi(muls(size(a.y) + size(b.y), pic->w)); }
    else { hx = hi(muls(size(a.x), pic->w) + muls(size(b.x), pic->h)); hy = hi(muls(size(a.y), pic->w) + muls(size(b.y), pic->h)); }
    s16 mx = hx, my = hy;
    if (kind == CURVE) { mx += hx >> 3; my += hy >> 3; }
    xc += 512; yc += buf_h << 3;
    s16 x0 = (xc - mx + 7) >> 4, x1 = (xc + mx + 7) >> 4, y0 = (yc - my + 7) >> 4, y1 = (yc + my + 7) >> 4;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > 64) x1 = 64;
    if (y1 > (s16)buf_h) y1 = buf_h;
    if (x1 <= x0 || y1 <= y0) return 1;

    /* the other way round: how far to move in the picture for a pixel along and a pixel down, 1/2048 */
    s16 ux, uy, vx, vy;
    if (det > 600) {                                            /* one division is quicker than four */
        s16 over = divu(1L << 24, det);
        ux = hi(muls(b.y, over) << 3); uy = -hi(muls(b.x, over) << 3);
        vx = -hi(muls(a.y, over) << 3); vy = hi(muls(a.x, over) << 3);
    } else {
        ux = divs((s32)b.y << 11, det); uy = divs(-((s32)b.x << 11), det);
        vx = divs(-((s32)a.y << 11), det); vy = divs((s32)a.x << 11, det);
    }
    s16 rx = (x0 << 4) + 8 - xc, ry = (y0 << 4) + 8 - yc;
    s32 p[8];
    p[0] = ((muls(ux, rx) + muls(uy, ry)) << 4) + pic->u;
    p[1] = ((muls(vx, rx) + muls(vy, ry)) << 4) + pic->v;
    p[2] = ((s32)ux << 16) + vx;
    p[3] = (s32)uy << 8;
    p[4] = (s32)vy << 8;
    u16 n = y1 - y0;
    if (trace_at + n * 8 > (u8 *)CAR_BUFS) return 1;
    if (kind == CURVE) {
        /* everything grows by g for a pixel along and k for a pixel down (1/2^18); the squares and
           products that makes, 1/2^16 texel */
        s16 g = (muls(a.z, ux) + muls(b.z, vx)) >> 13, k = (muls(a.z, uy) + muls(b.z, vy)) >> 13;
        s16 up = (muls(ux, k) + muls(uy, g)) >> 13, uq = muls(uy, k) >> 13, ur = muls(ux, g) >> 13;
        s16 vp = (muls(vx, k) + muls(vy, g)) >> 13, vq = muls(vy, k) >> 13, vr = muls(vx, g) >> 13;
        s16 far = hx >> 4, r2 = muls(far, far);                 /* the square along a line can't be done: right at both ends */
        p[0] += (muls((muls(up, rx) + muls(uq, ry)) >> 8, ry) + muls(ur, r2)) << 3;
        p[1] += (muls((muls(vp, rx) + muls(vq, ry)) >> 8, ry) + muls(vr, r2)) << 3;
        p[2] += (muls(up, ry) >> 9 << 16) + (muls(vp, ry) >> 9);
        p[3] += (muls(up, rx) + muls(uq, 2 * ry + 16)) >> 1;
        p[4] += (muls(vp, rx) + muls(vq, 2 * ry + 16)) >> 1;
        p[5] = ((s32)((up + 16) >> 5) << 16) + ((vp + 16) >> 5);
        p[6] = (s32)uq << 4; p[7] = (s32)vq << 4;
        trace_curve(trace_at, p, n);
    } else trace_lines(trace_at, p, n);

    Job *j = job_end;
    j->map = pic->map; j->cells = (buf_h >> 3) - 1;
    j->start = (buf_at >> 2) + (y0 >> 3) * 8 + (x0 >> 3) * (buf_h == 64 ? 64 : 32);
    j->off = (y0 & 7) << 3 | (x0 & 7);
    j->w = x1 - x0;
    j->h = n;
    j->trace = (u32)(trace_at - (u8 *)WR) >> 2;
    trace_at += n * 8;
    if (!njobs++) chip_t0 = STOPWATCH;
    job_end = j + 1;
    chip_kick();
    return 1;
}

/* Angles: 65536 = a full turn. yaw: turned right, pitch: nose up, roll: right side down, all from the
   camera's direction; cam: how far down the camera looks. size: pixels a metre, 1/256 (4096 = 16).
   model: which car. dive: how much further the body pitches than its wheels; hang: wheels down from the body, 1/256 m. */
typedef struct { u16 yaw, pitch, roll, cam, spin, steer; s16 size, dive, hang; u16 model; } Pose;

static void pitched(Axes *r, const Axes *m, u16 by) {
    *r = *m;
    if (by) { s16 c = cs(by), s = sn(by); r->y = mix(m->y, c, m->z, -s); r->z = mix(m->z, c, m->y, s); }
}

static void level(Axes *g, const Pose *p) {                   /* flat on the ground, turned */
    s16 sy = sn(p->yaw), cy = cs(p->yaw), st = sn(p->cam), ct = cs(p->cam), w = p->size << 2;      /* 1/16384 */
    if (p->size > 8191) w = 32767;
    sy = hi(muls(sy, w) << 2); cy = hi(muls(cy, w) << 2);
    g->x.x = cy; g->x.y = hi(muls(sy, st) << 2);    g->x.z = -hi(muls(sy, ct) << 2);
    g->z.x = sy; g->z.y = -hi(muls(cy, st) << 2);   g->z.z = hi(muls(cy, ct) << 2);
    g->y.x = 0;  g->y.y = -hi(muls(ct, w) << 2);    g->y.z = -hi(muls(st, w) << 2);
}

static __attribute__((noinline)) void draw_shadow(const Pose *p, u16 buf) {
    static const Dir middle = { 0, 0, 0 };
    Axes g;
    level(&g, p);
    buf_at = SHADEBUF + buf * 1024;
    clear_buf((u8 *)WR + buf_at + 1024, 1);
    panel(&models[p->model].shadow, middle, texel(g.x), texel(minus(g.z)), PLAIN, 32);
}

/* parts: 1 the lower body, 2 the rest of it, 4 the side and wheels, all in that order; 7 is all of it. They can be in different frames, if the
   pose is the same. took: how long each part did */
#define TOOK(i) { u16 now = STOPWATCH; took[i] = (now - t0) & 0xFFF; t0 = now; }
static __attribute__((noinline)) void draw_car(const Pose *p, u16 buf, u16 parts, u16 *took) {
    u16 t0 = STOPWATCH;
    const Model *car = &models[p->model];
    Axes m, g, r;                                               /* the body; level; the wheels */
    level(&g, p);
    pitched(&r, &g, p->pitch);
    if (p->roll) { Dir x = r.x; s16 c = cs(p->roll), s = sn(p->roll); r.x = mix(x, c, r.y, -s); r.y = mix(r.y, c, x, s); }
    pitched(&m, &r, p->dive);

    buf_at = CARBUF + buf * 2048;
    s16 hang = p->hang << 2;
    if (parts & 3) {
    if (parts & 1) {
    clear_buf((u8 *)WR + buf_at + 2048, 2);
    /* the tyres seen end on, behind the body: the rear pair or the front pair */
    u16 back = r.z.z > 0;
    panel(&car->tyres, at_middle(&r, TYRES_Y - hang, back ? -car->tyres_z : car->tyres_z), texel(back ? r.x : minus(r.x)), texel(minus(r.y)), PLAIN, 64);
    }

    /* how much of the car's top and its end show; every full-width panel is a mixture */
    s16 top = hi(muls(m.x.x, m.y.y) - muls(m.x.y, m.y.x)), end = hi(muls(m.x.x, m.z.y) - muls(m.x.y, m.z.x));
    Dir along = texel(m.x), other = minus(along);
    for (const Panel *q = parts & 1 ? car->across : car->across + 4, *to = parts & 2 ? car->across + 8 : car->across + 4; q < to; q++) {
        if (q == car->across + 4 && parts & 1) TOOK(0)
        s16 f = hi(muls(q->vy, top) + muls(q->vz, end));
        if (q->flip) f = -f;
        if (f < -130) continue;                                 /* well turned away: perspective can't bring it back */
        Dir d = { hi(muls(m.y.x, q->vy) + muls(m.z.x, q->vz)), hi(muls(m.y.y, q->vy) + muls(m.z.y, q->vz)), hi(muls(m.y.z, q->vy) + muls(m.z.z, q->vz)) };
        panel(&q->pic, at_middle(&m, q->y, q->z), q->flip ? other : along, d, PLAIN, 64);
    }

    TOOK(parts >> 1 & 1)
    }
    if (!(parts & 4)) return;

    /* the side that shows, and its wheels: in the car's own side view, right means forwards on its right side */
    s16 shows = hi(muls(m.y.x, m.z.y) - muls(m.y.y, m.z.x));
    u16 right = shows > 0, thin = shows < 500 && shows > -500;   /* thin: use a picture half as long, or it's too squashed */
    const Side *s = &car->sides[right + 2 * thin];
    Dir fwd = right ? m.z : minus(m.z);
    if (thin) { fwd.x >>= 1; fwd.y >>= 1; fwd.z >>= 1; } else fwd = texel(fwd);
    if (!panel(&s->pic, at(&m, s->x, s->y, s->z), fwd, texel(minus(m.y)), CURVE, 64)) goto end;
    s16 wx = right ? car->wheel_x : -car->wheel_x;
    u16 spin = right ? p->spin : -p->spin;
    s16 c = cs(spin) >> 1, k = sn(spin) >> 1;                   /* the wheel's picture has twice the detail */
    for (u16 i = 0; i < 2; i++) {
        Dir a = r.z, u, v;
        if (i && p->steer) { s16 cc = cs(p->steer), ss = sn(p->steer); a.x = hi((muls(a.x, cc) + muls(r.x.x, ss)) << 2); a.y = hi((muls(a.y, cc) + muls(r.x.y, ss)) << 2); }
        if (!right) { a.x = -a.x; a.y = -a.y; }
        u.x = hi(muls(a.x, c) - muls(r.y.x, k)); u.y = hi(muls(a.y, c) - muls(r.y.y, k)); u.z = 0;
        v.x = -hi(muls(r.y.x, c) + muls(a.x, k)); v.y = -hi(muls(r.y.y, c) + muls(a.y, k)); v.z = 0;
        panel(&wheel, at(&r, wx, WHEEL_Y - hang, car->wheel_z[i]), u, v, WHEEL, 64);
    }
end:
    TOOK(2)
}

static void chip_setup(void) {
    *(volatile u16 *)0x5F76 = 0x4EF9;                           /* the BIOS's jump for the chip's interrupt */
    *(volatile u32 *)0x5F78 = (u32)chip_done;
    GA(0x58) = 2;                                               /* 32x32 stamps, small map, no repeat */
    GA(0x32) |= 2;
}
static void chip_begin(void) {                                  /* once a frame, when we have Word RAM */
    MEMMODE = (MEMMODE & ~0x18) | 0x10;                         /* overwrite, except where the picture is empty */
    job_next = job_end = jobs; njobs = 0; trace_at = (u8 *)TRACES;
}
