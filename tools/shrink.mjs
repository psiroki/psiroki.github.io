// Lossless size pass, run after linking (does part of what wasm-opt would do).
// LLVM emits every splatted constant as an 18-byte v128.const. This rewrites it as
// a scalar constant plus a splat (4 to 7 bytes). Wasm control flow is structured,
// so instructions can change length without fixing up any offsets.
import { readFileSync, writeFileSync } from 'node:fs';
const [file, out = file] = process.argv.slice(2);
const b = readFileSync(file); let p = 8;
const leb = () => { let r = 0, s = 0, c; do { c = b[p++]; r += (c & 127) * 2 ** s; s += 7; } while (c & 128); return r; };
const enc = n => { const o = []; do { let c = n & 127; n >>>= 7; if (n) c |= 128; o.push(c); } while (n); return o; };
const sleb = n => { const o = []; for (;;) { const c = n & 127; n >>= 7; if ((n === 0 && !(c & 64)) || (n === -1 && c & 64)) { o.push(c); return o; } o.push(c | 128); } };
let splats = 0, others = 0;
function body(end) { // decode one function body; returns new bytes
  const o = []; const start = p;
  for (let n = leb(); n--;) { leb(); p++; }
  let from = start;
  while (p < end) {
    const at = p, op = b[p++];
    if (op === 0x02 || op === 0x03 || op === 0x04) leb();
    else if (op === 0x0c || op === 0x0d || op === 0x10 || (op >= 0x20 && op <= 0x26) || op === 0x3f || op === 0x40) leb();
    else if (op === 0x0e) { for (let n = leb() + 1; n--;) leb(); }
    else if (op === 0x11) { leb(); leb(); }
    else if (op === 0x1c) { for (let n = leb(); n--;) p++; }
    else if (op >= 0x28 && op <= 0x3e) { leb(); leb(); }
    else if (op === 0x41 || op === 0x42) leb();
    else if (op === 0x43) p += 4;
    else if (op === 0x44) p += 8;
    else if (op === 0xfc) { const k = leb(); if (k >= 8) { leb(); if (k !== 9 && k !== 11 && k !== 13 && k < 15) leb(); } }
    else if (op === 0xfd) {
      const k = leb();
      if (k <= 11 || k === 92 || k === 93) { leb(); leb(); }
      else if (k === 12) {
        const v = b.readInt32LE(p);
        const same = [4, 8, 12].every(i => b.readInt32LE(p + i) === v); p += 16;
        if (same) {
          const s = sleb(v), alt = s.length < 5 ? [0x41, ...s, 0xfd, 0x11] : [0x43, ...b.subarray(p - 16, p - 12), 0xfd, 0x13];
          for (let i = from; i < at; i++) o.push(b[i]); o.push(...alt); from = p; splats++;
        } else others++;
      } else if (k === 13) p += 16;
      else if (k >= 21 && k <= 34) p++;
      else if (k >= 84 && k <= 91) { leb(); leb(); p++; }
    }
  }
  if (p !== end) throw new Error('decoder lost sync');
  for (let i = from; i < end; i++) o.push(b[i]);
  return o;
}
const parts = [b.subarray(0, 8)];
while (p < b.length) {
  const id = b[p++], n = leb(), end = p + n;
  let data = b.subarray(p, end);
  if (id === 10) {
    const o = [], c = leb(); o.push(...enc(c));
    for (let i = 0; i < c; i++) { const s = leb(), nb = body(p + s); o.push(...enc(nb.length)); for (const x of nb) o.push(x); }
    data = Buffer.from(o);
  }
  parts.push(Buffer.from([id, ...enc(data.length)]), data); p = end;
}
const res = Buffer.concat(parts);
if (!WebAssembly.validate(res)) throw new Error('shrunk module does not validate');
writeFileSync(out, res);
console.log(`shrink: ${b.length} -> ${res.length} bytes (${splats} splat constants, ${others} other vectors)`);
