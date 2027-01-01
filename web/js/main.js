import { loadCity, drawCross } from './wasm.js';
import { loadShaders } from './shaders.js';
import { Renderer, QUALITY } from './renderer.js';
import { Input } from './input.js';
import { Sound } from './audio.js';
import { Menu } from './menu.js';

const D = 240, $ = id => document.getElementById(id), params = new URLSearchParams(location.search);
const lerp = (a, b, t) => a + (b - a) * t, clamp = (v, a, b) => Math.max(a, Math.min(b, v)), ease = (rate, dt) => 1 - Math.exp(-rate * dt);
const store = (k, v) => { try { if (v === undefined) return localStorage.getItem('nocturnia.' + k); localStorage.setItem('nocturnia.' + k, v); } catch { return null; } };

async function main() {
  const [{ x, city }] = await Promise.all([loadCity(), loadShaders()]), R = new Renderer($('view')), sound = new Sound(), menu = new Menu($('menu'));
  const input = new Input({ view: $('view'), touch: $('touch'), wheel: $('wheel') }), body = document.body.dataset;
  // A different city every time, unless the address names one.
  const seed = (Number(params.get('seed')) >>> 0) || (params.has('bench') ? 1 : 1 + Math.floor(Math.random() * 999999)); x.set_seed(seed);
  $('seed').textContent = seed; $('seed').href = `?seed=${seed}`;
  let auto = params.get('auto') !== '0';
  const setQuality = q => { R.setQuality(q); R.scale = 1; x.traffic_want(QUALITY[q].traffic); menu.show('quality', q); store('quality', q); refreshed = null; times = []; good = 0; ceiling = 1; };
  let refreshed = null;

  // ---------------------------------------------------------------- streaming
  const cam = { x: 0, y: 3, z: 0, yaw: 0, pitch: 0, roll: 0, fov: 1.05 };
  function refresh(px, pz) {
    if (refreshed && Math.hypot(px - refreshed[0], pz - refreshed[1]) < 40) return;
    refreshed = [px, pz];
    const V = R.q.view, ci = Math.floor(px / D), cj = Math.floor(pz / D), n = Math.ceil(V / D) + 1, keep = new Set();
    const ox = Math.floor(px / 8) * 8 - 512, oz = Math.floor(pz / 8) * 8 - 512;
    x.sim_clear(); x.grid_begin(ox, oz);
    for (let j = cj - n; j <= cj + n; j++) for (let i = ci - n; i <= ci + n; i++) {
      // Shifted boundaries reach up to 0.26 D past the grid square; allow 0.3 D.
      const dx = Math.max((i - .3) * D - px, px - (i + 1.3) * D, 0), dz = Math.max((j - .3) * D - pz, pz - (j + 1.3) * D, 0);
      if (Math.hypot(dx, dz) > V) continue;
      const key = `${i},${j}`; keep.add(key);
      x.sim_add_chunk(i, j, dx < 90 && dz < 90 ? 1 : 0);
      if (!R.chunks.has(key)) R.addChunk(key, city.chunk(i, j));
    }
    for (const key of [...R.chunks.keys()]) if (!keep.has(key)) R.removeChunk(key);
    R.setGrid(ox, oz, new Uint32Array(x.memory.buffer, x.grid_cells(), 128 * 128 * 4), new Float32Array(x.memory.buffer, x.grid_lights(), 16384 * 8));
  }

  // ---------------------------------------------------------------- state
  const car = { x: 0, z: 0, h: 0, y: 0, speed: 0, brake: 0, slip: 0, wet: 0, steer: 0, roll: 0, pitch: 0, spin: 0, impact: 0, vx: 0, vz: 0 };
  let mode = 0, fly = null, lights = true, time = 0, fade = 0, flash = 0, nextStrike = 8, lastImpact = 0, camYaw = 0, shake = 0;
  const halos = new Float32Array(8 * 1200), puffs = [], puffData = new Float32Array(8 * 500);
  const PAINT = [[.02, .02, .025], [.25, .26, .28], [.30, .02, .02], [.02, .05, .16], [.30, .20, .03], [.12, .13, .14], [.02, .10, .09]];
  const goTo = (px, pz, fresh = true) => {
    refreshed = null; refresh(px, pz); x.car_reset(px, pz, Number(fresh)); x.sim_step(0, 0, 0, 0, 0); readCar(); refresh(car.x, car.z);
    camYaw = car.h; Object.assign(cam, { x: car.x - Math.cos(car.h) * 7, z: car.z - Math.sin(car.h) * 7, y: 2.4 }); fade = 0; puffs.length = 0; zone = '';
  };
  function readCar() {
    const a = new Float64Array(x.memory.buffer, x.car_ptr(), 20);
    [car.x, car.z, car.h, car.vx, car.vz] = a; car.steer = a[6]; car.roll = a[7]; car.pitch = a[8]; car.y = a[9]; car.spin = a[10] % 6283.18530718; car.slip = a[11]; car.wet = a[12]; car.impact = a[13]; car.speed = a[14];
  }

  // ---------------------------------------------------------------- HUD
  let zone = '';
  const A = ['Velvet', 'Cinder', 'Static', 'Lantern', 'Mercury', 'Hollow', 'Saffron', 'Cobalt', 'Widow', 'Paper', 'Obsidian', 'Tidal', 'Orchid', 'Iron', 'Vesper', 'Glass'];
  const B = ['Quarter', 'Heights', 'Row', 'Basin', 'Terminal', 'Gardens', 'Ward', 'Exchange', 'Docks', 'Parade', 'Hollows', 'Mile', 'Junction', 'Arcades', 'Reach', 'Steps'];
  const zoneName = (px, pz) => { const h = x.hash(Math.floor(pz / 900), x.hash(Math.floor(px / 900), seed)) >>> 0; return `${A[h >>> 28]} ${B[(h >>> 20) & 15]}`; };
  const map = $('map').getContext('2d'); let mapT = 0, hudT = 0;
  function drawMap() {
    const S = $('map').width, k = S / 420; map.setTransform(1, 0, 0, 1, 0, 0); map.clearRect(0, 0, S, S);
    map.translate(S / 2, S * .62); map.rotate(-car.h - Math.PI / 2); map.scale(k, k);
    const churches = [];
    for (const c of R.chunks.values()) {
      const ox = c.x - car.x, oz = c.z - car.z; if (Math.abs(ox + D / 2) > 480 || Math.abs(oz + D / 2) > 480) continue;
      for (let b = 0; b < c.blocks.length; b += 5) { const [x0, z0, x1, z1, kind] = c.blocks.subarray(b, b + 5); map.fillStyle = ['#1d2440cc', '#12302acc', '#7a1f6acc', '#8a5a18cc', '#7d6440cc'][kind]; map.fillRect(ox + x0, oz + z0, x1 - x0, z1 - z0); if (kind === 4) churches.push([ox + (x0 + x1) / 2, oz + (z0 + z1) / 2]); }
    }
    map.fillStyle = '#ff5c4d'; for (const t of traffic) map.fillRect(t.x - car.x - 3, t.z - car.z - 3, 6, 6);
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
    drive, reset: () => { goTo(car.x, car.z, false); drive(); }, far: () => { far(); drive(); },
    full: () => document.fullscreenElement ? document.exitFullscreen() : goFull(),
    centre: () => { input.tilt.centre(); store('zero', input.tilt.zero); },
  })[what]();
  input.onNav = dir => dir === 'pause' ? drive() : menu.nav(dir);
  input.onAction = what => ({
    pause, camera: () => { mode = (mode + 1) % 3; fly = null; }, reset: () => goTo(car.x, car.z, false), far, lights: () => setLights(!lights), mute: () => setSound(sound.muted),
    fly: () => { fly = fly ? null : { x: cam.x, y: cam.y + 2, z: cam.z, yaw: cam.yaw, pitch: cam.pitch }; input.orbit.x = input.orbit.y = 0; },
  })[what]();
  input.onDevice = d => { body.device = d; };
  input.onGesture = () => sound.wake();
  const canTouch = navigator.maxTouchPoints > 0;
  if (canTouch) body.cantouch = ''; if (document.fullscreenEnabled) body.canfull = '';
  input.use(matchMedia('(pointer: coarse)').matches ? 'touch' : 'keys');
  setLock(store('lock')); setSound(store('sound') !== 'off'); setLights(true); input.tilt.zero = Number(store('zero')) || 0;
  // A remembered choice of tilt is switched on by the first tap on Drive.
  body.steer = input.steering = canTouch && store('steering') === 'tilt' ? 'tilt' : 'touch'; menu.show('steering', body.steer);

  // ---------------------------------------------------------------- traffic and particles
  let traffic = [];
  function readTraffic() {
    const n = QUALITY[R.quality].traffic, a = new Float64Array(x.memory.buffer, x.traffic_ptr(), 160 * 9); traffic = [];
    for (let k = 0; k < 160; k++) { const o = k * 9; if (!a[o + 5]) continue; if (k >= n && traffic.length > n) break;
      traffic.push({ x: a[o], z: a[o + 1], h: a[o + 2], brake: a[o + 4], kind: a[o + 5], color: PAINT[a[o + 6] % PAINT.length], knocked: a[o + 7], signal: a[o + 8] }); }
  }
  function fillHalos() {
    let n = 0; const add = (...v) => { if (n < 1200) halos.set(v, 8 * n++); };
    for (const t of traffic) {
      const dx = t.x - cam.x, dz = t.z - cam.z, d = Math.hypot(dx, dz); if (d > 500) continue;
      const c = Math.cos(t.h), s = Math.sin(t.h), L = t.kind === 2 ? 2.7 : 2.25, toCam = -(dx * c + dz * s) / (d + .1);     // 1: we are in front of it
      for (const e of [-.62, .62]) {
        if (toCam > -.1) { const g = .5 + 1.6 * Math.max(0, toCam) ** 6; add(dx + c * L - s * e, .6, dz + s * L + c * e, 1.5, g, g * .93, g * .8, 2); }
        if (toCam < .2) { const g = t.brake ? 1.0 : .35; add(dx - c * L - s * e, .75, dz - s * L + c * e, 1.1, g, g * .03, g * .02, 2); }
      }
      add(dx + c * (L + 7), 0, dz + s * (L + 7), 4.6, .085, .08, .07, 20 + t.h);
    }
    return n;
  }
  function particles(dt) {
    const sp = Math.abs(car.speed), c = Math.cos(car.h), s = Math.sin(car.h), rate = clamp(sp - 5, 0, 40) * (2 + 4 * car.wet) + car.slip * 90;
    for (let n = rate * dt + Math.random(); n >= 1 && puffs.length < 500; n--) {
      const e = Math.random() < .5 ? .85 : -.85, j = () => Math.random() - .5;
      puffs.push({ x: car.x - c * 1.7 - s * e, y: .15, z: car.z - s * 1.7 + c * e, vx: car.vx * .55 + j() * 2, vy: 1 + Math.random() * (1 + sp * .05), vz: car.vz * .55 + j() * 2, r: .15, g: 1.4 + sp * .04, a: .16 + .10 * car.wet, life: 1, k: 1.5, c: .34 });
    }
    if (car.impact > lastImpact + 1.5) {
      sound.crash(car.impact); input.rumble(car.impact / 12, 120 + car.impact * 15); shake = Math.min(1, car.impact / 12);
      for (let k = 0; k < car.impact * 5 && puffs.length < 500; k++) { const j = () => Math.random() - .5;
        puffs.push({ x: car.x + c * 2 + j() * 2, y: .5, z: car.z + s * 2 + j() * 2, vx: car.vx * .4 + j() * 10, vy: Math.random() * 6, vz: car.vz * .4 + j() * 10, r: .035, g: 0, a: 1, life: 1, k: 1.6, c: 14 }); }
    }
    lastImpact = car.impact;
    let n = 0;
    for (let k = puffs.length - 1; k >= 0; k--) {
      const p = puffs[k]; p.life -= dt * p.k; if (p.life <= 0) { puffs[k] = puffs.at(-1); puffs.pop(); continue; }
      p.vy -= (p.c > 1.5 ? 12 : 3) * dt; const f = 1 - 1.5 * dt; p.vx *= f; p.vz *= f; p.x += p.vx * dt; p.y = Math.max(.03, p.y + p.vy * dt); p.z += p.vz * dt; p.r += p.g * dt;
    }
    for (const p of puffs) puffData.set([p.x - cam.x, p.y, p.z - cam.z, p.r, p.c, p.c > 1.5 ? p.c * .55 : p.c, p.c > 1.5 ? p.c * .2 : p.c, p.a * p.life], 8 * n++);
    return n;
  }

  // ---------------------------------------------------------------- camera
  function moveCamera(dt) {
    const o = input.orbit; o.idle += dt; if (!fly && o.idle > 1.5 && Math.abs(car.speed) > 2) { o.x *= 1 - ease(3, dt); o.y *= 1 - ease(3, dt); }
    if (fly) {
      fly.yaw += o.x; fly.pitch = clamp(fly.pitch - o.y, -1.5, 1.5); o.x = o.y = 0;
      const v = (input.is('ShiftLeft') ? 120 : 30) * dt, fw = (input.is('ArrowUp') - input.is('ArrowDown')) * v, rt = (input.is('ArrowRight') - input.is('ArrowLeft')) * v, up = (input.is('KeyE') - input.is('KeyQ')) * v;
      const c = Math.cos(fly.yaw), s = Math.sin(fly.yaw), cp = Math.cos(fly.pitch);
      fly.x += c * cp * fw - s * rt; fly.z += s * cp * fw + c * rt; fly.y = clamp(fly.y + Math.sin(fly.pitch) * fw + up, 1, 600);
      Object.assign(cam, fly, { roll: 0, fov: 1.05 }); return;
    }
    shake *= 1 - ease(5, dt); const j = () => (Math.random() - .5) * shake * .12, sp = Math.abs(car.speed), c = Math.cos(car.h), s = Math.sin(car.h);
    if (mode === 2) {                             // bonnet
      Object.assign(cam, { x: car.x + c * .35, z: car.z + s * .35, y: 1.22 + car.y + j(), yaw: car.h + o.x, pitch: -.05 - o.y + car.pitch * .6, roll: -car.roll * .5, fov: 1.15 + sp * .003 }); return;
    }
    const [dist, high] = mode ? [11.5, 4.2] : [6.6, 2.15];
    // Look where the car is going, not only where it points, so slides stay readable.
    const drift = car.speed > 5 ? clamp(Math.atan2(-car.vx * s + car.vz * c, car.speed), -.6, .6) * .55 : 0;
    let d = car.h + drift - camYaw; d = Math.atan2(Math.sin(d), Math.cos(d)); camYaw += d * ease(5.5, dt);
    const yaw = camYaw + o.x, back = dist + sp * .025, y = Math.max(.5, high + o.y * 4);
    let k = 1; const bx = Math.cos(yaw), bz = Math.sin(yaw), hit = (px, pz) => solidAt(px, pz);
    while (k > .35 && hit(car.x - bx * back * k, car.z - bz * back * k)) k -= .06;
    const e = ease(14, dt); cam.x = car.x - bx * back * k + j(); cam.z = car.z - bz * back * k + j(); cam.y = lerp(cam.y, y + car.y, e) + j();
    cam.yaw = yaw; cam.pitch = lerp(cam.pitch, -Math.atan2(y - 1.25, back + 2.5), e); cam.roll = 0; cam.fov = 1.0 + sp * .0048;
  }
  let near = [], nearAt = null;                   // colliders by the car, so the camera stays out of walls
  // What the car's sound bounces off: three rays to each side, 26 m long. A gap between buildings
  // or a side street lets some or all of them through, so it is heard as you pass.
  const EAR = 26;
  function wallsBeside() {
    solidAt(car.x, car.z); const c = Math.cos(car.h), s = Math.sin(car.h);
    return [-1, 1].map(side => {
      const dx = -s * side, dz = c * side; let sum = 0, dist = EAR;
      for (const along of [-3, 0, 3]) {
        const px = car.x + c * along, pz = car.z + s * along; let hit = EAR;
        for (const b of near) {
          let t0 = 0, t1 = hit;
          for (const [p, d, lo, hi] of [[px, dx, b[0], b[2]], [pz, dz, b[1], b[3]]]) {
            if (Math.abs(d) < 1e-6) { if (p < lo || p > hi) t1 = -1; continue; }
            const u = (lo - p) / d, v = (hi - p) / d; t0 = Math.max(t0, Math.min(u, v)); t1 = Math.min(t1, Math.max(u, v));
          }
          if (t0 < t1) hit = t0;
        }
        sum += (1 - hit / EAR) ** 1.3; dist = Math.min(dist, hit);
      }
      return { near: sum / 3, dist };
    });
  }
  function solidAt(px, pz) {
    if (!nearAt || Math.hypot(car.x - nearAt[0], car.z - nearAt[1]) > 60) {
      nearAt = [car.x, car.z]; near = []; const ci = Math.floor(car.x / D), cj = Math.floor(car.z / D);
      for (let j = cj - 1; j <= cj + 1; j++) for (let i = ci - 1; i <= ci + 1; i++) { const { cols } = city.chunk(i, j);
        for (let k = 0; k < cols.length; k += 4) { const b = [cols[k] + i * D, cols[k + 1] + j * D, cols[k + 2] + i * D, cols[k + 3] + j * D]; if (b[2] - b[0] > 2 && b[0] < car.x + 90 && b[2] > car.x - 90 && b[1] < car.z + 90 && b[3] > car.z - 90) near.push(b); } }
    }
    return near.some(b => px > b[0] - .4 && px < b[2] + .4 && pz > b[1] - .4 && pz < b[3] + .4);
  }

  // ---------------------------------------------------------------- resolution follows the frame rate
  // Judged on the median of 90 frames or 2 seconds, so a single hitch never lowers the resolution.
  // picked: the player chose the quality. If not, a device that is far too slow for Medium, or
  // would need it at less than 50%, gets Low instead, which is both sharper and faster there.
  let times = [], good = 0, ceiling = 1, picked = params.has('quality') || !!store('picked');
  function adapt(ms) {
    if (!auto || time < 3 || ms > 1000 || document.hidden) return;
    times.push(ms); if (times.length < 90 && (times.length < 9 || times.reduce((a, b) => a + b) < 2000)) return;
    const mid = times.sort((a, b) => a - b)[times.length >> 1], floor = .35 / R.q.scale; times = [];
    good = mid < 17.6 ? good + 1 : 0;
    if (mid > 20 && R.scale > floor) {
      const next = Math.max(floor, R.scale * (mid > 38 ? .7 : .9));       // far too slow: bigger steps
      if (!picked && R.quality === 'medium' && (mid > 38 || next * R.q.scale < .5)) return setQuality('low');
      ceiling = R.scale; R.scale = next; R.dirty = true;
    }
    else if (good > 6 && R.scale < ceiling * .95) { R.scale = Math.min(ceiling * .95, R.scale * 1.06); R.dirty = true; good = 0; }
  }

  const neon = [[1, .08, .45], [1, .25, .05], [.1, 1, .5], [.15, .45, 1]], fogC = [.05, .035, .08];
  let sinceField = 9, target = fogC, fps = 60;
  function step(dt, ctl = input.read(dt, car.speed)) {
    time += dt; if (fly) ctl = { gas: 0, brake: 0, steer: 0, hand: 1 };
    x.sim_step(dt, ctl.gas, ctl.brake, ctl.steer, ctl.hand); readCar(); readTraffic();
    car.brake = ctl.brake > 0 && car.speed > .5 || ctl.hand ? 1 : 0; car.gas = ctl.gas;
    moveCamera(dt); refresh(fly ? cam.x : car.x, fly ? cam.z : car.z); sound.update(car, ctl.gas, wallsBeside());
    if ((sinceField += dt) > .5) {                // fog takes the colour of the local neon
      sinceField = 0; const f = (ch, s) => x.field(ch, cam.x / s, cam.z / s), n = clamp((f(30, 700) - .22) / .45, .12, 1), h = clamp((f(20, 1100) - .28) / .42, 0, 1), p = neon[Math.floor(clamp((f(40, 1300) - .2) / .6 * 4, 0, 3))];
      target = [.016 + .030 * n * p[0] + .010 * h, .018 + .024 * n * p[1] + .012 * h, .034 + .034 * n * p[2] + .018 * h];
    }
    for (let k = 0; k < 3; k++) fogC[k] = lerp(fogC[k], target[k], ease(.8, dt));
    nextStrike -= dt; if (nextStrike < 0) { flash = 1; nextStrike = 14 + Math.random() * 40; sound.thunder(.6 + Math.random() * 2.5); }
    flash = Math.max(0, flash - dt * 2.2); fade = Math.min(1, fade + dt * 1.2);
  }
  function draw(dt) {
    const fl = flash > 0 ? flash * flash * (.35 + .65 * (Math.sin(flash * 40) > 0)) * .5 : 0, puffN = particles(dt), haloN = fillHalos();
    R.render({ cam, time, car, traffic, lights, fog: fogC, flash: fl, halos, haloN, puffs: puffData, puffN, showCar: fly || mode !== 2,
      vel: fly ? [0, 0, 0] : [car.vx, 0, car.vz], drops: mode === 2 ? 1 : .55, fade });
  }
  function hud(dt) {
    if ((mapT += dt) > .06) { mapT = 0; drawMap(); }
    if ((hudT += dt) > .1) { hudT = 0; $('speed').textContent = Math.round(Math.abs(car.speed) * 3.6); $('stats').textContent = `${Math.round(fps)} fps · ${Math.round(R.q.scale * R.scale * 100)}%`;
      const z = zoneName(car.x, car.z); if (z !== zone) { zone = z; toast(z); } }
  }

  setQuality(QUALITY[params.get('quality')] ? params.get('quality') : QUALITY[store('quality')] ? store('quality') : 'medium');
  goTo(Number(params.get('x') ?? 0), Number(params.get('z') ?? 0), params.has('x') ? 2 : 1);   // 2: a spot picked on the street plan
  // For tests and tinkering: advance and draw without the clock.
  window.nocturnia = { R, input, wallsBeside, get state() { return state; }, car, cam, x, goTo, step, draw, hud, adapt, setMode: m => { mode = m; }, setFly: f => { fly = f; }, stop: () => { running = false; }, set flash(v) { flash = v; }, hold: v => { auto = v; } };
  let last = performance.now(), running = true; $('loading').remove();
  if (params.has('bench')) {
    state = body.state = 'bench'; input.onNav = input.onAction = () => {};
    const { runBench } = await import('./bench.js');
    window.nocturnia.bench = await runBench({ R, x, car, goTo, step, draw, seed, setFly: f => { fly = f; }, length: clamp(Number(params.get('bench')) || 1, .1, 5) });
    return;
  }
  menu.open(input.device !== 'touch');
  const loop = now => {
    if (!running) return; const ms = now - last; last = now; const dt = clamp(ms / 1000, 0, .1); fps = lerp(fps, 1000 / Math.max(ms, 1), .05);
    requestAnimationFrame(loop); input.poll(dt);
    const odd = input.padOdd; if ($('padodd').hidden === !!odd) { $('padodd').hidden = !odd; $('padodd').textContent = odd ? `This browser doesn't know the button layout of "${odd}", so it can't be used here. Another browser may.` : ''; }
    // While paused, only redraw when the size or a setting changed.
    if (state === 'paused') { if (R.stale()) draw(0); return; }
    adapt(ms); if (state === 'start') step(dt, { gas: 0, brake: 0, steer: 0, hand: 1 }); else step(dt);
    draw(dt); hud(dt);
  };
  requestAnimationFrame(loop);
}
main().catch(e => { console.error(e); const l = $('loading') ?? document.body.appendChild(document.createElement('div')); l.id = 'loading'; l.textContent = e.message; });
