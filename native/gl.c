/**
 * @file
 * Loads OpenGL ES, see gl.h.
 */
#include <string.h>
#include <SDL.h>
#include "gl.h"

GL gl;
int gl_load(void) {
  int ok = 1;
#define X(n) *(void **)&gl.n = SDL_GL_GetProcAddress("gl" #n); if (!gl.n) { SDL_Log("The GL driver has no gl" #n); ok = 0; }
  GL_FUNCTIONS(X)
#undef X
  return ok;
}
int gl_has(const char *extension) {
  const char *all = (const char *)gl.GetString(GL_EXTENSIONS);
  size_t n = strlen(extension);
  for (const char *p = all; p && (p = strstr(p, extension)); p += n) if ((p == all || p[-1] == ' ') && (p[n] == ' ' || !p[n])) return 1;
  return 0;
}
