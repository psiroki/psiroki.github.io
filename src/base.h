/**
 * @file
 * Shared basics: integer types, the hash, noise. Freestanding, no libc: the same files are
 * built into the web version's wasm and into the native game.
 */
#pragma once
#include <stdint.h>
#ifdef __wasm__
#define EXPORT(n) __attribute__((export_name(#n)))
#else
#define EXPORT(n)        // declared for native code in core.h
#endif
#define D 240            // district size in metres

static inline double fl(double v) { return __builtin_floor(v); }
static inline double mind(double a, double b) { return a < b ? a : b; }
static inline double maxd(double a, double b) { return a > b ? a : b; }
static inline double clampd(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
static inline double lerpd(double a, double b, double t) { return a + (b - a) * t; }
static inline double roundd(double v) { return fl(v + 0.5); }
static inline double absd(double v) { return v < 0 ? -v : v; }
static inline int imin(int a, int b) { return a < b ? a : b; }

/** squirrelHash. For a fixed seed it is a bijection on the position. */
static inline uint32_t sq(uint32_t position, uint32_t seed) {
  uint32_t m = position;
  m *= 0xd2a80a3fu; m += seed;
  m ^= m >> 9;  m += 0xa884f197u;
  m ^= m >> 11; m *= 0x6c736f4bu;
  m ^= m >> 13; m += 0xb79f3abbu;
  m ^= m >> 15; m *= 0x1b56c4f5u;
  return m ^ (m >> 17);
}

/** World seed. */
extern uint32_t S;

/** Hash of (channel, a, b): one channel per kind of decision. See CHANNELS in city.c. */
static inline uint32_t H2(int ch, int a, int b) { return sq(b, sq(a, sq(ch, S))); }
static inline uint32_t H3(int ch, int a, int b, int c) { return sq(c, H2(ch, a, b)); }
/** Turns a hash into a number from 0 to 1. R2 and R3 are H2 and H3 as such numbers. */
static inline double u01(uint32_t h) { return h * (1.0 / 4294967296.0); }
static inline double R2(int ch, int a, int b) { return u01(H2(ch, a, b)); }
static inline double R3(int ch, int a, int b, int c) { return u01(H3(ch, a, b, c)); }

/**
 * A short random stream owned by exactly one unit. Draw once per statement: compilers evaluate
 * the arguments of a call in different orders, which would give every build its own city.
 */
typedef struct { uint32_t seed, n; } Rng;
/** The next number of the stream, any 32 bits. */
static inline uint32_t rngu(Rng *r) { return sq(r->n++, r->seed); }
/** The next number of the stream, from 0 to 1. */
static inline double rng(Rng *r) { return u01(rngu(r)); }

/** Smooth noise from 0 to 1 with one random value per whole (x, y). */
static inline double vnoise(int ch, double x, double y) {
  double fx = fl(x), fy = fl(y);
  int xi = (int)(int64_t)fx, yi = (int)(int64_t)fy;
  double u = x - fx, v = y - fy;
  u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
  return lerpd(lerpd(R2(ch, xi, yi), R2(ch, xi + 1, yi), u),
               lerpd(R2(ch, xi, yi + 1), R2(ch, xi + 1, yi + 1), u), v);
}
/** vnoise() with a second, finer layer, which uses the next channel. */
static inline double fbm(int ch, double x, double y) {
  return 0.65 * vnoise(ch, x, y) + 0.35 * vnoise(ch + 1, 2.1 * x + 17, 2.1 * y - 9);
}
