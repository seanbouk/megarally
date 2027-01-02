/* Sub CPU: hitting the boxes, boards and tyres beside the road. Included by sub.c; props.h draws them.
   Each is a box, and so are we, as wide and long as our angle to it makes us. We're pushed out the shortest way. Tyres are soft: they take most of
   the speed and never spin us. Anything else, hit hard along its side, is a flat spin, like the trees. */
static void solid(const Solid *o) {
    s16 dx = (px >> 5) - o->x, dz = (pz >> 5) - o->z, a = sn(o->head), b = cs(o->head);
    s16 on = (muls(dx, a) + muls(dz, b)) >> 14, off = (muls(dx, b) - muls(dz, a)) >> 14;
    s16 c = size(cs(heading - o->head)), d = size(sn(heading - o->head));
    s16 deep_on = ((muls(c, body->half_l) + muls(d, body->half_w)) >> 14) + o->l - size(on), deep_off = ((muls(c, body->half_w) + muls(d, body->half_l)) >> 14) + o->w - size(off);
    if (deep_on <= 0 || deep_off <= 0) return;
    if (o->soft && high - floor_y > 72000) return;               /* over the top of them */
    u16 across = deep_off < deep_on;
    s16 over = across ? deep_off : deep_on, way = across ? off : on;
    if (!across) { s16 t = a; a = b; b = t; } else a = -a;       /* (b, a): the way out, across or along it */
    if (way < 0) { a = -a; b = -b; }
    if (over > 64) over = 64;
    px += muls(b, over) >> 9; pz += muls(a, over) >> 9;
    s16 wx = vx >> 4, wz = vz >> 4, in = -((muls(wx, b) + muls(wz, a)) >> 14), by = (muls(wx, a) - muls(wz, b)) >> 14;
    if (in <= 0) return;                                         /* already on its way out */
    if (rolling) { roll_way = direction(wx + (muls(b, in) >> 13), wz + (muls(a, in) >> 13)); roll_sp -= roll_sp >> 2; return; }
    s16 dv = in + (o->soft ? in >> 3 : (in * 3) >> 3) + 30, scrub = o->soft ? in : in >> 1;
    if (scrub > size(by)) scrub = size(by);
    if (by > 0) scrub = -scrub;                                  /* and it drags along it */
    vx += (muls(b, dv) + muls(a, scrub)) >> 10; vz += (muls(a, dv) - muls(b, scrub)) >> 10;
    if (in > 60) { splash = 4; knock(80 + (in >> (o->soft ? 3 : 2))); }
    if (spinning) return;
    u16 right = (muls(cs(heading), b) - muls(sn(heading), a)) < 0;             /* the way out is to our left: it's on our right */
    if (!o->soft && val[T_SPIN] && in > (s16)mulu(val[T_SPIN], 41) && size(by) > SPIN_SPEED) {
        spinning = SPIN_STEPS;
        to_turn = (right ? 65536 : -65536) - (s32)(s16)(heading - co->seg[seg].head);
    } else {
        s16 push = (in >> 1) + 60;
        if (push > 500) push = 500;
        turning = right ? -push : push;
    }
}
static __attribute__((noinline)) void solids(void) {
    if (!val[T_BITS]) return;
    u16 i = FIRST_OF(2);
    for (const Solid *o = &by_road->solid[i]; i < by_road->solids && (s16)(o->seg - seg) < 4; i++, o++) if (val[T_BITS] >> o->soft & 1) solid(o);
}
