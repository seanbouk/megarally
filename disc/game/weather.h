/* Sub CPU: snow, rain and fog, on plane A where the canopy would be. Included by sub.c. One player only, never with a tilted road.
   The plane (load_road in main.c): rain in rows 0-127, the backdrop as usual at 192-319, snow in 320-447, then eight rows of fog, 8 lines each, from clear to solid.
   Falling things: each line of the screen shows the row 'rush' says, which is a logarithm of how far it is below the horizon. So sliding all the
   rows along makes them come out from the horizon, growing and speeding up. They can't spread sideways: a line only moves as a whole.
   Fog: road.s notes where each piece of the course is, so it goes by real distance, and a crest close by isn't foggy. */
#define RAIN_ROW 0
#define SNOW_ROW 320
#define FOG_ROW  448
#define THICK    5             /* with this much fog or more there are no mountains either */
static u16 fog_at[8];          /* pixels a metre, 8.8, where each step of the fog starts */
static u16 fallen;             /* rows, 1/64 */

static void set_weather(void) {                                  /* solid from 150m, down to 40m */
    u16 full = 162 - 12 * val[T_FOG];
    for (u16 i = 1; i < 8; i++) fog_at[i] = val[T_FOG] ? divu(65536UL * 7, divu(mulu(full, 14 + 5 * i), 7)) : 0;
}

static __attribute__((noinline)) void weather(s16 top, u16 steps) {
    s16 from[9];                                                 /* the line each step of the fog comes down to */
    s16 y = VIEW_END, was_y = VIEW_END << 4, level = 1;
    u16 was = 65535, foggy = val[T_FOG], kind = val[T_FALL];
    if (foggy) for (const Spot *s = spots; s < rd.spot && level < 8; s++) {
        u16 scale = s->scale;
        if (s->y >= was_y || scale >= was) { if (scale < was) was = scale; continue; }       /* behind a crest */
        while (level < 8 && scale < fog_at[level]) {
            u16 part = was == 65535 ? 0 : divu((u32)(u16)(was - fog_at[level]) << 8, was - scale);
            if (part > 256) part = 0;
            from[level++] = (was_y - (s16)(muls(was_y - s->y, part) >> 8)) >> 4;
        }
        was = scale; was_y = s->y;
    }
    while (level < 9) from[level++] = top;
    from[8] = top;

    fallen += mulu(steps, 24 + (muls(speed < 0 ? 0 : speed, val[T_RUSH]) >> 8));
    s16 *v = &avs[VIEW_END], *hs = &lhs[VIEW_END * 2];
    s16 clear = from[1] < top ? top : from[1] > VIEW_END ? VIEW_END : from[1], h = hor >> 4;
    if (kind) {
        s16 base = kind == 1 ? SNOW_ROW : RAIN_ROW, at = fallen >> 6, turn = rd.turn, d = y - 1 - h;
        const u8 *r = &rush[d > 0 ? d : 0];
        for (; y > clear; y--) {
            s16 row = *r;
            if (r > rush) r--;
            *--v = base + ((row - at) & 127) - (y - 1);
            hs -= 2; *hs = turn + (row >> kind);                 /* the wind */
        }
    } else for (s16 c = FOG_ROW - (y - 1); y > clear; y--) { *--v = c++; hs -= 2; }
    for (u16 i = 1; i < 8; i++) {                                /* the dots stay put on the screen, or they'd crawl */
        s16 to = i == 7 ? top : from[i + 1], row = FOG_ROW + i * 8;
        if (to < top) to = top;
        for (; y > to; y--) { *--v = row + ((y - 1) & 7) - (y - 1); hs -= 2; *hs = 0; }
    }
    s16 to = foggy >= THICK ? VIEW_TOP : foggy ? h : y;           /* solid up to the foot of the mountains, or over them too */
    if (to < VIEW_TOP) to = VIEW_TOP;
    for (; y > to; y--) *--v = FOG_ROW + 60 - (y - 1);
    for (s16 c = inf.sky[0]; y > VIEW_TOP; y--) *--v = c;
}
