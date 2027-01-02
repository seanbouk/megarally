/* Runs the car's real handling code (step() in disc/game/sub.c) on the PC and prints what it does.
   Usage, in WSL: bash tools/drive_test.sh */
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#define OPEN_FIELD                 /* lets us switch off the course's edges */
#define HAS_AIR
static int force = -1, daring = 100;           /* the surface, or -1 for the course's own; how fast the autopilot goes, % */
#define FORCE force
#define DARING daring
#define main sub_main
#include "../disc/game/sub.c"
#undef main
__asm__(".globl __player\n__player:\n.globl __player_end\n__player_end:\n");
const u8 sound_data[1];
void chip_done(void) {} u16 rev(const Engine *e, u16 n, void *v) { (void)e; (void)n; (void)v; return 0; } void put_voices(const void *v, u16 a, u16 b) { (void)v; (void)a; (void)b; } void chip_kick(void) {} void clear_buf(void *e, u16 k) { (void)e; (void)k; }
void trace_curve(void *t, s32 *p, u16 n) { (void)t; (void)p; (void)n; }
void trace_lines(void *t, s32 *p, u16 n) { (void)t; (void)p; (void)n; }
void trace_wall(void *t, s32 *p, u16 n) { (void)t; (void)p; (void)n; }
void trace_top(void *t, s32 *p, u16 n) { (void)t; (void)p; (void)n; }
void tilt_column(s16 *d, const s16 *s, s16 o) { (void)d; (void)s; (void)o; }
void half_lines(s16 *a, s16 *b, const s16 *c, const s16 *d, s16 e) { (void)a; (void)b; (void)c; (void)d; (void)e; }
void copy_vs(s16 *d, const s16 *s) { (void)d; (void)s; } void copy_hs(s16 *d, const s16 *s) { (void)d; (void)s; }
void split(s16 *a, s16 *b, const s16 *c) { (void)a; (void)b; (void)c; }
s32 bram(u16 what, const void *a0, const void *a1) { (void)what; (void)a0; (void)a1; return -1; } u16 bram_d1;
void both_planes(s16 *d, const s16 *a, const s16 *b) { (void)d; (void)a; (void)b; }
void fill_lines(Lines *p) { (void)p; } void road_loop(Road *r) { (void)r; } void road_loop_roofed(Road *r) { (void)r; }

#define KMH(u) ((u) * 50 * 3.6 / 4096)
static double way_now(void) { return atan2(vx, vz) * 180 / M_PI; }
static double total(void) { return hypot(vx, vz) / 16; }
static double diff(double a) { return a - 360 * floor((a + 180) / 360); }

static void speed_up(double kmh) { start(0); for (int i = 0; KMH(speed) < kmh && i < 1500; i++) step(P_B); }

static void corner_from(const char *name, u16 pedals) {          /* a second and a half of full right from here */
    double turned = 0, nose_at = 0, w = way_now(), h = heading;
    for (int i = 1; i <= 75; i++) { step(P_RIGHT | pedals); turned += diff(way_now() - w); w = way_now(); nose_at += (s16)(heading - (u16)h) * 360. / 65536; h = heading; }
    printf("  full right 1.5s, %-5s: %3.0f km/h, travel %3.0f nose %3.0f\n", name, KMH(total()), turned, nose_at);
}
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
int main(int n_args, char **arg) {      /* 0 the car on its own, 1 the autopilot's races, 2 being put back on the road, 3 stopping, grass and the air, 4 rolling over, 5 racing the rivals, 6 comparing the cars, 7 the surfaces, 8 the trees, 9 boxes and tyres */
    int part = n_args > 1 ? atoi(arg[1]) : 0, bad = 0;
    if (part != 9) val[T_BITS] = 0;                                            /* nothing in the way */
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
    if (part == 3) {
        /* let go of everything all over the hilly courses: it has to stop, and stay stopped */
        for (int k = 1; k < 5; k += 3) {
            int stops = 0, moved = 0, longest = 0; double steep = 0;
            start(k << 4);
            for (int n = 0; n < 60; n++) {
                val[T_AUTO] = 1; for (int i = 0; i < 90; i++) step(0);
                val[T_AUTO] = 0; int i; for (i = 0; i < 1500 && (vx || vz); i++) { step(0); }
                if (i > longest) longest = i;
                if (i < 1500) stops++;
                s32 x = px, z = pz; for (int j = 0; j < 150; j++) step(0);
                if (px != x || pz != z) { moved++; bad++; }
                if (abs(nose) > steep) steep = abs(nose);
            }
            printf("course %d: let go 60 times, stopped %d, moved again %d, longest %.1fs, steepest nose %.0f\n", k, stops, moved, longest / 50., steep);
            if (stops < 60 || longest > 400) bad++;
        }
        for (int grass = 0; grass < 4; grass++) {
            open_field = 1 + grass * 2; printf("%s\n", grass == 0 ? "road" : grass == 1 ? "left wheels on grass" : grass == 2 ? "right wheels on grass" : "all on grass");
            start(0); for (int i = 0; i < 1500; i++) step(P_B); printf("  top %.0f km/h", KMH(speed));
            open_field = 1; speed_up(120); open_field = 1 + grass * 2; for (int i = 0; i < 100; i++) step(0); printf(", 120 coasting 2s to %.0f, pulled round %.0f degrees\n", KMH(total()), diff(heading * 360. / 65536));
            open_field = 1; speed_up(100); open_field = 1 + grass * 2; corner_from("power", P_B); open_field = 1; speed_up(100); open_field = 1 + grass * 2; corner_from("hand", P_C);
        }
        open_field = 1; speed_up(120); int was = nose; high += 65536 * 3; floor_y = high - 65536 * 3; flying = 1; printf("dropped from 3m: nose");
        for (int i = 0; i < 60 && flying; i++) { step(0); if (i % 8 == 7) printf(" %d", nose - was); } printf("\n");
        return bad;
    }
    if (part == 6) {
        static const char *who_is[NCARS] = { "037", "S1", "METRO", "R5 TURBO", "RS2000", "M3", "190E", "CELICA", "SAAB 99" };
        for (int c = 0; c < NCARS; c++) {
            /* flat out in a straight line, on an open flat field */
            int t100 = 0, n; open_field = 1; double top;
            start(c); for (n = 1; n < 1500; n++) { step(P_B); if (!t100 && KMH(total()) >= 100) t100 = n; } top = KMH(total());
            /* full lock from 80, power on and then lifting off: the most it points away from its travel, and how far round it gets in 1.5s */
            double slip[2], round[2], left[2];
            for (int lift = 0; lift < 2; lift++) {
                start(c); for (n = 0; n < 1500 && KMH(total()) < 80; n++) step(P_B);
                double most = 0, turned = 0; for (n = 0; n < 75; n++) { u16 h = heading; step((lift ? 0 : P_B) | P_RIGHT); turned += (s16)(heading - h) * 360. / 65536; double e = fabs(diff(heading * 360. / 65536 - way_now())); if (e > most) most = e; }
                slip[lift] = most; round[lift] = turned; left[lift] = KMH(total());
            }
            open_field = 0;
            double t[5]; int off = 0, rolls = 0;
            for (int k = 0; k < 5; k++) { start(k << 4 | c); lap_started = 0; robot = 1; for (n = 0; !finished && n < 20000; n++) { int r = rolling; step(0); if (rolling && !r) rolls++; off += abs(lat) > edge; } t[k] = finished ? race / 50. : -1; robot = 0; }
            printf("%-9s 0-100 %.1fs, top %3.0f | on power: turns %3.0f, slides %2.0f, %3.0f km/h | lifting: turns %3.0f, slides %2.0f, %3.0f | autopilot %.1f %.1f %.1f %.1f %.1f, off %.0fs, rolls %d\n",
                who_is[c], t100 / 50., top, round[0], slip[0], left[0], round[1], slip[1], left[1], t[0], t[1], t[2], t[3], t[4], off / 50., rolls);
        }
        return 0;
    }
    if (part == 7) {
        /* every car on each surface: slides and stopping on an open field, then the best lap the autopilot can do at any daring */
        static const char *who_is[NCARS] = { "037", "S1", "METRO", "R5 TURBO", "RS2000", "M3", "190E", "CELICA", "SAAB 99" }, *what[3] = { "gravel", "tarmac", "snow" };
        int from = n_args > 2 ? atoi(arg[2]) : 0, to = n_args > 2 ? from : NCARS - 1;
        for (int c = from; c <= to; c++) for (force = 0; force < 3; force++) {
            static double took[3]; if (!force) took[0] = took[1] = took[2] = 0; int n, t100 = 0; open_field = 1; daring = 100;
            start(c); for (n = 1; n < 1500; n++) { step(P_B); if (!t100 && KMH(total()) >= 100) t100 = n; } double top = KMH(total());
            start(c); for (n = 0; n < 1500 && KMH(total()) < 80; n++) step(P_B);
            double most = 0, z = way_now(), back = 0; u16 h = heading;
            for (n = 0; n < 75; n++) { step(P_B | P_RIGHT); double e = fabs(diff(heading * 360. / 65536 - way_now())); if (e > most) most = e; }
            double went = diff(way_now() - z), nose_at = (s16)(heading - h) * 360. / 65536;
            for (n = 0; n < 250 && fabs(diff(heading * 360. / 65536 - way_now())) > 5; n++) step(P_B); back = n / 50.;
            start(c); for (n = 0; n < 1500 && KMH(total()) < 100; n++) step(P_B); for (n = 0; n < 500 && speed > 40; n++) step(P_A); double stop_t = n / 50.;
            open_field = 0; printf("%-9s %-6s 0-100 %4.1fs top %3.0f, stops %.1fs | full right 1.5s from 80: nose %4.0f travel %4.0f slides %2.0f, straight %.1fs after |", who_is[c], what[force], t100 / 50., top, stop_t, nose_at, went, most, back);
            for (int k = 0; k < 4; k += 3) {
                double quick = 999; int at = 0, wide_t = 0;
                for (daring = 60; daring <= 340; daring += 10) {
                    start(k << 4 | c); lap_started = 0; robot = 1; int off = 0; for (n = 0; !finished && n < 12000; n++) { step(0); off += abs(lat) > edge; }
                    if (finished && off < 100 && race / 50. < quick) { quick = race / 50.; at = daring; wide_t = off; }
                }
                robot = 0; printf(" course %d best %.1fs at %d%%", k, quick, at); took[force] += quick;
            }
            printf(" | rivals %.0f\n", 32 * took[0] / took[force]);
        }
        return 0;
    }
    if (part == 9) {                    /* into everything beside the road, from all round, at every speed, with the pedal down */
        for (u16 k = 0; k < sizeof courses / sizeof *courses; k++) if (beside[k].solids) for (int soft = 0; soft < 2; soft++) {
            int runs = 0, spins = 0, stuck = 0, met = 0, inside = 0, again = 0; double before = 0, after = 0, deepest = 0;
            for (int i = 0; i < beside[k].solids; i++) for (int deg = 0; deg < 360; deg += 15) for (int go = 600; go <= 2800; go += 550) {
                const Solid *o = &beside[k].solid[i]; if (o->soft != soft) continue;
                start(k << 4); seg = o->seg; const Seg *g = &co->seg[seg];
                heading = yaw = g->head + deg * 182; double a = heading * M_PI / 32768;
                px = (s32)((o->x / 128. - sin(a) * 9) * 4096); pz = (s32)((o->z / 128. - cos(a) * 9) * 4096); lat = 0;
                high = floor_y = floor_was = (s32)seg_y(g) << 9; vx = muls(sn(heading), go) >> 10; vz = muls(cs(heading), go) >> 10; speed = go; runs++;
                int hit = 0, spun = 0, in = 0; double v0 = 0;
                for (int n = 0; n < 200; n++) {
                    int was = spinning, s1 = splash; double v = KMH(total()); step(P_B);
                    if (spinning > was) { spun++; }
                    if (!hit && (splash > s1 || KMH(total()) < v - 3)) { hit = 1; met++; before += v; after += KMH(total()); }
                    for (int j = 0; j < beside[k].solids; j++) {
                        const Solid *q = &beside[k].solid[j]; double b = q->head * M_PI / 32768, x = px / 4096. - q->x / 128., z = pz / 4096. - q->z / 128.;
                        double on = q->l / 128. - fabs(x * sin(b) + z * cos(b)), off = q->w / 128. - fabs(x * cos(b) - z * sin(b)), d = on < off ? on : off;
                        if (d > deepest) deepest = d;
                        if (d > .5) in++;
                    }
                }
                spins += spun; again += spun > 1; inside += in > 20; stuck += KMH(total()) < 3;
            }
            printf("course %d %s: %d runs, %d met it, %.0f km/h to %.0f, %d spins (%d more than once); our middle was at most %.2fm inside, stayed there %d times; not moving after 4 seconds %d\n",
                   k, soft ? "tyres" : "boxes", runs, met, before / (met ? met : 1), after / (met ? met : 1), spins, again, deepest, inside, stuck);
        }
        return 0;
    }
    if (part == 8) {                    /* into the trees at every angle and speed, from every piece that has them */
        for (u16 k = 0; k < sizeof courses / sizeof *courses; k++) if (courses[k].roof && courses[k].roof < WEATHER) {
            int runs = 0, spins = 0, taps = 0, deep = 0, longest = 0; double out_speed = 0, in_speed = 0, worst = 0, aside = 0;
            for (int from = 0; from < courses[k].n; from += 3) for (int dir = -1; dir < 2; dir += 2) for (int deg = 5; deg <= 90; deg += 17) for (int go = 600; go <= 2800; go += 550) {
                start(k << 4); if (co->seg[from].gap[0] == 255) continue;
                seg = from; const Seg *g = &co->seg[from]; px = g->x << 5; pz = g->z << 5; heading = yaw = g->head + dir * deg * 182;
                high = floor_y = floor_was = (s32)seg_y(g) << 9; vx = muls(sn(heading), go) >> 10; vz = muls(cs(heading), go) >> 10; speed = go; runs++;
                int spun = 0, tap = 0;
                for (int n = 0; n < 220; n++) {
                    int was = spinning, l = leaves; double v = KMH(total()); step(P_B);
                    if (spinning > was) { spun++; spins++; in_speed += v; }
                    if (was == 1 && !spinning) { out_speed += KMH(total()); double e = fabs(diff((heading - co->seg[seg].head) * 360. / 65536)); if (e > aside) aside = e; }
                    if (leaves > l && !spun) tap = 1;
                    const Seg *h = &co->seg[seg]; int r = lat > 0; if (h->gap[r] != 255) { double in = (abs(lat) - h->gap[r] * 32) / 128.; if (in > worst) worst = in; if (in > 2) deep++; }
                }
                taps += tap; if (spun > longest) longest = spun;
            }
            printf("course %d trees: %d runs, %d spins (at most %d in one run) from %.0f km/h to %.0f, facing up to %.0f degrees off, %d taps; furthest in %.2fm, steps over 2m in: %d\n", k, runs, spins, longest,
                   in_speed / (spins ? spins : 1), out_speed / (spins ? spins : 1), aside, taps, worst, deep);
            for (int c = 0; c < NCARS; c++) {
                start(k << 4 | c); lap_started = 0; robot = 1; int s1 = 0, hits = 0, n = 0;
                for (; !finished && n < 20000; n++) { int was = spinning, l = leaves; step(0); if (spinning > was) s1++; if (leaves > l) hits++; }
                printf("  autopilot in car %d: %.1fs, %d spins, %d taps\n", c, race / 50., s1, hits); robot = 0;
            }
        }
        return 0;
    }
    if (part == 5) {
        /* what each rival does over a race on its own, then the autopilot against them, then being bumped */
        for (int k = 0; k < 5; k++) {
            start(k << 4); line_up(); int end[RIVALS] = { 0 }, close = 99999; lat = 9999;
            for (int n = 1; n < 12000 && !end[0]; n++) {
                lap = 1; seg = 0; along = 0; lat = 3000; drive_rivals();
                for (int i = 0; i < RIVALS; i++) if (!end[i] && rivals[i].lap >= LAPS) end[i] = n;
                for (int i = 1; i < RIVALS; i++) { int d = its_way(&rivals[i]) - its_way(&rivals[i - 1]); if (d < close) close = d; }
            }
            printf("course %d: leader takes %.1fs, last %.1fs, closest together %.0fm\n", k, end[RIVALS - 1] / 50., end[0] / 50., close / 128.);
            for (int auto_pace = 0; auto_pace < 2; auto_pace++) {
                start(k << 4); line_up(); lap_started = 0; robot = 1; val[T_PACE] = auto_pace ? 26 : 32; set_surfaces(); int n = 0, met = 0, touched = 0; double worst = 0; Rival *was = 0; char how[400] = "";
                for (; !finished && n < 20000; n++) {
                    int p = my_place; s32 a = vx, b = vz; step(0); a = vx; b = vz; drive_rivals();
                    double h = hypot(vx - a, vz - b) / 65536 * 50 * 3.6; if (h > .5) touched++; if (h > worst) worst = h;
                    if (my_place < p && strlen(how) < 380) sprintf(how + strlen(how), " %.0f", n / 50.);
                }
                printf("  autopilot, pace %d: place %d in %.1fs, hits %d (hardest %.0f km/h), passed at%s\n", val[T_PACE], my_place, race / 50., touched, worst, how);
            }
            robot = 0; val[T_PACE] = 32;
        }
        static const char *names[] = { "up the back at 40km/h more", "its left rear, going right", "its left front, going right" };
        for (int mass = 4; mass < 8; mass += 2) for (int t = 0; t < 3; t++) {
            start(0); line_up(); cars[car][T_MASS] = mass; Rival *r = &rivals[0];
            for (int n = 0; n < 200; n++) { step(0); vx = vz = 0; seg = 0; drive_rivals(); }
            seg = r->seg; const Seg *s = &co->seg[seg]; int ahead = t == 0 ? 520 : t == 1 ? 300 : -200, off = t == 0 ? 0 : -225;
            s16 a = sn(s->head), b = cs(s->head); int l = (r->side >> 5) + off, o = (r->on >> 5) - ahead;
            px = (s->x + ((muls(b, l) + muls(a, o)) >> 14)) << 5; pz = (s->z + ((muls(b, o) - muls(a, l)) >> 14)) << 5;
            heading = yaw = s->head + (t ? 1800 : 0); int v = r->v + (t == 0 ? 910 : 100); vx = muls(sn(heading), v) >> 10; vz = muls(cs(heading), v) >> 10; speed = v;
            high = floor_y = floor_was = (s32)seg_y(s) << 9; double v0 = KMH(total()), r0 = KMH(r->v); int most = 0, side0 = r->side >> 5, far = 0; u16 h0 = heading; double me_turn = 0;
            for (int n = 0; n < 100; n++) { step(P_B); drive_rivals(); if (abs(r->skew) > abs(most)) most = r->skew; if (abs((r->side >> 5) - side0) > abs(far)) far = (r->side >> 5) - side0; if (n == 25) me_turn = (s16)(heading - h0) * 360. / 65536; if (n == 25) printf("  weight %d, %s: us %.0f to %.0f km/h, turned %.0f; it %.0f to %.0f", mass, names[t], v0, KMH(total()), me_turn, r0, KMH(r->v)); }
            printf(", turned %.0f, moved %.1fm, after 2s it points %.0f\n", most * 360. / 65536, far / 128., r->skew * 360. / 65536);
        }
        return 0;
    }
    if (part == 4) for (int c = n_args > 2 ? atoi(arg[2]) : 0, to = n_args > 2 ? c : NCARS - 1; c <= to; c++) {
        printf("car %d\n", c); 
        /* from every other piece of the hilly courses, at three speeds: turn hard one way as it takes off */
        for (int k = 1; k < 5; k += 3) for (int dir = 0; dir < 2; dir++) {
            int lands = 0, rolls = 0, shown = 0, lost = 0;
            start(k << 4 | c);
            for (int from = c & 1; from < co->n; from += 6) for (int hold = 15; hold <= 60; hold += 15) for (int go = 2400; go <= 3400; go += 500) {
                start(k << 4 | c); seg = from;
                px = co->seg[from].x << 5; pz = co->seg[from].z << 5; heading = yaw = co->seg[from].head;
                high = floor_y = (s32)seg_y(&co->seg[from]) << 9; vx = muls(sn(heading), go) >> 10; vz = muls(cs(heading), go) >> 10; speed = go;
                int left = hold, done = 0, up = 0;
                for (int i = 0; i < 90 && !done; i++) {
                    int f = flying, r = rolling; double a = diff(heading * 360. / 65536 - way_now()), v = KMH(total());
                    if (f) up++; step(P_B | (up && left-- > 0 ? dir ? P_RIGHT : P_LEFT : 0));
                    if (f && !flying && up > 15) { lands++; done = 1; }
                    if (rolling && !r) {
                        rolls++; int n = 0, at = seg; u16 h0 = heading; double l0 = lat / 128., c0 = diff((heading - co->seg[seg].head) * 360. / 65536);
                        double far = 0; while (rolling && n < 200) { far = fabs(lat / 128.); step(P_B); n++; }
                        if (!speed && !lat) { lost++; if (far < 48) { bad++; printf("  BAD: put back from %.0fm\n", far); } continue; }
                        double e = diff(heading * 360. / 65536 - way_now());
                        if (n != ROLL_STEPS || heading != h0 || fabs(e) > 2 || KMH(total()) > v || KMH(total()) < v * .75) { bad++; printf("  BAD: %d steps, %.1f degrees out, %.0f to %.0f km/h\n", n, e, v, KMH(total())); }
                        if (shown++ % 25 == 0) printf("  piece %3d, turned for %.1fs: landed %3.0f degrees sideways, %4.1fm across, facing %3.0f from the course; %3.0f km/h to %3.0f, now %3.0f from the course\n",
                            at, hold / 50., a, l0, c0, v, KMH(total()), diff((heading - co->seg[seg].head) * 360. / 65536));
                    }
                }
            }
            printf("course %d turning %s: %d landings, %d rolls, %d of them over 50m from the road and put back\n", k, dir ? "right" : "left", lands, rolls, lost);
        }
    }
    if (part == 4) return bad;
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
        start(k << 4); lap_started = 0; robot = 1; int rolls = 0, n = 0, off = 0, far = 0, air = 0, top = 0, hops = 0, was = 0;
        for (; !finished && n < 20000; n++) {
            int r = rolling; step(0); if (rolling && !r) rolls++; int l = lat < 0 ? -lat : lat; if (l > 560) off++; if (l > far) far = l;
#ifdef HAS_AIR
            int h = (high - floor_y) >> 9; if (flying) air++; if (flying && !was) hops++; was = flying; if (h > top) top = h;
#endif
        }
        robot = 0;
        printf("course %d: %s %.1fs, best lap %.1f, off the road %.1fs, furthest %.1fm, %d jumps, %.1fs in the air, highest %.2fm, %d rolls\n", k,
               finished ? "race" : "DID NOT FINISH", race / 50., best / 50., off / 50., far / 128., hops, air / 50., top / 128., rolls);
    }
}
