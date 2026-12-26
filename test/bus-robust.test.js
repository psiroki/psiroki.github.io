import test from 'node:test';
import assert from 'node:assert/strict';
import { random01 } from '../src/noise.js';
import { drive, NOTHING, SEEDS, summary } from './helpers/drivers.js';

test('a child who does nothing at all still arrives', (t) => {
  const results = SEEDS.map((seed) => drive(seed, () => NOTHING));
  summary(t, results);
  for (const r of results) {
    assert.ok(r.time < 330);
    assert.equal(r.crooked, 0);
  }
});

test('so does one who mashes every button', (t) => {
  const results = SEEDS.map((seed) => drive(seed, (bus, track, time) => {
    const roll = (n) => random01(Math.floor(time * 2.5) * 8 + n, seed);
    return {
      steer: Math.floor(roll(0) * 3) - 1, drift: roll(1) < 0.5, nitro: roll(2) < 0.3, brake: roll(3) < 0.2,
    };
  }));
  summary(t, results);
});

test('holding one direction or the brake never gets stuck where momentum matters', () => {
  for (const seed of SEEDS.slice(0, 12)) {
    for (const steer of [-1, 1]) drive(seed, () => ({ steer }));
    drive(seed, (bus) => ({ steer: 0, brake: bus.speed > 9 }));
    drive(seed, () => ({ steer: 1, drift: true }));
  }
});

test('the faster speed settings are just as safe', () => {
  for (const rate of [2, 3]) {
    for (const seed of SEEDS.slice(0, 8)) {
      drive(seed, () => NOTHING, { rate });
      drive(seed, (bus, track, time) => {
        const roll = (n) => random01(Math.floor((time / rate) * 2.5) * 8 + n, seed);
        return { steer: Math.floor(roll(0) * 3) - 1, drift: roll(1) < 0.5, nitro: roll(2) < 0.3 };
      }, { rate });
    }
  }
});
