{ // The engine and tyre workbench. pcm.js is the chip and the sound makers.
const $ = id => document.getElementById(id), clamp = (v, a, b) => Math.max(a, Math.min(b, v)), copy = o => JSON.parse(JSON.stringify(o));
const esc = s => String(s).replace(/[&<>"']/g, c => '&#' + c.charCodeAt(0) + ';');
const E = (id, name, cyl, load, o = {}) => ({ id, name, kind: 'engine', src: 'engine', p: { cyl, rpm: 3600, rate: 12000, cycles: 6, load, rough: .45, wander: .35, pipe: 1.4, ring: .5, open: .6, hiss: .35, bite: .4, seed: 3, ...o } });
const C = (id, name, kind, clip, p) => ({ id, name, kind, src: 'clip', clip, p: { at: .05, hz: 0, n: 0, secs: .5, rate: 11000, fade: .25, loop: true, ...p } });
// The nine cars. own: what its made engine is given (see makeEngine); set5 and set3: whose engine it borrows when they're merged
const CAR = (name, cyl, air, idle, red, whi, set5, set3, fact, own) => ({ name, cyl, air, idle, red, whi, set5, set3, fact, own });
const CAST = [
  CAR('Lancia 037', 4, 'super', 1000, 8000, .5, 5, 5, ['Four in a line, 2.0 to 2.1 litres', '16, twin cam', 'Supercharger', '325 in its last form', 'Hard and instant, with a whine that follows the revs'], { rpm: 4200, pipe: .6, rough: .4, open: .95, bite: .4, hiss: .45, snap: .8, body: 1150 }),
  CAR('Audi Sport Quattro S1', 5, 'turbo', 1000, 8000, .55, 1, 1, ['Five in a line, 2.1 litres', '20, twin cam', 'Big turbo', '470 or more', 'The famous warble, and a whistle'], { rpm: 3800, pipe: 1.7, rough: .6, open: .8, bite: .45, snap: .6, body: 620 }),
  CAR('MG Metro 6R4', 6, '', 1100, 9000, 0, 2, 2, ['V6, 3.0 litres', '24, four cams', 'Nothing: plain air', '250, or about 410 in full works form', 'A high, hard-edged howl'], { rpm: 4200, pipe: .8, rough: .4, open: .95, bite: .4, snap: .75, body: 1000 }),
  CAR('Renault 5 Turbo', 4, 'turbo', 1000, 7000, .5, 4, 5, ['Four in a line, 1.4 litres', '8, pushrods', 'Turbo', '160', 'Small, raspy and busy'], { rpm: 3600, pipe: .45, rough: .55, open: .8, bite: .6, hiss: .6, snap: .75, body: 1500 }),
  CAR('Ford Escort RS2000', 4, '', 900, 7000, 0, 4, 5, ['Four in a line, 2.0 litres', '8, one cam', 'Nothing: plain air', '110', 'Rough and loose, a bit tractor'], { rpm: 3200, pipe: 2.2, rough: .95, wander: .5, open: .7, bite: .3, snap: .6, body: 480 }),
  CAR('BMW E30 M3', 4, '', 950, 7500, 0, 5, 5, ['Four in a line, 2.3 litres', '16, twin cam', 'Nothing: plain air', '195 to 200', 'Clean and hard, loves to rev'], { rpm: 4200, pipe: 1.5, rough: .2, wander: .2, ring: .8, open: .95, bite: .35, hiss: .25, snap: .7, body: 800 }),
  CAR('Mercedes 190E 2.3-16', 4, '', 900, 7000, 0, 7, 5, ['Four in a line, 2.3 litres', '16, twin cam (by Cosworth)', 'Nothing: plain air', '185', 'The M3\'s rival, but smoother and quieter'], { rpm: 3600, pipe: 2, rough: .25, wander: .2, open: .5, bite: .25, hiss: .2, snap: .4, body: 380 }),
  CAR('Toyota Celica GT-Four', 4, 'turbo', 850, 7400, .4, 7, 5, ['Four in a line, 2.0 litres', '16, twin cam', 'Turbo', '200 to 225', 'Smooth, muffled by the turbo'], { rpm: 3800, pipe: 1.2, rough: .35, ring: .7, open: .45, bite: .5, hiss: .6, snap: .5, body: 600 }),
  CAR('Saab 99 Turbo', 4, 'turbo', 850, 6200, .6, 7, 5, ['Four in a line, 2.0 litres', '8, one cam', 'Turbo', '145', 'Low, soft and lazy, then a whistle'], { rpm: 3000, pipe: 2.9, rough: .6, ring: .7, open: .35, bite: .2, snap: .25, body: 260 })];
const SHORT = ['037', 'Quattro', '6R4', 'R5', 'Escort', 'M3', '190E', 'Celica', 'Saab'], CYL = ['4', '5', 'V6', '4', '4', '4', '4', '4', '4'];
const LOOPS = [...CAST.flatMap((c, i) => [E('c' + i + 'on', SHORT[i] + ', on power', CYL[i], 1, { ...c.own, seed: i + 2 }), E('c' + i + 'off', SHORT[i] + ', off power', CYL[i], 0, { ...c.own, seed: i + 2, rate: 9000, bite: c.own.bite * .35 })]),
  { id: 'turbo', name: 'Turbo whistle', kind: 'air', src: 'whine', p: { edge: 0, rate: 12000 } }, { id: 'super', name: 'Supercharger whine', kind: 'air', src: 'whine', p: { edge: .6, rate: 12000 } },
  { id: 'grit', name: 'Loose stones', kind: 'tyre', src: 'tyre', p: { kind: 'grit', secs: .5, rate: 11000, tone: 800, seed: 2 } }, { id: 'roar', name: 'Road noise', kind: 'tyre', src: 'tyre', p: { kind: 'roar', secs: .35, rate: 8000, tone: 800, seed: 4 } },
  { id: 'squeal', name: 'Squeal', kind: 'tyre', src: 'tyre', p: { kind: 'squeal', secs: .25, rate: 12000, tone: 760, seed: 5 } },
  C('bang', 'Knock and landing', 'hit', 'bang', { at: 0, secs: .35, rate: 9000, loop: false }), C('gear', 'Gear change', 'hit', 'gear', { at: 0, secs: .25, rate: 11000, loop: false })];
const whose = (i, m) => m === 'own' ? i : CAST[i]['set' + m], setMode = (cars, m) => cars.forEach((c, i) => { const k = whose(i, m); c.on = 'c' + k + 'on'; c.off = 'c' + k + 'off'; });
const CARS = CAST.map(({ idle, red, whi }) => ({ idle, red, whi, on: '', off: '' })); setMode(CARS, 'own');
const SURF = { gravel: { loop: 'grit', pitch: 1, vol: .7, squeal: 0 }, tarmac: { loop: 'roar', pitch: 1, vol: .35, squeal: .8 }, snow: { loop: 'roar', pitch: .6, vol: .6, squeal: 0 }, mud: { loop: 'grit', pitch: .35, vol: .9, squeal: 0 }, grass: { loop: 'grit', pitch: .6, vol: .5, squeal: 0 }, wet: { loop: 'roar', pitch: 2.4, vol: .6, squeal: .25 } };
const fresh = () => ({ round: 2, all: true, loops: copy(LOOPS), cars: copy(CARS), surf: copy(SURF), car: 1, rival: 0, on: 'gravel', mix: 'stereo', dop: 2, vol: 60, mode: 'own', sel: 'c1on' });
const KEY = 'mega-rally-engine-2', clips = {}; let S = fresh(), back = [], baked = {}, mem = { list: [], used: 0 }, kept;
const take = d => { if (!d || !Array.isArray(d.loops) || !d.loops.length || !Array.isArray(d.cars) || d.cars.length !== 9 || !d.surf) return false; S = { ...fresh(), ...d }; if (!S.loops.some(l => l.id === S.sel)) S.sel = S.loops[0].id; return true; };
// from the first round, keeps what the viewer had added or copied, unless it was cut from a recording that's gone
const restore = d => { if (!d) return; if (d.round === 2) { take(d); return; } if (!Array.isArray(d.loops)) return; for (const l of d.loops) if (String(l.id).startsWith('x') && l.p && (l.own || l.src !== 'clip') && l.p.cyl !== '2') S.loops.push(l); for (const k of ['vol', 'dop', 'mix']) if (d[k] !== undefined) S[k] = d[k]; };
try { restore(JSON.parse(localStorage.getItem(KEY) || localStorage.getItem('mega-rally-engine-1'))); } catch {}
const store = () => { clearTimeout(kept); kept = setTimeout(() => { try { localStorage.setItem(KEY, JSON.stringify(S)); } catch { say('Too much to keep between visits. Copy your settings.'); } }, 300); };
const say = t => { $('msg').textContent = t; };
const loop = id => S.loops.find(l => l.id === id), b64 = a => { let s = ''; const u = new Uint8Array(a.buffer, a.byteOffset, a.byteLength); for (let i = 0; i < u.length; i += 8192) s += String.fromCharCode(...u.subarray(i, i + 8192)); return btoa(s); };
const source = l => l.own ? (l.id in clips ? clips[l.id] : clips[l.id] = { rate: 22050, data: Float32Array.from(new Int16Array(Uint8Array.from(atob(l.own), c => c.charCodeAt(0)).buffer), v => v / 32768) }) : clips[l.clip];
// turns a sound's settings into the chip's bytes
function bake(l) {
  const key = JSON.stringify([l.p, l.clip, !!source(l)]); if (baked[l.id]?.key === key) return baked[l.id];
  let r = { data: new Float64Array(0), hz: 0 };
  if (l.src === 'engine') r = makeEngine(l.p); else if (l.src === 'tyre') r = makeTyre(l.p); else if (l.src === 'whine') r = makeWhine(l.p); else { const c = source(l); if (c) r = cutLoop(c.data, c.rate, l.p); }
  return baked[l.id] = { key, hz: r.hz, bytes: Uint8Array.from(r.data, toByte), loops: l.src !== 'clip' || l.p.loop };
}
const needs = () => { const c = S.cars[S.car], r = S.cars[S.rival], s = S.surf[S.on], air = CAST[S.car].air; return [...new Set([c.on, c.off, r.on, air && c.whi ? air : '', s.loop, s.squeal ? 'squeal' : '', 'bang', 'gear', ...(S.all ? [...S.cars.flatMap(c => [c.on, c.off]), 'turbo', 'super', ...Object.values(S.surf).map(f => f.loop), 'squeal'] : []), ...S.loops.filter(l => l.keep).map(l => l.id)])].filter(id => id && loop(id)); };
// fills the chip's memory with what this race needs
const chip = new PCM();
function fill() {
  const list = []; let page = 0; chip.ram.fill(255);
  for (const id of needs()) { const b = bake(loop(id)), n = pages(b.bytes.length), fits = page + n <= 256; list.push({ id, page, n, fits }); if (fits) { chip.ram.set(b.bytes, page * 256); page += n; } }
  mem = { list, used: list.reduce((a, m) => a + m.n * 256, 0) };
}
const at = id => { const m = mem.list.find(m => m.id === id); return m && m.fits ? { page: m.page, ...baked[id] } : null; };

// ---- the drive, 50 times a second, as the game would do it
const G = [3.6, 2.35, 1.7, 1.3, 1.02]; let D, live = false, demo = true, solo = null, held = { gas: false, slide: false };
const reset = () => { D = { t: 0, sp: 0, g: 0, rpm: 900, load: 0, boost: 0, slide: 0, air: 0, cut: 0, puff: 0, rd: 999, rv: 0, side: 1, hit: null, was: [] }; for (let i = 0; i < 8; i++) chip.stop(i); }; reset();
const hit = (id, rate, vol) => { D.hit = { id, rate, vol, age: 0, start: true }; }, pass = () => { D.rd = 70; D.rv = -22; D.side = -D.side; };
// keeps a voice on a sound, starting it only when the sound changes (at `off` pages in)
function voice(n, id, rate, vol, l = 15, r = 15, off = 0) {
  const m = id && vol > .5 ? at(id) : null, v = chip.v[n], tag = m ? id + m.page + '.' + off + m.bytes.length : '';
  if (D.was[n] !== tag) { D.was[n] = tag; if (m) chip.play(n, m.page + off, m.page * 256 + (m.loops ? 0 : m.bytes.length)); else chip.stop(n); }
  if (m) chip.set(n, rate, vol, l, r); v.id = m ? id : ''; v.rate = rate;
}
function frame() {
  if (solo) { const l = loop(solo.id), b = l && bake(l); if (!l || !b.bytes.length) return; const m = at(solo.id); for (let i = 1; i < 8; i++) voice(i, '', 0, 0); if (m) { const r = l.p.rate * solo.pitch; voice(0, solo.id, r, 200); if (!m.loops) { solo.t = (solo.t || 0) + 1; if (solo.t > 50) { solo.t = 0; D.was[0] = ''; } } } return; }
  const c = { ...CAST[S.car], ...S.cars[S.car] }, sf = S.surf[S.on]; D.t += .02; let gas = held.gas ? 1 : 0, sl = held.slide ? 1 : 0;
  if (demo) { const t = D.t % 27; gas = t < 6.2 || (t > 9.2 && t < 14.4) || (t > 15.2 && t < 17) || t > 20 ? 1 : t > 7.2 && t < 9.2 || t > 18 && t < 20 ? .55 : 0; sl = (t > 7 && t < 9.5) || (t > 17.6 && t < 20.3) ? 1 : 0; const on = (a) => Math.abs(t - a) < .011; if (on(12.5)) jump(); if (on(10.4) || on(22)) pass(); }
  D.slide += (sl - D.slide) * .12; if (D.cut > 0) { D.cut -= .02; gas = 0; }
  const top = 46, pull = (1 - D.sp / top) * (c.air === 'turbo' ? .55 + .6 * D.boost : 1) * (1.5 - D.g * .17);
  if (!D.air) D.sp = clamp(D.sp + (gas * 11 * pull - (gas ? 0 : 5) - D.slide * 4) * .02, 0, top);
  let want = Math.max(c.idle * (gas ? 2.1 : 1), D.sp * G[D.g] * c.red / 46 * .98); if (D.air || D.slide > .3) want *= 1 + .18 * gas; want = Math.min(want, c.red * (1 - .03 * (Math.random() > .5)));
  D.rpm += (want - D.rpm) * (D.cut > 0 ? .25 : .3); D.load += (gas - D.load) * .3;
  if (!D.air && D.cut <= 0) { if (D.rpm > c.red * .93 && D.g < 4 && gas) { D.g++; D.cut = .14; hit('gear', 1, 110); } else if (D.g && D.sp * G[D.g] / 46 < .42) { D.g--; } }
  const was = D.boost; D.boost += ((gas * clamp(D.rpm / c.red * 1.5 - .3, 0, 1)) - D.boost) * (gas ? .025 : .12); if (!gas && was > .45 && !D.puff && c.air === 'turbo' && D.cut <= 0) D.puff = 1;
  if (D.air) { D.air -= .02; if (D.air <= 0) { D.air = 0; hit('bang', .75, 230); } }
  const fire = D.rpm * c.cyl / 120, L = S.mix === 'split' ? [15, 2] : [15, 15], up = .55 + .45 * D.rpm / c.red, jig = 1 + (Math.random() - .5) * .006, lr = id => { const l = loop(id), b = l && bake(l); return b && b.hz ? l.p.rate * fire / b.hz * jig : 0; };
  voice(0, c.on, lr(c.on), (30 + 170 * D.load) * up, ...L); voice(1, c.off, lr(c.off), (150 - 110 * D.load) * up, ...L);
  if (D.puff) { D.puff += 1; const v = 150 * Math.exp(-D.puff / 9); voice(2, sf.loop, 30000 - D.puff * 500, v, ...L); if (v < 4) D.puff = 0; }
  else voice(2, c.air, c.air === 'super' ? 2200 + D.rpm * 3.2 : 7000 + 26000 * D.boost, c.whi * (c.air === 'super' ? 20 + 50 * D.load * up : 90 * D.boost ** 1.5), ...L);
  const r = { ...CAST[S.rival], ...S.cars[S.rival] }, rl = loop(r.on); let rv = 0, rr = 0, pl = 15, pr = 15;
  if (S.mix === 'split') { const rp = r.idle + (r.red - r.idle) * (.5 + .4 * Math.sin(D.t * .7)); rv = 130; rr = rl ? rl.p.rate * rp * r.cyl / 120 / (bake(rl).hz || 1) : 0; pl = 2; }
  else if (D.rd > -90 && D.rd < 900) { D.rd += D.rv * .02; const d = Math.hypot(D.rd, 3.5), toward = D.rd / d * D.rv, f = 343 / (343 + toward * S.dop), rp = r.red * .78;
    rv = 190 / (1 + (d / 9) ** 1.4); rr = rl ? rl.p.rate * rp * r.cyl / 120 / (bake(rl).hz || 1) * f : 0; const p = S.mix === 'mono' ? 0 : clamp(3.5 / d * 2.2, 0, 1) * D.side * .9; pl = Math.round(15 * (p > 0 ? 1 - p : 1)); pr = Math.round(15 * (p < 0 ? 1 + p : 1)); D.dopf = f; }
  voice(3, r.on, rr, rv, pl, pr);
  const roll = D.air ? 0 : clamp(D.sp / 25, 0, 1), gl = loop(sf.loop), gr = gl ? gl.p.rate : 0;
  voice(4, sf.loop, gr * sf.pitch * (.75 + .5 * roll), sf.vol * 120 * roll, ...L); voice(5, D.slide > .05 ? sf.loop : '', gr * sf.pitch * 1.35 * (1 + .1 * Math.sin(D.t * 9)), sf.vol * 190 * D.slide * roll, ...L);
  voice(6, sf.squeal ? 'squeal' : '', loop('squeal') ? loop('squeal').p.rate * (.85 + .3 * D.slide + .05 * Math.sin(D.t * 11)) : 0, sf.squeal * 130 * clamp(D.slide * 1.4 - .3, 0, 1) * roll, ...L);
  if (D.hit) { const h = D.hit, l = loop(h.id); if (h.start) { D.was[7] = ''; h.start = false; } voice(7, h.id, l ? l.p.rate * h.rate : 0, h.vol, ...L); if (++h.age > 45) D.hit = null; } else voice(7, '', 0, 0);
}
const jump = () => { if (!D.air) D.air = .8; };

// ---- sound out
let ctx, node, tick = 0, frac = 0;
function begin() {
  if (ctx) return ctx.resume(); const A = window.AudioContext || window.webkitAudioContext; try { ctx = new A({ sampleRate: Math.round(PCM_RATE) }); } catch { ctx = new A(); }
  node = ctx.createScriptProcessor(1024, 0, 2); const ratio = PCM_RATE / ctx.sampleRate; let a = [0, 0];
  node.onaudioprocess = e => { const l = e.outputBuffer.getChannelData(0), r = e.outputBuffer.getChannelData(1), g = S.vol / 100 / 20000;
    for (let i = 0; i < l.length; i++) { frac += ratio; while (frac >= 1) { frac--; if (tick-- <= 0) { tick = Math.round(PCM_RATE / 50); if (live || solo) frame(); } if (live || solo) { chip.step(); a = [chip.l, chip.r]; } else a = [0, 0]; } l[i] = clamp(a[0] * g, -1, 1); r[i] = clamp(a[1] * g, -1, 1); } };
  node.connect(ctx.destination); return ctx.resume();
}

// ---- the page
const kb = n => (n / 1024).toFixed(1), refill = () => { if (solo && !needs().includes(solo.id)) solo = null; fill(); D.was = []; draw(); store(); };
const slide = (id, name, v, lo, hi, step, show = v => v) => `<label>${esc(name)} <output id="${id}-o">${esc(show(v))}</output><input type="range" id="${id}" min="${lo}" max="${hi}" step="${step}" value="${v}"></label>`;
const opts = (list, v) => list.map(([k, n]) => `<option value="${esc(k)}"${String(k) === String(v) ? ' selected' : ''}>${esc(n)}</option>`).join('');
function draw() {
  $('used').innerHTML = `${kb(mem.used)}<small> KB of 64</small>`; $('used').classList.toggle('warn', mem.used > 65536);
  $('map').innerHTML = mem.list.filter(m => m.fits).map(m => { const l = loop(m.id); return `<button class="${esc(l.kind)}" data-id="${esc(m.id)}" aria-pressed="${m.id === S.sel}" style="width:${m.n / 2.56}%" title="${esc(l.name)}, ${kb(m.n * 256)}KB">${m.n >= 5 ? esc(l.name) : ''}</button>`; }).join('');
  const out = mem.list.filter(m => !m.fits);
  $('fit').innerHTML = out.length ? `<span class="warn">Doesn't fit, so won't play: ${out.map(m => esc(loop(m.id).name)).join(', ')}.</span>` : (S.all ? 'Every car, every surface and every knock, all loaded at once.' : 'Only what this race uses.') + ` ${kb(65536 - mem.used)}KB is free. Click a block to change it.`;
  const c = S.cars[S.car], K = CAST[S.car]; $('car').innerHTML = opts(CAST.map((c, i) => [i, c.name]), S.car); $('rival').innerHTML = opts(CAST.map((c, i) => [i, c.name]), S.rival); $('carn').textContent = K.fact[4] + '.';
  const es = S.loops.filter(l => l.kind === 'engine').map(l => [l.id, l.name]); $('con').innerHTML = opts(es, c.on); $('coff').innerHTML = opts(es, c.off);
  for (const [k, v, t] of [['whi', c.whi, K.air ? Math.round(c.whi * 100) + '%' : 'none'], ['idle', c.idle, c.idle + ' rpm'], ['red', c.red, c.red + ' rpm'], ['dop', S.dop, S.dop ? S.dop + '× real' : 'off'], ['vol', S.vol, S.vol + '%']]) { $(k).value = v; $(k + '-o').textContent = t; } $('whi').disabled = !K.air; $('all').checked = S.all; $('mix').value = S.mix;
  document.querySelectorAll('#mode button').forEach(b => b.setAttribute('aria-pressed', b.dataset.m === S.mode));
  const own = [...new Set(S.cars.flatMap(c => [c.on, c.off]))].filter(loop), size = own.reduce((a, id) => a + pages(bake(loop(id)).bytes.length) * 256, 0);
  $('moden').textContent = { own: 'Every car has its own.', 5: 'Merged by sound: the S1 and the 6R4 keep their own, the 037 shares with the M3, the R5 with the Escort, and the 190E and the Saab with the Celica. Revs, whistle and whine still tell them apart.', 3: 'One four for seven cars, plus the five and the V6.' }[S.mode] + ` The engines take ${kb(size)}KB.`;
  $('cast').innerHTML = CAST.map((c, i) => `<tr${i === S.car ? ' class="now"' : ''}><td class="name"><b>${esc(c.name)}</b>${fires(i)}</td><td>${esc(c.fact[0])}</td><td>${esc(c.fact[1])}</td><td>${esc(c.fact[2])}</td><td>${esc(c.fact[3])}</td><td>${esc(c.fact[4])}</td><td><button data-car="${i}" aria-label="Hear the ${esc(c.name)}">Hear</button></td></tr>`).join('');
  $('surf').innerHTML = Object.keys(S.surf).map(k => `<button data-s="${k}" aria-pressed="${k === S.on}">${k[0].toUpperCase() + k.slice(1)}</button>`).join('');
  const f = S.surf[S.on]; $('surfc').innerHTML = `<label for="sl">Made from</label><select id="sl">${opts(S.loops.filter(l => l.kind === 'tyre' && l.id !== 'squeal').map(l => [l.id, l.name]), f.loop)}</select>` + slide('sp', 'Pitch', f.pitch, .1, 3, .01, v => v + '×') + slide('sv', 'Loudness', f.vol, 0, 1, .05, v => Math.round(v * 100) + '%') + slide('sq', 'Squeal when sliding', f.squeal, 0, 1, .05, v => Math.round(v * 100) + '%');
  const used = mem.list.map(m => m.id); $('list').innerHTML = S.loops.map(l => `<button class="${esc(l.kind)}" data-id="${esc(l.id)}" aria-pressed="${l.id === S.sel}"><span>${esc(l.name)}${used.includes(l.id) ? ' •' : ''}</span><small>${kb(pages(bake(l).bytes.length) * 256)}KB</small></button>`).join('');
  editor();
}
// when each cylinder fires, over two turns of the engine
const fires = i => `<svg viewBox="0 0 144 16" role="img" aria-label="${FIRING[CYL[i]].length} bangs every two turns">${FIRING[CYL[i]].map(a => `<rect x="${a / 5}" y="1" width="7" height="14"/>`).join('')}</svg>`;
const pct = v => Math.round(v * 100) + '%';
function editor() {
  const l = loop(S.sel), b = bake(l), p = l.p; $('ename').textContent = l.name; $('solo').textContent = solo ? 'Stop' : 'Hear it alone'; $('undo').disabled = !back.length; $('del').disabled = LOOPS.some(x => x.id === l.id); $('reset').disabled = !LOOPS.some(x => x.id === l.id);
  $('einfo').textContent = `${b.bytes.length} bytes at ${p.rate} a second, ${Math.round(b.bytes.length / p.rate * 1000)}ms. ` + (b.hz ? `${b.hz.toFixed(0)} firings a second as stored.` : '');
  const A = [], B = [], K = []; A.push(slide('p-rate', 'Detail (samples a second)', p.rate, 3000, 24000, 20));
  if (l.src === 'engine') { A.push(`<label for="p-cyl">Cylinders</label><select id="p-cyl">${opts([['1', 'One'], ['4', 'Four'], ['5', 'Five'], ['6', 'Six, even'], ['V6', 'V6, uneven']], p.cyl)}</select>`, slide('p-rpm', 'Recorded at', p.rpm, 1000, 8000, 50, v => v + ' rpm'), slide('p-cycles', 'Length (full cycles)', p.cycles, 1, 32, 1));
    B.push(slide('p-load', 'On power', p.load, 0, 1, .05, pct), slide('p-rough', 'Cylinders unalike', p.rough, 0, 1, .05, pct), slide('p-wander', 'Each bang unalike', p.wander, 0, 1, .05, pct), slide('p-hiss', 'Hiss', p.hiss, 0, 1, .05, pct), slide('p-snap', 'Sharpness of each bang', p.snap || 0, 0, 1, .05, pct)); K.push(slide('p-pipe', 'Exhaust length', p.pipe, .2, 4, .05, v => v + 'm'), slide('p-ring', 'Exhaust ring', p.ring, 0, 1, .05, pct), slide('p-open', 'Silencer open', p.open, 0, 1, .05, pct), slide('p-bite', 'Bite', p.bite, 0, 1, .05, pct), slide('p-body', 'Car body rings at', p.body || 420, 150, 2500, 10, v => v + 'Hz')); }
  else if (l.src === 'clip') { const c = source(l), d = c ? c.data.length / c.rate : 1; A.push(slide('p-at', 'Start', p.at, 0, Math.max(.1, d - .05).toFixed(2), .005, v => v + 's'));
    if (l.kind === 'engine') B.push(slide('p-hz', 'Firings a second there', p.hz, 15, 400, .5), slide('p-n', 'Length (firings)', p.n, 2, 80, 1)); else B.push(slide('p-secs', 'Length', p.secs, .03, 2, .01, v => v + 's')); if (p.loop) K.push(slide('p-fade', 'Blend at the join', p.fade, 0, 1, .05, pct)); if (l.own) K.push(`<label for="p-kind">Use it as</label><select id="p-kind">${opts([['engine', 'Engine'], ['tyre', 'Tyre'], ['hit', 'One-off']], l.kind)}</select>`); }
  else if (l.src === 'tyre') { A.push(slide('p-secs', 'Length', p.secs, .05, 2, .05, v => v + 's')); if (p.kind === 'squeal') B.push(slide('p-tone', 'Tone', p.tone, 300, 2000, 20, v => v + 'Hz')); B.push(slide('p-seed', 'Another version', p.seed, 1, 30, 1)); }
  else B.push(slide('p-edge', 'Edge', p.edge, 0, 1, .05, pct));
  K.push(slide('p-pitch', 'Try it at', solo?.pitch || 1, .25, 5, .05, v => v + '×'), `<label style="padding:8px 0"><input type="checkbox" id="p-keep"${l.keep ? ' checked' : ''}> Load it in every race</label>`);
  $('pa').innerHTML = A.join(''); $('pb').innerHTML = B.join(''); $('pc').innerHTML = K.join(''); $('cw').hidden = l.src !== 'clip'; waves();
}
const pen = (c, h) => { const d = devicePixelRatio || 1, w = c.clientWidth; c.width = w * d; c.height = h * d; const g = c.getContext('2d'); g.scale(d, d); return [g, w, h]; }, col = n => { const s = document.createElement('i'); s.style.color = `var(--${n})`; document.body.append(s); const v = getComputedStyle(s).color; s.remove(); return v; };
function waves() {
  const l = loop(S.sel), b = bake(l), ink = col('ink'), red = col('red');
  if (l.src === 'clip') { const c = source(l), [g, w, h] = pen($('wave'), 130); if (c) { const k = c.data.length / w, a = l.p.at * c.rate / k, n = (l.p.n && l.p.hz ? l.p.n / l.p.hz : l.p.secs) * c.rate / k; let m = .01; for (const v of c.data) m = Math.max(m, Math.abs(v)); g.fillStyle = red; g.globalAlpha = .25; g.fillRect(a, 0, n, h); g.globalAlpha = 1; g.fillStyle = ink; for (let x = 0; x < w; x++) { let lo = 0, hi = 0; for (let i = Math.floor(x * k); i < (x + 1) * k; i++) { const v = (c.data[i] || 0) / m; lo = Math.min(lo, v); hi = Math.max(hi, v); } g.fillRect(x, h / 2 - hi * h * .46, 1, Math.max(1, (hi - lo) * h * .46)); } } }
  const [g, w, h] = pen($('loopw'), 80), n = b.bytes.length; g.strokeStyle = red; g.beginPath(); for (let x = 0; x < w * 2; x++) { const d = b.bytes[Math.floor(x / w / 2 * n)] || 0, v = (d & 128 ? d & 127 : -(d & 127)) / 127; g.lineTo(x / 2, h / 2 - v * h * .46); } g.stroke();
}
let show = -1; const NAMES = ['Your engine', 'Your engine, second', 'Turbo, blow-off', 'Rival', 'Tyres rolling', 'Tyres sliding', 'Squeal', 'Knocks and gears'];
$('voices').innerHTML = NAMES.map((n, i) => `<div class="v"><b>${i + 1}. ${n}</b><span id="v${i}">Silent</span><i><u id="m${i}"></u></i></div>`).join('');
function gauge() {
  const t = performance.now(); if (t - show > 60) { show = t; const c = S.cars[S.car], [g, w, h] = pen($('dial'), $('dial').clientWidth / 1.25), x = w / 2, y = h * .55, R = Math.min(w * .44, h * .53), top = 10000, an = v => Math.PI * (.8 + 1.4 * v / top), ink = col('ink'), red = col('red');
    g.lineWidth = R * .13; g.strokeStyle = col('line'); g.beginPath(); g.arc(x, y, R * .93, an(0), an(c.red)); g.stroke(); g.strokeStyle = red; g.beginPath(); g.arc(x, y, R * .93, an(c.red), an(top)); g.stroke(); g.fillStyle = ink; g.textAlign = 'center'; g.textBaseline = 'middle'; g.font = `600 ${R * .17}px "Barlow Condensed",sans-serif`; for (let k = 0; k <= 10; k++) g.fillText(k, x + Math.cos(an(k * 1000)) * R * .72, y + Math.sin(an(k * 1000)) * R * .72);
    const on = live && !solo, a = an(on ? D.rpm : 0); g.lineWidth = R * .05; g.lineCap = 'round'; g.strokeStyle = red; g.beginPath(); g.moveTo(x - Math.cos(a) * R * .12, y - Math.sin(a) * R * .12); g.lineTo(x + Math.cos(a) * R * .88, y + Math.sin(a) * R * .88); g.stroke(); g.beginPath(); g.fillStyle = ink; g.arc(x, y, R * .08, 0, 7); g.fill();
    g.font = `700 ${R * .3}px "Barlow Condensed",sans-serif`; g.fillText(on ? Math.round(D.sp * 3.6) + ' km/h' : 'Off', x, y + R * .42); g.font = `600 ${R * .17}px "Barlow Condensed",sans-serif`; if (on) g.fillText('Gear ' + (D.g + 1) + (D.air ? ', in the air' : ''), x, y + R * .68);
    for (let i = 0; i < 8; i++) { const v = chip.v[i], o = (live || solo) && v.on && v.id, l = o && loop(v.id); $('v' + i).textContent = l ? `${l.name}, ${Math.round(v.fd / 2048 * PCM_RATE / 1000)}kHz` : 'Silent'; $('m' + i).style.width = o ? v.env / 2.55 + '%' : 0; } }
  requestAnimationFrame(gauge);
}
const change = (id, v) => { const l = loop(S.sel); if (id === 'p-pitch') { if (solo) solo.pitch = +v; $('p-pitch-o').textContent = v + '×'; return; } back.push(JSON.stringify(S.loops)); if (back.length > 60) back.shift();
  if (id === 'p-keep') l.keep = v; else if (id === 'p-kind') { l.kind = v; l.p.loop = v !== 'hit'; if (v === 'engine') { l.p.hz ||= 100; l.p.n ||= 20; } else l.p.n = 0; } else l.p[id.slice(2)] = id === 'p-cyl' ? v : +v; };
let wait; $('ed').addEventListener('input', e => { const t = e.target; if (!t.id) return; change(t.id, t.type === 'checkbox' ? t.checked : t.value); if (t.id === 'p-pitch') return; const o = $(t.id + '-o'); if (o) o.textContent = t.value; clearTimeout(wait); wait = setTimeout(() => { const f = document.activeElement?.id, k = solo; fill(); D.was = []; draw(); store(); if (f) $(f)?.focus(); solo = k; }, t.type === 'range' ? 90 : 0); });
const pick = e => { const b = e.target.closest('button[data-id]'); if (!b) return; S.sel = b.dataset.id; if (solo) { solo = { id: S.sel, pitch: 1 }; soloLoad(); } draw(); store(); };
const soloLoad = () => { const l = loop(solo.id); fill(); if (!at(solo.id)) { const b = bake(l); chip.ram.fill(255); chip.ram.set(b.bytes.subarray(0, 65000), 0); mem.list = [{ id: l.id, page: 0, n: pages(b.bytes.length), fits: true }, ...mem.list.map(m => ({ ...m, fits: false }))]; } D.was = []; };
$('map').onclick = e => { pick(e); $('ed').scrollIntoView({ block: 'nearest' }); }; $('list').onclick = pick;
$('solo').onclick = async () => { await begin(); if (solo) { solo = null; fill(); reset(); } else { solo = { id: S.sel, pitch: +$('p-pitch').value }; const u = mem; soloLoad(); mem.used = u.used; } $('solo').textContent = solo ? 'Stop' : 'Hear it alone'; };
$('play').onclick = async () => { await begin(); if (solo) { solo = null; } live = !live; fill(); reset(); draw(); $('play').textContent = live ? 'Stop' : 'Start the engine'; };
$('demo').onclick = () => { demo = !demo; $('demo').setAttribute('aria-pressed', demo); };
const hold = (k, v) => { if (v) { demo = false; $('demo').setAttribute('aria-pressed', false); } held[k] = v; $(k).setAttribute('aria-pressed', v); };
for (const k of ['gas', 'slide']) { $(k).onpointerdown = e => { $(k).setPointerCapture(e.pointerId); hold(k, true); }; $(k).onpointerup = $(k).onpointercancel = $(k).onlostpointercapture = () => hold(k, false); $(k).onkeydown = e => { if (e.key === ' ' || e.key === 'Enter') { e.preventDefault(); hold(k, true); } }; $(k).onkeyup = e => { if (e.key === ' ' || e.key === 'Enter') hold(k, false); }; }
$('jump').onclick = jump; $('pass').onclick = pass; const KEYS = { w: 'gas', s: 'slide' };
addEventListener('keydown', e => { if (/INPUT|SELECT|TEXTAREA/.test(e.target.tagName) && e.target.type !== 'range' || e.repeat || e.ctrlKey || e.metaKey) return; const k = e.key.toLowerCase(); if (KEYS[k]) hold(KEYS[k], true); if (k === 'j') jump(); if (k === 'p') pass(); });
addEventListener('keyup', e => { const k = KEYS[e.key.toLowerCase()]; if (k) hold(k, false); }); addEventListener('blur', () => { held.gas = held.slide = false; });
$('car').onchange = e => { S.car = +e.target.value; refill(); }; $('rival').onchange = e => { S.rival = +e.target.value; refill(); }; $('mix').onchange = e => { S.mix = e.target.value; store(); };
$('con').onchange = e => { S.cars[S.car].on = e.target.value; refill(); }; $('coff').onchange = e => { S.cars[S.car].off = e.target.value; refill(); };
for (const k of ['whi', 'idle', 'red']) $(k).oninput = e => { S.cars[S.car][k] = +e.target.value; refill(); }; $('dop').oninput = e => { S.dop = +e.target.value; refill(); }; $('vol').oninput = e => { S.vol = +e.target.value; $('vol-o').textContent = S.vol + '%'; store(); };
$('all').onchange = e => { S.all = e.target.checked; refill(); }; $('cast').onclick = async e => { const i = e.target.dataset.car; if (i === undefined) return; await begin(); S.car = +i; if (S.rival === S.car) S.rival = (S.car + 1) % 9; solo = null; if (!live) { live = true; $('play').textContent = 'Stop'; } demo = true; $('demo').setAttribute('aria-pressed', true); refill(); reset(); D.t = 27; };
$('mode').onclick = e => { const m = e.target.dataset.m; if (!m) return; S.mode = m; setMode(S.cars, m); refill(); };
$('surf').onclick = e => { const s = e.target.dataset.s; if (s) { S.on = s; refill(); } }; $('surfc').oninput = e => { const f = S.surf[S.on], t = e.target; if (t.id === 'sl') f.loop = t.value; else f[{ sp: 'pitch', sv: 'vol', sq: 'squeal' }[t.id]] = +t.value; const o = $(t.id + '-o'); if (o) o.textContent = t.id === 'sp' ? t.value + '×' : pct(+t.value); store(); }; $('surfc').onchange = refill;
$('wave').onpointerdown = e => { const l = loop(S.sel), c = source(l); if (!c) return; change('p-at', (clamp(e.offsetX / $('wave').clientWidth, 0, .98) * c.data.length / c.rate).toFixed(3)); fill(); D.was = []; draw(); store(); };
$('dup').onclick = () => { back.push(JSON.stringify(S.loops)); const l = copy(loop(S.sel)); l.id = 'x' + Date.now().toString(36); l.name = (l.name + ' copy').slice(0, 40); S.loops.push(l); S.sel = l.id; refill(); };
$('del').onclick = () => { back.push(JSON.stringify(S.loops)); S.loops = S.loops.filter(l => l.id !== S.sel); S.sel = S.loops[0].id; const has = id => S.loops.some(l => l.id === id); S.cars.forEach((c, i) => { if (!has(c.on)) c.on = CARS[i].on; if (!has(c.off)) c.off = CARS[i].off; }); Object.values(S.surf).forEach(f => { if (!has(f.loop)) f.loop = 'grit'; }); refill(); };
$('undo').onclick = () => { S.loops = JSON.parse(back.pop()); if (!loop(S.sel)) S.sel = S.loops[0].id; refill(); }; $('reset').onclick = () => { back.push(JSON.stringify(S.loops)); S.loops = S.loops.map(l => l.id === S.sel ? copy(LOOPS.find(x => x.id === l.id)) : l); refill(); };
async function add(f) {
  if (!f) return; say('Reading ' + f.name); try { const a = new OfflineAudioContext(1, 1, 22050), b = await a.decodeAudioData(await f.arrayBuffer()), n = Math.min(b.length, 22050 * 4), d = new Int16Array(n); for (let c = 0; c < b.numberOfChannels; c++) { const s = b.getChannelData(c); for (let i = 0; i < n; i++) d[i] += clamp(s[i], -1, 1) * 32000 / b.numberOfChannels; }
    back.push(JSON.stringify(S.loops)); const id = 'x' + Date.now().toString(36); S.loops.push({ id, name: f.name.replace(/\.\w+$/, '').slice(0, 40), kind: 'engine', src: 'clip', own: b64(d), p: { at: .1, hz: 100, n: 20, secs: .4, rate: 11000, fade: .25, loop: true } }); S.sel = id; say('Added. Set how many firings a second it has, then choose it for a car.'); refill(); } catch { say("That file couldn't be read as sound."); }
}
$('file').onchange = e => { add(e.target.files[0]); e.target.value = ''; }; $('drop').ondragover = e => e.preventDefault(); $('drop').ondrop = e => { e.preventDefault(); add(e.dataTransfer.files[0]); };
$('copy').onclick = async () => { const t = JSON.stringify(S); try { await navigator.clipboard.writeText(t); say('Copied.'); } catch { $('txt').value = t; $('txt').closest('details').open = true; say('Copy it from the box below.'); } };
$('load').onclick = () => { try { const d = JSON.parse($('txt').value); if (!Array.isArray(d.loops)) throw 0; S = fresh(); restore(d); for (const k in baked) delete baked[k]; refill(); say('Loaded.'); } catch { say("That isn't a set of settings from this page."); } };
(async () => { const d = await window.claude?.use?.('downloads'); if (!d) return; $('save').hidden = false; $('save').onclick = async () => { const o = { settings: S, sounds: S.loops.map(l => { const b = bake(l); return { id: l.id, name: l.name, rate: l.p.rate, hz: b.hz, loops: b.loops, bytes: b64(b.bytes) }; }) }; try { await d.save({ filename: 'mega-rally-sounds.json', data: JSON.stringify(o) }); say('Saved.'); } catch { say('Not saved.'); } }; })();
window.claude?.hot?.snapshot?.(() => S);
const up = () => { fill(); draw(); requestAnimationFrame(gauge); if (!needs().length) say(''); }; const boot = d => { if (d && d.loops) { S = fresh(); restore(d); } up(); };
if (window.claude?.hot?.ready) window.claude.hot.ready(boot); else boot(window.claude?.hot?.data);
const wavs = ['bang', 'gear']; let got = 0;
for (const n of wavs) fetch('clips/' + n + '.wav').then(r => { if (!r.ok) throw 0; return r.arrayBuffer(); }).then(b => { const v = new DataView(b); let p = 12; while (p < b.byteLength - 8 && v.getUint32(p) !== 0x64617461) p += 8 + v.getUint32(p + 4, true); const s = new Int16Array(b.slice(p + 8, p + 8 + (v.getUint32(p + 4, true) & ~1))); clips[n] = { rate: v.getUint32(24, true), data: Float32Array.from(s, x => x / 32768) }; if (++got === wavs.length) say(''); refill(); }).catch(() => say("The recording '" + n + "' didn't load. Reload the page to try again."));

new ResizeObserver(() => waves()).observe($('loopw'));
window.LAB = { get S() { return S; }, get D() { return D; }, chip, frame, fill, bake, loop, needs, get mem() { return mem; }, reset, set live(v) { live = v; }, set demo(v) { demo = v; } };
}
