/**
 * @file
 * Puts the programs together from web/shaders.glsl, which is built into the executable. The
 * format is described at the top of that file. The web version does the same in shaders.js.
 */
#pragma once

/** Every program listed in the PROGRAMS section of shaders.glsl. */
#define PROGRAM_NAMES(X) X(box) X(tree) X(ground) X(paint) X(holo) X(shadow) X(car) X(halo) X(rain) X(splash) X(puff) X(sky) X(down) X(up) X(final)
/** P_box, P_tree and so on. */
enum {
#define X(n) P_##n,
  PROGRAM_NAMES(X)
#undef X
  PROGRAMS
};
extern const char *const program_names[PROGRAMS];

/** The numbers that are written into the source: LIGHTS, TAPS, RIPPLES, PLAIN, RAW. */
enum { N_LIGHTS, N_TAPS, N_RIPPLES, N_PLAIN, N_RAW, NUMBERS };
/**
 * The complete source of one shader. Free it when done.
 * @param program P_box and so on
 * @param stage 0 for the vertex shader, 1 for the fragment shader
 */
char *shader_source(int program, int stage, const int numbers[NUMBERS]);
