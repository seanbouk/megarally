/* Runs the car's real handling code (step() in disc/game/sub.c) on the PC and prints what it does.
   Usage, in WSL: bash tools/drive_test.sh */
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#define OPEN_FIELD                 /* lets us switch off the course's edges */
#define HAS_AIR
#define main sub_main
#include "../disc/game/sub.c"
#undef main
__asm__(".globl __player\n__player:\n.globl __player_end\n__player_end:\n");
void chip_done(void) {} void chip_kick(void) {} void clear_buf(void *e, u16 k) { (void)e; (void)k; }
void trace_curve(void *t, s32 *p, u16 n) { (void)t; (void)p; (void)n; }
void trace_lines(void *t, s32 *p, u16 n) { (void)t; (void)p; (void)n; }
void tilt_column(s16 *d, const s16 *s, s16 o) { (void)d; (void)s; (void)o; }
void half_lines(s16 *a, s16 *b, const s16 *c, const s16 *d, s16 e) { (void)a; (void)b; (void)c; (void)d; (void)e; }
void copy_vs(s16 *d, const s16 *s) { (void)d; (void)s; } void copy_hs(s16 *d, const s16 *s) { (void)d; (void)s; }
void split(s16 *a, s16 *b, const s16 *c) { (void)a; (void)b; (void)c; }
void fill_lines(Lines *p) { (void)p; } void road_loop(Road *r) { (void)r; }

#define KMH(u) ((u) * 50 * 3.6 / 4096)
static double way(void) { return atan2(vx, vz) * 180 / M_PI; }
static double total(void) { return hypot(vx, vz) / 16; }
static double diff(double a) { return a - 360 * floor((a + 180) / 360); }

/* up to speed in a straight line, then a second and a half of full right with the given pedals */
static void corner(int c, double kmh, u16 pedals, const char *name) {
    start(c); for (int i = 0; KMH(speed) < kmh; i++) { if (i > 1500) { printf("  %3.0f km/h: never gets there\n", kmh); return; } step(P_B); }
    double turned = 0, nose = 0, w = way(), h = heading;
    printf("  %3.0f km/h %-6s", kmh, name);
    for (int i = 1; i <= 75; i++) {        /* (it still thinks it's somewhere near the course: no matter) */
        step(P_RIGHT | pedals);
        turned += diff(way() - w); w = way(); nose += (s16)(heading - (u16)h) * 360. / 65536; h = heading;
        if (i % 25 == 0) printf(" | %3.0f travel %3.0f nose %3.0f", KMH(total()), turned, nose);
    }
    printf("\n");
}
int main(int n_args, char **arg) {      /* a car (0-2), or 3 for the autopilot's races */
    int part = n_args > 1 ? atoi(arg[1]) : 0;
    open_field = part < 3;
    for (int c = part; c == part && c < 3; c++) {
        start(c); int i; for (i = 0; KMH(speed) < 100 && i < 2000; i++) step(P_B);
        int j = i; for (; j < 1500; j++) step(P_B);
        printf("car %d: 0-100 in %.1fs, top %.0f km/h", c, i / 50., KMH(speed));
        for (i = 0; speed > 40 && i < 1500; i++) step(P_A);
        printf(", top to nothing in %.1fs\n  full right for 0.5, 1, 1.5s: km/h, degrees the travel and the nose have turned\n", i / 50.);
        for (int v = 60; v <= 150; v += 30) { corner(c, v, P_B, "power"); corner(c, v, 0, "coast"); corner(c, v, P_A, "brake"); }
    }
    /* the autopilot on every course */
    for (u16 k = 0; part == 3 && k < sizeof courses / sizeof *courses; k++) {
        start(k << 4); lap_started = 0; robot = 1; int n = 0, off = 0, far = 0, air = 0, top = 0, hops = 0, was = 0;
        for (; !finished && n < 20000; n++) {
            step(0); int l = lat < 0 ? -lat : lat; if (l > 560) off++; if (l > far) far = l;
#ifdef HAS_AIR
            int h = (high - floor_y) >> 9; if (flying) air++; if (flying && !was) hops++; was = flying; if (h > top) top = h;
#endif
        }
        robot = 0;
        printf("course %d: %s %.1fs, best lap %.1f, off the road %.1fs, furthest %.1fm, %d jumps, %.1fs in the air, highest %.2fm\n", k,
               finished ? "race" : "DID NOT FINISH", race / 50., best / 50., off / 50., far / 128., hops, air / 50., top / 128.);
    }
}
