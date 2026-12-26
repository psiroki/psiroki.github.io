import { add, addScaled, clamp, dot, lookAt, normalize, perspective, scale, sub } from './math.js';

const BEHIND = 15, ABOVE = 5.2;
const AHEAD = 11, TARGET_ABOVE = 1.6;
const SMOOTHING = [-6, -3, 0, 3, 6];

/** The road around a distance, averaged so that the camera moves softly. */
function smoothAt(track, s) {
  let position = [0, 0, 0], up = [0, 0, 0];
  for (const offset of SMOOTHING) {
    const p = track.at(s + offset);
    position = add(position, p.position);
    up = add(up, p.up);
  }
  return { position: scale(position, 1 / SMOOTHING.length), up: normalize(up) };
}

/** Follows the road behind distance s, using the road's own "up". */
export function chaseCamera(track, s, aspect, fovY = 1.05) {
  const back = smoothAt(track, s - BEHIND), front = smoothAt(track, s + AHEAD);
  const eye = addScaled(back.position, back.up, ABOVE);
  const bus = smoothAt(track, s);
  // Halfway between the bus and the road ahead. In a loop the road ahead is
  // overhead, and looking there would lose the bus, so look at the bus instead.
  const ahead = 0.5 * clamp(dot(back.up, front.up), 0, 1);
  const target = add(
    scale(addScaled(front.position, front.up, TARGET_ABOVE), ahead),
    scale(addScaled(bus.position, bus.up, TARGET_ABOVE + 1), 1 - ahead));
  const up = normalize(add(back.up, front.up));
  return {
    eye, fovY, aspect,
    forward: normalize(sub(target, eye)),
    up,
    view: lookAt(eye, target, up),
    projection: perspective(fovY, aspect, 0.5, 2500),
  };
}
