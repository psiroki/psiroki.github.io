// Headless test tool.
//   node tools/shot.mjs frames OUTDIR t1 t2 ... [-h 360]   PNG frames plus timing
//   node tools/shot.mjs strips t1 t2 ...                   strip rendering == whole-frame rendering?
//   node tools/shot.mjs wav OUT.wav                        soundtrack plus level report
import { readFileSync, writeFileSync, mkdirSync } from 'node:fs';
import { deflateSync, crc32 } from 'node:zlib';
const bytes = readFileSync(new URL('../web/demo.wasm', import.meta.url));
const mod = new WebAssembly.Module(bytes);
const imports = WebAssembly.Module.imports(mod);
if (imports.length) throw new Error('unexpected imports ' + JSON.stringify(imports));
const x = new WebAssembly.Instance(mod).exports;
const [mode, ...args] = process.argv.slice(2);
let H = 360;
const hi = args.indexOf('-h');
if (hi >= 0) H = +args.splice(hi, 2)[1];
const W = Math.round(H * 16 / 9 / 4) * 4;
const view = () => new Uint8Array(x.memory.buffer, x.frame_ptr(), W * H * 4);
function png(file, rgba) {
  const raw = Buffer.alloc(H * (W * 4 + 1));
  for (let y = 0; y < H; y++) raw.set(rgba.subarray(y * W * 4, (y + 1) * W * 4), y * (W * 4 + 1) + 1);
  const chunk = (type, data) => {
    const b = Buffer.alloc(data.length + 12);
    b.writeUInt32BE(data.length); b.write(type, 4, 'latin1'); data.copy(b, 8);
    b.writeUInt32BE(crc32(b.subarray(4, 8 + data.length)), 8 + data.length);
    return b;
  };
  const ihdr = Buffer.alloc(13);
  ihdr.writeUInt32BE(W); ihdr.writeUInt32BE(H, 4); ihdr[8] = 8; ihdr[9] = 6;
  writeFileSync(file, Buffer.concat([Buffer.from('\x89PNG\r\n\x1a\n', 'latin1'), chunk('IHDR', ihdr),
    chunk('IDAT', deflateSync(raw)), chunk('IEND', Buffer.alloc(0))]));
}
if (mode === 'frames') {
  const dir = args.shift(); mkdirSync(dir, { recursive: true });
  x.init(W, H);
  for (const t of args.map(Number)) {
    const a = performance.now(); x.render(t, 0, H);
    const b = performance.now(); x.post(t);
    const c = performance.now();
    png(`${dir}/${t.toFixed(2).padStart(6, '0')}.png`, view());
    console.log(`t=${t}  render ${(b - a).toFixed(1)} ms (one core)  post ${(c - b).toFixed(1)} ms`);
  }
} else if (mode === 'strips') {
  x.init(W, H);
  for (const t of args.map(Number)) {
    x.render(t, 0, H); const whole = view().slice();
    view().fill(0);
    // out of order, with another scene drawn in between, as the workers do
    const ys = []; for (let y = 0; y < H; y += 8) ys.push(y);
    const got = new Uint8Array(W * H * 4);
    for (const y of ys.reverse()) {
      x.render((t + 50) % 128, 0, 4);
      x.render(t, y, Math.min(H, y + 8));
      got.set(new Uint8Array(x.memory.buffer, x.strip_ptr(y), W * 4 * Math.min(8, H - y)), y * W * 4);
    }
    console.log(`t=${t}  ${Buffer.compare(whole, got) ? 'DIFFERENT' : 'identical'}`);
  }
} else if (mode === 'wav') {
  const N = x.duration() * 44100, pcm = new Float32Array(N * 2), t0 = performance.now();
  x.audio_init();
  for (let i = 0; i < N; i += 4096) {
    const n = Math.min(4096, N - i); x.audio_render(n);
    pcm.set(new Float32Array(x.memory.buffer, x.audio_ptr(), n * 2), i * 2);
  }
  console.log(`synth ${((performance.now() - t0) / 1000).toFixed(2)} s`);
  const h = Buffer.alloc(44);
  h.write('RIFF'); h.writeUInt32LE(36 + N * 4, 4); h.write('WAVEfmt ', 8); h.writeUInt32LE(16, 16); h.writeUInt16LE(1, 20);
  h.writeUInt16LE(2, 22); h.writeUInt32LE(44100, 24); h.writeUInt32LE(176400, 28); h.writeUInt16LE(4, 32); h.writeUInt16LE(16, 34);
  h.write('data', 36); h.writeUInt32LE(N * 4, 40);
  writeFileSync(args[0], Buffer.concat([h, Buffer.from(Int16Array.from(pcm, v => v * 32767).buffer)]));
  for (const [a, b] of [[0, 8], [8, 24], [24, 40], [40, 56], [56, 64], [64, 72], [72, 88], [88, 104], [104, 108], [108, 120], [120, 126], [126, 128]]) {
    let sq = 0, pk = 0, dc = 0, bad = 0, hot = 0;
    for (let i = a * 88200; i < b * 88200; i++) {
      const v = pcm[i]; if (!Number.isFinite(v)) bad++; sq += v * v; dc += v; pk = Math.max(pk, Math.abs(v)); if (Math.abs(v) > .9) hot++;
    }
    const n = (b - a) * 88200;
    console.log(`${a}-${b}s  rms ${(10 * Math.log10(sq / n)).toFixed(1)} dB  peak ${pk.toFixed(3)}  dc ${(dc / n).toFixed(5)}  >0.9: ${(hot / n * 100).toFixed(2)}%  nan ${bad}`);
  }
} else console.log('modes: frames, strips, wav');
