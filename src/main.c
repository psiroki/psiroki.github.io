// Frame setup, camera, packet raymarcher, band renderer.
#include "rt.h"
int W = 640, H = 360;
float T, L, beat, rayx, rayy, rayk;
f4 M; V ro;
f4 acc[MAXW * MAXH];
static unsigned short hdr[MAXW * MAXH * 4];
static P3 eye, bx, by, bz;
static float fov;
static const Scene *sc;

EXPORT(init) void init(int w, int h) { W = w; H = h; }
EXPORT(hdr_ptr) void *hdr_ptr(void) { return hdr; }
EXPORT(duration) float duration(void) { return END; }

static P3 nrm1(P3 a) { float k = 1 / sqf(a.x * a.x + a.y * a.y + a.z * a.z); return (P3){a.x * k, a.y * k, a.z * k}; }
static P3 cross1(P3 a, P3 b) { return (P3){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
void cam(P3 e, P3 at, float f, float roll) {
  eye = e; fov = f;
  bz = nrm1((P3){at.x - e.x, at.y - e.y, at.z - e.z});
  bx = nrm1(cross1(bz, (P3){sinf_(roll), cosf_(roll), 0}));
  by = cross1(bx, bz);
  ro = vf(e.x, e.y, e.z);
}
int project(P3 p, float *sx, float *sy, float *z) {
  p.x -= eye.x; p.y -= eye.y; p.z -= eye.z;
  float d = p.x * bz.x + p.y * bz.y + p.z * bz.z;
  if (d < .05f) return 0;
  float k = fov / d * H * .5f;
  *sx = W * .5f + (p.x * bx.x + p.y * bx.y + p.z * bx.z) * k;
  *sy = H * .5f - (p.x * by.x + p.y * by.y + p.z * by.z) * k;
  *z = d;
  return 1;
}
static V ray(f4 px, f4 py) {
  return nrm(v3(bx.x * px + by.x * py + bz.x * fov, bx.y * px + by.y * py + bz.y * fov,
                bx.z * px + by.z * py + bz.z * fov));
}
void begin(float t) {
  T = clampf(t, 0, END - .001f);
  int i = NSCENES - 1;
  while (T < scenes[i].start) i--;
  sc = &scenes[i]; L = T - sc->start;
  beat = expf_(-6 * (T * 2 - flf(T * 2)));
  rayk = rayx = rayy = 0;
  sc->setup();
}
void splat(float x, float y, float r, f4 col, int y0, int y1) {
  int a = (int)fmax_(flf(y - r) + 1, y0), b = (int)fmin_(flf(y + r), y1 - 1);
  int c = (int)fmax_(flf(x - r) + 1, 0), d = (int)fmin_(flf(x + r), W - 1);
  float k = 1 / (r * r);
  for (int j = a; j <= b; j++) for (int i = c; i <= d; i++) {
    float w = 1 - ((i - x) * (i - x) + (j - y) * (j - y)) * k;
    if (w > 0) acc[j * W + i] += col * (w * w);
  }
}
NI V normal(Map m, V p, float e) {
  V n = vf(0, 0, 0);
  for (int i = 0; i < 4; i++) {
    float x = i == 0 || i == 3 ? 1 : -1, y = i >= 2 ? 1 : -1, z = i & 1 ? 1 : -1;
    // tetrahedron corners
    n = mad(n, vf(x, y, z), m(v3(p.x + x * e, p.y + y * e, p.z + z * e)));
  }
  return nrm(n);
}
NI f4 shadow(Map m, V p, V l, f4 dist, float k) {
  f4 r = F(1), t = F(.04f);
  for (int i = 0; i < 18; i++) {
    f4 d = m(mad(p, l, t));
    i4 on = t < dist;
    r = sel(on, mn(r, d * k / t), r);
    t += cl(d, .03f, .5f);
    if (!any(on & (r > .01f))) break;
  }
  return sat(r);
}
NI f4 ao(Map m, V p, V n) {
  f4 o = F(0); float s = 1;
  for (int i = 1; i < 5; i++) {
    float h = .07f * i * i * .6f;
    o += (h - m(mad(p, n, F(h)))) * s; s *= .6f;
  }
  return sat(1 - 1.4f * o);
}
NI f4 march(Map m, V o, V rd, f4 t, int steps) {
  i4 live = t < FAR;
  while (steps--) {
    f4 d = m(mad(o, rd, t));
    live &= (d > .0012f * t) & (t < FAR);
    if (!any(live)) break;
    t = sel(live, t + d, t);
  }
  return t;
}
f4 glow(V rd, f4 t, float x, float y, float z) {
  V q = v3(ro.x - x, ro.y - y, ro.z - z);
  f4 b = dot(q, rd), h = sq(mx(dot(q, q) - b * b, F(1e-4f)));
  return (vatan((t + b) / h) - vatan(b / h)) / h;
}
f4 stars(V rd) {
  V q = mul(rd, F(70)); V c = v3(fl(q.x), fl(q.y), fl(q.z));
  f4 h = hash(c.x + c.y * 271 + c.z * 7919 + 1e5f);
  q = v3(q.x - c.x - .5f, q.y - c.y - .5f, q.z - c.z - .5f);
  f4 s = sat(1 - dot(q, q) * 6);
  return sel(h > .975f, s * s * (h - .97f) * 60 * (.7f + .3f * vsin(T * 3 + h * 9000)), F(0));
}
static const unsigned char pal[][3] = {
  {112, 96, 78},   // 0 earth
  {225, 170, 130}, // 1 skin
  {28, 62, 170},   // 2 Marian blue
  {225, 220, 210}, // 3 white linen
  {140, 85, 40},   // 4 Joseph's mantle
  {92, 60, 36},    // 5 wood
  {205, 160, 70},  // 6 straw
  {105, 62, 38},   // 7 ox
  {120, 112, 108}, // 8 ass, camel
  {255, 190, 70},  // 9 gold
  {45, 118, 45},   // 10 fir
  {90, 24, 130},   // 11 violet
  {235, 110, 140}, // 12 rose
  {140, 14, 20},   // 13 red
  {185, 170, 150}, // 14 stone
  {150, 115, 80},  // 15 sand
};
V palette(f4 m) {
  V r;
  for (int i = 0; i < 4; i++) {
    const unsigned char *c = pal[(int)m[i] & 15];
    r.x[i] = c[0]; r.y[i] = c[1]; r.z[i] = c[2];
  }
  V c = mul(r, F(1 / 255.f));
  return mulv(c, c); // approximately linear
}
#define BL 8
EXPORT(render) void render(float t, int y0, int y1) {
  begin(t);
  const float s = 2.f / H, x0 = -(W - 1) * .5f, h0 = (H - 1) * .5f;
  for (int y = y0; y < y1; y += BL) {
    for (int x = 0; x < W; x += BL * 4) {
      f4 start = F(.05f);
      if (sc->map) { // coarse cone march, one lane per 8x8 block
        V rd = ray(((float)x + 3.5f + x0 + (f4){0, BL, BL * 2, BL * 3}) * s, F((h0 - y - 3.5f) * s));
        float rad = 5.7f * s / fov;
        i4 live = start < FAR;
        for (int i = 0; i < 48; i++) {
          f4 d = sc->map(mad(ro, rd, start)) - start * rad;
          live &= (d > .01f) & (start < FAR);
          if (!any(live)) break;
          start = sel(live, start + d, start);
        }
      }
      for (int j = y; j < y + BL && j < y1; j++)
        for (int b = 0; b < 4; b++) for (int k = 0; k < BL; k += 4) {
          int i = x + b * BL + k;
          f4 px = ((float)i + (f4){0, 1, 2, 3} + x0) * s, py = F((h0 - j) * s);
          V c;
          if (sc->map) {
            V rd = ray(px, py);
            c = sc->shade(rd, march(sc->map, ro, rd, F(start[b]), 90));
          } else c = sc->shade(v3(px, py, F(0)), F(0));
          for (int l = 0; l < 4; l++) acc[j * W + i + l] = (f4){c.x[l], c.y[l], c.z[l], 0};
        }
    }
  }
  if (sc->over) sc->over(y0, y1);
  for (int i = y0 * W; i < y1 * W; i++) { // square-root encoded 16-bit
    i4 v = toi(sq(cl(acc[i], 0, 60)) * 8192);
    for (int l = 0; l < 4; l++) hdr[i * 4 + l] = v[l];
  }
}
