// Driving tests: speed, braking, turning, collisions, and traffic staying on the road.
import fs from 'node:fs';
import { loadWasm } from '../web/js/wasm.js';
const x = await loadWasm(fs.readFileSync(new URL('../web/nocturnia.wasm', import.meta.url)));
const D = 240;
let failed = 0;
const check = (name, ok, info = '') => { console.log(`${ok ? 'ok  ' : 'FAIL'} ${name} ${info}`); if (!ok) failed++; };
const car = () => new Float64Array(x.memory.buffer, x.car_ptr(), 20).slice();
const run = (t, ...a) => { for (let n = 0; n < Math.round(t * 60); n++) x.sim_step(1 / 60, ...a); return car(); };
const FRAME = 1 / 60, kmh = c => c[14] * 3.6;
// Accelerate from rest to a speed; returns the seconds taken.
const upTo = v => { x.car_place(0, 0, 0); let t = 0; while (kmh(run(FRAME, 1, 0, 0, 0)) < v && t < 30) t += FRAME; return t; };

x.set_seed(1); x.sim_clear();      // an empty plane
const t100 = upTo(100);
check('0-100 km/h', t100 > 2.5 && t100 < 6, `${t100.toFixed(1)} s`);
let c = run(40, 1, 0, 0, 0);
check('top speed', kmh(c) > 160 && kmh(c) < 280, `${kmh(c) | 0} km/h`);
check('tracks straight', Math.abs(c[1]) < 1);
upTo(100);
const x0 = car()[0];
for (let n = 0; n < 1200 && car()[14] > .3; n++) run(FRAME, 0, 1, 0, 0);
check('100-0 km/h', car()[0] - x0 > 30 && car()[0] - x0 < 70, `${(car()[0] - x0).toFixed(0)} m`);
c = run(3, 0, 1, 0, 0);
check('reverses', c[14] < -3);
upTo(40);
const h0 = car()[2]; c = run(1.5, .2, 0, 1, 0);
check('turns right', c[2] - h0 > 1.0, `${((c[2] - h0) * 57.3).toFixed(0)} deg in 1.5 s at 40 km/h`);
upTo(120); c = run(2, .3, 0, 1, 0);
const drift = c => Math.atan2(c[17], c[14]) * 57.3;
check('holds at speed', Math.abs(drift(c)) < 20, `drift ${drift(c).toFixed(0)} deg`);
c = run(1.2, .5, 0, 1, 1);
check('handbrake slides', c[11] > .3, `slip ${c[11].toFixed(2)}`);
c = run(4, 0, 0, 0, 0);
check('recovers', c[11] < .1 && Math.abs(c[5]) < .2);
// Handbrake turns at speed must end soon after the handbrake is released, not spin or skid on.
for (const v of [60, 100, 140]) {
  upTo(v);
  for (let t = 0, st = 0; t < .7; t += FRAME) { st = Math.min(1, st + 3 * FRAME); run(FRAME, 0, 0, st, 1); }
  c = car();
  let t = 0, metres = 0, widest = 0;
  do {
    const p = c; c = run(FRAME, 1, 0, 0, 0); t += FRAME;
    metres += Math.hypot(c[0] - p[0], c[1] - p[1]); widest = Math.max(widest, Math.abs(drift(c)));
  } while (t < 8 && Math.abs(drift(c)) > 7);
  check(`handbrake turn hooks up from ${v} km/h`, t < 1 && metres < 30 && widest < 60 && c[2] > .6,
    `${t.toFixed(1)} s, ${metres.toFixed(0)} m, turned ${(c[2] * 57.3).toFixed(0)} deg`);
}

for (const [oi, oj] of [[0, 0], [20_000_000, -20_000_000]]) {
  const cx = oi * D, cz = oj * D, cols = [], blocks = [];
  x.sim_clear();
  for (let j = -3; j <= 3; j++) for (let i = -3; i <= 3; i++) {
    const near = Math.abs(i) < 2 && Math.abs(j) < 2;
    x.sim_add_chunk(oi + i, oj + j, near ? 1 : 0);
    const take = (ptr, n, stride, out) => {
      const a = new Float32Array(x.memory.buffer, ptr, n * stride), ox = (oi + i) * D, oz = (oj + j) * D;
      for (let k = 0; k < a.length; k += stride) out.push([a[k] + ox, a[k + 1] + oz, a[k + 2] + ox, a[k + 3] + oz]);
    };
    if (near) take(x.col_ptr(), x.col_count(), 4, cols);
    take(x.block_ptr(), x.block_count(), 5, blocks);
  }
  const inside = (l, px, pz, m) => l.some(b => px > b[0] + m && px < b[2] - m && pz > b[1] + m && pz < b[3] - m);

  // Drive flat out with wild steering.
  x.car_reset(cx, cz, 1);
  let deep = 0, st = 0;
  for (let n = 0; n < 60 * 40; n++) {
    if (n % 40 === 0) st = Math.sin(n * 1.7);
    x.sim_step(FRAME, 1, 0, st, 0);
    const k = car();
    if (inside(cols, k[0], k[1], 0)) deep++;
    if (Math.abs(k[0] - cx) > 200 || Math.abs(k[1] - cz) > 200) x.car_reset(cx, cz);
  }
  check(`never inside a building, at ${oi}`, deep === 0, `${cols.length} colliders`);

  x.car_reset(cx, cz); x.traffic_want(80);
  let off = 0, total = 0, moving = 0, turning = 0, nan = 0;
  for (let n = 0; n < 60 * 120; n++) {
    x.sim_step(FRAME, 0, 0, 0, 0);
    if (n % 30) continue;
    const a = new Float64Array(x.memory.buffer, x.traffic_ptr(), 80 * 9);
    for (let k = 0; k < a.length; k += 9) if (a[k + 5]) {
      total++;
      if (a[k + 3] > 1) moving++;
      if (a[k + 8]) turning++;
      if (!Number.isFinite(a[k] + a[k + 1] + a[k + 2])) nan++;
      if (inside(blocks, a[k], a[k + 1], .3)) off++;
    }
  }
  const pc = v => `${(v / total * 100).toFixed(1)}%`;
  check(`traffic stays on the road, at ${oi}`, total > 0 && off / total < .002 && !nan, `${total} samples: ${pc(off)} off, ${pc(moving)} moving, ${pc(turning)} turning`);
  check(`traffic flows, at ${oi}`, moving / total > .6);
}
// Streets load over several frames, without a big share in any, and end up the same as all at once.
{
  const lights = () => new Uint16Array(x.memory.buffer, x.grid_cells(), 128 * 128 * 8).slice();
  x.stream_reset(); const all = x.stream_update(0, 0, 620); let frames = 0, most = 0, done = 0;
  while (!done && frames < 100) { let n = 0, got; while ((got = x.stream_next(35, 0, 620, 0))) got < 0 ? done = 1 : n++; frames++; most = Math.max(most, n); }
  const spread = lights(); x.stream_reset(); const count = x.stream_update(35, 0, 620);
  check('streets load bit by bit', all > 30 && done && frames >= 9 && frames <= 13 && most <= Math.ceil(count / 12), `${count} chunks in ${frames} frames, at most ${most} in one`);
  check('and give the same lights', lights().every((v, k) => v === spread[k]));
  let n = 0, got; while ((got = x.stream_next(5000, 0, 620, 0))) n += got > 0;
  check('after a jump they load at once', n === x.stream_count() && n > 30, `${n} chunks`);
}
const t0 = performance.now(); run(10, 1, 0, 0, 0);
console.log(`     ${((performance.now() - t0) / 600).toFixed(3)} ms per frame`);
process.exit(failed ? 1 : 0);
