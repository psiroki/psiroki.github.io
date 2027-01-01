/**
 * @file
 * Flat shapes and text, see ui.h. All letters are drawn once, into one texture.
 */
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include <SDL_ttf.h>
#include "app.h"
#include "gl.h"
#include "ui.h"

/** assets/Rajdhani-SemiBold.ttf, embedded by cmake/embed.cmake. */
extern const unsigned char font_ttf[];
extern const unsigned font_ttf_size;

float ui_scale = 1;

/** Where a letter is in the texture, and how far the next one is. */
typedef struct { short x, y, w, h; float advance; } Glyph;
static Glyph glyphs[FONTS][128];
static float line[FONTS];

typedef struct { float x, y, u, v; uint8_t c[4]; } Vertex;
#define MAX_VERTICES 24000
static Vertex vertices[MAX_VERTICES];
static int n_vertices;

static GLuint program, vao, vbo, atlas;
static GLint u_screen, u_clip;
static int atlas_size, screen_w, screen_h;

static const char *const VS = "#version 300 es\nlayout(location=0) in vec2 aPos; layout(location=1) in vec2 aUv; layout(location=2) in vec4 aColor;\n"
  "uniform vec4 uScreen; out vec2 vUv, vPos; out vec4 vColor;\n"
  "void main() { vUv = aUv; vPos = aPos; vColor = aColor; gl_Position = vec4(aPos.x * uScreen.x - 1., 1. - aPos.y * uScreen.y, 0, 1); }\n";
static const char *const FS = "#version 300 es\nprecision highp float;\nuniform sampler2D uAtlas; uniform vec4 uClip; in vec2 vUv, vPos; in vec4 vColor; out vec4 oColor;\n"
  "void main() { float a = texture(uAtlas, vUv).r; if (uClip.z > 0.) a *= clamp(uClip.z - distance(vPos, uClip.xy) + .5, 0., 1.); oColor = vec4(vColor.rgb, vColor.a * a); }\n";

static GLuint shader(GLenum type, const char *source) {
  GLuint s = gl.CreateShader(type); GLint ok; gl.ShaderSource(s, 1, &source, NULL); gl.CompileShader(s); gl.GetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) { char log[1000]; gl.GetShaderInfoLog(s, sizeof log, NULL, log); fail("UI shader: %s", log); }
  return s;
}

/** Draws every letter into the texture, and a white spot at its corner for plain shapes. */
static void make_atlas(void) {
  static const float SIZE[FONTS] = {18, 22, 34, 56};
  uint8_t *px = calloc(atlas_size, atlas_size); int x = 4, y = 0, tallest = 4;
  for (int k = 0; k < 9; k++) px[k / 3 * atlas_size + k % 3] = 255;
  if (TTF_Init()) fail("SDL_ttf: %s", TTF_GetError());
  for (int f = 0; f < FONTS; f++) {
    TTF_Font *font = TTF_OpenFontRW(SDL_RWFromConstMem(font_ttf, font_ttf_size), 1, lroundf(SIZE[f] * ui_scale)); if (!font) fail("Font: %s", TTF_GetError());
    line[f] = TTF_FontHeight(font);
    for (int ch = ' '; ch < 127; ch++) {
      if (f == F_SPEED && (ch < '0' || ch > '9')) continue;
      SDL_Surface *s = TTF_RenderUTF8_Blended(font, (char[]){ch, 0}, (SDL_Color){255, 255, 255, 255}); if (!s) continue;
      if (x + s->w + 1 > atlas_size) { x = 0; y += tallest + 1; tallest = 0; }
      if (y + s->h > atlas_size) fail("The letters don't fit their texture");
      for (int j = 0; j < s->h; j++) for (int i = 0; i < s->w; i++) px[(y + j) * atlas_size + x + i] = ((const uint32_t *)((const char *)s->pixels + j * s->pitch))[i] >> 24;
      int advance = s->w; TTF_GlyphMetrics(font, ch, NULL, NULL, NULL, NULL, &advance);
      glyphs[f][ch] = (Glyph){x, y, s->w, s->h, advance};
      x += s->w + 1; if (s->h > tallest) tallest = s->h;
      SDL_FreeSurface(s);
    }
    TTF_CloseFont(font);
  }
  TTF_Quit();
  gl.GenTextures(1, &atlas); gl.ActiveTexture(GL_TEXTURE3); gl.BindTexture(GL_TEXTURE_2D, atlas); gl.TexStorage2D(GL_TEXTURE_2D, 1, GL_R8, atlas_size, atlas_size);
  gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  gl.PixelStorei(GL_UNPACK_ALIGNMENT, 1); gl.TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, atlas_size, atlas_size, GL_RED, GL_UNSIGNED_BYTE, px); gl.PixelStorei(GL_UNPACK_ALIGNMENT, 4);
  free(px);
}

void ui_init(int height) {
  ui_scale = fminf(height / 480.f, 4.5f); atlas_size = ui_scale > 1.7f ? 2048 : 1024; make_atlas();
  program = gl.CreateProgram(); gl.AttachShader(program, shader(GL_VERTEX_SHADER, VS)); gl.AttachShader(program, shader(GL_FRAGMENT_SHADER, FS)); gl.LinkProgram(program);
  GLint ok; gl.GetProgramiv(program, GL_LINK_STATUS, &ok); if (!ok) fail("UI program does not link");
  gl.UseProgram(program); gl.Uniform1i(gl.GetUniformLocation(program, "uAtlas"), 3); u_screen = gl.GetUniformLocation(program, "uScreen"); u_clip = gl.GetUniformLocation(program, "uClip");
  gl.GenVertexArrays(1, &vao); gl.BindVertexArray(vao); gl.GenBuffers(1, &vbo); gl.BindBuffer(GL_ARRAY_BUFFER, vbo);
  gl.EnableVertexAttribArray(0); gl.VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), 0);
  gl.EnableVertexAttribArray(1); gl.VertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *)offsetof(Vertex, u));
  gl.EnableVertexAttribArray(2); gl.VertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex), (void *)offsetof(Vertex, c));
}

/** Sends what has been collected so far to the GPU. */
static void flush(void) {
  if (!n_vertices) return;
  gl.BufferData(GL_ARRAY_BUFFER, n_vertices * sizeof(Vertex), vertices, GL_STREAM_DRAW); gl.DrawArrays(GL_TRIANGLES, 0, n_vertices); n_vertices = 0;
}
void ui_begin(int width, int height) {
  screen_w = width; screen_h = height; n_vertices = 0;
  gl.BindFramebuffer(GL_FRAMEBUFFER, 0); gl.Viewport(0, 0, width, height); gl.Disable(GL_DEPTH_TEST); gl.Disable(GL_CULL_FACE);
  gl.Enable(GL_BLEND); gl.BlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE);
  gl.UseProgram(program); gl.BindVertexArray(vao); gl.BindBuffer(GL_ARRAY_BUFFER, vbo); gl.ActiveTexture(GL_TEXTURE3); gl.BindTexture(GL_TEXTURE_2D, atlas);
  gl.Uniform4f(u_screen, 2.f / screen_w, 2.f / screen_h, 0, 0); gl.Uniform4f(u_clip, 0, 0, 0, 0);
}
void ui_end(void) { flush(); gl.Disable(GL_BLEND); }
void ui_clip(float x, float y, float r) { flush(); gl.Uniform4f(u_clip, x, y, r, 0); }

uint32_t ui_fade(uint32_t color, float a) { return (color & 0xffffff00u) | (uint32_t)((color & 255) * fminf(fmaxf(a, 0), 1)); }
/** Adds two triangles. uv holds u0, v0, u1, v1 in texels, or is NULL for a plain shape. */
static void quad(const float p[8], const float *uv, uint32_t color) {
  static const int CORNER[6] = {0, 1, 2, 0, 2, 3}; float s = 1.f / atlas_size;
  if (n_vertices + 6 > MAX_VERTICES) flush();
  for (int k = 0; k < 6; k++) {
    int c = CORNER[k]; float u = 1.5f, v = 1.5f; if (uv) { u = uv[c == 1 || c == 2 ? 2 : 0]; v = uv[c > 1 ? 3 : 1]; }
    vertices[n_vertices++] = (Vertex){p[c * 2], p[c * 2 + 1], u * s, v * s, {color >> 24, color >> 16, color >> 8, color}};
  }
}
void ui_quad(const float p[8], uint32_t color) { quad(p, NULL, color); }
void ui_rect(float x, float y, float w, float h, uint32_t color) { quad((float[]){x, y, x + w, y, x + w, y + h, x, y + h}, NULL, color); }
void ui_ring(float x, float y, float r, float t, uint32_t color) {
  for (int k = 0; k < 72; k++) {
    float a = k * 6.2831853f / 72, b = (k + 1) * 6.2831853f / 72, i = r - t;
    quad((float[]){x + cosf(a) * r, y + sinf(a) * r, x + cosf(b) * r, y + sinf(b) * r, x + cosf(b) * i, y + sinf(b) * i, x + cosf(a) * i, y + sinf(a) * i}, NULL, color);
  }
}
float ui_line(int font) { return line[font]; }
float ui_text(int font, int align, float x, float y, float spacing, uint32_t color, const char *text) {
  float w = -spacing; for (const char *t = text; *t; t++) w += glyphs[font][*t & 127].advance + spacing;
  x = roundf(align == RIGHT ? x - w : align == CENTRE ? x - w / 2 : x); y = roundf(y);
  for (const char *t = text; *t; t++) {
    const Glyph *g = &glyphs[font][*t & 127];
    if (*t != ' ' && g->w) quad((float[]){x, y, x + g->w, y, x + g->w, y + g->h, x, y + g->h}, (float[]){g->x, g->y, g->x + g->w, g->y + g->h}, color);
    x += g->advance + spacing;
  }
  return w;
}
