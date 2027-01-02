// The sounds: a patch for the chip and a few notes. Part: [mul, detune, level down, attack, decay, sustain level down, sustain fall, release, key scale]
const P = (alg, fb, a, b, c, d, x = {}) => ({ alg, fb, ams: 0, pms: 0, lfo: 0, op: [a, b, c, d].map(o => ({ mul: o[0], dt: o[1], tl: o[2], ar: o[3], dr: o[4], sl: o[5], sr: o[6], rr: o[7], ks: o[8] || 0, am: 0, ssg: 0 })), ...x });
// The family: two detuned pairs, as in the first round's brass stab, which is still here as "Brass". edge: how far the pink parts are turned down (30 was the first stab; less is brighter).
// Every part stays at the note's own pitch, so it gets brighter without getting tinny. quiet: turned down, rise: attack speed, fade: how fast it dies
const BRASS = ({ edge = 26, quiet = 0, rise = 26, fade = 4, go = 8, noise = 5 } = {}) => P(4, noise, [1, 3, edge, rise - 2, 9, 2, 3, go], [1, 3, 10 + quiet, rise + 2, 7, 1, fade, go], [1, 7, edge + 2, rise - 4, 9, 2, 3, go], [1, 7, 10 + quiet, rise + 1, 7, 1, fade, go]);
const HORN = () => P(4, 5, [1, 3, 30, 23, 8, 2, 3, 7], [1, 3, 10, 28, 6, 1, 3, 7], [1, 7, 34, 21, 8, 2, 3, 7], [2, 7, 16, 27, 6, 1, 4, 7]); // the New record instrument
const PIPS = () => P(5, 3, [1, 0, 34, 31, 0, 0, 0, 12], [1, 0, 16, 31, 0, 0, 0, 12], [2, 3, 20, 31, 0, 0, 0, 12], [1, 7, 16, 31, 0, 0, 0, 12]);
const SOUNDS = [
  { id: 'move', g: 'Menu', name: 'Move', what: 'One short stab', seq: 'C4+G4+A#4:3', p: BRASS({ quiet: 6, rise: 29, go: 10 }) },
  { id: 'move2', g: 'Menu', name: 'Move, lighter', what: 'Two notes, higher', seq: 'G4+D5:3', p: BRASS({ quiet: 6, rise: 29, go: 11, edge: 29 }) },
  { id: 'change', g: 'Menu', name: 'Change', what: 'Left and right', seq: 'A#3+F4+G#4:3 C4+G4+A#4:7', p: BRASS({ quiet: 4, rise: 28, go: 9 }) },
  { id: 'choose1', g: 'Menu', name: 'Choose A', what: 'Up a fourth', seq: 'C4+G4+A#4:5 F4+C5+D#5:18', p: BRASS() },
  { id: 'choose2', g: 'Menu', name: 'Choose B', what: 'Climbs in three', seq: 'C4+G4+A#4:4 D#4+A#4+C#5:4 G4+D5+F5:18', p: BRASS() },
  { id: 'choose3', g: 'Menu', name: 'Choose C', what: 'Bends upwards', seq: 'C4+G4+A#4:5 D4+A4+C5>G4:12', p: BRASS({ go: 7 }) },
  { id: 'back', g: 'Menu', name: 'Back', what: 'Choose, going down', seq: 'F4+C5+D#5:4 C4+G4+A#4:12', p: BRASS({ quiet: 3, edge: 28 }) },
  { id: 'no', g: 'Menu', name: 'Not allowed', what: 'Low and sour', seq: 'C3+F#3+B3:4 -:2 C3+F#3+B3:9', p: BRASS({ edge: 24, go: 10 }) },
  { id: 'page', g: 'Menu', name: 'Next screen', what: 'Swells up an octave', seq: 'F3+C4+D#4>F4:18', p: BRASS({ rise: 18, edge: 27, go: 7 }) },
  { id: 'car', g: 'Menu', name: 'Car picked', what: 'Bass holds, chords climb', seq: 'C3+C4+G4+A#4:6 C3+D#4+A#4+C#5:6 C3+F4+C5+D#5:26', p: BRASS({ quiet: 2 }) },
  { id: 'start', g: 'Menu', name: 'To the race', what: 'Two knocks and a big one', seq: 'C3+C4+G4+A#4:5 C3+C4+G4+A#4:5 F3+F4+C5+D#5+G5:45', p: BRASS({ quiet: 3, edge: 25, go: 6 }) },
  { id: 'title', g: 'Menu', name: 'Title', what: 'The name appears', seq: 'F2+F3+C4+D#4+G4:70', p: BRASS({ quiet: 2, edge: 24, go: 5, fade: 6 }) },
  { id: 'pause', g: 'Menu', name: 'Pause', what: 'Small and low', seq: 'F4+C5:3 C4+G4:8', p: BRASS({ quiet: 4, edge: 30, go: 9 }) },
  { id: 'ready', g: 'Race', name: 'Countdown', what: '3, 2, 1. Longer now', seq: 'A4:20', p: PIPS() },
  { id: 'go', g: 'Race', name: 'Go', what: 'The same, an octave up', seq: 'A5:48', p: PIPS() },
  { id: 'lap', g: 'Race', name: 'Lap', what: 'New record, calmer', seq: 'C5+E4:5 F5+A4:24', p: HORN() },
  { id: 'last', g: 'Race', name: 'Last lap', what: 'Lap, with a push', seq: 'C5+E4:4 C5+E4:4 F5+A4:4 G5+B4:24', p: HORN() },
  { id: 'finish', g: 'Race', name: 'Finish', what: 'Over the line', seq: 'F4+A4+C5:6 G4+B4+D5:6 C5+E5+G5:40', p: HORN() },
  { id: 'medal', g: 'Race', name: 'Medal', what: 'A prize', seq: 'G4+C5:5 C5+E5:5 G4+D5:5 E5+G5:32', p: HORN() },
  { id: 'win', g: 'Race', name: 'New record', what: 'As it was', seq: 'C5+E4:6 C5+E4:3 C5+E4:3 F5+A4:9 G5+B4:9 C6+E5+G5:45', p: HORN() },
  { id: 'stab', g: 'Music', name: 'Brass', what: 'The first brass stab', seq: 'C4+G4+A#4:5 D4+A4+C5:16', p: P(4, 5, [1, 3, 30, 22, 9, 2, 3, 8], [1, 3, 10, 27, 7, 1, 4, 8], [1, 7, 32, 20, 9, 2, 3, 8], [1, 7, 10, 26, 7, 1, 4, 8]) },
  { id: 'bass', g: 'Music', name: 'Slap bass', what: 'Music', seq: 'E2:8 E3:4 D2:8', p: P(0, 5, [6, 0, 42, 31, 18, 8, 10, 8], [1, 3, 38, 31, 12, 3, 6, 8], [1, 0, 26, 31, 10, 3, 4, 8], [1, 0, 4, 31, 8, 2, 7, 9]) },
  { id: 'keys', g: 'Music', name: 'Electric piano', what: 'Music', seq: 'D4+F4+A4+C5:40', p: P(4, 3, [14, 0, 54, 31, 14, 9, 8, 6, 1], [1, 3, 14, 31, 7, 3, 6, 7], [1, 0, 38, 31, 9, 5, 5, 6], [1, 7, 12, 31, 7, 3, 6, 7]) },
  { id: 'lead', g: 'Music', name: 'Lead', what: 'Music', seq: 'A4:8 C5:8 E5:20', p: P(4, 6, [1, 0, 32, 31, 5, 1, 2, 9], [1, 3, 12, 29, 3, 1, 2, 9], [2, 3, 36, 31, 6, 2, 2, 9], [1, 7, 14, 29, 3, 1, 2, 9], { lfo: 13, pms: 2 }) },
  { id: 'kick', g: 'Music', name: 'Kick', what: 'Drums', seq: 'A3>C1:7', p: P(4, 2, [1, 0, 40, 31, 18, 15, 18, 12], [1, 0, 0, 31, 12, 15, 14, 12], [3, 0, 30, 31, 24, 15, 24, 12], [1, 0, 10, 31, 20, 15, 20, 12]) },
  { id: 'snare', g: 'Music', name: 'Snare', what: 'Drums', seq: 'A#3:8', p: P(4, 7, [15, 3, 0, 31, 4, 1, 4, 12], [7, 0, 8, 31, 15, 15, 15, 11], [1, 0, 22, 31, 18, 15, 18, 12], [1, 0, 6, 31, 17, 15, 17, 12]) },
  { id: 'hat', g: 'Music', name: 'Hi-hat', what: 'Drums', seq: 'C6:3', p: P(4, 7, [15, 3, 2, 31, 2, 1, 2, 12], [13, 0, 20, 31, 19, 15, 19, 13], [11, 7, 8, 31, 2, 1, 2, 12], [15, 0, 24, 31, 20, 15, 20, 13]) },
];
// Tunes. 16 steps to a bar; step: how many fiftieths each lasts (two numbers swing). Channels: bass, three for chords, drums, lead.
// bass and drums: one thing a step. chords: notes, then the steps it's played on in each bar as [step, length]. lead: note:steps
const bars = (...b) => b.join(' ').trim().split(/\s+/);
const TUNES = [
  { id: 't1', name: 'Pit lane', step: [6], by: 'keys', bass: bars('D2 - D3 - - D2 - C3 D2 - - A1 C2 - D2 -', 'A#1 - A#2 - - A#1 - A2 C2 - - G2 C2 C#2 C3 -'),
    chords: [['F4 A4 C5', [0, 4], [6, 3]], ['D4 F4 A4', [0, 4], [6, 3]]], extra: [[11, 4, 'E4 A4 C5'], [27, 4, 'E4 G4 A#4']], drums: bars('k h h h s h k h k h k h s h h k', 'k h h h s h k h h k k h s h s s') },
  { id: 't2', name: 'Morning stage', step: [6], by: 'keys', bass: bars('G1 - - G1 - - G2 - - G1 - G1 D2 - F#2 -', 'A1 - - A1 - - A2 - - A1 - A1 E2 - G2 -', 'F#1 - - F#1 - - F#2 - - F#1 - F#1 C#2 - E2 -', 'B1 - - B1 - - B2 - - B1 - A2 - A1 - G#1'),
    chords: [['F#4 B4 D5', [0, 4], [6, 3], [10, 4]], ['E4 A4 C#5', [0, 4], [6, 3], [10, 4]], ['E4 A4 C#5', [0, 4], [6, 3], [10, 4]], ['D4 F#4 A4', [0, 4], [6, 3], [10, 4]]],
    lead: 'D5:3 B4:3 D5:2 F#5:6 E5:2 C#5:3 A4:3 C#5:2 E5:8 A4:3 C#5:3 E5:2 A5:6 G#5:2 F#5:6 E5:2 D5:4 B4:4', drums: bars('k h h h s h k h h k k h s h h h', 'k h h h s h k h h k k h s h h h', 'k h h h s h k h h k k h s h h h', 'k h h h s h k h k h s h s s k s') },
  { id: 't3', name: 'After dark', step: [8], by: 'keys', bass: bars('A1 - - - - - A1 - E2 - - - G2 - - -', 'F1 - - - - - F1 - C2 - - - E2 - - -', 'D2 - - - - - D2 - A1 - - - C2 - - -', 'E1 - - - - - E1 - B1 - - - G#1 - B1 -'),
    chords: [['G4 B4 C5', [0, 9], [10, 5]], ['A4 C5 E5', [0, 9], [10, 5]], ['F4 A4 C5', [0, 9], [10, 5]], ['G#4 B4 D5', [0, 9], [10, 5]]],
    lead: '-:4 E5:4 D5:2 C5:2 B4:4 C5:6 A4:2 E4:8 -:4 F5:4 E5:2 D5:2 C5:4 B4:6 D5:2 G#4:4 B4:4', drums: bars('k - h - s - h - - k h - s - h h', 'k - h - s - h - - k h - s - h h', 'k - h - s - h - - k h - s - h h', 'k - h - s - h - k k h - s - s s') },
  { id: 't4', name: 'Flat out', step: [5], by: 'stab', bass: bars('E2 - E2 E2 '.repeat(4), 'C2 - C2 C2 '.repeat(4), 'D2 - D2 D2 '.repeat(4), 'B1 - B1 B1 B1 - B1 B1 B1 - B1 B1 D#2 - F#2 D#2'),
    chords: [['G4 B4 E5', [0, 3], [3, 3], [6, 7]], ['G4 C5 E5', [0, 3], [3, 3], [6, 7]], ['F#4 A4 D5', [0, 3], [3, 3], [6, 7]], ['F#4 B4 D#5', [0, 3], [3, 3], [6, 7]]],
    lead: 'B4:4 E5:4 G5:4 F#5:2 E5:2 E5:6 D5:2 C5:4 G4:4 D5:4 F#5:4 A5:4 G5:2 F#5:2 D#5:6 F#5:2 B4:8', drums: bars('k h h h s h h h k h k h s h h h '.repeat(3), 'k h h h s h h h k h k s s k s s') },
  { id: 't5', name: 'Podium', step: [8, 5], by: 'stab', bass: bars('F2 - F2 A2 - - C3 - D3 - C3 A2 - - F2 -', 'A#1 - A#1 D2 - - F2 - G2 - F2 D2 - - A#1 -', 'F2 - F2 A2 - - C3 - D3 - C3 A2 - - F2 -', 'C2 - C2 E2 - - G2 - A2 - G2 E2 - - C2 E2'),
    chords: [['D#4 A4 C5', [2, 2], [6, 3], [11, 2]], ['D4 G#4 C5', [2, 2], [6, 3], [11, 2]], ['D#4 A4 C5', [2, 2], [6, 3], [11, 2]], ['E4 A#4 D5', [2, 2], [6, 3], [11, 2]]],
    lead: 'C5:3 A4:1 C5:4 D#5:4 D5:4 D5:3 A#4:1 D5:4 F5:8 C5:3 D5:1 F5:4 A5:4 G#5:4 G5:4 E5:4 D5:4 C5:4', drums: bars('k - h k s - h - k k h - s - h s '.repeat(4)) },
];
if (typeof module !== 'undefined') module.exports = { SOUNDS, TUNES };
