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
static double way_now(void) { return atan2(vx, vz) * 180 / M_PI; }
static double total(void) { return hypot(vx, vz) / 16; }
static double diff(double a) { return a - 360 * floor((a + 180) / 360); }

static void speed_up(double kmh) { start(0); for (int i = 0; KMH(speed) < kmh && i < 1500; i++) step(P_B); }

/* up to speed in a straight line, then a second and a half of full right with the given pedals */
static void corner(double kmh, u16 pedals, const char *name) {
    speed_up(kmh);
    double turned = 0, nose_at = 0, w = way_now(), h = heading;
    printf("  %3.0f km/h %-6s", kmh, name);
    for (int i = 1; i <= 75; i++) {
        step(P_RIGHT | pedals);
        turned += diff(way_now() - w); w = way_now(); nose_at += (s16)(heading - (u16)h) * 360. / 65536; h = heading;
        if (i % 25 == 0) printf(" | %3.0f travel %3.0f nose %3.0f", KMH(total()), turned, nose_at);
    }
    printf("\n");
}
/* turn in until the nose has come round 'to' degrees, let go of the steering and drive out */
static void bend(double kmh, double to, int lift) {
    speed_up(kmh);
    double low = 999, x0 = px / 4096., z0 = pz / 4096., nose_at = 0, slip = 0; u16 h = heading; int i, out = 0;
    for (i = 1; i < 400; i++) {
        int in = nose_at < to;
        step(in ? P_RIGHT | (lift ? P_A : P_B) : P_B);
        nose_at += (s16)(heading - h) * 360. / 65536; h = heading;
        double sl = fabs(diff(heading * 360. / 65536 - way_now()));
        if (KMH(total()) < low) low = KMH(total());
        if (sl > slip) slip = sl;
        if (!in && sl < 5) { out = i; break; }
    }
    printf("  in at %3.0f %s, let go at %2.0f: nose ends at %3.0f, slides up to %2.0f degrees, slowest %3.0f, gripping again after %.1fs at %3.0f km/h, %2.0fm on and %2.0fm across\n",
           kmh, lift ? "braking" : "flat out", to, nose_at, slip, low, out / 50., KMH(total()), pz / 4096. - z0, px / 4096. - x0);
}
int main(int n_args, char **arg) {      /* 0 the car on its own, 1 the autopilot's races, 2 being put back on the road */
    int part = n_args > 1 ? atoi(arg[1]) : 0, bad = 0;
    open_field = part == 0;
    if (part == 0) {
        int i, j; start(0); for (i = 0; KMH(speed) < 100 && i < 2000; i++) step(P_B);
        for (j = i; j < 1500; j++) step(P_B);
        printf("0-100 in %.1fs, top %.0f km/h", i / 50., KMH(speed));
        for (i = 0; speed > 40 && i < 1500; i++) step(P_A);
        printf(", top to nothing in %.1fs\nfull right for 0.5, 1, 1.5s: km/h, degrees the travel and the nose have turned\n", i / 50.);
        for (int v = 10; v <= 150; v += v < 30 ? 20 : v < 60 ? 30 : 30) { corner(v, P_B, "power"); corner(v, 0, "coast"); corner(v, P_A, "brake"); }
        printf("a bend, driven out on the power\n");
        for (int v = 60; v <= 150; v += 30) for (int b = 0; b < 2; b++) bend(v, 75, b);
    }
    if (part == 2) {                    /* drive off every course at speed, both sides, and watch it being put back */
        for (u16 k = 0; k < sizeof courses / sizeof *courses; k++) for (int side = 0; side < 2; side++) {
            start(k << 4); int back = 0, seen = 0; double worst = 0, ever = 0;
            for (int n = 0; n < 3000; n++) {
                s32 x = px, z = pz; step(P_B | (n % 150 < 40 ? side ? P_RIGHT : P_LEFT : 0));
                double up = (high - floor_y) / 65536.;
                if (hypot(px - x, pz - z) > 4096 * 5) { back = 25; seen++; }
                if (back) { back--; if (up > worst) worst = up; }
                if (up > ever) ever = up;
            }
            printf("course %d %s: put back %d times, highest just after %.2fm, highest ever %.2fm%s\n", k, side ? "right" : "left", seen, worst, ever, worst > .1 ? "  POPS UP" : "");
            if (worst > .1) bad = 1;
        }
    }
    /* the autopilot on every course */
    for (u16 k = 0; part == 1 && k < sizeof courses / sizeof *courses; k++) {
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
