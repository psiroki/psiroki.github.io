// Checks that the native build makes the same city as the web version, so that a seed means the
// same place everywhere. Usage: node test/native.mjs <the native_city program>
import fs from 'node:fs';
import { execFileSync } from 'node:child_process';
import { loadCity } from '../web/js/wasm.js';
const { city, x } = await loadCity(fs.readFileSync(new URL('../web/nocturnia.wasm', import.meta.url)));
const raw = execFileSync(process.argv[2], { maxBuffer: 1 << 30 }), buf = raw.buffer.slice(raw.byteOffset, raw.byteOffset + raw.length);
let at = 0, failed = 0;
const check = (name, ok, info = '') => { console.log(`${ok ? 'ok  ' : 'FAIL'} ${name} ${info}`); if (!ok) failed++; };
const take = width => { const n = new Int32Array(buf, at, 1)[0], v = new Float32Array(buf, at + 4, n * width); at += 4 + n * width * 4; return v; };

for (const seed of [1, 7, 99]) for (const far of [0, 20_000_000]) {
  x.set_seed(seed); let counts = 0, worst = 0, values = 0;
  for (let j = -6; j <= 6; j++) for (let i = -6; i <= 6; i++) {
    const c = city.chunk(far + i, -far + j);
    for (const [name, width] of [['inst', 12], ['lights', 8], ['roads', 5], ['blocks', 5], ['cols', 4]]) {
      const a = take(width), b = c[name]; if (a.length !== b.length) { counts++; continue; }
      values += a.length; for (let k = 0; k < a.length; k++) worst = Math.max(worst, Math.abs(a[k] - b[k]));
    }
  }
  check(`same city, seed ${seed} at ${far}`, counts === 0 && worst < .01, `${values} numbers, ${counts} lists of another length, largest difference ${worst.toExponential(1)}`);
}
x.set_seed(1); x.sim_clear(); x.grid_begin(-512, -512);
for (let j = -4; j <= 4; j++) for (let i = -4; i <= 4; i++) x.sim_add_chunk(i, j, 1);
x.car_reset(0, 0, 1); let off = 0, gone = 0; const from = [...new Float64Array(x.memory.buffer, x.car_ptr(), 2)];
const cars = new DataView(buf, at);
for (let k = 0; k < 600; k++) {
  x.sim_step(1 / 60, .6, 0, Math.floor(k / 60) % 2 ? .15 : -.15, 0); if (k % 60 !== 59) continue;
  const c = new Float64Array(x.memory.buffer, x.car_ptr(), 20), o = (k - 59) / 60 * 160;
  off = Math.max(off, Math.hypot(c[0] - cars.getFloat64(o, true), c[1] - cars.getFloat64(o + 8, true))); gone = Math.hypot(c[0] - from[0], c[1] - from[1]);
}
check('the car drives the same', off < .05 && gone > 50, `${off.toExponential(1)} m apart after 10 s and ${gone.toFixed(0)} m`);
at += 10 * 160;

// The camera, fog, spray and everything else in game.h.
x.game_shuffle(5); x.game_want(30); x.stream_reset(); x.stream_update(0, 0, 380); x.game_go(0, 0, 1);
const size = x.game_size(), state = () => new Float64Array(x.memory.buffer, x.game_state(), size); let worst = 0, seen = 0;
for (let k = 0; k < 600; k++) {
  new Float64Array(x.memory.buffer, x.game_controls(), 11).set([.8, 0, Math.floor(k / 60) % 2 ? .1 : -.1, 0, 0, 0, 0, 0, 0, 0, 0]); x.game_step(1 / 60);
  const car = state().slice(8, 10); x.stream_update(car[0], car[1], 380); if (k % 60 !== 59) continue;
  const a = state(); for (let n = 0; n < size; n++, at += 8) { worst = Math.max(worst, Math.abs(a[n] - cars.getFloat64(at - cars.byteOffset, true))); seen++; }
}
check('the rules give the same game', worst < .05 && seen === size * 10, `${size} numbers, largest difference ${worst.toExponential(1)}`);
process.exit(failed ? 1 : 0);
