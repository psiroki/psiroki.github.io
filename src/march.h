// Packet raymarching helpers. Map is a distance function f4(v3); each scene instantiates its own copy.
#pragma once
#include "timeline.h"

I f4 box(v3 p, float x, float y, float z) {
  v3 q = {vabs(p.x) - x, vabs(p.y) - y, vabs(p.z) - z};
  v3 o = {vmax(q.x, F(0)), vmax(q.y, F(0)), vmax(q.z, F(0))};
  return len(o) + vmin(vmax(q.x, vmax(q.y, q.z)), F(0));
}
I f4 smin(f4 a, f4 b, float k) {
  f4 h = vmax(k - vabs(a - b), F(0)) * (1 / k);
  return vmin(a, b) - h * h * (k * .25f);
}
// Only the primary march inlines the distance function; everything else calls this single copy,
// which is what keeps five scenes inside the size limit.
template <class Map> static NOINLINE f4 called(f4 x, f4 y, f4 z) { return Map{}({x, y, z}); }
// Distance along the ray; >= tmax means miss.
template <class Map> static NOINLINE f4 march(v3 ro, v3 rd, f4 t, f4 tmax, int n, float relax, Map map) {
  i4 live = t < tmax;
  while (n-- && any(live)) {
    f4 d = map(ro + rd * t);
    live &= d > t * .0012f + .0006f;
    t = sel(live, t + d * relax, t);
    live &= t < tmax;
  }
  return t;
}
template <class Map> static NOINLINE v3 normal(v3 p, f4 e, Map) {
  auto at = [](v3 q) { return called<Map>(q.x, q.y, q.z); };
  f4 a = at({p.x + e, p.y - e, p.z - e}), b = at({p.x - e, p.y - e, p.z + e}),
     c = at({p.x - e, p.y + e, p.z - e}), d = at({p.x + e, p.y + e, p.z + e});
  return norm({a - b - c + d, c + d - a - b, b + d - a - c});
}
// Soft shadow towards a light at distance tmax
template <class Map> static NOINLINE f4 shadow(v3 p, v3 l, f4 tmax, int n, float k, Map) {
  auto at = [](v3 q) { return called<Map>(q.x, q.y, q.z); };
  f4 t = F(.03f), r = F(1);
  while (n--) {
    f4 d = at(p + l * t);
    r = vmin(r, sel(t < tmax, d * k / t, F(1)));
    t = t + clamp(d, .02f, .6f);
    if (!any((r > .01f) & (t < tmax))) break;
  }
  return sat(r);
}
template <class Map> static NOINLINE f4 occlusion(v3 p, v3 n, float s, Map) {
  auto at = [](v3 q) { return called<Map>(q.x, q.y, q.z); };
  f4 o = F(0);
  float w = 1;
  for (int i = 1; i < 5; i++) { f4 h = F(i * s); o = o + (h - at(p + n * h)) * w; w *= .6f; }
  return sat(1.f - o * (.8f / s));
}
