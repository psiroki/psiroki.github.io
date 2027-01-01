// Puts the programs together from web/shaders.glsl, which is built into the executable.
#pragma once
#define PROGRAM_NAMES(X) X(box) X(tree) X(ground) X(paint) X(holo) X(shadow) X(car) X(halo) X(rain) X(splash) X(puff) X(sky) X(down) X(up) X(final)
enum {
#define X(n) P_##n,
  PROGRAM_NAMES(X)
#undef X
  PROGRAMS
};
extern const char *const program_names[PROGRAMS];
// The source of one stage (0 vertex, 1 fragment). Free it when done.
enum { N_LIGHTS, N_TAPS, N_RIPPLES, N_PLAIN, N_RAW, NUMBERS };
char *shader_source(int program, int stage, const int numbers[NUMBERS]);
