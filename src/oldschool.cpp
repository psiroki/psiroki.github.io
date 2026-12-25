// First half: classic effects at a virtual 320x180, 5 bits per channel, as functions of (position, time).
#include "timeline.h"
#include "font.h"
#include "text.h"

NOINLINE f4 text(const char *s, f4 x, f4 y) {
  i4 xi = toi(vfloor(x)), yi = toi(vfloor(y));
  f4 r = F(0);
  if (!any((yi >= 0) & (yi < 8) & (xi >= 0))) return r;
  int n = 0;
  while (s[n]) n++;
  for (int k = 0; k < 4; k++) {
    int c = xi[k] >> 3;
    if (yi[k] >= 0 && yi[k] < 8 && c >= 0 && c < n) r[k] = FONT[s[c] - 32][yi[k]] >> (xi[k] & 7) & 1;
  }
  return r;
}
static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
// centred line, size = height of a glyph
I f4 centred(const char *s, f4 u, f4 v, float size) {
  float k = 8 / size;
  return text(s, u * k + slen(s) * 4.f, 4.f - v * k);
}

static v3 stars(f4 u, f4 v, float t) {
  f4 c = F(0);
  for (int i = 0; i < 14; i++) {
    float z = fract(i / 14.f - t * .22f), k = z * 9 + .4f;
    f4 x = u * k + i * 17.3f, y = v * k + i * 9.1f, fx = vfloor(x), fy = vfloor(y);
    f4 h = hash(fx, fy), h2 = hash(fx + 91.f, fy);
    f4 dx = x - fx - .2f - .6f * h, dy = y - fy - .2f - .6f * h2;
    float r = (.005f + .014f * (1 - z) * (1 - z)) * k;
    c = vmax(c, sel((dx * dx + dy * dy < r * r) & (h2 > .8f), F((1 - z) * minf(1, z * 8)), F(0)));
  }
  return {c * .85f, c * .92f, c};
}

static v3 boot(f4 u, f4 v, float t) {
  if (t >= 5) {
    v3 c = stars(u, v, t) * smooth(5, 5.6f, t);
    f4 m = centred(PRESENTS, u, v, .1778f) * (smooth(5.4f, 5.7f, t) - smooth(7.4f, 7.8f, t));
    return c + v3{m * .4f, m, m * .7f};
  }
  f4 m = F(0);
  int budget = (int)((t - .9f) * 42), row = 0; // characters typed so far
  for (const char *s : BOOT) {
    int n = slen(s);
    f4 x = (u + 1.6f) * 90.f, y = (.8f - v) * 90.f - row * 12.f;
    if (budget > 0) m = vmax(m, sel(x < budget * 8.f, text(s, x, y), F(0)));
    if (budget >= 0 && (budget < n || row == 7) && fract(t * 3) < .6f) {
      f4 cx = x - minf(budget, n) * 8.f;
      m = sel((cx >= 0.f) & (cx < 7.f) & (y >= 0.f) & (y < 8.f), F(1), m);
    }
    budget -= n; row++;
  }
  m = m * (1 - smooth(4.7f, 5, t)) + .035f;
  return {m * .25f, m, m * .45f};
}

static v3 plasma(f4 u, f4 v, float t) {
  f4 a = vsin(u * 2.3f + t) + vsin((v * 2.f + t) * 1.3f) + vsin((u + v) * 1.9f + t * .7f);
  f4 x = u + .7f * sinf_(t * .6f), y = v + .6f * cosf_(t * .8f);
  a = a + vsin(vsqrt(x * x + y * y + .1f) * 6.f - t * 2);
  return pal(a * .17f + t * .06f, 0, .22f, .55f);
}

static v3 copper(f4 u, f4 v, float t) {
  float l = t - T_COPPER;
  v3 c = plasma(u, v, t) * (.12f + .6f * smooth(7.7f, 8.3f, l));
  for (int i = 0; i < 9; i++) {
    f4 d = vabs(v - .1f - .62f * sinf_(t * 1.9f + i * .33f)) * 13.f;
    f4 k = sat(1.f - d * d);
    v3 bar = pal(F(i * .11f + t * .1f), 0, .15f, .4f) * k + V(1, 1, 1) * (sat(k - .75f) * 2.f);
    // half of the bars pass behind the plasma's bright phase
    c = mix(c, bar, sat(k * 3.f) * (1 - smooth(7.7f, 8.3f, l)));
  }
  // logo: each scanline wobbles; solid at the hits
  float wob = .02f + .10f * (1 - smooth(0, 1.5f, l)) + .05f * kick_env(t);
  f4 x = u + vsin(v * 7.f + t * 5) * wob, y = v - .22f + .05f * sinf_(t * 2);
  float sz = .3556f; // 4x glyphs
  f4 sh = centred(TITLE, x - .03f, y + .03f, sz), m = centred(TITLE, x, y, sz);
  c = c * (1.f - .75f * sh);
  v3 metal = mix(V(.25f, .45f, 1), V(1, 1, 1), sat(.5f + y * 5.f));
  metal = sel(y < 0.f, mix(V(.5f, .1f, .4f), V(1, .75f, .3f), sat(-y * 6.f)), metal);
  c = mix(c, metal, m);
  // sine scroller
  float k = 45; // 2x glyphs
  f4 sx = (u - 1.8f) * k + l * 100.f, sy = 4.f - (v + .62f + vsin(u * 2.6f + t * 3) * .14f) * k;
  c = c * (1.f - .8f * text(SCROLLER, sx - 1.f, sy - 1.f));
  return mix(c, pal(v * 1.5f + u * .2f + t * .3f, .1f, .25f, .5f) * .5f + V(.5f, .5f, .5f), text(SCROLLER, sx, sy));
}

I f4 xortex(f4 x, f4 y) { // 0..1, period 1
  i4 a = toi(vfract(x) * 32.f), b = toi(vfract(y) * 32.f);
  return tof(a ^ b) * (1.f / 32);
}

static v3 roto(f4 u, f4 v, float t) {
  float l = t - T_ROTO, a = l * .7f + sinf_(l * .9f), z = 1.75f + .95f * sinf_(l * .8f) - .25f * kick_env(t);
  f4 x = u + .4f * sinf_(l), y = v;
  rot(x, y, a);
  x = x * z + l * .3f; y = y * z;
  f4 cx = vfloor(x), cy = vfloor(y), lx = x - cx, ly = y - cy;
  i4 odd = ((toi(cx) + toi(cy)) & 1) == 0;
  f4 id = hash(cx, cy);
  v3 bg = pal(xortex(x, y) * .35f + id * .3f + t * .1f, .55f, .7f, .95f);
  bg = sel(odd, bg, V(.10f, .06f, .2f) + bg * .25f);
  f4 edge = vmin(vmin(lx, 1.f - lx), vmin(ly, 1.f - ly));
  bg = bg * (.45f + .55f * sat(edge * 14.f));
  f4 m = text("64K", (lx - .5f) * 30.f + 12.f, (.5f - ly) * 30.f + 4.f);
  return mix(bg, sel(odd, V(1, 1, .85f), V(1, .35f, .55f)), m);
}

static v3 tunnel(f4 u, f4 v, float t) {
  float l = t - T_TUNNEL;
  u = u + .45f * sinf_(l * .9f); v = v + .3f * sinf_(l * 1.3f);
  f4 r = vsqrt(u * u + v * v) + .02f, d = .6f / r;
  f4 a = vatan2(v, u) * (1 / TAU) + d * .06f * sinf_(l * .7f) + l * .05f, z = d + l * 2.2f;
  f4 tx = xortex(a * 3.f, z * .5f);
  v3 c = pal(tx * .3f + z * .05f, .5f, .62f, .85f) * (.35f + .65f * tx);
  // seams, and a ring of light running down the tube on every beat
  f4 sa = vabs(vfract(a * 12.f) - .5f), sz = vabs(vfract(z * 2.f) - .5f);
  c = c * (.4f + .6f * sat((.5f - vmax(sa, sz)) * 9.f));
  f4 ring = sat(1.f - vabs(d - fract(t / BEAT) * 7.f) * 1.4f);
  c += V(1, .5f, .9f) * (ring * .8f);
  return c * sat(r * 1.9f - .08f);
}

static v3 meta(f4 u, f4 v, float t) {
  f4 s = F(0), gx = F(0), gy = F(0);
  for (int i = 0; i < 7; i++) {
    f4 x = u - 1.2f * sinf_(t * (.5f + i * .13f) + i * 2.1f), y = v - .7f * cosf_(t * (.7f + i * .11f) + i * 1.3f);
    f4 q = (.055f + .012f * i + .03f * kick_env(t)) / (x * x + y * y + .008f);
    s = s + q; gx = gx + x * q * q; gy = gy + y * q * q;
  }
  f4 g = 1.f / vsqrt(gx * gx + gy * gy + 1e-6f), in = step01(.93f, 1.02f, s);
  f4 dome = sat(1.7f / (s + .2f)); // 1 near the rim, small in the middle
  f4 nx = gx * g * dome, ny = gy * g * dome, nz = vsqrt(sat(1.f - nx * nx - ny * ny) + .02f);
  f4 dif = sat(nx * -.5f + ny * .6f + nz * .62f), sp = dif * dif; sp = sp * sp; sp = sp * sp; sp = sp * sp;
  v3 ball = pal(s / (s + 2.f) * .5f + u * .15f + t * .1f, .95f, .2f, .45f) * (.2f + .9f * dif) + V(1, 1, 1) * sp;
  // background: contour lines of the same field
  f4 ln = vfract(s * 9.f - t);
  v3 bg = V(.05f, .04f, .16f) + v3{s * .22f, s * .05f, s * .30f} * (.45f + .55f * step01(.42f, .5f, ln));
  return mix(bg, ball, in);
}

static v3 glenz(f4 u, f4 v, float t) {
  float l = t - T_GLENZ;
  // backdrop: rolling checkerboard under a gradient
  f4 hy = -.35f - v, z = .5f / vmax(hy, F(.01f));
  i4 ck = ((toi(vfloor(u * z * 1.6f + l)) + toi(vfloor(z * 2.f + l * 3))) & 1) == 0;
  v3 c = mix(V(.03f, .02f, .12f), V(.45f, .12f, .4f), sat(.75f - v * .8f));
  c = sel(hy > 0.f, sel(ck, V(.55f, .2f, .65f), V(.12f, .05f, .25f)) * sat(hy * 2.6f), c);
  // tetrakis hexahedron: 24 faces, normals are the permutations of (0,1,2)
  float bounce = absf(sinf_(l * PI)) * .22f, size = (.95f + .1f * kick_env(t)) * smooth(-.2f, .8f, l);
  v3 ro = {F(0), F(-.05f - bounce), F(-4)}, rd = {u, v, F(2.1f)};
  v3 *q[] = {&ro, &rd};
  for (v3 *p : q) { rot(p->x, p->z, l * 1.1f); rot(p->y, p->z, l * .8f); rot(p->x, p->y, l * .5f); }
  const f4 *o = &ro.x, *d = &rd.x;
  f4 tn = F(-1e9f), tf = F(1e9f), cn = F(0), cf = F(0), ln = F(0), lf = F(0);
  for (int i = 0; i < 12; i++) {
    int a = i % 3, odd = i / 3 & 1;
    int b = (a + 1 + odd) % 3; // one component 1, another 2
    float sg = i >= 6 ? -1.f : 1.f;
    f4 nd = d[a] * sg + d[b] * 2.f, no = o[a] * sg + o[b] * 2.f;
    nd = sel(vabs(nd) < 1e-5f, F(1e-5f), nd);
    f4 h = F(size * 2), inv = 1.f / nd, ad = vabs(inv);
    f4 mid = -no * inv, near = mid - h * ad, far = mid + h * ad;
    f4 lit = vabs(nd) * .22f;
    i4 m = near > tn; tn = sel(m, near, tn); cn = sel(m, F(odd), cn); ln = sel(m, lit, ln);
    m = far < tf; tf = sel(m, far, tf); cf = sel(m, F(odd), cf); lf = sel(m, lit, lf);
  }
  i4 hit = tn < tf;
  v3 red = V(1, .16f, .22f), white = V(.95f, .95f, 1);
  v3 g = c * .35f + mix(red, white, cf) * (.1f + .35f * lf) + mix(red, white, cn) * (.1f + .75f * ln);
  return sel(hit, g, c);
}

static v3 greets(f4 u, f4 v, float t) {
  float l = t - T_GREETS;
  v3 c = stars(u, v, -t * .6f);
  int row = 0;
  for (const char *s : GREETS) {
    float y0 = -1.15f - row * .21f + l * .74f;
    f4 y = v - y0;
    if (any(vabs(y) < .12f)) {
      f4 m = centred(s, u + vsin(v * 3.f + t * 2) * .02f, y, .1778f);
      c = mix(c, pal(v * .5f + t * .15f, .0f, .2f, .5f) * .55f + V(.45f, .45f, .45f), m * step01(1, .7f, vabs(v)));
    }
    row++;
  }
  return c;
}

v3 oldschool(f4 u, f4 v, float t, float scan) {
  f4 py = v * 90.f;
  // tube power-on and power-off: a line that opens, a line that collapses to a dot
  float open = smooth(.25f, .6f, t) * (1 - smooth(T_OFF, T_OFF + .16f, t)) + .012f;
  float wide = smooth(0, .22f, t) * (1 - smooth(T_OFF + .14f, T_OFF + .5f, t));
  f4 ou = u, ov = v;
  v = v / minf(open, 1); u = u / maxf(wide, .004f);
  i4 off = (vabs(v) > 1.02f) | (vabs(u) > 1.8f);
  u = (vfloor(u * 90.f) + .5f) * (1 / 90.f);
  v = (vfloor(v * 90.f) + .5f) * (1 / 90.f);
  v3 c = t < T_COPPER   ? boot(u, v, t)
         : t < T_ROTO   ? copper(u, v, t)
         : t < T_TUNNEL ? roto(u, v, t)
         : t < T_META   ? tunnel(u, v, t)
         : t < T_GLENZ  ? meta(u, v, t)
         : t < T_GREETS ? glenz(u, v, t)
                        : greets(u, v, t);
  // 15-bit colour with ordered dither
  i4 xi = toi(vfloor(u * 90.f)), yi = toi(vfloor(v * 90.f));
  f4 di = (tof(((xi ^ yi) & 1) * 2 + (yi & 1)) + .5f) * .25f;
  c = {vfloor(sat(c.x) * 31.f + di) * (1 / 31.f), vfloor(sat(c.y) * 31.f + di) * (1 / 31.f),
       vfloor(sat(c.z) * 31.f + di) * (1 / 31.f)};
  if (open < .95f) {
    float hot = (1 - open) * (t > T_OFF ? 1 - smooth(T_OFF + .3f, T_OFF + .8f, t) : 1);
    c = sel(off, V(0, 0, 0), c + V(.8f, 1, .9f) * hot);
    f4 r = ou * ou + ov * ov * 6.f;
    if (t > T_OFF) c += V(.7f, 1, .85f) * (vexp(-r * 260.f) * hot);
  }
  // visible scanlines
  f4 s = 1.f - scan * .28f * sel(vfract(py) < .5f, F(1), F(0));
  return c * s;
}
