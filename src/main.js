// Milestone 2: a flight along a road made from a seed.
//
// The road is named in the address: #macska-traktor-fagyi
// R or the dice: another road. Space: stop or go. Left / Right: back and forward.
// For checking a fixed view: ?s=500 (metres from the start)

import { chaseCamera } from './camera.js';
import { SUN } from './gl/atmosphere.js';
import { BUS_SIZE } from './gl/bus-mesh.js';
import { createBusRenderer } from './gl/bus-renderer.js';
import { fitCanvas } from './gl/context.js';
import { createRoadRenderer } from './gl/road.js';
import { createSky } from './gl/sky.js';
import { add, addScaled, clamp, cross, dot, multiply, normalize, placement, scale, sub } from './math.js';
import { nameToSeed, SEED_COUNT, seedToName, seedToPictures } from './seeds.js';
import { texts } from './texts.js';
import { createTrack } from './track.js';

const SPEED = 25; // m/s
const START = 12;

const canvas = document.getElementById('view');

function showMessage(text) {
  const box = document.getElementById('message');
  box.textContent = text;
  box.hidden = false;
}

/** Stands the bus on the road with its axles at the right distance from each other. */
function busOnRoad(track, s) {
  const rear = track.at(s - BUS_SIZE.wheelbase / 2), front = track.at(s + BUS_SIZE.wheelbase / 2);
  const forward = normalize(sub(front.position, rear.position));
  let up = add(rear.up, front.up);
  up = normalize(addScaled(up, forward, -dot(up, forward)));
  const middle = scale(add(rear.position, front.position), 0.5);
  return placement(middle, cross(forward, up), up, forward);
}

async function start() {
  const gl = canvas.getContext('webgl2', { antialias: true, alpha: false });
  if (!gl) return showMessage(texts.noWebGL);

  const bus = await createBusRenderer(gl);
  const road = createRoadRenderer(gl);
  const sky = createSky(gl);
  gl.enable(gl.DEPTH_TEST);
  gl.enable(gl.CULL_FACE);

  const fixed = parseFloat(new URLSearchParams(location.search).get('s'));
  let flying = !Number.isFinite(fixed);
  let track, s;

  function loadFromAddress() {
    const seed = nameToSeed(decodeURIComponent(location.hash.slice(1)));
    if (seed === null) return randomRoad();
    track = createTrack(seed);
    road.setTrack(track);
    s = Number.isFinite(fixed) ? fixed : START;
    document.getElementById('seed').textContent = seedToPictures(seed);
  }
  function randomRoad() {
    // Replaces the address, so this doesn't fire hashchange by itself.
    history.replaceState(null, '', `#${seedToName(Math.floor(Math.random() * SEED_COUNT))}`);
    loadFromAddress();
  }
  loadFromAddress();
  addEventListener('hashchange', loadFromAddress);

  const dice = document.getElementById('dice');
  dice.setAttribute('aria-label', texts.newRoad);
  dice.title = texts.newRoad;
  dice.addEventListener('click', () => {
    randomRoad();
    dice.blur(); // so that Space doesn't press it again
  });

  const keys = new Set();
  addEventListener('keydown', (e) => {
    if (e.ctrlKey || e.metaKey || e.altKey) return;
    keys.add(e.code);
    if (e.code === 'Space' && !e.repeat) flying = !flying;
    if (e.code === 'KeyR' && !e.repeat) randomRoad();
    if (e.code === 'Space' || e.code.startsWith('Arrow')) e.preventDefault();
  });
  addEventListener('keyup', (e) => keys.delete(e.code));
  addEventListener('blur', () => keys.clear());

  let last = performance.now();
  function frame(now) {
    const dt = clamp((now - last) / 1000, 0, 0.1);
    last = now;
    const push = (keys.has('ArrowRight') - keys.has('ArrowLeft')) * 4;
    s = clamp(s + (flying + push) * SPEED * dt, 0, track.length - START);
    if (flying && s >= track.length - START) s = START;

    const [width, height] = fitCanvas(gl);
    gl.clear(gl.DEPTH_BUFFER_BIT);
    const camera = chaseCamera(track, s, width / height);
    const viewProjection = multiply(camera.projection, camera.view);
    sky.draw(camera);
    road.draw(viewProjection, camera.eye, 0, s);
    bus.draw(viewProjection, SUN, {
      model: busOnRoad(track, s),
      steer: Math.atan(track.curvature[Math.round(s)] * BUS_SIZE.wheelbase),
      spin: (s / bus.wheelRadius) % (2 * Math.PI),
      roll: 0,
      pitch: 0,
    });
    requestAnimationFrame(frame);
  }
  requestAnimationFrame(frame);
}

start().catch((error) => {
  console.error(error);
  showMessage(texts.loadFailed);
});
