// Single-thread cost per scene at 640x360. The player spreads this over its workers.
import { load } from './lib.mjs';
const x = await load(), starts = [0, 36, 56, 76, 100, 128, 144, 168, 184];
const names = 'advent annunciation road gloria nativity magi cathedral finale'.split(' ');
x.render(1, 0, 360);
names.forEach((n, i) => { let sum = 0, max = 0, comp = 0; const N = 8;
  for (let k = 0; k < N; k++) { const t = starts[i] + (k + .5) * (starts[i + 1] - starts[i]) / N;
    let a = performance.now(); x.render(t, 0, 360); a = performance.now() - a; sum += a; max = Math.max(max, a);
    a = performance.now(); x.composite(t); comp += performance.now() - a; }
  console.log(n.padEnd(13), `avg ${(sum / N).toFixed(0)} ms, max ${max.toFixed(0)} ms, composite ${(comp / N).toFixed(1)} ms`); });
