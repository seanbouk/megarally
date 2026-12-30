/* Sub CPU: the tree canopy, on plane A. Included by sub.c. One player only, and never with a tilted road.
   It's done like the road: every row of the plane has a gap of one width through the trees, and each line of the
   screen picks the row for the gap there, ROOF above the ground. So the gap can be anything, anywhere along
   the course, in true perspective. road.s notes where each piece of the course is; this lifts them and fills the lines
   between.
   There are eight sets of 48 rows (roof_px in tools/gen_game.py): a row of trees in four bands from its near side to its far one, then the same
   for the next row, whose trees stand between the first's. Each row's gap is 4 pixels wider either side than the row
   above's; the last row of a set is all clear.
   ROOF_CLEAR is one of those. The loop is in roof.s; tools/road_bench.py checks it. */
#define ROOF_CLEAR 367
s16 avs[260];                            /* plane A's vertical scroll for each line */
typedef struct {                         /* its offsets are at the top of roof.s */
    s16 up, gap; u16 yaw; s16 have;      /* how high, 1/128 m; GAP, 1/8 of the course's */
    const Spot *spots, *end; const u16 *sectab; const Seg *seg0; const u16 *recip;
    s16 work[24];
} Roof;
s16 roof_loop(Roof *r);                  /* -> the highest line it filled */
void both_planes(s16 *dst, const s16 *a, const s16 *b);

static void roof(s16 top) {              /* top: the road's highest line; above it is the backdrop */
    static Roof r;
    s16 y = VIEW_END, n;
    if (val[T_ROOF]) {
        r.up = val[T_ROOF] * 32; r.gap = val[T_GAP] * 2; r.yaw = yaw; r.have = 0;
        r.spots = spots; r.end = rd.spot; r.sectab = sectab; r.seg0 = co->seg; r.recip = recip;
        y = roof_loop(&r);
    }
    s16 *v = &avs[y];
    for (n = ROOF_CLEAR - (y - 1); y > top; y--) *--v = n++;     /* past the trees */
    for (n = inf.sky[0]; y > VIEW_TOP; y--) *--v = n;
}
