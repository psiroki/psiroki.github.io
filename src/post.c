// Compositor: text, bloom, god rays, tone mapping, edge smoothing, grain.
#include "rt.h"
void begin(float t);
extern void *hdr_ptr(void);
static unsigned out[MAXW * MAXH];
#define BW (MAXW / DS)
#define BH (MAXH / DS + 1)
static f4 b0[BW * BH], b1[BW * BH], b2[BW * BH], rays[BW * BH];
static float lum[MAXW * MAXH];
EXPORT(out_ptr) void *out_ptr(void) { return out; }

static void blur(f4 *d, const f4 *s, int w, int h, int step, int stride, int n) {
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
    int p = stride == 1 ? x : y; f4 a = F(0); float ws = 0;
#ifdef PREVIEW // same shape, three times the pixels, every tap taken
    int R = 5 * 3 * step;
    for (int k = -R; k <= R; k++) {
      int q = p + k; float g = R * R - k * k;
#else
    for (int k = -4; k <= 4; k++) {
      int q = p + k * step; float g = 25 - k * k;
#endif
      q = q < 0 ? 0 : q >= n ? n - 1 : q; ws += g;
      a += s[y * w + x + (q - p) * stride] * g;
    }
    d[y * w + x] = a * (1 / ws);
  }
}
static f4 bil(const f4 *s, float x, float y, int w, int h) {
  x = clampf(x, 0, w - 1.01f); y = clampf(y, 0, h - 1.01f);
  int i = (int)x, j = (int)y; const f4 *p = s + j * w + i;
  f4 fx = F(x - i);
  return mix(mix(p[0], p[1], fx), mix(p[w], p[w + 1], fx), F(y - j));
}
static float cutfade(void) { // black at the ends, soft flash or dip on scene cuts
  float k = sstf(0, 3, T) * (1 - sstf(END - 4, END - .3f, T));
  for (int i = 1; i < NSCENES; i++) {
    float d = T - scenes[i].start;
    if (i != 3) k *= d < 0 ? sstf(0, .7f, -d) : sstf(0, .9f, d);
  }
  return k;
}
EXPORT(composite) void composite(float t) {
  begin(t);
  const unsigned short *in = hdr_ptr();
  int w = W / DS, h = H / DS;
  for (int i = 0; i < W * H; i++) {
    f4 v = (f4){in[i * 4], in[i * 4 + 1], in[i * 4 + 2], 0} * (1 / 8192.f);
    acc[i] = v * v;
  }
  draw_text();
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
    f4 a = F(0);
    for (int j = 0; j < DS; j++) for (int i = 0; i < DS; i++) a += mn(acc[(y * DS + j) * W + x * DS + i], F(12));
    b0[y * w + x] = a * (1.f / (DS * DS));
  }
  if (rayk > 0) {
    float cx = (rayx * H * .5f + W * .5f) / DS, cy = (H * .5f - rayy * H * .5f) / DS;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
      float dx = (cx - x) / (28 * FINE), dy = (cy - y) / (28 * FINE), k = 1;
      float u = x + dx * hashf(x + y * 331), v = y + dy * hashf(x + y * 331 + 7);
      f4 a = F(0);
      for (int i = 0; i < 26 * FINE; i++, u += dx, v += dy, k *= RAYFADE) a += mx(bil(b0, u, v, w, h) - .25f, F(0)) * k;
      rays[y * w + x] = a * (rayk / (20 * FINE));
    }
  }
  blur(b1, b0, w, h, 1, 1, w); blur(b2, b1, w, h, 1, w, h);
  blur(b1, b2, w, h, 3, 1, w); blur(b0, b1, w, h, 3, w, h);
  float fade = cutfade(), flash = 0;
  for (int i = 3; i < 4; i++) { float d = T - scenes[i].start; if (d >= 0) flash += expf_(-d * 3.f) * 2; }
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
    float u = (x - (DS - 1) * .5f) * (1.f / DS), v = (y - (DS - 1) * .5f) * (1.f / DS);
    f4 c = acc[y * W + x] + bil(b2, u, v, w, h) * .22f + bil(b0, u, v, w, h) * .28f;
    if (rayk > 0) c += bil(rays, u, v, w, h);
    float dx = (x - W * .5f) / W, dy = (y - H * .5f) / W;
    c = (c + (f4){1, .93f, .8f, 0} * flash) * (fade * (1.05f - 1.5f * (dx * dx + dy * dy)));
    c = (c * (2.51f * c + .03f)) / (c * (2.43f * c + .59f) + .14f);
    c = sq(sat(c));
    acc[y * W + x] = c;
    lum[y * W + x] = c[0] * .3f + c[1] * .6f + c[2] * .1f;
  }
  unsigned seed = (unsigned)(T * 60) * 7919;
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
    int i = y * W + x; f4 c = acc[i];
    if (x && y && x < W - 1 && y < H - 1) { // blend stair-steps toward the steepest neighbour
      float m = lum[i], a[4] = {lum[i - W], lum[i + W], lum[i - 1], lum[i + 1]};
      float lo = m, hi = m, g = 0; int best = 0;
      const int o[4] = {-W, W, -1, 1};
      for (int k = 0; k < 4; k++) {
        lo = fmin_(lo, a[k]); hi = fmax_(hi, a[k]);
        float d = __builtin_fabsf(a[k] - m);
        if (d > g) g = d, best = k;
      }
      if (hi - lo > .05f) {
        float s = clampf(__builtin_fabsf((a[0] + a[1] + a[2] + a[3]) * .25f - m) / (hi - lo), 0, 1);
        c = mix(c, acc[i + o[best]], F(s * .75f));
      }
    }
    seed = seed * 1664525 + 1013904223;
    c = c * 255 + ((seed >> 16) * (1 / 65536.f) - .5f) * GRAIN + .5f;
    i4 q = toi(cl(c, 0, 255));
    out[i] = q[0] | q[1] << 8 | q[2] << 16 | 255u << 24;
  }
}
