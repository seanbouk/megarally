// The Mega CD's sample chip: eight voices, 64KB, 8 bit, no smoothing between samples. Checked against Genesis Plus GX by tools/sound/check.sh.
const PCM_RATE = 12500000 / 384, PCM_RAM = 65536, PAGE = 256, TAIL = 32; // TAIL: stop bytes after a sound, so a fast voice can't jump over them
class PCM {
  constructor() { this.ram = new Uint8Array(PCM_RAM).fill(255); this.v = Array.from({ length: 8 }, () => ({ on: 0, st: 0, ls: 0, fd: 0, env: 0, pan: 0xFF, at: 0 })); this.l = this.r = 0; }
  // page: where it starts (in 256s), loop: the address it goes back to
  play(n, page, loop) { const v = this.v[n]; v.st = page; v.ls = loop; v.at = page << 19; v.on = 1; }
  stop(n) { this.v[n].on = 0; }
  // rate in samples a second, volume 0-255, left and right 0-15
  set(n, rate, vol, l = 15, r = 15) { const v = this.v[n]; v.fd = Math.max(0, Math.min(65535, Math.round(rate / PCM_RATE * 2048))); v.env = Math.max(0, Math.min(255, Math.round(vol))); v.pan = (r & 15) << 4 | (l & 15); }
  step() {
    let l = 0, r = 0;
    for (const v of this.v) {
      if (!v.on) continue;
      let d = this.ram[(v.at >>> 11) & 65535];
      if (d === 255) { v.at = v.ls << 11; d = this.ram[v.ls]; } else v.at = (v.at + v.fd) % 134217728;
      if (d === 255) continue;
      d = d & 128 ? d & 127 : -(d & 127);
      l += (d * v.env * (v.pan & 15)) >> 5; r += (d * v.env * (v.pan >> 4)) >> 5;
    }
    this.l = l < -32768 ? -32768 : l > 32767 ? 32767 : l; this.r = r < -32768 ? -32768 : r > 32767 ? 32767 : r;
  }
}
// -1..1 to the chip's bytes: a sign and seven bits, and never 255, which means stop
const toByte = x => { const n = Math.max(-127, Math.min(126, Math.round(x * 127))); return n >= 0 ? 128 | n : -n; };
const pages = n => Math.ceil((n + TAIL) / PAGE);

const noise = seed => { let s = seed | 0 || 1; return () => { s ^= s << 13; s ^= s >>> 17; s ^= s << 5; return (s >>> 0) / 2147483648 - 1; }; };
function fft(re, im, inv) {
  const n = re.length;
  for (let i = 1, j = 0; i < n; i++) { let b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { let t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; } }
  for (let w = 2; w <= n; w <<= 1) {
    const a = (inv ? 2 : -2) * Math.PI / w, h = w >> 1;
    for (let k = 0; k < h; k++) { const c = Math.cos(a * k), s = Math.sin(a * k); for (let i = k; i < n; i += w) { const q = i + h, x = re[q] * c - im[q] * s, y = re[q] * s + im[q] * c; re[q] = re[i] - x; im[q] = im[i] - y; re[i] += x; im[i] += y; } }
  }
  if (inv) for (let i = 0; i < n; i++) { re[i] /= n; im[i] /= n; }
}
// puts a circle of sound through a filter given as gain and delay by frequency: the ends still meet, so it loops with no click
function ring(x, secs, H) {
  const n = x.length, re = Float64Array.from(x), im = new Float64Array(n); fft(re, im);
  for (let i = 0; i <= n / 2; i++) { const [a, b] = H(i / secs), p = re[i], q = im[i]; re[i] = p * a - q * b; im[i] = p * b + q * a; if (i && i < n / 2) { re[n - i] = re[i]; im[n - i] = -im[i]; } }
  im[0] = 0; fft(re, im, 1); return re;
}
// reads a circle of sound at any length, dropping what the new rate can't hold
function resize(x, secs, len) {
  const top = len / secs / 2, y = ring(x, secs, f => [f < top * .92 ? 1 : Math.max(0, (top - f) / (top * .08)), 0]), out = new Float64Array(len);
  for (let i = 0; i < len; i++) { const p = i * y.length / len, k = Math.floor(p), t = p - k; out[i] = y[k % y.length] * (1 - t) + y[(k + 1) % y.length] * t; }
  return out;
}
const level = (x, top = .97) => { let m = 1e-9; for (const v of x) m = Math.max(m, Math.abs(v)); return Float64Array.from(x, v => v / m * top); };

// When each cylinder fires, in degrees of the two turns it takes them all to
const FIRING = { '1': [0], '2': [0, 360], '4': [0, 180, 360, 540], '5': [0, 144, 288, 432, 576], '6': [0, 120, 240, 360, 480, 600], 'V6': [0, 90, 240, 330, 480, 570] };
// An engine from nothing. e: cyl, rpm, rate, cycles (how many turns-of-two in the loop), load 0-1, rough (cylinders unalike), wander (each bang unalike),
// snap (how sharp each bang is, 0-1), body (the note the car's shell rings at, Hz), pipe (metres), ring (how much the pipe rings), open (muffler, 0-1), hiss, bite (distortion), seed
function makeEngine(e) {
  const ang = FIRING[e.cyl], secs = e.cycles * 120 / e.rpm, N = 1 << Math.ceil(Math.log2(secs * 48000)), x = new Float64Array(N), rnd = noise(e.seed * 7919 + 13);
  const even = ang.map(() => [1 + rnd() * e.rough * .55, rnd() * e.rough * .0012]), snap = (e.snap || 0) * (.4 + .6 * e.load), body = e.body || 420, wide = 30 / e.rpm * (.22 + .25 * (1 - e.load)) * (1 - .88 * snap);
  for (let c = 0; c < e.cycles; c++) ang.forEach((a, k) => {
    const t = (c + a / 720) * 120 / e.rpm + even[k][1] + rnd() * e.wander * .0008, g = even[k][0] * (1 + rnd() * e.wander * .5), at = t / secs * N, n = Math.ceil(wide * 9 / secs * N);
    for (let i = 0; i < n; i++) { const s = (i - (at - Math.floor(at))) / N * secs / wide; if (s < 0) continue;
      const p = s * Math.exp(1 - s * 1.0) * 1.2 - .35 * Math.exp(-((s - 3.2) ** 2)); // the push out of the valve, then the suck back
      x[(Math.floor(at) + i + N * 4) % N] += g * p * (1 + rnd() * e.hiss * 1.4); }
  });
  const trip = 2 * e.pipe / 500, cut = 500 + e.open * (900 + 5600 * (.35 + .65 * e.load)), y = ring(x, secs, f => {
    if (f < 1) return [0, 0];
    const damp = e.ring * .9 / Math.sqrt(1 + (f / 2200) ** 2), a = 2 * Math.PI * f * trip, dr = 1 + damp * Math.cos(a), di = -damp * Math.sin(a), m = dr * dr + di * di; // a pipe open at one end
    const g = 1 / Math.sqrt(1 + (f / cut) ** 4) * (f * f / (f * f + 45 * 45)) * (1 + .9 * (1 + 1.6 * snap) * Math.exp(-(((f - body) / (body * .62)) ** 2)) * e.load);
    return [g * dr / m, -g * di / m];
  });
  let rms = 0; for (const v of y) rms += v * v; rms = Math.sqrt(rms / N) || 1; const drive = (.25 + e.bite * 1.9) / rms;
  let z = y.map(v => Math.tanh(v * drive + e.bite * .25)); z = ring(z, secs, f => [f < 20 ? 0 : 1, 0]);
  return { data: level(resize(z, secs, Math.round(secs * e.rate))), hz: ang.length * e.rpm / 120 };
}
// Tyres from nothing. kind: grit (loose stones), roar (road noise), squeal. secs, rate, seed
function makeTyre(t) {
  const secs = t.secs, N = 1 << Math.ceil(Math.log2(secs * 48000)), rnd = noise(t.seed * 104729 + 5), x = new Float64Array(N);
  if (t.kind === 'squeal') {
    const k = [[Math.round(t.tone * secs), 1], [Math.round(t.tone * 1.19 * secs), .5]]; let w = ring(Float64Array.from(x, rnd), secs, f => [f > 1 && f < 45 ? 1 : 0, 0]); w = level(w, 1);
    for (let i = 0; i < N; i++) for (const [c, g] of k) { const a = 2 * Math.PI * c * i / N + w[i] * 1.6; x[i] += g * (Math.sin(a) + .55 * Math.sin(2 * a) + .4 * Math.sin(3 * a) + .2 * Math.sin(5 * a)) * (1 + .5 * w[(i * 3) % N]); }
  } else if (t.kind === 'grit') {
    const n = Math.round(secs * 900); for (let i = 0; i < n; i++) { const at = Math.floor((rnd() + 1) / 2 * N), g = (rnd() ** 3) * 2, d = 30 + 200 * ((rnd() + 1) / 2) ** 2; for (let j = 0; j < d * 6; j++) x[(at + j) % N] += g * rnd() * Math.exp(-j / d); }
    for (let i = 0; i < N; i++) x[i] += rnd() * .16;
  } else for (let i = 0; i < N; i++) x[i] = rnd();
  const y = ring(x, secs, f => f < 40 ? [0, 0] : t.kind === 'roar' ? [1 / (1 + (f / 500) ** 1.3), 0] : t.kind === 'grit' ? [1 / Math.sqrt(1 + ((f - 1500) / 1800) ** 2), 0] : [1, 0]);
  return { data: level(resize(y, secs, Math.round(secs * t.rate)).map(v => v)), hz: 0 };
}
// A few steps of a turbo's whistle or a supercharger's whine: one short wave, as small as a sound can be
function makeWhine(w) {
  const n = 192, d = new Float64Array(n); for (let i = 0; i < n; i++) { const a = 2 * Math.PI * i / n * 12; d[i] = Math.sin(a) + w.edge * (.6 * Math.sin(2 * a) + .5 * Math.sin(3 * a)) + .25 * Math.sin(a * 13 / 12); }
  return { data: level(d), hz: 12 * w.rate / n };
}
// Cuts a loop from a recording. c: at (seconds), hz (firings a second there), n (firings to keep, or 0 to use secs), secs, rate, fade (share of the loop)
function cutLoop(src, rate, c) {
  let len = c.n && c.hz ? c.n / c.hz * rate : c.secs * rate; const at = Math.round(c.at * rate);
  if (!c.loop) { const n = Math.min(src.length - at, Math.round(c.secs * rate)), w = 1 << Math.ceil(Math.log2(Math.max(2, n))), x = new Float64Array(w); for (let i = 0; i < n; i++) x[i] = src[at + i] * Math.min(1, (n - i) / (n * .25)); const secs = w / rate; return { data: level(resize(x, secs, Math.round(secs * c.rate)).slice(0, Math.round(n / rate * c.rate))), hz: 0 }; }
  const win = Math.round(Math.min(len * .5, rate * .03));
  if (c.n && c.hz) { // move the end to where the sound best matches the start
    let best = -2, to = len; const slack = .45 * rate / c.hz;
    for (let k = Math.round(len - slack); k <= len + slack; k++) { if (at + k + win >= src.length) break; let s = 0, a = 1e-9, b = 1e-9; for (let i = 0; i < win; i++) { const p = src[at + i], q = src[at + k + i]; s += p * q; a += p * p; b += q * q; } s /= Math.sqrt(a * b); if (s > best) { best = s; to = k; } }
    len = to;
  }
  len = Math.min(Math.round(len), src.length - at - 1); const f = Math.min(Math.round(len * c.fade), src.length - at - len), N = 1 << Math.ceil(Math.log2(len)), x = new Float64Array(N), y = new Float64Array(len);
  for (let i = 0; i < len; i++) { y[i] = src[at + i]; if (i < f) { const t = i / f, a = Math.sqrt(t), b = Math.sqrt(1 - t); y[i] = c.n ? y[i] * t + src[at + len + i] * (1 - t) : y[i] * a + src[at + len + i] * b; } }
  for (let i = 0; i < N; i++) { const p = i * len / N, k = Math.floor(p), t = p - k; x[i] = y[k] * (1 - t) + y[(k + 1) % len] * t; }
  const secs = len / rate, z = ring(x, secs, q => [q < 35 ? 0 : 1, 0]);
  return { data: level(resize(z, secs, Math.round(secs * c.rate))), hz: c.n ? c.n / secs : 0 };
}
if (typeof module !== 'undefined') module.exports = { PCM, PCM_RATE, toByte, pages, makeEngine, makeTyre, makeWhine, cutLoop, FIRING, TAIL, PAGE };
