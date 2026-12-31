/* Sub CPU: fog, and how we move for the snow and rain. Included by sub.c. One player only, never with a tilted road.
   Fog: the road's palette starts each frame as it should be at the top of the road. From there down, the line interrupts change two of its colours on every line, taking
   the eight pairs in turn, to what they should be at that line's distance. 'ramps' has the palette at 16 steps of fog. road.s notes where each piece of
   the course is, so it goes by real distance. The backdrop is all fog colour. Rivals and the banner have palettes of their own, by how far off they are.
   Snow and rain are the main CPU's: see flakes() in main.c. */
static u16 fog_at[17];         /* pixels a metre, 8.8, where each step of the fog starts: 15 is solid */
static u32 fog_cols[FOG_LINES + 8];                              /* and the whole palette to start the frame with */

static s16 fog_clear;          /* where fog_cols is all clear from */

static void set_weather(void) {
    fog_clear = FOG_LINES;                                  /* the thicker, the nearer it starts, and the nearer it's solid */
    u16 full = 145 - 9 * val[T_FOG], clear = 24 - 2 * val[T_FOG];
    for (u16 i = 1; i < 16; i++) fog_at[i] = val[T_FOG] ? divu(65536UL * 15, mulu(full, i) + mulu(clear, 15 - i)) : 0;
}

static u16 mist(u16 scale) {
    u16 i = 0;
    if (fogged) while (i < 15 && scale < fog_at[i + 1]) i++;
    return i;
}

static __attribute__((noinline)) void weather(s16 top) {
    static s32 last_x, last_z; static u16 last_yaw;
    s16 from[17];                                                /* the line each step of the fog comes down to */
    s16 was_y = VIEW_END << 4, level = 1;
    u16 was = 65535;
    if (val[T_FOG]) for (const Spot *s = spots; s < rd.spot && level < 16; s++) {
        u16 scale = s->scale;
        if (s->y >= was_y || scale >= was) { if (scale < was) was = scale; continue; }       /* behind a crest */
        while (level < 16 && scale < fog_at[level]) {
            u16 part = was == 65535 ? 0 : divu((u32)(u16)(was - fog_at[level]) << 8, was - scale);
            if (part > 256) part = 0;
            from[level++] = (was_y - (s16)(muls(was_y - s->y, part) >> 8)) >> 4;
        }
        was = scale; was_y = s->y;
    }
    while (level < 16) from[level++] = top;

    const u16 (*ramp)[16] = ramps[co->ramp];
    level = 15;
    while (level && from[level] <= top) level--;                 /* what the top line of the road should be: so is everything above it, and the palette to start with */
    const u32 *cols = (const u32 *)ramp[level];
    u32 *to = fog_cols + FOG_LINES;
    for (u16 i = 0; i < 8; i++) *to++ = cols[i];
    to = fog_cols;
    s16 y = 0;
    for (; level; level--) {
        s16 end = from[level] - VIEW_TOP;
        if (end > FOG_LINES - 8) end = FOG_LINES - 8;            /* the last eight lines finish the job, whatever */
        cols = (const u32 *)ramp[level];
        for (; y < end; y++) *to++ = cols[y & 7];
    }
    /* the rest is clear, and it still is from last time below where that began */
    cols = (const u32 *)ramp[0];
    s16 clear = y;
    for (; y < fog_clear; y++) *to++ = cols[y & 7];
    fog_clear = clear;

    s16 dx = cam_x - last_x, dz = cam_z - last_z, turned = yaw - last_yaw;
    last_x = cam_x; last_z = cam_z; last_yaw = yaw;
    if (size(dx) > 1000 || size(dz) > 1000) dx = dz = turned = 0;        /* the start of a race */
    inf.fall = val[T_FALL]; inf.horizon = hor >> 4; inf.swing = turned;
    inf.go = muls((muls(dx, view_s) + muls(dz, view_c)) >> 14, val[T_RUSH]) >> 3;
    inf.slide = (muls(dx, view_c) - muls(dz, view_s)) >> 14;
}
