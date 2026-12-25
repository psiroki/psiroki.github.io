// Freestanding runtime: 4-lane SIMD floats, maths, noise, raymarching interface.
#pragma once
#include <wasm_simd128.h>
typedef float f4 __attribute__((vector_size(16)));
typedef int i4 __attribute__((vector_size(16)));
typedef unsigned u4 __attribute__((vector_size(16)));
typedef struct { f4 x, y, z; } V;          // four 3D vectors
typedef struct { float x, y, z; } P3;      // one 3D vector
#define EXPORT(n) __attribute__((export_name(#n)))
#define S static inline __attribute__((always_inline))
#define NI __attribute__((noinline))
#define PI 3.14159265f
#ifdef PREVIEW          // still image for link previews: twice 1200x630, no size limit
#define MAXW 2400
#define MAXH 1260
#define DS 5            // bloom buffers are 1/DS of the picture
#define FINE 8          // extra light-ray samples
#define RAYFADE .99361f // .95 ^ (1 / FINE)
#define GRAIN 1
#else
#define MAXW 640
#define MAXH 360
#define DS 4
#define FINE 1
#define RAYFADE .95f
#define GRAIN 5
#endif
#define FAR 90.f

S f4 F(float a) { return (f4)wasm_f32x4_splat(a); }
S f4 mn(f4 a, f4 b) { return (f4)wasm_f32x4_pmin((v128_t)a, (v128_t)b); }
S f4 mx(f4 a, f4 b) { return (f4)wasm_f32x4_pmax((v128_t)a, (v128_t)b); }
S f4 ab(f4 a) { return (f4)wasm_f32x4_abs((v128_t)a); }
S f4 fl(f4 a) { return (f4)wasm_f32x4_floor((v128_t)a); }
S f4 rnd(f4 a) { return (f4)wasm_f32x4_nearest((v128_t)a); }
S f4 fr(f4 a) { return a - fl(a); }
S f4 sq(f4 a) { return (f4)wasm_f32x4_sqrt((v128_t)a); }
S f4 sel(i4 m, f4 a, f4 b) { return (f4)wasm_v128_bitselect((v128_t)a, (v128_t)b, (v128_t)m); }
S int any(i4 m) { return wasm_v128_any_true((v128_t)m); }
S i4 toi(f4 a) { return (i4)wasm_i32x4_trunc_sat_f32x4((v128_t)a); }
S f4 tof(i4 a) { return (f4)wasm_f32x4_convert_i32x4((v128_t)a); }
S f4 cl(f4 a, float lo, float hi) { return mn(mx(a, F(lo)), F(hi)); }
S f4 sat(f4 a) { return cl(a, 0, 1); }
S f4 mix(f4 a, f4 b, f4 k) { return a + (b - a) * k; }
S f4 sst(float a, float b, f4 x) { x = sat((x - a) * (1 / (b - a))); return x * x * (3 - 2 * x); }

NI f4 vsin(f4 x);
S f4 vcos(f4 x) { return vsin(x + PI * .5f); }
NI f4 vexp(f4 x);                 // e^x
NI f4 vpow(f4 a, float b);        // a^b, a>0
NI f4 vatan(f4 x);
NI f4 ang(f4 y, f4 x);            // atan2
NI f4 hash(f4 n);                 // 0..1 from an integral float
NI f4 noise(f4 x, f4 y);          // 2D value noise 0..1
NI f4 fbm(f4 x, f4 y);

S float fmin_(float a, float b) { return a < b ? a : b; }
S float fmax_(float a, float b) { return a > b ? a : b; }
S float clampf(float a, float l, float h) { return fmin_(fmax_(a, l), h); }
S float sstf(float a, float b, float x) { x = clampf((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }
S float lerp(float a, float b, float k) { return a + (b - a) * k; }
S float sqf(float x) { return __builtin_sqrtf(x); }
S float flf(float x) { return __builtin_floorf(x); }
NI float sinf_(float x);
S float cosf_(float x) { return sinf_(x + PI * .5f); }
NI float expf_(float x);
NI float hashf(float n);

S V v3(f4 x, f4 y, f4 z) { return (V){x, y, z}; }
S V vf(float x, float y, float z) { return (V){F(x), F(y), F(z)}; }
S V rgb(unsigned c) { return vf((c >> 16 & 255) * (1 / 255.f), (c >> 8 & 255) * (1 / 255.f), (c & 255) * (1 / 255.f)); }
S V add(V a, V b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
S V sub(V a, V b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
S V mulv(V a, V b) { return v3(a.x * b.x, a.y * b.y, a.z * b.z); }
S V mul(V a, f4 k) { return v3(a.x * k, a.y * k, a.z * k); }
S V mad(V a, V b, f4 k) { return v3(a.x + b.x * k, a.y + b.y * k, a.z + b.z * k); }
S V mixv(V a, V b, f4 k) { return mad(a, sub(b, a), k); }
S V selv(i4 m, V a, V b) { return v3(sel(m, a.x, b.x), sel(m, a.y, b.y), sel(m, a.z, b.z)); }
S f4 dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
S f4 len(V a) { return sq(dot(a, a)); }
S f4 len2(f4 x, f4 y) { return sq(x * x + y * y); }
S V nrm(V a) { return mul(a, 1 / (len(a) + 1e-9f)); }
S V off(V p, float x, float y, float z) { return v3(p.x - x, p.y - y, p.z - z); }
S V rotY(V p, float c, float s) { return v3(p.x * c - p.z * s, p.y, p.x * s + p.z * c); }

// --- renderer interface ---
typedef f4 (*Map)(V p);
typedef struct {
  float start;
  void (*setup)(void);          // per frame: camera and globals
  Map map;                      // distance field, or 0 for 2D scenes
  V (*shade)(V rd, f4 t);       // colour; 2D scenes get rd=(px,py,0)
  void (*over)(int y0, int y1); // additive overlay
} Scene;
extern Scene scenes[];
#define NSCENES 8
#define END 184.f
#define NEW_FRAME static float seen = -1; int fresh = seen != T; seen = T
extern int W, H;
extern float T, L;              // global time, scene-local time
extern float beat;              // 1 on every beat, decaying
extern f4 M;                    // material written by the last map() call
extern V ro;                    // camera position
extern float rayx, rayy, rayk;  // god rays: centre (screen coords) and strength
extern f4 acc[MAXW * MAXH];     // float RGBA accumulation buffer

NI void cam(P3 eye, P3 at, float fov, float roll);
NI int project(P3 p, float *sx, float *sy, float *z); // to pixel coordinates
NI void splat(float x, float y, float r, f4 col, int y0, int y1);
V normal(Map m, V p, float e);
f4 shadow(Map m, V p, V l, f4 dist, float k);      // l normalised
f4 ao(Map m, V p, V n);
f4 march(Map m, V o, V rd, f4 t, int steps);
NI f4 glow(V rd, f4 t, float x, float y, float z);    // in-scatter from a point light
NI f4 stars(V rd);
NI V palette(f4 m);
NI V rose(f4 x, f4 y);                                // rose window, radius 1
NI V flare(f4 x, f4 y, float cross);                  // the star, turning into a cross
void draw_text(void);
#define TINT(c, k) mul(rgb(c), k)
