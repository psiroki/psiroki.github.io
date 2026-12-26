// Random numbers that depend only on a position and a seed, with no state.

/**
 * SquirrelNoise5 by Squirrel Eiserloh, ported to JavaScript.
 * Licensed CC-BY-3.0 US: https://creativecommons.org/licenses/by/3.0/us/
 *
 * Hashes an integer position and a seed to 32 well-mixed bits.
 */
export function squirrelNoise5(position, seed = 0) {
  let bits = Math.imul(position, 0xd2a80a3f);
  bits = (bits + seed) | 0;
  bits ^= bits >>> 9;
  bits = (bits + 0xa884f197) | 0;
  bits ^= bits >>> 11;
  bits = Math.imul(bits, 0x6c736f4b);
  bits ^= bits >>> 13;
  bits = (bits + 0xb79f3abb) | 0;
  bits ^= bits >>> 15;
  bits = Math.imul(bits, 0x1b56c4f5);
  bits ^= bits >>> 17;
  return bits >>> 0;
}

/** Every use of randomness gets its own channel. Only ever append to this list. */
const CHANNELS = ['plan', 'heading', 'hills', 'scenery', 'music'];

/** The seed of one channel, so that changing one use doesn't disturb the others. */
export function channelSeed(seed, name) {
  const index = CHANNELS.indexOf(name);
  if (index < 0) throw new Error(`Unknown noise channel: ${name}`);
  return squirrelNoise5(index, squirrelNoise5(seed, 0));
}

/** From 0 up to but not including 1. */
export const random01 = (position, seed) => squirrelNoise5(position, seed) / 2 ** 32;

/** Smooth noise from -1 to 1, with a random height at every whole number. */
export function smoothNoise(x, seed) {
  const i = Math.floor(x), t = x - i;
  const a = random01(i, seed) * 2 - 1, b = random01(i + 1, seed) * 2 - 1;
  return a + (b - a) * t * t * t * (t * (t * 6 - 15) + 10);
}
