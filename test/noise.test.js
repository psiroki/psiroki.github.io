import test from 'node:test';
import assert from 'node:assert/strict';
import { channelSeed, random01, squirrelNoise5 } from '../src/noise.js';
import { nameToSeed, SEED_COUNT, seedToName } from '../src/seeds.js';

// [position, seed, result] from the original C++ function.
const REFERENCE = [
  [0, 0, 377036288],
  [0, 1, 603375697],
  [0, 3735928559, 506427052],
  [1, 0, 3365260061],
  [1, 1, 2562153792],
  [1, 3735928559, 4151581038],
  [-1, 0, 4210126164],
  [-1, 1, 2718589994],
  [-1, 3735928559, 1123944098],
  [12345, 0, 2909241871],
  [12345, 1, 3375073029],
  [12345, 3735928559, 4124140476],
  [2147483647, 0, 2814593866],
  [2147483647, 1, 3244951440],
  [2147483647, 3735928559, 2258419113],
  [-2147483648, 0, 1738329363],
  [-2147483648, 1, 590072642],
  [-2147483648, 3735928559, 1939378516],
];

test('squirrelNoise5 matches the original', () => {
  for (const [position, seed, expected] of REFERENCE) {
    assert.equal(squirrelNoise5(position, seed), expected, `${position}, ${seed}`);
  }
});

test('random01 is evenly spread', () => {
  const seed = channelSeed(7, 'plan');
  const buckets = new Array(10).fill(0);
  for (let i = 0; i < 10000; i++) buckets[Math.floor(random01(i, seed) * 10)]++;
  for (const n of buckets) assert.ok(n > 850 && n < 1150, `${buckets}`);
});

test('every seed has its own name and back', () => {
  const names = new Set();
  for (let seed = 0; seed < SEED_COUNT; seed++) {
    const name = seedToName(seed);
    names.add(name);
    assert.equal(nameToSeed(name), seed);
  }
  assert.equal(names.size, SEED_COUNT);
  assert.equal(nameToSeed('Hajó-TEHÉN-ló'), nameToSeed('hajo-tehen-lo'));
  for (const bad of ['', 'macska', 'macska-traktor-kenguru', 'lo-lo-lo-lo']) assert.equal(nameToSeed(bad), null);
});
