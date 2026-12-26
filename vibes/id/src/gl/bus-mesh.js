// Builds the bus from the paper cutout: the side outline extruded across the
// width, with wheel arches cut out, and four separate wheels.
//
// Origin: on the ground, midway between the axles. Front is -Z, right is +X.

import {
  TEXTURE_SIZE, METERS_PER_PIXEL as M, BODY, SIDE_Y, ROOF, BROW, WINDSCREEN, NOSE,
  REAR_WINDOW, TAIL, WHEEL, ARCH,
} from './bus-layout.js';
import { cross, normalize, sub } from '../math.js';

/** position 3, normal 3, uv 2, colour 4 (alpha: 1 = texture, 0 = plain colour) */
export const FLOATS_PER_VERTEX = 12;

const HALF_WIDTH = 1.25;
const TYRE_WIDTH = 0.34;
const WHEEL_SEGMENTS = 32;
const ARCH_SEGMENTS = 16;
const TEXTURED = [1, 1, 1, 1];
const UNDERSIDE = [0.028, 0.028, 0.032, 0];
const TYRE = [0.022, 0.022, 0.024, 0];

const groundH = WHEEL.hubHeight - WHEEL.radius;
const middleX = (WHEEL.rear + WHEEL.front) / 2;
const toZ = (x) => (middleX - x) * M;
const toY = (h) => (h - groundH) * M;
const uv = (x, y) => [x / TEXTURE_SIZE[0], y / TEXTURE_SIZE[1]];

export const BUS_SIZE = {
  halfWidth: HALF_WIDTH,
  frontZ: toZ(BODY.front),
  backZ: toZ(BODY.back),
  height: toY(BODY.roof),
  wheelbase: (WHEEL.front - WHEEL.rear) * M,
};

function interpolate(line, x) {
  for (let i = 1; i < line.length; i++) {
    const [x0, h0] = line[i - 1], [x1, h1] = line[i];
    if (x <= x1) return h0 + ((h1 - h0) * (x - x0)) / (x1 - x0);
  }
  return line[line.length - 1][1];
}

function archOutline(centre) {
  const points = [];
  for (let i = 0; i <= ARCH_SEGMENTS; i++) {
    const a = Math.PI * (1 - i / ARCH_SEGMENTS);
    const c = Math.cos(a), s = Math.max(0, Math.sin(a));
    const power = 2 / ARCH.roundness;
    points.push([
      centre + ARCH.halfWidth * Math.sign(c) * Math.abs(c) ** power,
      ARCH.height * (i === ARCH_SEGMENTS ? 0 : s ** power),
    ]);
  }
  return points;
}

/** Bottom edge of the body including the arches. */
function bottomOutline() {
  const [tail, rearFlat, frontFlat, nose] = BODY.bottom;
  return [tail, rearFlat, ...archOutline(WHEEL.rear), ...archOutline(WHEEL.front), frontFlat, nose];
}

export function buildBus() {
  const data = [];

  const vertex = (p, n, t, colour) => data.push(...p, ...n, ...t, ...colour);

  /** Corners counter-clockwise seen from outside. */
  function quad(corners, uvs, colour) {
    const [a, b, c, d] = corners;
    // The diagonals give a usable normal even if two corners coincide.
    const n = normalize(cross(sub(c, a), sub(d, b)));
    for (const i of [0, 1, 2, 0, 2, 3]) vertex(corners[i], n, uvs[i], colour);
  }

  const noUv = [[0, 0], [0, 0], [0, 0], [0, 0]];
  const R = HALF_WIDTH, L = -HALF_WIDTH;

  // Sides, as vertical strips between the bottom and top edges.
  const bottom = bottomOutline();
  const breaks = [...new Set([...bottom, ...BODY.top].map(([x]) => x))].sort((a, b) => a - b);
  for (let i = 1; i < breaks.length; i++) {
    const x0 = breaks[i - 1], x1 = breaks[i];
    const b0 = interpolate(bottom, x0), b1 = interpolate(bottom, x1);
    const t0 = interpolate(BODY.top, x0), t1 = interpolate(BODY.top, x1);
    const outline = [[x0, b0], [x1, b1], [x1, t1], [x0, t0]];
    quad(outline.map(([x, h]) => [R, toY(h), toZ(x)]),
      outline.map(([x, h]) => uv(x, SIDE_Y.right(h))), TEXTURED);
    outline.reverse();
    quad(outline.map(([x, h]) => [L, toY(h), toZ(x)]),
      outline.map(([x, h]) => uv(x, SIDE_Y.left(h))), TEXTURED);
  }

  // Underside, following the arches, so they double as wheel wells.
  for (let i = 1; i < bottom.length; i++) {
    const [x0, h0] = bottom[i - 1], [x1, h1] = bottom[i];
    quad([
      [L, toY(h0), toZ(x0)], [R, toY(h0), toZ(x0)], [R, toY(h1), toZ(x1)], [L, toY(h1), toZ(x1)],
    ].reverse(), noUv, UNDERSIDE);
  }

  // A wall along the middle, so you can't see through from one arch to the other.
  for (const centre of [WHEEL.rear, WHEEL.front]) {
    const arch = archOutline(centre);
    for (let i = 1; i < arch.length; i++) {
      const [x0, h0] = arch[i - 1], [x1, h1] = arch[i];
      const wall = [[x0, 0], [x1, 0], [x1, h1], [x0, h0]].map(([x, h]) => [0, toY(h), toZ(x)]);
      quad(wall, noUv, UNDERSIDE);
      quad([...wall].reverse(), noUv, UNDERSIDE);
    }
  }

  // Roof.
  const [tailTop, roofBack, roofFront, browFront, screenBottom] = BODY.top;
  quad([
    [L, toY(roofBack[1]), toZ(roofBack[0])], [R, toY(roofBack[1]), toZ(roofBack[0])],
    [R, toY(roofFront[1]), toZ(roofFront[0])], [L, toY(roofFront[1]), toZ(roofFront[0])],
  ], [
    uv(ROOF.x[0], ROOF.left), uv(ROOF.x[0], ROOF.right),
    uv(ROOF.x[1], ROOF.right), uv(ROOF.x[1], ROOF.left),
  ], TEXTURED);

  // Faces across the front: upper edge, lower edge, picture.
  const noseBottom = BODY.bottom[3], tailBottom = BODY.bottom[0];
  for (const [upper, lower, art] of [
    [roofFront, browFront, BROW], [browFront, screenBottom, WINDSCREEN], [screenBottom, noseBottom, NOSE],
  ]) {
    quad([
      [R, toY(lower[1]), toZ(lower[0])], [L, toY(lower[1]), toZ(lower[0])],
      [L, toY(upper[1]), toZ(upper[0])], [R, toY(upper[1]), toZ(upper[0])],
    ], [
      uv(art.right, art.bottom), uv(art.left, art.bottom), uv(art.left, art.top), uv(art.right, art.top),
    ], TEXTURED);
  }

  // And across the back.
  for (const [upper, lower, art] of [[roofBack, tailTop, REAR_WINDOW], [tailTop, tailBottom, TAIL]]) {
    quad([
      [L, toY(lower[1]), toZ(lower[0])], [R, toY(lower[1]), toZ(lower[0])],
      [R, toY(upper[1]), toZ(upper[0])], [L, toY(upper[1]), toZ(upper[0])],
    ], [
      uv(art.left, art.bottom), uv(art.right, art.bottom), uv(art.right, art.top), uv(art.left, art.top),
    ], TEXTURED);
  }

  const body = { first: 0, count: data.length / FLOATS_PER_VERTEX };

  // Wheels, each around its own centre so it can spin and steer.
  const wheels = [];
  const radius = WHEEL.radius * M;
  for (const side of ['left', 'right']) {
    const out = side === 'right' ? 1 : -1;
    for (const axle of ['rear', 'front']) {
      const first = data.length / FLOATS_PER_VERTEX;
      const [artX, artY] = WHEEL.art[side][axle];
      const outer = (TYRE_WIDTH / 2) * out;
      const rim = (i) => {
        const a = (i / WHEEL_SEGMENTS) * 2 * Math.PI * out;
        return [Math.cos(a), Math.sin(a)]; // towards the front, up
      };
      const at = (x, [f, u]) => [x, u * radius, -f * radius];
      const art = ([f, u]) => uv(artX + f * WHEEL.textureRadius,
        artY - u * WHEEL.textureRadius * out);
      const flat = [0, 0];
      for (let i = 0; i < WHEEL_SEGMENTS; i++) {
        const p = rim(i), q = rim(i + 1);
        // Outer face with the picture, inner face plain.
        for (const r of [[0, 0], p, q]) vertex(at(outer, r), [out, 0, 0], art(r), TEXTURED);
        for (const r of [[0, 0], q, p]) vertex(at(-outer, r), [-out, 0, 0], flat, TYRE);
        // Tread, smooth-shaded.
        for (const [x, r] of [[outer, p], [-outer, p], [-outer, q], [outer, p], [-outer, q], [outer, q]]) {
          vertex(at(x, r), [0, r[1], -r[0]], flat, TYRE);
        }
      }
      wheels.push({
        first,
        count: data.length / FLOATS_PER_VERTEX - first,
        steers: axle === 'front',
        // Outer face a touch proud of the body, like the painted ones.
        position: [out * (HALF_WIDTH + 0.02 - TYRE_WIDTH / 2), radius, toZ(WHEEL[axle])],
      });
    }
  }

  return { vertices: new Float32Array(data), body, wheels, wheelRadius: radius };
}
