// Second half: raymarched scenes. setup3d() runs once per strip, modern() once per four pixels.
#include "march.h"

static float T, kick, foc;
static v3 ro, right, up, fwd;

static void look(float x, float y, float z, float tx, float ty, float tz, float roll, float f) {
  ro = V(x, y, z); foc = f;
  fwd = norm(V(tx - x, ty - y, tz - z));
  v3 w = V(sinf_(roll), cosf_(roll), 0);
  right = norm({fwd.y * w.z - fwd.z * w.y, fwd.z * w.x - fwd.x * w.z, fwd.x * w.y - fwd.y * w.x});
  up = {right.y * fwd.z - right.z * fwd.y, right.z * fwd.x - right.x * fwd.z, right.x * fwd.y - right.y * fwd.x};
}
static NOINLINE v3 tone(v3 c) { // filmic curve + gamma
  f4 *p = &c.x;
  for (int i = 0; i < 3; i++) p[i] = vsqrt(sat(p[i] * (2.51f * p[i] + .03f) / (p[i] * (2.43f * p[i] + .59f) + .14f)));
  return c;
}
I f4 pow8(f4 x) { x = x * x; x = x * x; return x * x; }
I f4 lum(v3 c) { return vmax(c.x, vmax(c.y, c.z)); }

// ------------------------------------------------------------------ the room with the tube
constexpr float DESK = -1.75f;
struct RoomMap {
  M f4 tube(v3 p) const {
    f4 b = box(p - V(0, 0, -1.25f), 1.98f, 1.2f, 1.25f) - .1f;
    b = vmax(b, -box(p - V(0, 0, .5f), 1.8f, 1.02f, .5f));
    return vmin(b, box(p - V(0, -1.5f, -1.2f), 1, .3f, .9f));
  }
  M f4 keys(v3 p) const {
    f4 b = box(p - V(0, -1.68f, 2.3f), 1.5f, .06f, .52f) - .02f;
    f4 kx = p.x - clamp(vround(p.x * 5.f) * .2f, -1.4f, 1.4f), kz = p.z - 2.3f;
    kz = kz - clamp(vround(kz * 5.f) * .2f, -.4f, .4f);
    return vmin(b, box({kx, p.y + 1.585f, kz}, .065f, .04f, .065f) - .012f);
  }
  M f4 props(v3 p) const {
    f4 s = box({vabs(p.x) - 3.0f, p.y + .85f, p.z + .5f}, .5f, .88f, .5f) - .02f;
    f4 mx = p.x - 2.35f, mz = p.z - 1.9f, r = vsqrt(mx * mx + mz * mz);
    f4 mug = vmax(vabs(r - .24f) - .025f, vabs(p.y + 1.45f) - .3f);
    f4 hr = vsqrt((mx - .27f) * (mx - .27f) + (p.y + 1.45f) * (p.y + 1.45f)) - .15f;
    return vmin(s, vmin(mug, vsqrt(hr * hr + mz * mz) - .03f));
  }
  M f4 operator()(v3 p) const {
    return vmin(vmin(vmin(tube(p), keys(p)), props(p)), vmin(p.y - DESK, p.z + 3.2f));
  }
};
static NOINLINE v3 screen_at(f4 x, f4 y, float scan) {
  v3 c = oldschool(x, y, T, scan);
  c = c * (1.f - smooth(6.6f, 7.9f, T - T_ROOM)); // the picture dissolves into light on the dive
  return c + V(.75f, .9f, 1) * smooth(6.6f, 7.9f, T - T_ROOM);
}
static v3 room(v3 rd, f4 &glow) {
  RoomMap m;
  f4 t = march(ro, rd, F(.02f), F(30), 90, 1, m);
  v3 p = ro + rd * t;
  i4 scr = (vabs(p.x) < 1.79f) & (vabs(p.y) < 1.01f) & (vabs(p.z) < .02f);
  v3 c = V(0, 0, 0);
  float away = smooth(1.7f, 4, ro.z[0]);
  if (any(~scr)) {
    v3 n = normal(p, F(.002f), m);
    f4 tb = m.tube(p), kb = m.keys(p), pr = m.props(p);
    i4 wall = p.z < -3.15f, desk = p.y < DESK + .035f;
    v3 alb = sel(kb < .01f, sel(p.y > -1.62f, V(.55f, .52f, .45f), V(.25f, .23f, .2f)), V(.30f, .28f, .24f));
    alb = sel(pr < .01f, sel(p.z > 1.f, V(.5f, .08f, .12f), V(.05f, .05f, .06f)), alb);
    alb = sel(desk, V(.16f, .09f, .05f) * (.6f + .8f * noise(p.x * 1.5f, p.z * 22.f)), alb);
    alb = sel(wall, V(.22f, .2f, .26f), alb);
    // tube light: an area source in front of the glass
    v3 lc = V(1.0f, .48f, 1.0f) * (1 + .15f * sinf_(T * 7));
    v3 L = V(0, -.1f, .7f) - p;
    f4 d2 = dot(L, L); v3 l = L * (1.f / vsqrt(d2));
    f4 front = sat(p.z * .8f + .35f);
    f4 sh = shadow(p + n * .01f, l, vsqrt(d2), 20, 5, m);
    c = alb * lc * (sat(dot(n, l) * .8f + .2f) * sh * front * 7.5f / (d2 + .8f));
    // LED strip hidden behind the monitor paints the wall
    v3 B = V(0, .2f, -2.8f) - p; f4 b2 = dot(B, B);
    c += alb * V(.35f, .12f, 1) * (9.f / (b2 + .6f)) * sat(dot(n, B * (1.f / vsqrt(b2))) + .25f) *
         sel(p.z < -.2f, F(1), F(.12f));
    c = c * occlusion(p, n, .06f, m);
    c += alb * V(.05f, .06f, .12f) * sat(n.y * .5f + .6f);
    // speaker cones
    f4 qx = vabs(p.x) - 3.f, r1 = vsqrt(qx * qx + (p.y + 1.1f) * (p.y + 1.1f)), r2 = vsqrt(qx * qx + (p.y + .35f) * (p.y + .35f));
    i4 face = (pr < .01f) & (n.z > .8f) & (p.z < .5f);
    f4 ringv = step01(.03f, .0f, vabs(r1 - .36f)) + step01(.03f, 0, vabs(r2 - .2f));
    c += V(.5f, .3f, .7f) * sel(face, ringv * .12f, F(0));
    // glass and lacquer: mirror the picture on the desk, keyboard and mug
    v3 r = reflect(rd, n);
    f4 tr = -p.z / sel(vabs(r.z) < 1e-4f, F(1e-4f), r.z);
    f4 hx = p.x + r.x * tr, hy = p.y + r.y * tr;
    i4 on = (tr > 0.f) & (vabs(hx) < 1.75f) & (vabs(hy) < .98f) & (p.z > .15f) & ~scr;
    if (any(on)) {
      f4 f = 1.f - sat(-dot(rd, n)); f = .10f + .7f * f * f * f;
      v3 s = screen_at(hx, hy, 0);
      c += sel(on, s * s * (f * sel(desk, F(.8f), F(.25f))), V(0, 0, 0));
    }
    // power light
    f4 lx = p.x - 1.7f, ly = p.y + 1.12f;
    c += V(.2f, 3, .6f) * sel((tb < .01f) & (p.z > 0.f) & (lx * lx + ly * ly < .0012f), F(1), F(0));
  }
  glow = sat(lum(c) - .7f) * .6f;
  c = tone(c * 1.2f);
  if (any(scr)) {
    v3 s = screen_at(p.x, p.y, 1 - away);
    // reflections and a slight falloff appear only once we leave the glass
    f4 e = 1.f - away * .35f * sat(vmax(vabs(p.x) * .56f, vabs(p.y)) * 4.f - 3.f);
    s = s * e + V(.02f, .02f, .035f) * away;
    c = sel(scr, s, c);
    glow = sel(scr, sat(lum(s) - .45f) * .8f, glow);
  }
  return c;
}

// ------------------------------------------------------------------ neon city
constexpr float CELL = 4;
struct CityMap {
  M void cell(v3 p, f4 &ix, f4 &iz, f4 &fx, f4 &fz) const {
    ix = vfloor(p.x * (1 / CELL)); iz = vfloor(p.z * (1 / CELL));
    fx = p.x - (ix + .5f) * CELL; fz = p.z - (iz + .5f) * CELL;
  }
  M void dims(f4 ix, f4 iz, f4 &w, f4 &h) const {
    f4 a = hash(ix, iz);
    w = .85f + .4f * hash(ix + 57.f, iz);
    h = 1.6f + 9.f * a * a * a + sel(vabs(ix + .5f) > 1.f, F(1.5f), F(0));
  }
  M f4 operator()(v3 p) const {
    f4 ix, iz, fx, fz, w, h;
    cell(p, ix, iz, fx, fz); dims(ix, iz, w, h);
    f4 ax = vabs(fx), az = vabs(fz);
    f4 qx = vmax(ax - w, F(0)), qz = vmax(az - w, F(0)), qy = vmax(p.y - h, F(0));
    f4 d = vsqrt(qx * qx + qy * qy + qz * qz);
    // narrower tower and antenna on top
    f4 w2 = w * .6f;
    qx = vmax(ax - w2, F(0)); qz = vmax(az - w2, F(0)); qy = vmax(p.y - h * 1.28f, F(0));
    d = vmin(d, vsqrt(qx * qx + qy * qy + qz * qz));
    qx = vmax(vmax(ax, az) - .025f, F(0)); qy = vmax(p.y - h * 1.28f - 1.1f, F(0));
    d = vmin(d, vsqrt(qx * qx + qy * qy));
    // never step past the next cell's possible wall
    return vmin(d, CELL / 2 - vmax(ax, az) + (CELL / 2 - 1.25f));
  }
};
static NOINLINE v3 dusk(v3 rd) {
  f4 h = sat(rd.y);
  v3 c = mix(V(.80f, .17f, .30f), V(.12f, .035f, .24f), sat(h * 3.2f));
  c = mix(c, V(.012f, .012f, .06f), sat(h * 1.7f - .15f));
  // the sun, low over the avenue
  f4 sx = rd.x / vmax(rd.z, F(.01f)), sy = rd.y / vmax(rd.z, F(.01f)) - .30f;
  f4 r = vsqrt(sx * sx + sy * sy);
  f4 disc = step01(.265f, .255f, r) * sel(rd.z > 0.f, F(1), F(0));
  f4 cutw = sat(.5f - sy * 2.2f), band = sel(vfract(sy * 17.f - T * .3f) < cutw * .75f, F(0), F(1));
  band = sel(sy > .07f, F(1), band);
  c = mix(c, mix(V(1.3f, .08f, .42f), V(1.7f, .85f, .10f), sat(sy * 2.f + .5f)), disc * band);
  c += V(1.f, .25f, .4f) * (vexp(-r * 3.5f) * .5f * sel(rd.z > 0.f, F(1), F(0)));
  // stars
  f4 a = rd.x * 90.f / vmax(rd.z, F(.1f)), b = rd.y * 90.f / vmax(rd.z, F(.1f));
  c += V(.8f, .8f, 1) * sel(hash(a, b) > .996f, sat(h * 3.f - .5f), F(0));
  return c;
}
static NOINLINE v3 facade(v3 p, v3 rd, f4 t) {
  CityMap m;
  f4 ix, iz, fx, fz, w, h;
  m.cell(p, ix, iz, fx, fz); m.dims(ix, iz, w, h);
  f4 id = hash(ix + 11.f, iz + 5.f);
  i4 upper = p.y > h + .002f;
  f4 ww = sel(upper, w * .6f, w);
  f4 dx = vabs(vabs(fx) - ww), dz = vabs(vabs(fz) - ww);
  i4 roof = (dx > .02f) & (dz > .02f), sidex = dx < dz;
  f4 s = sel(sidex, fz, fx), oth = vmin(ww - vabs(s), F(1));
  // windows, blended to their average where they get smaller than a pixel
  f4 wx = s * 6.f, wy = p.y * 5.f, r = hash(wx + ix * 37.f + sel(sidex, F(500), F(0)), wy + iz * 91.f);
  f4 lx = vabs(vfract(wx) - .5f), ly = vabs(vfract(wy) - .5f);
  f4 mask = step01(.40f, .30f, lx) * step01(.36f, .26f, ly);
  f4 lod = sat(t * .035f - .25f);
  f4 on = step01(.62f, .66f, r + .12f * (id - .5f));
  f4 lit = mix(mask * on * (.5f + r), F(.2f), lod);
  v3 wc = mix(V(1.5f, .75f, .28f), V(.25f, .85f, 1.5f), step01(.35f, .6f, id));
  wc = sel(id > .82f, V(1.6f, .25f, 1.0f), wc);
  f4 facing = sel(sidex, vabs(rd.x), vabs(rd.z));
  v3 c = V(.018f, .02f, .045f) + wc * (lit * .75f);
  // glass picks up the sky
  f4 fr = 1.f - facing; fr = fr * fr;
  c += V(.55f, .16f, .32f) * (fr * .35f * sel(sidex, F(1), F(.3f)));
  // neon on corners and ledges; every building has its own colour and beat
  v3 nc = pal(id * 3.f, .0f, .55f, .3f) + V(.15f, 0, .2f);
  f4 neon = step01(.045f, .02f, oth) + step01(.05f, .02f, vabs(p.y - h + .03f));
  f4 pulse = .5f + 2.2f * kick * step01(.3f, .7f, vfract(id * 7.f)) + .4f * vsin(p.y * 2.f - T * 6.f);
  c += nc * (neon * sel(id > .35f, pulse, F(.04f)) * 1.5f);
  v3 rc = V(.03f, .02f, .05f) + nc * (step01(.1f, .0f, vmin(dx, dz)) * .4f);
  c = sel(roof, rc, c);
  // antenna lamps
  i4 ant = p.y > h * 1.28f + .07f;
  return sel(ant, V(3, .1f, .1f) * (sel(p.y > h * 1.28f + .95f, F(1), F(.008f)) * (.4f + kick * 2)), c);
}
static NOINLINE f4 city_march(v3 o, v3 rd, float far, int n) {
  f4 top = sel(rd.y > .001f, (15.f - o.y) / vmax(rd.y, F(.001f)), F(far));
  f4 bot = sel(rd.y < -.001f, -o.y / vmin(rd.y, F(-.001f)), F(far));
  f4 lim = vmin(F(far), vmin(vmax(top, F(0)), bot));
  f4 t = march(o, rd, F(.02f), lim, n, 1, CityMap{});
  return sel(t >= lim, sel(bot < far, -bot, F(far)), t); // negative: reached the street
}
static NOINLINE v3 haze(v3 c, v3 rd, f4 t) {
  f4 f = 1.f - vexp(t * -.015f);
  f4 s = sat(rd.z * .5f + .5f);
  return mix(c, mix(V(.10f, .05f, .24f), V(.62f, .14f, .30f), s * s * s), f);
}
static v3 city(v3 rd, f4 &glow) {
  f4 t = city_march(ro, rd, 95, 110);
  i4 ground = t < 0.f, sky = t >= 94.f;
  t = vabs(t);
  v3 p = ro + rd * t, c = V(0, 0, 0);
  if (any(~ground & ~sky)) c = facade(p, rd, t);
  if (any(ground)) {
    // wet asphalt: ripples bend the mirror ray, puddles decide how strong it is
    f4 wet = step01(.3f, .7f, noise(p.x * 1.3f, p.z * 1.3f));
    f4 amp = .05f * (1.f - wet * .8f) / (1.f + t * .06f);
    v3 n = norm({(noise(p.x * 9.f, p.z * 9.f + T) - .5f) * amp, F(1), (noise(p.x * 9.f + 40.f, p.z * 9.f) - .5f) * amp * 3.f});
    v3 r = reflect(rd, n); r.y = vabs(r.y) + .002f;
    v3 q = {p.x, F(.005f), p.z};
    f4 t2 = city_march(q, r, 60, 44);
    i4 miss = (t2 >= 59.f) | (t2 < 0.f);
    v3 rc = haze(sel(miss, dusk(r), facade(q + r * vabs(t2), r, t + t2)), r, sel(miss, F(0), t2));
    f4 fr = 1.f - sat(-rd.y); fr = fr * fr; fr = fr * fr;
    v3 g = V(.02f, .02f, .035f) + rc * ((.18f + .75f * fr) * (.45f + .55f * wet));
    // road grid and traffic on every street
    f4 cx = p.x - vround(p.x * (1 / CELL)) * CELL, cz = p.z - vround(p.z * (1 / CELL)) * CELL;
    f4 dash = step01(.022f, .01f, vabs(cx)) * step01(.2f, .3f, vfract(p.z)) * sel(vabs(cz) > .8f, F(1), F(0));
    g += V(.1f, .8f, 1.2f) * (dash * (.35f + kick));
    f4 lane = sel(cx > 0.f, F(1), F(-1)), lx = vabs(cx) - .36f, id = hash(vround(p.x * (1 / CELL)) * lane, F(3));
    f4 cz2 = (vfract(p.z * .125f - lane * (T * .55f + id * 9.f)) - .5f) * 8.f;
    lx = vabs(lx) - .08f;
    f4 lamp = vexp((lx * lx * 700.f + cz2 * cz2 * 60.f) * -1.f);
    f4 trail = vexp(lx * lx * -900.f) * sat(1.f - vabs(cz2 + lane * 1.2f) * .8f);
    g += sel(lane > 0.f, V(3, .15f, .15f), V(2.6f, 2.4f, 2)) * (lamp + trail * .35f);
    c = sel(ground, g, c);
  }
  c = sel(sky, dusk(rd), haze(c, rd, t));
  glow = sat(lum(c) - .75f) * .75f;
  return tone(c);
}

// ------------------------------------------------------------------ folded temple
static v3 orb;
constexpr float TS = 3; // world units per fractal unit
struct TempleMap {
  M f4 operator()(v3 p) const {
    p = p * (1 / TS);
    // slow twist along the nave
    f4 a = p.z * .22f, c = hotsin(a + PI / 2), s = hotsin(a);
    p = {p.x * c - p.y * s, p.x * s + p.y * c, p.z};
    f4 d = F(-1e3f);
    float k = 1;
    for (int i = 0; i < 4; i++) {
      // fold space into one cell and carve a cross out of it
      v3 q = p * (k * .5f);
      f4 x = vabs(1.f - 3.f * vabs((q.x - vfloor(q.x)) * 2.f - 1.f)), y = vabs(1.f - 3.f * vabs((q.y - vfloor(q.y)) * 2.f - 1.f)),
         z = vabs(1.f - 3.f * vabs((q.z - vfloor(q.z)) * 2.f - 1.f));
      k *= 3;
      d = vmax(d, (vmin(vmax(x, y), vmin(vmax(y, z), vmax(z, x))) - 1.f) * (1 / k));
    }
    return d * TS;
  }
};
static v3 temple(v3 rd, f4 &glow, f4 dither) {
  TempleMap m;
  f4 t = march(ro, rd, F(.02f), F(34), 90, .92f, m);
  v3 p = ro + rd * t;
  v3 n = normal(p, .0015f + t * .0008f, m);
  v3 L = orb - p; f4 d2 = dot(L, L), dl = vsqrt(d2); v3 l = L * (1.f / dl);
  f4 dif = sat(dot(n, l)), sh = shadow(p + n * .012f, l, dl - .2f, 26, 9, m);
  f4 ao = occlusion(p, n, .09f, m);
  v3 stone = mix(V(.55f, .42f, .30f), V(.30f, .34f, .42f), noise(p.x * 3.f + p.y * 2.f, p.z * 3.f));
  v3 gold = V(1.9f, 1.05f, .42f) * (1 + .7f * kick);
  v3 h = norm(l - rd);
  v3 c = stone * gold * (dif * sh * 8.f / (d2 + 3.f));
  c += gold * (pow8(pow8(sat(dot(n, h)))) * sh * 2.5f / (d2 + 1.f));
  c += stone * V(.10f, .20f, .42f) * (ao * (.5f + .5f * n.y)) + stone * V(.18f, .05f, .2f) * (ao * sat(-n.y));
  // glyph lines glowing deep in the carvings
  f4 vein = step01(.05f, .0f, vabs(vfract(p.z * .25f - T * .5f) - .5f)) * step01(.6f, .1f, ao);
  c += V(.1f, 1.1f, 1.5f) * (vein * (.25f + .9f * kick));
  c = mix(V(.015f, .025f, .06f), c, vexp(t * -.085f));
  // light shafts: is the orb visible from points along the ray?
  f4 sum = F(0), seg = vmin(t, F(13)) * (1 / 9.f);
  for (int i = 0; i < 9; i++) {
    v3 q = ro + rd * (seg * (dither + (float)i)), D = orb - q;
    f4 vis = F(1);
    for (int j = 1; j < 6; j++) { v3 e = q + D * F(j * .155f); vis = vmin(vis, called<TempleMap>(e.x, e.y, e.z)); }
    sum = sum + sat(vis * 14.f) / (dot(D, D) + 1.2f);
  }
  c += gold * (sum * seg * .085f);
  // the orb itself
  v3 o = orb - ro; f4 b = dot(o, rd), e = dot(o, o) - b * b;
  c += sel(b < t, gold * (.012f / (e + .008f)), V(0, 0, 0));
  glow = sat(lum(c) - .7f) * .7f;
  return tone(c);
}

// ------------------------------------------------------------------ the core
static float blob[5][3], ringc[2], rings[2], amp;
struct CoreMap {
  M f4 body(v3 p) const {
    f4 r = len(p);
    f4 d = r - 1.05f - amp * hotsin(p.x * 4.f + T * 2.1f) * hotsin(p.y * 4.f + T * 1.7f) * hotsin(p.z * 4.f);
    for (auto &b : blob) d = smin(d, len(p - V(b[0], b[1], b[2])) - .34f, .7f);
    return d;
  }
  M f4 hoops(v3 p) const {
    f4 best = F(1e3f);
    for (int i = 0; i < 2; i++) {
      f4 y = p.y * ringc[i] - p.z * rings[i], z = p.y * rings[i] + p.z * ringc[i];
      f4 q = vsqrt((i ? y * y : p.x * p.x) + z * z) - (2.5f + i * .45f), o = i ? p.x : y;
      best = vmin(best, vmax(vabs(q) - .05f, vabs(o) - .11f));
    }
    return best;
  }
  M f4 pillars(v3 p) const {
    // twelve-fold symmetry by folding the plane
    f4 ax = vabs(p.x), az = vabs(p.z), x = vmax(ax, az), z = vmin(ax, az); // at 45 degrees
    f4 k = vmin(x * .2588f - z * .9659f, F(0)) * 2.f;                     // then at 15
    x = x - k * .2588f; z = z + k * .9659f;
    return box({x - 6.8f, p.y - 1.f, z}, .32f, 4, .32f);
  }
  M f4 operator()(v3 p) const { return vmin(vmin(body(p) * .7f, hoops(p)), vmin(p.y + 3.2f, pillars(p))); }
};
static NOINLINE v3 core_sky(v3 rd) {
  f4 h = vabs(rd.y);
  f4 a = vatan2(rd.x, rd.z);
  v3 c = mix(V(.10f, .025f, .15f), V(.008f, .01f, .035f), sat(h * 1.8f));
  f4 beam = pow8(.5f + .5f * vsin(a * 6.f + T * .5f)) * vexp(h * -2.5f);
  c += V(.9f, .2f, .6f) * (beam * .35f);
  return c + V(1.2f, 1.6f, 2.2f) * step01(.82f, .95f, rd.y); // softbox overhead
}
static NOINLINE v3 core_shade(v3 p, v3 n, v3 rd, f4 t, f4 &mirror, f4 lod) {
  CoreMap m;
  f4 b = m.body(p) * .7f, hp = m.hoops(p), pl = m.pillars(p);
  i4 isb = b < .02f, ish = hp < .02f, isp = pl < .03f;
  f4 fr = 1.f - sat(-dot(rd, n)); fr = fr * fr * fr;
  // floor
  f4 r = vsqrt(p.x * p.x + p.z * p.z);
  f4 gl = vmin(vabs(vfract(p.x) - .5f), vabs(vfract(p.z) - .5f));
  f4 wave = vexp(vabs(r - fract(T / BEAT) * 9.f) * -2.5f);
  v3 c = V(.012f, .012f, .025f) + V(.1f, .9f, 1.3f) * (step01(.035f, .008f, gl) * (.12f + 1.6f * wave) / (1.f + r * .12f));
  mirror = .22f + .6f * fr;
  // pillars: a running light in each
  v3 pc = V(.03f, .025f, .05f) +
          V(1.6f, .25f, .8f) * mix(step01(.12f, .05f, vabs(vfract(p.y * .5f - T) - .5f)), F(.17f), lod) * (.4f + 1.5f * kick);
  c = sel(isp, pc, c); mirror = sel(isp, F(.12f), mirror);
  c = sel(ish, V(1.6f, .62f, .12f) * (.55f + 1.1f * kick), c); mirror = sel(ish, F(.1f), mirror);
  // liquid metal with heat inside
  v3 core = pal(n.y * .25f + len(p) * .3f + T * .05f, .0f, .2f, .45f) * (.05f + .10f * kick);
  c = sel(isb, core, c); mirror = sel(isb, .55f + .45f * fr, mirror);
  f4 fog = vexp(t * -.05f);
  mirror = mirror * fog;
  return mix(V(.06f, .015f, .09f), c, fog);
}
static v3 core(v3 rd, f4 &glow) {
  CoreMap m;
  f4 t = march(ro, rd, F(.02f), F(30), 90, .95f, m);
  i4 hit = t < 30.f;
  v3 c = core_sky(rd);
  if (any(hit)) {
    v3 p = ro + rd * t, n = normal(p, F(.0025f), m);
    f4 k, k2;
    v3 s = core_shade(p, n, rd, t, k, F(0));
    f4 ao = occlusion(p, n, .12f, m);
    v3 r = reflect(rd, n), q = p + n * .02f;
    f4 t2 = march(q, r, F(.03f), F(22), 48, .98f, m);
    v3 e = core_sky(r);
    i4 h2 = t2 < 22.f;
    if (any(h2)) {
      v3 p2 = q + r * t2, n2 = normal(p2, F(.004f), m);
      v3 s2 = core_shade(p2, n2, r, t2, k2, sel(m.body(p) < .02f, F(1), F(0))); // lights shrink below a pixel in the metal
      e = sel(h2, s2 + core_sky(reflect(r, n2)) * k2, e);
    }
    c = sel(hit, s + e * mix(V(1, 1, 1), V(1, .82f, .72f), F(.6f)) * (k * (.35f + .65f * ao)), c);
  }
  glow = sat(lum(c) - .8f) * .7f;
  return tone(c * 1.15f);
}

// ------------------------------------------------------------------ dispatch
void setup3d(float t) {
  T = t; kick = kick_env(t, 5);
  float l;
  if (t < T_CITY) {
    // starts with the glass exactly filling the picture, ends by diving through it
    l = t - T_ROOM;
    float k = smooth(.3f, 4.2f, l) * (1 - smooth(5.9f, 7.9f, l)), in = smooth(6.2f, 8, l);
    look(k * (2.1f + .8f * sinf_(l * .5f)), k * 1.0f, 1.6f + k * 5.4f - in * 1.2f, 0, -.35f * k, -10 * (1 - k), 0, 1.6f);
  } else if (t < T_TEMPLE) {
    l = t - T_CITY;
    float rise = smooth(8, 13, l) - smooth(17, 21.5f, l), z = l * 5.2f + 1.2f * sinf_(l * .7f);
    float x = .28f * sinf_(l * .6f), y = .75f + 9.5f * rise + .2f * sinf_(l * .5f);
    float yaw = sinf_(l * .55f) * (.12f + .75f * rise);
    look(x, y, z, x + sinf_(yaw), y + .10f - .52f * rise, z + cosf_(yaw), -yaw * .3f + .06f * sinf_(l * .8f), 1.35f);
  } else if (t < T_CORE) {
    l = t - T_TEMPLE;
    float z = l * 1.9f;
    orb = V(.45f * sinf_(l * .9f), .35f * sinf_(l * 1.3f), z + 6.2f + 1.6f * sinf_(l * .45f));
    look(.35f * sinf_(l * .4f), .3f * cosf_(l * .5f), z, .5f * sinf_(l * .31f), .4f * sinf_(l * .43f), z + 3, l * .13f, 1.15f);
  } else {
    l = t - T_CORE;
    amp = .12f + .16f * kick;
    for (int i = 0; i < 5; i++) {
      float a = l * (1.1f + i * .17f) + i * 1.257f, r = 1.25f + .35f * sinf_(l * 1.3f + i * 2);
      blob[i][0] = r * cosf_(a); blob[i][1] = r * .8f * sinf_(a * 1.3f + i); blob[i][2] = r * sinf_(a);
    }
    for (int i = 0; i < 2; i++) { ringc[i] = cosf_(l * (.9f + i * .5f)); rings[i] = sinf_(l * (.9f + i * .5f)); }
    float a = l * .42f, r = 5.6f - 1.3f * smooth(0, 9, l) - .15f * kick;
    look(r * sinf_(a), .7f + 1.3f * sinf_(l * .4f), r * cosf_(a), 0, -.1f, 0, .12f * sinf_(l * .7f), 1.35f);
  }
}
v3 modern(f4 u, f4 v, f4 &glow) {
  v3 rd = norm(right * u + up * v + fwd * foc);
  if (T < T_CITY) return room(rd, glow);
  if (T < T_TEMPLE) return city(rd, glow);
  if (T < T_CORE) return temple(rd, glow, hash(u * 997.f, v * 991.f + T * 60.f));
  return core(rd, glow);
}
