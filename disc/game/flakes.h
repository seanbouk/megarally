/* Main CPU: snow and rain, as a starfield of sprites. Included by main.c.
   Each is a point in front of the camera: across, down from eye level, and away, in 1/128 m. It comes towards us as fast as we go, and gets thrown
   back into the distance once it's off the screen or on the ground. The pictures come in sizes (art/weather.png): a snow sprite is a cluster of
   three flakes half a metre across, so 32 sprites look like a hundred; a rain sprite is one or two streaks, straight or slanting outwards.
   It's worked out while the picture's being shown, for the next frame, into the last sprites in the table. */
#define FLAKES 32
#define FIRST_FLAKE (80 - FLAKES)
#define FLAKE_NEAR 144
typedef struct { s16 x, y, z; u16 flip; } Flake;
static Flake flake[FLAKES];
static u16 flake_spr[FLAKES * 4];
static s16 flake_scale[258];                                     /* for each 1/8 m away: pixels for 1/128 m, 1/16384 */
static u8 flake_size[258], drop_size[258];
static u16 falling, flake_tile;
static u16 dice(void) { static u16 r = 0xACE1; r = r >> 1 ^ (r & 1 ? 0xB400 : 0); return r; }

static void throw_flake(Flake *f, u16 anywhere) {
    f->z = anywhere ? 200 + (dice() & 2047) : 2600 - (dice() & 1023);
    f->x = muls(((s16)dice() >> 1) + ((s16)dice() >> 2), f->z) >> 15;        /* a bit wider than the screen */
    f->y = muls(dice() & 1023, 900 + (f->z >> 3)) / 1024 - (f->z >> 3);
    f->flip = dice() & 0x1800;
}

static SMALL void flakes_setup(void) {
    for (u16 i = 1; i < 258; i++) {
        u16 z = i << 4;
        flake_scale[i] = z < FLAKE_NEAR ? 32767 : divu(256UL * 16384 / 4, z >> 2) >= 32768 ? 32767 : divu(256UL * 16384 / 4, z >> 2);
        u16 px = divu(16384 * 16UL, z), n = 0;                   /* half a metre, 1/16 pixel */
        static const u16 snow[9] = { 72, 90, 114, 144, 180, 228, 288, 360, 456 }, rain[5] = { 64, 104, 160, 240, 368 };
        while (n < 9 && px > snow[n]) n++;
        flake_size[i] = n;
        px = (px >> 1) + (px >> 2); n = 0;
        while (n < 5 && px > rain[n]) n++;
        drop_size[i] = n;
    }
    for (u16 i = 0; i < FLAKES; i++) { throw_flake(&flake[i], 1); flake_spr[i * 4] = 0; flake_spr[i * 4 + 1] = i == FLAKES - 1 ? 0 : FIRST_FLAKE + i + 1; flake_spr[i * 4 + 2] = 0; flake_spr[i * 4 + 3] = 1; }
}

static void flakes(const Info *f, u16 steps) {
    static const u8 snow_at[10] = SNOW_AT, snow_wide[10] = SNOW_WIDE, rain_at[18] = RAIN_AT, rain_high[6] = RAIN_HIGH;
    u16 *s = flake_spr;
    s16 go = f->go, slide = f->slide, turn = muls(f->swing, 25) >> 2, rain = f->fall == 2, hor = f->horizon;
    if (steps > 4) steps = 4;
    s16 down = mulu(steps, rain ? 23 : 5), quick = steps ? divs(go, steps) : 0;
    if (!rain) slide += steps * 2;                               /* a breeze */
    Flake *p = flake;
    for (u16 i = 0; i < FLAKES; i++, p++, s += 4) {
        if (!f->fall) { s[0] = 0; continue; }
        p->z -= go; p->y += down;
        if (p->z < FLAKE_NEAR || p->z > 2640) throw_flake(p, p->z > 2640);
        p->x -= slide + (s16)(muls(p->z, turn) >> 16);
        u16 k = p->z >> 4;
        s16 sc = flake_scale[k], x = muls(p->x, sc) >> 14, y = hor + (s16)(muls(p->y, sc) >> 14);
        if (p->y > 800 || x < -180 || x > 180 || y > VIEW_END) { throw_flake(p, go < 40); s[0] = 0; continue; }
        if (rain) {
            u16 n = drop_size[k], high = rain_high[n];
            s16 out = muls(x, quick);
            u16 way = 0, slant = 0;
            if (out < 0) { out = -out; way = 0x800; }
            if (out > 3700) slant = 12; else if (out > 1100) slant = 6;
            y -= high * 4;
            if (y < VIEW_TOP) { s[0] = 0; continue; }
            s[0] = y + 128;
            ((u8 *)s)[2] = 4 | (high - 1);
            s[2] = 0xA000 + flake_tile + rain_at[slant + n] + way; s[3] = 128 + 160 - 8 + x;
        } else {
            u16 n = flake_size[k], wide = snow_wide[n];
            y -= wide * 4;
            if (y < VIEW_TOP) { s[0] = 0; continue; }
            s[0] = y + 128;
            ((u8 *)s)[2] = (wide - 1) * 5;
            s[2] = 0xA000 + flake_tile + snow_at[n] + p->flip; s[3] = 128 + 160 - wide * 4 + x;
        }
    }
}
