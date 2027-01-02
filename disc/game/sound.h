/* Sub CPU: engines, tyres and knocks, on the Mega CD's sample chip. Included by sub.c.
   Everything is in the chip's own memory from the start (sounds.bin), and the engine is set every frame, the tyres and the rival in turns: all of it every frame, in C, took 1.3ms, and that cost dropped frames. It's the workbench's drive
   (tools/sound/engine/lab.js, frame()) done in whole numbers; the sounds and most of the numbers come from there (sounds.h, by tools/sound/bake.js).
   The cars have no gears: the ones you hear are made up here from the speed, and change nothing. */
#include "sounds.h"
extern const u8 sound_data[];              /* sub_crt.s */
#define CHIP(r) (*(volatile u8 *)(0xFF0001 + (r) * 2))
enum { C_ENV, C_PAN, C_STEPL, C_STEPH, C_LOOPL, C_LOOPH, C_START, C_CTRL, C_OFF };
#define SETTLE __asm__ volatile("nop\n nop\n nop\n nop")          /* the chip needs a moment after each write */
static inline __attribute__((always_inline)) void put_chip(u16 r, u8 v) { CHIP(r) = v; SETTLE; }

#define LEAN __attribute__((noinline, optimize("Os")))            /* smaller is quicker here: at -O2 the engine took half as long again, moving things on and off the stack */
/* voices. One player: as here. Two: four each, his engine on and off power, his tyres, his knocks */
enum { V_ON, V_OFF, V_AIR, V_RIVAL, V_ROLL, V_SLIDE, V_SQUEAL, V_KNOCK };
static struct { u8 loud, pan; u16 step; } voice[8];              /* pan: left, and right << 4, 15 at most. step: 2048 plays it at 32552 a second */
void put_voices(const void *v, u16 first, u16 count);            /* sub_crt.s */
static u16 playing[8];
static u8 voices_off = 0xFF;

static void hush(void) {
    put_chip(C_OFF, voices_off = 0xFF);
    for (u16 i = 0; i < 8; i++) { playing[i] = S_NONE; voice[i].loud = voice[i].pan = voice[i].step = 0; }
    put_voices(voice, 0, 8);
}
static void sound_setup(void) {
    const u8 *p = sound_data;
    put_chip(C_OFF, 0xFF);
    for (u16 bank = 0; bank < 16; bank++) {                      /* 4KB at a time, every other byte */
        put_chip(C_CTRL, 0x80 | bank);
        volatile u8 *to = (volatile u8 *)0xFF2001;
        for (u16 pages = 0; pages < 16; pages++) {
            u16 ours = bank * 16 + pages < SOUND_PAGES;
            for (u16 i = 0; i < 256; i++, to += 2) *to = ours ? *p++ : 0xFF;       /* 255: stop */
        }
    }
    hush();
}
static __attribute__((noinline)) void begin(u16 n, u16 sound) {  /* from its start, or S_NONE. The voice's other numbers should be sent after this */
    put_chip(C_OFF, voices_off |= 1 << n);
    playing[n] = sound;
    if (sound == S_NONE) return;
    u16 l = sound_at[sound].loop;
    put_chip(C_CTRL, 0xC0 | n); put_chip(C_START, sound_at[sound].page); put_chip(C_LOOPL, l); put_chip(C_LOOPH, l >> 8);
    put_chip(C_OFF, voices_off &= ~(1 << n));
}
#define ON_LOOP(n, sound) do { if (playing[n] != (sound)) begin(n, sound); } while (0)

static const s16 gearing[5] = { 903, 590, 426, 326, 256 };       /* of 256: the revs at a speed, against top gear's */
u16 flutter;
typedef typeof(engines[0]) Engine;
/* The engine, moved on a frame of n steps, with its gears and turbo; and how high and loud its two voices are. 1: it's just changed up. In sub_crt.s, as it's every frame:
   GCC's took nearly three times as long. It only eases towards things once a frame, however late we are: doing it n times made the next frame late as well */
u16 rev(const Engine *e, u16 n, void *voices);
static LEAN void set_ratio(const Engine *e) { ear.ratio = divu(mulu(gearing[ear.gear], e->red), 1900 + mulu(my[T_PUSH], 70)); }      /* that's near enough its top speed on the flat */

static LEAN void hear_tyres(u16 v0) {
    typeof(&tyre_noise[0]) t = &tyre_noise[under];
    const s16 fast = size(speed), slid = ear.slide < 0 ? 0 : ear.slide;
    const u16 roll = flying ? 0 : fast > 2048 ? 256 : fast >> 3, wave = sn(flutter * 1877) >> 9;
    u16 rolls = mulu(t->roll, roll) >> 8, slides = slid > 3 ? mulu(mulu(t->slide, slid) >> 8, roll) >> 8 : 0, cries = 0;
    s16 cry = slid + (slid >> 1) - 77;
    if (cry > 0 && t->squeal) cries = mulu(mulu(t->squeal, cry > 256 ? 256 : cry) >> 8, roll) >> 8;
    u16 rolling_step = mulu(t->step, 192 + (roll >> 1)) >> 8, slide_step = slides ? mulu(t->step, 346 + wave) >> 8 : t->step, cry_step = cries ? mulu(SQUEAL_STEP, 218 + (slid >> 2) + (slid >> 4) + (wave >> 1)) >> 8 : SQUEAL_STEP;
    if (split_on) {                                              /* one voice for the tyres: whichever's loudest */
        typeof(&voice[0]) v = &voice[v0 + 2];
        u16 what = cries > slides ? S_SQUEAL : t->loop;
        v->loud = cries > slides ? cries : slides > rolls ? slides : rolls; v->step = cries > slides ? cry_step : slides > rolls ? slide_step : rolling_step;
        ON_LOOP(v0 + 2, what);
        return;
    }
    voice[V_ROLL].loud = rolls; voice[V_ROLL].step = rolling_step; ON_LOOP(V_ROLL, t->loop);
    voice[V_SLIDE].loud = slides; voice[V_SLIDE].step = slide_step; ON_LOOP(V_SLIDE, t->loop);
    voice[V_SQUEAL].loud = cries; voice[V_SQUEAL].step = cry_step; if (cries) ON_LOOP(V_SQUEAL, S_SQUEAL);
}
/* A knock starts again only if it's harder than the last, or that's had a moment to be heard: leaning on something knocks every step */
static LEAN void hear_knock(u16 k, u16 shift) {
    u16 what = S_NONE;
    if (knocked && (ear.said > 10 || knocked > ear.said_loud)) {
        what = S_BANG; voice[k].loud = ear.said_loud = knocked > 230 ? 230 : knocked; voice[k].step = BANG_STEP + 60 - (ear.said_loud >> 2);
    } else if (shift && ear.said > 12) { what = S_GEAR; voice[k].loud = 110; voice[k].step = GEAR_STEP; ear.said_loud = 0; }
    else if (ear.said <= 45 || playing[k] == S_NONE) return;
    begin(k, what); ear.said = 0;
    if (what != S_NONE) put_voices(&voice[k], k, 1);
}
static LEAN void hear_start(u16 v0) {
    typeof(&voice[0]) v = &voice[v0];
    for (u16 i = 0; i < (split_on ? 4 : 8); i++) v[i].pan = split_on ? who ? 0xF2 : 0x2F : 0xFF;
    begin(v0, car * 2); begin(v0 + 1, car * 2 + 1);
}
static LEAN void hear_air(const Engine *e) {
    typeof(&ear) const x = &ear;
    typeof(&voice[0]) v = &voice[V_AIR];
    if (x->puff) { u16 loop = tyre_noise[under].loop; ON_LOOP(V_AIR, loop); v->loud = sneeze[x->puff - 1]; v->step = 1887 - x->puff * 31; }
    else if (e->air == 2) { ON_LOOP(V_AIR, S_SUPER); v->loud = mulu(e->whine, 20 + (voice[V_ON].loud >> 2)) >> 8; v->step = 138 + (x->rpm >> 3) + (x->rpm >> 4) + (x->rpm >> 6); }
    else { u16 a = x->air < 0 ? 0 : x->air; ON_LOOP(V_AIR, S_TURBO); v->loud = mulu(e->whine, mulu(a, a + 64) >> 8) >> 8; v->step = 440 + a * 6 + (a >> 2) + (a >> 3); }
}
/* The car being moved, after n steps of it. turn: 1 its turbo, 2 its tyres, 3 both. The engine is done every time */
static LEAN void hear(u16 n, u16 turn) {
    const Engine *e = &engines[car];
    u16 v0 = 0, count = 2;
    if (split_on && who) v0 = 4;
    if (!ear.ratio) set_ratio(e);
    const u16 shift = rev(e, n, &voice[v0]);
    if (playing[v0] == S_NONE) hear_start(v0);
    if (turn & 2) { hear_tyres(v0); if (split_on) count = 3; else put_voices(&voice[V_ROLL], V_ROLL, 3); }
    else if (e->air) { hear_air(e); count = 3; }
    put_voices(&voice[v0], v0, count);
    if (ear.said < 200) ear.said += n;
    if (knocked || shift || ear.said > 45) { hear_knock(v0 + (split_on ? 3 : V_KNOCK), shift); knocked = 0; }
}

/* The rival: louder as it comes, from its side, and its pitch drops as it goes by (twice as much as it really would). It can be heard after it's out of sight */
static const Rival *heard;
static u16 near_us;              /* within 32m: it's loud, so keep up with it */
static LEAN void hear_rival(void) {
    if (seen) heard = seen;
    if (!heard) return;
    const Rival *r = heard;
    s32 ahead = its_way(r) - my_way();
    if (ahead > 99 * 128 || ahead < -99 * 128) { heard = 0; near_us = 0; voice[V_RIVAL].loud = 0; goto send; }
    const u16 c = rival_car(r);
    s16 z = ahead, x = (s16)(r->side >> 5) - lat, az = size(z), ax = size(x), d = az > ax ? az + ((ax * 3) >> 3) : ax + ((az * 3) >> 3);
    if (d < 64) d = 64;
    near_us = d < 32 * 128;
    u16 revs = 90 + (mulu(size(r->v), 13) >> 8); if (revs > 235) revs = 235;
    s16 step = mulu(mulu(engines[c].red >> 2, revs) >> 6, engines[c].on) >> 16;
    s16 going = muls(r->v - speed, divs((s32)z << 8, d)) >> 8;     /* away from us, 1/4096 m a step */
    if (going > 5000) going = 5000;
    if (going < -5000) going = -5000;
    step -= muls(step, muls(going, 299) >> 6) >> 16;
    u16 side = divs(muls(ax, 30), d); if (side > 13) side = 13;
    u16 away = d >> 6; if (away > 199) away = 199;
    voice[V_RIVAL].step = step; voice[V_RIVAL].loud = rival_loud[away]; voice[V_RIVAL].pan = x > 0 ? 0xF0 | (15 - side) : (15 - side) << 4 | 15;
    ON_LOOP(V_RIVAL, c * 2);
send:
    put_voices(&voice[V_RIVAL], V_RIVAL, 1);
}
