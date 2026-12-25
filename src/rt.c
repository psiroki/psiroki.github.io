#include "rt.h"
f4 vsin(f4 x) {
  x *= 1 / (2 * PI); x -= rnd(x);
  x = x * (8 - 16 * ab(x));
  return x * (.775f + .225f * ab(x));
}
f4 vexp(f4 x) {
  x = cl(x * 1.442695f, -60, 60);
  f4 i = fl(x), f = x - i;
  f = 1 + f * (.69315f + f * (.24015f + f * (.05587f + f * .00983f)));
  return f * (f4)((toi(i) + 127) << 23);
}
static f4 vlog2(f4 x) {
  i4 b = (i4)x, e = (b >> 23) - 127;
  f4 m = (f4)((b & 0x7fffff) | 0x3f800000);
  return tof(e) - 2.80037f + m * (4.05019f + m * (-1.62974f + m * (.44227f - .06235f * m)));
}
f4 vpow(f4 a, float b) { return vexp(vlog2(mx(a, F(1e-9f))) * (b * .693147f)); }
f4 vatan(f4 x) {
  f4 a = ab(x); i4 big = a > 1;
  a = sel(big, 1 / a, a);
  a = a / (1 + .28086f * a * a);
  a = sel(big, PI * .5f - a, a);
  return sel(x < 0, -a, a);
}
f4 ang(f4 y, f4 x) {
  f4 a = vatan(y / sel(ab(x) < 1e-6f, F(1e-6f), x));
  return sel(x < 0, a + sel(y < 0, F(-PI), F(PI)), a);
}
f4 hash(f4 n) {
  u4 h = (u4)toi(n) * 0x9E3779B1u;
  h ^= h >> 15; h *= 0x85EBCA6Bu; h ^= h >> 13; h *= 0xC2B2AE35u; h ^= h >> 16;
  return tof((i4)(h & 0xffffff)) * (1 / 16777216.f);
}
f4 noise(f4 x, f4 y) {
  f4 i = fl(x), j = fl(y), n = i + j * 157;
  x -= i; y -= j;
  x = x * x * (3 - 2 * x); y = y * y * (3 - 2 * y);
  return mix(mix(hash(n), hash(n + 1), x), mix(hash(n + 157), hash(n + 158), x), y);
}
f4 fbm(f4 x, f4 y) {
  f4 r = F(0); float a = .5f;
  for (int i = 0; i < 4; i++) {
    r += noise(x, y) * a; a *= .5f;
    f4 q = x * 1.6f + y * 1.2f + 7; y = y * 1.6f - x * 1.2f + 3; x = q;
  }
  return r;
}
float sinf_(float x) { return vsin(F(x))[0]; }
float expf_(float x) { return vexp(F(x))[0]; }
float hashf(float n) { return hash(F(n))[0]; }
void *memset(void *d, int c, unsigned long n) { char *p = d; while (n--) *p++ = c; return d; }
void *memcpy(void *d, const void *s, unsigned long n) { char *p = d; const char *q = s; while (n--) *p++ = *q++; return d; }
