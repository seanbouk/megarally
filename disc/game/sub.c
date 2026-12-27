/* Sub CPU: moves the car and builds the frame's scroll tables in Word RAM.
   Distances: 1/128 m for the course and camera, 1/4096 m for the car. Angles: 65536 = full turn.
   Heading 0 is +z, positive turns right. Road rows: see tools/gen_game.py. */
#include "shared.h"

typedef struct { s32 x, z; s16 y, head; s8 bank; u8 side; u16 pad; } Seg;     /* one 4m piece of centreline */
typedef struct { const Seg *seg; u16 n; } Course;
#include "courses.h"

#define FR        ((Frame *)0x080000)
#define MEMMODE   (*(volatile u8 *)0xFF8003)
#define COMCMD    ((volatile u16 *)0xFF8010)
#define STOPWATCH (*(volatile u16 *)0xFF800C)

#define FOCAL     256
#define CAM_BACK  16          /* metres behind the car */
#define HORIZON   56          /* screen line of a level horizon */
#define SEGLEN    512         /* 4m in 1/128 m */
#define DRAW      58          /* segments drawn ahead of the camera */
#define NEAR      384         /* 3m */

static inline s16 sn(u16 a) { return sintab[a >> 6]; }
static inline s16 cs(u16 a) { return sintab[(u16)(a + 16384) >> 6]; }

static const Course *co;
static u16 car, seg, lap_started;
static s32 px, pz;            /* car, 1/4096 m */
static s32 vx, vz;            /* velocity, 1/65536 m per step */
static u16 heading, yaw;      /* car heading, camera yaw */
static s16 steer, lat;        /* smoothed steering; distance from the centreline, 1/128 m */
static s16 speed;             /* forward, 1/4096 m per step */
static s16 cam_y, ground, slope, bank_now;
static u16 lap, race, laptime, last, best, finished;
static u16 tun = T_CAM;
static u16 val[T_COUNT] = { 12, 4, 4, 0, 0 };      /* 6.0m, 100%, 1px, course's own, off */
static const u16 valmax[T_COUNT] = { 18, 8, 16, 2, 1 };
static const u16 valmin[T_COUNT] = { 7, 0, 0, 0, 0 };

/* placeholder handling, just enough to tell the cars apart: engine, grip kept per step (/256), steering */
static const struct { s16 power, slide, turn; } cars[3] = { { 15, 244, 250 }, { 16, 248, 205 }, { 17, 238, 270 } };

static s16 seg_y(const Seg *s) { return (s16)(muls(s->y, val[T_HILL]) >> 2); }

static void start(u16 cmd) {
    co = &courses[(cmd >> 4) & 15]; car = cmd & 15;
    const Seg *s = co->seg;
    seg = 0; px = s->x << 5; pz = s->z << 5;
    vx = vz = 0; heading = yaw = s->head; steer = lat = speed = 0;
    cam_y = ground = seg_y(s); slope = 0; bank_now = 0;
    lap = 1; race = laptime = last = best = finished = 0;
}

static void step(u16 pad) {
    const Seg *s = &co->seg[seg];
    s16 want = 0, go = pad & P_B, stop = pad & P_A;

    if (val[T_AUTO]) {        /* autopilot: aim at the centreline a few pieces ahead */
        u16 a = seg + 4; if (a >= co->n) a -= co->n;
        s16 err = (s16)(co->seg[a].head - heading) - (s16)muls(lat, 6);
        want = err > 1500 ? 256 : err < -1500 ? -256 : divs(err, 6);
        a += 6; if (a >= co->n) a -= co->n;
        s16 bend = co->seg[a].head - s->head; if (bend < 0) bend = -bend;
        s16 lim = bend > 9000 ? 1300 : bend > 5000 ? 1900 : 3000;
        go = speed < lim; stop = speed > lim + 300;
    } else {
        if (pad & P_LEFT) want = -256;
        if (pad & P_RIGHT) want = 256;
    }
    steer += (want - steer) >> 3;

    /* turn rate rises quickly with speed, then eases off */
    s16 sp = speed < 0 ? -speed : speed;
    s16 eff = sp < 800 ? sp : 800 - ((sp - 800) >> 3);
    heading += (s16)(muls((s16)(muls(steer, cars[car].turn) >> 8), eff) >> 10);

    s16 sh = sn(heading), ch = cs(heading);
    s16 wx = vx >> 4, wz = vz >> 4;                              /* 1/4096 m per step */
    s32 f = (muls(wx, sh) + muls(wz, ch)) >> 10;                 /* 1/65536 m per step */
    s32 l = (muls(wx, ch) - muls(wz, sh)) >> 10;
    l = muls((s16)(l >> 2), cars[car].slide) >> 6;               /* sideways speed dies away */
    s16 fs = f >> 4;
    if (go) f += cars[car].power << 4;
    if (stop) f -= fs > -400 ? 36 << 4 : 0;
    f -= (muls(fs, fs) >> 16) << (fs > 0 ? 0 : 1);               /* air drag sets the top speed */
    f -= fs >> 6;
    s16 al = lat < 0 ? -lat : lat;
    if (al > 560) f -= fs >> 1;                                  /* off the road */
    speed = f >> 4;
    s16 ls = l >> 4;
    vx = (muls(speed, sh) + muls(ls, ch)) >> 10;
    vz = (muls(speed, ch) - muls(ls, sh)) >> 10;
    px += vx >> 4; pz += vz >> 4;

    /* where are we along the course? */
    for (u16 i = 0; i < 4; i++) {
        s16 dx = (px >> 5) - s->x, dz = (pz >> 5) - s->z, a = sn(s->head), b = cs(s->head);
        s16 along = (muls(dx, a) + muls(dz, b)) >> 14;
        lat = (muls(dx, b) - muls(dz, a)) >> 14;
        if (along >= SEGLEN) {
            if (++seg == co->n) {
                seg = 0;
                if (lap_started && !finished) {
                    last = laptime; laptime = 0;
                    if (!best || last < best) best = last;
                    if (lap == LAPS) finished = 1; else lap++;
                }
            }
            if (seg == co->n >> 1) lap_started = 1;              /* halfway: no lap by reversing */
            if (seg == 0) lap_started = 0;
        } else if (along < 0 && seg) seg--;
        else {
            /* ground height, slope and bank under the car */
            const Seg *t = seg + 1 == co->n ? co->seg : s + 1;
            s16 y0 = seg_y(s), y = y0 + (muls(seg_y(t) - y0, along) >> 9);
            ground = y; cam_y += (y - cam_y) >> 2;
            u16 k = seg + 5; if (k >= co->n) k -= co->n;
            slope += (((seg_y(&co->seg[k]) - y0) >> 1) - slope) >> 3;
            bank_now += (s->bank * 16 - bank_now) >> 4;
            break;
        }
        s = &co->seg[seg];
    }
    if (lat > 2048 || lat < -2048) {                             /* lost: back on the road */
        px = s->x << 5; pz = s->z << 5; vx = vz = 0; speed = 0; heading = yaw = s->head;
    }
    yaw += (s16)(heading - yaw) >> 4;                            /* the camera swings in late */
    if (!finished) { race++; laptime++; }
}

/* scroll for every line of the view, worked out a little past the bottom for the tilt */
static s16 lvs[260];
void tilt_column(s16 *dst, const s16 *src, s16 off);       /* sub_crt.s: 88 values, every 40 bytes */
void copy_vs(s16 *dst, const s16 *src);

static void road(void) {
    s16 sy = sn(yaw), cy = cs(yaw);
    s32 cx = (px >> 5) - (muls(sy, CAM_BACK) >> 7), cz = (pz >> 5) - (muls(cy, CAM_BACK) >> 7);
    s16 eye = cam_y + val[T_CAM] * 64;
    s16 hor = (HORIZON << 4) + slope * 3;                        /* looking along the slope */
    s16 bottom = bank_now && val[T_TILT] ? 256 : VIEW_END;
    s16 y = bottom;                                              /* lines from here down are done */
    s16 psy = 0, psx = 0, prow = 0, pz1 = 0;
    u16 k = seg < 5 ? seg + co->n - 5 : seg - 5, set = 0, have = 0;

    for (u16 i = 0; i < DRAW; i++) {
        const Seg *s = &co->seg[k];
        s16 dx = s->x - cx, dz = s->z - cz;
        s16 z = (muls(dx, sy) + muls(dz, cy)) >> 14;
        if (z >= NEAR && z > pz1) {
            s16 x = (muls(dx, cy) - muls(dz, sy)) >> 14;
            s16 sc = divu((u32)FOCAL * 128 * 256, z);            /* pixels a metre, 8.8 */
            s32 xs = muls(x, sc) >> 11;
            if (xs > 16000) xs = 16000;
            if (xs < -16000) xs = -16000;
            s16 nsx = xs, nsy = hor + (s16)(muls(eye - seg_y(s), sc) >> 11);
            s16 ang = s->head - (s16)yaw; if (ang < 0) ang = -ang;
            s16 row = mulu(sc, sectab[(u16)ang > 16384 ? 64 : ang >> 8]) >> 16;   /* half width, 1/16 px */
            if (!have) {                                         /* nothing nearer: hold this one */
                have = 1; psy = bottom << 4; if (psy <= nsy) psy = nsy;
                psx = nsx; prow = row;
            }
            s16 top = (nsy + 15) >> 4;
            if (top < VIEW_TOP) top = VIEW_TOP;
            if (top < y) {
                s16 h = psy - nsy, ddx = 0, dr = 0;
                if (h >= 16) {
                    s16 d = nsx - psx, lim = h > 1050 ? 32767 : (s16)muls(h, 31);
                    ddx = d > lim ? 32767 : d < -lim ? -32767 : divs((s32)d << 10, h);
                    d = row - prow;
                    dr = d > lim ? 32767 : d < -lim ? -32767 : divs((s32)d << 10, h);
                }
                s16 t = psy - ((y - 1) << 4);
                /* 16.16 from here. The row's scroll value is row - line, so it gains one a line. */
                s16 base = set - (y - 1), n = y - top;
                s32 dx32 = (s32)ddx << 6, dr32 = (s32)dr << 6;
                s32 ax = ((s32)psx << 12) + (muls(ddx, t) << 2), ar = ((s32)prow << 12) + (muls(dr, t) << 2);
                s16 *v = &lvs[y], *hh = &FR->hs[y * 2];
                s16 r0 = ar >> 16, r1 = (ar + (muls(n - 1, dr) << 6)) >> 16, x0 = ax >> 16, x1 = (ax + (muls(n - 1, ddx) << 6)) >> 16;
                if (r0 >= 2 && r1 >= 2 && r0 <= 126 && r1 <= 126 && x0 < 220 && x1 < 220 && x0 > -220 && x1 > -220) {
                    ar += (s32)base << 16; ax -= 96L << 16; dr32 += 65536;
                    for (n--; n >= 0; n--) {
                        *--v = ar >> 16;
                        *--hh = ax >> 16; hh--;
                        ax += dx32; ar += dr32;
                    }
                } else for (; n > 0; n--) {                      /* near an end of the ranges: check each line */
                    s16 r = ar >> 16, hx = ax >> 16;
                    if (r > 126) r = 126;
                    if (r < 2) r = 2;
                    if (hx > 350 - r) hx = 350 - r;              /* the plane repeats: keep the next copy off screen */
                    if (hx < r - 350) hx = r - 350;
                    *--v = base + r; base++;
                    *--hh = hx - 96; hh--;
                    ax += dx32; ar += dr32;
                }
                y = top;
            }
            psy = nsy; psx = nsx; prow = row; pz1 = z;
            if (y <= VIEW_TOP) break;
        } else if (have) break;                                  /* the road doubles back */
        u16 side = val[T_SIDE] ? val[T_SIDE] - 1 : s->side;
        set = (side << 8) | ((k & 1) << 7);
        k++;
        if (i > 20) { k++; i++; }                                /* far off, fewer pieces will do */
        if (i > 36) { k += 2; i += 2; }
        if (k >= co->n) k -= co->n;
    }
    s16 lasthx = FR->hs[y * 2 + 1], *v = &lvs[y], *h = &FR->hs[y * 2];
    for (; y > VIEW_TOP; ) { y--; *--v = -y; *--h = lasthx; h--; }   /* sky: the see-through rows */

    s16 back = -(s16)(mulu(yaw, 1536) >> 16);
    h = &FR->hs[VIEW_TOP * 2];
    for (s16 c = (VIEW_END - VIEW_TOP) / 8 - 1; c >= 0; c--) {
        h[0] = back; h[2] = back; h[4] = back; h[6] = back; h[8] = back; h[10] = back; h[12] = back; h[14] = back; h += 16;
    }

    /* the backdrop's horizon is at row 256 of its plane */
    FR->i.sky[0] = 256 - (hor >> 4);
}

static void tilt(void) {
    s16 k = muls(bank_now >> 4, val[T_TILT]) >> 4;               /* 1/16 pixel per column */
    FR->i.tilt_now = k;
    FR->i.tilted = k != 0;
    if (!k) {
        copy_vs(FR->vs, &lvs[VIEW_TOP]);
        return;
    }
    /* split into even and odd lines, with sky above, so a column is one straight read */
    static s16 half[2][24 + 128];
    s16 *e = half[0], *o = half[1], *s = &lvs[VIEW_TOP];
    for (s16 y = VIEW_TOP - 48; y < VIEW_TOP; y += 2) { *e++ = -y; *o++ = -y - 1; }
    for (s16 c = (256 - VIEW_TOP) / 2; c > 0; c--) { *e++ = *s++; *o++ = *s++; }
    s16 sky = FR->i.sky[0];
    for (s16 c = 0; c < 20; c++) {
        /* turning right (bank > 0) drops the right side: this column shows the line 'off' higher */
        s16 off = (s16)muls(k, 2 * c - 19) >> 5, y = 48 - off;
        FR->i.sky[c] = sky - off;
        tilt_column(&FR->vst[c], &half[y & 1][y >> 1], off);
    }
}

static u16 mark;
static u16 lapse(void) { u16 now = STOPWATCH & 0xFFF, d = (now - mark) & 0xFFF; mark = now; return d; }

int main(void) {
    Info *f = &FR->i;
    start(0);
    for (;;) {
        while (!(MEMMODE & 2)) ;                                 /* until the main CPU hands Word RAM over */
        lapse();
        u16 cmd = COMCMD[0], pad = COMCMD[1], hit = COMCMD[2], n = COMCMD[3];
        if (cmd & CMD_START) { start(cmd); lap_started = 0; n = 1; }
        if (hit & P_C) tun = tun + 1 == T_COUNT ? 0 : tun + 1;
        if (hit & P_UP && val[tun] < valmax[tun]) val[tun]++;
        if (hit & P_DOWN && val[tun] > valmin[tun]) val[tun]--;
        if (n > 4) n = 4;
        while (n--) step(pad);

        s16 rel = heading - yaw, ab = rel < 0 ? -rel : rel;
        u16 fr = (ab + 512) >> 10; if (fr > 11) fr = 11;
        f->car_frame = fr; f->car_flip = rel < 0;
        /* 16 pixels a metre at the car; its ground point is line 34 of 48 */
        f->car_x = 160 - 32;
        f->car_y = HORIZON + ((slope * 3) >> 4) + val[T_CAM] * 8 + ((cam_y - ground) >> 3) - 34;
        f->speed = muls(speed < 0 ? -speed : speed, 45) >> 10;   /* 50 steps a second, /4096, x3.6 */
        f->lap = lap; f->race = race; f->laptime = laptime; f->last = last; f->best = best;
        f->finished = finished; f->tun = tun;
        for (u16 i = 0; i < T_COUNT; i++) f->tunval[i] = val[i];
        f->ticks_sim = lapse();
        road();
        f->ticks_road = lapse();
        tilt();
        f->ticks_tilt = lapse();
        MEMMODE |= 1;                                            /* give Word RAM back */
        while (MEMMODE & 2) ;
    }
}
