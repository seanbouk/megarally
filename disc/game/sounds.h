/* Made by tools/sound/bake.js from the sound pages' settings. Don't edit */
#define SOUND_PAGES 231        /* of the chip's 256 */
enum { S_C0ON, S_C0OFF, S_C1ON, S_C1OFF, S_C2ON, S_C2OFF, S_C3ON, S_C3OFF, S_C4ON, S_C4OFF, S_C5ON, S_C5OFF, S_C6ON, S_C6OFF, S_C7ON, S_C7OFF, S_C8ON, S_C8OFF, S_TURBO, S_SUPER, S_GRIT, S_ROAR, S_SQUEAL, S_BANG, S_GEAR, S_NONE };      /* each car's engine on power, then off */
static const struct { u16 page, loop; } sound_at[] = { { 0, 0 }, { 9, 2304 }, { 16, 4096 }, { 26, 6656 }, { 33, 8448 }, { 42, 10752 }, { 49, 12544 }, { 59, 15104 }, { 67, 17152 }, { 78, 19968 }, { 87, 22272 }, { 96, 24576 }, { 103, 26368 }, { 113, 28928 }, { 121, 30976 }, { 131, 33536 }, { 138, 35328 }, { 150, 38400 }, { 159, 40704 }, { 160, 40960 }, { 161, 41216 }, { 183, 46848 }, { 195, 49920 }, { 207, 56142 }, { 220, 59070 } };
/* on, off: how fast to play each loop for each rpm, 1/65536 of the chip's pitch steps. rise: 115 x 65536 / the rev limit. low, high: the revs it changes gear at.
   air: 1 turbo, 2 supercharger; whine: how loud at most */
static const struct { u16 on, off, rise, idle, red, low, high, air, whine; } engines[] = {
    { 11780, 8835, 942, 1000, 8000, 3280, 7500, 2, 128 },   /* Lancia 037 */
    { 13021, 9765, 942, 1000, 8000, 3280, 7500, 1, 50 },   /* Audi Sport Quattro S1 */
    { 11780, 8835, 837, 1100, 9000, 3690, 8438, 0, 0 },   /* MG Metro 6R4 */
    { 13744, 10308, 1077, 1000, 7000, 2870, 6563, 1, 45 },   /* Renault 5 Turbo */
    { 15462, 11596, 1077, 900, 7000, 2870, 6563, 0, 0 },   /* Ford Escort RS2000 */
    { 11780, 8835, 1005, 950, 7500, 3075, 7031, 0, 0 },   /* BMW E30 M3 */
    { 13744, 10308, 1077, 900, 7000, 2870, 6563, 0, 0 },   /* Mercedes 190E 2.3-16 */
    { 13021, 9765, 1018, 850, 7400, 3034, 6938, 1, 36 },   /* Toyota Celica GT-Four */
    { 16493, 12370, 1216, 850, 6200, 2542, 5813, 1, 54 },   /* Saab 99 Turbo */
};
/* gravel, tarmac, snow, grass: the loop, its pitch; how loud rolling, sliding and squealing are at most */
static const struct { u16 loop, step, roll, slide, squeal; } tyre_noise[] = { { S_GRIT, 692, 84, 133, 0 }, { S_ROAR, 503, 42, 67, 104 }, { S_ROAR, 302, 72, 114, 0 }, { S_GRIT, 415, 60, 95, 0 } };
#define BANG_STEP 425
#define GEAR_STEP 692
#define SQUEAL_STEP 755
/* how loud a rival is, for each half metre away; how the turbo's sneeze dies away, each step */
static const u8 rival_loud[200] = { 190, 187, 182, 176, 169, 163, 156, 150, 144, 138, 132, 127, 121, 116, 112, 107, 103, 99, 95, 91,
    88, 85, 82, 79, 76, 74, 71, 69, 67, 64, 62, 60, 59, 57, 55, 54, 52, 51, 49, 48,
    47, 46, 44, 43, 42, 41, 40, 39, 38, 38, 37, 36, 35, 34, 34, 33, 32, 32, 31, 30,
    30, 29, 29, 28, 28, 27, 27, 26, 26, 25, 25, 24, 24, 23, 23, 23, 22, 22, 22, 21,
    21, 21, 20, 20, 20, 19, 19, 19, 19, 18, 18, 18, 18, 17, 17, 17, 17, 16, 16, 16,
    16, 16, 15, 15, 15, 15, 15, 14, 14, 14, 14, 14, 14, 13, 13, 13, 13, 13, 13, 13,
    12, 12, 12, 12, 12, 12, 12, 12, 11, 11, 11, 11, 11, 11, 11, 11, 11, 10, 10, 10,
    10, 10, 10, 10, 10, 10, 10, 10, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9,
    9, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 6, 6, 6, 6 };
static const u8 sneeze[32] = { 134, 120, 107, 96, 86, 77, 69, 62, 55, 49, 44, 40, 35, 32, 28, 25, 23, 20, 18, 16, 15, 13, 12, 10, 9, 8, 7, 7, 6, 5, 5, 4 };
