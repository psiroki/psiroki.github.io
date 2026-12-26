// Milestone 1: the bus on a table.
//
// Drag or touch: look around. Wheel: zoom. Left / Right or A / D: steer.
// Space: stop or start the wheels.
// For checking a fixed view: ?yaw=30&pitch=15&distance=16&steer=20 (degrees, metres)

import { createBusRenderer } from './gl/bus-renderer.js';
import { createTable } from './gl/table.js';
import { clamp, lookAt, multiply, normalize, perspective, translation } from './math.js';
import { texts } from './texts.js';

const BACKGROUND = [0xa9 / 255, 0xd3 / 255, 0xee / 255];
const SUN = normalize([0.45, 0.8, -0.55]);
const MAX_STEER = 0.55;
const DEGREE = Math.PI / 180;

const canvas = document.getElementById('view');

function showMessage(text) {
  const box = document.getElementById('message');
  box.textContent = text;
  box.hidden = false;
}

async function start() {
  const gl = canvas.getContext('webgl2', { antialias: true, alpha: false });
  if (!gl) return showMessage(texts.noWebGL);

  const bus = await createBusRenderer(gl);
  const table = createTable(gl);
  gl.enable(gl.DEPTH_TEST);
  gl.enable(gl.CULL_FACE);
  gl.clearColor(...BACKGROUND, 1);

  const params = new URLSearchParams(location.search);
  const fixed = params.has('yaw');
  const param = (name, fallback) => {
    const value = parseFloat(params.get(name));
    return Number.isFinite(value) ? value : fallback;
  };
  // Yaw 0 looks at the front of the bus, 90 at its right side.
  const orbit = {
    yaw: param('yaw', 35) * DEGREE,
    pitch: param('pitch', 16) * DEGREE,
    distance: param('distance', 17),
  };
  let turning = !fixed;
  let rolling = !fixed;
  let steer = param('steer', 0) * DEGREE;
  let spin = 0;

  const keys = new Set();
  addEventListener('keydown', (e) => {
    keys.add(e.code);
    if (e.code === 'Space' && !e.repeat) rolling = !rolling;
    if (e.code === 'Space' || e.code.startsWith('Arrow')) e.preventDefault();
  });
  addEventListener('keyup', (e) => keys.delete(e.code));
  addEventListener('blur', () => keys.clear());

  canvas.addEventListener('pointerdown', (e) => {
    canvas.setPointerCapture(e.pointerId);
    turning = false;
  });
  canvas.addEventListener('pointermove', (e) => {
    if (!canvas.hasPointerCapture(e.pointerId)) return;
    orbit.yaw += e.movementX * 0.008;
    orbit.pitch = clamp(orbit.pitch + e.movementY * 0.006, 0.02, 1.5);
  });
  canvas.addEventListener('wheel', (e) => {
    e.preventDefault();
    orbit.distance = clamp(orbit.distance * Math.exp(e.deltaY * 0.001), 6, 40);
  }, { passive: false });

  let last = performance.now();
  function frame(now) {
    const dt = clamp((now - last) / 1000, 0, 0.1);
    last = now;

    if (turning) orbit.yaw -= dt * 0.35;
    if (rolling) spin = (spin + dt * 5) % (2 * Math.PI);
    if (!fixed) {
      const left = keys.has('ArrowLeft') || keys.has('KeyA');
      const right = keys.has('ArrowRight') || keys.has('KeyD');
      steer += ((left - right) * MAX_STEER - steer) * (1 - Math.exp(-8 * dt));
    }

    const ratio = Math.min(devicePixelRatio, 2);
    const width = Math.max(1, Math.round(canvas.clientWidth * ratio));
    const height = Math.max(1, Math.round(canvas.clientHeight * ratio));
    if (canvas.width !== width || canvas.height !== height) {
      canvas.width = width;
      canvas.height = height;
    }
    gl.viewport(0, 0, width, height);
    gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);

    const { yaw, pitch, distance } = orbit;
    const target = [0, 1.4, 0];
    const eye = [
      Math.sin(yaw) * Math.cos(pitch) * distance,
      target[1] + Math.sin(pitch) * distance,
      -Math.cos(yaw) * Math.cos(pitch) * distance,
    ];
    const viewProjection = multiply(
      perspective(40 * DEGREE, width / height, 0.5, 100), lookAt(eye, target, [0, 1, 0]));

    table.draw(viewProjection, BACKGROUND);
    bus.draw(viewProjection, SUN, {
      model: translation(0, 0, 0), steer, spin, roll: -steer * 0.12, pitch: 0,
    });
    requestAnimationFrame(frame);
  }
  requestAnimationFrame(frame);
}

start().catch((error) => {
  console.error(error);
  showMessage(texts.loadFailed);
});
