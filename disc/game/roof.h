/* Sub CPU: the carpet of treetops over the road, on plane A. Included by sub.c. One player only, and never with a tilted road.
   Every piece of the course (4m; further off, the ones road.s doesn't skip) has a row of overlapping trees across it, with a gap for the
   road. Its top is where ROOF metres up is there, and it goes down the screen to the top of the row in front.
   There are two sorts of tree, one to a course.
   The plane has a strip for a row of trees at each width of gap, 4 pixels apart (tools/canopy.py), with the trees already as they look from
   the car. So a strip's only ever stretched up and down, never slanted, and the next width along is never far off.
   road.s notes where each piece of the course is. */
#define SCREEN    (160 * 16)
#define WIDEST    ((NSTRIPS - 1) * 64)   /* the widest strip's gap, half, 1/16 pixel */
static s16 avs[260];                     /* plane A's vertical scroll for each line */
void both_planes(s16 *dst, const s16 *a, const s16 *b);

static __attribute__((noinline)) void roof(s16 top) {            /* top: the road's highest line; above it is the backdrop */
    s16 up = val[T_ROOF] * 32, y = VIEW_END, was = 32767, base = 0;        /* base: the top of the row in front, even if it's off the screen */
    u16 gap = val[T_GAP] * 2;
    const Strip *mine = strips[co->roof - 1];
    s16 *v = &avs[VIEW_END], *hs = &lhs[VIEW_END * 2];           /* just past the line above y */
    if (up) for (const Spot *s = spots; s < rd.spot && y > VIEW_TOP; s++) {
        const Seg *g = s->seg;
        s16 scale = s->scale, first = (s->y - (s16)(muls(up, scale) >> 11) + 15) >> 4;
        if (first >= VIEW_END) { base = first; was = scale; continue; }
        s16 real = first;
        if (first < VIEW_TOP) first = VIEW_TOP;
        s16 n = y - first;
        if (n < (s->i <= 12 ? 1 : 2)) continue;                  /* hidden by a hill or the row in front, or not worth it */
        if (scale >= was) continue;                              /* the road doubles back */
        was = scale;
        s16 x = 0;
        const Strip *t = 0;
        if (g->gap[0] != 255) {
            u16 a = g->head - yaw;
            if (a & 0x8000) a = -a;
            if (a > 16384) a = 32768 - a;
            a = sectab[a >> 6];
            u16 k = mulu(scale, a > 10240 ? 10240 : a) >> 12;    /* wider across the screen when the road's turned to us */
            k = mulu(k, gap) >> 8;
            s16 i = g - co->seg;
            k += i & 1 ? k >> 3 : i & 2 ? k >> 4 : 0;            /* some rows stand further back, so the trees don't line up */
            s32 l = s->x - (s32)(mulu(k, g->gap[0]) >> 2), r = s->x + (s32)(mulu(k, g->gap[1]) >> 2);        /* the gap's edges, 1/16 pixel */
            if (l > -SCREEN || r < SCREEN) {                     /* otherwise it's wider than the screen */
                s32 w = (r - l) >> 1, m = (l + r) >> 1, most;
                /* Too wide, or it'd come round the plane (512 wide) to the other side? Keep the edge we can see where it is */
                if (l > -SCREEN) {
                    if (l > SCREEN) l = SCREEN;
                    most = (352 * 16 - l) >> 1;
                    if (most > WIDEST) most = WIDEST;
                    if (w > most) { w = most; m = l + w; }
                    if (m > l + w) m = l + w;
                } else {
                    if (r < -SCREEN) r = -SCREEN;
                    most = (352 * 16 + r) >> 1;
                    if (most > WIDEST) most = WIDEST;
                    if (w > most) { w = most; m = r - w; }
                    if (m < r - w) m = r - w;
                }
                x = (s16)(m >> 4) - 96;                          /* 160 - 256: the plane's middle to the screen's */
                t = &mine[(u16)(w + 32) >> 6];
            }
        }
        if (t) {                                                 /* from the bottom line up. The strip's rows are spread over the whole height, on the screen or not */
            s16 high = base && base - real < t->most ? base - real : t->most, row = t->row - (y - 1);
            for (s16 low = y - real - high, last = t->stem - (y - 1); low > 0 && n > 0; low--, n--, row++) { *--v = last++; hs -= 2; *hs = x; }        /* under them: just trunks */
            u16 step = divu((u32)t->tall << 8, high);            /* rows a line, 8.8 */
            u16 at = mulu(step, first + n - 1 - real) + (step >> 1);
            for (; n > 0; n--) { *--v = row++ + (at >> 8); at -= step; hs -= 2; *hs = x; }
        } else {
            for (s16 c = CLEAR_ROW - (y - 1); n > 0; n--) { *--v = c++; hs -= 2; }
        }
        y = first; base = real;
    }
    v = &avs[y];
    s16 c;
    for (c = CLEAR_ROW - (y - 1); y > top; y--) *--v = c++;      /* past the trees */
    for (c = inf.sky[0]; y > VIEW_TOP; y--) *--v = c;
}
