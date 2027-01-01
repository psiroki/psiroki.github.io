/**
 * @file
 * Puts the shaders together, see shaders.h.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "shaders.h"

/** web/shaders.glsl, embedded by cmake/embed.cmake. Ends with a 0. */
extern const unsigned char shaders_glsl[];
extern const unsigned shaders_glsl_size;
const char *const program_names[PROGRAMS] = {
#define X(n) #n,
  PROGRAM_NAMES(X)
#undef X
};

/** Finds "//#NAME" at the start of a line. Returns the text after that line, and its length in size. */
static const char *section(const char *name, size_t len, size_t *size) {
  for (const char *p = (const char *)shaders_glsl; (p = strstr(p, "\n//#")); ) {
    p += 4;
    if (strncmp(p, name, len) || (p[len] != '\n' && p[len] != '\r')) continue;
    const char *from = strchr(p, '\n') + 1, *to = strstr(from, "\n//#");
    *size = to ? (size_t)(to + 1 - from) : strlen(from);
    return from;
  }
  fail("shaders.glsl has no section %.*s", (int)len, name);
}

char *shader_source(int program, int stage, const int numbers[NUMBERS]) {
  static const char *const names[NUMBERS] = {"LIGHTS", "TAPS", "RIPPLES", "PLAIN", "RAW"};
  size_t size; const char *line = section("PROGRAMS", 8, &size), *end = line + size, *name = program_names[program];
  size_t len = strlen(name);
  while (line < end && (strncmp(line, name, len) || line[len] != ':')) { line = strchr(line, '\n'); line = line ? line + 1 : end; }
  if (line >= end) fail("shaders.glsl has no program %s", name);
  const char *p = line + len + 1, *eol = strchr(p, '\n'), *bar = strchr(p, '|');
  if (!eol) eol = end;
  if (stage) p = bar + 1; else eol = bar;
  char *body = malloc(shaders_glsl_size + 1), *out = malloc(shaders_glsl_size + 256); size_t n = 0;
  while (p < eol) {
    p += strspn(p, " \r"); size_t word = strcspn(p, " |\r\n"); if (!word) break;
    const char *text = section(p, word, &size); memcpy(body + n, text, size); n += size; p += word;
  }
  body[n] = 0;
  // Only the numbers it uses, so that variants can share the shaders that don't differ.
  n = sprintf(out, "#version 300 es\n");
  for (int k = 0; k < NUMBERS; k++) if (strstr(body, names[k])) n += sprintf(out + n, "#define %s %d\n", names[k], numbers[k]);
  strcpy(out + n, body); free(body);
  return out;
}
