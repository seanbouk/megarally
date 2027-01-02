// Turns the two sound pages' own settings into what the game loads: node tools/sound/bake.js
// Run it after changing a sound in engine/lab.js or fm/sounds.js, then build. The results are kept in the repo, as the build has no Node:
//   disc/game/sounds.bin  the sample chip's memory: engines, tyres, knocks     disc/game/sounds.h  where each is, and the numbers to play them by
//   disc/game/fm.bin      the FM chip's patches and tunes (fm.h in the game)   disc/game/fm_songs.h  where each tune is
const fs = require('fs'), path = require('path'), at = f => path.join(__dirname, f), out = f => at('../../disc/game/' + f);
const P = require('./engine/pcm.js'), { SOUNDS } = require('./fm/sounds.js'), { patchWrites, noteWrites } = require('./fm/ym2612.js');

// ---- engines and tyres
const lab = fs.readFileSync(at('engine/lab.js'), 'utf8'), from = lab.indexOf('const E = ('), to = lab.indexOf('const fresh = ');
if (from < 0 || to < from) throw Error("engine/lab.js isn't laid out as expected");
const { LOOPS, CAST, SURF } = eval('(() => {' + lab.slice(from, to) + '; return { LOOPS, CAST, SURF }; })()');
function wav(name) {                                  // 16 bit, one channel
  const b = fs.readFileSync(at('engine/clips/' + name + '.wav')); let i = 12, rate, bits, chans;
  for (; ; i += 8 + b.readUInt32LE(i + 4) + (b.readUInt32LE(i + 4) & 1)) {
    const k = b.toString('latin1', i, i + 4);
    if (k === 'fmt ') { chans = b.readUInt16LE(i + 10); rate = b.readUInt32LE(i + 12); bits = b.readUInt16LE(i + 22); }
    if (k === 'data') break;
  }
  if (chans !== 1 || bits !== 16) throw Error(name + ' should be 16 bit mono');
  return { rate, data: Float32Array.from({ length: b.readUInt32LE(i + 4) >> 1 }, (_, k) => b.readInt16LE(i + 8 + k * 2) / 32768) };
}
const ram = Buffer.alloc(65536, 255), places = {}; let page = 0;
for (const l of LOOPS) {
  let r; if (l.src === 'engine') r = P.makeEngine(l.p); else if (l.src === 'tyre') r = P.makeTyre(l.p); else if (l.src === 'whine') r = P.makeWhine(l.p); else { const c = wav(l.clip); r = P.cutLoop(c.data, c.rate, l.p); }
  const b = Uint8Array.from(r.data, P.toByte), n = P.pages(b.length), once = l.src === 'clip' && !l.p.loop;
  if (page + n > 256) throw Error("the sounds don't fit in the chip's 64KB");
  ram.set(b, page * 256); places[l.id] = { page, loop: page * 256 + (once ? b.length : 0), step: l.p.rate / P.PCM_RATE * 2048, rpm: l.p.rpm }; page += n;
}
fs.writeFileSync(out('sounds.bin'), ram.subarray(0, page * 256));
const ids = LOOPS.map(l => l.id), R = Math.round, name = id => 'S_' + id.toUpperCase(), rows = (a, n = 20) => a.reduce((s, v, i) => s + (i % n ? ', ' : i ? ',\n    ' : '') + v, '');
const surf = k => { const s = SURF[k], p = places[s.loop]; return `{ ${name(s.loop)}, ${R(p.step * s.pitch)}, ${R(s.vol * 120)}, ${R(s.vol * 190)}, ${R(s.squeal * 130)} }`; };
fs.writeFileSync(out('sounds.h'), `/* Made by tools/sound/bake.js from the sound pages' settings. Don't edit */
#define SOUND_PAGES ${page}        /* of the chip's 256 */
enum { ${ids.map(name).join(', ')}, S_NONE };      /* each car's engine on power, then off */
static const struct { u16 page, loop; } sound_at[] = { ${ids.map(i => `{ ${places[i].page}, ${places[i].loop} }`).join(', ')} };
/* on, off: how fast to play each loop for each rpm, 1/65536 of the chip's pitch steps. rise: 115 x 65536 / the rev limit. low, high: the revs it changes gear at.
   air: 1 turbo, 2 supercharger; whine: how loud at most */
static const struct { u16 on, off, rise, idle, red, low, high, air, whine; } engines[] = {
${CAST.map((c, i) => { const k = ['on', 'off'].map(k => R(places['c' + i + k].step / places['c' + i + k].rpm * 65536)), air = ['', 'turbo', 'super'].indexOf(c.air); return `    { ${[...k, R(115 * 65536 / c.red), c.idle, c.red, R(c.red * .41), R(c.red * .9375), air, R(c.whi * (air === 2 ? 256 : 90))].join(', ')} },   /* ${c.name} */`; }).join('\n')}
};
/* gravel, tarmac, snow, grass: the loop, its pitch; how loud rolling, sliding and squealing are at most */
static const struct { u16 loop, step, roll, slide, squeal; } tyre_noise[] = { ${['gravel', 'tarmac', 'snow', 'grass'].map(surf).join(', ')} };
#define BANG_STEP ${R(places.bang.step * .75)}
#define GEAR_STEP ${R(places.gear.step)}
#define SQUEAL_STEP ${R(places.squeal.step)}
/* how loud a rival is, for each half metre away; how the turbo's sneeze dies away, each step */
static const u8 rival_loud[200] = { ${rows(Array.from({ length: 200 }, (_, i) => R(190 / (1 + (i / 2 / 9) ** 1.4))))} };
static const u8 sneeze[32] = { ${rows(Array.from({ length: 32 }, (_, i) => R(150 * Math.exp(-(i + 1) / 9))), 32)} };
`);
console.log(`sounds.bin ${(page / 4).toFixed(2)}KB of 64`);

// ---- menu and race sounds. A patch: 25 registers. A tune: its patch, how many channels it needs, then steps: notes | joined to the last one << 3 | quieter by << 4, how many fiftieths, two bytes a note. 255 ends it
const USED = { MOVE: 'move', CHANGE: 'change', CHOOSE: 'choose1', BACK: 'back', NO: 'no', PAGE: 'page', CAR: 'car', START: 'start', TITLE: 'title', PAUSE: 'pause', READY: 'ready', GO: 'go', LAP: 'lap', LAST: 'last', FINISH: 'finish', MEDAL: 'medal', WIN: 'win' };
const note = t => { const m = /^([A-G])(#)?(\d)$/.exec(t); return { C: 0, D: 2, E: 4, F: 5, G: 7, A: 9, B: 11 }[m[1]] + (m[2] ? 1 : 0) + 12 * (+m[3] + 1); };
const patches = [], songs = [], keys = [];
for (const id of Object.values(USED)) {
  const s = SOUNDS.find(s => s.id === id), w = patchWrites(s.p, 0), reg = r => w.find(x => x[1] === r)[2];
  if (s.p.lfo) throw Error(id + ': the game has no wobble');
  if (s.p.alg !== 4 && s.p.alg !== 5) throw Error(id + ': fm.h only turns down wirings 4 and 5');
  const regs = [reg(0xB0)]; for (let r = 0x30; r < 0x90; r += 16) for (const k of [0, 4, 8, 12]) regs.push(reg(r + k));
  let p = keys.indexOf(regs.join()); if (p < 0) { p = keys.push(regs.join()) - 1; patches.push(...regs); }
  const song = [p, 0], step = (notes, t, joined) => { const n = notes.length; if (s.p.alg === 5 && n > 1) throw Error(id + ': one note at a time on wiring 5'); song[1] = Math.max(song[1], n); song.push(n | (joined ? 8 : 0) | (n > 2 ? 5 : n > 1 ? 2 : 0) << 4, t, ...notes.flatMap(x => noteWrites(x, 0).map(y => y[2]))); };
  for (const w of s.seq.split(' ')) {
    const [, q, t] = /^(.+):(\d+)$/.exec(w), [a, b] = q.split('>'), T = +t; if (q === '-') { step([], T); continue; }
    const n = a.split('+').map(note); if (!b) { step(n, T); continue; }
    const by = note(b) - n[0], len = T - 1; step(n, 1); for (let i = 1; i < len; i++) step(n.map(x => x + by * i / len), i === len - 1 ? 2 : 1, true);      // a slide: a new pitch every step, without starting the note again
  }
  songs.push([...song, 255]);
}
let here = patches.length; const offs = songs.map(s => { const o = here; here += s.length; return o; });
fs.writeFileSync(out('fm.bin'), Buffer.from([...patches, ...songs.flat(), ...(here & 1 ? [255] : [])]));
fs.writeFileSync(out('fm_songs.h'), `/* Made by tools/sound/bake.js. Don't edit */\nenum { ${Object.keys(USED).map(k => 'FM_' + k).join(', ')} };\nstatic const u16 fm_songs[] = { ${offs.join(', ')} };\n`);
console.log(`fm.bin ${here} bytes, ${keys.length} patches`);
