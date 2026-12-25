#include "sdf.h"
#define CX .8f
#define FY 1.13f
static const float fx[] = {CX, -CX, -CX, CX}, fz[] = {CX, CX, -CX, -CX};
static float lit[4];
f4 map_advent(V p) {
  M = F(5);
  f4 d = p.y;
  f4 r = len2(p.x, p.z), a = ang(p.z, p.x);
  f4 w = len2(r - 1.13f, p.y - .2f) - .22f;
  if (any(w < .3f)) { // needles
    f4 b = ang(p.y - .2f, r - 1.13f);
    f4 n = ab(vsin(a * 46 + b * 4)) * .5f + ab(vsin(a * 31 - b * 7 + 1)) * .5f;
    w = w - n * .1f + noise(a * 20, b * 6) * .06f;
    PUT(d, w * .55f, 10);
    f4 k = a * (9 / PI), i = rnd(k), th = (k - i) * (PI / 9), h = hash(i + 50); // berries
    PUT(d, len(v3(r * vcos(th) - 1.2f - .1f * h, p.y - .33f - .05f * h, r * vsin(th) - .04f)) - .055f, 13);
    // golden ribbon
    PUT(d, mx(w - .03f, ab(fr(a * (5 / PI) + b * .16f) - .5f) * .6f - .035f) * .6f, 9);
  } else d = mn(d, w - .1f);
  V q = v3(ab(p.x) - CX, p.y, ab(p.z) - CX);
  f4 c = mx(len2(q.x, q.z) - .1f, q.y - 1 + .03f * vsin(q.x * 40));
  i4 k = c < d; d = sel(k, c, d);
  M = sel(k, sel((p.x < 0) & (p.z < 0), F(12), F(11)), M); // Gaudete: the third is rose
  PUT(d, mx(len2(q.x, q.z) - .008f, q.y - 1.07f), 0);
  return d;
}
void setup_advent(void) {
  float a = .55f + L * .055f + sstf(0, 30, L) * .5f, r = lerp(2.0f, 4.2f, sstf(2, 26, L));
  float k = 1 - sstf(4, 16, L);
  cam((P3){sinf_(a) * r + k * CX * .8f, lerp(2.2f, 1.45f, k) + sstf(24, 36, L) * 1.4f, cosf_(a) * r + k * CX * .8f},
      (P3){CX * k, lerp(.55f, 1.05f, k), CX * k}, 1.7f, 0);
  for (int i = 0; i < 4; i++) lit[i] = sstf(0, 1, (L - 3 - i * 6.f) * 1.2f) * (1 + .1f * sinf_(T * 11 + i * 2) * sinf_(T * 7.3f + i));
}
V shade_advent(V rd, f4 t) {
  V p = mad(ro, rd, t), n = normal(map_advent, p, .003f);
  f4 d = map_advent(p); (void)d;
  f4 m = M;
  V alb = mul(palette(m), .7f + .6f * noise(p.x * 9 + noise(p.x * 3, p.z * 40), p.z * 60));
  i4 wax = (m > 10.5f) & (m < 12.5f);
  V c = mul(alb, ao(map_advent, p, n) * (.014f + .03f * sat(n.y)));
  V fl = vf(0, 0, 0);
  for (int i = 0; i < 4; i++) if (lit[i] > .001f) {
    V l = sub(vf(fx[i], FY + .04f, fz[i]), p); f4 d2 = dot(l, l), dist = sq(d2); l = mul(l, 1 / dist);
    f4 sh = shadow(map_advent, mad(p, n, F(.01f)), l, dist - .12f, 12);
    f4 h = sat(dot(n, nrm(sub(l, rd)))); h *= h; h *= h; h *= h; h *= h;
    f4 e = lit[i] * sh / (.25f + d2);
    c = mad(c, mulv(alb, vf(1, .6f, .28f)), e * sat(dot(n, l)) * 3.4f);
    c = mad(c, vf(1, .6f, .28f), e * h * h * sel(m == 9, F(2.5f), F(.35f)));
    // translucent wax glows near the flame
    f4 near = sat(1 - d2 * 3) ;
    c = mad(c, mulv(alb, vf(1, .7f, .45f)), sel(wax, near * near * near * 2.5f * lit[i], F(0)));
    // flame: closest approach of the ray to a stretched point
    V o = v3(F(fx[i]) - ro.x, F(FY + .04f) - ro.y, F(fz[i]) - ro.z);
    f4 s = dot(o, rd); V q = sub(mul(rd, s), o);
    f4 y = q.y + .05f, wd = .024f - y * .16f;
    f4 f = vexp(-(q.x * q.x + q.z * q.z) / (wd * wd + 1e-5f) - y * y * 260) * sel(y > .15f, F(0), F(1));
    f = sel(s < t + .1f, f, F(0));
    fl = mad(fl, vf(6, 3.6f, 1.3f), f * lit[i]);
    fl = mad(fl, vf(1, .55f, .22f), glow(rd, t, fx[i], FY, fz[i]) * .0045f * lit[i]);
  }
  c = selv(t < FAR, c, vf(0, 0, 0));
  c = mul(c, vexp(-t * t * .006f));
  return add(c, fl);
}
