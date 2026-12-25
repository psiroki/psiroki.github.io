// Distance primitives and the shared cast of figures.
#pragma once
#include "rt.h"
S f4 smin(f4 a, f4 b, float k) { f4 h = mx(k - ab(a - b), F(0)); return mn(a, b) - h * h * (.25f / k); }
S f4 caps(V p, float ax, float ay, float az, float bx, float by, float bz, float r0, float r1) {
  bx -= ax; by -= ay; bz -= az;
  V q = off(p, ax, ay, az);
  f4 h = sat((q.x * bx + q.y * by + q.z * bz) * (1 / (bx * bx + by * by + bz * bz)));
  return len(v3(q.x - bx * h, q.y - by * h, q.z - bz * h)) - (r0 + (r1 - r0) * h);
}
S f4 ball(V p, float x, float y, float z, float r) { return len(off(p, x, y, z)) - r; }
S f4 box(V p, float x, float y, float z, float r) {
  V q = v3(ab(p.x) - (x - r), ab(p.y) - (y - r), ab(p.z) - (z - r));
  return len(v3(mx(q.x, F(0)), mx(q.y, F(0)), mx(q.z, F(0)))) + mn(mx(q.x, mx(q.y, q.z)), F(0)) - r;
}
S f4 torus(f4 a, f4 b, f4 c, float r, float w) { return len2(len2(a, b) - r, c) - w; }
#define PUT(d, e, m) do { f4 e_ = (e); i4 k_ = e_ < d; d = sel(k_, e_, d); M = sel(k_, F(m), M); } while (0)
// Skip detail when the whole packet is far from a bounding sphere; else run the body.
#define NEAR(p, cx, cy, cz, r, d, ...) do { f4 b_ = ball(p, cx, cy, cz, r); \
  if (any((b_ < .2f) & (b_ < d))) { __VA_ARGS__; } else d = mn(d, b_ + .1f); } while (0)

// Robed figure facing +z, about 1.7 tall. kneel lowers it onto folded legs.
f4 figure(V p, f4 d, float robe, float veil, int kneel, int halo);
// Four-legged animal facing +x. kind: 0 ass, 1 ox, 2 camel, 3 sheep. walk: leg phase, <0 lying down
f4 beast(V p, f4 d, int kind, float walk);
f4 manger(V p, f4 d);   // with the Child
