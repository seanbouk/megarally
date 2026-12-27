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

/* GCC calls this for structure copies; everything here is a whole number of words */
void *memcpy(void *d, const void *s, unsigned long n) {
    u16 *a = d; const u16 *b = s;
    for (n >>= 1; n; n--) *a++ = *b++;
    return d;
}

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
static u16 val[T_COUNT] = { 12, 4, 5, 0, 0 };      /* 6.0m, 100%, 1.25px a column, course's own, off */
static const u16 valmax[T_COUNT] = { 18, 8, 16, 2, 1 };
static const u16 valmin[T_COUNT] = { 7, 0, 0, 0, 0 };

/* Placeholder handling: the tyres can only push sideways so hard ('grip'), so a car turned across
   its travel slides until the grip and the engine have pulled it round. grip and power in
   1/65536 m per step per step (26 = 1 m/s2). */
static const struct { s16 power, grip, turn; } cars[3] = { { 290, 330, 390 }, { 300, 300, 320 }, { 320, 380, 430 } };

/* direction of (x, z): 0 is +z, positive to the right */
static u16 direction(s16 x, s16 z) {
    u16 ax = x < 0 ? -x : x, az = z < 0 ? -z : z, a;
    if (!(ax | az)) return 0;
    a = ax <= az ? atantab[divu((u32)ax << 8, az)] : 16384 - atantab[divu((u32)az << 8, ax)];
    if (z < 0) a = 32768 - a;
    return x < 0 ? -a : a;
}

static s16 height[512];
static s16 seg_y(const Seg *s) { return height[s - co->seg]; }
static void set_heights(void) { for (u16 i = 0; i < co->n; i++) height[i] = muls(co->seg[i].y, val[T_HILL]) >> 2; }

static void start(u16 cmd) {
    co = &courses[(cmd >> 4) & 15]; car = cmd & 15;
    const Seg *s = co->seg;
    set_heights();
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
        s16 lim = bend > 9000 ? 1000 : bend > 5000 ? 1500 : 2600;
        go = speed < lim; stop = speed > lim + 300;
    } else {
        if (pad & P_LEFT) want = -256;
        if (pad & P_RIGHT) want = 256;
    }
    steer += (want - steer) >> 3;

    s16 wx = vx >> 4, wz = vz >> 4;                              /* 1/4096 m per step */
    s16 ax = wx < 0 ? -wx : wx, az = wz < 0 ? -wz : wz;
    s16 sp = ax > az ? ax + ((az * 3) >> 3) : az + ((ax * 3) >> 3);     /* near enough to the real speed */
    u16 travel = sp > 160 ? direction(wx, wz) : heading;
    s16 slip = heading - travel;
    if (!want && sp > 400 && slip < 16384 && slip > -16384) heading -= slip >> 6;      /* hands off: it straightens */

    /* turn rate rises quickly with speed, then eases off; it works at any angle of slide */
    s16 eff = sp < 800 ? sp : 800 - ((sp - 800) >> 3);
    heading += (s16)(muls((s16)(muls(steer, cars[car].turn) >> 8), eff) >> 10);

    s16 sh = sn(heading), ch = cs(heading);
    s32 f = (muls(wx, sh) + muls(wz, ch)) >> 10;                 /* 1/65536 m per step */
    s32 l = (muls(wx, ch) - muls(wz, sh)) >> 10;
    s32 drag = l >> 4;                                           /* tyres push back, up to their grip */
    if (drag > cars[car].grip) drag = cars[car].grip;
    if (drag < -cars[car].grip) drag = -cars[car].grip;
    l -= drag;
    s16 fs = f >> 4;
    if (go) f += cars[car].power;
    if (stop) f -= fs > -400 ? 36 << 4 : 0;
    f -= (muls(fs, fs) >> 16) << (fs > 0 ? 0 : 1);               /* air drag sets the top speed */
    f -= fs >> 6;
    s16 al = lat < 0 ? -lat : lat;
    if (al > 560) f -= fs >> 2;                                  /* off the road */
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
    if (lat > 5120 || lat < -5120) {                             /* lost: back on the road */
        px = s->x << 5; pz = s->z << 5; vx = vz = 0; speed = 0; heading = yaw = s->head;
    }
    /* The camera looks where the car is going, leaning a little towards where it points (most when
       it's side-on, not at all when it's backwards), and swings in late. */
    u16 look = heading;
    if (sp > 160 && !(speed < 0 && sp < 700)) look = travel + (muls(sn(heading - travel), 5000) >> 14);
    yaw += (s16)(look - yaw) >> 4;
    if (!finished) { race++; laptime++; }
}

/* scroll for every line of the view, worked out a little past the bottom for the tilt */
static s16 lvs[260];
void tilt_column(s16 *dst, const s16 *src, s16 off);       /* sub_crt.s: 88 values, every 40 bytes */
void copy_vs(s16 *dst, const s16 *src);
void copy_hs(s16 *dst, const s16 *src);
void split(s16 *even, s16 *odd, const s16 *src);
typedef struct { s32 ax, ar, dax, dar; s16 *v, *hs; const s16 *rowtab; s32 turn; s16 base, count; } Lines;
void fill_lines(Lines *p);

/* the frame is worked out here, in our own memory, while the main CPU may still have Word RAM */
static s16 lhs[512];
static Info inf;


#define OFF_W 20              /* a road that's out of sight: this wide (too narrow to have grass texture)... */
#define OFF_X 175             /* ...and its near edge this far from the middle of the screen */

/* One line whose road is too wide or too far over for the plane as it stands. The plane is 512
   pixels wide and repeats, so work from what the 320-pixel screen can see: keep a visible edge
   exactly where it belongs, and move the unseen edge to wherever the plane needs it. */
static void odd_line(s16 hx, s16 w, s16 *row, s16 *scroll) {
    s16 l = hx - w, r = hx + w;
    if (l <= -160 && r >= 160) { *row = 127; *scroll = 0; return; }     /* nothing but road */
    /* leave room beyond the road itself: its painted edge and sand reach out another 5/8 of its width */
    if (l >= 160) { if (w > OFF_W) w = OFF_W; l = OFF_X; r = l + 2 * w; }       /* road off to the right */
    else if (r <= -160) { if (w > OFF_W) w = OFF_W; r = -OFF_X; l = r - 2 * w; }        /* off to the left */
    else if (l > -160 && r > 160) {                                     /* left edge in view */
        s16 most = ((352 - l) * 3) >> 3;
        if (w > most) r = l + 2 * most;
    } else if (l <= -160) {                                             /* right edge in view */
        s16 most = ((352 + r) * 3) >> 3;
        if (w > most) l = r - 2 * most;
    }
    *row = rowtab[(r - l) >> 1]; *scroll = (l + r) >> 1;
}

static u16 band_shift;       /* side-on, each piece is a line or two deep: use broader bands */
static u16 set_of(u16 k) {
    u16 side = val[T_SIDE] ? val[T_SIDE] - 1 : co->seg[k].side;
    return (side << 8) | (((k >> band_shift) & 1) << 7);
}

/* looking straight across the road: a band of nothing but road, with roadside before and beyond */
static void crossing(s16 turn, s16 x, s16 z, s16 a, s16 hor, s16 up, s16 bottom) {
    s16 sa = sn(a), t = divs((s32)-x << 7, sa >> 7);                    /* along the road to the view's middle */
    s16 zc = z + (s16)(muls(t, cs(a)) >> 14), z0 = zc - 512, z1 = zc + 512, y0 = bottom, y1 = VIEW_TOP;
    s16 far = (hor >> 4) + 7;
    if (z0 >= NEAR) y0 = (hor + (s16)(muls(up, divu((u32)FOCAL * 128 * 256, z0)) >> 11)) >> 4;
    if (z1 >= NEAR) y1 = (hor + (s16)(muls(up, divu((u32)FOCAL * 128 * 256, z1)) >> 11)) >> 4;
    else y1 = bottom;
    u16 set = set_of(seg) & 0x100;
    for (s16 y = VIEW_TOP; y < bottom; y++) {
        lvs[y] = (y < far ? 0 : y >= y1 && y < y0 ? set + 127 : set + 19) - y;
        lhs[y * 2] = turn; lhs[y * 2 + 1] = 175 + 19 - 96;
    }
}

static void road(void) {
    s16 sy = sn(yaw), cy = cs(yaw);
    s32 cx = (px >> 5) - (muls(sy, CAM_BACK) >> 7), cz = (pz >> 5) - (muls(cy, CAM_BACK) >> 7);
    s16 eye = cam_y + val[T_CAM] * 64;
    s16 hor = (HORIZON << 4) + slope * 3;                        /* looking along the slope */
    s16 bottom = bank_now && val[T_TILT] ? 256 : VIEW_END;
    s16 y = bottom;                                              /* lines from here down are done */
    s16 psy = 0, psx = 0, pw = 0, pz1 = 0;
    u16 set = 0, have = 0;
    s16 turn = -(s16)(mulu(yaw, 1536) >> 16);                    /* the backdrop slides with the view */

    /* which way along the course are we looking, and how squarely? */
    s16 a = co->seg[seg].head - (s16)yaw, turned = a < 0 ? -a : a;
    u16 back = (u16)turned > 16384, askew = back ? 32768 - (u16)turned : turned;
    if (askew > 15700) {                                         /* within 4 degrees of straight across */
        const Seg *s = &co->seg[seg];
        s16 dx = s->x - cx, dz = s->z - cz;
        crossing(turn, (muls(dx, cy) - muls(dz, sy)) >> 14, (muls(dx, sy) + muls(dz, cy)) >> 14, a, hor, eye - seg_y(s), bottom);
        goto backdrop;
    }
    band_shift = askew > 13500 ? 2 : 0;
    s16 behind = askew < 6000 ? 5 : askew < 11000 ? 8 : 14, k = back ? seg + behind : seg - behind;
    if (k < 0) k += co->n;
    if (k >= (s16)co->n) k -= co->n;

    for (u16 i = 0; i < DRAW; i++) {
        const Seg *s = &co->seg[k];
        s16 dx = s->x - cx, dz = s->z - cz;
        s16 z = (muls(dx, sy) + muls(dz, cy)) >> 14;
        if (z >= NEAR && (z > pz1 || y == bottom)) {             /* until something's drawn, keep looking for the nearest piece */
            s16 x = (muls(dx, cy) - muls(dz, sy)) >> 14;
            s16 sc = divu((u32)FOCAL * 128 * 256, z);            /* pixels a metre, 8.8 */
            s32 xs = muls(x, sc) >> 11;
            if (xs > 30000) xs = 30000;
            if (xs < -30000) xs = -30000;
            s16 nsx = xs, nsy = hor + (s16)(muls(eye - height[k], sc) >> 11);
            u16 ang = s->head - (s16)yaw;
            if (ang > 32768) ang = -ang;
            if (ang > 16384) ang = 32768 - ang;
            u32 ws = mulu(sc, sectab[ang >> 6]) >> 14;           /* half width across the screen, 1/16 px */
            s16 w = ws > 30000 ? 30000 : ws;
            s16 top = (nsy + 15) >> 4;
            if (top < VIEW_TOP) top = VIEW_TOP;
            if (have && z > pz1 && top < y) {
                s16 h = psy - nsy, ddx = 0, dr = 0;
                if (h >= 16) {
                    s32 lim = h > 1050 ? 32767 : muls(h, 31), d = (s32)nsx - psx;
                    ddx = d > lim ? 32767 : d < -lim ? -32767 : divs(d << 10, h);
                    d = (s32)w - pw;
                    dr = d > lim ? 32767 : d < -lim ? -32767 : divs(d << 10, h);
                }
                s16 t = psy - ((y - 1) << 4);                    /* negative below the first piece: carry its line on */
                /* 16.16 from here */
                s16 base = set - (y - 1), n = y - top;
                s32 dx32 = (s32)ddx << 6, dr32 = (s32)dr << 6;
                s32 ax = ((s32)psx << 12) + (muls(ddx, t) << 2), ar = ((s32)pw << 12) + (muls(dr, t) << 2);
                s16 *v = &lvs[y], *hh = &lhs[y * 2];
                s16 r0 = ar >> 16, r1 = (ar + (muls(n - 1, dr) << 6)) >> 16, x0 = ax >> 16, x1 = (ax + (muls(n - 1, ddx) << 6)) >> 16;
                s16 m0 = r0 + (r0 >> 1) + (r0 >> 3), m1 = r1 + (r1 >> 1) + (r1 >> 3);      /* with its edges */
                if (r0 >= 2 && r1 >= 2 && r0 <= 204 && r1 <= 204 && x0 + m0 < 352 && x1 + m1 < 352 && x0 - m0 > -352 && x1 - m1 > -352) {
                normal:;
                    Lines ln = { ax - (96L << 16), ar, dx32, dr32, v, hh, rowtab, turn, base, n - 1 };
                    fill_lines(&ln);
                } else if (x0 - r0 >= 160 && x1 - r1 >= 160 && r0 >= OFF_W && r1 >= OFF_W) {
                    ax = (s32)(OFF_X + OFF_W) << 16; ar = (s32)OFF_W << 16; dx32 = dr32 = 0;    /* all out of sight, right */
                    goto normal;
                } else if (x0 + r0 <= -160 && x1 + r1 <= -160 && r0 >= OFF_W && r1 >= OFF_W) {
                    ax = (s32)-(OFF_X + OFF_W) << 16; ar = (s32)OFF_W << 16; dx32 = dr32 = 0;   /* left */
                    goto normal;
                } else if (x0 - r0 <= -160 && x1 - r1 <= -160 && x0 + r0 >= 160 && x1 + r1 >= 160) {
                    ax = 0; ar = 256L << 16; dx32 = dr32 = 0;                                   /* nothing but road */
                    goto normal;
                } else for (; n > 0; n--) {
                    s16 row, hx, wide = ar >> 16;
                    odd_line(ax >> 16, wide < 2 ? 2 : wide, &row, &hx);
                    *--v = base + row; base++;
                    *--hh = hx - 96; *--hh = turn;
                    ax += dx32; ar += dr32;
                }
                y = top;
            }
            have = 1; psy = nsy; psx = nsx; pw = w; pz1 = z;
            if (y <= VIEW_TOP) break;
        } else if (have && y < bottom) break;                    /* the road doubles back */
        s16 hop = i > 36 ? 4 : i > 20 ? 2 : 1;                   /* far off, fewer pieces will do */
        i += hop - 1;
        if (back) { k -= hop; if (k < 0) k += co->n; set = set_of(k); }
        else { set = set_of(k); k += hop; if (k >= (s16)co->n) k -= co->n; }
    }
    s16 lasthx = y < bottom ? lhs[y * 2 + 1] : 0, *v = &lvs[y], *h = &lhs[y * 2];
    for (; y > VIEW_TOP; ) { y--; *--v = -y; *--h = lasthx; *--h = turn; }   /* sky: the see-through rows */

backdrop:
    /* the backdrop's horizon is at row 256 of its plane */
    inf.sky[0] = 256 - (hor >> 4);
}

static void tilt(void) {
    s16 k = muls(bank_now >> 4, val[T_TILT]) >> 4;               /* 1/16 pixel per column */
    inf.tilt_now = k;
    inf.tilted = k != 0;
    if (!k) {
        copy_vs(FR->vs, &lvs[VIEW_TOP]);
        return;
    }
    /* split into even and odd lines, with sky above, so a column is one straight read */
    static s16 half[2][24 + 112], ready;
    if (!ready) for (ready = 0; ready < 24; ready++) { half[0][ready] = 16 - 2 * ready; half[1][ready] = 15 - 2 * ready; }
    split(half[0] + 24, half[1] + 24, &lvs[VIEW_TOP]);
    s16 sky = inf.sky[0];
    for (s16 c = 0; c < 20; c++) {
        /* turning right (bank > 0) drops the right side: this column shows the line 'off' higher */
        s16 off = (s16)muls(k, 2 * c - 19) >> 5, y = 48 - off;
        inf.sky[c] = sky - off;
        tilt_column(&FR->vst[c], &half[y & 1][y >> 1], off);
    }
}

static u16 mark;
static u16 lapse(void) { u16 now = STOPWATCH & 0xFFF, d = (now - mark) & 0xFFF; mark = now; return d; }

int main(void) {
    Info *f = &inf;
    u16 token = COMCMD[4];
    start(0);
    for (;;) {
        while (COMCMD[4] == token) ;                             /* until the main CPU wants another frame */
        token = COMCMD[4];
        lapse();
        u16 cmd = COMCMD[0], pad = COMCMD[1], hit = COMCMD[2], n = COMCMD[3];
        if (cmd & CMD_START) { start(cmd); lap_started = 0; n = 1; }
        if (pad & P_C) {                                         /* settings only while C is held */
            if (hit & P_RIGHT) tun = tun + 1 == T_COUNT ? 0 : tun + 1;
            if (hit & P_LEFT) tun = tun ? tun - 1 : T_COUNT - 1;
            if (hit & P_UP && val[tun] < valmax[tun]) val[tun]++;
            if (hit & P_DOWN && val[tun] > valmin[tun]) val[tun]--;
            if (tun == T_HILL && hit & (P_UP | P_DOWN)) set_heights();
            pad &= ~(P_LEFT | P_RIGHT);
        }
        if (n > 4) n = 4;
        while (n--) step(pad);

        u16 rel = heading - yaw, flip = rel > 32768;
        if (flip) rel = -rel;
        f->car_flip = flip;
        f->car_frame = (rel + 256) >> 9;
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
        while (!(MEMMODE & 2)) ;                                 /* now we need Word RAM */
        lapse();
        tilt();
        copy_hs(&FR->hs[VIEW_TOP * 2], &lhs[VIEW_TOP * 2]);
        f->ticks_tilt = lapse();
        FR->i = *f;
        MEMMODE |= 1;                                            /* give Word RAM back */
        while (MEMMODE & 2) ;
    }
}
