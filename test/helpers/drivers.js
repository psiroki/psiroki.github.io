// Simulated drivers for the tests.

import assert from 'node:assert/strict';
import { createBus } from '../../src/bus.js';
import { createTrack, ROAD_HALF_WIDTH } from '../../src/track.js';

export const DT = 1 / 120;
export const SEEDS = Array.from({ length: 48 }, (_, i) => i * 85 + 3);

/** Drives a whole road and returns what happened. driver(bus, track, time) gives the input. */
export function drive(seed, driver, options) {
  const track = createTrack(seed);
  const { bus, step } = createBus(track, options);
  const result = { time: 0, onShoulder: 0, jumps: 0, straight: 0, crooked: 0, fastest: 0, highest: 0, charged: 0, full: 0 };
  let nitro = 0;
  while (!(bus.finished && bus.speed < 0.5)) {
    const wasAirborne = bus.airborne;
    for (const event of step(driver(bus, track, result.time), DT, options?.rate)) {
      if (event.type === 'jump') result.jumps++;
      if (event.type === 'land') result[event.straight ? 'straight' : 'crooked']++;
      if (event.type === 'full') result.full++;
    }
    const i = Math.min(track.count - 1, Math.floor(bus.s));
    // Every number of the bus feeds into these sooner or later, so NaN shows up here.
    if (!Number.isFinite(bus.s + bus.across + bus.speed + bus.height + bus.roll + bus.pitch + bus.heave)) assert.fail('not a number');
    if (Math.abs(bus.across) > ROAD_HALF_WIDTH + track.shoulder[i] - 1) assert.fail(`off the road: ${bus.across}`);
    if (Math.abs(bus.yaw) > 1.2) assert.fail(`turned too far: ${bus.yaw}`);
    if (!bus.airborne && !wasAirborne && !track.solid[Math.max(0, i - 1)] && !track.solid[i]) assert.fail('driving on air');
    if (track.pieceAt(bus.s).type === 'loop' && track.minSpeed[i] && track.ups[i * 3 + 1] < 0.5) {
      if (bus.speed < 19) assert.fail(`too slow in a loop: ${bus.speed}`);
    }
    result.charged += Math.max(0, bus.nitro - nitro);
    nitro = bus.nitro;
    result.time += DT;
    result.onShoulder += bus.shoulder > 0.5 ? DT : 0;
    result.fastest = Math.max(result.fastest, bus.speed);
    result.highest = Math.max(result.highest, bus.height);
    if (result.time > 600) assert.fail(`stuck at ${bus.s} of ${track.length}`);
  }
  assert.equal(result.jumps, track.pieces.filter((p) => p.type === 'jump').length);
  assert.equal(result.straight + result.crooked, result.jumps);
  return result;
}

export const summary = (t, results) => {
  const parts = Object.keys(results[0]).map((name) => {
    const v = results.map((r) => r[name]);
    return `${name} ${Math.min(...v).toFixed(1)}..${Math.max(...v).toFixed(1)}`;
  });
  t.diagnostic(parts.join(', '));
};

export const NOTHING = { steer: 0 };

/** A decent driver: steers for a point ahead, and slides in tight bends if asked to. */
export const sensible = (extra = () => ({})) => (bus, track, time) => {
  const ahead = track.curvature[Math.min(track.count - 1, Math.floor(bus.s + 12))];
  const steer = Math.max(-1, Math.min(1, ahead * 22 + bus.across * 0.12 - bus.yaw * 1.2));
  return { steer, ...extra(bus, ahead, time) };
};
