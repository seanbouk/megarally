/* Sub CPU: things beside the road. Included by sub.c; solid.h does hitting them. What there is and where: tools/trackside.py. One player only, and not with
   a tilted road, trees or weather, which use the same video memory or colours.

   Boxes and boards: the graphics chip draws the nearest one, up to three sides of it. A board is a box with no length. Everything upright stays
   upright on screen, so a wall is a strip between two upright edges; both edges are exact, and the picture's shared out evenly between them. The roof is level, so
   each line of it is all at one distance. The picture can be 120 tiles, and is copied in one or two frames and only then shown; meanwhile
   the last one moves with the road.
   Tyres: sprites, drawn ready at ten sizes. All there is to do is say where and which. */
#define PROP_AHEAD 22          /* pieces of the course: 88m */
#define PROP_NEAR  640         /* no part of it nearer than this, 1/128 m: 5m. It's off the side by then */
#define PROP_COPY  60          /* tiles a frame */

typedef struct { const Prop *what; s16 x0, y0, x1, y1, a, b; u16 cols, rows, set; } Shot;      /* a picture: its edges from the foot of its middle; where two of its corners are */
static Shot shown, coming;     /* coming: being copied */
static u16 prop_age;
static const Kind *prop_kind;
static s16 corner_x[4], corner_s[4];                             /* on screen, pixels; pixels a metre, 8.8 */
static s16 box_x0, box_y0, box_x1, box_y1, prop_eye, prop_x, prop_z;
static u16 prop_turn;

static void props_start(void) { shown.what = coming.what = 0; bits.cols = bits.copy = bits.tyres = prop_fresh = 0; }

/* Work out what it looks like. 0: it can't be seen */
static u16 see_prop(const Prop *p, Shot *to, s16 *foot_x, s16 *foot_y, s16 ahead) {
    const Kind *k = &kinds[p->kind];
    s16 dx = p->x - cam_x, dz = p->z - cam_z, h = height[p->seg];
    s16 x = (muls(dx, view_c) - muls(dz, view_s)) >> 14, z = (muls(dx, view_s) + muls(dz, view_c)) >> 14;
    if (z < PROP_NEAR) return 0;
    if (fogged && mist(divu((u32)FOCAL * 128 * 256, z)) == 15) return 0;      /* lost in the fog */
    u16 turn = p->head - yaw;
    s16 s = sn(turn), c = cs(turn), fx = muls(k->l, s) >> 14, fz = muls(k->l, c) >> 14, wx = muls(k->w, c) >> 14, wz = -(muls(k->w, s) >> 14);
    /* corners in order round it, so a side faces us when its first corner is on the left: the near end, the right, the far end, the left */
    s16 cx[4] = { x - fx - wx, x - fx + wx, x + fx + wx, x + fx - wx }, cz[4] = { z - fz - wz, z - fz + wz, z + fz + wz, z + fz - wz };
    s16 e = eye - h, l = 32767, r = -32767, low = 0, far = 32767;
    for (u16 i = 0; i < 4; i++) {
        if (i > 1 && !k->l) { corner_s[i] = corner_s[3 - i]; corner_x[i] = corner_x[3 - i]; continue; }
        if (cz[i] < PROP_NEAR) return 0;
        s16 sc = divu((u32)FOCAL * 128 * 256, cz[i]), at = 160 + (muls(cx[i], sc) >> 15);
        corner_s[i] = sc; corner_x[i] = at;
        if (at < l) l = at;
        if (at > r) r = at;
        if (sc > low) low = sc;
        if (sc < far) far = sc;
    }
    if (r <= 0 || l >= 320 || r == l) return 0;
    s16 top = (hor + (s16)(muls(e - k->h, e > k->h ? far : low) >> 11)) >> 4, foot = ((hor + (s16)(muls(e, low) >> 11)) >> 4) + 1 - hidden(ahead, h);
    if (top < VIEW_TOP) top = VIEW_TOP;
    if (foot > VIEW_END) foot = VIEW_END;
    if (foot - top < 2) return 0;
    s16 sc = divu((u32)FOCAL * 128 * 256, z);
    *foot_x = 160 + (muls(x, sc) >> 15); *foot_y = (hor + (s16)(muls(e, sc) >> 11)) >> 4;
    if (l < 0) l = 0;
    if (r > 320) r = 320;
    u16 cols = (r - l + 7) >> 3, rows = (foot - top + 7) >> 3;
    while (mulu(cols, rows) > PROP_TILES) { cols--; if (*foot_x > 160) r = l + cols * 8; else l = r - cols * 8; }          /* lose the side that's leaving the screen */
    box_x0 = l; box_x1 = r; box_y0 = top; box_y1 = foot;
    prop_kind = k; prop_eye = e; prop_x = x; prop_z = z; prop_turn = turn;
    to->what = p; to->cols = cols; to->rows = rows;
    to->x0 = l - *foot_x; to->x1 = r - *foot_x; to->y0 = top - *foot_y; to->y1 = foot - *foot_y; to->a = corner_x[0] - *foot_x; to->b = corner_x[1] - *foot_x;
    return 1;
}

static __attribute__((noinline)) void place_prop(void) {
    bits.cols = bits.copy = prop_fresh = 0;
    prop_age++;
    Shot now;
    s16 x, y; u16 found = 0;
    if (val[T_BITS] & 1 && !inf.banner.cols && !(fogged && (inf.banner.post[0].wide || inf.banner.post[1].wide))) {          /* in fog they share the banner's colours too */
        u16 i = FIRST_OF(0);
        for (const Prop *p = &by_road->prop[i]; i < by_road->props; i++, p++) {
            s16 away = p->seg - seg;
            if (away > PROP_AHEAD) break;
            if (away < -4) continue;
            if (see_prop(p, &now, &x, &y, (away << 9) - along)) { found = 1; break; }
        }
    }
    if (!found) { shown.what = coming.what = 0; return; }
    if (coming.what) {                                           /* the second half */
        bits.from = PROP_COPY; bits.copy = mulu(coming.cols, coming.rows) - PROP_COPY; bits.to = coming.set;
        shown = coming; coming.what = 0;
        if (shown.what != now.what) shown.what = 0;
    } else if (shown.what != now.what || (prop_age > (inf.car[1].show ? 2 : 1) && !spinning && (now.x0 != shown.x0 || now.x1 != shown.x1 || now.y0 != shown.y0 || now.y1 != shown.y1 || now.a != shown.a || now.b != shown.b))) {
        if (shown.what != now.what) shown.what = 0;
        now.set = shown.set ^ 1;
        u16 tiles = mulu(now.cols, now.rows);
        prop_fresh = 1; prop_age = 0;
        bits.from = 0; bits.copy = tiles > PROP_COPY ? PROP_COPY : tiles; bits.to = now.set;
        if (tiles > PROP_COPY) { coming = now; coming.what = now.what; shown.set = now.set ^ 1; } else shown = now;
    }
    if (!shown.what) return;
    bits.x = x + shown.x0; bits.y = y + shown.y0; bits.cols = shown.cols; bits.rows = shown.rows; bits.set = shown.set;
    if (bits.y < VIEW_TOP) bits.y = VIEW_TOP;
    if (fogged) bits.mist = mist(divu((u32)FOCAL * 128 * 256, prop_z));
    bits.rank = (CAM_BACK * 128 < prop_z) + (inf.car[1].show && rival_z < prop_z);
}

/* lines y to y + n of the picture, from x to x + w, all from one set of traces: a job for each band of tiles it touches */
static void prop_job(u16 map, s16 x, s16 y, s16 w, s16 n, u8 *trace, u16 cols, u16 rows) {
    x -= box_x0; y -= box_y0;
    while (n > 0) {
        u16 band = y >> 5, tall = rows - band * 4, in = y & 31;
        s16 lines = 32 - in;
        if (tall > 4) tall = 4;
        if (lines > n) lines = n;
        Job *j = job_end;
        j->map = map; j->cells = tall - 1;
        j->start = (PROPBUF >> 2) + (mulu(band, cols) << 5) + (in >> 3) * 8 + (mulu(x >> 3, tall) << 3);
        j->off = (in & 7) << 3 | (x & 7); j->w = w; j->h = lines;
        j->trace = (u32)(trace - (u8 *)WR) >> 2;
        if (!njobs++) chip_t0 = STOPWATCH;
        job_end = j + 1;
        chip_kick();
        trace += lines * 8; y += lines; n -= lines;
    }
}

/* from xa to xb across the screen, where it's sa and sb pixels a metre; the picture from 'from', wide texels of it */
static void prop_strip(const Face *f, s16 xa, s16 sa, s16 xb, s16 sb, s16 from, s16 wide, u16 cols, u16 rows) {
    s16 w = xb - xa;
    if (w < 1) return;
    s16 l = xa < box_x0 ? box_x0 : xa, r = xb > box_x1 ? box_x1 : xb, d = prop_eye - prop_kind->h;
    s16 most = sa > sb ? sa : sb, least = sa > sb ? sb : sa;
    s16 top = (hor + (s16)(muls(d, d > 0 ? least : most) >> 11)) >> 4, foot = ((hor + (s16)(muls(prop_eye, most) >> 11)) >> 4) + 1;
    if (top < box_y0) top = box_y0;
    if (foot > box_y1) foot = box_y1;
    s16 n = foot - top;
    if (r <= l || n < 1 || trace_at + n * 8 > (u8 *)CAR_BUFS) return;
    /* texels a pixel, 1/2048, down each edge; and how much that changes for a pixel along, 1/32768 */
    u32 down = (u32)f->down << 9;
    s16 va = divu(down, sa), vb = divu(down, sb), by = divs((s32)(vb - va) << 4, w), in = l - xa;
    s16 v = va + (s16)(muls(by, in) >> 4), line = (top << 4) + 8 - hor;
    u32 across = (u32)wide << 11;
    s16 u = across >= mulu(30000, w) ? 30000 : divu(across, w);
    s32 p[6];
    p[0] = ((s32)(32 + from) << 19) + (muls(u, in) << 8) + ((s32)u << 7);
    p[1] = (32L << 19) - (muls(d, f->down) << 2) + (muls(line, v) << 4);
    p[2] = (s32)u << 16;
    p[3] = muls(line, by) << 8;
    p[4] = (s32)v << 8;
    p[5] = (s32)by << 12;
    trace_wall(trace_at, p, n);
    prop_job(f->map, l, top, r - l, n, trace_at, cols, rows);
    trace_at += n * 8;
}

static void prop_wall(const Face *f, u16 i, u16 cols, u16 rows) {
    u16 j = (i + 1) & 3;
    s16 xa = corner_x[i], xb = corner_x[j], sa = corner_s[i], sb = corner_s[j];
    if (xb <= xa || !f->w) return;
    s16 apart = size(sa - sb), half = f->w >> 1;
    if (xb - xa > 15 && apart > (sa + sb) >> 3) {                /* one end's much nearer: in two halves, or it bows in the middle */
        u16 both = (sa + sb) >> 1;
        s16 m = xa + (s16)divs(muls(xb - xa, sa >> 1), both), sm = divu(mulu(sa, sb), both);
        prop_strip(f, xa, sa, m, sm, 0, half, cols, rows);
        prop_strip(f, m, sm, xb, sb, half, half, cols, rows);
    } else prop_strip(f, xa, sa, xb, sb, 0, f->w, cols, rows);
}

static void prop_top(u16 cols, u16 rows) {
    const Face *f = &prop_kind->top;
    s16 d = prop_eye - prop_kind->h;
    if (d < 8 || !f->w) return;
    s16 least = 32767, most = 0, l = 32767, r = -32767;
    for (u16 i = 0; i < 4; i++) {
        if (corner_s[i] < least) least = corner_s[i];
        if (corner_s[i] > most) most = corner_s[i];
        if (corner_x[i] < l) l = corner_x[i];
        if (corner_x[i] > r) r = corner_x[i];
    }
    s16 top = (hor + (s16)(muls(d, least) >> 11)) >> 4, foot = ((hor + (s16)(muls(d, most) >> 11)) >> 4) + 1;
    if (l < box_x0) l = box_x0;
    if (r > box_x1) r = box_x1;
    if (top < box_y0) top = box_y0;
    if (foot > box_y1) foot = box_y1;
    s16 n = foot - top, line = (top << 4) + 8 - hor;
    if (r <= l || n < 1 || line < 64 || trace_at + n * 8 > (u8 *)CAR_BUFS) return;
    /* how far away the first, middle and last lines are, 1/128 m; then a curve through those */
    u32 dd = (u32)d << 12;
    s16 h = n < 3 ? 1 : n >> 1, z0 = divu(dd, line), z1 = divu(dd, line + (h << 4)), z2 = divu(dd, line + (h << 5));
    s16 d2 = divs((s32)(z2 - 2 * z1 + z0) << 8, mulu(h, h)), d1 = divs((s32)(4 * z1 - z2 - 3 * z0) << 5, h) + (d2 >> 3);          /* 1/256 and 1/64 */
    /* along and across it, for a pixel at the left and for each pixel along; u goes along it */
    s16 s = sn(prop_turn), c = cs(prop_turn), x = l - 160;
    s16 gu = hi(muls((s16)(muls(x, s) >> 8) + c, f->across)), gv = hi(muls((s16)(muls(x, c) >> 8) - s, f->down)), su = hi(muls(s, f->across)), sv = hi(muls(c, f->down));
    s16 on = (muls(prop_x, s) + muls(prop_z, c)) >> 14, off = (muls(prop_x, c) - muls(prop_z, s)) >> 14;
    s32 p[12];
    p[0] = ((s32)(64 + f->w) << 18) - (muls(on, f->across) << 2) + (muls(z0, gu) << 4); p[1] = ((s32)(64 + f->h) << 18) - (muls(off, f->down) << 2) + (muls(z0, gv) << 4);
    p[2] = muls(z0, su) << 4; p[3] = muls(z0, sv) << 4;
    p[4] = muls(d1, gu) >> 2; p[5] = muls(d1, gv) >> 2; p[6] = muls(d1, su) >> 2; p[7] = muls(d1, sv) >> 2;
    p[8] = muls(d2, gu) >> 4; p[9] = muls(d2, gv) >> 4; p[10] = muls(d2, su) >> 4; p[11] = muls(d2, sv) >> 4;
    trace_top(trace_at, p, n);
    prop_job(f->map, l, top, r - l, n, trace_at, cols, rows);
    trace_at += n * 8;
}

static __attribute__((noinline)) void draw_prop(void) {
    u16 t = STOPWATCH, cols = (box_x1 - box_x0 + 7) >> 3, rows = (box_y1 - box_y0 + 7) >> 3, kb = (mulu(cols, rows) + 31) >> 5;
    clear_buf((u8 *)WR + PROPBUF + kb * 1024, kb);
    if (prop_kind->l) prop_top(cols, rows);
    for (u16 i = 0; i < 4; i++) prop_wall(i & 1 ? &prop_kind->side : &prop_kind->end, i, cols, rows);
    prop_ticks = (STOPWATCH - t) & 0xFFF;
}

/* A row's end on screen: its foot, 1/16 pixel from the middle and down; how tall a stack is there, 1/16 pixel; how far away, 1/128 m */
typedef struct { s16 x, y, tall, z; } Foot;
static inline __attribute__((always_inline)) u16 tyre_foot(Foot *f, s16 vs, s16 vc, s16 x0, s16 z0, s16 up, s32 wx, s32 wz, s16 h) {
    s16 dx = (s16)wx - x0, dz = (s16)wz - z0, z = hi((muls(dx, vs) + muls(dz, vc)) << 2), x = hi((muls(dx, vc) - muls(dz, vs)) << 2);
    if (z < 400 || size(x) >> 1 > z) return 0;                   /* well off the sides */
    s16 sc = divu((u32)FOCAL * 128 * 256, z);
    f->x = hi(muls(x, sc) << 5); f->y = hor + hi(muls(up - h, sc) << 5); f->tall = hi(muls(sc, TYRE_TALL) << 5); f->z = z;
    return 1;
}
static __attribute__((noinline)) void place_tyres(void) {
    u16 n = 0, most = inf.banner.cols ? 8 : MOST_TYRES;
    s16 first = CAM_BACK * 128, second = 32767;
    if (inf.car[1].show) { second = rival_z; if (inf.car[1].over) { second = first; first = rival_z; } }
    u16 cut0 = 0, cut1 = 0, cut2 = 0, mixed = 0;
    s16 third = bits.cols ? prop_z : 0, far_z = 0, zs[MOST_TYRES], least = fogged ? hi(muls(fog_at[15], TYRE_TALL) << 5) : 0;       /* least: how tall one is where the fog's solid */
    if (val[T_BITS] & 2) {
        const s16 vs = view_s, vc = view_c, x0 = cam_x, z0 = cam_z, up = eye;
        /* crests: as hidden() in banner.h, but one walk does for all the rows */
        s16 ck = CAM_BACK * 128 - along, top_e = 32767, top_z = 1;
        u16 j = seg, i = FIRST_OF(1), joined = 0, was = 0;
        Foot a = { 0, 0, 0, 0 }, b;
        for (const Tyres *t = &by_road->tyres[i]; i < by_road->rows; i++, t++) {
            s16 away = t->seg - seg;
            if (away > PROP_AHEAD) break;
            if (away < -4) continue;
            u16 near_ok = joined == t->seg ? was : tyre_foot(&a, vs, vc, x0, z0, up, t->x, t->z, height[t->seg]);      /* rows join up: this one starts where the last one ended */
            was = tyre_foot(&b, vs, vc, x0, z0, up, t->x + t->dx * 3, t->z + t->dz * 3, height[t->seg + 1]); joined = t->seg + 1;
            if (near_ok && was) {
                s16 far = CAM_BACK * 128 - along + (away << 9), e = up - height[t->seg], hid = 0;
                for (; ck < far - 256; ck += 1024) {
                    s16 ek = up - height[j];
                    if (ck > 1024 && muls(ek, top_z) < muls(top_e, ck)) { top_e = ek; top_z = ck; }
                    j += 2; if (j >= co->n) j -= co->n;
                }
                if (top_z > 1 && muls(top_e, far) < muls(e, top_z)) hid = divs((s32)e << 8, far) - divs((s32)top_e << 8, top_z);
                /* three stacks, evenly spaced on screen: near enough, so close together */
                s16 x = a.x, y = a.y, tall = a.tall, z = a.z;
                s16 dx = hi(muls(b.x - x, 21845)), dy = hi(muls(b.y - y, 21845)), dt = hi(muls(b.tall - tall, 21845)), dz = hi(muls(b.z - z, 21845));
                hid <<= 5;
                if ((hid > tall && hid > b.tall) || b.tall < least) goto next;
                if ((x < -172 * 16 && b.x < -172 * 16) || (x > 172 * 16 && b.x > 172 * 16)) goto next;
                typeof(&bits.tyre[0]) o = &bits.tyre[n];
                for (u16 k = 3; k; k--, x += dx, y += dy, tall += dt, z += dz) {
                    if (x < -172 * 16 || x > 172 * 16 || hid > tall || y - tall < VIEW_TOP * 16) continue;
                    if (n == most) goto full;
                    u16 size_ = (tall + 8) >> 4;
                    o->y = y >> 4; o->size = tyre_for[size_ > 31 ? 31 : size_]; o->x = 160 + (x >> 4);
                    zs[n] = z; if (z < far_z) mixed = 1; far_z = z;
                    o++; n++;
                    if (z < first) cut0 = n;
                    if (z < second) cut1 = n;
                    if (z < third) cut2 = n;
                }
            }
        next:
            a = b;
        }
    }
full:
    if (mixed) {                                                 /* further round the course isn't always further away: nearest first */
        for (u16 i = 1; i < n; i++) {
            typeof(bits.tyre[0]) t = bits.tyre[i]; s16 z = zs[i]; u16 k = i;
            for (; k && zs[k - 1] > z; k--) { bits.tyre[k] = bits.tyre[k - 1]; zs[k] = zs[k - 1]; }
            bits.tyre[k] = t; zs[k] = z;
        }
        cut0 = cut1 = cut2 = 0;
        for (u16 i = 0; i < n; i++) { if (zs[i] < first) cut0 = i + 1; if (zs[i] < second) cut1 = i + 1; if (zs[i] < third) cut2 = i + 1; }
    }
    bits.tyres = n; bits.at = cut2;
    bits.cut[0] = cut0; bits.cut[1] = inf.car[1].show ? cut1 : n;
}
