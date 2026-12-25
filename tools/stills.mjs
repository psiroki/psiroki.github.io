// node tools/stills.mjs   renders the pictures in docs/images (needs cjpeg).
import { spawnSync } from 'node:child_process';
import { load } from './lib.mjs';
const W = 640, H = 360, x = await load(W, H);
const shots = { advent: 27, annunciation: 50, road: 68, gloria: 87, nativity: 119, magi: 137, cathedral: 156, finale: 175 };
for (const [name, t] of Object.entries(shots)) {
  x.render(t, 0, H); x.composite(t);
  const px = new Uint8Array(x.memory.buffer, x.out_ptr(), W * H * 4);
  const head = Buffer.from(`P6 ${W} ${H} 255\n`), ppm = Buffer.alloc(head.length + W * H * 3); head.copy(ppm);
  for (let i = 0, o = head.length; i < px.length; i++) if (i % 4 < 3) ppm[o++] = px[i];
  const out = new URL(`../docs/images/${name}.jpg`, import.meta.url).pathname;
  const r = spawnSync('cjpeg', ['-quality', '80', '-optimize', '-progressive', '-outfile', out], { input: ppm });
  if (r.error || r.status) { console.error(`cjpeg failed: ${r.error?.message ?? r.stderr}`); process.exit(1); }
  console.log(`${name}.jpg at ${t} s`);
}
