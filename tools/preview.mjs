// node tools/preview.mjs preview.wasm out.jpg [t]   renders the link preview image.
// The PREVIEW build draws at twice the final size; averaging 2x2 pixels smooths every edge.
import { readFileSync, existsSync } from 'node:fs';
import { spawnSync } from 'node:child_process';
const [wasm, out, t = 178] = process.argv.slice(2), W = 2400, H = 1260, w = W / 2, h = H / 2;
const x = (await WebAssembly.instantiate(readFileSync(wasm), {})).instance.exports;
x.init(W, H); x.render(+t, 0, H); x.composite(+t);
const px = new Uint8Array(x.memory.buffer, x.out_ptr(), W * H * 4);
const head = Buffer.from(`P6 ${w} ${h} 255\n`), ppm = Buffer.alloc(head.length + w * h * 3); head.copy(ppm);
for (let y = 0, o = head.length; y < h; y++) for (let i = 0; i < w; i++) for (let c = 0; c < 3; c++) {
  const p = (y * 2 * W + i * 2) * 4 + c, q = p + W * 4;
  ppm[o++] = Math.round(Math.sqrt((px[p] ** 2 + px[p + 4] ** 2 + px[q] ** 2 + px[q + 4] ** 2) / 4)); // average light, not code values
}
const cjpeg = ['/opt/homebrew/bin/cjpeg', '/opt/homebrew/opt/jpeg-turbo/bin/cjpeg'].find(existsSync) ?? 'cjpeg';
const r = spawnSync(cjpeg, ['-quality', '70', '-sample', '2x2', '-optimize', '-progressive', '-outfile', out], { input: ppm });
if (r.error || r.status) { console.error(`cjpeg failed: ${r.error?.message ?? r.stderr}`); process.exit(1); }
console.log(`${out}: ${w}x${h}, ${readFileSync(out).length} bytes`);
