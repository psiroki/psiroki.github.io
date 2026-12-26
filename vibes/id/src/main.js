// The game: drive a road made from a seed.
//
// The road is named in the address: #macska-traktor-fagyi
// For testing: ?s=500 starts 500 metres in, ?help=0.3 gives less steering help.

import { createAudio } from './audio/audio.js';
import { createBus } from './bus.js';
import { createChaseCamera } from './camera.js';
import { createEffects } from './effects.js';
import { SUN } from './gl/atmosphere.js';
import { BUS_SIZE } from './gl/bus-mesh.js';
import { createBusRenderer } from './gl/bus-renderer.js';
import { fitCanvas } from './gl/context.js';
import { createParticleRenderer } from './gl/particles.js';
import { createRoadRenderer } from './gl/road.js';
import { createSky } from './gl/sky.js';
import { createInput } from './input.js';
import { add, addScaled, clamp, cross, dot, lerp, multiply, normalize, placement, scale, sub } from './math.js';
import { nameToSeed, SEED_COUNT, seedToName, seedToPictures } from './seeds.js';
import { createWakeLock, fullscreen } from './screen.js';
import { createSoundSetting, createSpeedSetting, createSteeringSetting } from './settings.js';
import { keyboardHelp, texts, touchHelp } from './texts.js';
import { createTilt } from './tilt.js';
import { createTouch } from './touch.js';
import { createTrack } from './track.js';
import { createUi } from './ui.js';

const TIME_STEP = 1 / 120;
const MENU_DELAY = 2.5; // seconds from the finish line to the menu

const audio = createAudio();
const ui = createUi(() => audio.play('click'));

/** Stands the bus on the road, by placing its two axles. */
function busOnRoad(track, { s, across, height, yaw }) {
  const half = BUS_SIZE.wheelbase / 2;
  const axle = (direction) => {
    const p = track.at(s + direction * half * Math.cos(yaw));
    const x = across - direction * half * Math.sin(yaw);
    return { position: addScaled(addScaled(p.position, p.right, x), p.up, height), up: p.up };
  };
  const rear = axle(-1), front = axle(1);
  const forward = normalize(sub(front.position, rear.position));
  let up = add(rear.up, front.up);
  up = normalize(addScaled(up, forward, -dot(up, forward)));
  const middle = scale(add(rear.position, front.position), 0.5);
  return { model: placement(middle, cross(forward, up), up, forward), up, position: middle };
}

/** Between two simulation steps: numbers are blended, everything else is the newer. */
function blend(before, after, t) {
  const result = { ...after };
  for (const [name, value] of Object.entries(after)) {
    if (typeof value === 'number') result[name] = lerp(before[name], value, t);
  }
  return result;
}

async function start() {
  const canvas = document.getElementById('view');
  const gl = canvas.getContext('webgl2', { antialias: true, alpha: false });
  if (!gl) return ui.message(texts.noWebGL);

  const busRenderer = await createBusRenderer(gl);
  const road = createRoadRenderer(gl);
  const sky = createSky(gl);
  const particles = createParticleRenderer(gl);
  gl.enable(gl.DEPTH_TEST);
  gl.enable(gl.CULL_FACE);

  const params = new URLSearchParams(location.search);
  const number = (name, fallback) => {
    const value = parseFloat(params.get(name));
    return Number.isFinite(value) ? value : fallback;
  };

  const speed = createSpeedSetting(), sound = createSoundSetting(), steering = createSteeringSetting();
  const touch = createTouch(), tilt = createTilt(), keepAwake = createWakeLock();
  const wantsTilt = () => steering.current.name === 'tilt';
  const input = createInput({
    touch, tilt, wantsTilt,
    onPress() {
      audio.unlock();
      if (wantsTilt() && touch.visible && tilt.supported) tilt.start(); // chosen on an earlier visit
    },
  });
  const camera = createChaseCamera(), effects = createEffects();
  let track, bus, step, before;
  let paused = false, menuIn = Infinity, unspent = 0;

  function restart() {
    ({ bus, step } = createBus(track, { start: number('s', 12), help: clamp(number('help', 0.75), 0, 1) }));
    before = { ...bus };
    camera.reset(bus);
    effects.clear();
    paused = false;
    menuIn = Infinity;
    unspent = 0;
    ui.closeMenu();
  }
  function loadFromAddress() {
    let seed = null;
    try {
      seed = nameToSeed(decodeURIComponent(location.hash.slice(1)));
    } catch { /* a malformed address gives a random road */ }
    if (seed === null) return randomRoad();
    track = createTrack(seed);
    road.setTrack(track);
    ui.setSeed(seedToPictures(seed));
    audio.playTune(seed);
    restart();
  }
  function randomRoad() {
    // Replaces the address, so this doesn't fire hashchange by itself.
    history.replaceState(null, '', `#${seedToName(Math.floor(Math.random() * SEED_COUNT))}`);
    loadFromAddress();
  }
  function pause(on) {
    if (menuIn !== Infinity) return; // already at the finish
    paused = on;
    if (on) openPauseMenu();
    else ui.closeMenu();
  }
  function openPauseMenu(choice) {
    const list = [
      items.resume(() => pause(false)), items.again(restart), items.newRoad(randomRoad),
      items.setting(speed, () => change(speed, 3)),
      items.setting(sound, () => change(sound, 4)),
      ...(touch.visible && tilt.supported ? [items.setting(steering, changeSteering)] : []),
      ...(touch.visible && fullscreen.supported ? [items.fullscreen(fullscreen, fullscreen.toggle)] : []),
      items.help(openHelp),
    ];
    ui.openMenu('⏸️', list, choice === 'help' ? list.length - 1 : choice);
  }
  function openHelp() {
    ui.openHelp(touch.visible ? touchHelp(wantsTilt() && tilt.working) : keyboardHelp, closeHelp);
  }
  const closeHelp = () => openPauseMenu('help');
  /** Steps a setting on. place: its number in the pause menu. */
  function change(setting, place) {
    setting.next();
    audio.play('click');
    if (paused) openPauseMenu(place); // shows the new value
    else ui.pop(setting.current.symbol);
  }
  async function changeSteering() {
    change(steering, 5);
    if (!wantsTilt() || await tilt.start() || !wantsTilt()) return;
    steering.next(); // no sensor, or not allowed
    ui.pop('🚫');
    if (paused) openPauseMenu(5);
  }
  const items = ui.menuItems;

  loadFromAddress();
  addEventListener('hashchange', loadFromAddress);
  document.addEventListener('fullscreenchange', () => { if (paused) openPauseMenu(); });
  document.addEventListener('visibilitychange', () => {
    if (document.hidden && !paused) pause(true);
    audio.setHidden(document.hidden);
  });

  function handle(event, place, velocity) {
    if (event.type === 'land') {
      effects.landing(event.straight, place.model, velocity, place.up);
      input.rumble(0.8, 0.4, 180);
      audio.play('land');
      if (event.straight) {
        ui.pop('⭐');
        audio.play('straight');
      }
    } else if (event.type === 'jump') {
      audio.play('jump', speed.current.rate);
    } else if (event.type === 'full') {
      audio.play('canisterFull');
    } else if (event.type === 'finish') {
      menuIn = MENU_DELAY;
      audio.play('finish');
    }
  }

  let last = performance.now(), nextRumble = 0;
  function frame(now) {
    const dt = clamp((now - last) / 1000, 0, 0.1);
    last = now;

    const actions = input.read();
    if (actions.pressed.pause && ui.helpOpen) closeHelp();
    else if (actions.pressed.pause) pause(!paused);
    else if (actions.pressed.newRoad) randomRoad();
    else if (actions.pressed.speed) change(speed, 3);
    else if (actions.pressed.sound) change(sound, 4);
    else ui.useMenu(actions.pressed);

    const { rate } = speed.current;
    const events = [], gameTime = dt * rate;
    if (!paused) {
      unspent += gameTime;
      while (unspent >= TIME_STEP) {
        before = { ...bus };
        events.push(...step(actions, TIME_STEP, rate));
        unspent -= TIME_STEP;
      }
    }
    const shown = blend(before, bus, unspent / TIME_STEP);
    const place = busOnRoad(track, shown);

    if (!paused) {
      const { forward, right } = track.at(shown.s);
      const velocity = addScaled(scale(forward, bus.speed * Math.cos(bus.course)), right, -bus.speed * Math.sin(bus.course));
      for (const event of events) handle(event, place, velocity);
      camera.update(shown, gameTime);
      effects.update(bus, place.model, velocity, place.up, gameTime);
      const shaking = Math.max(bus.shoulder * 0.5, bus.drifting ? 0.25 : 0, bus.burning ? 0.35 : 0);
      if (shaking > 0.1 && bus.speed > 3 && now > nextRumble) {
        input.rumble(bus.shoulder * 0.4, shaking, 120);
        nextRumble = now + 100;
      }
      if (menuIn !== Infinity && menuIn > 0 && (menuIn -= dt) <= 0) {
        ui.openMenu('🏁', [items.newRoad(randomRoad), items.again(restart)]);
      }
    }
    ui.setNitro(bus.nitro, bus.burning);
    keepAwake(!paused && menuIn > 0);
    audio.update(bus, { rate, hornOn: actions.horn, paused, sound: sound.current });

    const [width, height] = fitCanvas(gl);
    gl.clear(gl.DEPTH_BUFFER_BIT);
    const view = camera.view(track, shown.s, width / height);
    const viewProjection = multiply(view.projection, view.view);
    sky.draw(view);
    road.draw(viewProjection, view.eye, {
      across: shown.across, along: shown.s, yaw: shown.yaw, strength: 1 / (1 + shown.height * 0.5),
    });
    busRenderer.draw(viewProjection, SUN, {
      model: place.model,
      // The front wheels point where the bus is going, also in a slide.
      steer: clamp(shown.steer * 0.35 - (shown.yaw - shown.course) * 0.8 + track.curvature[Math.floor(shown.s)] * 5, -0.6, 0.6),
      spin: (shown.distance / busRenderer.wheelRadius) % (2 * Math.PI),
      roll: shown.roll, pitch: shown.pitch, heave: shown.heave,
    });
    particles.draw(viewProjection, view.fovY, effects.vertices(view.eye));
    requestAnimationFrame(frame);
  }
  requestAnimationFrame(frame);

  // For poking at the game from the browser console and from tests.
  globalThis.game = { audio, get bus() { return bus; }, get track() { return track; } };
}

start().catch((error) => {
  console.error(error);
  ui.message(texts.loadFailed);
});
