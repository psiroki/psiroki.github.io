// Checks the sung opening against the score: strongest semitone at each melody note.
import { readFileSync } from 'node:fs';
const b = readFileSync(process.argv[2]), n = (b.length - 44) / 4, pcm = i => b.readInt16LE(44 + i * 4) / 32768;
const names = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
const score = 'E2H2L2L2L2J1M1L1J1H:J2L2H2E2H2J1G1E1C1E:J2E2E2G2H2G2E2C:'; let pos = 0, ok = 0, tot = 0, log = [];
for (let k = 0; k < score.length; k += 2) {
  const want = score.charCodeAt(k) - 65 + 60, len = score.charCodeAt(k + 1) - 48;
  const c = pos + Math.floor(len * 11025 * .3), N = Math.floor(Math.min(len, 3) * 11025 * .65);
  const mag = m => { const f = 440 * 2 ** ((m - 69) / 12), w = 2 * Math.PI * f / 44100; let re = 0, im = 0;
    for (let i = 0; i < N; i++) { const h = .5 - .5 * Math.cos(2 * Math.PI * i / N), v = pcm(c + i) * h; re += v * Math.cos(w * i); im += v * Math.sin(w * i); } return Math.hypot(re, im); };
  let best = 0, bm = 0; for (let m = 60; m <= 76; m++) { let g = 0; for (const h of [0, 12, 19, 24, 27.86]) g += Math.sqrt(mag(m - 12 + h)); if (g > best) best = g, bm = m; }
  tot++; if (bm === want) ok++; log.push(names[want % 12] + (bm === want ? '' : `(heard ${names[bm % 12]})`)); pos += len * 11025;
}
console.log(`${ok}/${tot} notes:`, log.join(' '));
