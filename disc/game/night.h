/* Sub CPU: headlights. Included by sub.c. One player only, never with a tilted road.
   Everything's low priority at night, which the video chip shows at half brightness, sprites too. Plane A is see-through but for the sky, and has a picture of the
   beam in high priority cells: what's behind or in front of those is at full brightness. So rivals, boxes and dust light up as they come into it, for nothing.
   The plane has a row of cells for the beam at each of BEAMS distances, as wide as it is there, and dithered at its edges and towards its end (tools/headlights.py).
   For each line of the road we pick the row for its distance, and slide it across to where the car's pointing. */
static __attribute__((noinline)) void beam(s16 top) {
    s16 s_ = sn(heading - yaw), c_ = cs(heading - yaw), y = VIEW_END, *v = &avs[VIEW_END], *hs = &lhs[VIEW_END * 2], off = 4 - (VIEW_END - 1);      /* off: the plane's first rows, which are clear */
    if (c_ > 5000) {                                             /* else it's pointing across the road or at us */
        /* a line through the middle of the beam: on screen it's 'far' pixels across at the horizon, and 'by' metres, at that line's scale, from there */
        s16 far = divs((s32)s_ << 12, c_), z0 = CAM_BACK * 128 + hi(muls(c_, body->half_l) << 2);      /* 1/16 pixel; 1/128 m */
        s16 by = hi(muls(s_, body->half_l) << 2) - (s16)(muls(z0, far) >> 12), near = divu((u32)FOCAL * 128 * 256, z0);
        s16 was_y = VIEW_END << 4, was = 32767;
        if (near > (BEAM_FROM + BEAMS) << 6) near = (BEAM_FROM + BEAMS) << 6;
        for (const Spot *s = spots; s < rd.spot; s++) {
            s16 scale = s->scale, to = (s->y + 15) >> 4;
            if (scale < BEAM_FROM << 6) break;                   /* past the end of it */
            if (to < top) to = top;
            s16 n = y - to;
            if (scale >= was) continue;
            if (n > 0) {
                s16 far_x = far + (s16)(muls(by, scale) >> 11);
                if (scale >= near || was == 32767 || far_x > 225 * 16 || far_x < -225 * 16) for (y = to; n; n--) { *--v = off++; hs -= 2; }       /* beside the car and nearer */
                else {
                    s16 lines = was_y - s->y; if (lines < 16) lines = 16;
                    s16 step = divs((s32)(was - scale) << 4, lines), sc = scale + muls(step, n - 1);      /* 8.8 for a line */
                    s16 x = (far + (s16)(muls(by, sc) >> 11)) << 2, xs = muls(by, step) >> 8;             /* 1/64 pixel */
                    off += n; step += step;
                    for (; n && sc >= near; n--) { *--v = 4 - --y; hs -= 2; sc -= step >> 1; x -= xs >> 1; }
                    while (n > 0) {                              /* two lines at a time */
                        u16 to_x = ((x >> 6) & ~1) - 96;         /* even, and rows by eights, so the dither keeps still */
                        s16 row = beam_rows[(sc >> 6) - BEAM_FROM];
                        y--; *--v = row - (y & ~7); hs -= 2; *hs = to_x;
                        if (!--n) break;
                        y--; *--v = row - (y & ~7); hs -= 2; *hs = to_x;
                        n--; sc -= step; x -= xs;
                        if (sc < scale) sc = scale;
                    }
                }
            }
            was = scale; was_y = s->y;
        }
    }
    for (; y > top; y--) *--v = off++;
    for (s16 c = inf.sky[0]; y > VIEW_TOP; y--) *--v = c;
}
