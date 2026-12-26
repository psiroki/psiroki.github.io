// Converts assets-src/ikarus.png to assets/ikarus.webp. Needs ImageMagick and ffmpeg.
//
//   node tools/make-texture.mjs
//
// Everything outside the bus parts is replaced by colours bled out from their
// edges. Otherwise the white paper would show up along the edges of the bus when
// it's seen from a distance (mipmaps average neighbouring pixels).

import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import {
  TEXTURE_SIZE, BODY, SIDE_Y, ROOF, BROW, NOSE, WINDSCREEN, REAR_WINDOW, TAIL, WHEEL,
} from '../src/gl/bus-layout.js';

const file = (path) => fileURLToPath(new URL(`../${path}`, import.meta.url));

const shapes = [];
const rectangle = (x0, y0, x1, y1) => shapes.push(
  `rectangle ${Math.min(x0, x1)},${Math.min(y0, y1)} ${Math.max(x0, x1)},${Math.max(y0, y1)}`);

for (const side of ['left', 'right']) {
  // The bottom edge is the most ragged one, so cut a bit more off there.
  const bottom = BODY.bottom.map(([x, h]) => [x, h + 5]);
  const outline = [...BODY.top, ...bottom.reverse()];
  shapes.push(`polygon ${outline.map(([x, h]) => `${x},${SIDE_Y[side](h).toFixed(1)}`).join(' ')}`);
  for (const [x, y] of Object.values(WHEEL.art[side])) {
    shapes.push(`circle ${x},${y} ${x + WHEEL.radius},${y}`);
  }
}
rectangle(ROOF.x[0], ROOF.left, ROOF.x[1], ROOF.right);
for (const p of [BROW, WINDSCREEN, NOSE, REAR_WINDOW, TAIL]) rectangle(p.left, p.top, p.right, p.bottom);

const [width, height] = TEXTURE_SIZE;
const size = `${width}x${height}`;
const options = { maxBuffer: 1 << 26 };
const pixels = execFileSync('convert', [file('assets-src/ikarus.png'), '-depth', '8', 'rgb:-'], options);
// Shrunk a little, to drop the ragged outlines of the parts.
const mask = execFileSync('convert', ['-size', size, 'xc:black', '-fill', 'white',
  '-draw', shapes.join(' '), '-morphology', 'Erode', 'Disk:2.5', '-depth', '8', 'gray:-'], options);

// Find the nearest bus pixel for every pixel, in one sweep down and one back up.
const nearest = new Int32Array(width * height).fill(-1);
for (let i = 0; i < nearest.length; i++) if (mask[i] > 127) nearest[i] = i;

function adopt(x, y, dx, dy) {
  const nx = x + dx, ny = y + dy;
  if (nx < 0 || ny < 0 || nx >= width || ny >= height) return;
  const candidate = nearest[ny * width + nx];
  if (candidate < 0) return;
  const distance = (i) => (i < 0 ? Infinity : (i % width - x) ** 2 + (Math.floor(i / width) - y) ** 2);
  const i = y * width + x;
  if (distance(candidate) < distance(nearest[i])) nearest[i] = candidate;
}
for (let y = 0; y < height; y++) {
  for (let x = 0; x < width; x++) for (const [dx, dy] of [[-1, 0], [-1, -1], [0, -1], [1, -1]]) adopt(x, y, dx, dy);
  for (let x = width - 1; x >= 0; x--) adopt(x, y, 1, 0);
}
for (let y = height - 1; y >= 0; y--) {
  for (let x = width - 1; x >= 0; x--) for (const [dx, dy] of [[1, 0], [1, 1], [0, 1], [-1, 1]]) adopt(x, y, dx, dy);
  for (let x = 0; x < width; x++) adopt(x, y, -1, 0);
}

const out = Buffer.alloc(pixels.length);
nearest.forEach((from, to) => pixels.copy(out, to * 3, from * 3, from * 3 + 3));

execFileSync('ffmpeg', ['-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', size, '-i', '-',
  '-c:v', 'libwebp', '-quality', '90', file('assets/ikarus.webp')], { input: out });
