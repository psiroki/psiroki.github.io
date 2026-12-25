// The star becomes a cross of light over a snowbound church.
#include "sdf.h"
#ifdef PREVIEW
#define CHURCH 1.46f // clear of the title
#else
#define CHURCH 1.3f
#endif
void setup_finale(void) { rayy = .52f; rayk = .28f; }
static f4 b2d(f4 x, f4 y, float cx, float cy, float w, float h) { return mx(ab(x - cx) - w, ab(y - cy) - h); }
V shade_finale(V q, f4 t) {
  float z = 1 + .12f * sstf(0, 16, L);
  f4 x = q.x / z, y = (q.y - .52f) / z + .52f;
  V c = mixv(vf(.05f, .06f, .16f), vf(.004f, .007f, .028f), sat(y * .7f + .5f));
  c = mad(c, vf(.8f, .9f, 1), stars(nrm(v3(x, y, F(1.6f)))));
  c = add(c, mul(flare(x, y - .52f, sstf(1, 7, L)), F(1.5f + .4f * beat)));
  // ranges of hills
  for (int i = 0; i < 3; i++) {
    f4 h = -.42f - i * .17f + fbm(x * (1.3f + i * .3f) + 20 + i * 9.f, F(5.5f + i)) * .42f - (i == 1 ? .05f : 0);
    f4 k = sat((h - y) * (MAXH / 2.f));
    f4 lt = vexp((y - h) * 5) * .7f + .3f;
    V sn = mul(vf(.10f, .13f, .26f), lt * (.45f + i * .35f) * (1 + .5f * fbm(x * 9 + (float)i, y * 26 + 50)));
    if (i == 2) { // the church stands before the last hill
      f4 u = x - CHURCH, v = y + .5f;
      f4 b = b2d(u, v, 0, 0, .2f, .1f);
      b = mn(b, mx(b2d(u, v, 0, .17f, .23f, .075f), (v - .1f + ab(u) * 0) * 1 - .1f));  // roof
      f4 sp = mx(ab(u + .24f) - .055f, ab(v - .08f) - .2f);
      f4 cone = mx((ab(u + .24f) + (v - .28f) * .28f) - .07f, .27f - v);
      f4 crs = mn(b2d(u, v, -.24f, .565f, .006f, .055f), b2d(u, v, -.24f, .585f, .026f, .006f));
      f4 all = mn(mn(b, sp), mn(cone, crs));
      i4 roof = ((v > .1f) & (u > -.18f)) | (cone < 0);
      V wc = selv(roof, vf(.16f, .19f, .33f), vf(.035f, .03f, .045f));
      f4 wx = u - .085f * rnd(cl(u * (1 / .085f), -1, 1));
      f4 wy = v + .01f; f4 win = sel(wy > .02f, len2(ab(wx) + .02f, wy - .02f) - .04f, mx(ab(wx) - .02f, -.05f - wy));
      wc = selv((win < 0) & (u > -.16f), vf(2.2f, 1.2f, .4f), wc);
      V rs = rose((u + .24f) * 28, (v - .16f) * 28); wc = selv(len2(u + .24f, v - .16f) < .036f, mul(rs, F(4)), wc);
      wc = selv((ab(u + .24f) < .018f) & (v < -.03f), vf(1.6f, .8f, .25f), wc);
      wc = selv(crs < 0, vf(1.5f, 1, .42f), wc);
      c = selv(all < 0, wc, c);
      c = mad(c, vf(1, .55f, .2f), vexp(-(u * u * 14 + (v + .06f) * (v + .06f) * 60)) * .25f);
    }
    c = mixv(c, sn, k);
    if (i == 2) { f4 u = (x - CHURCH) * 3, v = (y + .72f) * 9; c = mad(c, vf(.5f, .26f, .09f), k * vexp(-u * u - v * v)); }
  }
  // snow
  for (int i = 1; i < 7; i++) {
    float s = 3 + i * 1.9f;
    f4 u = x * s + sinf_(T * .4f + i) * .4f + T * .12f * i, v = y * s + T * (1.1f + .1f * i);
    f4 iu = fl(u), n = iu * 71 + i * 1300.f; v += hash(n) * 9; f4 iv = fl(v); n += iv * 37 + 4000;
    f4 a = u - iu - .25f - .5f * hash(n), b = v - iv - .25f - .5f * hash(n + 5000), r = len2(a, b);
    c = mad(c, vf(.75f, .82f, 1), sst(.075f, .015f, r) * (.7f - i * .08f) * sel(hash(n + 77) > .6f, F(1), F(0)));
  }
  return c;
}
