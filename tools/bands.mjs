// A frame rendered whole must equal the same frame assembled from bands made by another
// instance that has just been drawing unrelated times.
import { load } from './lib.mjs';
const w = 640, h = 360, a = await load(w, h), b = await load(w, h); let bad = 0;
for (const t of [5, 20, 46, 66, 90, 118, 136, 156, 174]) {
  a.render(t, 0, h);
  for (let y = h - 8; y >= 0; y -= 16) { b.render((t * 7.3 + y) % 184, 0, 8); b.render(t, Math.max(0, y - 8), y + 8); }
  const A = Buffer.from(a.memory.buffer, a.hdr_ptr(), w * h * 8), B = Buffer.from(b.memory.buffer, b.hdr_ptr(), w * h * 8);
  const same = A.equals(B); if (!same) bad++; console.log(`t=${t} ${same ? 'identical' : 'DIFFERENT'}`);
}
process.exit(bad ? 1 : 0);
