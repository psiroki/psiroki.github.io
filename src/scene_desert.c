// Road to Bethlehem, and the gifts of the Magi with their caravan.
#include "sdf.h"
static NI f4 dune(f4 x, f4 z) {
  f4 a = vsin(x * .21f + vsin(z * .17f) * 1.3f), b = vsin(z * .33f + x * .11f + 1);
  return a * .55f + b * .45f + ab(vsin(x * .13f - z * .2f)) * .5f;
}
static float star_x, star_y;
static NI V desert_sky(V rd) {
  f4 h = sat(1 - rd.y * 1.6f); h *= h;
  V c = mixv(vf(.006f, .012f, .05f), vf(.10f, .07f, .16f), h * h);
  c = mad(c, vf(.8f, .9f, 1), stars(rd) * sat(rd.y * 6));
  f4 band = rd.x * .6f + rd.y - .75f; // milky way
  c = mad(c, vf(.08f, .09f, .16f), vexp(-band * band * 14) * fbm(rd.x * 6 + 40, rd.y * 9 + 40));
  f4 k = 1 / mx(-rd.z, F(.05f));
  return add(c, mul(flare(rd.x * k - star_x, rd.y * k - star_y, 0), sel(rd.z < 0, F(1.4f), F(0))));
}
f4 map_road(V p) {
  M = F(15);
  float mv = L * .75f;
  f4 flat = sst(1.5f, 9, ab(p.z));
  f4 d = (p.y - dune(p.x + mv, p.z) * 1.1f * flat - vsin((p.x + mv) * 7 + p.z * 11 + vsin(p.z * 3)) * .012f) * .75f;
  NEAR(p, 1.5f, .9f, 0, 1.1f, d, V q = off(p, 1.5f, __builtin_fabsf(sinf_(L * 3)) * .02f, 0);
    d = figure(rotY(q, 0, 1), d, 4, 15, 0, 1);
    PUT(d, caps(q, .42f, 0, .2f, .3f, 1.75f, .2f, .02f, .024f), 5));
  NEAR(p, -.2f, 1.0f, 0, 1.6f, d, d = beast(off(p, -.3f, 0, 0), d, 0, L * 6);
    V q = off(p, -.35f, .82f + .015f * sinf_(L * 6), 0); d = figure(rotY(q, .25f, .968f), d, 2, 3, 1, 1);
    PUT(d, caps(p, .7f, 1.08f, 0, 1.25f, .95f, .1f, .012f, .012f), 5));
  return d;
}
void setup_road(void) {
  float k = sstf(0, 20, L);
  star_x = .42f; star_y = .47f;
  cam((P3){lerp(-1.2f, 1.0f, k), lerp(.9f, 1.5f, k), lerp(4.2f, 6.2f, k)}, (P3){lerp(.4f, 1.0f, k), lerp(1.2f, 1.7f, k), 0}, 1.8f, 0);
  rayx = .75f; rayy = .5f; rayk = .15f + .25f * sstf(10, 20, L);
}
V shade_road(V rd, f4 t) {
  V sky = desert_sky(rd);
  // the little town on the horizon
  f4 k = rd.x / mx(-rd.z, F(.1f)) * 34 - 9 + L * .08f, i = fl(k);
  f4 env = sat(1 - ab(k - 6) * .085f), hh = (.02f + .055f * hash(i + 400)) * sq(env) - .012f;
  f4 dome = sel(hash(i + 500) > .7f, sq(sat(.25f - (k - i - .5f) * (k - i - .5f))) * .035f, F(0));
  f4 y = rd.y - .035f;
  i4 town = (y < hh + dome) & (rd.z < 0) & (env > 0);
  f4 wx = fr(k * 3), wy = fr(y * 70), wh = hash(fl(k * 3) + fl(y * 70) * 31 + 900);
  i4 win = (wh > .72f) & (ab(wx - .5f) < .16f) & (ab(wy - .5f) < .25f) & (y < hh - .003f) & (y > .004f);
  V base = mixv(sky, vf(.022f, .02f, .045f), sst(-.05f, .004f, y) * sat(env * 4)); // the foot sinks into haze
  sky = selv(town, selv(win, vf(1.5f, .8f, .25f), base), sky);
  V p = mad(ro, rd, t), n = normal(map_road, p, .005f);
  f4 e = map_road(p); (void)e; f4 m = M;
  V alb = palette(m), l = nrm(vf(.42f, .5f, -.95f));
  f4 sh = shadow(map_road, mad(p, n, F(.02f)), l, F(8), 10), rim = sat(1 + dot(n, rd));
  V c = mulv(alb, mul(vf(.95f, .85f, .75f), sat(dot(n, l)) * sh * 1.1f));
  c = add(c, mulv(alb, mul(vf(.14f, .19f, .42f), ao(map_road, p, n) * (.35f + .4f * sat(n.y) + .3f * sat(n.z)))));
  c = mad(c, vf(.5f, .5f, .6f), rim * rim * rim * .16f);
  c = selv(m == 9, vf(1.7f, 1.1f, .4f), c);
  c = mixv(sky, c, vexp(-t * t * .0009f));
  return selv(t < FAR, c, sky);
}

// --- the gifts ---
f4 map_magi(V p) {
  M = F(13);
  f4 cloth = p.y - (vsin(p.x * 3 + vsin(p.z * 2.2f) * 1.6f) * .035f + vsin(p.z * 5 + p.x * 2) * .02f);
  f4 edge = len2(p.x * .55f, p.z) - 1.55f;
  f4 d = mx(cloth, edge - .1f) * .8f;
  PUT(d, (p.y - dune(p.x + 20, p.z) * .8f * sst(3, 12, ab(p.z)) + .12f) * .75f, 15);
  NEAR(p, 0, .45f, 0, .85f, d, // gold casket
    V q = off(p, 0, .3f, 0); f4 b = box(q, .5f, .26f, .32f, .03f);
    V u = off(p, 0, .56f, 0); f4 lid = mx(mx(len2(u.y, u.z) - .33f, ab(u.x) - .5f), -u.y + .02f);
    f4 orn = sst(.35f, .5f, ab(fr(p.x * 5) - .5f)) * .02f;
    PUT(d, mn(b, lid) - orn, 9);
    V g = v3(ab(p.x) - .25f, p.y - .32f, p.z - .33f); PUT(d, len(g) - .06f, 13); PUT(d, ball(p, 0, .34f, .33f, .075f), 2);
    PUT(d, ball(p, 0, .93f, 0, .05f), 9));
  NEAR(p, -1.05f, .6f, .1f, .85f, d, // censer with frankincense
    V q = off(p, -1.05f, 0, .1f); f4 r = len2(q.x, q.z);
    f4 a = mx(len2(r, q.y - .42f) - .3f, -mx(ab(q.y - .5f) - .03f, .05f - ab(vsin(ang(q.z, q.x) * 4)) * .1f));
    a = mn(a, caps(q, 0, .05f, 0, 0, .2f, 0, .16f, .07f)); a = mn(a, caps(q, 0, .68f, 0, 0, .95f, 0, .13f, .02f));
    a = mn(a, torus(r, F(0), q.y - .42f, .3f, .03f)); PUT(d, a * .8f, 9));
  NEAR(p, 1.05f, .5f, .1f, .75f, d, // alabaster jar of myrrh
    V q = off(p, 1.05f, 0, .1f); f4 r = len2(q.x, q.z);
    f4 pr = .1f + .2f * sst(.02f, .35f, q.y) * (1 - .75f * sst(.4f, .75f, q.y)) + .05f * sst(.76f, .84f, q.y);
    PUT(d, mx(r - pr, mx(-q.y, q.y - .84f)) * .6f, 3);
    PUT(d, mn(torus(r, F(0), q.y - .78f, .13f, .03f), mn(torus(r, F(0), q.y - .4f, .29f, .02f), ball(q, 0, .92f, 0, .09f))), 9));
  for (int i = 0; i < 3; i++) { // the caravan on the ridge
    float x = 5.5f - i * 4.2f - 6 + L * .32f;
    NEAR(p, x, 1.7f, -10, 2.4f, d, V q = off(p, x, .15f, -10); d = beast(q, d, 2, L * 3 + i * 2);
      d = figure(rotY(off(q, -.05f, 1.45f, 0), .2f, .98f), d, i == 1 ? 13 : i ? 11 : 4, 9, 1, 0));
  }
  return d;
}
void setup_magi(void) {
  float a = lerp(-.55f, .5f, sstf(-3, 17, L));
  star_x = .1f; star_y = .3f;
  cam((P3){sinf_(a) * 4.2f, 1.25f, cosf_(a) * 4.2f}, (P3){0, .8f, 0}, 1.9f, 0);
}
static NI V magi_lit(V p, V n, V rd) {
  f4 e = map_magi(p); (void)e; f4 m = M;
  V alb = palette(m), l = nrm(vf(.4f, .9f, .65f));
  f4 e2 = len2(p.x * .55f, p.z), dm = ab(fr(p.x * 1.7f) - .5f) + ab(fr(p.z * 1.7f) - .5f); // gold trim and lozenges
  alb = selv((m == 13) & (p.y < .15f) & (((e2 > 1.46f) & (e2 < 1.53f)) | ((ab(dm - .5f) < .016f) & (n.y > .8f))), vf(.75f, .42f, .1f), alb);
  f4 sh = shadow(map_magi, mad(p, n, F(.015f)), l, F(5), 9);
  f4 spot = vexp(-(p.x * p.x + p.z * p.z) * .16f) * .92f + .08f;
  V c = mulv(alb, mul(vf(1.9f, 1.5f, 1.0f), sat(dot(n, l)) * sh * spot));
  f4 rim = sat(1 + dot(n, rd));
  return add(c, mulv(alb, mul(vf(.16f, .2f, .42f), ao(map_magi, p, n) * (.5f + sat(-n.z) + rim * rim))));
}
V shade_magi(V rd, f4 t) {
  V p = mad(ro, rd, t), n = normal(map_magi, p, .003f), sky = desert_sky(rd);
  V c = magi_lit(p, n, rd);
  f4 m = M;                                    // set by the last map call in ao/shadow, so refetch
  f4 e = map_magi(p); (void)e; m = M;
  i4 metal = ((m == 9) | (m == 2) | (m == 3) | ((m == 13) & (n.z > .3f))) & (t < 9);
  if (any(metal)) {
    V r = mad(rd, n, -2 * dot(rd, n)), o = mad(p, n, F(.02f));
    f4 s = march(map_magi, o, r, F(.03f), 36);
    V q = mad(o, r, s), rn = normal(map_magi, q, .005f);
    V env = desert_sky(r);
    f4 key = sat(dot(r, nrm(vf(.4f, .9f, .65f)))), k2 = key * key; k2 *= k2; k2 *= k2; k2 *= k2;
    env = mad(env, vf(1, .8f, .5f), k2 * k2 * 9 + key * key * .35f);
    env = selv((s < 14) & (dot(rn, r) < 0), magi_lit(q, rn, r), env);
    f4 fre = 1 - sat(-dot(rd, n)); fre *= fre; fre *= fre;
    V f = selv(m == 9, vf(1, .68f, .28f), mul(vf(1, 1, 1), .07f + .7f * fre));
    c = selv(metal, mad(mul(c, sel(m == 9, F(.25f), F(1))), mulv(env, f), F(1)), c);
  }
  c = mixv(sky, c, vexp(-t * t * .0012f));
  c = selv(t < FAR, c, sky);
  // incense
  f4 dz = (.1f - ro.z) / rd.z, sx = ro.x + rd.x * dz + 1.05f, sy = ro.y + rd.y * dz - .9f;
  f4 sway = (noise(sy * 2.2f - T * .9f, F(3)) - .5f) * sat(sy) * .9f;
  f4 wd = .035f + sat(sy) * .16f, u = (sx + sway) / wd;
  f4 smoke = vexp(-u * u) * sat(sy * 6) * sat(1.6f - sy) * fbm(sx * 7 + sway * 5 + 20, sy * 5 - T * 1.6f + 200);
  return mad(c, vf(.5f, .55f, .7f), sel((dz > 0) & (dz < t), smoke * .5f, F(0)));
}
