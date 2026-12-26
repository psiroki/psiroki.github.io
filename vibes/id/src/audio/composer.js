// Writes a piece of driving music for a seed. Pure data, no sound: see music.js.
//
// Three styles: a synthwave night drive, jazz-fusion, and a steady motorik groove.
// Chords are sevenths and ninths. The melody keeps to a two-bar rhythm that comes back
// changed, rests between its phrases, and leans on the colourful notes of the chords.

import { random01 } from '../noise.js';

const MINOR = [0, 2, 3, 5, 7, 8, 10], DORIAN = [0, 2, 3, 5, 7, 9, 10], MAJOR = [0, 2, 4, 5, 7, 9, 11];
export const STEPS = 16; // per bar
const BARS_PER_SECTION = 8;

// Chords are scale degrees, one per bar. Patterns are written in sixteenths:
// bass [start, length, scale steps above the root, volume], drums [start, volume].
const STYLES = {
  night: {
    scales: [MINOR], bpm: [98, 114], swing: 0, keys: 'pad',
    chords: [
      [0, 0, 5, 5, 2, 2, 6, 6], [0, 0, 3, 3, 5, 5, 4, 4], [5, 5, 6, 6, 0, 0, 0, 2], [3, 3, 0, 0, 5, 5, 6, 6],
    ],
    comping: [[[0, 16, 0.8]]],
    bass: [
      [0, 2, 4, 6, 8, 10, 12, 14].map((s, i) => [s, 1.6, 0, i % 2 ? 0.75 : 1]),
      [0, 2, 4, 6, 8, 10, 12, 14].map((s, i) => [s, 1.5, i % 2 ? 7 : 0, i % 2 ? 0.7 : 1]),
      [[0, 2, 0, 1], [3, 1, 0, 0.7], [4, 2, 0, 0.9], [6, 2, 7, 0.7], [8, 2, 0, 1], [11, 1, 0, 0.7], [12, 2, 0, 0.9], [14, 2, 4, 0.8]],
    ],
    kick: [[[0, 1], [4, 1], [8, 1], [12, 1]], [[0, 1], [8, 1], [10, 0.8]]],
    snare: [[4, 1], [12, 1]],
    hats: [[2, 1], [6, 1], [10, 1], [14, 1], [0, 0.4], [4, 0.4], [8, 0.4], [12, 0.4]],
  },
  fusion: {
    scales: [MAJOR, DORIAN], bpm: [108, 122], swing: 0.12, keys: 'piano',
    chords: [
      [3, 4, 2, 5, 3, 4, 0, 0], [1, 4, 0, 5, 1, 4, 0, 0], [3, 2, 1, 0, 3, 2, 1, 4], [0, 3, 0, 3, 5, 4, 3, 4],
    ],
    comping: [
      [[0, 3, 0.9], [6, 1.5, 0.7], [10, 4, 0.85]], [[2, 1.5, 0.7], [4, 1.2, 0.5], [7, 5, 0.9], [14, 1.5, 0.6]],
      [[0, 1.5, 0.8], [3, 3, 0.8], [8, 1.2, 0.5], [11, 4, 0.9]],
    ],
    bass: [
      [[0, 2.5, 0, 1], [3, 1, 0, 0.6], [6, 2, 7, 0.8], [8, 1.5, 0, 0.9], [10, 2, 4, 0.9], [13, 1, 6, 0.6], [14, 2, 7, 0.8]],
      [[0, 3, 0, 1], [6, 1, 0, 0.7], [7, 3, 4, 0.9], [11, 1, 7, 0.7], [12, 2, 6, 0.8], [15, 1, 4, 0.6]],
      [[0, 1.5, 0, 1], [2, 1, 7, 0.7], [5, 1, 0, 0.6], [6, 3, 0, 0.9], [10, 1.5, 4, 0.8], [12, 1, 6, 0.7], [14, 2, 7, 0.8]],
    ],
    kick: [[[0, 1], [6, 0.7], [10, 0.9]], [[0, 1], [7, 0.8], [10, 0.7]]],
    snare: [[4, 1], [12, 1], [9, 0.2], [15, 0.25]],
    hats: Array.from({ length: 16 }, (_, s) => [s, s % 4 === 2 ? 1 : s % 2 ? 0.35 : 0.6]),
  },
  motorik: {
    scales: [DORIAN, MINOR], bpm: [122, 136], swing: 0, keys: 'organ',
    chords: [
      [0, 0, 0, 0, 3, 3, 0, 0], [0, 0, 6, 6, 3, 3, 0, 0], [0, 0, 0, 0, 5, 5, 6, 6], [2, 2, 6, 6, 3, 3, 0, 0],
    ],
    comping: [[[0, 7, 0.7], [10, 6, 0.6]], [[2, 2, 0.7], [6, 2, 0.7], [10, 2, 0.7], [14, 2, 0.7]]],
    bass: [
      [0, 2, 4, 6, 8, 10, 12, 14].map((s, i) => [s, 1.8, [0, 0, 0, 0, 0, 0, 4, 6][i], i % 2 ? 0.8 : 1]),
      [[0, 3, 0, 1], [4, 1.5, 0, 0.8], [6, 2, 7, 0.8], [8, 3, 0, 1], [12, 1.5, 6, 0.8], [14, 2, 4, 0.8]],
    ],
    kick: [[[0, 1], [2, 0.7], [6, 0.8], [8, 1], [10, 0.7], [14, 0.8]]],
    snare: [[4, 0.9], [12, 0.9]],
    hats: [0, 2, 4, 6, 8, 10, 12, 14].map((s) => [s, s % 4 ? 0.9 : 0.6]),
  },
};
export const STYLE_NAMES = Object.keys(STYLES);

// Two-bar melody rhythms: [start, length] in sixteenths, with room to breathe.
const PHRASES = [
  [[0, 3], [3, 3], [6, 8], [22, 2], [24, 2], [26, 6]],
  [[2, 2], [4, 2], [6, 6], [14, 9], [26, 2], [28, 4]],
  [[0, 6], [6, 2], [8, 2], [10, 7], [20, 2], [22, 2], [24, 7]],
  [[4, 3], [7, 3], [10, 7], [18, 2], [20, 3], [23, 8]],
  [[0, 2], [3, 2], [6, 2], [8, 7], [16, 3], [19, 3], [22, 8]],
  [[6, 2], [8, 3], [11, 5], [16, 10], [28, 2], [30, 2]],
];
const ENDINGS = [[[0, 3], [3, 3], [6, 14]], [[2, 2], [4, 3], [7, 3], [10, 14]], [[0, 6], [6, 6], [12, 12]]];

const CHORD = [0, 2, 4, 6, 8]; // root, third, fifth, seventh, ninth

/**
 * Returns { style, bpm, beats, scale, tonic, notes }, with notes sorted by beat:
 * { beat, length, voice, pitch (MIDI number), volume }
 */
export function compose(seed) {
  let roll = 0;
  const random = () => random01(roll++, seed);
  const pick = (list) => list[Math.floor(random() * list.length)];

  const styleName = pick(STYLE_NAMES), style = STYLES[styleName];
  const scale = pick(style.scales);
  const tonic = 50 + Math.floor(random() * 10);
  const bpm = style.bpm[0] + Math.floor(random() * (style.bpm[1] - style.bpm[0] + 1));

  const pitchOf = (step) => {
    const octave = Math.floor(step / 7);
    return tonic + scale[step - octave * 7] + 12 * octave;
  };
  /** Moves a pitch by octaves into the twelve notes from low upwards. */
  const fold = (pitch, low) => low + ((((pitch - low) % 12) + 12) % 12);

  const notes = [];
  /** start and length in sixteenths from the beginning of the piece. */
  function add(start, length, voice, pitch, volume) {
    const late = start % 2 === 1 ? style.swing : 0;
    notes.push({ beat: (start + late) / 4, length: length / 4, voice, pitch, volume });
  }

  /** A theme: rhythm and moves, without pitches yet, so it can follow any chords. */
  function theme() {
    const move = () => pick([-2, -1, -1, 1, 1, 2, 3, -3]);
    const rhythm = pick(PHRASES), ending = pick(ENDINGS);
    const first = rhythm.map(move);
    const answer = first.map((m, i) => (i < first.length / 2 ? m : move()));
    return {
      start: 2 + Math.floor(random() * 4),
      phrases: [[rhythm, first], [rhythm, answer], [rhythm, first], [ending, ending.map(move)]],
    };
  }

  function playTheme({ start, phrases }, from, chords, volume) {
    phrases.forEach(([rhythm, moves], p) => {
      let step = start; // every phrase sets off from the same place
      rhythm.forEach(([at, length], i) => {
        const time = p * 2 * STEPS + at;
        // A note just before the bar line belongs to the next chord already.
        const degree = chords[Math.floor((time + 2) / STEPS) % chords.length];
        step += moves[i];
        if (step > 9) step -= 4;
        if (step < -2) step += 4;
        if (length >= 5) {
          // Long notes rest on the chord, but rather not on its root.
          const fits = (s) => CHORD.slice(1).some((c) => (degree + c - s) % 7 === 0);
          while (!fits(step)) step += moves[i] > 0 ? -1 : 1;
        }
        add(from + time, length * 0.92, 'lead', pitchOf(step) + 12, volume * (length >= 5 ? 1 : 0.85));
      });
    });
  }

  function playSection(section, { chords, melody, bass, comping, kick, drums = 1, keys = 1, pluck = false }) {
    const from = section * BARS_PER_SECTION * STEPS;
    chords.forEach((degree, bar) => {
      const start = from + bar * STEPS, lastBar = bar === BARS_PER_SECTION - 1;

      if (bass) {
        const root = fold(pitchOf(degree), 31);
        for (const [at, length, above, volume] of bass) {
          add(start + at, length, 'bass', root + pitchOf(degree + above) - pitchOf(degree), volume);
        }
      }

      // Third, fifth, seventh and ninth, close together; the bass has the root.
      const voicing = CHORD.slice(1).map((c) => fold(pitchOf(degree + c), 54));
      const held = style.keys === 'pad' && bar % 2 === 0 && chords[bar + 1] === degree;
      const repeated = style.keys === 'pad' && bar % 2 === 1 && chords[bar - 1] === degree;
      for (const [at, length, volume] of comping) {
        if (repeated) break;
        for (const pitch of voicing) add(start + at, held ? 2 * STEPS : length, style.keys, pitch, volume * keys);
      }

      // Runs through the chord in sixteenths. Heard in the break and while sliding.
      const run = [0, 2, 4, 6, 7, 6, 4, 2].map((c) => fold(pitchOf(degree + (c === 7 ? 0 : c)), c === 7 ? 78 : 66));
      for (let s = 0; s < STEPS; s++) {
        add(start + s, 0.9, 'arpeggio', run[s % run.length], s % 4 === 0 ? 1 : 0.75);
        if (pluck) add(start + s, 0.9, 'pluck', run[s % run.length], (s % 4 === 0 ? 0.8 : 0.55) * (0.4 + (0.6 * bar) / 7));
      }

      if (!drums) return;
      if (bar === 0 && section > 0) add(start, 6, 'crash', 0, 0.8);
      const filling = lastBar;
      for (const [at, volume] of kick) if (!filling || at < 8) add(start + at, 1, 'kick', 0, volume * drums);
      for (const [at, volume] of style.snare) if (!filling || at < 12) add(start + at, 1, 'snare', 0, volume * drums);
      for (const [at, volume] of style.hats) add(start + at, 0.5, 'hat', 0, volume * drums);
      if (!filling && bar % 2 === 1) add(start + 14, 1.8, 'openHat', 0, 0.7 * drums);
      if (filling) [[10, 57], [11, 57], [12, 52], [13, 52], [14, 45], [15, 45]].forEach(([at, pitch]) => add(start + at, 1.5, 'tom', pitch, 0.9));
    });
    if (melody) playTheme(melody, from, chords, 1);
  }

  const verseChords = pick(style.chords);
  const chorusChords = pick(style.chords.filter((c) => c !== verseChords));
  const verse = { chords: verseChords, melody: theme(), bass: pick(style.bass), comping: pick(style.comping), kick: pick(style.kick) };
  const chorus = { chords: chorusChords, melody: theme(), bass: pick(style.bass), comping: pick(style.comping), kick: pick(style.kick) };
  const arrangement = [
    { ...verse, melody: null }, // the groove by itself
    verse,
    chorus,
    { ...verse, melody: null, bass: null, drums: 0, pluck: true, keys: 0.8 }, // a break
    { ...verse, pluck: true },
    chorus,
  ];
  arrangement.forEach((part, i) => playSection(i, part));

  notes.sort((x, y) => x.beat - y.beat);
  return {
    style: styleName, bpm, tonic, scale, notes,
    beats: arrangement.length * BARS_PER_SECTION * 4,
    chordAt: (beat) => arrangement[Math.floor(beat / 32)].chords[Math.floor(beat / 4) % 8],
  };
}
