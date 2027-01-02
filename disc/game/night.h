/* Sub CPU: headlights. Included by sub.c. One player only, never with a tilted road.
   Everything's low priority at night, which the video chip shows at half brightness, sprites too. Plane A is see-through but for the sky, and has a picture of the
   beam in high priority cells: what's behind or in front of those is at full brightness. So rivals, boxes and dust light up as they come into it, for nothing.
   The plane has a row of cells for each width the beam can be, and for how far gone it is towards its end, dithered (tools/headlights.py).

   The beam is a wedge on the ground. Its point is behind the lamps, under the car, so the car hides it whichever way it faces. For each line of the road we know how far
   away it is, so where the wedge's two sides cross it: each is a straight line on the ground, so 'far' + 'by' x scale across the screen. Lines beyond the point and lines nearer
   than it are crossed by different sides, or by one, when the light goes off that side of the screen for ever; or none.
   It stops at a crest: ground that the lamps can't see past it stays dark. */
#define OPEN     172             /* an edge this far from the middle of the screen is out of sight, pixels */
#define SPLAY   3040            /* half the wedge's angle, 16.7 degrees */
#define POINT    341             /* the point's this far behind the lamps, 1/128 m */
#define LAMP_UP  40              /* how high they are, 1/64 m */
typedef struct { s16 lf, lb, rf, rb; u16 on; } Wedge;

static void side_of(s16 *far, s16 *by, u16 way, s16 x, s16 z) {
    s16 s_ = sn(way), c_ = cs(way), t = size(s_) >> 2 >= size(c_) ? ((s_ ^ c_) < 0 ? -16384 : 16384) : divs((s32)s_ << 12, c_);      /* its slope, 1/4096, 4 at most */
    *far = t; *by = x - (s16)(muls(z, t) >> 12);
}

/* n lines, upwards from y, two at a time. mid, wide: the middle and width of the light, 1/16 pixel, and how they change each time */
static s16 mid_, wide_;
static inline __attribute__((always_inline)) void lit(const s16 *rows, s16 y, s16 n, s16 by_mid, s16 by_wide) {
    s16 *v = &avs[y], *hs = &lhs[y * 2];
    s16 mid = mid_ - 96 * 16, wide = wide_, t, u, x;             /* x is even, and rows go by eights, so the dither keeps still */
#ifdef __m68k__
    n = ((n + 1) >> 1) - 1;
    __asm__ volatile (
        "1: move.w %[wide],%[t]\n asr.w #6,%[t]\n and.w #-2,%[t]\n move.w (%[rows],%[t].w),%[t]\n"
        "move.w %[mid],%[x]\n asr.w #4,%[x]\n and.w #-2,%[x]\n"
        "subq.w #1,%[y]\n move.w %[y],%[u]\n and.w #-8,%[u]\n neg.w %[u]\n add.w %[t],%[u]\n move.w %[u],-(%[v])\n"
        "subq.w #1,%[y]\n move.w %[y],%[u]\n and.w #-8,%[u]\n sub.w %[u],%[t]\n move.w %[t],-(%[v])\n"
        "move.w %[x],-4(%[hs])\n move.w %[x],-8(%[hs])\n subq.l #8,%[hs]\n"
        "sub.w %[bm],%[mid]\n sub.w %[bw],%[wide]\n dbra %[n],1b\n"
        : [mid] "+d"(mid), [wide] "+d"(wide), [y] "+d"(y), [n] "+d"(n), [v] "+a"(v), [hs] "+a"(hs), [t] "=&d"(t), [u] "=&d"(u), [x] "=&d"(x)
        : [rows] "a"(rows), [bm] "a"(by_mid), [bw] "g"(by_wide) : "cc", "memory");
#else
    for (n = (n + 1) >> 1; n; n--) {
        t = rows[wide >> 7]; x = (mid >> 4) & ~1;
        for (u = 0; u < 2; u++) { y--; *--v = t - (y & ~7); hs -= 2; *hs = x; }
        mid -= by_mid; wide -= by_wide;
    }
#endif
    mid += 96 * 16;
    mid_ = mid; wide_ = wide;
}

/* The road as a few straight stretches: where each ends, 1/16 pixel, its scale there and its line. It stops at 'stop', or the first crest the lamps can't see over.
   scale_to: we don't need what's nearer than this */
typedef struct { s16 y, scale, line; } Knot;
static __attribute__((noinline)) Knot *stretches(Knot *k, s16 top, s16 scale_to, s16 stop, u16 crests, s16 lamp_z) {
    const Spot *s = spots, *end = rd.spot;
    const Seg *first = co->seg;
    const s16 lamp_h = ground + LAMP_UP;
    while (s + 1 < end && s[1].scale >= scale_to) s++;
    if (s >= end) return k;
    s16 was = s->scale, line = (s->y + 15) >> 4, dz = 0, top_h = 0, top_z = 0;
    if (line > VIEW_END) line = VIEW_END;
    k->y = s->y; k->scale = was; k->line = line; k++;
    for (s++; s < end; s++) {
        s16 scale = s->scale;
        if (crests && scale < 4000) {                            /* can the lamps see it? */
            if (!dz) dz = (s16)divu((u32)FOCAL * 128 * 256, scale) - lamp_z; else dz += (s->i - s[-1].i) << 9;      /* far off, the road skips pieces */
            if (dz > 128) {
                s16 dh = height[s->seg - first] - lamp_h;
                s32 above = top_z ? muls(dh, top_z) - muls(top_h, dz) : 0;      /* the line over the crest */
                if (above >= 0) { top_h = dh; top_z = dz; }
                else if (above < -(s32)((u32)(u16)top_z << 3)) break;           /* under it by 1/8 m */
            }
        }
        if (scale >= was) continue;
        s16 y = s->y, to = (y + 15) >> 4;
        if (to < top) to = top;
        if (to < line) {
            if (line - to < 12 && scale >= stop && s + 1 < end && s[1].y < y) continue;      /* too short to bother with: make it part of the next */
            line = to;
        }
        was = scale;
        k->y = y; k->scale = scale; k->line = line; k++;
        if (scale < stop) break;
    }
    return k;
}

static __attribute__((noinline)) void beam(s16 top) {
    {                                                            /* dark again where it was lit: everywhere else still is */
        s16 n = (lit_to - top + 7) >> 3, from = (lit_to + 1) & ~1;
        u32 *v = (u32 *)&avs[from], k = (u32)(u16)(4 - (from - 2)) << 16 | (u16)(4 - (from - 1));
        for (; n >= 0; n--) { *--v = k; k += 0x20002; *--v = k; k += 0x20002; *--v = k; k += 0x20002; *--v = k; k += 0x20002; }
        s16 sky = inf.sky[0], *t = &avs[VIEW_TOP];
        for (s16 m = top - VIEW_TOP; m > 0; m--) *t++ = sky;
        lit_to = top;
    }
    u16 way = heading - yaw, l = way - SPLAY, r = way + SPLAY;
    s16 s_ = sn(way), c_ = cs(way), out = body->half_l - POINT;
    s16 x0 = hi(muls(s_, out) << 2), z0 = CAM_BACK * 128 + hi(muls(c_, out) << 2), lamp_z = CAM_BACK * 128 + hi(muls(c_, body->half_l) << 2);
    Wedge w[2];                                                  /* nearer than the point; beyond it */
    for (u16 i = 0; i < 2; i++) { w[i].lf = -OPEN * 16; w[i].rf = OPEN * 16; w[i].lb = w[i].rb = w[i].on = 0; }
    if (cs(r) < 0) { side_of(&w[0].lf, &w[0].lb, r, x0, z0); w[0].on = 1; }
    if (cs(l) < 0) { side_of(&w[0].rf, &w[0].rb, l, x0, z0); w[0].on = 1; }
    if (cs(l) > 0) { side_of(&w[1].lf, &w[1].lb, l, x0, z0); w[1].on = 1; }
    if (cs(r) > 0) { side_of(&w[1].rf, &w[1].rb, r, x0, z0); w[1].on = 1; }

    /* the scale where each part of it ends: the near side, then full brightness, then each step of fading */
    s16 ends[BEAM_FADES + 2];
    ends[0] = divu((u32)FOCAL * 128 * 256, z0);
    if (w[1].on) {
        s16 c = c_ < 5700 ? 5700 : c_, z = z0 + hi(muls(c, BEAM_REACH * 128) << 2), more = hi(muls(c, BEAM_STEP * 128) << 2);
        for (u16 i = 1; i <= BEAM_FADES + 1; i++, z += more) ends[i] = divu((u32)FOCAL * 128 * 256, z);
    }
    Knot knots[64];
    const s16 was_turn = lhs[top * 2 - 2];
    const Knot *k = knots, *last = stretches(knots, top, w[0].on ? 32767 : ends[0], w[1].on ? ends[BEAM_FADES + 1] : ends[0], c_ > 5000, lamp_z);
    for (k++; k < last; k++) {
        s16 at = k[-1].line, n = at - k->line;
        if (n < 1) continue;
        s16 lines = k[-1].y - k->y; if (lines < 16) lines = 16;
        s16 step = divs((s32)(k[-1].scale - k->scale) << 4, lines), sc = k->scale + muls(step, n - 1);      /* 8.8 for a line */
        if (step < 1) step = 1;
        u16 part = 0;
        s16 by_mid = 0, by_wide = 0;
        u16 ready = 0;
        while (n > 0) {
            while (part <= BEAM_FADES + 1 && sc < ends[part]) { part++; if (part == 1) ready = 0; }
            if (part > BEAM_FADES + 1) break;
            u16 m = divu((u16)(sc - ends[part]), step) + 1;  /* lines left of this part */
            if (m > (u16)n) m = n;
            const Wedge *q = &w[part > 0];
            if (q->on) {
                u16 gone = 0;
                m = (m + 1) & ~1;
                if (!ready) {
                    s16 xl = q->lf + (s16)(muls(q->lb, sc) >> 11), xr = q->rf + (s16)(muls(q->rb, sc) >> 11);      /* 1/16 pixel */
                    s16 ls = muls(q->lb, step) >> 10, rs = muls(q->rb, step) >> 10;
                    s16 half = part ? (n + 1) >> 1 : m >> 1, xl2 = xl - muls(ls, half), xr2 = xr - muls(rs, half);
                    if (xr < -OPEN * 16 && xr2 < -OPEN * 16) break;      /* out of sight */
                    if (xl > OPEN * 16 && xl2 > OPEN * 16) break;
                    u16 lo = xl < -2560, ro = xr > 2560;     /* which sides are out of sight, at each end: then it's the other that must be right */
                    ready = 1;
                    if (lo != (xl2 < -2560) || ro != (xr2 > 2560)) { m = 2; ready = 0; }      /* it changes: bit by bit */
                    if (lo && ro) { mid_ = 0; wide_ = (BEAM_WIDTHS - 1) << 7; by_mid = by_wide = 0; }
                    else if (lo || ro) {                     /* wide enough to reach that side, but not to come round the plane into the other */
                        s16 a = lo ? xr : -xl, b = lo ? xr2 : -xl2;
                        if (m == 2) { b = a; gone = a < -OPEN * 16; }
                        s16 most = a > b ? a : b, least = a > b ? b : a;
                        if (least < (most <= 0 ? -172 * 16 : most <= 48 * 16 ? -120 * 16 : 12 * 16)) { m = 2; ready = 0; most = a; gone = a < -OPEN * 16; }
                        s16 half_w = most <= 0 ? 84 : most <= 48 * 16 ? 110 : 176;
                        wide_ = half_w << 5; by_wide = 0;
                        if (lo) { mid_ = xr - half_w * 16; by_mid = rs; } else { mid_ = xl + half_w * 16; by_mid = ls; }
                    }
                    else { mid_ = (xl + xr) >> 1; wide_ = xr - xl; by_mid = (ls + rs) >> 1; by_wide = rs - ls; if (wide_ < 0) wide_ = 0; }
                }
                if (at > lit_to) lit_to = at;
                if (!gone) lit(beam_rows[part ? part - 1 : 0], at, m, by_mid, by_wide);
            }
            at -= m; n -= m; sc -= muls(step, m);
        }
    }
    avs[top - 1] = inf.sky[0]; lhs[top * 2 - 2] = was_turn;      /* lines go in twos, so one may have gone over */
}
