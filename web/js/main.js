import { loadCity, drawCross } from './wasm.js';
import { loadShaders } from './shaders.js';
import { Renderer, QUALITY } from './renderer.js';
import { Game } from './game.js';
import { Input } from './input.js';
import { Sound } from './audio.js';
import { Menu } from './menu.js';

const D = 240, $ = id => document.getElementById(id), params = new URLSearchParams(location.search);
const lerp = (a, b, t) => a + (b - a) * t, clamp = (v, a, b) => Math.max(a, Math.min(b, v));
const store = (k, v) => { try { if (v === undefined) return localStorage.getItem('nocturnia.' + k); localStorage.setItem('nocturnia.' + k, v); } catch { return null; } };

async function main() {
  const [{ x, city }] = await Promise.all([loadCity(), loadShaders()]), R = new Renderer($('view')), sound = new Sound(), menu = new Menu($('menu'));
  const input = new Input({ view: $('view'), touch: $('touch'), wheel: $('wheel') }), body = document.body.dataset;
  // A different city every time, unless the address names one.
  const seed = (Number(params.get('seed')) >>> 0) || (params.has('bench') ? 1 : 1 + Math.floor(Math.random() * 999999)); x.set_seed(seed);
  $('seed').textContent = seed; $('seed').href = `?seed=${seed}`;
  const game = new Game(x), { car, cam } = game;
  let auto = params.get('auto') !== '0', lights = true;
  const setQuality = q => { R.setQuality(q); R.scale = 1; x.game_want(QUALITY[q].traffic); menu.show('quality', q); store('quality', q); x.stream_reset(); x.adapt_reset(); };

  // ---------------------------------------------------------------- streaming
  function refresh(px, pz) {
    const n = x.stream_update(px, pz, R.q.view); if (!n) return;
    const list = new Int32Array(x.memory.buffer, x.stream_chunks(), n * 2).slice(), keep = new Set();
    for (let k = 0; k < n * 2; k += 2) { const key = `${list[k]},${list[k + 1]}`; keep.add(key); if (!R.chunks.has(key)) R.addChunk(key, city.chunk(list[k], list[k + 1])); }
    for (const key of [...R.chunks.keys()]) if (!keep.has(key)) R.removeChunk(key);
    const [ox, oz] = new Float64Array(x.memory.buffer, x.stream_origin(), 2);
    R.setGrid(ox, oz, new Uint32Array(x.memory.buffer, x.grid_cells(), 128 * 128 * 4), new Float32Array(x.memory.buffer, x.grid_lights(), 16384 * 8));
  }
  // fresh: 0 keep the heading, 1 prefer an avenue, 2 the nearest street
  const goTo = (px, pz, fresh = 1) => { x.stream_reset(); refresh(px, pz); game.go(px, pz, fresh); refresh(car.x, car.z); zone = -1; };

  // ---------------------------------------------------------------- HUD
  let zone = -1;
  const A = ['Velvet', 'Cinder', 'Static', 'Lantern', 'Mercury', 'Hollow', 'Saffron', 'Cobalt', 'Widow', 'Paper', 'Obsidian', 'Tidal', 'Orchid', 'Iron', 'Vesper', 'Glass'];
  const B = ['Quarter', 'Heights', 'Row', 'Basin', 'Terminal', 'Gardens', 'Ward', 'Exchange', 'Docks', 'Parade', 'Hollows', 'Mile', 'Junction', 'Arcades', 'Reach', 'Steps'];
  const map = $('map').getContext('2d'); let mapT = 0, hudT = 0;
  function drawMap() {
    const S = $('map').width, k = S / 420; map.setTransform(1, 0, 0, 1, 0, 0); map.clearRect(0, 0, S, S);
    map.translate(S / 2, S * .62); map.rotate(-car.h - Math.PI / 2); map.scale(k, k);
    const churches = [];
    for (const c of R.chunks.values()) {
      const ox = c.x - car.x, oz = c.z - car.z; if (Math.abs(ox + D / 2) > 480 || Math.abs(oz + D / 2) > 480) continue;
      for (let b = 0; b < c.blocks.length; b += 5) { const [x0, z0, x1, z1, kind] = c.blocks.subarray(b, b + 5); map.fillStyle = ['#1d2440cc', '#12302acc', '#7a1f6acc', '#8a5a18cc', '#7d6440cc'][kind]; map.fillRect(ox + x0, oz + z0, x1 - x0, z1 - z0); if (kind === 4) churches.push([ox + (x0 + x1) / 2, oz + (z0 + z1) / 2]); }
    }
    map.fillStyle = '#ff5c4d'; for (const t of game.traffic) map.fillRect(t.x - car.x - 3, t.z - car.z - 3, 6, 6);
    map.setTransform(1, 0, 0, 1, S / 2, S * .62); map.fillStyle = '#5cf2ff'; map.beginPath(); map.moveTo(0, -9); map.lineTo(6, 7); map.lineTo(-6, 7); map.fill();
    // A cross on every church in view, upright whichever way the map turns.
    const c = Math.cos(-car.h - Math.PI / 2) * k, s = Math.sin(-car.h - Math.PI / 2) * k; map.setTransform(1, 0, 0, 1, S / 2, S * .62); map.fillStyle = '#ffd9a0';
    for (const [dx, dz] of churches) drawCross(map, dx * c - dz * s, dx * s + dz * c, 24);
  }
  const toast = (() => { let t; return s => { $('zone').textContent = s; $('zone').classList.add('on'); clearTimeout(t); t = setTimeout(() => $('zone').classList.remove('on'), 3500); }; })();

  // ---------------------------------------------------------------- playing and pausing
  // start: the menu over a living city. play: driving. paused: the menu over a frozen one.
  let state = 'start', wake = null;
  const setState = s => {
    if (s === 'paused') $('perf').textContent = `While driving: ${Math.round(fps)} fps at ${Math.round(R.q.scale * R.scale * 100)}% resolution, ${R.quality} quality.`;
    state = body.state = s; input.menu(s !== 'play'); sound.pause(s === 'paused');
    if (s === 'play') { document.activeElement?.blur(); navigator.wakeLock?.request('screen').then(w => { wake = w; }, () => {}); }
    else { menu.open(input.device !== 'touch'); wake?.release().catch(() => {}); wake = null; }
  };
  const note = (() => { let t; return s => { $('note').textContent = s; $('note').classList.add('on'); clearTimeout(t); t = setTimeout(() => $('note').classList.remove('on'), 4000); }; })();
  const drive = () => {
    // These need a tap or key press, so ask for them all before anything is awaited.
    if (input.device === 'touch') {
      if (body.steer === 'tilt' && input.tilt.status !== 'on') chooseSteering('tilt').then(ok => { if (!ok) note(TILT_PROBLEM[input.tilt.status] ?? 'Tilt steering is not available.'); });
      if (!document.fullscreenElement) goFull();
    }
    sound.start(); setState('play');
  };
  const pause = () => { if (state === 'play') setState('paused'); };
  const goFull = () => document.documentElement.requestFullscreen?.({ navigationUI: 'hide' }).then(() => screen.orientation?.lock?.('landscape')).catch(() => {});
  document.addEventListener('visibilitychange', () => { if (document.hidden) pause(); });
  document.addEventListener('fullscreenchange', () => { if (!document.fullscreenElement) pause(); });

  // ---------------------------------------------------------------- settings
  const TILT_PROBLEM = {
    insecure: 'Tilt steering only works over https.', missing: 'No motion sensor found, so steering stays on touch.',
    denied: 'Motion access was refused, so steering stays on touch. Reload the page to be asked again.',
  };
  async function chooseSteering(v) {
    const ok = v !== 'tilt' || await input.tilt.enable(), problem = ok ? '' : TILT_PROBLEM[input.tilt.status];
    input.steering = body.steer = ok ? v : 'touch'; menu.show('steering', body.steer); if (ok) store('steering', v);
    $('tiltnote').textContent = problem; $('tiltnote').hidden = !problem; return ok;
  }
  const setLock = v => { input.tilt.lock = clamp(Number(v) || 25, 10, 45); menu.show('lock', input.tilt.lock); store('lock', input.tilt.lock); $('lockhelp').textContent = `Full lock at ${input.tilt.lock}°. Lower is twitchier.`; };
  const setSound = on => { sound.setMuted(!on); menu.show('sound', on ? 'on' : 'off'); store('sound', on ? 'on' : 'off'); };
  const setLights = on => { lights = on; menu.show('lights', on ? 'on' : 'off'); R.dirty = true; };
  menu.onSet = (name, v) => ({ steering: () => chooseSteering(v), lock: () => setLock(v), quality: () => { picked = true; store('picked', 1); setQuality(v); if (state === 'paused') refresh(car.x, car.z); }, sound: () => setSound(v === 'on'), lights: () => setLights(v === 'on') })[name]();

  // ---------------------------------------------------------------- controls
  const far = () => { const r = () => (Math.random() * 2 - 1) * 5e9; goTo(r(), r()); };
  menu.onDo = what => ({
    drive, reset: () => { goTo(car.x, car.z, 0); drive(); }, far: () => { far(); drive(); },
    full: () => document.fullscreenElement ? document.exitFullscreen() : goFull(),
    centre: () => { input.tilt.centre(); store('zero', input.tilt.zero); },
  })[what]();
  input.onNav = dir => dir === 'pause' ? drive() : menu.nav(dir);
  input.onAction = what => ({
    pause, camera: () => game.camera((game.mode + 1) % 3), reset: () => goTo(car.x, car.z, 0), far, lights: () => setLights(!lights), mute: () => setSound(sound.muted),
    fly: () => { game.fly(game.flying ? null : { ...cam, y: cam.y + 2 }); input.orbit.x = input.orbit.y = 0; },
  })[what]();
  input.onDevice = d => { body.device = d; };
  input.onGesture = () => sound.wake();
  const canTouch = navigator.maxTouchPoints > 0;
  if (canTouch) body.cantouch = ''; if (document.fullscreenEnabled) body.canfull = '';
  input.use(matchMedia('(pointer: coarse)').matches ? 'touch' : 'keys');
  setLock(store('lock')); setSound(store('sound') !== 'off'); setLights(true); input.tilt.zero = Number(store('zero')) || 0;
  // A remembered choice of tilt is switched on by the first tap on Drive.
  body.steer = input.steering = canTouch && store('steering') === 'tilt' ? 'tilt' : 'touch'; menu.show('steering', body.steer);

  // ---------------------------------------------------------------- resolution follows the frame rate
  // picked: the player chose the quality. If not, a device that is far too slow for Medium, or
  // would need it at less than 50%, gets Low instead, which is both sharper and faster there.
  let picked = params.has('quality') || !!store('picked');
  function adapt(ms) {
    if (!auto || document.hidden) return;
    const s = x.adapt(ms, 1000 / 60, R.scale, R.q.scale, !picked && R.quality === 'medium' ? 1 : 0);
    if (s < 0) setQuality('low'); else if (s !== R.scale) { R.scale = s; R.dirty = true; }
  }

  // ---------------------------------------------------------------- a frame
  let fps = 60;
  function step(dt, ctl = input.read(dt, car.speed)) {
    const on = (a, b) => input.is(a) - input.is(b);
    game.step(dt, ctl, input.orbit, game.flying ? [on('ArrowUp', 'ArrowDown'), on('ArrowRight', 'ArrowLeft'), on('KeyE', 'KeyQ'), Number(input.is('ShiftLeft'))] : undefined);
    const at = game.flying ? cam : car; refresh(at.x, at.z); sound.update(car, car.gas, game.walls);
    if (game.crash) { sound.crash(game.crash); input.rumble(game.crash / 12, 120 + game.crash * 15); }
    if (game.thunder) sound.thunder(game.thunder);
  }
  function draw() {
    R.render({ cam, time: game.time, car, traffic: game.traffic, lights, fog: game.fog, flash: game.flash, halos: game.halos, haloN: game.haloN, puffs: game.puffs, puffN: game.puffN,
      showCar: game.showCar, vel: game.wind, drops: game.drops, fade: game.fade });
  }
  function hud(dt) {
    if ((mapT += dt) > .06) { mapT = 0; drawMap(); }
    if ((hudT += dt) > .1) { hudT = 0; $('speed').textContent = Math.round(Math.abs(car.speed) * 3.6); $('stats').textContent = `${Math.round(fps)} fps · ${Math.round(R.q.scale * R.scale * 100)}%`;
      if (game.zone !== zone) { zone = game.zone; toast(`${A[zone >> 4]} ${B[zone & 15]}`); } }
  }

  setQuality(QUALITY[params.get('quality')] ? params.get('quality') : QUALITY[store('quality')] ? store('quality') : 'medium');
  goTo(Number(params.get('x') ?? 0), Number(params.get('z') ?? 0), params.has('x') ? 2 : 1);   // 2: a spot picked on the street plan
  // For tests and tinkering: advance and draw without the clock.
  const setFly = f => game.fly(f);
  window.nocturnia = { R, input, game, wallsBeside: () => game.walls, get state() { return state; }, car, cam, x, goTo, step, draw, hud, adapt, setMode: m => game.camera(m), setFly, stop: () => { running = false; }, set flash(v) { game.flash = v; }, hold: v => { auto = v; } };
  let last = performance.now(), running = true; $('loading').remove();
  if (params.has('bench')) {
    state = body.state = 'bench'; input.onNav = input.onAction = () => {};
    const { runBench } = await import('./bench.js');
    window.nocturnia.bench = await runBench({ R, x, car, goTo, step, draw, seed, setFly, length: clamp(Number(params.get('bench')) || 1, .1, 5) });
    return;
  }
  menu.open(input.device !== 'touch');
  const loop = now => {
    if (!running) return; const ms = now - last; last = now; const dt = clamp(ms / 1000, 0, .1); fps = lerp(fps, 1000 / Math.max(ms, 1), .05);
    requestAnimationFrame(loop); input.poll(dt);
    const odd = input.padOdd; if ($('padodd').hidden === !!odd) { $('padodd').hidden = !odd; $('padodd').textContent = odd ? `This browser doesn't know the button layout of "${odd}", so it can't be used here. Another browser may.` : ''; }
    // While paused, only redraw when the size or a setting changed.
    if (state === 'paused') { if (R.stale()) draw(); return; }
    adapt(ms); if (state === 'start') step(dt, { gas: 0, brake: 0, steer: 0, hand: 1 }); else step(dt);
    draw(); hud(dt);
  };
  requestAnimationFrame(loop);
}
main().catch(e => { console.error(e); const l = $('loading') ?? document.body.appendChild(document.createElement('div')); l.id = 'loading'; l.textContent = e.message; });
