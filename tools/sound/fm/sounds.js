// The starting sounds: a patch for the chip and a few notes. Part: [mul, detune, level down, attack, decay, sustain level down, sustain fall, release, key scale]
const P = (alg, fb, a, b, c, d, x = {}) => ({ alg, fb, ams: 0, pms: 0, lfo: 0, op: [a, b, c, d].map(o => ({ mul: o[0], dt: o[1], tl: o[2], ar: o[3], dr: o[4], sl: o[5], sr: o[6], rr: o[7], ks: o[8] || 0, am: 0, ssg: 0 })), ...x });
const SOUNDS = [
  { id: 'tick', name: 'Wood tick', what: 'Moving the cursor', seq: 'C6:3', p: P(4, 0, [7, 0, 30, 31, 20, 15, 20, 12], [1, 0, 6, 31, 17, 15, 17, 12], [3, 0, 40, 31, 22, 15, 20, 12], [2, 0, 12, 31, 18, 15, 18, 12]) },
  { id: 'blip', name: 'Soft blip', what: 'Moving, gentler', seq: 'A5:3', p: P(4, 2, [2, 0, 40, 31, 14, 15, 14, 9], [1, 0, 8, 31, 14, 15, 14, 9], [1, 3, 46, 31, 14, 15, 14, 9], [1, 7, 14, 31, 14, 15, 14, 9]) },
  { id: 'two', name: 'Two step', what: 'Changing car or course', seq: 'E5:4 A5:8', p: P(4, 4, [1, 0, 32, 31, 12, 4, 8, 8], [1, 0, 8, 31, 10, 3, 10, 8], [2, 3, 38, 31, 12, 4, 8, 8], [1, 7, 12, 31, 10, 3, 10, 8]) },
  { id: 'stab', name: 'Brass stab', what: 'Choosing', seq: 'C4+G4+A#4:5 D4+A4+C5:16', p: P(4, 5, [1, 3, 30, 22, 9, 2, 3, 8], [1, 3, 10, 27, 7, 1, 4, 8], [1, 7, 32, 20, 9, 2, 3, 8], [1, 7, 10, 26, 7, 1, 4, 8]) },
  { id: 'back', name: 'Step back', what: 'Going back', seq: 'A4:4 D4:8', p: P(4, 4, [1, 0, 34, 31, 12, 4, 8, 8], [1, 0, 8, 31, 11, 3, 11, 8], [1, 3, 40, 31, 12, 4, 8, 8], [1, 7, 12, 31, 11, 3, 11, 8]) },
  { id: 'no', name: 'Not allowed', what: 'A locked course', seq: 'D#3:5 -:2 D#3:10', p: P(4, 7, [1, 3, 22, 31, 4, 1, 4, 10], [1, 0, 14, 31, 4, 1, 4, 10], [2, 7, 26, 31, 4, 1, 4, 10], [1, 3, 14, 31, 4, 1, 4, 10]) },
  { id: 'coin', name: 'Coin bell', what: 'Starting, or a medal', seq: 'B5:4 E6:40', p: P(4, 0, [7, 0, 38, 31, 10, 6, 7, 5], [2, 0, 12, 31, 7, 15, 7, 5], [9, 3, 48, 31, 13, 8, 9, 5], [1, 7, 18, 31, 8, 15, 8, 5]) },
  { id: 'ready', name: 'Countdown', what: '3, 2, 1', seq: 'A4:12', p: P(5, 3, [1, 0, 34, 31, 0, 0, 0, 12], [1, 0, 16, 31, 0, 0, 0, 12], [2, 3, 20, 31, 0, 0, 0, 12], [1, 7, 16, 31, 0, 0, 0, 12]) },
  { id: 'go', name: 'Go', what: 'The green light', seq: 'A5+E5:40', p: P(5, 4, [1, 0, 30, 31, 0, 0, 2, 9], [1, 0, 16, 31, 0, 0, 3, 9], [2, 3, 20, 31, 0, 0, 3, 9], [1, 7, 16, 31, 0, 0, 3, 9]) },
  { id: 'lap', name: 'Lap bell', what: 'Crossing the line', seq: 'G5:6 G5:6 C6:36', p: P(4, 1, [7, 3, 34, 31, 9, 5, 6, 5], [2, 0, 12, 31, 8, 15, 7, 5], [14, 0, 46, 31, 14, 9, 10, 5], [2, 7, 16, 31, 9, 15, 8, 5]) },
  { id: 'win', name: 'New record', what: 'A best time', seq: 'C5+E4:6 C5+E4:3 C5+E4:3 F5+A4:9 G5+B4:9 C6+E5+G5:45', p: P(4, 5, [1, 3, 30, 23, 8, 2, 3, 7], [1, 3, 10, 28, 6, 1, 3, 7], [1, 7, 34, 21, 8, 2, 3, 7], [2, 7, 16, 27, 6, 1, 4, 7]) },
  { id: 'whoosh', name: 'Sweep', what: 'One screen to the next', seq: 'C3>C6:18', p: P(0, 7, [13, 0, 12, 31, 0, 0, 0, 8], [7, 3, 22, 31, 0, 0, 0, 8], [3, 0, 26, 31, 0, 0, 0, 8], [1, 0, 14, 17, 9, 15, 9, 8]) },
  { id: 'rev', name: 'Rev', what: 'Picking your car', seq: 'C1>C3:22 C3>G1:26', p: P(3, 7, [1, 3, 24, 31, 0, 0, 0, 7], [2, 0, 24, 31, 0, 0, 0, 7], [1, 7, 22, 31, 0, 0, 0, 7], [1, 0, 6, 26, 0, 0, 5, 7]) },
  { id: 'hit', name: 'Big hit', what: 'The title', seq: 'C2+C3+G3+C4:60', p: P(4, 6, [1, 3, 22, 31, 12, 4, 6, 5], [1, 3, 10, 31, 9, 3, 7, 5], [3, 7, 28, 31, 14, 6, 7, 5], [2, 7, 14, 31, 10, 4, 8, 5]) },
  { id: 'bass', name: 'Slap bass', what: 'Music', seq: 'E2:8 E3:4 D2:8', p: P(0, 5, [6, 0, 42, 31, 18, 8, 10, 8], [1, 3, 38, 31, 12, 3, 6, 8], [1, 0, 26, 31, 10, 3, 4, 8], [1, 0, 4, 31, 8, 2, 7, 9]) },
  { id: 'keys', name: 'Electric piano', what: 'Music', seq: 'D4+F4+A4+C5:40', p: P(4, 3, [14, 0, 54, 31, 14, 9, 8, 6, 1], [1, 3, 14, 31, 7, 3, 6, 7], [1, 0, 38, 31, 9, 5, 5, 6], [1, 7, 12, 31, 7, 3, 6, 7]) },
  { id: 'lead', name: 'Lead', what: 'Music', seq: 'A4:8 C5:8 E5:20', p: P(4, 6, [1, 0, 32, 31, 5, 1, 2, 9], [1, 3, 12, 29, 3, 1, 2, 9], [2, 3, 36, 31, 6, 2, 2, 9], [1, 7, 14, 29, 3, 1, 2, 9], { lfo: 13, pms: 2 }) },
  { id: 'kick', name: 'Kick', what: 'Drums', seq: 'A3>C1:7', p: P(4, 2, [1, 0, 40, 31, 18, 15, 18, 12], [1, 0, 0, 31, 12, 15, 14, 12], [3, 0, 30, 31, 24, 15, 24, 12], [1, 0, 10, 31, 20, 15, 20, 12]) },
  { id: 'snare', name: 'Snare', what: 'Drums', seq: 'A#3:8', p: P(4, 7, [15, 3, 0, 31, 4, 1, 4, 12], [7, 0, 8, 31, 15, 15, 15, 11], [1, 0, 22, 31, 18, 15, 18, 12], [1, 0, 6, 31, 17, 15, 17, 12]) },
  { id: 'hat', name: 'Hi-hat', what: 'Drums', seq: 'C6:3', p: P(4, 7, [15, 3, 2, 31, 2, 1, 2, 12], [13, 0, 20, 31, 19, 15, 19, 13], [11, 7, 8, 31, 2, 1, 2, 12], [15, 0, 24, 31, 20, 15, 20, 13]) },
];
// Two bars of 16 steps, six fiftieths each (125 beats a minute). Channels: bass, three for chords, drums. The sixth is kept for the menu
const GROOVE = { step: 6, bass: 'D2 - D3 - - D2 - C3 D2 - - A1 C2 - D2 - A#1 - A#2 - - A#1 - A2 C2 - - G2 C2 C#2 C3 -'.split(' '),
  keys: [['F4', 'A4', 'C5', 0, 4], ['F4', 'A4', 'C5', 6, 3], ['E4', 'A4', 'C5', 11, 4], ['D4', 'F4', 'A4', 16, 4], ['D4', 'F4', 'A4', 22, 3], ['E4', 'G4', 'A#4', 27, 4]],
  drums: 'k h h h s h k h k h k h s h h k k h h h s h k h h k k h s h s s'.split(' ') };
if (typeof module !== 'undefined') module.exports = { SOUNDS, GROOVE };
