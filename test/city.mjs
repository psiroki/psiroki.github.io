// City generator tests: tiling, determinism, connectivity, far coordinates.
import fs from 'node:fs';
import { loadCity } from '../web/js/wasm.js';
const { city: c, x } = await loadCity(fs.readFileSync(new URL('../web/nocturnia.wasm', import.meta.url)));
const D = 240;
let failed = 0;
const check = (name, ok, info = '') => { console.log(`${ok ? 'ok  ' : 'FAIL'} ${name} ${info}`); if (!ok) failed++; };
let q = 12345; const rnd = () => ((q = (Math.imul(q, 1664525) + 1013904223) >>> 0) / 2 ** 32);
const rect = (t, i, j) => { x.district_rect(t, i, j); return [...new Float64Array(x.memory.buffer, x.rect_ptr(), 4)]; };

const FAR = 20_000_000;   // districts: 4.8 billion metres out
for (const seed of [1, 7, 99]) for (const [ci, cj] of [[0, 0], [FAR, -FAR]]) {
  x.set_seed(seed);
  const at = `seed ${seed} at ${ci}`;
  // Tiling
  let bad = 0;
  for (let n = 0; n < 20000; n++) {
    const px = rnd() * 40 * D, pz = rnd() * 40 * D, i0 = Math.floor(px / D), j0 = Math.floor(pz / D);
    let hits = 0;
    for (let j = j0 - 1; j <= j0 + 1; j++) for (let i = i0 - 1; i <= i0 + 1; i++) for (const t of [0, 1]) {
      const r = rect(t, ci + i, cj + j), lx = px - i * D, lz = pz - j * D;
      if (lx >= r[0] && lx < r[2] && lz >= r[1] && lz < r[3]) hits++;
    }
    if (hits !== 1) bad++;
  }
  check(`tiling, ${at}`, bad === 0, `${bad} bad points`);

  // Connectivity: rasterise at 2 m, flood-fill the road, look at an inner window.
  const N = 8, W = N * D / 2, g = new Uint8Array(W * W), solid = new Uint8Array(W * W);
  let blocksN = 0, instN = 0, maxInst = 0, maxLights = 0, inside = 0;
  for (let j = -1; j <= N; j++) for (let i = -1; i <= N; i++) {
    const k = c.chunk(ci + i, cj + j);
    blocksN += k.blocks.length / 5; instN += k.inst.length / 12;
    maxInst = Math.max(maxInst, k.inst.length / 12); maxLights = Math.max(maxLights, k.lights.length / 8);
    const fill = (a, stride, buf) => { for (let b = 0; b < a.length; b += stride)
      for (let z = Math.max(0, Math.ceil((a[b + 1] + j * D) / 2)); z < Math.min(W, (a[b + 3] + j * D) / 2); z++)
        for (let xx = Math.max(0, Math.ceil((a[b] + i * D) / 2)); xx < Math.min(W, (a[b + 2] + i * D) / 2); xx++) buf[z * W + xx]++; };
    fill(k.blocks, 5, g); fill(k.cols, 4, solid);
  }
  for (let n = 0; n < W * W; n++) if (solid[n] && !g[n]) inside++;
  check(`buildings stay inside blocks, ${at}`, inside === 0);
  check(`blocks never overlap, ${at}`, !g.some(v => v > 1));
  const seen = new Uint8Array(W * W), st = []; let start = g.indexOf(0, W * W / 2 | 0);
  st.push(start); seen[start] = 1;
  while (st.length) { const n = st.pop(), a = n % W;
    for (const m of [a > 0 ? n - 1 : -1, a < W - 1 ? n + 1 : -1, n - W, n + W])
      if (m >= 0 && m < W * W && !g[m] && !seen[m]) { seen[m] = 1; st.push(m); } }
  let cut = 0; const E = D / 2;
  for (let z = E; z < W - E; z++) for (let a = E; a < W - E; a++) if (!g[z * W + a] && !seen[z * W + a]) cut++;
  check(`road network connected, ${at}`, cut === 0, `${blocksN} blocks, ${instN / (N + 2) ** 2 | 0} boxes/chunk (max ${maxInst}), max ${maxLights} lights`);

  // Determinism
  const a = c.chunk(ci + 3, cj - 2); c.chunk(-77, 1234);
  const b = c.chunk(ci + 3, cj - 2);
  check(`determinism, ${at}`, ['inst', 'lights', 'roads', 'blocks', 'cols'].every(k => a[k].length === b[k].length && a[k].every((v, n) => v === b[k][n])));
}
// Parishes: 3 x 3 grid cells, one church each, bigger where the city is taller.
for (const seed of [1, 7, 99]) {
  x.set_seed(seed); let wrong = 0, hubs = 0, n = 0; const size = [[], [], []];
  for (const o of [0, 6_666_666, -3]) for (let b = o; b < o + 14; b++) for (let a = o; a < o + 14; a++) {
    let found = 0; x.church_site(a, b); const [t, si, sj] = new Int32Array(x.memory.buffer, x.site_ptr(), 3);
    for (let j = 3 * b; j < 3 * b + 3; j++) for (let i = 3 * a; i < 3 * a + 3; i++) {
      const k = c.chunk(i, j); let here = 0, top = 0;
      for (let q = 0; q < k.blocks.length; q += 5) if (k.blocks[q + 4] === 4) here++;
      if (here !== (i === si && j === sj ? 1 : 0)) wrong++;
      if (!here) continue; found += here;
      for (let q = 0; q < k.inst.length; q += 12) if (k.inst[q + 3] === 12) top = Math.max(top, k.inst[q + 1] + k.inst[q + 5]);
      const r = rect(t, i, j), h = Math.max(0, Math.min(1, (x.field(20, i * D / 1100 + (r[0] + r[2]) / 2200, j * D / 1100 + (r[1] + r[3]) / 2200) - .28) / .42));
      size[h > .66 ? 2 : h > .33 ? 1 : 0].push(top);
    }
    if (found !== 1) wrong++; n++; hubs += t;
  }
  const mid = a => a.sort((p, q) => p - q)[a.length >> 1];
  check(`one church per parish, seed ${seed}`, wrong === 0, `${n} parishes, ${hubs} churches on hubs`);
  check(`churches grow with the city, seed ${seed}`, mid(size[0]) < mid(size[1]) && mid(size[1]) < mid(size[2]), size.map(s => `${s.length} x ${mid(s).toFixed(0)} m (${s[0].toFixed(0)}-${s.at(-1).toFixed(0)})`).join(', '));
}
// Longest straight avenue
x.set_seed(1); let longest = 0;
for (let i = 0; i < 300; i++) { let run = 1; for (let j = 1; j < 300; j++) { run = x.edge_x(i, j) === x.edge_x(i, j - 1) ? run + 1 : 1; longest = Math.max(longest, run); } }
check('avenues end', longest <= 6, `longest run ${longest} districts`);
const t0 = performance.now(); for (let n = 0; n < 500; n++) x.gen_chunk(n, 3); console.log(`     ${((performance.now() - t0) / 500).toFixed(3)} ms per chunk`);
process.exit(failed ? 1 : 0);
