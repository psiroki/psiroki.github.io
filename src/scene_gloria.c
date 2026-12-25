// Heavenly host: particle angels over shepherds in the field.
#include "sdf.h"
#define ANGELS 7
#define PER 2400
static struct { float x, y, r, b, g; } pt[ANGELS * PER];
static float R(int i, int k) { return hashf(i * 8 + k + 1000); }
f4 map_gloria(V p) {
  M = F(0);
  f4 d = (p.y - vsin(p.x * .5f + 1) * .25f - vsin(p.z * .4f + p.x * .2f) * .2f + p.z * -.02f - noise(p.x * 9, p.z * 9) * .035f) * .85f;
  NEAR(p, -1.7f, 1, .1f, 1.1f, d, V q = off(p, -1.7f, .05f, .1f); V r = rotY(q, -.95f, -.3f); d = figure(r, d, 4, 5, 0, 0);
    PUT(d, caps(r, .4f, 0, .25f, .3f, 1.75f, .2f, .02f, .022f), 5));
  NEAR(p, -.55f, .5f, .6f, 1, d, V q = off(p, -.55f, .05f, .6f); d = figure(rotY(q, -.98f, .2f), d, 0, 8, 1, 0));
  NEAR(p, 1.9f, .5f, .0f, 1, d, V q = off(p, 1.9f, .28f, 0); d = figure(rotY(q, -.9f, .43f), d, 13, 4, 1, 0));
  for (int i = 0; i < 6; i++) {
    static const float s[6][3] = {{.6f, 1.5f, .3f}, {1.1f, -.6f, 2.2f}, {-2.9f, 1.0f, .5f}, {3.2f, 1.1f, 2.8f}, {-3.6f, -1.5f, 1.f}, {.3f, -2.5f, 0}};
    float x = s[i][0], z = s[i][1], y = .02f + sinf_(x * .5f + 1) * .25f + sinf_(z * .4f + x * .2f) * .2f + z * .02f;
    NEAR(p, x, y + .4f, z, .75f, d, V q = off(p, x, y, z); d = beast(rotY(q, cosf_(s[i][2]), sinf_(s[i][2])), d, 3, i & 1 ? 0 : -1));
  }
  return d;
}
void setup_gloria(void) {
  float k = sstf(0, 24, L);
  rayy = lerp(.55f, .42f, k); rayk = .10f + .08f * beat;
  NEW_FRAME;
  cam((P3){lerp(-.9f, .7f, k), 1.0f, lerp(6.6f, 7.8f, k)}, (P3){0, lerp(2.4f, 2.7f, k), 0}, 1.45f, 0);
  if (!fresh) return;
  for (int a = 0; a < ANGELS; a++) {
    // one great angel in the centre, the choir on two arcs around
    float th = (a - (ANGELS - 1) * .5f) * .47f, sc = a == 3 ? 1.8f : 1.25f, far = a & 1 ? -7 : -4.5f;
    float ox = sinf_(th) * 7.9f, oy = 2.9f + cosf_(th) * 1.9f + (a & 1) * 1.1f + sinf_(T * 1.1f + a * 1.7f) * .13f;
    if (a == 3) ox = 0, oy = 4.4f, far = -3.5f;
    float flap = sinf_(T * PI * .5f + a * .8f) * .22f;
    for (int i = 0; i < PER; i++) {
      int n = a * PER + i;
      float u = R(n, 0), v = R(n, 1), w = R(n, 2), s = R(n, 3) < .5f ? -1 : 1, part = (float)i / PER;
      float x, y, z = 0, hot = 1;
      if (part < .28f) {           // robe
        u = sqf(u); y = .42f - u * 1.55f;
        float r = .1f + u * u * .42f, q = v * 2 * PI;
        x = cosf_(q) * r + sinf_(T * 1.5f + u * 5) * .1f * u; z = sinf_(q) * r;
      } else if (part < .8f) {     // wings: feathers hanging from an arched arm
        float e = u;
        x = .06f + 1.25f * e; y = .3f + sinf_(e * 2.7f) * (.85f + flap) - .55f * e * e;
        float ln = 1.02f - .85f * e;
        float f = flf(v * 3 + .0f) / 3 + .33f * w * w;
        x += f * .3f * ln; y -= f * ln * 1.25f; z = -.15f - .25f * e;
        x *= s; hot = 1.25f - f * .8f;
      } else if (part < .88f) {    // head
        float q = v * 2 * PI, c = u * 2 - 1, r = sqf(1 - c * c) * .115f; x = cosf_(q) * r; z = sinf_(q) * r; y = .6f + c * .13f;
      } else if (part < .95f) {    // halo
        float q = v * 2 * PI; x = cosf_(q) * .22f; y = .8f + sinf_(q) * .06f; z = sinf_(q) * .2f; hot = 2;
      } else {                     // long trumpet
        x = .1f + u * .75f; y = .52f + u * .28f + (w - .5f) * (u > .85f ? .16f : .025f); z = .2f; x *= a > 3 ? -1 : 1; hot = 1.7f;
      }
      float kk = sstf(0, 1, (L * .45f - R(n, 4) * .7f)), m = 1 - kk, q = R(n, 5) * 2 * PI + m * 3, rr = m * (1 + R(n, 6) * 9);
      P3 p = {lerp(cosf_(q) * rr, ox + x * sc, kk), lerp(5 + sinf_(q) * rr, oy + y * sc, kk), far + z * sc};
      float sx, sy, d;
      if (project(p, &sx, &sy, &d)) {
        float tw = .55f + .45f * sinf_(T * 6 + n * 2.4f), b = hot * tw * (1 + .5f * beat) * (.75f + m * 1.5f);
        pt[n].x = sx; pt[n].y = sy; pt[n].r = (1.1f + .8f * R(n, 7)) * H / 360; pt[n].b = b;
        pt[n].g = part < .28f ? 1 : 0;
      } else pt[n].r = 0;
    }
  }
}
V shade_gloria(V rd, f4 t) {
  f4 k = 1 / mx(-rd.z, F(.1f)), x = rd.x * k, y = rd.y * k - .66f;
  f4 r = len2(x, y) + 1e-4f, cx = x / r, cy = y / r, open = F(sstf(-.4f, 3, L));
  f4 cloud = fbm(x * 3 + T * .05f + 30, y * 5 + 30 - T * .03f);
  f4 beams = noise(cx * 7 + 60 + T * .2f, cy * 7 + 60) * noise(cx * 13 + 90, cy * 13 + 90 - T * .3f);
  f4 g = vexp(-r * 2.1f) * open;
  V sky = mixv(vf(.008f, .014f, .05f), vf(.05f, .045f, .1f), cloud);
  sky = mad(sky, vf(.8f, .9f, 1), stars(rd) * sat(1 - cloud * 1.3f));
  sky = mad(sky, vf(1, .72f, .36f), g * (.05f + cloud * .3f + beams * .9f));
  sky = mad(sky, vf(1, .9f, .7f), vexp(-r * 9) * open * .8f);
  V p = mad(ro, rd, t), n = normal(map_gloria, p, .006f);
  f4 e = map_gloria(p); (void)e; f4 m = M;
  V alb = palette(m), l = nrm(sub(vf(0, 5.5f, -4.5f), p));
  f4 sh = shadow(map_gloria, mad(p, n, F(.02f)), l, F(6), 8), rim = sat(1 + dot(n, rd));
  V c = mulv(alb, mul(vf(1, .78f, .48f), open * (sat(dot(n, l)) * sh * 1.5f + rim * rim * .5f)));
  c = add(c, mulv(alb, mul(vf(.12f, .17f, .38f), ao(map_gloria, p, n) * (.4f + .4f * sat(n.y)))));
  c = mixv(sky, c, vexp(-t * t * .0014f));
  return selv(t < FAR, c, sky);
}
void over_gloria(int y0, int y1) {
  for (int i = 0; i < ANGELS * PER; i++) if (pt[i].r > 0)
    splat(pt[i].x, pt[i].y, pt[i].r, (pt[i].g ? (f4){.26f, .27f, .34f, 0} : (f4){.42f, .28f, .12f, 0}) * pt[i].b, y0, y1);
}
