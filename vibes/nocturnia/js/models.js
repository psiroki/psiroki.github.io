// Vehicle meshes, built from lofted cross-sections. x is forward, y up, z right.
// Materials: 0 paint, 1 glass, 2 rubber and trim, 3 headlight, 4 tail light, 5 metal.
class Mesh {
  v = [];
  tri(a, b, c, m) {
    const u = b.map((q, k) => q - a[k]), w = c.map((q, k) => q - a[k]);
    const n = [u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]];
    const l = Math.hypot(...n);
    if (l < 1e-9) return;
    for (const p of [a, b, c]) this.v.push(...p, m, n[0] / l, n[1] / l, n[2] / l);
  }
  quad(a, b, c, d, m) { this.tri(a, b, c, m); this.tri(a, c, d, m); }
  // Stations [x, yBottom, yTop, halfWidthBottom, halfWidthTop] from the nose backwards.
  loft(st, side, top = () => side) {
    const ring = ([x, y0, y1, w0, w1]) => [[x, y0, w0], [x, y1, w1], [x, y1, -w1], [x, y0, -w0]];
    for (let k = 0; k + 1 < st.length; k++) {
      const a = ring(st[k]), b = ring(st[k + 1]);
      for (let e = 0; e < 4; e++) this.quad(a[e], a[(e + 1) % 4], b[(e + 1) % 4], b[e], e === 1 ? top(k) : side);
    }
    const f = ring(st[0]), r = ring(st.at(-1));
    this.quad(f[3], f[2], f[1], f[0], side); this.quad(r[0], r[1], r[2], r[3], side);
  }
  box(x, y, z, sx, sy, sz, m) {
    const from = this.v.length, end = x => [x, y - sy / 2, y + sy / 2, sz / 2, sz / 2];
    this.loft([end(x + sx / 2), end(x - sx / 2)], m);
    for (let k = from; k < this.v.length; k += 7) this.v[k + 2] += z;
  }
  wheel(x, y, z, r, w, dir) {
    const N = 18, P = (k, q, zz) => [x + Math.cos(k / N * 6.2832) * q, y + Math.sin(k / N * 6.2832) * q, zz];
    const zo = z + dir * w / 2, zi = z - dir * w / 2, face = (a, b, c, d, m) => dir > 0 ? this.quad(d, c, b, a, m) : this.quad(a, b, c, d, m);
    for (let k = 0; k < N; k++) {
      face(P(k, r, zi), P(k, r, zo), P(k + 1, r, zo), P(k + 1, r, zi), 2);
      face(P(k, r, zo), P(k, r * .7, zo), P(k + 1, r * .7, zo), P(k + 1, r, zo), 2);
      if (k % 3) face(P(k, r * .7, zo), P(k, 0, zo + dir * .01), P(k + 1, 0, zo + dir * .01), P(k + 1, r * .7, zo), 5);
      else face(P(k, r * .7, zo - dir * .04), P(k, 0, zo - dir * .02), P(k + 1, 0, zo - dir * .02), P(k + 1, r * .7, zo - dir * .04), 2);
    }
  }
  done() { return new Float32Array(this.v); }
}

const WHEELS = [[1.32, 1], [1.32, -1], [-1.38, 1], [-1.38, -1]];

function coupe(wheels) {
  const m = new Mesh();
  m.loft([[2.25, .30, .47, .74, .72], [2.05, .22, .56, .92, .84], [1.75, .21, .67, .96, .88], [1.0, .20, .73, .97, .88], [.55, .20, .77, .97, .88],
    [-1.2, .20, .85, .98, .88], [-2.05, .26, .90, .95, .84], [-2.26, .42, .88, .88, .80]], 0);
  m.loft([[.95, .70, .74, .80, .78], [-.15, .76, 1.14, .84, .60], [-.85, .80, 1.16, .84, .60], [-1.95, .84, .91, .80, .70]], 1, k => k === 1 ? 0 : 1);
  for (const [x, s] of WHEELS) m.box(x, .37, s * .855, .80, .48, .25, 2);    // wheel arches
  m.box(2.17, .49, 0, .10, .045, 1.50, 3);
  m.box(-2.25, .74, 0, .06, .06, 1.62, 4);
  m.box(-2.20, .33, 0, .14, .14, 1.30, 2);
  m.box(-2.12, 1.0, 0, .26, .035, 1.55, 2);                                   // spoiler
  for (const s of [1, -1]) { m.box(-2.12, .94, s * .62, .10, .12, .04, 2); m.box(.42, .84, s * .90, .15, .11, .20, 0); }
  if (wheels) for (const [x, s] of WHEELS) m.wheel(x, .34, s * .87, .34, .26, s);
  return m.done();
}
function van() {
  const m = new Mesh();
  m.loft([[2.70, .30, .75, .90, .86], [2.55, .24, 1.0, .99, .92], [1.95, .22, 1.1, 1.02, .95], [-2.6, .22, 1.1, 1.02, .98], [-2.70, .3, 1.1, 1.0, .96]], 0);
  m.loft([[2.35, 1.02, 1.05, .93, .92], [1.45, 1.08, 2.0, .95, .84], [.75, 1.08, 2.06, .95, .85]], 1, k => k ? 0 : 1);
  m.loft([[.76, 1.08, 2.08, .97, .87], [-2.68, 1.08, 2.08, .98, .88]], 0);
  for (const x of [1.7, -1.7]) for (const s of [1, -1]) { m.box(x, .42, s * .90, .86, .54, .26, 2); m.wheel(x, .36, s * .92, .36, .26, s); }
  for (const s of [1, -1]) { m.box(2.66, .72, s * .68, .10, .12, .34, 3); m.box(-2.70, .95, s * .86, .06, .42, .14, 4); }
  return m.done();
}
function wheel() { const m = new Mesh(); m.wheel(0, 0, 0, .34, .26, 1); return m.done(); }

export const MODELS = { player: coupe(false), car: coupe(true), van: van(), wheel: wheel() };
export { WHEELS };
