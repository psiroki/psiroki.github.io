// node tools/wav.mjs out.wav   renders the soundtrack and reports levels per section
import { load } from './lib.mjs';
import { writeFileSync } from 'node:fs';
const x = await load(); const rate = 44100, total = Math.round(x.duration() * rate);
const pcm = Buffer.alloc(44 + total * 4); let at = 0, bad = 0, peak = 0;
const rms = Array(Math.ceil(total / rate / 4)).fill(0), t0 = performance.now();
x.audio_init();
while (at < total) {
  const n = Math.min(8192, total - at); x.audio_render(n);
  const f = new Float32Array(x.memory.buffer, x.audio_ptr(), n * 2);
  for (let i = 0; i < n * 2; i++) {
    const v = f[i]; if (!Number.isFinite(v)) bad++;
    peak = Math.max(peak, Math.abs(v)); rms[Math.floor((at + (i >> 1)) / rate / 4)] += v * v;
    pcm.writeInt16LE(Math.max(-32768, Math.min(32767, Math.round(v * 32767))) || 0, 44 + (at * 2 + i) * 2);
  }
  at += n;
}
pcm.write('RIFF', 0); pcm.writeUInt32LE(36 + total * 4, 4); pcm.write('WAVEfmt ', 8); pcm.writeUInt32LE(16, 16);
pcm.writeUInt16LE(1, 20); pcm.writeUInt16LE(2, 22); pcm.writeUInt32LE(rate, 24); pcm.writeUInt32LE(rate * 4, 28);
pcm.writeUInt16LE(4, 32); pcm.writeUInt16LE(16, 34); pcm.write('data', 36); pcm.writeUInt32LE(total * 4, 40);
writeFileSync(process.argv[2], pcm);
console.log(`${(total / rate)} s in ${((performance.now() - t0) / 1000).toFixed(1)} s, non-finite ${bad}, peak ${peak.toFixed(3)}`);
rms.forEach((e, i) => { const db = 10 * Math.log10(e / (rate * 8) + 1e-12); console.log(String(i * 4).padStart(4) + 's', db.toFixed(1).padStart(6), '#'.repeat(Math.max(0, 50 + db))); });
