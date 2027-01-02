/* Sub CPU: moves the car and builds the frame's scroll tables in Word RAM.
   Distances: 1/128 m for the course and camera, 1/4096 m for the car. Angles: 65536 = full turn.
   Heading 0 is +z, positive turns right. Road rows: see tools/gen_game.py. */
#include "shared.h"

typedef struct { s32 x, z; s16 y, head; s8 bank; u8 side, gap[2]; } Seg;     /* one 4m piece of centreline; gap: to the canopy's edge, left and right, 1/4 m */
typedef struct { const Seg *seg; u16 n; u8 surf[2], roof, ramp; } Course;      /* surf: what each of its looks is: GRAVEL...; roof: 0, or which canopy it has: 1... */
enum { GRAVEL, TARMAC, SNOW };
/* beside the road: see props.h. seg: the piece it's by. All in the order we come to them */
typedef struct { u16 seg; s32 x, z; s16 head; u16 kind; } Prop;
typedef struct { u16 seg; s32 x, z; s16 dx, dz; u16 n; } Tyres;                               /* a row of n stacks: the first, and how far to the next */
typedef struct { u16 seg; s32 x, z; s16 head, l, w; u16 soft; } Solid;                        /* half its length and width; soft: tyres */
typedef struct { const Prop *prop; const Tyres *tyres; const Solid *solid; u16 props, rows, solids; } Beside;
#include "tyres.h"
#include "beam.h"
typedef struct { s16 row, tall, most, stem; } Strip;                 /* the canopy's picture, for each 4 pixels of gap (most: lines to stretch it over; stem: the row to repeat below that): see roof.h */
#include "strips.h"
#include "courses.h"

#define FR        ((Frame *)0x080000)
#define MEMMODE   (*(volatile u8 *)0xFF8003)
#define COMCMD    ((volatile u16 *)0xFF8010)
#define STOPWATCH (*(volatile u16 *)0xFF800C)
#define STEP      (*(volatile u16 *)0xFF8022)     /* how far starting up has got: the main CPU says if we stop */

#define FOCAL     256
#define CAM_BACK  16          /* metres behind the car */
#define HORIZON   56          /* screen line of a level horizon */
#define SEGLEN    512         /* 4m in 1/128 m */

/* GCC calls this for structure copies; everything here is a whole number of words */
void *memcpy(void *d, const void *s, unsigned long n) {
    u16 *a = d; const u16 *b = s;
    for (n >>= 1; n; n--) *a++ = *b++;
    return d;
}

static inline s16 sn(u16 a) { return sintab[a >> 6]; }
static inline s16 cs(u16 a) { return sintab[(u16)(a + 16384) >> 6]; }

#include "paper.h"

static const Course *co;
/* one player's car and camera; two-player mode swaps these with the other player's (swap()) */
#define ME __attribute__((section(".player")))
static ME u16 car, seg, lap_started, robot;       /* robot: the autopilot drives */
static ME s32 px, pz;            /* car, 1/4096 m */
static ME s32 vx, vz;            /* velocity, 1/65536 m per step */
static ME u16 heading, yaw, spin;      /* car heading, camera yaw, wheels */
static ME s16 turning;           /* how fast the body is turning, per step */
static ME s16 steer, lat, along;        /* smoothed steering; distance from the centreline and along this piece, 1/128 m */
static ME s16 speed;             /* forward, 1/4096 m per step */
static ME s16 cam_y, ground, slope, tip, bank_now;      /* slope: smoothed; tip: right here */
static ME s32 floor_was;         /* floor_y a step ago */
static ME s32 high, floor_y, climb;     /* the car's height and the ground's, 1/65536 m; its speed upwards, per step */
static ME s16 nose, dive, dive_v, hang, hang_v;        /* uphill angle (as tip); body's own pitch on its springs; wheels below the body, 1/256 m */
static ME u16 flying, tipping;        /* tipping: how fast the nose is dropping, 1/16 */
static ME u16 rolling, roll_way;      /* steps left of rolling over; the way it's travelling meanwhile */
static ME u16 rolled;                  /* it has rolled, and hasn't been near the road since */
static ME s16 roll_by, roll_sp;       /* how much it turns over each step, right side down; its speed, 1/4096 m per step */
static ME u16 spinning;                /* steps left of a flat spin */
static ME s32 to_turn;                 /* how much further it goes round, right positive */
static ME s16 boost;             /* how far the turbo has come up, of 256 */
static ME u16 lap, race, laptime, last, best, finished;
static ME u16 rounds, crossing;       /* times round the course, from its first piece; about to cross the line */
static u16 waiting;                    /* steps till GO: nobody moves */
#define LINE 1                         /* the piece of the course the line is at the start of. The race starts one piece before it */
#define COUNT 45                       /* steps for each number */
#ifdef OPEN_FIELD
static u16 open_field;
#else
#define open_field 0
#endif
static u16 who, split_on, show;                  /* whose car the above is */
static u16 tun = T_TURN;
/* The car: a particle with a rudder. These are the numbers that make it feel as it does (settings while
   driving, so they can be tried live). The first lot are each car's own; the rest are the same for all.
   TURN  how much it turns for each metre travelled: 12 is a 14m radius
   BODY  how quickly the body follows the wheels, 1/64 of the difference a step (inertia)
   GRIP  how quickly its travel comes round to where it points on gravel, 1/256 of the difference a step
   TARM  the same on tarmac
   SNOW  and on snow or mud
   PULL  how much of its push gets to the ground on snow, in sixteenths: four-wheel drive gets nearly all
   KEEP  how much of the speed it was sliding with is carried round, in eighths; the rest is lost
   PUSH  the engine, 10/65536 m per step per step (26 = 1g)
   GRAV  gravity, the same (26 is real)
   NOSE  how front-heavy it is: how quickly the nose drops in the air
   WIDE  the road, in metres
   LAG   how long the turbo takes to come up, in tenths of a second; 0: no turbo. It starts with half its push
   GAS   what the throttle does to its turning, in sixteenths from 8: above, power swings the tail out (rear drive);
         below, it runs wide (front drive)
   LIFT  the same for lifting off: above 8 it tucks in or swings round
   ROLL  how fast it must be going sideways to roll when it lands hard, in 5km/h; 0: never
   PACE  how fast the rivals go, in 32nds
   MASS  our weight when we touch one, in eighths of both cars' together: 4 is the same, more is heavier
   KNOK  how much a knock turns a rival
   ROOF  how high the canopy is, in quarter metres
   GAP   how wide the gap in it is, in eighths of what the course says
   SPIN  how fast it must hit the trees sideways to spin, in half metres a second; 0: never
   FALL  1 snow, 2 rain. This and the next two only work on TARMAC, CHANGING and SNOW, which each start with their own
   FOG   how thick it is
   RUSH  how fast the snow or rain comes at us as we speed up
   BITS  what's beside the road, where there is anything: 1 boxes and boards, 2 tyres, 3 both */
#define OWN(t) (OWNED >> (t) & 1)       /* is this setting each car's own? */
#define OWNED (1UL << T_TURN | 1UL << T_BODY | 1UL << T_GRIP | 1UL << T_KEEP | 1UL << T_PUSH | 1UL << T_NOSE | 1UL << T_ROLL | 1UL << T_LAG | 1UL << T_GAS | 1UL << T_LIFT | 1UL << T_TARM | 1UL << T_SNOW | 1UL << T_PULL | 1UL << T_MASS)
static u16 cars[NCARS][T_COUNT] = {
#define CAR(turn, body, grip, keep, push, nose, roll, lag, gas, lift, mass, tarm, snow, pull) { turn, body, grip, keep, push, 0, nose, 0, 0, 0, 0, 0, roll, lag, gas, lift, tarm, snow, pull, 0, mass, 0, 0, 0 }
    /*   TURN BODY GRIP KEEP PUSH NOSE ROLL LAG GAS LIFT MASS TARM SNOW PULL */
    CAR( 14,  12,  13,   4,  33,   1,  14,   0, 10,  13,   3,  27,   9,  12 ),  /* 037: sharp, steered on the throttle, spins if you lift off in a slide */
    CAR( 13,  13,  17,   4,  38,   5,  12,  12,  7,  11,   4,  22,  12,  15 ),  /* S1: a big shove when the turbo wakes up; nervous */
    CAR( 15,  16,  19,   4,  34,   1,   9,   0,  8,  10,   3,  27,  13,  15 ),  /* METRO: changes direction fastest; tall, so it rolls easily */
    CAR( 15,  14,  13,   3,  31,   1,  10,  10, 11,  11,   3,  25,  11,  12 ),  /* R5 TURBO: a go-kart with lag; lively at both ends of the pedal */
    CAR( 13,   9,  10,   5,  28,   3,  12,   0, 12,   8,   3,  22,   9,  12 ),  /* RS2000: not much power, long easy slides */
    CAR( 12,  12,  14,   4,  31,   2,  15,   0, 11,   9,   4,  38,   9,  12 ),  /* M3: tidy and precise */
    CAR( 10,   6,  11,   5,  31,   3,  17,   0, 10,   8,   5,  28,   8,  12 ),  /* 190E: long and lazy; needs setting up early */
    CAR( 12,   9,  16,   3,  32,   3,  14,   3,  8,   8,   5,  22,  12,  15 ),  /* CELICA: the forgiving one: nearly the car Sean first liked */
    CAR( 12,   8,  16,   3,  30,   5,  13,   9,  4,  13,   5,  23,  11,  14 ),  /* SAAB 99: front drive: power runs wide, lifting tucks it in */
};
/* how fast the rivals go against each car on each surface, in 32nds, so any car can win anywhere. From the best races
   the autopilot can do: tools/drive_test.sh 7 */
static const u8 rival_pace[NCARS][3] = {                         /* tarmac only part of the way: it never lifts off, and we do */
    { 32, 36, 26 }, { 32, 34, 28 }, { 32, 33, 29 }, { 32, 35, 28 }, { 32, 37, 29 }, { 32, 35, 25 }, { 32, 37, 27 }, { 32, 34, 29 }, { 32, 33, 28 }
};
static u16 *my = cars[0];        /* the settings of the car being moved, and its body */
static const Model *body = models;
static void this_car(void) { my = cars[car]; body = &models[car]; }
/*                                 TURN BODY GRIP KEEP PUSH GRAV NOSE WIDE CAM HILL TILT SIDE ROLL LAG GAS LIFT TARM SNOW PULL PACE MASS KNOK ROOF GAP SPIN FALL FOG RUSH BITS CARS AUTO */
static u16 val[T_COUNT] =          {  0,   0,   0,   0,   0,  30,   0,  10,  12,   4,   5,   0,   0,  0,  0,   0,   0,   0,   0,  32,   0,   4,  11,   8,   4,   0,   0,   8,   3,   2,   0 };
static const u16 valmax[T_COUNT] = { 30,  40,  60,   8,  60,  60,  12,  13,  18,   8,  16,   2,  30, 40, 16,  16,  60,  60,  16,  48,   7,   8,  20,  20,  20,   2,  10,  30,   3,   2,   1 };
static const u16 valmin[T_COUNT] = {  2,   1,   2,   0,   5,   5,   0,   6,   7,   0,   0,   0,   0,  0,  0,   0,   2,   2,   4,  16,   1,   0,   0,   2,   0,   0,   0,   0,   0,   1,   0 };
static __attribute__((noinline)) u16 *tuning(u16 t) { return OWN(t) ? &cars[car][t] : &val[t]; }
static u16 next_car(u16 c) { return c == NCARS - 1 ? 0 : c + 1; }

/* direction of (x, z): 0 is +z, positive to the right */
static u16 direction(s16 x, s16 z) {
    u16 ax = x < 0 ? -x : x, az = z < 0 ? -z : z, a;
    if (!(ax | az)) return 0;
    a = ax <= az ? atantab[divu((u32)ax << 8, az)] : 16384 - atantab[divu((u32)az << 8, ax)];
    if (z < 0) a = 32768 - a;
    return x < 0 ? -a : a;
}

static s16 height[512];
static s16 seg_y(const Seg *s) { return height[s - co->seg]; }
static void set_heights(void) { for (u16 i = 0; i < co->n; i++) height[i] = muls(co->seg[i].y, val[T_HILL]) >> 2; }

/* the road's width goes in through the table that widens it for its angle */
static u16 wide[257];
static s16 edge;                 /* how far from the middle the grass starts, 1/128 m */
static void set_width(void) {
    for (u16 i = 0; i < 257; i++) { u32 w = mulu(sectab[i], val[T_WIDE]) >> 3; wide[i] = w > 65535 ? 65535 : w; }
    edge = mulu(val[T_WIDE], 70);                                /* its painted edge counts as road */
}

static void clear_puffs(void);
static void set_surfaces(void);
static const Beside *by_road;    /* what's beside this course, or 0 */
static u8 first_of[3][64];       /* for each 8 pieces of the course: the first prop, row of tyres and solid thing from there on */
#define FIRST_OF(what) first_of[what][seg < 4 ? 0 : (seg - 4) >> 3]
static void find_firsts(void) {
    u16 a = 0, b = 0, c = 0;
    for (u16 i = 0; i < 64; i++) {
        while (a < by_road->props && by_road->prop[a].seg < i * 8) a++;
        while (b < by_road->rows && by_road->tyres[b].seg < i * 8) b++;
        while (c < by_road->solids && by_road->solid[c].seg < i * 8) c++;
        first_of[0][i] = a; first_of[1][i] = b; first_of[2][i] = c;
    }
}
static u8 fogged;                /* this course has weather */
static void set_weather(void);
static u16 mist(u16 scale);
#define CANOPY (co->roof && co->roof < WEATHER)
static s16 lit_to;               /* night: the line below the lowest that the headlights lit */
static __attribute__((noinline)) void start(u16 cmd) {
    lit_to = VIEW_END;
    co = &courses[(cmd >> 4) & 15]; car = cmd & 15; this_car(); boost = 0;
    const Seg *s = co->seg;
    fogged = FOGGY(co->roof) && !(cmd & (CMD_SPLIT | CMD_SHOW));
    if (FOGGY(co->roof)) { val[T_FALL] = weathers[(cmd >> 4) & 15][0]; val[T_FOG] = weathers[(cmd >> 4) & 15][1]; }
    set_weather();
    by_road = cmd & (CMD_SPLIT | CMD_SHOW) || !beside[(cmd >> 4) & 15].solids ? 0 : &beside[(cmd >> 4) & 15];
    if (by_road) find_firsts();
    set_heights(); set_width(); set_surfaces(); clear_puffs();
    seg = 0; px = s->x << 5; pz = s->z << 5;
    vx = vz = 0; heading = yaw = s->head; turning = steer = lat = speed = along = tip = 0; spin = 0;
    cam_y = ground = seg_y(s); slope = 0; bank_now = 0;
    high = floor_y = floor_was = (s32)ground << 9; climb = 0; nose = dive = dive_v = hang = hang_v = 0; flying = rolling = rolled = spinning = 0;
    lap = 1; race = laptime = last = best = finished = rounds = crossing = 0;
}

#define VIEW_LIMIT 6372        /* 35 degrees */

/* hold an angle inside the view limit; facing backwards it eases to 0, so there's no jump at 180 */
static s16 limit(s16 a) {
    s16 b = a < 0 ? (a == -32768 ? 32767 : -a) : a;
    if (b > 16384) { b = (32767 - b) >> 1; if (b > VIEW_LIMIT) b = VIEW_LIMIT; }
    else if (b > VIEW_LIMIT) b = VIEW_LIMIT;
    return a < 0 ? -b : b;
}

/* What the road's made of. slide: how fast the grip goes in a big slide, as a shift (4: by half at 62km/h sideways);
   brake: 1/65536 m per step per step (260 is 10 m/s2); hand: the handbrake, the same; dare: how fast the autopilot goes, in eighths */
typedef struct { u16 grip, slide, brake, hand, dare, is, dust; } Surface;       /* dust: how much it throws up, of 16: the looser the more, and grass is 16 */
static const Surface surfaces[3] = {
    { T_GRIP, 4, 260,  80, 8, GRAVEL, 7 },            /* gravel */
    { T_TARM, 5, 330, 110, 8, TARMAC, 1 },            /* tarmac */
    { T_SNOW, 4, 150,  50, 6, SNOW, 11 },            /* snow or mud */
};
/* worked out once, as BANKS and MIX have no time to spare: for each of the course's looks, what it is and the rivals' pace on it */
static const Surface *looks[2];
static u16 pace_on[2];
static void set_surfaces(void) {
    for (u16 i = 0; i < 2; i++) {
        u16 is = co->surf[val[T_SIDE] ? val[T_SIDE] - 1 : i];
#ifdef FORCE
        if (FORCE >= 0) is = FORCE;
#endif
        looks[i] = &surfaces[is];
        pace_on[i] = mulu(val[T_PACE], rival_pace[car][is]) >> 5;
    }
}
#define FULL    1400           /* 1/4096 m per step (62km/h): past this the turn rate climbs a quarter as fast */
#define DROOP   56             /* how far the wheels hang down in the air, 1/256 m */

/* The car's height, and its body on the springs. It simply falls, and the ground pushes it up, so it
   leaves the road by itself wherever that drops away fast enough. */
static ME u16 splash;            /* bits of dirt still to come from landing */

/* Coming down hard while going sideways, the wheels on the leading side dig in and it goes over them,
   once, back onto its wheels. While it does, its travel swings round to where it points, and it only
   loses a little speed: so turning too hard over a jump, and landing off the outside of the bend,
   can send it back the right way. Nothing turns the car itself: it goes where it was pointing. */
#define ROLL_STEPS 44
#define ROLL_HIT   5000          /* 1/65536 m per step: 3.8m/s, a fall of about 0.7m */
static void roll_over(s32 hit) {
    s16 wx = vx >> 4, wz = vz >> 4, sh = sn(heading), ch = cs(heading);
    s16 f = (muls(wx, sh) + muls(wz, ch)) >> 14, l = (muls(wx, ch) - muls(wz, sh)) >> 14;
    s16 af = f < 0 ? -f : f, al = l < 0 ? -l : l;
    if (!my[T_ROLL] || hit < ROLL_HIT || al < (s16)mulu(my[T_ROLL], 114) || al < af - (af >> 3) - (af >> 5)) return;     /* 40 degrees at least */
    rolling = ROLL_STEPS; roll_by = l > 0 ? 65536 / ROLL_STEPS : -65536 / ROLL_STEPS;
    roll_way = direction(wx, wz);
    roll_sp = af > al ? af + ((al * 3) >> 3) : al + ((af * 3) >> 3);
}
static void tumble(void) {
    roll_way += divs((s16)(heading - roll_way), rolling);
    rolling--;
    roll_sp -= roll_sp >> 8;
    speed = roll_sp;
    vx = muls(sn(roll_way), speed) >> 10; vz = muls(cs(roll_way), speed) >> 10;
    turning = 0;
    if (!rolling) { hang_v = -16; splash = 4; rolled = 1; }                  /* down on its wheels */
}
static void springs(s16 push) {
    s32 rise = floor_y - high;                                   /* what the ground did under a car that's on it */
    s32 most = (s32)(speed < 0 ? -speed : speed) << 2;           /* it can't be pushed up faster than a 1 in 4 hill would */
    climb -= mulu(val[T_GRAV], 10); high += climb;
    s16 target = 0;
    if (high <= floor_y) {
        if (flying) {                                            /* landing squashes the springs */
            s32 hit = floor_y - floor_was - climb;               /* how fast it and the ground met */
            hang_v = -(hit > 4000 ? 16 : hit >> 8);
            if (hit > 1500) splash = 4;
            if (!rolling && !spinning) roll_over(hit);
        }
        high = floor_y; climb = rise > most ? most : rise < -most ? -most : rise; flying = 0;
        nose += (tip - nose) >> 2; tipping = 0;
    } else {
        s16 up = (high - floor_y) >> 8;                          /* 1/256 m */
        if (up > 14) flying = 1;                                 /* less than 5cm isn't a jump */
        if (flying && nose > -90) { tipping += my[T_NOSE]; nose -= tipping >> 4; }         /* the engine's at the front */
        target = up > DROOP ? DROOP : up;
        push = 0;
    }
    floor_was = floor_y;
    if (push > 400) push = 400;
    if (push < -200) push = -200;                                /* any further and the front wheels poke through the bonnet */
    dive_v += (muls(push, 5) >> 4) - (dive >> 3) - (dive_v >> 2); dive += dive_v;
    if (flying) { hang += (target - hang) >> 1; hang_v = 0; }
    else { hang_v += ((target - hang) >> 2) - (hang_v >> 2); hang += hang_v; }
    if (rolling) { hang += (DROOP - hang) >> 2; hang_v = 0; dive = dive_v = 0; }           /* the wheels hang free */
    if (hang < -20) { hang = -20; hang_v = 0; }
}

static s16 view_s, view_c, eye, hor;
/* ---- dirt thrown up by the wheels. Only the driven ones, and only those we can see: never more than three, as the car hides the
   one furthest from us, or two if it's square on. How much goes by how hard the tyres are pushing: speeding up, slowing down or turning.
   Dust never gets far from its car, so it's kept in pixels from the car's place on screen. How fast the ground goes by there is worked out once, and the rest is adding up. */
typedef struct { s16 x, y, vx, vy; u8 age, kind; } Puff;         /* 1/16 pixel from the ground under the car, and a step; age: steps, PUFF_LIFE when gone */
typedef struct { s16 wide, deep, x, y; } Ground;                 /* where a car is: pixels a metre across the screen and down it, 8.8; how fast the ground goes by, 1/16 pixel a step */
#define PUFF_LIFE 10
#define PUFF_EACH 440          /* this much push, 1/65536 m per step, adds up to one */
#define REAR 3                 /* wheels, as bits: rear left and right, front left and right */
#define FRONT 12
static const u8 drives[NCARS] = { REAR, REAR | FRONT, REAR | FRONT, REAR, REAR, REAR, REAR, REAR | FRONT, FRONT };
static Puff puffs[2][PUFFS];   /* two players', or ours and the rival's */
typedef struct { u16 at, wheel; } Dust;
static ME Dust dust;
static Dust its_dust;
static ME u16 dirt, leaves;    /* leaves: how many of the next bits are knocked off trees */
static u16 road_is;            /* the surface under the car being moved */
static u16 player(void);
static void no_puffs(u16 c) { for (u16 i = 0; i < PUFFS; i++) puffs[c][i].age = PUFF_LIFE; }
static void clear_puffs(void) { no_puffs(player()); }
static void move_puffs(u16 c, const Ground *g) {                 /* thrown along with the car at first, but it soon hangs in the air */
    Puff *p = puffs[c];
    const s16 gx = g->x, gy = g->y + (g->y >> 2);                /* it speeds up as it gets nearer us */
    for (u16 i = PUFFS; i; i--, p++) if (p->age < PUFF_LIFE) {
        s16 x = p->vx, y = p->vy;
        p->age++; p->x += x; p->y += y; p->vx = x + ((s16)(gx - x) >> 2); p->vy = y + ((s16)(gy - y) >> 2);
    }
}
static void ground_by(Ground *g, s16 go_x, s16 go_z) {           /* go: the car's speed, 1/4096 m per step */
    g->x = -hi(muls(hi((muls(go_x, view_c) - muls(go_z, view_s)) << 2), g->wide));
    g->y = hi(muls(hi((muls(go_x, view_s) + muls(go_z, view_c)) << 2), g->deep));
}
static u16 wheels_seen(u16 turned) {                             /* turned: from facing away from us, right positive */
    s16 s = sn(turned);
    return (cs(turned) > 0 ? REAR : FRONT) | (s > 2600 ? 10 : s < -2600 ? 5 : 0);       /* pointing right, it shows us its right side */
}
static void puff_from(u16 c, Dust *d, u16 wheel, const Model *m, u16 turned, const Ground *g, u16 kind) {
    Puff *p = &puffs[c][d->at]; if (++d->at == PUFFS) d->at = 0;
    s16 s_ = sn(turned), c_ = cs(turned), a = wheel & 1 ? m->track : -m->track, b = m->axle[wheel >> 1];
    p->x = hi(muls(hi((muls(c_, a) + muls(s_, b)) << 2), g->wide) << 5);
    p->y = -hi(muls(hi((muls(c_, b) - muls(s_, a)) << 2), g->deep) << 5);
    p->vx = (g->x >> 1) + (p->x >> 4); p->vy = g->y >> 1;        /* half as fast as the car, and a bit outwards */
    p->age = 0; p->kind = kind;
}
static void one_puff(u16 wheel, u16 off, const Ground *g) {      /* off tarmac it's smoke */
    puff_from(player(), &dust, wheel, body, heading - yaw, g, leaves ? leaves--, 1 : off >> (wheel & 1) & 1 ? 1 : road_is == TARMAC ? 2 : 0);
}
static void throw_dirt(u16 amount, u16 off, u16 all) {           /* off: bit 0 left wheels on the grass, bit 1 right; all: not just the driven wheels */
    u16 seen = wheels_seen(heading - yaw);
    Ground g = { FOCAL * 256 / CAM_BACK, hi(muls(eye - ground, FOCAL * 256 / CAM_BACK) << 5), 0, 0 };
    ground_by(&g, vx >> 4, vz >> 4);
    move_puffs(player(), &g);
    if (splash) {                                                /* a landing or a knock: every wheel at once */
        for (u16 w = 0; w < 4; w++) if (seen >> w & 1 && (leaves || road_is != TARMAC || off >> (w & 1) & 1)) one_puff(w, off, &g);
        splash = splash > 3 ? splash - 3 : 0;
        return;
    }
    dirt += amount > PUFF_EACH ? PUFF_EACH : amount;             /* one a step at the very most */
    if (dirt < PUFF_EACH) return;
    dirt -= PUFF_EACH;
    if (!all) seen &= drives[car];
    if (!seen) return;
    do dust.wheel = (dust.wheel + 1) & 3; while (!(seen >> dust.wheel & 1));
    one_puff(dust.wheel, off, &g);
}

/* ---- the trees at the sides of a course with a canopy. They're solid a little way in from their edge, so the car's side
   goes under the leaves first. A gentle touch bounces off. A hard one knocks the car into a flat spin: one whole
   turn, slowing down all the way, that ends facing along the course. The trees drag on the side that touches them,
   so it turns towards them: trees on the left, spin to the left. */
/* Off the road by a clearing, about to run into the front of the trees? Returns 0 if they don't start near here. Each row is drawn level across the screen, so it has to be judged the way
   the camera looks, not the way the course runs: 12m off the road those can be 8m apart. */
static u16 front_of_trees(void) {
    const Seg *t = &co->seg[seg < 3 ? seg + co->n - 3 : seg - 3], *before = t == co->seg ? co->seg + co->n - 1 : t - 1;
    for (u16 i = 0; t->gap[0] == 255 || before->gap[0] != 255; i++) {
        if (i == 11) return 0;
        before = t;
        if (++t == co->seg + co->n) t = co->seg;
    }
    s16 a = sn(yaw), b = cs(yaw), dx = (s16)((px >> 5) - t->x), dz = (s16)((pz >> 5) - t->z);
    s16 deep = ((muls(dx, a) + muls(dz, b)) >> 14) + body->half_l, x = (muls(dx, b) - muls(dz, a)) >> 14;
    if (deep <= 0 || deep > 3 * SEGLEN) return 1;
    u16 turned = size(t->head - yaw);
    if (turned > 10240) return 1;
    if (size(x) + body->half_w - 192 - 128 < (s16)(mulu(mulu(t->gap[x > 0], val[T_GAP]) << 2, sectab[turned >> 6]) >> 12)) return 0;      /* the side of the gap: trees() does that */
    if (deep > 96) deep = 96;                                    /* the camera can swing it well in: ease it out */
    px -= muls(a, deep) >> 9; pz -= muls(b, deep) >> 9;
    s16 into = (muls(vx >> 4, a) + muls(vz >> 4, b)) >> 14;
    if (into <= 0) return 1;
    if (into > 60) splash = leaves = 4;
    into += into >> 2;
    vx -= muls(a, into) >> 10; vz -= muls(b, into) >> 10;
    rolling = spinning = 0; turning = 0;
    return 1;
}
#define TREES_IN   128           /* how far in from the edge, 1/128 m */
#define SPIN_STEPS 70
#define SPIN_SPEED 700           /* along the course, at least: 31km/h, 1/4096 m per step */
static __attribute__((noinline)) void trees(const Seg *s) {
    u16 right = lat > 0, turned = heading - s->head;
    if (s->gap[right] == 255) { front_of_trees(); return; }
    s16 half_as = (muls(size(cs(turned)), body->half_w) + muls(size(sn(turned)), body->half_l)) >> 14;
    s16 over = size(lat) + half_as - TREES_IN - (s16)(mulu(s->gap[right], val[T_GAP]) << 2);
    if (over <= 0) return;
    s16 a = sn(s->head), b = cs(s->head), wx = vx >> 4, wz = vz >> 4;
    s16 on = (muls(wx, a) + muls(wz, b)) >> 14, out = (muls(wx, b) - muls(wz, a)) >> 14;
    if (over > 192) {                                            /* well in: it came from a clearing */
        if (front_of_trees()) return;
        const Seg *after = s == co->seg + co->n - 1 ? co->seg : s + 1;
        if (after->gap[right] == 255) {                          /* backwards into the far end */
            s16 back = SEGLEN + 8 - along;
            px += muls(a, back) >> 9; pz += muls(b, back) >> 9;
            if (on < 0) {
                s16 dv = -on - (on >> 2);
                vx += muls(a, dv) >> 10; vz += muls(b, dv) >> 10;
                splash = leaves = 4;
            }
            rolling = spinning = 0; turning = 0;
            return;
        }
    }
    s16 move = over > 64 ? 64 : over, dv, scrub;
    if (!right) { move = -move; out = -out; }
    px -= muls(b, move) >> 9; pz += muls(a, move) >> 9; lat -= move;
    if (out <= 0) return;                                        /* already on its way out */
    if (rolling) { roll_way = 2 * s->head - roll_way; roll_sp -= roll_sp >> 2; return; }
    dv = out + ((out * 3) >> 3) + 30;
    if (right) dv = -dv;
    scrub = out >> 1;                                            /* and it drags along them */
    if (scrub > size(on)) scrub = size(on);
    if (on > 0) scrub = -scrub;
    vx += (muls(b, dv) + muls(a, scrub)) >> 10; vz += (muls(b, scrub) - muls(a, dv)) >> 10;
    if (out > 60) splash = leaves = 4;
    if (spinning) return;
    if (val[T_SPIN] && out > (s16)mulu(val[T_SPIN], 41) && size(on) > SPIN_SPEED) {
        spinning = SPIN_STEPS;
        to_turn = (right ? 65536 : -65536) - (s32)(s16)turned;
    } else {                                                     /* the nose is pushed round to run along them */
        s16 by = (out >> 1) + 60;
        turning = right ? -by : by;
    }
}

#include "solid.h"

static u16 passing(void);              /* rivals.h: there's another car in sight */
static __attribute__((noinline)) void step(u16 pad) {
    const Seg *s = &co->seg[seg];
    const Surface *g = looks[s->side];
    u16 is = g->is; road_is = is;
    if (waiting) pad &= P_LEFT | P_RIGHT;
    s16 want = 0, go = pad & P_B, stop = pad & P_A, hand = pad & P_C;

    u16 mine = !waiting && !finished && !val[T_AUTO] && !robot;
    if (!mine) {                       /* autopilot: aim at the centreline a few pieces ahead */
        u16 a = seg + 4; if (a >= co->n) a -= co->n;
        s16 err = (s16)(co->seg[a].head - heading) - (s16)muls(finished && passing() ? lat - 200 : lat, 6);
        want = err > 1500 ? 256 : err < -1500 ? -256 : divs(err, 6);
        a += 6; if (a >= co->n) a -= co->n;
        s16 bend = co->seg[a].head - s->head; if (bend < 0) bend = -bend;
        hand = 0;
        s16 lim = bend > 9000 ? 1000 : bend > 5000 ? 1500 : 2600;
        lim = muls(lim, g->dare) >> 3;
#ifdef DARING
        lim = lim * DARING / 100;
#endif
        go = speed < lim; stop = speed > lim + 300;
        if (waiting) go = stop = 0;
    }
    if (mine || waiting) {
        want = 0;
        if (pad & P_LEFT) want = -256;
        if (pad & P_RIGHT) want = 256;
    }
    steer += (want - steer) >> 2;                                /* the wheels */

    s16 wx = vx >> 4, wz = vz >> 4;                              /* 1/4096 m per step */
    s16 ax = wx < 0 ? -wx : wx, az = wz < 0 ? -wz : wz;
    s16 sp = ax > az ? ax + ((az * 3) >> 3) : az + ((ax * 3) >> 3);     /* near enough to the real speed */
    u16 travel = sp > 160 ? direction(wx, wz) : heading;

    /* The rudder: turning is steering times distance covered, so standing still it does nothing. The body
       has inertia, so it takes the same time to get turning (and to stop) at any speed, which shows more
       the faster it goes. */
    s16 way = speed > -(sp >> 1) ? sp : -sp;                     /* backwards, it turns the other way */
    if (way > FULL) way = FULL + ((way - FULL) >> 2);
    s16 aim = muls((s16)(muls(steer, way) >> 8), my[T_TURN]) >> 6;
    if (stop && speed > 0) aim += aim >> 2;                      /* braking puts weight on the front wheels */
    s16 pedal = sp < 300 || stop || hand ? 8 : go ? my[T_GAS] : my[T_LIFT];
    aim += muls(aim, pedal - 8) >> 4;
    if (hand) aim += aim >> 1;                                   /* locked back wheels swing round */
    /* the wheels on each side can be on different ground */
    s16 apart = muls(cs(heading - s->head), body->track) >> 14;
    s16 wl = lat - apart, wr = lat + apart;
    u16 off = open_field ? open_field >> 1 : (wl > edge || wl < -edge) | (wr > edge || wr < -edge) << 1;
    if (off == 1) aim -= sp >> 6;                                /* one side on the grass drags the car round to it */
    if (off == 2) aim += sp >> 6;
    u16 sides = (off & 1) + (off >> 1), churn = 0;
    s16 lag = aim - turning, by = muls(lag, my[T_BODY]) >> 6;
    turning += by ? by : lag > 0 ? 1 : lag < 0 ? -1 : 0;
    if (spinning) {                                              /* quick at first; it slows down all the way round */
        const Seg *t = seg + 1 == co->n ? co->seg : s + 1;
        to_turn -= divs(to_turn + (to_turn >> 1), spinning + 1);
        if (!--spinning) to_turn = 0;
        heading = s->head + (s16)(muls(t->head - s->head, along) >> 9) - (u16)to_turn;
        turning = 0;
    } else if (!rolling) heading += turning;

    s16 push = 0;                                                /* what the body leans against */
    if (rolling) { tumble(); churn = 260; }
    else if (spinning) {                                         /* all four wheels sliding, whichever way they point */
        if (!flying) { vx -= vx >> 7; vz -= vz >> 7; churn = 330; }
        speed = sp;
    }
    else if (!flying) {                                          /* in the air nothing changes where it's going */
        s16 sh = sn(heading), ch = cs(heading);
        s32 f = (muls(wx, sh) + muls(wz, ch)) >> 10;             /* forwards and sideways, 1/65536 m per step */
        s32 l = (muls(wx, ch) - muls(wz, sh)) >> 10;
        s16 fs = f >> 4, ls = l >> 4, was = fs;

        /* Its travel comes round to where it points: each step some of the sideways motion goes, and part
           of that is carried round into forward speed. In a big slide the dirt is loose and holds half
           as well, so the grip comes back as it straightens. */
        s16 side = ls < 0 ? -ls : ls, loose = side >> g->slide;
        if (loose > 128) loose = 128;
        static const u8 hold[3] = { 32, 22, 12 };                /* grass is slippery: grip with 0, 1 and 2 sides on it, of 32 */
        s16 tyre = my[g->grip];
        if (sides) {                                             /* the verge is no better than gravel */
            s16 dirt_grip = my[T_GRIP] < tyre ? my[T_GRIP] : tyre;
            tyre = sides == 2 ? dirt_grip : (tyre + dirt_grip) >> 1;
        }
        s16 grip = muls(tyre, 256 - loose) >> 4;
        grip = muls(grip, hold[sides]) >> 5;
        if (hand) grip >>= 1;
        if (pedal > 8) grip -= muls(grip, pedal - 8) >> 5;       /* the tail steps out */
        s16 bite = muls(ls, grip) >> 8;        /* 1/65536 */
        l -= bite;
        if (sp > 160 && fs > 0) f += muls(divs(muls(side, bite < 0 ? -bite : bite), sp), my[T_KEEP]) >> 3;

        u16 power = mulu(my[T_PUSH], sides ? sides == 1 ? 8 : 7 : 10);
        if (is == SNOW) power = mulu(power, my[T_PULL]) >> 4;
        if (my[T_LAG]) {                                         /* the turbo: half the push until it comes up */
            if (go && !hand) { boost += divu(256 + 4, mulu(my[T_LAG], 5)) + 1; if (boost > 256) boost = 256; }
            else { boost -= 10; if (boost < 0) boost = 0; }
            power = mulu(power, 256 + boost) >> 9;
        }
        if (go && !hand) f += power;
        if (hand) f -= fs > 64 ? g->hand : fs < -64 ? -g->hand : 0;
        if (stop) {
            if (fs > 0 && sp > 100) {                            /* against the way it's going, not the way it points */
                s16 k = divu((u32)g->brake << 8, sp);               /* share of the speed to lose, 1/4096 */
                f -= muls(fs, k) >> 8; l -= muls(l >> 4, k) >> 8;
            } else if (fs > -400) f -= 120;                      /* reverse */
        }
        f -= (muls(fs, fs) >> 16) << (fs > 0 ? 0 : 1);           /* air drag sets the top speed */
        f -= fs >> 6;
        f -= muls(muls(tip, val[T_GRAV] * 10) >> 9, cs(heading - s->head)) >> 14;       /* downhill pulls */
        f -= muls(fs, sides) >> 6;                               /* long grass */
        if (!go && !stop) {                                      /* nothing pressed: the engine and brakes hold it, even on a hill */
            s16 hold = sp < 1800 ? 40 + ((1800 - sp) >> 4) : 40;     /* harder as it slows: the steepest hill pulls about 75 */
            f -= f > hold ? hold : f < -hold ? -hold : f;
            if (sp < 600) l -= l > 60 ? 60 : l < -60 ? -60 : l;         /* or it creeps sideways for ever on grass */
            if (sp < 60) f = l = 0;
        }
        speed = f >> 4;
        push = f - ((s32)was << 4);
        churn = size(push) + size(bite);
        churn = churn > 70 ? churn - 70 : 0;                     /* the tyres hold this much without slipping */
        ls = l >> 4;
        vx = (muls(speed, sh) + muls(ls, ch)) >> 10;
        vz = (muls(speed, ch) - muls(ls, sh)) >> 10;
    }
    px += vx >> 4; pz += vz >> 4;

    /* where are we along the course? */
    s16 strayed = lat;
    for (u16 i = 0; i < 4; i++) {
        s16 dx = (px >> 5) - s->x, dz = (pz >> 5) - s->z, a = sn(s->head), b = cs(s->head);
        along = (muls(dx, a) + muls(dz, b)) >> 14;
        lat = (muls(dx, b) - muls(dz, a)) >> 14;
        if (along >= SEGLEN) {
            if (++seg == co->n) {
                seg = 0;
                if (lap_started) { rounds++; crossing = 1; }
            }
            if (seg == LINE && crossing) {
                crossing = 0;
                if (!finished) {
                    last = laptime; laptime = 0;
                    if (!best || last < best) best = last;
                    if (lap == LAPS) finished = 1; else lap++;
                }
            }
            if (seg == co->n >> 1) lap_started = 1;              /* halfway: no lap by reversing */
            if (seg == 0) lap_started = 0;
        } else if (along < 0 && seg) seg--;
        else {
            /* ground height, slope and bank under the car */
            const Seg *t = seg + 1 == co->n ? co->seg : s + 1;
            s16 y0 = seg_y(s);
            /* the pieces are straight, so round off the joint we're nearest */
            u16 at = s - co->seg, joint = along < 256 ? at : t - co->seg;
            u16 before = joint ? joint - 1 : co->n - 1, after = joint + 1 == co->n ? 0 : joint + 1;
            s16 near = 256 - (along < 256 ? along : 512 - along), bend = height[before] - 2 * height[joint] + height[after];
            floor_y = ((s32)y0 << 9) + muls(seg_y(t) - y0, along) + (muls((s16)(muls(near, near) >> 2), bend) >> 8);
            ground = floor_y >> 9;
            u16 k = seg + 5; if (k >= co->n) k -= co->n;
            slope += (((seg_y(&co->seg[k]) - y0) >> 1) - slope) >> 3;
            tip = seg_y(t) - y0;
            bank_now += (s->bank * 16 - bank_now) >> 4;
            break;
        }
        s = &co->seg[seg];
    }
    if (CANOPY && !split_on && !open_field) trees(s);
    if (by_road && !open_field) solids();
    s16 wide_of = lat < 0 ? -lat : lat, away = wide_of - (strayed < 0 ? -strayed : strayed);
    if (wide_of < 3072 && !rolling) rolled = 0;
    if (!open_field && (wide_of > 6400 || (wide_of > 3072 && away >= 0 && !rolling && !flying && !rolled))) {      /* lost, and not on its way back: back on the road */
        px = s->x << 5; pz = s->z << 5; vx = vz = 0; speed = 0; heading = yaw = s->head;
        ground = cam_y = seg_y(s); high = floor_y = floor_was = (s32)ground << 9; climb = 0; flying = rolling = rolled = spinning = 0;
        turning = steer = lat = along = nose = 0;
    }
    /* The camera looks where the car is going, leaning a little towards where it points, and swings in
       late. It never looks more than VIEW_LIMIT away from the way the course runs: past that, the
       road near the camera doesn't fit the plane. The car itself can point anywhere. */
    u16 look = heading;
    if (sp > 160 && !(speed < 0 && sp < 700)) look = spinning ? travel : travel + (muls(sn(heading - travel), 5000) >> 14);
    const Seg *t = seg + 1 == co->n ? co->seg : &co->seg[seg + 1];
    s = &co->seg[seg];
    u16 run = s->head + (s16)(muls(t->head - s->head, along) >> 9);
    look = run + limit(look - run);
    yaw += (s16)(look - yaw) >> 4;
    s16 swing = yaw - run;
    if (swing > VIEW_LIMIT) yaw = run + VIEW_LIMIT;
    if (swing < -VIEW_LIMIT) yaw = run - VIEW_LIMIT;
    spin += speed * 8;                                           /* a turn every 2.07m */
    springs(push);
    throw_dirt(mulu(churn, sides ? sides == 2 ? 16 : (g->dust + 16) >> 1 : g->dust) >> 4, off, rolling || spinning);
    cam_y += ((s16)(high >> 9) - cam_y) >> 2;                    /* with the car, so it's the road that drops away in a jump */
    if (!finished && !waiting) { race++; laptime++; }
}

/* scroll for every line of the view, worked out a little past the bottom for the tilt */
s16 lvs[260];
void tilt_column(s16 *dst, const s16 *src, s16 off);       /* sub_crt.s: 88 values, every 40 bytes */
void half_lines(s16 *vs, s16 *hs, const s16 *lvs, const s16 *lhs, s16 add);
void copy_vs(s16 *dst, const s16 *src);
void copy_hs(s16 *dst, const s16 *src);
void split(s16 *even, s16 *odd, const s16 *src);
typedef struct { s32 ax, ar, dax, dar; s16 *v, *hs; const s16 *rowtab; s32 turn; s16 base, count; } Lines;
void fill_lines(Lines *p);

/* the frame is worked out here, in our own memory, while the main CPU may still have Word RAM */
s16 lhs[512];
static Info inf;


#define OFF_W 20              /* a road that's out of sight: this wide (too narrow to have grass texture)... */
#define OFF_X 175             /* ...and its near edge this far from the middle of the screen */

/* One line whose road is too wide or too far over for the plane as it stands. The plane is 512
   pixels wide and repeats, so work from what the 320-pixel screen can see: keep a visible edge
   exactly where it belongs, and move the unseen edge to wherever the plane needs it. */
static void odd_line(s16 hx, s16 w, s16 side, s16 *row, s16 *scroll) {
    s16 l = hx - w, r = hx + w;
    if (l <= -160 && r >= 160) { *row = 127; *scroll = 0; return; }     /* nothing but road */
    /* leave room beyond the road itself: its painted edge and sand reach out another 5/8 of its
       width, or 1/8 with grass on both sides */
    if (l >= 160) { if (w > OFF_W) w = OFF_W; l = OFF_X; r = l + 2 * w; }       /* road off to the right */
    else if (r <= -160) { if (w > OFF_W) w = OFF_W; r = -OFF_X; l = r - 2 * w; }        /* off to the left */
    else if (l > -160 && r > 160) {                                     /* left edge in view */
        s16 most = muls(352 - l, side ? 12 : 15) >> 5;
        if (w > most) r = l + 2 * most;
    } else if (l <= -160) {                                             /* right edge in view */
        s16 most = muls(352 + r, side ? 12 : 15) >> 5;
        if (w > most) l = r - 2 * most;
    }
    *row = rowtab[(r - l) >> 1]; *scroll = (l + r) >> 1;
}

/* the camera, worked out before the road so the cars can use it too */
static s32 cam_x, cam_z;
static __attribute__((noinline)) void view(void) {
    view_s = sn(yaw); view_c = cs(yaw);
    cam_x = (px >> 5) - (muls(view_s, CAM_BACK) >> 7); cam_z = (pz >> 5) - (muls(view_c, CAM_BACK) >> 7);
    eye = cam_y + val[T_CAM] * 64;
    hor = (HORIZON << 4) + slope * 3;                            /* looking along the slope */
}

static u16 player(void) { return split_on ? who : 0; }
static s16 tilt_set(void) { return split_on || co->roof ? 0 : val[T_TILT]; }

/* what road.s works from; its offsets are at the top of that file */
typedef struct {
    const Seg *seg; const s16 *hgt; const Seg *end; u32 len; const Seg *seg0;
    const u16 *sectab; const s16 *rowtab;
    s16 cx, cz, sy, cy, hor, eye; u16 yaw; s16 turn, bottom, y; u16 set, i;
    s16 pz, px, py, pw, pfit; u16 side;
    s16 nz, nx, ny, nw, top;
    const s16 *sines;
    struct Spot *spot;
} Road;
static Road rd;
/* where road.s put each piece: across and down the screen, 1/16 pixel; pixels a metre, 8.8; how many pieces from the first */
typedef struct Spot { s16 x, y, scale, i; const Seg *seg; } Spot;
static Spot spots[64];
static u16 roofed;               /* this course has a canopy */
void road_loop(Road *r), road_loop_roofed(Road *r);

/* A stretch of road that doesn't simply fit the plane: near, wide, or off to one side. */
void odd_strip(Road *r) {
    s16 psx = r->px, psy = r->py, pw = r->pw, nsx = r->nx, nsy = r->ny, w = r->nw, y = r->y, top = r->top, turn = r->turn;
    u16 set = r->set;
    s16 h = psy - nsy, ddx = 0, dr = 0;
    if (h >= 16) {
        s32 lim = h > 1050 ? 32767 : muls(h, 31), d = (s32)nsx - psx;
        ddx = d > lim ? 32767 : d < -lim ? -32767 : divs(d << 10, h);
        d = (s32)w - pw;
        dr = d > lim ? 32767 : d < -lim ? -32767 : divs(d << 10, h);
    }
    s16 t = psy - ((y - 1) << 4);                    /* negative below the first piece: carry its line on */
    /* 16.16 from here */
    s16 base = set - (y - 1), n = y - top;
    s32 dx32 = (s32)ddx << 6, dr32 = (s32)dr << 6;
    s32 ax = ((s32)psx << 12) + (muls(ddx, t) << 2), ar = ((s32)pw << 12) + (muls(dr, t) << 2);
    s16 *v = &lvs[y], *hh = &lhs[y * 2];
    s16 r0 = ar >> 16, r1 = (ar + (muls(n - 1, dr) << 6)) >> 16, x0 = ax >> 16, x1 = (ax + (muls(n - 1, ddx) << 6)) >> 16;
    s16 m0 = r0 + (r0 >> 3), m1 = r1 + (r1 >> 3);
    if (set & 0x100) { m0 += r0 >> 1; m1 += r1 >> 1; }      /* with its edges */
    if (r0 >= 2 && r1 >= 2 && r0 <= 204 && r1 <= 204 && x0 + m0 < 352 && x1 + m1 < 352 && x0 - m0 > -352 && x1 - m1 > -352) {
    normal:;
        Lines ln = { ax - (96L << 16), ar, dx32, dr32, v, hh, rowtab, turn, base, n - 1 };
        fill_lines(&ln);
    } else if (x0 - r0 >= 160 && x1 - r1 >= 160 && r0 >= OFF_W && r1 >= OFF_W) {
        ax = (s32)(OFF_X + OFF_W) << 16; ar = (s32)OFF_W << 16; dx32 = dr32 = 0;    /* all out of sight, right */
        goto normal;
    } else if (x0 + r0 <= -160 && x1 + r1 <= -160 && r0 >= OFF_W && r1 >= OFF_W) {
        ax = -((s32)(OFF_X + OFF_W) << 16); ar = (s32)OFF_W << 16; dx32 = dr32 = 0;   /* left */
        goto normal;
    } else if (x0 - r0 <= -160 && x1 - r1 <= -160 && x0 + r0 >= 160 && x1 + r1 >= 160) {
        ax = 0; ar = 256L << 16; dx32 = dr32 = 0;                                   /* nothing but road */
        goto normal;
    } else for (; n > 0; n--) {
        s16 row, hx, wide = ar >> 16;
        odd_line(ax >> 16, wide < 2 ? 2 : wide, set & 0x100, &row, &hx);
        *--v = base + row; base++;
        *--hh = hx - 96; *--hh = turn;
        ax += dx32; ar += dr32;
    }
}

#include "roof.h"
#include "weather.h"
#include "night.h"

static __attribute__((noinline)) void road(void) {
    roofed = co->roof && !split_on;
    s16 k = seg - 5;
    if (k < 0) k += co->n;
    rd.seg = &co->seg[k]; rd.hgt = &height[k]; rd.seg0 = co->seg; rd.end = &co->seg[co->n]; rd.len = (u32)co->n * sizeof(Seg);
    rd.sectab = wide; rd.rowtab = rowtab; rd.sines = sintab;
    rd.cx = cam_x; rd.cz = cam_z; rd.sy = view_s; rd.cy = view_c; rd.hor = hor; rd.eye = eye; rd.yaw = yaw;
    rd.turn = -(s16)(mulu(yaw, 1536) >> 16);                     /* the backdrop slides with the view */
    rd.bottom = rd.y = bank_now && tilt_set() ? 256 : VIEW_END;
    rd.set = rd.i = rd.pz = 0; rd.pfit = 2; rd.side = val[T_SIDE];
    rd.spot = spots;
    if (roofed) road_loop_roofed(&rd); else road_loop(&rd);

    s16 y = rd.y;
    s16 lasthx = y < rd.bottom ? lhs[y * 2 + 1] : 0, *v = &lvs[y], *h = &lhs[y * 2];
    s16 sky = split_on || (roofed && !fogged) ? 130 : 2;                                /* rows 2 and 3, with 0 and 1 spare (gen_game.py). Split: sky-coloured rows, as there's no backdrop */
    for (; y > VIEW_TOP; ) { y--; *--v = sky - y; *--h = lasthx; *--h = rd.turn; }   /* sky: the see-through rows */

    /* the backdrop's horizon is at row 256 of its plane */
    inf.sky[0] = 256 - (hor >> 4);
    if (roofed) { if (fogged) weather(rd.y); else if (co->roof == NIGHT) beam(rd.y); else roof(rd.y); }
}

static void tilt(void) {
    s16 k = muls(bank_now >> 4, tilt_set()) >> 4;               /* 1/16 pixel per column */
    inf.tilt_now = k;
    inf.mode = split_on ? M_SPLIT : k ? M_TILT : M_FLAT;
    if (split_on) {                                              /* each player's half is 160 wide */
        half_lines(&FR->vst[who], &FR->hs[VIEW_TOP * 2 + who], &lvs[VIEW_TOP], &lhs[VIEW_TOP * 2], who ? 80 : -80);
        return;
    }
    if (roofed && !fogged && !show) {
        inf.mode = M_ROOF;
        both_planes(FR->vst, &avs[VIEW_TOP], &lvs[VIEW_TOP]);
        return;
    }
    if (!k) {
        copy_vs(FR->vs, &lvs[VIEW_TOP]);
        if (fogged) { u32 *a = (u32 *)FR->vst; const u32 *b = fog_cols; for (u16 i = FOG_LINES / 8 + 1; i; i--) { *a++ = *b++; *a++ = *b++; *a++ = *b++; *a++ = *b++; *a++ = *b++; *a++ = *b++; *a++ = *b++; *a++ = *b++; } }
        return;
    }
    /* split into even and odd lines, with sky above, so a column is one straight read */
    static s16 half[2][24 + 112], ready;
    if (!ready) for (ready = 0; ready < 24; ready++) { half[0][ready] = 18 - 2 * ready; half[1][ready] = 17 - 2 * ready; }
    split(half[0] + 24, half[1] + 24, &lvs[VIEW_TOP]);
    s16 sky = inf.sky[0];
    for (s16 c = 0; c < 20; c++) {
        /* turning right (bank > 0) drops the right side: this column shows the line 'off' higher */
        s16 off = (s16)muls(k, 2 * c - 19) >> 5, y = 48 - off;
        inf.sky[c] = sky - off;
        tilt_column(&FR->vst[c], &half[y & 1][y >> 1], off);
    }
}

static u16 mark;
static u16 lapse(void) { u16 now = STOPWATCH & 0xFFF, d = (now - mark) & 0xFFF; mark = now; return d; }

/* ---- the cars */
static Pose pose[2], held[2];       /* where they are now; what each picture being drawn shows */
static u16 draw_these, ticks_cars;  /* bit 0: our car, bit 1: the rival */
static u16 parts[2], shades, done;  /* this frame: parts of each car to draw, shadows, pictures finished */
static u16 part_ticks[2][3] = { { 80, 70, 80 }, { 80, 70, 80 } };
u16 drawn;

#include "banner.h"
static Bits bits;                /* props.h */
static u16 prop_fresh, prop_ticks = 60;
static void draw_prop(void);

/* called often while the road is worked out: draw the cars as soon as Word RAM is ours. The chip then
   works in Word RAM while the road carries on in our own memory, so neither slows the other. */
void cars_when_ready(void) {
    if (drawn || !(MEMMODE & 2)) return;
    u16 t = STOPWATCH;
    drawn = 1;
    chip_begin();
    if (inf.banner.fresh) draw_banner();
    if (prop_fresh) draw_prop();
    for (u16 i = 0; i < 2; i++) if (shades >> i & 1) draw_shadow(&pose[i], i);
    for (u16 i = 0; i < 2; i++) if (parts[i]) {
        if (parts[i] & 1) held[i] = pose[i];
        draw_car(&held[i], i, parts[i], part_ticks[i]);
    }
    ticks_cars = (STOPWATCH - t) & 0xFFF;
}

/* Share out the time that's left, going by how long things took last frame. Cars' pictures are drawn
   in three parts, over up to three frames when it's tight; until one is finished the car moves with its old one. */
#define BUDGET 560             /* 1/651 of a frame */
#define SPIN_BUDGET 635
#define NO_TIME 610
#define NIGHT_TIME 575
#define SHADE_TICKS 23
#define TILT_TICKS 180         /* the tilt tables and the longer road, which start suddenly */
static u8 half[2], late[2];    /* half: how many of its parts are done; late: frames since its shadow was drawn */
static const void *rival_now, *pictured;       /* the rival on screen, and the one the picture is of */
static u8 has_car, has_shade;  /* which of its pictures are finished */
/* How different the car looks from its last picture, about 1/10 pixel; and it gets worse with time, as the wheels turn */
static u16 waited[2];
static u16 stale(u16 c) {
    const Pose *p = &pose[c], *h = &held[c];
    if (!(draw_these >> c & 1)) return 0;
    if (c && !has_car) return 65535;
    u16 turned = (size(p->yaw - h->yaw) >> 2) + (size(p->pitch - h->pitch) >> 2) + (size(p->roll - h->roll) >> 2);        /* 90 degrees: 4096 */
    waited[c]++;
    return (mulu(turned, p->size >> 4) >> 11) * 2 + (size(p->size - h->size) >> 2) + waited[c] * (c ? 3 : 6);
}
static void afford(const Info *f) {
    if (!(draw_these & 2)) rival_now = 0;
    if (rival_now != pictured) { pictured = rival_now; half[1] = late[1] = has_car = has_shade = 0; }
    u16 tilted = bank_now && tilt_set(), any = 0;
    u16 spent = ((STOPWATCH - mark) & 0xFFF) + f->ticks_road + (tilted && f->ticks_tilt < TILT_TICKS ? TILT_TICKS : f->ticks_tilt);
    /* how much the main CPU can still copy: a car is 2KB, a shadow 1KB. Any more and it's not ready when the picture starts */
    s16 room = tilted ? 3100 : 5600;
    if (new_big) room -= 768;
    room -= (f->puffs[0] + f->puffs[1]) * 48;                     /* each takes the main CPU as long as copying this much */
    if (by_road && co->roof == NIGHT) room -= 400;
    if (fogged) room -= 768;                                     /* the colours and the snow */
    if (f->banner.cols) { room -= 384; spent += 24; }             /* its sprites take time as well; and some to spare */
    if (f->banner.fresh) { spent += board_ticks; room -= f->banner.cols * 96; }
    if (by_road) { room -= bits.copy * 32 + 500 + bits.tyres * 96 + (bits.cols ? 600 : 0); if (prop_fresh) { spent += prop_ticks; any = 1; } }         /* a car can wait: there won't be another for a frame or two */
    parts[0] = parts[1] = shades = done = 0;
    for (u16 i = 0; i < 2; i++) if (!(draw_these >> i & 1)) half[i] = late[i] = 0;
    /* A flat spin needs a new picture every second frame, or it looks broken against a road that's moving smoothly. If two thirds of one fits in
       a frame, that's how. If not, draw all of it every time: the whole game goes to 25fps till the spin's over, and it all moves together. */
    static u16 slow;
    if (!spinning) slow = 0;
    else {
        u16 *t = part_ticks[0], most = t[0] + t[1] > t[2] ? t[0] + t[1] : t[2];
        if (spent + most > SPIN_BUDGET && spinning > 8) slow = 1;
        parts[0] = slow ? 7 : half[0] ? 4 : 3;
        half[0] = parts[0] == 3 ? 2 : 0;
        if (parts[0] & 4) { done = 1; if (!slow) shades = 1; }
        if (slow) shades = 1;
        if (rival_now && !has_car && slow) { parts[1] = 7; done |= 2; shades |= 2; half[1] = 0; }
        goto drawn;
    }
    static u16 starved;
    u16 ours = stale(0), its = stale(1);                         /* finish what's started, unless we're turning quickly; then the one that looks most out of date */
    u16 c = half[0] ? 0 : half[1] && ours < 100 ? 1 : its > ours;
    for (u16 tries = 0; tries < 2; tries++, c ^= 1) {
        if (!(draw_these >> c & 1)) continue;
        while (!(done >> c & 1)) {
            u16 cost = part_ticks[c][half[c]];
            if (any && spent + cost > BUDGET) goto shadows;
            /* One late frame has to move everything twice in the next, which makes that late too, and so on. So when there's no time at all the cars wait, but not for long */
            if (!any && spent + cost > (co->roof == NIGHT ? NIGHT_TIME : NO_TIME) && starved < 4) { starved++; goto shadows; }
            starved = 0;
            if (half[c] == 2) { if (room < 2048) goto shadows; room -= 2048; }
            any = 1; spent += cost; parts[c] |= 1 << half[c];
            if (!half[c]) waited[c] = 0;
            if (++half[c] == 3) { done |= 1 << c; half[c] = 0; }
        }
    }
shadows:
    for (u16 c = 0; c < 2; c++) if (draw_these >> c & 1) {
        if (room >= 1024 && ((spent + SHADE_TICKS <= BUDGET && (late[c] || done >> c & 1)) || late[c] > 2)) { room -= 1024; shades |= 1 << c; spent += SHADE_TICKS; late[c] = 0; }
        else late[c]++;
    }
drawn:
    /* a new rival stays hidden until its own picture is ready, or the last one's would flash up in its place */
    has_car |= done & 2; has_shade |= shades & 2;
    if (rival_now) inf.car[1].show = !has_car ? 0 : has_shade ? 1 : 2;
}

#define CAR_SIZE 3776          /* 14.75 pixels a metre at 16m */
/* The size to draw a car. A picture is 64 pixels wide, which holds 4.28m from corner to corner. The longer cars
   don't quite fit when they're turned more than about 45 degrees, so they shrink a little there. */
static s16 car_size(u16 model, u16 turned) {
    s16 a = sn(turned), b = cs(turned);
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    u16 wide_as = (muls(a, models[model].half_l) + muls(b, models[model].half_w)) >> 13;        /* 1/128 m */
    return wide_as > 548 ? divu(mulu(CAR_SIZE, 548), wide_as) : CAR_SIZE;
}
static s16 lean(void) { return tilt_set() ? muls(muls(bank_now >> 4, tilt_set()), 5) >> 1 : 0; }     /* the view's tilt, as an angle */
static void my_car(u16 b, s16 x) {
    Pose *p = &pose[b];
    s16 cam = val[T_CAM];
    p->yaw = heading - yaw; p->cam = atantab[cam << 3];          /* height over 16m */
    p->pitch = muls(nose, 20) - muls(slope, 8);               /* against the camera's own slope */
    s16 up = 0;
    p->roll = lean();
    if (rolling) {                                               /* as high as its corners need, to roll on the ground: half as wide as 0.85m, 0.6 below its middle and 0.8 above */
        u16 over = muls(roll_by, ROLL_STEPS - rolling);
        s16 so = sn(over), co_ = cs(over);
        up = ((muls(so < 0 ? -so : so, 200) + (co_ < 0 ? muls(-co_, 189) : muls(co_, 141))) >> 14) - 141;      /* 1/16 pixel */
        p->roll += over;
    }
    p->spin = spin; p->steer = steer * 20; p->model = car; p->size = car_size(car, p->yaw); p->dive = dive; p->hang = hang;
    /* 16 pixels a metre at the car; its middle is 8 pixels above the ground */
    inf.car[b].x = x - 32;
    s16 y = HORIZON + ((slope * 3) >> 4) + cam * 8 + ((cam_y - ground) >> 3);
    inf.car[b].shade_y = y - 16;
    inf.car[b].y = y - 40 - (up >> 4) - (s16)((high - floor_y) >> 12) - (hang < 0 ? hang >> 4 : 0);
    inf.car[b].show = 1;
    draw_these |= 1 << b;
}

#include "rivals.h"
void trace_wall(void *t, s32 *p, u16 n), trace_top(void *t, s32 *p, u16 n);
#include "props.h"

/* where the dirt is on screen. l, r: the part it can be seen in */
static __attribute__((noinline)) void place_puffs(u16 b, u16 small, s16 l, s16 r) {
    static const u8 up[PUFF_LIFE] = { 0, 0, 1, 1, 2, 2, 3, 3, 3, 3 }, look[PUFF_LIFE] = { 0, 0, 1, 1, 1, 2, 2, 2, 3, 3 };         /* pixels; which picture */
    const Puff *p = puffs[b];
    const s16 tilt_ = split_on ? 0 : inf.tilt_now, front = ((CANOPY || co->roof == NIGHT) && !split_on ? 0 : 0x8000) + (small ? PUFF_SMALL : 0);
    const s16 mx = inf.car[b].x + 32 + 128 - (small ? 4 : 8), my_ = inf.car[b].shade_y + 16 + 128 - 6;
    const u16 size_ = small ? 0 : 4 << 8;
    typeof(&inf.puff[0][0]) o = inf.puff[b];
    l += 128; r += 128 - 16;
    for (u16 i = PUFFS; i; i--, p++) {
        u16 age = p->age;
        if (age >= PUFF_LIFE) continue;
        s16 x = mx + (p->x >> 4), y = my_ + (p->y >> 4);
        if (x < l || x > r) continue;
        y -= small ? up[age] >> 1 : up[age];
        if (y > VIEW_END - 8 + 128 || y < VIEW_TOP + 128) continue;
        if (tilt_) y += muls(tilt_, x - 288 + 8) >> 7;           /* leaning with the view: 1/16 pixel a column of 16 */
        o->y = y; o->x = x; o->size = size_;
        o->tile = front + (small ? p->kind * 4 + look[age] : p->kind * 8 + look[age] * 2);
        o++;
    }
    inf.puffs[b] = o - inf.puff[b];
}

/* A car's lamps, which are never dimmed: sprites ahead of its dust. Tail lights if that's the end we see. Our headlights have a glare round them,
   which is behind the car (the video chip brightens the road with it, but a sprite can't brighten another: it would make a hole in it) */
static __attribute__((noinline)) void lamps(u16 b) {
    const Pose *p = &pose[b];
    const Model *m = &models[p->model];
    s16 s_ = sn(p->yaw), c_ = cs(p->yaw), sz = p->size;
    if (size(c_) < 2500 || (!b && rolling)) return;              /* nearly side on, or on its roof */
    u16 tail = c_ > 0, big = sz > 9 * 256, look = tail ? b ? 36 + big : 38 : 40 + big, wide = tail && !b, n = inf.puffs[b];
    s16 z = tail ? -m->half_l : m->half_l, a = m->half_w - 28;
    c_ = hi(muls(c_, sz) << 2); s_ = hi(muls(s_, sz) << 2);      /* 8.8 pixels a metre */
    s16 ox = muls(c_, a) >> 15, oy = hi(muls(hi(muls(s_, a) << 1), sn(p->cam)) << 2), mx = muls(s_, z) >> 15;      /* the cars are seen from above, so what's nearer is lower */
    s16 my_ = -hi(muls(muls(c_, z) >> 15, sn(p->cam)) << 2) - (s16)(muls(hi(muls(sn(p->pitch + p->dive), z) << 2), sz) >> 15) - (s16)(muls(22, sz) >> 15);
    mx += inf.car[b].x + 32 + 128; my_ += inf.car[b].y + 32 + 128;
    typeof(&inf.puff[0][0]) o = inf.puff[b];
    for (u16 i = n; i; i--) o[i + 1] = o[i - 1];
    for (u16 k = 0; k < 2; k++, ox = -ox, oy = -oy, o++) {
        o->x = mx + ox - (wide ? 8 : 4); o->y = my_ + oy - 4;
        o->size = wide ? 4 << 8 : 0; o->tile = 0xE000 + look;
        if (!tail && !b) { inf.halo[k].x = mx + ox - 16 - 128; inf.halo[k].y = my_ + oy - 16 - 128; inf.halos = 2; }
    }
    inf.puffs[b] = n + 2;
}

/* ---- the turntable: no road, just cars to turn over */
static u16 show_cars, show_hold;
static void turntable(u16 pad, u16 hit) {
    static u16 a, b, c;
    if (hit & CMD_START) { a = 28000; b = c = 0; show_cars = 1; show_hold = 0; }
    if (hit & P_C) show_cars = 3 - show_cars;
    if (pad & (P_LEFT | P_RIGHT | P_UP | P_DOWN | P_A | P_B)) show_hold = 1;
    if (!show_hold) a += 200;
    if (pad & P_LEFT) a -= 400;
    if (pad & P_RIGHT) a += 400;
    if (pad & P_UP) b -= 400;
    if (pad & P_DOWN) b += 400;
    if (pad & P_A) c -= 400;
    if (pad & P_B) c += 400;
    for (u16 i = 0; i < 2; i++) {
        Pose *p = &pose[i];
        p->yaw = i ? -a : a; p->pitch = b; p->roll = c; p->cam = 3700; p->spin += 1500; p->steer = 0; p->model = i ? next_car(car) : car; p->size = car_size(p->model, p->yaw);
        inf.car[i].x = (show_cars == 1 ? 160 : i ? 224 : 96) - 32; inf.car[i].y = 90; inf.car[i].shade_y = 114;
        inf.car[i].show = i < show_cars;
    }
    draw_these = show_cars == 1 ? 1 : 3;
    for (s16 y = VIEW_TOP; y < VIEW_END; y++) {                  /* plain grass, its road out of sight */
        lvs[y] = y < 88 ? -y : OFF_W - y;
        lhs[y * 2] = 0; lhs[y * 2 + 1] = OFF_X + OFF_W - 96;
    }
    inf.sky[0] = 256 - 88;
}

extern u16 __player[], __player_end[];
static u16 other[80];
static void swap(void) {
    u16 *b = other;
    for (u16 *a = __player; a < __player_end; a++, b++) { u16 t = *a; *a = *b; *b = t; }
    who ^= 1;
    this_car();
}

#include "save.h"

static void stats(Info *f) {
    f->speed = muls(speed < 0 ? -speed : speed, 45) >> 10;       /* 50 steps a second, /4096, x3.6 */
    f->lap = lap; f->race = race; f->laptime = laptime; f->last = last; f->best = best;
    f->finished = finished;
}

static void give_wordram(void) {                                 /* to the main CPU. Until it takes: see main.c's */
    do MEMMODE |= 1; while (!(MEMMODE & 1));
}

int main(void) {
    Info *f = &inf;
    u16 token = COMCMD[4];
    STEP = 6;
    chip_setup();
    STEP = 7;
    load_bests();
    STEP = 8;
    start(0);
    for (;;) {
        while (COMCMD[4] == token) ;                             /* until the main CPU wants another frame */
        token = COMCMD[4];
        lapse();
        u16 cmd = COMCMD[0], pad = COMCMD[1], hit = COMCMD[2], n = COMCMD[3];
        if (cmd & CMD_BESTS) {
            while (!(MEMMODE & 2)) ;
            *(Saved *)FR = saved;
            give_wordram();
            continue;
        }
        if (cmd & CMD_START) {
            driving = cmd & 0xFF; kept = helped = 0; inf.record = 0;
            split_on = (cmd & CMD_SPLIT) != 0; show = (cmd & CMD_SHOW) != 0;
            who = 0; n = 1;
            start(cmd); lap_started = 0; robot = 0; line_up(); waiting = 3 * COUNT + 25; f->big = 0; inf.place = 0; inf.car[0].tall = inf.car[1].tall = 8; inf.car[0].over = inf.car[1].over = 0;
            inf.car[0].show = inf.car[1].show = 0; inf.banner.cols = inf.banner.fresh = inf.banner.post[0].wide = inf.banner.post[1].wide = 0;
            props_start();
            inf.puffs[0] = inf.puffs[1] = 0;
            if (split_on) {
                swap(); start(cmd); lap_started = 0; robot = 1;
                car = next_car(car); this_car();
                swap();
            }
        }
        draw_these = drawn = 0;
        if (show) turntable(pad, hit | (cmd & CMD_START));
        else if (hit & (P_X | P_Y | P_Z)) {                      /* settings */
            waiting = 0;                                         /* no countdown for testing */
            if (hit & P_X) tun = pad & P_UP ? tun ? tun - 1 : T_COUNT - 1 : tun + 1 == T_COUNT ? 0 : tun + 1;
            u16 *v = tuning(tun);
            if (hit & P_Z && *v < valmax[tun]) (*v)++;
            if (hit & P_Y && *v > valmin[tun]) (*v)--;
            if (tun == T_HILL) set_heights();
            if (tun == T_FOG) set_weather();
            if (tun == T_WIDE) set_width();
            if (tun == T_SIDE || tun == T_PACE) set_surfaces();
        }
        if (n > 4) n = 4;
        u16 racing = !split_on && !show && val[T_CARS] == 2;
        static u16 going;
        if (waiting) { going = 50; waiting = waiting > n ? waiting - n : 0; }
        else if (going) going = going > n ? going - n : 0;
        for (u16 i = n; i && !show; i--) { step(who ? 0 : pad); if (racing && !waiting) drive_rivals(); }
        if (!who) stats(f);
        if (!racing) f->place = 0; else if (!f->finished || !f->place) f->place = my_place;
        helped |= val[T_AUTO];
        if (f->finished && !kept && !split_on && !show) { kept = 1; if (!helped) f->record = keep_result(race, best, f->place); }
        u16 big_was = f->big;
        f->big = show ? 0 : waiting ? waiting <= 3 * COUNT ? divu(waiting + COUNT - 1, COUNT) : 0 : going ? BIG_GO : f->finished && f->place && !split_on ? BIG_PLACE + f->place : 0;
        new_big = f->big && f->big != big_was;
        f->tun = tun;
        f->tunval = *tuning(tun);
        if (split_on) {                                          /* both cars move every frame; the halves are drawn in turn */
            swap();
            for (u16 i = n; i; i--) step(who ? 0 : pad);
            if (!who) stats(f);
        }
        if (!show) {
            view();
            my_car(split_on ? who : 0, split_on ? 80 + who * 160 : 160);
            place_puffs(player(), 0, split_on ? who * 160 : 0, split_on ? 160 + who * 160 : 320);
            inf.halos = 0;
            if (co->roof == NIGHT && !split_on) lamps(0);
            place_banner();
            if (!split_on) { if (racing) show_rival(); else inf.car[1].show = 0;
                if (inf.car[1].show && inf.car[1].tall == 8 && rival_z < 60 * 128) place_puffs(1, rival_z > 25 * 128, 0, 320); else inf.puffs[1] = 0;
                if (co->roof == NIGHT && inf.car[1].show && inf.car[1].tall == 8) lamps(1); }
            if (by_road) { place_prop(); place_tyres(); }
        }
        if (!split_on && !show) afford(f);
        else { shades = done = draw_these; for (u16 i = 0; i < 2; i++) parts[i] = draw_these >> i & 1 ? 7 : 0; }
        f->ticks_sim = lapse();
        if (!show) road();
        f->ticks_road = lapse() - ticks_cars;
        while (!(MEMMODE & 2)) ;                                 /* now we need Word RAM */
        cars_when_ready();
        f->ticks_cars = ticks_cars;
        for (u16 i = 0; i < 2; i++) f->car[i].fresh = (done >> i & 1) | (shades >> i & 1) << 1;
        lapse();
        tilt();
        if (!split_on) copy_hs(&FR->hs[VIEW_TOP * 2], &lhs[VIEW_TOP * 2]);
        f->ticks_tilt = lapse();
        while (!chip_idle) ;                                     /* the chip must finish before Word RAM goes back */
        f->ticks_wait = lapse();
        f->ticks_chip = (chip_stopped - chip_t0) & 0xFFF; f->jobs = njobs;
        FR->i = *f;
        if (by_road) memcpy(&FR->b, &bits, sizeof bits - (MOST_TYRES - bits.tyres) * sizeof bits.tyre[0]);
        give_wordram();                                            /* give Word RAM back */
    }
}
