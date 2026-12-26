import test from 'node:test';
import assert from 'node:assert/strict';
import { isMainThread, parentPort, Worker, workerData } from 'node:worker_threads';
import { SEED_COUNT } from '../src/seeds.js';
import { createTrack, MAX_HEADING, MIN_BEND_RADIUS, ROAD_HALF_WIDTH } from '../src/track.js';

const SPEED = 25;
const WORKERS = 4;

/** Smallest free space between parts of the road that aren't neighbours, in metres. */
function clearance(track) {
  const stride = 4, apart = 50 / stride;
  const n = Math.floor(track.count / stride);
  const p = track.positions;
  let least = Infinity;
  for (let a = 0; a < n; a++) {
    const i = a * stride * 3;
    const edge = 2 * ROAD_HALF_WIDTH + track.shoulder[a * stride];
    for (let b = a + Math.ceil(apart); b < n; b++) {
      const j = b * stride * 3;
      // The road only ever moves towards -Z, except by a loop's size.
      if (p[i + 2] - p[j + 2] > 100) break;
      const d = Math.hypot(p[i] - p[j], p[i + 1] - p[j + 1], p[i + 2] - p[j + 2]);
      least = Math.min(least, d - edge - track.shoulder[b * stride]);
    }
  }
  return least;
}

/** Checks every WORKERS-th road and returns the lowest and highest values seen. */
function measure(first) {
  const range = {};
  const note = (name, v) => {
    const r = (range[name] ??= [Infinity, -Infinity]);
    r[0] = Math.min(r[0], v);
    r[1] = Math.max(r[1], v);
  };

  for (let seed = first; seed < SEED_COUNT; seed += WORKERS) {
    const track = createTrack(seed);
    const { count, pieces, curvature } = track;
    const kinds = (type) => pieces.filter((p) => p.type === type).length;
    note('seconds', track.length / SPEED);
    note('jumps', kinds('jump'));
    note('loops', kinds('loop'));
    note('stops', kinds('stop'));

    let left = 0, right = 0;
    for (let i = 0; i < count; i++) {
      assert.ok(Math.abs(track.heading[i]) <= MAX_HEADING + 1e-9);
      note('curvature', Math.abs(curvature[i]));
      note('height', track.positions[i * 3 + 1]);
      if (curvature[i] > 0.005) left++;
      if (curvature[i] < -0.005) right++;
      if (i > 0) {
        const u = track.ups, f = track.forwards, a = i * 3, b = a - 3;
        const turn = (v) => Math.acos(Math.min(1, v[a] * v[b] + v[a + 1] * v[b + 1] + v[a + 2] * v[b + 2]));
        note('turnPerMetre', turn(f));
        note('rollPerMetre', turn(u));
      }
    }
    note('leftMetres', left);
    note('rightMetres', right);
    for (const piece of pieces) {
      if (piece.type === 'winding') continue;
      for (let i = piece.start + 1; i < piece.start + piece.length && i < count; i++) assert.equal(curvature[i], 0);
    }
    note('clearance', clearance(track));
  }
  return range;
}

if (isMainThread) {
  test('the same seed gives the same road', () => {
    assert.deepEqual(createTrack(1234).positions, createTrack(1234).positions);
    assert.notDeepEqual(createTrack(1234).positions, createTrack(1235).positions);
  });

  test('every road keeps the promises of the design', async (t) => {
    const results = await Promise.all(Array.from({ length: WORKERS }, (_, first) => new Promise((resolve, reject) => {
      new Worker(new URL(import.meta.url), { workerData: { first } }).on('message', resolve).on('error', reject);
    })));
    const range = {};
    for (const name of Object.keys(results[0])) {
      range[name] = [Math.min(...results.map((r) => r[name][0])), Math.max(...results.map((r) => r[name][1]))];
    }
    for (const [name, [low, high]] of Object.entries(range)) t.diagnostic(`${name}: ${low.toFixed(3)} to ${high.toFixed(3)}`);

    assert.ok(range.seconds[0] >= 110 && range.seconds[1] <= 190);
    assert.deepEqual([range.jumps, range.loops, range.stops], [[3, 4], [1, 2], [5, 5]]);
    // A little slack, because the road is computed in steps of a metre.
    assert.ok(range.curvature[1] <= 1.05 / MIN_BEND_RADIUS);
    assert.ok(range.clearance[0] > 1, `parts of a road come too close: ${range.clearance[0]}`);
    assert.ok(range.leftMetres[0] > 150 && range.rightMetres[0] > 150);
    assert.ok(range.turnPerMetre[1] < 0.08);
  });
} else {
  parentPort.postMessage(measure(workerData.first));
}
