/* Sub CPU: headlights. Included by sub.c. One player only, never with a tilted road.
   Everything's low priority at night, which the video chip shows at half brightness, sprites too. Plane A is see-through but for the sky, and has the beam in high priority
   cells, just as see-through: what's behind or in front of those is at full brightness. So boxes and dust light up as they come into it, for nothing. (The cars are high
   priority, as their tail lights mustn't be dimmed: main.c makes the rest of them darker with their colours.)
   The plane has a row of cells for each width the beam can be, in cells. For each line we pick one and slide it across: an edge can be anywhere, but the width goes in eights.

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

/* n lines, upwards from y, in twos. mid, wide: the middle and width of the light, 1/16 pixel, and how they change each time */
static s16 mid_, wide_;
static inline __attribute__((always_inline)) void lit(const u32 *rows, s16 y, s16 n, s16 by_mid, s16 by_wide) {
    s16 *v = &avs[y], *hs = &lhs[y * 2];
    s16 mid = mid_ + 160 * 16, wide = wide_, up = 1 - y, half = by_mid >> 5;      /* rows: half the width, 1/16 pixel; and the plane's line */
#ifdef __m68k__
    s16 u, x; s32 t;
    n = ((n + 1) >> 1) - 1;
    __asm__ volatile (
        "1: move.w %[wide],%[t]\n asr.w #5,%[t]\n and.w #-4,%[t]\n move.l (%[rows],%[t].w),%[t]\n"
        "move.w %[t],%[u]\n add.w %[up],%[u]\n move.w %[u],-(%[v])\n addq.w #1,%[u]\n move.w %[u],-(%[v])\n addq.w #2,%[up]\n"
        "swap %[t]\n move.w %[mid],%[x]\n sub.w %[t],%[x]\n asr.w #4,%[x]\n"
        "move.w %[x],-4(%[hs])\n sub.w %[half],%[x]\n move.w %[x],-8(%[hs])\n subq.l #8,%[hs]\n"
        "sub.w %[bm],%[mid]\n sub.w %[bw],%[wide]\n dbra %[n],1b\n"
        : [mid] "+d"(mid), [wide] "+d"(wide), [up] "+d"(up), [n] "+d"(n), [v] "+a"(v), [hs] "+a"(hs), [t] "=&d"(t), [u] "=&d"(u), [x] "=&d"(x)
        : [rows] "a"(rows), [bm] "a"(by_mid), [bw] "g"(by_wide), [half] "g"(half) : "cc", "memory");
#else
    for (n = (n + 1) >> 1; n; n--) {
        u32 t = rows[wide >> 7]; s16 x = (s16)(mid - (s16)(t >> 16)) >> 4;
        for (u16 k = 0; k < 2; k++) { *--v = (s16)t + up++; hs -= 2; *hs = x; x -= half; }
        mid -= by_mid; wide -= by_wide;
    }
#endif
    mid_ = mid - 160 * 16; wide_ = wide;
}

/* Where the light ends at a crest, 1/128 m along the road from the car. Worked out afresh each frame it would jump from piece to piece of the road, and come and go as the
   car bobs. So it's a place on the road, which stays put as we drive at it, and slides to where it should be; outwards only once that's been so for a few frames. */
#define CUT_FAR  (66 * 128)
#define CUT_NEAR (11 * 128)      /* there's always some light ahead of us */
#define CUT_WAIT 5
#define CUT_UNDER 16             /* dark when it's this far under the line over the crest, 1/64 m */
static s16 cut, cut_wait, cut_want;
static u16 cut_pos;
static void move_cut(void) {
    u16 pos = (seg << 7) + (along >> 2);
    s16 moved = pos - cut_pos;
    cut_pos = pos;
    if (moved > 512 || moved < -512) moved = 0;                  /* the start of a lap, or put back on the road */
    cut -= moved << 2;
    s16 d = cut_want - cut;
    if (d < 0) { cut += (d >> 2); cut_wait = CUT_WAIT; }
    else if (cut_wait) cut_wait--;
    else cut += (d + 3) >> 2;
    if (cut < CUT_NEAR) cut = CUT_NEAR;
}

/* The road as a few straight stretches: where each ends, 1/16 pixel, its scale there and its line. It stops at 'stop', or the crest. Looks for the crest for next time, too.
   scale_to: we don't need what's nearer than this */
typedef struct { s16 y, scale, line; } Knot;
static __attribute__((noinline)) Knot *stretches(Knot *k, s16 top, s16 scale_to, s16 stop, u16 crests) {
    const Spot *s = spots, *end = rd.spot;
    const Seg *first = co->seg;
    const s16 lamp_h = ground + LAMP_UP, from = -5 * SEGLEN - along, lamp = body->half_l;
    s16 want = CUT_FAR;
    while (s + 1 < end && s[1].scale >= scale_to) s++;
    if (s >= end) return k;
    s16 was = s->scale, line = (s->y + 15) >> 4, top_h = 0, top_z = 0, on = from + (s->i << 9), m_was = 0;
    u16 done = 0;
    if (line > VIEW_END) line = VIEW_END;
    k->y = s->y; k->scale = was; k->line = line; k++;
    for (s++; s < end; s++) {
        s16 scale = s->scale, on_was = on, y = s->y;
        on = from + (s->i << 9);                                 /* along the road from the car */
        s16 dz = on - lamp;
        if (crests && dz > 128) {                                /* can the lamps see it? */
            s16 dh = height[s->seg - first] - lamp_h, m = 0;
            s32 above = top_z ? muls(dh, top_z) - muls(top_h, dz) : 0;      /* the line over the crest */
            if (above >= 0) { top_h = dh; top_z = dz; }
            else {
                m = divs(above, top_z);
                if (m < -CUT_UNDER) { want = on_was + (s16)divs(muls(on - on_was, m_was + CUT_UNDER), m_was - m); crests = 0; if (done) break; }
            }
            m_was = m;
        } else if (done) break;
        if (done) { if (scale < stop) break; continue; }
        if (on >= cut) {                                         /* it ends somewhere before this */
            s16 part = divu((u32)(u16)(cut > on_was ? cut - on_was : 0) << 8, on - on_was);
            scale = s[-1].scale + (s16)(muls(scale - s[-1].scale, part) >> 8); y = s[-1].y + (s16)(muls(y - s[-1].y, part) >> 8);
            done = 1;
        }
        if (scale >= was) continue;
        s16 to = (y + 15) >> 4;
        if (to < top) to = top;
        if (to < line) {
            if (!done && line - to < 12 && scale >= stop && s + 1 < end && s[1].y < y) continue;      /* too short to bother with: make it part of the next */
            line = to;
        }
        was = scale;
        k->y = y; k->scale = scale; k->line = line; k++;
        if (scale < stop) { if (!crests) break; done = 1; }
    }
    cut_want = want;
    return k;
}

/* how much light falls on something, x across and z ahead of the camera, 1/128 m: 0 all of it, to 15, none */
static u16 unlit(s16 x, s16 z) {
    u16 way = heading - yaw;
    s16 s_ = sn(way), c_ = cs(way), out = body->half_l - POINT;
    x -= hi(muls(s_, out) << 2); z -= CAM_BACK * 128;
    if (z > cut) return 15;
    z -= hi(muls(c_, out) << 2);
    s16 on = (muls(x, s_) + muls(z, c_)) >> 14, off = size((muls(x, c_) - muls(z, s_)) >> 14);
    s16 in = (s16)(muls(on, 77) >> 8) + 100 - off, end = ((BEAM_REACH + BEAM_FADES * BEAM_STEP) * 128 - on) >> 3;      /* how far inside its edge, and its end */
    if (on < 0 || in <= 0 || end <= 0) return 15;
    if (end < in) in = end;
    return in >= 240 ? 0 : 15 - (in >> 4);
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
    s16 x0 = hi(muls(s_, out) << 2), z0 = CAM_BACK * 128 + hi(muls(c_, out) << 2);
    Wedge w[2];                                                  /* nearer than the point; beyond it */
    for (u16 i = 0; i < 2; i++) { w[i].lf = -OPEN * 16; w[i].rf = OPEN * 16; w[i].lb = w[i].rb = w[i].on = 0; }
    if (cs(r) < 0) { side_of(&w[0].lf, &w[0].lb, r, x0, z0); w[0].on = 1; }
    if (cs(l) < 0) { side_of(&w[0].rf, &w[0].rb, l, x0, z0); w[0].on = 1; }
    if (cs(l) > 0) { side_of(&w[1].lf, &w[1].lb, l, x0, z0); w[1].on = 1; }
    if (cs(r) > 0) { side_of(&w[1].rf, &w[1].rb, r, x0, z0); w[1].on = 1; }

    /* the scale where each part of it ends: the near side, then full brightness, then each step of its rounded end */
    s16 ends[BEAM_FADES + 2];
    ends[0] = divu((u32)FOCAL * 128 * 256, z0);
    if (w[1].on) {
        s16 c = c_ < 5700 ? 5700 : c_, z = z0 + hi(muls(c, BEAM_REACH * 128) << 2), more = hi(muls(c, BEAM_STEP * 128) << 2);
        for (u16 i = 1; i <= BEAM_FADES + 1; i++, z += more) ends[i] = divu((u32)FOCAL * 128 * 256, z);
    }
    move_cut();
    Knot knots[64];
    const s16 was_turn = lhs[top * 2 - 2];
    const Knot *k = knots, *last = stretches(knots, top, w[0].on ? 32767 : ends[0], w[1].on ? ends[BEAM_FADES + 1] : ends[0], c_ > 5000);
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
                    if (lo && ro) { mid_ = 0; wide_ = 44 << 7; by_mid = by_wide = 0; }
                    else if (lo || ro) {                     /* wide enough to reach that side, but not to come round the plane into the other */
                        s16 a = lo ? xr : -xl, b = lo ? xr2 : -xl2;
                        if (m == 2) { b = a; gone = a < -OPEN * 16; }
                        s16 most = a > b ? a : b, least = a > b ? b : a;
                        if (least < (most <= 0 ? -172 * 16 : most <= 44 * 16 ? -124 * 16 : 12 * 16)) { m = 2; ready = 0; most = a; gone = a < -OPEN * 16; }
                        s16 half_w = most <= 0 ? 84 : most <= 44 * 16 ? 108 : 176;
                        wide_ = half_w << 5; by_wide = 0;
                        if (lo) { mid_ = xr - half_w * 16; by_mid = rs; } else { mid_ = xl + half_w * 16; by_mid = ls; }
                    }
                    else { mid_ = (xl + xr) >> 1; wide_ = xr - xl; by_mid = (ls + rs) >> 1; by_wide = rs - ls; if (wide_ < 0) wide_ = 0; wide_ += 64; }
                }
                if (at > lit_to) lit_to = at;
                if (!gone) lit(&beam_rows[part ? part - 1 : 0][2], at, m, by_mid, by_wide);
            }
            at -= m; n -= m; sc -= muls(step, m);
        }
    }
    avs[top - 1] = inf.sky[0]; lhs[top * 2 - 2] = was_turn;      /* lines go in twos, so one may have gone over */
}
