// Flight down a Gothic nave to the altar and the rose window.
#include "sdf.h"
#define ZE 72.f
#define ROSEY 7.6f
static NI f4 arch(f4 x, f4 y, float w, float spring, float c) { // pointed arch, <0 inside
  x = ab(x);
  return sel(y > spring, len2(x + c, y - spring) - (w + c), x - w);
}
static float SX, SY, SZ;
f4 map_cathedral(V p) {
  f4 ax = ab(p.x), zc = p.z - 4 * rnd(p.z * .25f), zp = ab(zc) - 2; // bay centre, pier line
  f4 rib = sst(-.2f, -.14f, zp) * .16f;
  f4 a1 = arch(p.x, p.y, 3, 7, 1.5f), a2 = mx(arch(zc, p.y, 1.8f, 7.6f, 1.1f), ax - 3.12f);
  f4 a3 = mx(arch(zc, p.y, 1.42f, 3, .7f), ax - 6), a4 = arch(ax - 5, p.y, 1.45f, 3.4f, .7f);
  f4 groin = sat(1 - ab(a1 - a2) * 7) * sst(7, 7.5f, p.y) * .12f;
  a1 += rib;
  f4 d = -mn(mn(a1, a2), mn(a3, a4)) - groin;
  M = F(14);
  f4 px = ax - 3.1f;                                              // clustered pier
  f4 pier = mn(len2(px, zp) - .34f, len2(ab(px) - .3f, zp) - .13f);
  pier = mn(pier, len2(px, ab(zp) - .3f) - .13f);
  pier = mn(pier, mx(mx(ab(px), ab(zp)) - .52f, mn(ab(p.y - 3.05f) - .1f, p.y - .3f)));
  d = mn(d, pier);
  PUT(d, p.y, 0);
  d = mn(d, ZE - p.z);
  NEAR(p, 0, 1.7f, ZE - 5, 2.8f, d, // altar, six candles, monstrance
    V q = off(p, 0, 0, ZE - 5); PUT(d, box(off(q, 0, .1f, -.4f), 2.4f, .22f, 1.4f, .02f), 14);
    PUT(d, box(off(q, 0, .8f, 0), 1.5f, .55f, .45f, .02f), 3);
    f4 cx = ab(ab(ab(q.x) - .95f) - .0f) ; cx = ab(q.x) - .85f; cx -= .3f * rnd(cl(cx * (1 / .3f), -1, 1));
    PUT(d, mx(len2(cx, q.z + .1f) - .035f, ab(q.y - 1.7f) - .38f), 3);
    PUT(d, mx(len2(cx, q.z + .1f) - .06f, q.y - 1.5f), 9);
    f4 r = len2(q.x, q.y - 2.1f), th = ang(q.y - 2.1f, q.x);
    f4 sun = mx(ab(q.z) - .03f, r - .27f - .1f * ab(vsin(th * 8)));
    PUT(d, mn(sun * .7f, caps(q, 0, 1.35f, 0, 0, 1.85f, 0, .12f, .04f)), 9);
    PUT(d, mx(r - .15f, ab(q.z) - .06f), 3));
  return d;
}
// Light through the clerestory: colour of the window at (y, z) on the side wall.
static NI V glass(f4 y, f4 z, float s) {
  f4 zc = z - 4 * rnd(z * .25f);
  f4 u = ab(zc) - .42f, w = arch(u, y, .34f, 8.6f, .25f);
  w = mx(w, 6.0f - y);
  f4 id = rnd(z * .25f) * 7 + fl(y * 3) * 13 + fl(zc * 3 + 9) * 5 + 700, h = hash(id);
  V c = selv(h < .4f, vf(.08f, .18f, 1), selv(h < .65f, vf(1, .08f, .1f), selv(h < .85f, vf(1, .6f, .12f), vf(.1f, .7f, .35f))));
  f4 ld = mn(ab(fr(y * 3) - .5f), ab(fr(zc * 3) - .5f));
  return mul(c, sat(-w * s) * (.4f + .6f * sst(.44f, .4f, ld * 0 + ab(fr(y * 3) - .5f))));
}
static NI V sun(V p, float s) { // project towards the sun onto the left wall
  f4 k = (p.x + 3.1f) * (1 / -SX);
  return selv(p.x > -3.05f, glass(p.y + k * SY, p.z + k * SZ, s), vf(0, 0, 0));
}
void setup_cathedral(void) {
  SX = -.72f; SY = .62f; SZ = .22f;
  float z = L * 1.9f + sstf(0, 24, L) * 14 ;
  float up = sinf_(L * .35f);
  cam((P3){sinf_(L * .26f) * 1.5f, 2.6f + sstf(0, 9, L) * 2.2f - sstf(14, 24, L) * 2.4f, z},
      (P3){sinf_(L * .26f + .7f) * .5f, 3.4f + up * 1.6f * (1 - sstf(12, 18, L)) + sstf(0, 9, L) * 1.6f, z + 7}, 1.25f, sinf_(L * .3f) * .1f * (1 - sstf(14, 20, L)));
  float sx, sy, d;
  if (project((P3){0, ROSEY, ZE}, &sx, &sy, &d)) rayx = (sx - W * .5f) / (H * .5f), rayy = (H * .5f - sy) / (H * .5f), rayk = .16f + .1f * beat;
}
static NI V cath_lit(V p, V n, V rd, f4 t) {
  f4 e = map_cathedral(p); (void)e; f4 m = M;
  V alb = palette(m);
  f4 course = fr(p.y * 1.5f), joint = sst(0, .04f, mn(course, fr(p.z * .8f + fl(p.y * 1.5f) * .5f)));
  f4 fx = fl(p.x * 1.2f), fz = fl(p.z * 1.2f);                      // chequered floor
  alb = mul(alb, sel(m == 0, .25f + 1.1f * ab(fr((fx + fz) * .5f) * 2), (.7f + .3f * joint) * (.8f + .4f * noise(p.z * 6 + p.x * 3, p.y * 6))));
  f4 o = ao(map_cathedral, p, n);
  f4 up = .5f + .5f * n.y;
  V c = mulv(alb, mul(mixv(vf(.30f, .17f, .10f), vf(.10f, .13f, .26f), up), o));
  f4 fz1 = vexp((p.z - ZE) * .09f);                                 // glow from the sanctuary
  c = mad(c, mulv(alb, vf(1, .7f, .4f)), fz1 * o * sat(n.z * .6f + .5f) * 1.2f);
  c = add(c, mulv(alb, mul(sun(p, 9), sat(n.x * SX + n.y * SY + n.z * SZ + .15f) * 3)));
  // candle light low on the piers
  f4 zc = p.z - 4 * rnd(p.z * .25f), cy = p.y - 2.2f, cz = ab(zc) - 2, cx = ab(p.x) - 2.4f;
  c = mad(c, mulv(alb, vf(1, .55f, .22f)), o * .11f / (.12f + cx * cx + cy * cy * .7f + cz * cz));
  // windows
  i4 wall = (ab(p.x) > 3.02f) & (ab(p.x) < 3.3f) & (p.y > 5.5f);
  c = selv(wall & (ab(n.x) > .7f), mad(c, glass(p.y, p.z, 30), F(3)), c);
  i4 low = (ab(p.x) > 5.9f) & (p.y > 1.2f);
  f4 lw = arch(zc, p.y, .5f, 3.2f, .3f);
  c = selv(low, mad(c, mulv(vf(.5f, .6f, 1.6f), glass(fr(p.y) + 7, p.z, 30)), sat(-lw * 30) * 2), c);
  c = mad(c, rose(p.x * (1 / 2.7f), (p.y - ROSEY) * (1 / 2.7f)), sel(p.z > ZE - .1f, F(4.5f), F(0)));
  // host and candles shine
  V a = off(p, 0, 2.1f, ZE - 5);
  f4 r = len2(a.x, a.y);
  i4 al = (ab(a.z) < .5f) & (ab(a.x) < 2);
  c = selv(al & (m == 9), mad(c, vf(1.3f, .8f, .28f), .55f + .5f * sat(n.y + n.x)), c);
  c = selv(al & (m == 3) & (r < .17f), vf(3.2f, 3, 2.6f), c);
  return c;
}
V shade_cathedral(V rd, f4 t) {
  V p = mad(ro, rd, t), n = normal(map_cathedral, p, .006f);
  V c = cath_lit(p, n, rd, t);
  i4 fl_ = (p.y < .02f) & (n.y > .9f);
  if (any(fl_)) {
    V r = v3(rd.x, -rd.y, rd.z), o = off(p, 0, -.03f, 0);
    r.x += (noise(p.x * 5, p.z * 5) - .5f) * .015f;
    f4 s = march(map_cathedral, o, r, F(.05f), 40);
    V q = mad(o, r, s);
    f4 fre = 1 - sat(-rd.y); fre *= fre; fre *= fre;
    c = selv(fl_, mad(c, cath_lit(q, normal(map_cathedral, q, .01f), r, s), .1f + .5f * fre), c);
  }
  // shafts of coloured light in the incense
  V sc = vf(0, 0, 0);
  f4 far = mn(t, F(16)), dt = far * (1 / 20.f), u = dt * hash(fl(rd.x * 1900) + fl(rd.y * 1900) * 733 + flf(T * 60) * 17);
  for (int i = 0; i < 20; i++, u += dt) sc = add(sc, sun(mad(ro, rd, u), 6));
  c = mad(c, sc, dt * .05f);
  f4 fog = vexp(-t * .02f);
  c = mixv(vf(.10f, .06f, .045f), c, fog);
  // sanctuary candle flames
  for (int i = 0; i < 6; i++) {
    float x = (i < 3 ? -1.15f : .55f) + (i % 3) * .3f;
    f4 g = glow(rd, F(200), x, 2.17f, ZE - 5.1f);
    c = mad(c, vf(1, .6f, .25f), g * g * .0012f);
  }
  return c;
}
