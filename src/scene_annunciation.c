// Stained glass, drawn with 2D distance fields and assembled from Voronoi shards.
#include "sdf.h"
static V col; static f4 lead;
static NI void pane(f4 d, unsigned c) { col = selv(d < 0, rgb(c), col); lead = mn(lead, ab(d)); }
static NI void limb(V p, float ax, float ay, float bx, float by, float r0, float r1, unsigned c) {
  pane(caps(p, ax, ay, 0, bx, by, 0, r0, r1), c);
}
static const struct { signed char ax, ay, bx, by; unsigned char r0, r1; unsigned c; } art[] = { // hundredths
  // Gabriel: wings, halo, robe, sash, arm, head
  {-62, 8, -92, 46, 9, 3, 0xd02820}, {-90, 46, -96, -22, 7, 1, 0xf0a020}, {-80, 34, -84, -34, 8, 1, 0xe05020}, {-70, 20, -72, -40, 8, 1, 0xf0c840},
  {-46, 31, -46, 31, 15, 15, 0xffc830}, {-58, -64, -50, 8, 21, 11, 0xf4ead0}, {-66, -70, -52, 5, 9, 5, 0xe8c070}, {-52, 6, -40, -22, 5, 4, 0x20a060},
  {-46, 9, -30, 6, 5, 4, 0xf4ead0}, {-30, 6, -23, 22, 4, 2, 0xe8b088}, {-47, 33, -46, 28, 8, 7, 0x9a5418}, {-43, 30, -43, 28, 6, 6, 0xf0c098},
  // lily in a vase
  {-2, -40, 2, 18, 1, 1, 0x30a040}, {-2, -72, -2, -52, 9, 6, 0xd8a030}, {-7, 13, -3, 9, 5, 2, 0xffffff}, {8, 16, 4, 11, 5, 2, 0xffffff}, {2, 26, 2, 20, 5, 2, 0xffffff},
  // Mary: halo, mantle, dress, sleeves, veil, face, hands, book
  {44, 23, 44, 23, 15, 15, 0xffc830}, {68, -74, 80, -72, 14, 6, 0x2880f0}, {58, -66, 50, 4, 24, 12, 0x38a0ff}, {42, -62, 43, 0, 9, 6, 0xc02040},
  {50, 2, 40, -16, 6, 5, 0x38a0ff}, {40, -16, 32, -3, 4, 2, 0xf0c098}, {47, 24, 53, 2, 10, 9, 0xe8f0ff}, {42, 21, 41, 19, 6, 6, 0xf0c098},
  {24, -74, 24, -36, 8, 5, 0x8a4a20}, {15, -30, 24, -34, 3, 2, 0xf8f0d8}, {33, -30, 24, -34, 3, 2, 0xf8f0d8},
  // dove
  {0, 74, 0, 74, 13, 13, 0xffd850}, {-2, 78, -14, 88, 4, 1, 0xffffff}, {2, 78, 14, 88, 4, 1, 0xffffff}, {0, 82, 1, 70, 3, 4, 0xffffff}, {2, 67, 3, 65, 3, 1, 0xffffff},
};
static f4 lancet(f4 x, f4 y, float w, float spring, float c) {
  x = ab(x);
  return sel(y > spring, len2(x + c, y - spring) - (w + c), x - w);
}
void setup_annunciation(void) { rayy = .45f; rayk = .34f * sstf(5, 9, L) + .1f; }
V shade_annunciation(V q, f4 t) {
  float zoom = 1.34f - .16f * sstf(0, 20, L);
  f4 x = q.x * zoom, y = q.y * zoom + .02f;
  // polished floor mirrors the window
  const float base = -.86f;
  i4 fl_ = y < base;
  f4 k = sel(fl_, F(.16f), F(1));
  f4 dy = base - y;
  x = sel(fl_, x / (1 + dy * .9f) + (noise(x * 14, dy * 160) - .5f) * .05f, x);
  y = sel(fl_, base + dy * 1.9f + (noise(x * 9, dy * 90) - .5f) * .08f, y);
  // Voronoi shards
  f4 gx = x * 9, gy = y * 9, ix = fl(gx), iy = fl(gy), d1 = F(9), d2 = F(9), id = F(0);
  for (int j = -1; j < 2; j++) for (int i = -1; i < 2; i++) {
    f4 cx = ix + (float)i, cy = iy + (float)j, n = cx * 57 + cy * 113 + 5000;
    f4 ux = cx + .15f + .7f * hash(n) - gx, uy = cy + .15f + .7f * hash(n + 9000) - gy, d = ux * ux + uy * uy;
    i4 c = d < d1;
    d2 = sel(c, d1, mn(d2, d)); d1 = sel(c, d, d1); id = sel(c, n, id);
  }
  f4 edge = (sq(d2) - sq(d1)) * .055f, h = hash(id + 77), h2 = hash(id + 300);
  f4 a = L * .32f - h * 1.7f - .1f, in = sst(0, .6f, a), flash = sat(1 - ab(a - .5f) * 3);
  V p = v3(x + (1 - in) * (h2 - .5f), y + (1 - in) * (h - .2f), F(0));
  // glass
  f4 r = len2(p.x, p.y - .74f), th = ang(p.y - .74f, p.x);
  f4 ray = sst(-.05f, .05f, vsin(th * 14 + T * .25f));
  col = mixv(rgb(0x101850), mixv(rgb(0x182878), rgb(0x7088d8), sat(1.1f - r)), ray);
  lead = F(1);
  i4 main_ = ab(x) < 1.15f;
  f4 w = sel(main_, lancet(x, y, 1.03f, -.1f, .35f), lancet(ab(x) - 1.42f, y, .2f, .25f, .2f));
  f4 sx = ab(x) - 1.42f, sy = fr(y * 2.6f) - .5f;                 // side lancets: medallions
  V side = mixv(rgb(0x981020), rgb(0x1030a0), sst(.0f, .02f, len2(sx, sy * .38f) - .12f));
  side = mixv(rgb(0xe8a820), side, sst(0, .02f, len2(sx, sy * .38f) - .05f));
  for (int i = 0; i < (int)(sizeof art / sizeof *art); i++)
    limb(p, art[i].ax * .01f, art[i].ay * .01f - .06f, art[i].bx * .01f, art[i].by * .01f - .06f, art[i].r0 * .01f, art[i].r1 * .01f, art[i].c);
  // beam from the dove to Mary
  f4 u = (.68f - p.y) * .72f, bm = ab(p.x - u * .85f) - .012f;
  col = selv((bm < 0) & (p.y < .6f) & (p.y > .3f), vf(1, .85f, .4f), col);
  col = selv(main_, col, side);
  lead = sel(main_, lead, F(1));
  V c = mulv(col, col);
  f4 lit = in * (.55f + .75f * h2) * (.75f + .4f * noise(x * 40, y * 40)) + flash * .8f;
  lit *= sst(.006f, .013f, lead) * sst(.004f, .012f, edge) * sst(.006f, .02f, -w);
  c = mul(c, lit * (1.15f + .35f * beat));
  // stone around it, catching some light
  f4 st = noise(x * 22, y * 22) * .5f + .5f;
  st *= .6f + .4f * sst(0, .04f, ab(fr(y * 4 + 0.f) - .5f));
  f4 halo = vexp(-mx(w, F(0)) * 9) * sstf(1, 7, L);
  V stone = mul(vf(.035f, .035f, .06f), st * (.35f + 1.8f * halo));
  c = selv(w > 0, stone, c);
  c = mul(c, k);
  return c;
}
