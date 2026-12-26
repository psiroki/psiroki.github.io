// Turns a seed into a road.
//
// The road is a chain of pieces: winding stretches, and between them straight
// pieces with something on them (stops, jumps, loops). It is stored as a sample
// every metre, each with a position and a full orientation, because "up" is not
// always the sky. Everything else (mesh, bus, camera) only reads the samples.
//
// World axes: +Y up. Heading 0 is towards -Z, and positive headings turn left.

import { channelSeed, random01, smoothNoise } from './noise.js';
import { addScaled, clamp, cross, dot, lerp, normalize, smootherstep } from './math.js';

export const STEP = 1;
export const ROAD_HALF_WIDTH = 7;
export const SHOULDER_WIDTH = 3.5;

/** What is painted on the road. */
export const PAINT = { none: 0, ramp: 1, stop: 2, chequers: 3 };

// Never reaching 90 degrees means that the road always makes progress along -Z,
// so it can't cross itself.
export const MAX_HEADING = (75 * Math.PI) / 180;
export const MIN_BEND_RADIUS = 38;
const EASY_BEND_RADIUS = 90;
const EASY_LENGTH = 500; // bends get tighter over this distance
const BEND_LENGTH = 95;
const TURN_EASE = 30;

const MAX_HILL_SLOPE = 0.11;
const HILL_LENGTH = 130;
const HILL_EASE = 50;
const BANK_PER_CURVATURE = 11; // about 16 degrees in the tightest bends

const JUMP = { approach: 40, ramp: 35, gap: 30, landing: 35, runout: 40, angle: 0.26 };
const LOOP = { approach: 45, length: 190, runout: 45, squeeze: 0.7, shift: 26, shoulder: 0.8 };

// The bus never gets slower than this (m/s) where it needs its momentum.
const JUMP_SPEED = 16, LOOP_SPEED = 20;
const FINISH_LINE = 42; // metres into the last piece

const LENGTHS = {
  start: 60,
  stop: 50,
  jump: JUMP.approach + JUMP.ramp + JUMP.gap + JUMP.landing + JUMP.runout,
  loop: LOOP.approach + LOOP.length + LOOP.runout,
  end: 130,
};

/** Which pieces follow each other: [{ type, start, length, side }]. */
function planPieces(seed) {
  let roll = 0;
  const random = () => random01(roll++, seed);

  const specials = [];
  const jumps = 3 + Math.floor(random() * 2), loops = 1 + Math.floor(random() * 2);
  for (let i = 0; i < jumps; i++) specials.push({ type: 'jump', order: random() });
  for (let i = 0; i < loops; i++) specials.push({ type: 'loop', order: random() });
  specials.sort((a, b) => a.order - b.order);
  // A loop straight away would be a bit much, so a jump always comes first.
  const firstJump = specials.findIndex(({ type }) => type === 'jump');
  specials.unshift(...specials.splice(firstJump, 1));

  // Spread the specials and the stops evenly, then merge the two rows.
  const spread = (items) => items.map(({ type }, i) =>
    ({ type, at: (i + 0.3 + random() * 0.4) / items.length }));
  const stops = Array.from({ length: 5 }, () => ({ type: 'stop' }));
  const features = [...spread(specials), ...spread(stops)].sort((a, b) => a.at - b.at);

  const pieces = [];
  let start = 0;
  const push = (type, length) => {
    pieces.push({ type, start, length, side: random() < 0.5 ? -1 : 1 });
    start += length;
  };
  push('start', LENGTHS.start);
  for (const { type } of features) {
    push('winding', Math.round(160 + random() * 120));
    push(type, LENGTHS[type]);
  }
  push('winding', 200);
  push('end', LENGTHS.end);
  return pieces;
}

/** Heading at each bend end: mostly left, right, left, right, always clearly bent. */
function headingKnot(i, seed) {
  if (i <= 0) return 0;
  const alternate = i % 2 ? 1 : -1;
  const surprise = random01(i, seed) < 0.2 ? -1 : 1;
  const startSide = random01(-1, seed) < 0.5 ? -1 : 1;
  const easyStart = Math.min(1, 0.4 + 0.15 * i);
  return alternate * surprise * startSide * easyStart * (0.35 + 0.65 * random01(i + 10000, seed));
}

/** Upward angle of the road within a jump, t metres from its start. */
function jumpPitch(t) {
  t -= JUMP.approach;
  if (t < 0) return 0;
  if (t < JUMP.ramp) return JUMP.angle * smootherstep(t / JUMP.ramp);
  t -= JUMP.ramp;
  // Over the gap the "road" is the path of a thrown object: a parabola.
  if (t < JUMP.gap) return Math.atan(Math.tan(JUMP.angle) * (1 - (2 * t) / JUMP.gap));
  t -= JUMP.gap;
  return -JUMP.angle * (1 - smootherstep(t / JUMP.landing));
}

/** Upward angle, sideways drift and shoulder width within a loop. */
function loopShape(t) {
  const x = clamp((t - LOOP.approach) / LOOP.length, 0, 1);
  return {
    // Turns slowly at the bottom and quickly at the top, like a real roller coaster.
    pitch: 2 * Math.PI * x - LOOP.squeeze * Math.sin(2 * Math.PI * x),
    drift: (LOOP.shift / LOOP.length) * 30 * (x * (1 - x)) ** 2,
  };
}

/** Moving average, with the ends repeated. */
function smooth(values, radius) {
  const n = values.length;
  const sums = new Float64Array(n + 1);
  for (let i = 0; i < n; i++) sums[i + 1] = sums[i] + values[i];
  return values.map((_, i) => {
    const a = Math.max(0, i - radius), b = Math.min(n, i + radius + 1);
    return (sums[b] - sums[a]) / (b - a);
  });
}

export function createTrack(seed) {
  const pieces = planPieces(channelSeed(seed, 'plan'));
  const last = pieces[pieces.length - 1];
  const length = last.start + last.length;
  const count = Math.round(length / STEP) + 1;

  const headingSeed = channelSeed(seed, 'heading'), hillSeed = channelSeed(seed, 'hills');

  // First pass: headings. In straight pieces we stop moving through the noise, so
  // the heading stays as it is. In bends that would be too tight we move through it
  // more slowly. Either way the heading itself never exceeds its limit.
  const heading = new Float64Array(count), curvature = new Float64Array(count);
  const pieceAt = new Array(count);
  let bend = 0;
  for (let i = 0, p = 0; i < count; i++) {
    const s = i * STEP;
    while (p < pieces.length - 1 && s >= pieces[p].start + pieces[p].length) p++;
    const piece = pieces[p];
    pieceAt[i] = piece;

    const k = Math.floor(bend), t = bend - k;
    const from = headingKnot(k, headingSeed), to = headingKnot(k + 1, headingSeed);
    heading[i] = MAX_HEADING * lerp(from, to, smootherstep(t));
    if (i > 0) curvature[i] = (heading[i] - heading[i - 1]) / STEP;

    if (piece.type !== 'winding') continue;
    const inside = Math.min(s - piece.start, piece.start + piece.length - s);
    const slope = MAX_HEADING * Math.abs(to - from) * 30 * (t * (1 - t)) ** 2; // per bend
    const limit = 1 / lerp(EASY_BEND_RADIUS, MIN_BEND_RADIUS, smootherstep(s / EASY_LENGTH));
    const rate = Math.min(1 / BEND_LENGTH, slope > 0 ? limit / slope : Infinity);
    bend += STEP * rate * smootherstep(inside / TURN_EASE);
  }
  const bank = smooth(smooth(curvature, 10), 10).map((c) => c * BANK_PER_CURVATURE);

  // Second pass: orientation, and position as the running sum of the directions.
  const positions = new Float32Array(count * 3), forwards = new Float32Array(count * 3);
  const ups = new Float32Array(count * 3), rights = new Float32Array(count * 3);
  const shoulder = new Float32Array(count), solid = new Uint8Array(count);
  const paint = new Uint8Array(count), minSpeed = new Float32Array(count);
  let position = [0, 0, 0];

  for (let i = 0; i < count; i++) {
    const s = i * STEP, piece = pieceAt[i], t = s - piece.start;
    let pitch = 0, drift = 0;
    shoulder[i] = SHOULDER_WIDTH;
    solid[i] = 1;

    if (piece.type === 'winding') {
      const inside = Math.min(t, piece.length - t);
      const wave = smoothNoise(s / HILL_LENGTH, hillSeed) + 0.4 * smoothNoise((s / HILL_LENGTH) * 2.3 + 500, hillSeed);
      // The second term keeps the road from wandering off too high or too low.
      const slope = MAX_HILL_SLOPE * wave - clamp(position[1] * 0.002, -0.08, 0.08);
      pitch = slope * smootherstep(inside / HILL_EASE);
    } else if (piece.type === 'jump') {
      pitch = jumpPitch(t);
      const lip = JUMP.approach + JUMP.ramp;
      if (t >= lip && t < lip + JUMP.gap) solid[i] = 0;
      if (t >= JUMP.approach && t < lip) paint[i] = PAINT.ramp;
      if (t >= JUMP.approach - 10 && t < lip + JUMP.gap) minSpeed[i] = JUMP_SPEED;
    } else if (piece.type === 'loop') {
      ({ pitch, drift } = loopShape(t));
      drift *= piece.side;
      if (t >= LOOP.approach - 15 && t < LOOP.approach + LOOP.length) minSpeed[i] = LOOP_SPEED;
      const edge = Math.min(t, piece.length - t) / (LOOP.approach - 5);
      shoulder[i] = lerp(SHOULDER_WIDTH, LOOP.shoulder, smootherstep(edge));
    } else if (piece.type === 'stop') {
      if (t >= 12 && t < piece.length - 12) paint[i] = PAINT.stop;
    } else if (t >= 40 && t < 44) {
      paint[i] = PAINT.chequers; // start and finish line
    }

    const h = [-Math.sin(heading[i]), 0, -Math.cos(heading[i])];
    const flatRight = [Math.cos(heading[i]), 0, -Math.sin(heading[i])];
    const c = Math.cos(pitch), n = Math.sin(pitch);
    const forward = normalize(addScaled([h[0] * c, n, h[2] * c], flatRight, drift));
    // Lean into the bend, then make it exactly perpendicular to forward.
    let up = [-h[0] * n, c, -h[2] * n];
    up = addScaled(up, flatRight, -Math.tan(bank[i]));
    up = normalize(addScaled(up, forward, -dot(up, forward)));

    positions.set(position, i * 3);
    forwards.set(forward, i * 3);
    ups.set(up, i * 3);
    rights.set(cross(forward, up), i * 3);
    position = addScaled(position, forward, STEP);
  }

  const read = (array, i) => [array[i * 3], array[i * 3 + 1], array[i * 3 + 2]];

  return {
    seed, length, count, pieces, heading, curvature, shoulder, solid, paint, minSpeed,
    finish: last.start + FINISH_LINE,
    positions, forwards, ups, rights,

    /** The piece of road at a distance, as { type, start, length }. */
    pieceAt: (s) => pieceAt[clamp(Math.floor(s / STEP), 0, count - 1)],

    /** The road at any distance. Before the start and after the end it goes straight on. */
    at(s) {
      const x = clamp(s / STEP, 0, count - 1);
      const i = Math.min(count - 2, Math.floor(x)), t = x - i;
      const mix = (array) => {
        const a = read(array, i), b = read(array, i + 1);
        return [lerp(a[0], b[0], t), lerp(a[1], b[1], t), lerp(a[2], b[2], t)];
      };
      const forward = normalize(mix(forwards));
      const up = normalize(mix(ups));
      return {
        position: addScaled(mix(positions), forward, s - x * STEP),
        forward,
        up,
        right: normalize(cross(forward, up)),
        shoulder: lerp(shoulder[i], shoulder[i + 1], t),
        solid: solid[i] === 1,
      };
    },
  };
}
