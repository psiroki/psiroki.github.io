// Freestanding math. f4 = four pixels side by side, v3 = four 3D vectors.
#pragma once
#include <wasm_simd128.h>
typedef float f4 __attribute__((vector_size(16)));
typedef int i4 __attribute__((vector_size(16)));
typedef unsigned u4 __attribute__((vector_size(16)));
typedef unsigned char u8;
#define I static inline __attribute__((always_inline))
#define M inline __attribute__((always_inline)) // for member functions
#define NOINLINE __attribute__((noinline))
#define SHARED inline NOINLINE // one copy in the binary, called from everywhere
constexpr float PI = 3.14159265f, TAU = 6.2831853f;

// ---- scalar
I float absf(float x) { return __builtin_fabsf(x); }
I float floorf_(float x) { return __builtin_floorf(x); }
I float fract(float x) { return x - floorf_(x); }
I float sqrtf_(float x) { return __builtin_sqrtf(x); }
I float minf(float a, float b) { return a < b ? a : b; }
I float maxf(float a, float b) { return a > b ? a : b; }
I float clampf(float x, float a, float b) { return minf(maxf(x, a), b); }
I float mixf(float a, float b, float k) { return a + (b - a) * k; }
SHARED float smooth(float a, float b, float x) { x = clampf((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }

// ---- vector
I f4 F(float x) { return (f4){x, x, x, x}; }
I f4 vmin(f4 a, f4 b) { return (f4)wasm_f32x4_pmin((v128_t)a, (v128_t)b); }
I f4 vmax(f4 a, f4 b) { return (f4)wasm_f32x4_pmax((v128_t)a, (v128_t)b); }
I f4 vabs(f4 a) { return (f4)wasm_f32x4_abs((v128_t)a); }
I f4 vsqrt(f4 a) { return (f4)wasm_f32x4_sqrt((v128_t)a); }
I f4 vfloor(f4 a) { return (f4)wasm_f32x4_floor((v128_t)a); }
I f4 vround(f4 a) { return (f4)wasm_f32x4_nearest((v128_t)a); }
I f4 vfract(f4 a) { return a - vfloor(a); }
I i4 toi(f4 a) { return (i4)wasm_i32x4_trunc_sat_f32x4((v128_t)a); }
I f4 tof(i4 a) { return (f4)wasm_f32x4_convert_i32x4((v128_t)a); }
I f4 sel(i4 m, f4 a, f4 b) { return (f4)wasm_v128_bitselect((v128_t)a, (v128_t)b, (v128_t)m); }
I bool any(i4 m) { return wasm_v128_any_true((v128_t)m); }
I f4 clamp(f4 x, float a, float b) { return vmin(vmax(x, F(a)), F(b)); }
I f4 sat(f4 x) { return clamp(x, 0, 1); }
I f4 mix(f4 a, f4 b, f4 k) { return a + (b - a) * k; }
SHARED f4 step01(float a, float b, f4 x) { x = sat((x - a) * (1.f / (b - a))); return x * x * (3.f - 2.f * x); }
I f4 hotsin(f4 x) { // inlined, for distance functions
  x = x * (1 / TAU); x = x - vround(x);
  f4 y = x * (8.f - 16.f * vabs(x));
  return y * (.775f + .225f * vabs(y));
}
SHARED f4 vsin(f4 x) { return hotsin(x); }
SHARED f4 vcos(f4 x) { return hotsin(x + PI / 2); }
I f4 vexp2(f4 x) {
  x = clamp(x, -120, 120);
  f4 f = vfloor(x), r = x - f;
  return (1.f + r * (.695502f + r * (.226173f + r * .078325f))) * (f4)((toi(f) + 127) << 23);
}
SHARED f4 vexp(f4 x) { return vexp2(x * 1.442695f); }
SHARED f4 vatan2(f4 y, f4 x) {
  f4 ax = vabs(x), ay = vabs(y);
  f4 a = vmin(ax, ay) / vmax(vmax(ax, ay), F(1e-9f)), s = a * a;
  f4 r = ((-.0464964749f * s + .15931422f) * s - .327622764f) * s * a + a;
  r = sel(ay > ax, PI / 2 - r, r);
  r = sel(x < 0.f, PI - r, r);
  return sel(y < 0.f, -r, r);
}
I f4 ihash(i4 x, i4 y) {
  u4 h = (u4)x * 374761393u + (u4)y * 668265263u + 0x9E3779B9u;
  h = (h ^ (h >> 13)) * 1274126177u;
  h ^= h >> 16;
  return tof((i4)(h & 0xffffffu)) * (1.f / 16777216.f);
}
SHARED f4 hash(f4 x, f4 y) { return ihash(toi(vfloor(x)), toi(vfloor(y))); }
SHARED f4 noise(f4 x, f4 y) {
  f4 fx = vfloor(x), fy = vfloor(y), u = x - fx, v = y - fy;
  i4 ix = toi(fx), iy = toi(fy);
  u = u * u * (3.f - 2.f * u); v = v * v * (3.f - 2.f * v);
  return mix(mix(ihash(ix, iy), ihash(ix + 1, iy), u), mix(ihash(ix, iy + 1), ihash(ix + 1, iy + 1), u), v);
}

SHARED float sinf_(float x) { return vsin(F(x))[0]; }
SHARED float cosf_(float x) { return vsin(F(x + PI / 2))[0]; }
SHARED float exp2f_(float x) { return vexp2(F(x))[0]; }
SHARED float expf_(float x) { return vexp2(F(x * 1.442695f))[0]; }

struct v3 { f4 x, y, z; };
I v3 V(float x, float y, float z) { return {F(x), F(y), F(z)}; }
I v3 operator+(v3 a, v3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
I v3 operator-(v3 a, v3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
I v3 operator*(v3 a, v3 b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
I v3 operator*(v3 a, f4 b) { return {a.x * b, a.y * b, a.z * b}; }
I v3 operator*(v3 a, float b) { return {a.x * b, a.y * b, a.z * b}; }
I v3 &operator+=(v3 &a, v3 b) { a = a + b; return a; }
I f4 dot(v3 a, v3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
I f4 len(v3 a) { return vsqrt(dot(a, a)); }
SHARED v3 norm(v3 a) { return a * (1.f / vsqrt(dot(a, a) + 1e-12f)); }
I v3 mix(v3 a, v3 b, f4 k) { return a + (b - a) * k; }
I v3 sel(i4 m, v3 a, v3 b) { return {sel(m, a.x, b.x), sel(m, a.y, b.y), sel(m, a.z, b.z)}; }
I v3 reflect(v3 d, v3 n) { return d - n * (2.f * dot(d, n)); }
I void rot(f4 &a, f4 &b, float ang) {
  float c = cosf_(ang), s = sinf_(ang);
  f4 t = a * c - b * s; b = a * s + b * c; a = t;
}
// cosine palette, phase-shifted per channel
SHARED v3 pal(f4 x, float r = 0, float g = .33f, float b = .67f) {
  return {.5f + .5f * vcos((x + r) * TAU), .5f + .5f * vcos((x + g) * TAU), .5f + .5f * vcos((x + b) * TAU)};
}
