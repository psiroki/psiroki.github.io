import test from 'node:test';
import assert from 'node:assert/strict';
import { compose, STYLE_NAMES } from '../src/audio/composer.js';
import { channelSeed } from '../src/noise.js';
import { SEED_COUNT } from '../src/seeds.js';

const pieceOf = (seed) => compose(channelSeed(seed, 'music'));
const DRUMS = ['kick', 'snare', 'hat', 'openHat', 'crash', 'tom'];
const ROADS = Array.from({ length: 512 }, (_, i) => i * (SEED_COUNT / 512) + (i % 8));

test('a road always has the same music, and other roads have other music', () => {
  assert.deepEqual(pieceOf(5).notes, pieceOf(5).notes);
  const melodies = new Set(ROADS.map((seed) => JSON.stringify(pieceOf(seed).notes.filter((n) => n.voice === 'lead'))));
  assert.equal(melodies.size, ROADS.length);
});

test('all styles are used about equally', (t) => {
  const counts = Object.fromEntries(STYLE_NAMES.map((name) => [name, 0]));
  for (const seed of ROADS) counts[pieceOf(seed).style]++;
  t.diagnostic(JSON.stringify(counts));
  for (const n of Object.values(counts)) assert.ok(n > ROADS.length / 5);
});

test('everything is in key, in range, and the melody fits the chords', () => {
  for (const seed of ROADS) {
    const { notes, tonic, scale, beats, chordAt } = pieceOf(seed);
    const inKey = (pitch) => scale.includes((((pitch - tonic) % 12) + 12) % 12);
    let sung = 0;
    for (const n of notes) {
      if (!(n.beat >= 0 && n.beat < beats && n.length > 0 && n.volume > 0 && n.volume <= 1)) assert.fail(JSON.stringify(n));
      if (DRUMS.includes(n.voice)) continue;
      if (!inKey(n.pitch)) assert.fail(`out of key: ${JSON.stringify(n)}`);
      if (n.voice === 'bass' && (n.pitch < 31 || n.pitch > 56)) assert.fail(`bass ${n.pitch}`);
      if (n.voice !== 'lead') continue;
      sung += n.length;
      if (n.pitch < 58 || n.pitch > 88) assert.fail(`lead ${n.pitch}`);
      if (n.length >= 1.2) {
        const chord = [0, 2, 4, 6, 8].map((c) => scale[(chordAt((n.beat + 0.5) % beats) + c) % 7]);
        if (!chord.includes((((n.pitch - tonic) % 12) + 12) % 12)) assert.fail(`doesn't fit: ${JSON.stringify(n)}`);
      }
    }
    assert.ok(sung > beats * 0.3 && sung < beats * 0.75, `the melody plays ${sung} of ${beats} beats`);
  }
});
