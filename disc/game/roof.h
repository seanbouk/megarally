/* Sub CPU: the trees over the road, on plane A. Included by sub.c. One player only, and never with a tilted road.
   Every second piece of the course (8m) has a row of trees across it, standing up and facing us, with a gap for the road. The
   plane has a strip for a row of trees at each of several sizes and gaps (tools/canopy.py; strips in courses.h). Each row of trees
   shows the nearest strip, not skewed: its top is where ROOF metres up is there, and it goes down the screen as far
   as the top of the row in front, or its own bottom, whichever comes first (squashed a little to fit). Below that it's clear.
   road.s notes where each piece of the course is. */
#define SCREEN    (160 * 16)
static s16 avs[260];                     /* plane A's vertical scroll for each line */
void both_planes(s16 *dst, const s16 *a, const s16 *b);

static __attribute__((noinline)) void roof(s16 top) {            /* top: the road's highest line; above it is the backdrop */
    s16 up = val[T_ROOF] * 32, y = VIEW_END, was = 32767;
    u16 gap = val[T_GAP] * 2;
    s16 *v = &avs[VIEW_END], *hs = &lhs[VIEW_END * 2];           /* just past the line above y */
    if (up) for (const Spot *s = spots; s < rd.spot && y > VIEW_TOP; s++) {
        const Seg *g = s->seg;
        if (s->i <= 12 && (g - co->seg) & 1) continue;           /* (further off road.s skips pieces: use what there is) */
        s16 scale = s->scale, first = (s->y - (s16)(muls(up, scale) >> 11) + 15) >> 4;
        if (first < VIEW_TOP) first = VIEW_TOP;
        s16 n = y - first;
        if (n < (s->i <= 12 ? 1 : 2)) continue;                  /* hidden by a hill or the row in front, or not worth it */
        if (scale >= was) continue;                              /* the road doubles back */
        was = scale;
        const Strips *z = strips;
        while (scale < z->from) z++;                             /* the last is from 0 */
        s16 trees = 0, x = 0, row = 0;
        if (g->gap[0] != 255) {
            u16 a = g->head - yaw;
            if (a & 0x8000) a = -a;
            if (a > 16384) a = 32768 - a;
            a = sectab[a >> 6];
            u16 k = mulu(scale, a > 10240 ? 10240 : a) >> 12;    /* wider across the screen when the road's turned to us */
            k = mulu(k, gap) >> 8;
            s32 l = s->x - (s32)(mulu(k, g->gap[0]) >> 2), r = s->x + (s32)(mulu(k, g->gap[1]) >> 2);        /* the gap's edges, 1/16 pixel */
            s32 w = (r - l) >> 1;
            const Strip *t = z->strip, *end = t + z->n;
            while (t < end && w > t->most) t++;
            if (t < end) {                                       /* otherwise it's too wide to see the trees */
                s32 m = ((l + r) >> 5) + ((g - co->seg) & 2 ? z->shift : 0);         /* every other row stands in the gaps of the last */
                x = (m > 256 ? 256 : m < -256 ? -256 : m) - 96;  /* 160 - 256: the plane's middle to the screen's */
                trees = z->tall; row = t->row;
            }
        }
        s16 below = n - trees;
        if (below >= 0) {
            for (s16 c = CLEAR_ROW - (y - 1); below; below--) *--v = c++;
            hs -= (n - trees) * 2; n = trees;
            for (row -= first; n > 0; n--) { *--v = row; hs -= 2; *hs = x; }
        } else {                                                 /* not enough room: squash them, by up to a third, then cut */
            u32 step = (u32)divu((u32)trees << 8, n) << 8;
            if (step > 0x18000) step = 0x18000;
            u32 at = ((u32)(u16)(row - first + n - 1) << 16) + mulu(n - 1, (step - 0x10000) >> 4) * 16;        /* the bottom line's scroll; going up, it falls by what's over 1 */
            step -= 0x10000;
            at -= (u32)(n - 1) << 16;
            for (; n > 0; n--) { *--v = at >> 16; at -= step; hs -= 2; *hs = x; }
        }
        y = first;
    }
    v = &avs[y];
    s16 c;
    for (c = CLEAR_ROW - (y - 1); y > top; y--) *--v = c++;      /* past the trees */
    for (c = inf.sky[0]; y > VIEW_TOP; y--) *--v = c;
}
