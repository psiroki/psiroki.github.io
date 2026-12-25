#include "sdf.h"
#define LY 1.0f
f4 map_nativity(V p) {
  M = F(0);
  f4 d = p.y + vsin(p.x * 9 + p.z * 4) * vsin(p.z * 11) * .012f;
  NEAR(p, 0, .5f, 0, .75f, d, d = manger(p, d));
  NEAR(p, -1.05f, .65f, .05f, .95f, d, V q = off(p, -1.05f, 0, .05f); d = figure(rotY(q, .1f, .995f), d, 2, 3, 1, 1)); // Mary
  NEAR(p, .98f, .9f, -.5f, 1.1f, d, V q = off(p, .98f, 0, -.5f); V r = rotY(q, .5f, -.866f);
    d = figure(r, d, 4, 15, 0, 1);
    PUT(d, caps(r, -.36f, 0, .3f, -.3f, 1.75f, .3f, .022f, .026f), 5));
  NEAR(p, -1.1f, .8f, -1.35f, 1.5f, d, V q = off(p, -1.35f, 0, -1.5f); d = beast(rotY(q, .9f, .43f), d, 1, 0));
  NEAR(p, .3f, .9f, -1.5f, 1.4f, d, V q = off(p, .75f, 0, -1.6f); q.x = -q.x; d = beast(rotY(q, .94f, .34f), d, 0, 0));
  // adoring shepherd and lamb, in front
  NEAR(p, 1.7f, .6f, 1.1f, 1, d, V q = off(p, 1.7f, 0, 1.1f); d = figure(rotY(q, -.6f, -.8f), d, 0, 5, 1, 0));
  NEAR(p, -1.7f, .35f, .95f, .75f, d, V q = off(p, -1.75f, 0, .95f); d = beast(rotY(q, .8f, -.6f), d, 3, -1));
  // stable
  V q = p; q.x = ab(q.x);
  f4 plank = ab(fr(p.x * 2.6f) - .5f);
  f4 wall = mx(ab(p.z + 3.1f) - .06f, -mx(ab(p.x) - .75f, mx(p.y - 3.1f, 1.7f - p.y))) + sst(.44f, .5f, plank) * .03f;
  f4 wood = mn(wall, mn(box(off(q, 2.7f, 1.4f, 1.0f), .09f, 1.4f, .09f, .02f), box(off(q, 2.7f, 1.4f, -1.4f), .09f, 1.4f, .09f, .02f)));
  f4 rf = (q.y + q.x * .55f - 4.1f) * .876f;       // pitched roof
  f4 z = p.z + .9f; z -= 1.1f * rnd(cl(z * (1 / 1.1f), -2, 2)); // rafters
  wood = mn(wood, mx(mx(ab(rf + .16f) - .09f, ab(z) - .06f), q.x - 3.3f));
  wood = mn(wood, box(off(p, 0, 2.55f, 1.0f), 2.9f, .08f, .08f, .02f));
  PUT(d, wood * .9f, 5);
  PUT(d, mx(mx(ab(rf) - .07f, ab(p.z + .9f) - 2.5f), q.x - 3.4f) + noise(p.x * 14, p.z * 3) * .03f, 6);
  return d;
}
void setup_nativity(void) {
  float k = sstf(0, 26, L), a = lerp(-.38f, .26f, k), r = lerp(5.6f, 2.9f, k);
  cam((P3){sinf_(a) * r, lerp(2.1f, 1.35f, k), cosf_(a) * r}, (P3){0, lerp(1.35f, .95f, k), -.3f}, 1.75f, 0);
}
V shade_nativity(V rd, f4 t) {
  float pulse = 1 + .08f * sinf_(T * 2.1f) + .5f * sstf(16, 28, L);
  V sky = mad(vf(.006f, .012f, .035f), vf(.02f, .03f, .07f), sat(1 - rd.y * 2));
  sky = mad(sky, vf(.8f, .9f, 1), stars(rd));
  V p = mad(ro, rd, t);
  i4 hit = t < FAR;
  V n = normal(map_nativity, p, .004f);
  f4 e = map_nativity(p); (void)e;
  f4 m = M;
  V alb = palette(m);
  f4 g = noise(p.x * 30, p.z * 30 + p.y * 9);
  alb = mul(alb, .65f + .7f * g);
  // light radiating from the Child
  V l = sub(vf(-.05f, LY, .1f), p); f4 d2 = dot(l, l), dist = sq(d2);
  l = mul(l, 1 / dist);
  f4 sh = shadow(map_nativity, mad(p, n, F(.01f)), l, dist - .3f, 9);
  f4 ndl = sat(dot(n, l) * .85f + .15f);
  V c = mulv(alb, mul(vf(1, .66f, .33f), ndl * sh * 4.6f * pulse / (.35f + d2)));
  f4 oc = ao(map_nativity, p, n);
  f4 rim = sat(1 + dot(n, rd)); rim *= rim * rim;
  V blue = mul(vf(.16f, .26f, .55f), oc * (.12f + .22f * sat(n.y * .5f - n.x * .4f + n.z * .4f) + rim * .7f));
  c = add(c, mulv(alb, blue));
  c = selv(m == 9, vf(2.6f, 1.7f, .6f), c);
  f4 child = sat(1.2f - len(sub(p, vf(0, .66f, 0))) * 1.7f);
  c = mad(c, vf(1.3f, 1.0f, .65f), child * child * oc * .35f * pulse);
  c = selv(hit, c, sky);
  c = mad(c, vf(1, .62f, .28f), glow(rd, t, -.05f, .75f, 0) * .035f * pulse);
  // the star seen through the opening
  f4 s = dot(rd, vf(.0f, .055f, -.9985f)) - 1;
  s = vexp(s * 9000) * 5 + vexp(s * 300) * .35f;
  return mad(c, vf(.7f, .85f, 1), sel(hit, F(0), s));
}
