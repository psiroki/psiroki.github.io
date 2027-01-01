/**
 * @file
 * Maths functions that the freestanding wasm build has to import from JavaScript. Native code
 * gets them from the C library.
 */
#pragma once
#ifdef __wasm__
#define IMPORT(n) __attribute__((import_module("env"), import_name(#n)))
IMPORT(sin) double sin_(double);
IMPORT(cos) double cos_(double);
IMPORT(atan2) double atan2_(double, double);
IMPORT(exp) double exp_(double);
IMPORT(pow) double pow_(double, double);
#else
#include <math.h>
static inline double sin_(double v) { return sin(v); }
static inline double cos_(double v) { return cos(v); }
static inline double atan2_(double y, double x) { return atan2(y, x); }
static inline double exp_(double v) { return exp(v); }
static inline double pow_(double a, double b) { return pow(a, b); }
#endif
static inline double sqrt_(double v) { return __builtin_sqrt(v); }
#define PI 3.14159265358979
