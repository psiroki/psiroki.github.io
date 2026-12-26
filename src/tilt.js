// Steering by tilting a phone or tablet, like a steering wheel or like a tray.
//
// Browsers only give out the sensors on secure pages (https, or localhost), and some
// also ask the player, which must happen during a tap.

import { clamp } from './math.js';

const DEAD_ANGLE = 2.5, FULL_ANGLE = 24; // degrees
const FIRST_READING = 1000; // milliseconds to wait for a sensor before giving up
const SMOOTHING = 0.25; // only for the bare accelerometer, which feels every shake

const RADIANS = Math.PI / 180;

/** Which way is up, in the device's own axes (x right, y top), from its orientation. */
export const upFromOrientation = (beta, gamma) => [
  -Math.cos(beta * RADIANS) * Math.sin(gamma * RADIANS),
  Math.sin(beta * RADIANS),
];

/**
 * -1 to 1, left is positive.
 * up: x and y of a unit vector in the device's axes
 * screenAngle: how far the picture is turned on the device, in degrees
 */
export function tiltToSteer([x, y], screenAngle) {
  const a = screenAngle * RADIANS;
  // How much the right side of the picture is higher than the left.
  const rise = clamp(x * Math.cos(a) - y * Math.sin(a), -1, 1);
  const angle = Math.asin(rise) / RADIANS;
  return Math.sign(angle) * clamp((Math.abs(angle) - DEAD_ANGLE) / (FULL_ANGLE - DEAD_ANGLE), 0, 1);
}

export function createTilt() {
  const Orientation = globalThis.DeviceOrientationEvent;
  // Apple has the opposite signs in the motion events, but its devices all have a
  // gyroscope, so they don't need those.
  const useMotion = !globalThis.navigator?.vendor?.startsWith('Apple');
  let up = null, fused = false;
  let starting = null, onReading = () => {};

  function onOrientation({ beta, gamma }) {
    if (beta === null || gamma === null) return; // no such sensor
    fused = true;
    up = upFromOrientation(beta, gamma);
    onReading();
  }
  // For the cheaper tablets without a gyroscope, where the orientation stays empty.
  function onMotion({ accelerationIncludingGravity: g }) {
    if (fused || !g || g.x === null) return;
    const length = Math.hypot(g.x, g.y, g.z);
    if (length < 1) return;
    const next = [g.x / length, g.y / length];
    up = up ? up.map((old, i) => old + (next[i] - old) * SMOOTHING) : next;
    onReading();
  }

  async function begin() {
    try {
      const answers = await Promise.all([Orientation, useMotion && globalThis.DeviceMotionEvent]
        .filter(Boolean).map((sensor) => sensor.requestPermission?.() ?? 'granted'));
      if (!answers.includes('granted')) return false;
    } catch {
      return false; // not during a tap: the next one tries again
    }
    addEventListener('deviceorientation', onOrientation);
    if (useMotion) addEventListener('devicemotion', onMotion);
    return new Promise((resolve) => {
      onReading = () => resolve(true);
      setTimeout(() => resolve(up !== null), FIRST_READING);
    });
  }

  return {
    /** Whether it's worth offering. Only start() finds out if there is a sensor. */
    supported: globalThis.isSecureContext === true && !!Orientation,
    /** True once the sensor has reported something. */
    get working() { return up !== null; },

    /** Call it during a tap. Resolves to whether tilting works. */
    start() {
      if (up) return Promise.resolve(true);
      starting ??= begin().finally(() => { starting = null; });
      return starting;
    },

    steer: () => (up ? tiltToSteer(up, globalThis.orientation ?? screen.orientation?.angle ?? 0) : 0),
  };
}
