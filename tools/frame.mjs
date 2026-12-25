// node tools/frame.mjs out.png t [t...]   several times make a two-column contact sheet
import { load, png } from './lib.mjs';
const [out, ...ts] = process.argv.slice(2);
const w = 640, h = 360, x = await load(w, h);
const cols = ts.length > 1 ? 2 : 1, rows = Math.ceil(ts.length / cols);
const sheet = new Uint8Array(w * cols * h * rows * 4);
ts.forEach((t, i) => {
  const a = performance.now(); x.render(+t, 0, h);
  const b = performance.now(); x.composite(+t);
  console.log(`t=${t} render ${(b - a).toFixed(0)} ms, composite ${(performance.now() - b).toFixed(1)} ms`);
  const px = new Uint8Array(x.memory.buffer, x.out_ptr(), w * h * 4);
  for (let y = 0; y < h; y++)
    sheet.set(px.subarray(y * w * 4, (y + 1) * w * 4), ((Math.floor(i / cols) * h + y) * w * cols + (i % cols) * w) * 4);
});
png(out, w * cols, h * rows, sheet);
