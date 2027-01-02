// The Mega Drive's FM chip (YM2612), one sample at a time, at its own rate (PAL: 7600489 / 144 Hz).
// Checked sample for sample against Genesis Plus GX by tools/sound/check.sh. Not done: channel 3's special mode, timers, the DAC.
const YM_RATE = 7600489 / 144;
class YM2612 {
  constructor() {
    const T = YM2612;
    if (!T.pow) {
      T.pow = new Int32Array(13 * 256); T.sin = new Int32Array(1024);
      for (let x = 0; x < 256; x++) {
        let n = Math.floor(65536 / Math.pow(2, (x + 1) / 256)) >> 4; n = ((n >> 1) + (n & 1)) << 2;
        for (let i = 0; i < 13; i++) T.pow[x + i * 256] = n >> i;
      }
      for (let i = 0; i < 1024; i++) {
        const m = Math.sin((i * 2 + 1) * Math.PI / 1024); const n = Math.floor(2 * 256 * Math.log2(1 / Math.abs(m)) );
        T.sin[i] = (((n >> 1) + (n & 1)) << 1) | (m >= 0 ? 0 : 1);
      }
      // how much the envelope moves on each of 8 ticks, for rates 0-63
      const pat = [[0,1,0,1,0,1,0,1],[0,1,0,1,1,1,0,1],[0,1,1,1,0,1,1,1],[0,1,1,1,1,1,1,1]];
      T.inc = []; T.shift = [];
      for (let r = 0; r < 128; r++) {
        const q = Math.min(r, 63), hi = q >> 2, lo = q & 3;
        T.shift[r] = Math.max(0, 11 - hi);
        T.inc[r] = q < 2 ? Array(8).fill(0) : hi === 15 ? Array(8).fill(8) : pat[lo];
      }
      const two = [[1,1,1,1,1,1,1,1],[1,1,1,2,1,1,1,2],[1,2,1,2,1,2,1,2],[1,2,2,2,1,2,2,2]];
      for (let r = 48; r < 60; r++) T.inc[r] = two[r & 3].map(v => v << ((r >> 2) - 12));
      const d = [[0,0,0,0,1,1,1,1,1,1,1,1,2,2,2,2,2,3,3,3,4,4,4,5,5,6,6,7,8,8,8,8],
                 [1,1,1,1,2,2,2,2,2,3,3,3,4,4,4,5,5,6,6,7,8,8,9,10,11,12,13,14,16,16,16,16],
                 [2,2,2,2,2,3,3,3,4,4,4,5,5,6,6,7,8,8,9,10,11,12,13,14,16,17,19,20,22,22,22,22]];
      T.det = [Array(32).fill(0), ...d]; for (let i = 0; i < 4; i++) T.det[i + 4] = T.det[i].map(v => -v);
      const top = [[0,0,0,0,0,0,0,0],[0,0,0,0,4,4,4,4],[0,0,0,4,4,4,8,8],[0,0,4,4,8,8,12,12],[0,0,4,8,8,8,12,16],[0,0,8,12,16,16,20,24],[0,0,16,24,32,32,40,48],[0,0,32,48,64,64,80,96]];
      T.pm = (fn, depth, step) => { // vibrato: each of the note's top 7 bits adds half what the bit above does
        const s = step & 7, k = (step & 8) ? 7 - s : s; let v = 0;
        for (let b = 0; b < 7; b++) if ((fn >> (4 + b)) & 1) v += top[depth][k] >> (6 - b);
        return (step & 16) ? -v : v;
      };
    }
    this.ch = Array.from({ length: 6 }, () => ({ alg: 0, fb: 0, fn: 0, blk: 0, kc: 0, L: 1, R: 1, ams: 8, pms: 0, o0: 0, o1: 0, mem: 0, out: 0, dirty: 1,
      op: Array.from({ length: 4 }, () => ({ dt: 0, mul: 1, tl: 0, ks: 3, ar: 0, d1: 0, d2: 0, rr: 34, sl: 0, am: 0, ssg: 0, inv: 0, key: 0, st: 0, vol: 1023, ph: 0, inc: 0, r: 0 })) }));
    this.cnt = 0; this.tick = 0; this.lfo = 0; this.lt = 0; this.ln = 0; this.LAM = 126; this.LPM = 0; this.latch = 0; this.ladder = true; this.l = 0; this.r = 0;
  }
  // part 0 or 1, register, value: the same writes the game makes
  write(part, a, v) {
    if (a < 0x30) {
      if (a === 0x22) { if (v & 8) this.lfo = [108, 77, 71, 67, 62, 44, 8, 5][v & 7]; else { this.lfo = this.lt = this.ln = this.LPM = 0; this.LAM = 126; } }
      if (a === 0x28 && (v & 3) !== 3) { const c = this.ch[(v & 3) + (v & 4 ? 3 : 0)]; [0, 1, 2, 3].forEach(i => this.key(c.op[i], v & (16 << i))); }
      return;
    }
    const n = a & 3; if (n === 3) return;
    const c = this.ch[n + part * 3], s = [0, 2, 1, 3][(a >> 2) & 3], o = c.op[s]; // the registers go 1, 3, 2, 4
    const rate = x => x & 31 ? 32 + ((x & 31) << 1) : 0;
    switch (a >> 4) {
      case 3: o.dt = (v >> 4) & 7; o.mul = (v & 15) ? (v & 15) * 2 : 1; c.dirty = 1; break;
      case 4: o.tl = (v & 127) << 3; break;
      case 5: o.ar = rate(v); o.ks = 3 - (v >> 6); c.dirty = 1; break;
      case 6: o.d1 = rate(v); o.am = v >> 7; break;
      case 7: o.d2 = rate(v); break;
      case 8: o.sl = (v >> 4) === 15 ? 31 * 32 : (v >> 4) * 32; if (o.st === 3 && o.vol >= o.sl) o.st = 2; o.rr = 34 + ((v & 15) << 2); break;
      case 9: o.ssg = v & 15; break;
      case 10:
        if (((a >> 2) & 3) === 1) this.latch = v & 63;
        else if (((a >> 2) & 3) === 0) { c.fn = ((this.latch & 7) << 8) | v; c.blk = this.latch >> 3; c.kc = (c.blk << 2) | [0,0,0,0,0,0,0,1,2,3,3,3,3,3,3,3][c.fn >> 7]; c.dirty = 1; }
        break;
      case 11:
        if (((a >> 2) & 3) === 0) { c.alg = v & 7; c.fb = (v >> 3) & 7; }
        else if (((a >> 2) & 3) === 1) { c.L = v >> 7; c.R = (v >> 6) & 1; c.ams = [8, 3, 1, 0][(v >> 4) & 3]; c.pms = v & 7; }
    }
  }
  start(o) { if (o.ar + o.r < 94) o.st = o.vol <= 0 ? (o.sl === 0 ? 2 : 3) : 4; else { o.vol = 0; o.st = o.sl === 0 ? 2 : 3; } }
  key(o, on) {
    if (on) { if (!o.key) { o.ph = 0; o.inv = 0; this.start(o); } o.key = 1; }
    else { if (o.key && o.st > 1) { o.st = 1; if (o.ssg & 8) { if (o.inv ^ (o.ssg & 4)) o.vol = (0x200 - o.vol) & 1023; if (o.vol >= 0x200) { o.vol = 1023; o.st = 0; } } } o.key = 0; }
  }
  env(o) { return ((o.ssg & 8) && (o.inv ^ (o.ssg & 4)) && o.st > 1 ? (0x200 - o.vol) & 1023 : o.vol) + o.tl; }
  osc(o, pm, am) {
    const e = this.env(o) + (o.am ? am : 0); if (e >= 832) return 0;
    const s = YM2612.sin[((o.ph >>> 10) + pm) & 1023], p = (e << 2) + (s >> 1);
    if (p >= 13 * 256) return 0;
    return s & 1 ? -YM2612.pow[p] : YM2612.pow[p];
  }
  tune(c) {
    const f = (c.fn << c.blk) >> 1;
    for (const o of c.op) { o.inc = (((f + YM2612.det[o.dt][c.kc]) & 0x1FFFF) * o.mul) >> 1; o.r = c.kc >> o.ks; }
    c.dirty = 0;
  }
  ssg(o) {
    if (!(o.ssg & 8) || o.vol < 0x200 || o.st <= 1) return;
    if (o.ssg & 1) { if (o.ssg & 2) o.inv = 4; if (o.st !== 4 && !(o.inv ^ (o.ssg & 4))) o.vol = 1023; }
    else { if (o.ssg & 2) o.inv ^= 4; else o.ph = 0; if (o.st !== 4) this.start(o); }
  }
  move(o) {
    const base = [0, o.rr, o.d2, o.d1, o.ar][o.st]; if (!o.st) return;
    const q = base + o.r, sh = YM2612.shift[q < 32 ? 0 : q - 32]; if (this.cnt & ((1 << sh) - 1)) return;
    const i = q < 32 ? 0 : YM2612.inc[q - 32][(this.cnt >> sh) & 7];
    if (o.st === 4) { if (q < 94) o.vol += (~o.vol * i) >> 4; if (o.vol <= 0) { o.vol = 0; o.st = o.sl === 0 ? 2 : 3; } return; }
    if (o.ssg & 8) { if (o.vol < 0x200) o.vol += 4 * i; if (o.st === 1 && o.vol >= 0x200) { o.vol = 1023; o.st = 0; } }
    else { o.vol += i; if (o.st !== 3 && o.vol >= 1023) { o.vol = 1023; if (o.st === 1) o.st = 0; } }
    if (o.st === 3 && o.vol >= o.sl) o.st = 2;
  }
  // works out one sample; the answer is in l and r (about -50000 to 50000 with all six going)
  step() {
    let L = 0, R = 0;
    for (const c of this.ch) {
      if (c.dirty) this.tune(c);
      const [a, b, d, e] = c.op, am = this.LAM >> c.ams;
      for (const o of c.op) if (o.ssg) this.ssg(o);
      let m = c.fb ? (c.o0 + c.o1) >> (10 - c.fb) : 0;
      const mask = -32, g = c.alg, M = c.mem;
      let A = this.osc(a, m, am); if (g === 7) A &= mask; c.o0 = c.o1; c.o1 = A;
      // operator 3 is worked out before 2, and hears 2 a sample late
      let m3 = g < 3 ? M : g === 5 ? M : 0;
      const D = this.osc(d, m3 >> 1, am), m2 = (g === 0 || g === 3 || g === 4 || g === 5 || g === 6) ? A : 0;
      const B = this.osc(b, m2 >> 1, am);
      let m4 = g < 5 ? D : g === 5 ? A : 0; if (g === 2) m4 += A; if (g === 3) m4 += M;
      const E = this.osc(e, m4 >> 1, am) & mask;
      c.mem = g === 1 ? A + B : g === 5 ? A : g < 4 ? B : 0;
      let o = E; if (g >= 4) o += B & mask; if (g >= 5) o += D & mask; if (g === 7) o += A;
      o = o > 8191 ? 8191 : o < -8192 ? -8192 : o; c.out = o;
      if (c.L) L += o; if (c.R) R += o;
      if (this.ladder) { if (o < 0) { L -= (4 - c.L) << 5; R -= (4 - c.R) << 5; } else { L += 128; R += 128; } }
      const v = c.pms ? YM2612.pm(c.fn, c.pms, this.LPM) : 0;
      if (v) { const f = ((((c.fn << 1) + v) & 0xFFF) << c.blk) >> 2; for (const q of c.op) q.ph += (((f + YM2612.det[q.dt][c.kc]) & 0x1FFFF) * q.mul) >> 1; }
      else for (const q of c.op) q.ph += q.inc;
      for (const q of c.op) q.ph &= 0xFFFFF;
    }
    if (this.lfo && ++this.lt >= this.lfo) { this.lt = 0; this.ln = (this.ln + 1) & 127; this.LAM = (this.ln < 64 ? this.ln ^ 63 : this.ln & 63) << 1; this.LPM = this.ln >> 2; }
    if (++this.tick >= 3) { this.tick = 0; if (++this.cnt === 4096) this.cnt = 1; for (const c of this.ch) for (const o of c.op) this.move(o); }
    this.l = L; this.r = R;
  }
}
// A patch: { alg, fb, ams, pms, lfo, op: [4 of { mul, dt, tl, ks, ar, am, dr, sr, rr, sl, ssg }] } as the registers want it
const patchWrites = (p, ch) => {
  const part = ch > 2 ? 1 : 0, c = ch % 3, w = [[part, 0xB0 + c, p.fb << 3 | p.alg], [part, 0xB4 + c, 0xC0 | (p.ams || 0) << 4 | (p.pms || 0)]];
  p.op.forEach((o, i) => { const s = c + [0, 8, 4, 12][i];
    w.push([part, 0x30 + s, o.dt << 4 | o.mul], [part, 0x40 + s, o.tl], [part, 0x50 + s, o.ks << 6 | o.ar], [part, 0x60 + s, (o.am || 0) << 7 | o.dr], [part, 0x70 + s, o.sr], [part, 0x80 + s, o.sl << 4 | o.rr], [part, 0x90 + s, o.ssg || 0]); });
  return w;
};
// MIDI note (60 is middle C, fractions allowed) to the chip's pitch writes
const noteWrites = (n, ch) => {
  let hz = 440 * Math.pow(2, (n - 69) / 12), b = 0, f = hz * (1 << 21) / YM_RATE; // fn = hz * 2^21 / rate / 2^block
  while (f / (1 << b) >= 1300 && b < 7) b++;
  f = Math.min(2047, Math.round(f / (1 << b))); const part = ch > 2 ? 1 : 0, c = ch % 3;
  return [[part, 0xA4 + c, b << 3 | f >> 8], [part, 0xA0 + c, f & 255]];
};
if (typeof module !== 'undefined') module.exports = { YM2612, YM_RATE, patchWrites, noteWrites };
