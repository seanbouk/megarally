/* Sub CPU: the seven cars to beat. Included by sub.c. One player only.
   A rival lives on the course, not in the world: how far round it is, how far from the middle, and how
   much it's been turned. They start spread out ahead of us and stay in order, too far apart for two to be
   worth drawing, so they're met one at a time. rivals[0] is the last of them, the end one leads. */
#define RIVALS     7
#define FIRST      26          /* the last one starts this many pieces of the course ahead of the line-up: 104m, just out of sight */
#define SPREAD     106         /* metres between them at the start */
#define ITS_EACH   (PUFF_EACH + PUFF_EACH / 2)         /* its dust is thinner than ours */
#define KEEP_OFF   100         /* metres: any closer to the one in front and it follows at that one's speed */
#define SEE_AHEAD  (92 * 128)
#define SEE_BEHIND (13 * 128)  /* show_rival stops sooner, once it's off the bottom of the screen */

typedef struct {
    s32 at;                    /* how far round the race, 1/128 m */
    u16 near;                  /* from 30m behind us to 100m ahead */
    u16 lap, seg;              /* lap: 0 is the first */
    s16 on;                    /* along this piece, 1/4096 m */
    s16 v, sv;                 /* speed along and across the course, 1/4096 m per step */
    s32 side;                  /* from the middle, 1/4096 m */
    s16 home;                  /* where across the road it likes to drive, 1/128 m */
    s16 skew, turn;            /* knocked round: its angle to the course, and how fast that's changing */
    u16 spin, look;            /* look: which livery */
    u16 dirt;                  /* as ours: for its dust */
} Rival;
static Rival rivals[RIVALS];
static s32 seen_at;            /* the one we can see: how far ahead, 1/128 m */
static Rival *seen;
static Ground its_ground;      /* for its dust */
static s16 rival_z;            /* how far it is from the camera, 1/128 m */
static u16 my_place;           /* 1-8 */

static __attribute__((noinline)) void line_up(void) {
    static const s16 homes[4] = { 180, -180, 60, -240 };
    seen = 0; my_place = RIVALS + 1;
    if (!split_on) no_puffs(1);
    pictured = 0; half[0] = half[1] = 0;                         /* no pictures left over from the last race */
    for (u16 i = 0; i < RIVALS; i++) {
        Rival *r = &rivals[i];
        u16 from = FIRST + (mulu(i, SPREAD) >> 2), k = from;
        r->lap = 0; while (k >= co->n) { k -= co->n; r->lap++; }
        r->at = (s32)from << 9;
        r->seg = k; r->on = 0; r->v = r->sv = 0; r->skew = r->turn = 0; r->spin = r->dirt = 0; r->look = i & 1; r->near = 1;
        r->home = homes[i & 3]; r->side = (s32)r->home << 5;
    }
}

/* how far round the race, 1/128 m */
static s32 far_round(u16 laps, u16 s, s16 on) { return ((s32)(mulu(laps, co->n) + s) << 9) + on; }
static s32 my_way(void) { return far_round(rounds, seg, along); }
static s32 its_way(const Rival *r) { return far_round(r->lap, r->seg, r->on >> 5); }

static u16 passing(void) { return seen != 0; }
static inline s16 positive(s16 a) { return a < 0 ? -a : a; }

/* We've met. Treat both as boxes lined up with the course, ours as wide and long as its angle makes it.
   Whichever way they overlap least is the way they hit. They're pushed apart, and swap speed by weight:
   MASS is ours, in eighths of the two together. A push away from a car's middle also turns it; KNOK is how
   much it turns the rival. */
static u16 rival_car(const Rival *r) { u16 c = next_car(car); return r->look ? next_car(c) : c; }       /* the main CPU has the same rule for its colours */

static void touch(Rival *r, s16 dz) {                            /* dz: how far ahead it is, 1/128 m */
    if (high - floor_y > 78000) return;                          /* we're over the top of it: 1.2m */
    const Seg *s = &co->seg[seg];
    s16 a = sn(s->head), b = cs(s->head), c = positive(cs(heading - s->head)), d = positive(sn(heading - s->head));
    s16 dx = (s16)(r->side >> 5) - lat;
    const Model *us = body, *it = &models[rival_car(r)];
    s16 oz = ((muls(c, us->half_l) + muls(d, us->half_w)) >> 14) + it->half_l - positive(dz), ox = ((muls(c, us->half_w) + muls(d, us->half_l)) >> 14) + it->half_w - positive(dx);
    if (oz <= 0 || ox <= 0) return;
    s16 wx = vx >> 4, wz = vz >> 4;
    u16 across = ox < oz;
    s16 mine = my[T_MASS], theirs = 8 - mine;                   /* who gets how much of it: the lighter one gets more */
    s16 way = (across ? dx : dz) < 0 ? -1 : 1, over = across ? ox : oz;
    s16 closing = across ? ((muls(wx, b) - muls(wz, a)) >> 14) - r->sv : ((muls(wx, a) + muls(wz, b)) >> 14) - r->v;
    if (way < 0) closing = -closing;
    s16 hit = closing > 0 ? closing + (closing >> 2) : 0;        /* they bounce a little */
    s16 dv = muls(hit, mine) >> 3, me = muls(hit, theirs) >> 3, move = (muls(over, mine) >> 3) + 1, back = muls(over, theirs) >> 3;
    if (way < 0) { dv = -dv; me = -me; move = -move; back = -back; }
    s16 kick = muls(muls(dv, across ? -dz : dx) >> 7, val[T_KNOK]) >> 3;
    kick += r->turn; r->turn = kick > 1100 ? 1100 : kick < -1100 ? -1100 : kick;
    if (across) { r->sv += dv; r->side += (s32)move << 5; }
    else {
        r->v += dv;
        s16 on = move + (r->on >> 5);                            /* stay on this piece: near enough */
        r->on = on < 0 ? 0 : on > 511 ? 16383 : on << 5;
    }
    if (rolling) return;
    if (across) {
        vx -= muls(b, me) >> 10; vz += muls(a, me) >> 10;
        px -= muls(b, back) >> 9; pz += muls(a, back) >> 9;
    } else {
        vx -= muls(a, me) >> 10; vz -= muls(b, me) >> 10;
        px -= muls(a, back) >> 9; pz -= muls(b, back) >> 9;
    }
    turning += muls(me, across ? -dz : dx) >> 9;                 /* the driver catches most of it */
    if (hit > 40) knock(60 + (hit >> 2));
    if (hit > 150) splash = 3;
}

/* One step. The one near us moves every step; the rest take turns, four steps at once. */
static __attribute__((noinline)) void drive_rivals(void) {
    s32 me = my_way(), nearest = 0x7FFFFFFF, front = 0x7FFFFFFF;
    s16 front_v = 0;
    static u16 beat;
    u16 place = 1;
    beat++;
    move_puffs(1, &its_ground);
    const Rival *last_seen = seen;                               /* after the finish only the one in sight is left, till it's out of sight */
    seen = 0;
    if (finished && !last_seen) return;
    for (s16 i = RIVALS - 1; i >= 0; i--) {                      /* the leader first, as each follows the one in front */
        Rival *r = &rivals[i];
        if (finished && r != last_seen) continue;
        if (r->at > me) place++;
        u16 n = r->near ? 0 : 2;                                 /* 1 or 4 steps, as a shift */
        if (n && ((beat + i) & 3)) { front = r->at; front_v = r->v; continue; }
        const Seg *s = &co->seg[r->seg];
        s32 at = its_way(r), ahead = at - me;
        r->at = at; r->near = ahead < 100 * 128 && ahead > -30 * 128;
        s16 line = r->home;

        /* flat out it does about 88km/h, the leader a little more; less for a bend coming up */
        u16 k = r->seg + 3; if (k >= co->n) k -= co->n;
        s16 bend = positive(co->seg[k].head - s->head), want = 2000 + mulu(i, 12) - (bend >> 3) - (bend >> 4);
        if (want < 1100) want = 1100;
        want = muls(want, pace_on[s->side]) >> 5;
        s16 out = r->side >> 5;
        if (out > edge || out < -edge) want -= want >> 2;        /* on the grass */
        if (front - at < KEEP_OFF * 128 && want > front_v) want = front_v;
        if (r->skew > 3000 || r->skew < -3000) want >>= 1;       /* sideways */
        if (ahead < 0 && ahead > -1800 && r->v > speed) {        /* coming up behind us: go round */
            s16 gap = out - lat;
            if (gap > -330 && gap < 330) {
                line = gap > 0 ? lat + 340 : lat - 340;
                if (line > edge - 100) line = lat - 340;
                if (line < 100 - edge) line = lat + 340;
            }
        }
        if (finished) {                                          /* it moves over and drops back */
            line = -260; want = speed > 1400 ? speed - (speed >> 2) - (speed >> 3) : 875;
        }
        s16 more = want - r->v;
        if (n) {                                                 /* nobody's looking */
            r->v += more > 48 ? 48 : more < -104 ? -104 : more;
            r->side = (s32)r->home << 5; r->sv = r->skew = r->turn = 0;
            r->on += r->v << 2;
            goto moved;
        }
        more = more > 12 ? 12 : more < -26 ? -26 : more;
        r->v += more;
        if (ahead < 60 * 128) {                                  /* its dust: speeding up or slowing down, and the bend it's in */
            const Seg *t = r->seg + 1 == co->n ? co->seg : s + 1;
            u16 hard = (size(more) << 4) + size(muls(muls((s16)(t->head - s->head), r->v) >> 14, r->v) >> 9) + (size(r->skew) >> 4);
            if (hard > 70) { r->dirt += mulu(hard - 70, out > edge || out < -edge ? 16 : looks[s->side]->dust) >> 4; if (r->dirt > ITS_EACH) r->dirt = ITS_EACH; }
        }

        s16 to = (line - out) << 1;
        to = to > 220 ? 220 : to < -220 ? -220 : to;
        r->sv += (to - r->sv) >> 4;
        if (r->skew | r->turn) {                                 /* swung round: it slides off that way till it's caught it */
            r->turn -= (r->turn >> 4) + (r->skew >> 7);
            if (positive(r->turn) < 16) r->turn = 0;
            r->skew += r->turn;
            r->skew -= r->skew >> 5;
            if (positive(r->skew) < 32) r->skew = 0;
            r->side += muls(sn(r->skew), r->v) >> 15;
        }
        r->side += r->sv;
        if (s->gap[0] != 255) {                                  /* the trees */
            s16 wall = (s16)(mulu(s->gap[r->side > 0], val[T_GAP]) << 2) + 20, at_side = r->side >> 5;
            if (at_side > wall || at_side < -wall) { r->side = (s32)(at_side > 0 ? wall : -wall) << 5; r->sv = -(r->sv >> 1); }
        }
        r->spin += r->v << 3;
        r->on += r->v;
    moved:
        while (r->on < 0 || r->on >= 16384) { r->on -= 16384; if (++r->seg == co->n) { r->seg = 0; r->lap++; } }
        front = at; front_v = r->v;

        if (ahead < SEE_AHEAD && ahead > -SEE_BEHIND) {
            s32 off = ahead < 0 ? -ahead : ahead;
            if (off < nearest) { nearest = off; seen = r; }
            if (off < 600) touch(r, ahead);
        }
    }
    my_place = place;
    if (seen) seen_at = its_way(seen) - me;
}

/* put the one we can see on screen */
static __attribute__((noinline)) void show_rival(void) {
    inf.car[1].show = 0;
    if (!seen) return;
    const Rival *r = seen;
    u16 k = r->seg; s16 on = r->on >> 5, side = r->side >> 5;
    const Seg *s = &co->seg[k], *t = k + 1 == co->n ? co->seg : s + 1;
    s16 dx = (s16)(s->x - cam_x) + (muls(t->x - s->x, on) >> 9) + (muls(cs(s->head), side) >> 14);
    s16 dz = (s16)(s->z - cam_z) + (muls(t->z - s->z, on) >> 9) - (muls(sn(s->head), side) >> 14);
    s16 h = height[k] + (muls(height[t - co->seg] - height[k], on) >> 9);
    s16 z = (muls(dx, view_s) + muls(dz, view_c)) >> 14, x = (muls(dx, view_c) - muls(dz, view_s)) >> 14;
    rival_z = z;
    if (z < 920) return;                                         /* 7.2m from the camera: its roof is off the bottom */
    s16 sc = divu((u32)FOCAL * 128 * 256, z);
    s32 across = muls(x, sc) >> 15;
    s16 y = (hor + (s16)(muls(eye - h, sc) >> 11)) >> 4;
    if (across < -192 || across > 192) return;
    s16 sx = 160 + (s16)across;

    s16 tall = 8, hid = hidden((s16)seen_at, h);                 /* behind a crest? */
    if (hid > (sc >> 8) + (sc >> 10)) return;                    /* all of it: 1.3m */
    if (hid > 1) tall = (32 + (sc >> 9) - hid + 4) >> 3;
    Pose *p = &pose[1];
    u16 head = s->head + (s16)(muls((s16)(t->head - s->head), on) >> 9);
    p->yaw = head + r->skew + r->sv * 4 - yaw - direction(x, z);         /* seen from the side when off to one side */
    p->cam = direction(eye - h, z);
    p->pitch = muls(height[t - co->seg] - height[k], 20) - muls(slope, 8);
    p->roll = lean();
    p->spin = r->spin; p->steer = -r->turn * 4; p->size = sc - (muls(sc, 5) >> 6);
    if (p->size > 8191) p->size = 8191;
    p->model = rival_car(r);
    p->dive = 0; p->hang = 0;
    inf.car[1].x = sx - 32; inf.car[1].y = y - 32 - (sc >> 9); inf.car[1].shade_y = y - 16;
    inf.car[1].tall = tall; inf.car[1].over = seen_at < 0;
    inf.car[1].show = 1;
    inf.look = r->look; inf.mist[0] = co->roof == NIGHT ? unlit(x, z) : mist(sc);
    draw_these |= 2; rival_now = r;
    u16 h_ = head + r->skew;
    its_ground.wide = sc; its_ground.deep = divs(muls(eye - h, sc), z);
    ground_by(&its_ground, muls(sn(h_), r->v) >> 14, muls(cs(h_), r->v) >> 14);
    if (r->dirt >= ITS_EACH) {
        seen->dirt = 0;
        u16 mask = wheels_seen(p->yaw) & drives[p->model];
        if (!mask) return;
        do its_dust.wheel = (its_dust.wheel + 1) & 3; while (!(mask >> its_dust.wheel & 1));
        puff_from(1, &its_dust, its_dust.wheel, &models[p->model], p->yaw, &its_ground, side > edge || side < -edge ? 1 : looks[s->side]->is == TARMAC ? 2 : 0);
    }
}
