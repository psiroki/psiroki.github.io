#include "sdf.h"
NI f4 figure(V p, f4 d, float robe, float veil, int kneel, int halo) {
  V g = p;
  if (kneel) p.y += .5f;
  f4 fold = vsin(p.x * 34 + p.z * 13) * .012f * sat(1.5f - p.y);
  f4 r = caps(p, 0, .1f, 0, 0, 1.27f, 0, .33f, .16f) + fold;
  if (kneel) r = smin(r, caps(g, 0, .12f, .12f, 0, .1f, -.5f, .2f, .13f) + fold * .7f, .15f);
  V a = p; a.x = ab(a.x);
  f4 arm = mn(caps(a, .17f, 1.25f, 0, .25f, .95f, .12f, .085f, .085f), caps(a, .25f, .95f, .12f, .05f, 1.1f, .34f, .085f, .06f));
  r = smin(r, arm, .06f);
  PUT(d, mx(r, -g.y) * .85f, robe);
  p.z -= sat((p.y - 1.2f) * 2) * .06f; // bowed head
  f4 hood = mx(ball(p, 0, 1.52f, -.02f, .165f), -ball(p, 0, 1.5f, .16f, .135f));
  hood = smin(hood, mx(caps(p, 0, 1.5f, -.05f, 0, 1.05f, -.09f, .15f, .2f), p.z - .03f), .05f);
  PUT(d, hood * .85f, veil);
  PUT(d, mn(ball(p, 0, 1.5f, .03f, .115f), caps(a, .02f, 1.1f, .36f, .02f, 1.2f, .4f, .035f, .025f)), 1);
  if (halo) PUT(d, torus(p.x, p.y - 1.55f, p.z + .14f, .27f, .011f), 9);
  return d;
}
NI f4 beast(V p, f4 d, int kind, float walk) {
  static const struct { float len, h, r, nx, ny, hx, hy, hr, leg, m; } B[] = {
    {.45f, .85f, .22f, .75f, 1.25f, 1.02f, 1.08f, .085f, .05f, 8},
    {.55f, .85f, .31f, .85f, 1.1f, 1.12f, .92f, .12f, .07f, 7},
    {.5f, 1.35f, .26f, 1.0f, 2.0f, 1.3f, 1.95f, .085f, .055f, 15},
    {.25f, .42f, .19f, .36f, .58f, .5f, .52f, .07f, .035f, 3}};
  float l = B[kind].len, h = B[kind].h, r = B[kind].r, nx = B[kind].nx, ny = B[kind].ny, hx = B[kind].hx, hy = B[kind].hy, hr = B[kind].hr;
  if (walk < 0) { p.y += h - r; }
  f4 b = caps(p, -l, h, 0, l, h + .02f, 0, r, r * .92f);
  if (kind == 2) b = smin(b, ball(p, 0, h + .3f, 0, .17f), .25f);
  if (kind == 3) b += vsin(p.x * 40) * vsin(p.y * 40) * vsin(p.z * 40) * .015f;
  b = smin(b, caps(p, l, h + .05f, 0, nx, ny, 0, r * .62f, hr * 1.15f), .12f);
  b = smin(b, caps(p, nx, ny, 0, hx, hy, 0, hr * 1.2f, hr * .75f), .05f);
  V q = p; q.z = ab(q.z);
  if (kind == 1) b = mn(b, caps(q, nx, ny + .1f, .1f, nx + .02f, ny + .3f, .26f, .04f, .012f));
  else b = mn(b, caps(q, nx - .02f, ny + .06f, .05f, nx - .08f, ny + (kind ? .13f : .32f), .1f, .035f, .015f));
  if (walk >= 0) {
    float w = r * .55f, s = sinf_(walk) * .16f;
    for (int i = 0; i < 4; i++) {
      float x = i & 1 ? l * .95f : -l * .95f, z = i & 2 ? w : -w, k = i == 0 || i == 3 ? s : -s;
      b = smin(b, caps(p, x, h - .1f, z, x + k, .03f, z, B[kind].leg * 1.5f, B[kind].leg), .06f);
    }
  } else b = mx(b, -(p.y - h + r));
  b = mn(b, caps(p, -l - r * .8f, h + .1f, 0, -l - r - .06f, h - .35f, 0, .025f, .035f));
  PUT(d, b * .9f, B[kind].m);
  return d;
}
NI f4 manger(V p, f4 d) {
  V q = p; q.x = ab(q.x);
  // trough: outer minus inner, slanted sides
  f4 w = .2f + p.y * .22f;
  f4 o = mx(mx(ab(p.z) - w, q.x - .5f), mx(.28f - p.y, p.y - .58f));
  o = mx(o, -mx(mx(ab(p.z) - w + .035f, q.x - .46f), .32f - p.y));
  f4 leg = mx(ab(ab(p.z) - ab(p.y - .28f) * .75f) * .8f - .025f, mx(ab(q.x - .4f) - .03f, mx(p.y - .5f, -p.y)));
  PUT(d, mn(o, leg) * .9f, 5);
  f4 st = box(off(p, 0, .5f, 0), .47f, .07f, .27f, .05f) + (vsin(p.x * 60 + p.z * 25) * vsin(p.z * 70 - p.x * 30)) * .018f;
  PUT(d, st * .7f, 6);
  f4 wrap = vsin((p.x + p.y * .5f) * 55) * .006f;
  PUT(d, caps(p, -.1f, .64f, 0, .28f, .62f, 0, .095f, .055f) + wrap, 3);
  PUT(d, ball(p, -.25f, .69f, 0, .08f), 1);
  PUT(d, torus(p.y - .72f, p.z, p.x + .33f, .17f, .008f), 9);
  return d;
}
V rose(f4 x, f4 y) {
  f4 r = len2(x, y), a = ang(y, x) * (6 / PI);   // 12 sectors
  V c = vf(0, 0, 0);
  static const struct { float r, w, sh; unsigned c0, c1; } R[] = {
    {0, .17f, 0, 0xffd060, 0xffd060}, {.4f, .115f, 0, 0x1838ff, 0xe01028},
    {.62f, .1f, .5f, 0xe01830, 0xffb030}, {.86f, .125f, 0, 0x2048ff, 0x7020c0}};
  for (int i = 0; i < 4; i++) {
    f4 k = a - R[i].sh, id = rnd(k), th = (k - id) * (PI / 6);
    f4 d = i ? len2(r * vcos(th) - R[i].r, r * vsin(th)) - R[i].w : r - R[i].w;
    f4 odd = fr(id * .5f) * 2, in = sat(-d * 40);
    in *= .55f + .45f * sat(ab(d + R[i].w * .45f) * 60 - .5f);
    c = add(c, mul(mixv(rgb(R[i].c0), rgb(R[i].c1), odd), in * (.7f + .6f * hash(id + i * 40.f + 99))));
  }
  // slender rays between the medallions
  f4 th = ab(a - rnd(a + .5f) + .5f);
  f4 s = sat((.09f - ab(th - .03f)) * 14) * sat((r - .2f) * 30) * sat((.72f - r) * 30) * sat(1 - (c.x + c.y + c.z) * 9);
  return mad(c, vf(.1f, .45f, .5f), s);
}
V flare(f4 x, f4 y, float cross) {
  f4 ax = ab(x), r2 = x * x + y * y;
  f4 dn = sel(y < 0, y * (-1 / (1 + cross * 1.3f)), y);  // long lower arm
  f4 b = .0035f / (ax + .004f) * vexp(dn * -7) + .0035f / (ab(y) + .004f) * vexp(ax * (-7 - cross * 3));
  f4 u = ab(x + y), v = ab(x - y);
  b += (.0016f / (u + .004f) * vexp(v * -9) + .0016f / (v + .004f) * vexp(u * -9)) * (1 - cross);
  b += .0025f / (r2 + .0015f);
  return v3(b, b * .88f, b * .62f);
}
