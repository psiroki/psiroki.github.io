import { add, addScaled, clamp, cross, dot, lerp, lookAt, normalize, perspective, scale, sub } from './math.js';

const BEHIND = 15, ABOVE = 5.2;
const AHEAD = 11, TARGET_ABOVE = 1.6;
const SMOOTHING = [-6, -3, 0, 3, 6];
const FIELD_OF_VIEW = 1.05, NITRO_FIELD_OF_VIEW = 1.3;
const NARROWEST = 0.72; // width / height; a taller screen sees more sky, not less road

/** The road around a distance, averaged so that the camera moves softly. */
function smoothAt(track, s) {
  let position = [0, 0, 0], up = [0, 0, 0], forward = [0, 0, 0];
  for (const offset of SMOOTHING) {
    const p = track.at(s + offset);
    position = add(position, p.position);
    up = add(up, p.up);
    forward = add(forward, p.forward);
  }
  up = normalize(up);
  return { position: scale(position, 1 / SMOOTHING.length), up, right: normalize(cross(forward, up)) };
}

/** Follows the bus, using the road's own "up". Lags a little, so that drifts show. */
export function createChaseCamera() {
  let across = 0, swing = 0, height = 0, wideFovY = FIELD_OF_VIEW;

  return {
    reset(bus) {
      ({ across, height } = bus);
      swing = 0;
      wideFovY = FIELD_OF_VIEW;
    },

    update(bus, dt) {
      const ease = (rate) => 1 - Math.exp(-rate * dt);
      across = lerp(across, bus.across, ease(5));
      height = lerp(height, bus.height, ease(6));
      // Stay behind the way the bus moves, not behind its tail.
      swing = lerp(swing, clamp(bus.course, -0.5, 0.5), ease(2.5));
      wideFovY = lerp(wideFovY, bus.burning ? NITRO_FIELD_OF_VIEW : FIELD_OF_VIEW, ease(3));
    },

    view(track, s, aspect) {
      const back = smoothAt(track, s - BEHIND), front = smoothAt(track, s + AHEAD);
      const middle = smoothAt(track, s);
      const fovY = 2 * Math.atan(Math.tan(wideFovY / 2) * Math.max(1, NARROWEST / aspect));
      const place = (p, x, y) => addScaled(addScaled(p.position, p.right, x), p.up, y);

      const eye = place(back, across * 0.85 + Math.sin(swing) * BEHIND * 0.5, ABOVE + height * 0.6);
      // Halfway between the bus and the road ahead. In a loop the road ahead is
      // overhead, and looking there would lose the bus, so look at the bus instead.
      const ahead = 0.5 * clamp(dot(back.up, front.up), 0, 1);
      const target = add(
        scale(place(front, across * 0.7, TARGET_ABOVE + height * 0.5), ahead),
        scale(place(middle, across, TARGET_ABOVE + 1 + height * 0.8), 1 - ahead));
      const up = normalize(add(back.up, front.up));
      return {
        eye, fovY, aspect, up,
        forward: normalize(sub(target, eye)),
        view: lookAt(eye, target, up),
        projection: perspective(fovY, aspect, 0.5, 2500),
      };
    },
  };
}
