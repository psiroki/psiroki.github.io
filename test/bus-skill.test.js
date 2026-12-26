import test from 'node:test';
import assert from 'node:assert/strict';
import { createBus, CRUISE_SPEED, NITRO_SPEED } from '../src/bus.js';
import { createTrack } from '../src/track.js';
import { DT, drive, NOTHING, SEEDS, sensible, summary } from './helpers/drivers.js';

const good = SEEDS.map((seed) => drive(seed, sensible()));

test('steering well beats doing nothing', (t) => {
  const idle = SEEDS.map((seed) => drive(seed, () => NOTHING));
  summary(t, good);
  good.forEach((r, i) => assert.ok(r.time < idle[i].time));
});

test('sliding through bends charges the nitro, and using it is faster still', (t) => {
  const best = SEEDS.map((seed) => drive(seed, sensible((bus, ahead) => ({
    drift: Math.abs(ahead) > 0.015, nitro: bus.nitro > 0.4 && Math.abs(ahead) < 0.01,
  }))));
  summary(t, best);
  best.forEach((r, i) => {
    assert.ok(r.charged > good[i].charged + 0.5, `${r.charged} against ${good[i].charged}`);
    assert.ok(r.time < good[i].time, `${r.time} against ${good[i].time}`);
    assert.ok(r.fastest > CRUISE_SPEED + 5 && r.fastest <= NITRO_SPEED + 0.01);
  });
});

test('a crooked landing gives no nitro', () => {
  const track = createTrack(3);
  const jump = track.pieces.find((p) => p.type === 'jump');
  for (const [steer, straight] of [[0, true], [1, false]]) {
    const { bus, step } = createBus(track, { start: jump.start });
    let landing;
    while (!landing) landing = step({ steer: bus.airborne ? steer : 0 }, DT).find((e) => e.type === 'land');
    assert.equal(landing.straight, straight);
    assert.equal(bus.nitro > 0, straight);
  }
});

test('scraping along the edge of the road does not charge the nitro', () => {
  const { bus, step } = createBus(createTrack(3), { start: 60 });
  while (bus.shoulder < 1) step({ steer: 1 }, DT);
  const before = bus.nitro;
  for (let t = 0; t < 1; t += DT) step({ steer: 1, drift: true }, DT);
  assert.ok(bus.shoulder === 1 && bus.nitro === before);
});

test('a quick tap on the steering stays gentle at the faster speed settings', () => {
  /** Metres moved sideways within a second of real time by a tap of 0.2 seconds. */
  const tap = (rate) => {
    const { bus, step } = createBus(createTrack(3), { start: -200 });
    bus.speed = CRUISE_SPEED;
    let moved = 0;
    for (let time = 0; time < 1; time += DT / rate) {
      step({ steer: time < 0.2 ? 1 : 0 }, DT, rate);
      moved = Math.max(moved, Math.abs(bus.across));
    }
    return moved;
  };
  const slow = tap(1);
  for (const rate of [2, 3]) assert.ok(tap(rate) < slow * 1.8, `${tap(rate)} against ${slow}`);
});
