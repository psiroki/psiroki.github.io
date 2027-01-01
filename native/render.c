/**
 * @file
 * The OpenGL ES 3 renderer, see render.h.
 * Each frame: mirrored city -> main scene (HDR, multisampled) -> bloom -> screen.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "core.h"
#include "gl.h"
#include "models.h"
#include "render.h"
#include "shaders.h"

/** Size of a chunk in metres. */
#define CHUNK 240.0
/** Bytes per box. */
#define INST 48
/** Boxes are sorted by what draws them, and when. */
enum { G_SOLID, G_SMALL, G_GROUND, G_HOLO, G_ROOF, G_TREE, GROUPS };
/**
 * Vertex ranges in the box mesh, as first and count. No more than three faces of a box can be
 * seen, so most are drawn as a half box that turns to the camera. From above, a pitched roof
 * shows more.
 */
#define HALF 0, 18
#define FULL 18, 36
/** A byte offset into the bound buffer, as GL wants it. */
#define AT(bytes) ((const void *)(intptr_t)(bytes))

const Quality QUALITY[QUALITIES] = {
  // Tuned for the RG35XX family: the "plain and savings" rows of the speed test, see PLAN.md.
  {.name = "handheld", .lights = 2, .taps = 1, .ripples = 0, .scale = .6f, .msaa = 0, .mirror = .35f, .view = 260, .rain = 1000, .splash = 0, .traffic = 30, .small = 1, .plain = 7},
  {.name = "low", .lights = 3, .taps = 1, .ripples = 0, .scale = .6f, .msaa = 0, .mirror = .35f, .view = 380, .rain = 3500, .splash = 300, .traffic = 30},
  {.name = "medium", .lights = 8, .taps = 4, .ripples = 1, .scale = .8f, .msaa = 2, .mirror = .5f, .view = 620, .rain = 7000, .splash = 700, .traffic = 50},
  {.name = "high", .lights = 8, .taps = 4, .ripples = 1, .scale = 1, .msaa = 4, .mirror = .5f, .view = 760, .rain = 12000, .splash = 1200, .traffic = 70},
  {.name = "ultra", .lights = 8, .taps = 4, .ripples = 1, .scale = 1, .msaa = 4, .mirror = 1, .view = 960, .rain = 20000, .splash = 2000, .traffic = 110},
};

/** A linked program and where its uniforms are. */
typedef struct { GLuint p; GLint uOff, uAxes, uP, uQ, uInv, uModel, uColor, uState, uRain, uVel; } Program;
/** Something to draw into: a texture, or renderbuffers for colour and depth. */
typedef struct { int w, h; GLuint fb, tex, rb[2]; } Target;
/** A buffer of n instances and how to read it. */
typedef struct { GLuint vao, buf; int n; } Vao;
/** A loaded chunk. */
typedef struct {
  int i, j;
  double x, z;                      /**< its corner in the world */
  Vao box, halo;
  int start[GROUPS], count[GROUPS]; /**< the boxes of each group */
  int slabs;                        /**< how many of G_GROUND are pavements; the rest is road paint */
  float b[5];                       /**< bounds: x0 z0 x1 z1 height */
} Chunk;
/** A chunk in view: its corner relative to the camera, and its distance. */
typedef struct { const Chunk *c; float x, z, dist; } Seen;

static Quality q;
/** 3D resolution relative to the screen. */
static float scale;
/** See render_pixels() and render_antialias(). samples is what is really in use. */
static int pixels, antialias = -1, samples;
/** dirty: the render targets have to be made again. */
static int dirty, screen_w, screen_h;
/** Every program compiled so far. Variants share the ones whose source is the same. */
static struct { char *source[2]; Program p; } built[64];
static int n_built;
/** The programs of the current quality level. */
static Program prog[PROGRAMS];
/** cells and light_data hold the light grid; ubo the Frame block for the scene and for its mirror image. */
static GLuint cube, quad, empty, cells, light_data, ubo[2];
static struct { GLuint vao; int n; } models[MODELS];
static Vao plane, dyn_halo, puffs, shadows;
/** sharp: the finished picture before it is enlarged, only used with render_pixels(). */
static Target mirror, hdr, ms, bloom[6], sharp;
/** The corner of the light grid. */
static double gx, gz;
#define MAX_CHUNKS 256
static Chunk chunks[MAX_CHUNKS];
static int n_chunks;
/** The chunks in view, nearest first. */
static Seen vis[MAX_CHUNKS];
static int n_vis;

// ------------------------------------------------------------------ small maths, column-major
typedef struct { float m[16]; } Mat;
/** a times b: applies b first. */
static Mat mul(Mat a, Mat b) {
  Mat o;
  for (int c = 0; c < 4; c++) for (int r = 0; r < 4; r++)
    o.m[c * 4 + r] = a.m[r] * b.m[c * 4] + a.m[4 + r] * b.m[c * 4 + 1] + a.m[8 + r] * b.m[c * 4 + 2] + a.m[12 + r] * b.m[c * 4 + 3];
  return o;
}
/** Moves to (x, y, z) and turns to heading h. */
static Mat place(float x, float y, float z, double h) { float c = cos(h), s = sin(h); return (Mat){{c, 0, s, 0, 0, 1, 0, 0, -s, 0, c, 0, x, y, z, 1}}; }
static Mat spin_z(double a) { float c = cos(a), s = sin(a); return (Mat){{c, s, 0, 0, -s, c, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}}; }
static Mat tilt(double roll, double pitch) { float c = cos(roll), s = sin(roll); return mul(spin_z(pitch), (Mat){{1, 0, 0, 0, 0, c, s, 0, 0, -s, c, 0, 0, 0, 0, 1}}); }
/** v modulo n, never negative. Keeps positions small enough for floats far from the origin. */
static double wrap(double v, double n) { return v - floor(v / n) * n; }
/** Whether a box, relative to the camera, may be visible through the matrix m. */
static int in_view(const float *m, float x0, float y0, float z0, float x1, float y1, float z1) {
  for (int k = 0; k < 5; k++) {
    int ax = k >> 1; float s = k & 1 ? -1 : 1, a = m[3] + s * m[ax], b = m[7] + s * m[4 + ax], c = m[11] + s * m[8 + ax], d = m[15] + s * m[12 + ax];
    if (a * (a > 0 ? x1 : x0) + b * (b > 0 ? y1 : y0) + c * (c > 0 ? z1 : z0) + d < 0) return 0;
  }
  return 1;
}

// ------------------------------------------------------------------ buffers
/** A buffer with fixed contents. */
static GLuint buffer(const void *data, size_t size) { GLuint b; gl.GenBuffers(1, &b); gl.BindBuffer(GL_ARRAY_BUFFER, b); gl.BufferData(GL_ARRAY_BUFFER, size, data, GL_STATIC_DRAW); return b; }
/** Reads vertex attribute i as n floats from the bound buffer. div 1 advances it per instance. */
static void attr(int i, int n, int stride, int off, int div) { gl.EnableVertexAttribArray(i); gl.VertexAttribPointer(i, n, GL_FLOAT, GL_FALSE, stride, AT(off)); gl.VertexAttribDivisor(i, div); }
/** n boxes, 12 floats each as gen_chunk() makes them. */
static Vao box_vao(const float *data, int n) {
  Vao v = {.n = n}; gl.GenVertexArrays(1, &v.vao); gl.BindVertexArray(v.vao);
  gl.BindBuffer(GL_ARRAY_BUFFER, cube); attr(0, 3, 24, 0, 0); attr(1, 3, 24, 12, 0);
  v.buf = buffer(data, (size_t)n * INST); for (int k = 0; k < 3; k++) attr(2 + k, 4, INST, k * 16, 1);
  return v;
}
/** n flat sprites, 8 floats each: glows, spray or shadows. */
static Vao sprite_vao(const float *data, int n) {
  Vao v = {.n = n}; gl.GenVertexArrays(1, &v.vao); gl.BindVertexArray(v.vao);
  gl.BindBuffer(GL_ARRAY_BUFFER, quad); attr(0, 2, 8, 0, 0);
  v.buf = buffer(data, (size_t)n * 32); attr(1, 4, 32, 0, 1); attr(2, 4, 32, 16, 1);
  return v;
}
static void free_vao(Vao *v) { gl.DeleteVertexArrays(1, &v->vao); gl.DeleteBuffers(1, &v->buf); }
/** Replaces the sprites in v. */
static void upload(Vao *v, const float *data, int n) { v->n = n; if (!n) return; gl.BindBuffer(GL_ARRAY_BUFFER, v->buf); gl.BufferData(GL_ARRAY_BUFFER, (size_t)n * 32, data, GL_DYNAMIC_DRAW); }
/** A texture that is read as a table, without filtering. */
static GLuint data_texture(GLenum format, int w, int h) {
  GLuint t; gl.GenTextures(1, &t); gl.BindTexture(GL_TEXTURE_2D, t); gl.TexStorage2D(GL_TEXTURE_2D, 1, format, w, h);
  gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST); return t;
}
/** The mesh behind HALF and FULL: position and normal per vertex. */
static GLuint make_cube(void) {
  static const int corner[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
  float v[9 * 6 * 6], *o = v;
  // Three faces for the half box, whose normals of length 2 tell the shader to turn them; then all six.
  for (int f = 0; f < 9; f++) {
    int ax = f < 3 ? f : (f - 3) / 2, s = f < 3 ? 1 : (f - 3) % 2, u = (ax + 1) % 3, w = (ax + 2) % 3;
    for (int k = 0; k < 6; k++, o += 6) {
      memset(o, 0, 24); o[ax] = s; o[u] = corner[k][!s]; o[w] = corner[k][s]; o[3 + ax] = (s ? 1 : -1) * (f < 3 ? 2 : 1);
    }
  }
  return buffer(v, sizeof v);
}

// ------------------------------------------------------------------ shaders
/** Fills prog for the current quality level, compiling only what is new. */
static void compile(void) {
  const int numbers[NUMBERS] = {q.lights, q.taps, q.ripples, q.plain, q.raw};
  GLuint sh[PROGRAMS][2]; int at[PROGRAMS], first_new = n_built;
  // Start every compile first, then collect: drivers can work in parallel.
  for (int k = 0; k < PROGRAMS; k++) {
    char *src[2] = {shader_source(k, 0, numbers), shader_source(k, 1, numbers)};
    int b = 0; while (b < n_built && (strcmp(built[b].source[0], src[0]) || strcmp(built[b].source[1], src[1]))) b++;
    at[k] = b;
    if (b < n_built) { free(src[0]); free(src[1]); continue; }
    if (n_built == (int)(sizeof built / sizeof *built)) fail("Too many shader variants");
    n_built++; built[b].source[0] = src[0]; built[b].source[1] = src[1]; built[b].p.p = gl.CreateProgram();
    for (int w = 0; w < 2; w++) {
      GLuint s = sh[k][w] = gl.CreateShader(w ? GL_FRAGMENT_SHADER : GL_VERTEX_SHADER);
      gl.ShaderSource(s, 1, (const char *const *)&src[w], NULL); gl.CompileShader(s); gl.AttachShader(built[b].p.p, s);
    }
    gl.LinkProgram(built[b].p.p);
  }
  for (int k = 0; k < PROGRAMS; k++) {
    if (at[k] < first_new) continue;
    Program *p = &built[at[k]].p; GLint ok = 0; gl.GetProgramiv(p->p, GL_LINK_STATUS, &ok);
    if (!ok) {
      char a[1500] = "", b[1500] = "", c[1500] = "";
      gl.GetShaderInfoLog(sh[k][0], sizeof a, NULL, a); gl.GetShaderInfoLog(sh[k][1], sizeof b, NULL, b); gl.GetProgramInfoLog(p->p, sizeof c, NULL, c);
      fail("Shader \"%s\" doesn't compile:\n%s%s%s", program_names[k], a, b, c);
    }
    gl.DeleteShader(sh[k][0]); gl.DeleteShader(sh[k][1]);
#define U(n) p->n = gl.GetUniformLocation(p->p, #n)
    U(uOff); U(uAxes); U(uP); U(uQ); U(uInv); U(uModel); U(uColor); U(uState); U(uRain); U(uVel);
#undef U
    GLuint b = gl.GetUniformBlockIndex(p->p, "Frame"); if (b != GL_INVALID_INDEX) gl.UniformBlockBinding(p->p, b, 0);
    gl.UseProgram(p->p);
    static const char *const units[] = {"uCells", "uLights", "uMirror", "uTex", "uTex2"};
    for (int u = 0; u < 5; u++) { GLint l = gl.GetUniformLocation(p->p, units[u]); if (l >= 0) gl.Uniform1i(l, u); }
  }
  for (int k = 0; k < PROGRAMS; k++) prog[k] = built[at[k]].p;
}
/** Switches to program P_... and returns it, for setting its uniforms. */
static Program *use(int k) { gl.UseProgram(prog[k].p); return &prog[k]; }

void render_quality(const Quality *to) {
  q = *to; scale = q.scale; dirty = 1; compile();
}
void render_scale(float s) { if (s != scale) { scale = s; dirty = 1; } }
void render_pixels(int size) { if (size != pixels) { pixels = size; dirty = 1; } }
void render_antialias(int n) { if (n != antialias) { antialias = n; dirty = 1; } }
int render_samples(void) { return samples; }

// ------------------------------------------------------------------ render targets
/** How many mipmap levels a texture of this size can have. */
static int levels_of(int w, int h) { int n = 1; for (int v = w > h ? w : h; v > 1; v >>= 1) n++; return n; }
/**
 * Makes something to draw into.
 * @param depth 1 to add a depth buffer
 * @param levels mipmap levels of the texture
 * @param per_pixel samples: 0 for a texture, more for an antialiased renderbuffer
 */
static Target target(GLenum format, int w, int h, int depth, int levels, int per_pixel) {
  Target t = {.w = w, .h = h};
  gl.GenFramebuffers(1, &t.fb); gl.BindFramebuffer(GL_FRAMEBUFFER, t.fb);
  for (int k = per_pixel ? 0 : 1; k < (depth ? 2 : 1); k++) {
    gl.GenRenderbuffers(1, &t.rb[k]); gl.BindRenderbuffer(GL_RENDERBUFFER, t.rb[k]);
    gl.RenderbufferStorageMultisample(GL_RENDERBUFFER, per_pixel, k ? GL_DEPTH_COMPONENT24 : format, w, h);
    gl.FramebufferRenderbuffer(GL_FRAMEBUFFER, k ? GL_DEPTH_ATTACHMENT : GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, t.rb[k]);
  }
  if (!per_pixel) {
    gl.GenTextures(1, &t.tex); gl.BindTexture(GL_TEXTURE_2D, t.tex); gl.TexStorage2D(GL_TEXTURE_2D, levels, format, w, h);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, levels > 1 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.tex, 0);
  }
  GLenum st = gl.CheckFramebufferStatus(GL_FRAMEBUFFER); if (st != GL_FRAMEBUFFER_COMPLETE) fail("Render target failed: 0x%x", st);
  return t;
}
static void free_target(Target *t) { gl.DeleteFramebuffers(1, &t->fb); gl.DeleteTextures(1, &t->tex); gl.DeleteRenderbuffers(2, t->rb); *t = (Target){0}; }
static int at_least(int low, double v) { int n = floor(v + .5); return n < low ? low : n; }
/** Makes the render targets again if the window, the scale or the quality has changed. */
static void resize(int w, int h) {
  if (w != screen_w || h != screen_h) { screen_w = w; screen_h = h; dirty = 1; }
  if (!dirty) return;
  dirty = 0; gl.ActiveTexture(GL_TEXTURE0);
  free_target(&mirror); free_target(&hdr); free_target(&ms); free_target(&sharp); for (int k = 0; k < 6; k++) free_target(&bloom[k]);
  if (pixels) { w = w / pixels < 1 ? 1 : w / pixels; h = h / pixels < 1 ? 1 : h / pixels; sharp = target(GL_RGBA8, w, h, 0, 1, 0); }
  else { w = at_least(64, w * scale); h = at_least(64, h * scale); }
  GLenum format = q.small ? GL_R11F_G11F_B10F : GL_RGBA16F; int want = antialias < 0 ? q.msaa : antialias;
  GLint most = 0; gl.GetInternalformativ(GL_RENDERBUFFER, format, GL_SAMPLES, 1, &most);
  samples = want < most ? want : most;
  int mw = at_least(32, w * q.mirror), mh = at_least(32, h * q.mirror);
  mirror = target(format, mw, mh, 1, levels_of(mw, mh), 0);
  hdr = target(format, w, h, !samples, 1, 0); if (samples) ms = target(format, w, h, 1, 1, samples);
  for (int k = 0; k < 6; k++) { w = w >> 1 < 2 ? 2 : w >> 1; h = h >> 1 < 2 ? 2 : h >> 1; bloom[k] = target(format, w, h, 0, 1, 0); }
}
void render_size(int *w, int *h) { *w = hdr.w; *h = hdr.h; }
int render_bad_pixels(void) {
  int n = hdr.w * hdr.h, bad = 0; float *px = malloc((size_t)n * 16);
  gl.BindFramebuffer(GL_FRAMEBUFFER, hdr.fb); gl.ReadPixels(0, 0, hdr.w, hdr.h, GL_RGBA, GL_FLOAT, px);
  for (int k = 0; k < n; k++) { const float *c = px + k * 4; for (int j = 0; j < 3; j++) if (!(c[j] >= 0 && c[j] < 60000)) { bad++; break; } }
  free(px); return bad;
}

// ------------------------------------------------------------------ chunks
int render_has_chunk(int i, int j) { for (int k = 0; k < n_chunks; k++) if (chunks[k].i == i && chunks[k].j == j) return 1; return 0; }
/** Which group a kind of box belongs to. */
static int group(int kind) {
  switch (kind) { case 1: case 3: case 4: return G_SMALL; case 5: case 7: case 8: return G_GROUND; case 9: return G_HOLO; case 10: return G_TREE; case 12: return G_ROOF; }
  return G_SOLID;
}
void render_add_chunk(int i, int j) {
  if (n_chunks == MAX_CHUNKS) fail("Too many chunks");
  const float *in = inst_ptr(); int total = inst_count(), n = 0;
  float *data = malloc((size_t)total * INST + 1);
  Chunk c = {.i = i, .j = j, .x = i * CHUNK, .z = j * CHUNK, .slabs = block_count(), .b = {1e9f, 1e9f, -1e9f, -1e9f, max_height()}};
  // By group; within the ground, pavements (5) come first, then the markings that blend over the road.
  for (int g = 0; g < GROUPS; g++) {
    c.start[g] = n;
    for (int pass = 0; pass < (g == G_GROUND ? 3 : 1); pass++) for (int k = 0; k < total; k++) {
      const float *b = in + k * 12; int kind = b[3];
      if (group(kind) != g || (g == G_GROUND && kind != (int[]){5, 7, 8}[pass])) continue;
      memcpy(data + 12 * n++, b, INST);
      c.b[0] = fminf(c.b[0], b[0]); c.b[1] = fminf(c.b[1], b[2]); c.b[2] = fmaxf(c.b[2], b[0] + b[4]); c.b[3] = fmaxf(c.b[3], b[2] + b[6]);
    }
    c.count[g] = n - c.start[g];
  }
  c.box = box_vao(data, n); c.halo = sprite_vao(light_ptr(), light_count()); free(data);
  chunks[n_chunks++] = c;
}
void render_keep_chunks(const int *list, int n) {
  for (int k = n_chunks - 1; k >= 0; k--) {
    int at = 0; while (at < n && (list[2 * at] != chunks[k].i || list[2 * at + 1] != chunks[k].j)) at++;
    if (at == n) { free_vao(&chunks[k].box); free_vao(&chunks[k].halo); chunks[k] = chunks[--n_chunks]; }
  }
}
void render_grid(double ox, double oz) {
  gx = ox; gz = oz; gl.ActiveTexture(GL_TEXTURE0);
  gl.BindTexture(GL_TEXTURE_2D, cells); gl.TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 128, 128, GL_RGBA_INTEGER, GL_UNSIGNED_INT, grid_cells());
  gl.BindTexture(GL_TEXTURE_2D, light_data); gl.TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 1024, grid_count() * 2 / 1024 + 1 > 32 ? 32 : grid_count() * 2 / 1024 + 1, GL_RGBA, GL_FLOAT, grid_lights());
}

void render_init(void) {
  // Either one makes RGBA16F renderable; some devices only have the second.
  if (!gl_has("GL_EXT_color_buffer_float") && !gl_has("GL_EXT_color_buffer_half_float")) fail("Nocturnia needs floating-point render targets (EXT_color_buffer_float).");
  for (int k = 0; k < 2; k++) { gl.GenBuffers(1, &ubo[k]); gl.BindBuffer(GL_UNIFORM_BUFFER, ubo[k]); gl.BufferData(GL_UNIFORM_BUFFER, 48 * 4, NULL, GL_DYNAMIC_DRAW); }
  cube = make_cube(); quad = buffer((float[]){-1, -1, 1, -1, -1, 1, 1, 1}, 32); gl.GenVertexArrays(1, &empty);
  for (int k = 0; k < MODELS; k++) {
    Mesh m; build_model(k, &m); gl.GenVertexArrays(1, &models[k].vao); gl.BindVertexArray(models[k].vao);
    buffer(m.v, m.n * sizeof(float)); attr(0, 4, 28, 0, 0); attr(1, 3, 28, 16, 0); models[k].n = m.n / 7; free(m.v);
  }
  static const float none[12];
  plane = box_vao(none, 1); dyn_halo = sprite_vao(none, 1); puffs = sprite_vao(none, 1); shadows = sprite_vao(none, 1);
  cells = data_texture(GL_RGBA32UI, 128, 128); light_data = data_texture(GL_RGBA32F, 1024, 32);
}

// ------------------------------------------------------------------ drawing
/** Draws count boxes of a chunk from number first on, with the given range of the box mesh. */
static void boxes_from(const Program *p, const Seen *v, int first, int count, GLint from, GLsizei vertices) {
  if (count <= 0) return;
  gl.BindVertexArray(v->c->box.vao); gl.Uniform3f(p->uOff, v->x, 0, v->z); gl.BindBuffer(GL_ARRAY_BUFFER, v->c->box.buf);
  for (int k = 0; k < 3; k++) gl.VertexAttribPointer(2 + k, 4, GL_FLOAT, GL_FALSE, INST, AT(first * INST + k * 16));
  gl.DrawArraysInstanced(GL_TRIANGLES, from, vertices, count);
}
/** Draws n groups of a chunk's boxes, starting with group g. */
static void boxes(const Program *p, const Seen *v, int g, int n) {
  int count = 0; for (int k = g; k < g + n; k++) count += v->c->count[k];
  if (g == G_ROOF) boxes_from(p, v, v->c->start[g], count, FULL); else boxes_from(p, v, v->c->start[g], count, HALF);
}
/** Draws a vehicle model. */
static void part(const Program *p, int model, Mat at) { gl.BindVertexArray(models[model].vao); gl.UniformMatrix4fv(p->uModel, 1, GL_FALSE, at.m); gl.DrawArrays(GL_TRIANGLES, 0, models[model].n); }
static void sprites(const Vao *v) { gl.BindVertexArray(v->vao); gl.DrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, v->n); }

/**
 * Draws the city into the bound framebuffer.
 * @param lights 1 if the player's headlights are on
 * @param inv turns a position on the screen into a direction
 * @param axes the camera's right and forward on the ground: x, z for each
 * @param mirrored 1 for the upside-down city that the wet ground reflects, which needs less detail
 */
static void scene(const Game *s, int lights, const float *inv, const float *axes, int mirrored) {
  const Vehicle *traffic = game_vehicles(); int n_traffic = s->vehicles;
  const Cam *cam = &s->cam; const Car *car = &s->car;
  gl.Enable(GL_DEPTH_TEST); gl.DepthMask(GL_TRUE); gl.DepthFunc(GL_LEQUAL); gl.Disable(GL_BLEND); gl.Enable(GL_CULL_FACE);
  gl.Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  gl.FrontFace(mirrored ? GL_CW : GL_CCW);

  Program *p = use(P_car);                                   // vehicles first: they cover a lot of road
  if (s->show_car) {
    Mat body = place(car->x - cam->x, car->y, car->z - cam->z, car->h);
    gl.Uniform3f(p->uColor, .16f, .17f, .20f); gl.Uniform4f(p->uState, car->brake, 0, 0, lights);
    part(p, M_PLAYER, mul(body, tilt(car->roll, car->pitch)));
    for (int k = 0; k < 4; k++) {
      float x = WHEELS[k][0], side = WHEELS[k][1]; double a = (x > 0 ? car->steer : 0) + (side < 0 ? M_PI : 0);
      part(p, M_WHEEL, mul(body, mul(place(x, .34f, side * .87f, a), spin_z(-car->spin * side))));
    }
  }
  for (int k = 0; k < n_traffic; k++) {
    const Vehicle *t = &traffic[k]; float x = t->x - cam->x, z = t->z - cam->z, d = hypotf(x, z);
    if (d > q.view * .8f || (mirrored && d > 220) || x * axes[2] + z * axes[3] < -8) continue;
    gl.Uniform3f(p->uColor, t->color[0], t->color[1], t->color[2]); gl.Uniform4f(p->uState, t->brake, t->signal < 0 || t->knocked, t->signal > 0 || t->knocked, 1);
    part(p, t->kind == 2 ? M_VAN : M_CAR, place(x, 0, z, t->h));
  }

  p = use(P_box);
  for (int k = 0; k < n_vis; k++) { boxes(p, &vis[k], G_SOLID, vis[k].dist < (mirrored ? 160 : 380) ? 2 : 1); boxes(p, &vis[k], G_ROOF, 1); }
  p = use(P_tree); for (int k = 0; k < n_vis; k++) boxes(p, &vis[k], G_TREE, 1);

  if (!mirrored && !q.no_city) {
    p = use(P_ground); gl.Uniform4fv(p->uAxes, 1, axes);
    for (int k = 0; k < n_vis; k++) if (vis[k].dist < 600) boxes_from(p, &vis[k], vis[k].c->start[G_GROUND], vis[k].c->slabs, HALF);
    float R = q.view, road[12] = {-R, -1, -R, 20, 2 * R, 1, 2 * R, 0, 0, 0, 0, 0};
    gl.BindVertexArray(plane.vao); gl.BindBuffer(GL_ARRAY_BUFFER, plane.buf); gl.BufferData(GL_ARRAY_BUFFER, sizeof road, road, GL_DYNAMIC_DRAW);
    gl.Uniform3f(p->uOff, 0, 0, 0); gl.DrawArraysInstanced(GL_TRIANGLES, HALF, 1);
    // Road paint blends over the asphalt.
    gl.Enable(GL_BLEND); gl.BlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); gl.DepthMask(GL_FALSE); gl.Enable(GL_POLYGON_OFFSET_FILL); gl.PolygonOffset(-2, -8);
    p = use(P_paint); gl.Uniform4fv(p->uAxes, 1, axes);
    for (int k = 0; k < n_vis; k++) if (vis[k].dist < 260) { const Chunk *c = vis[k].c; boxes_from(p, &vis[k], c->start[G_GROUND] + c->slabs, c->count[G_GROUND] - c->slabs, HALF); }
    if (shadows.n) { use(P_shadow); gl.Disable(GL_CULL_FACE); sprites(&shadows); gl.Enable(GL_CULL_FACE); }
    gl.Disable(GL_POLYGON_OFFSET_FILL); gl.Disable(GL_BLEND); gl.DepthMask(GL_TRUE);
  }

  p = use(P_sky); gl.UniformMatrix4fv(p->uInv, 1, GL_FALSE, inv); gl.BindVertexArray(empty); gl.Disable(GL_CULL_FACE); gl.DrawArrays(GL_TRIANGLES, 0, 3);

  // Everything that glows is added on top.
  gl.Enable(GL_BLEND); gl.BlendFunc(GL_ONE, GL_ONE); gl.DepthMask(GL_FALSE);
  p = use(P_holo); gl.Enable(GL_CULL_FACE); for (int k = 0; k < n_vis; k++) if (vis[k].dist < 500) boxes(p, &vis[k], G_HOLO, 1);
  gl.Disable(GL_CULL_FACE);
  p = use(P_halo); gl.Uniform4fv(p->uAxes, 1, axes);
  for (int k = 0; k < n_vis && !q.no_glow; k++) if (vis[k].dist < (mirrored ? 200 : 450) && vis[k].c->halo.n) { gl.Uniform3f(p->uOff, vis[k].x, 0, vis[k].z); sprites(&vis[k].c->halo); }
  if (dyn_halo.n) { gl.Uniform3f(p->uOff, 0, 0, 0); sprites(&dyn_halo); }
  if (!mirrored) {
    if (puffs.n) { gl.BlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); p = use(P_puff); gl.Uniform4fv(p->uAxes, 1, axes); sprites(&puffs); gl.BlendFunc(GL_ONE, GL_ONE); }
    gl.BindVertexArray(empty);
    if (q.splash) { p = use(P_splash); gl.Uniform4fv(p->uAxes, 1, axes); gl.Uniform3f(p->uRain, wrap(cam->x, 36), 0, wrap(cam->z, 36)); gl.DrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, q.splash); }
    if (q.rain) { p = use(P_rain); gl.Uniform3f(p->uRain, wrap(cam->x, 40), wrap(cam->y, 20), wrap(cam->z, 40)); gl.Uniform3f(p->uVel, s->wind[0], s->wind[1], s->wind[2]); gl.DrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, q.rain); }
  }
  gl.Disable(GL_BLEND); gl.DepthMask(GL_TRUE);
}

/** For qsort: nearest first, so that near walls hide what is behind them before it is shaded. */
static int nearer(const void *a, const void *b) { float d = ((const Seen *)a)->dist - ((const Seen *)b)->dist; return (d > 0) - (d < 0); }
static void bind(int unit, GLuint tex) { gl.ActiveTexture(GL_TEXTURE0 + unit); gl.BindTexture(GL_TEXTURE_2D, tex); }
/** Runs a full-screen pass from src to dst. a, b, c are the program's uP. */
static void pass(const Program *p, const Target *src, const Target *dst, float a, float b, float c) {
  gl.BindFramebuffer(GL_FRAMEBUFFER, dst->fb); gl.Viewport(0, 0, dst->w, dst->h); bind(3, src->tex); gl.Uniform4f(p->uP, a, b, c, 0); gl.DrawArrays(GL_TRIANGLES, 0, 3);
}
/** Tells tile-based GPUs, which all handhelds have, not to write out depth that nobody reads. */
static void drop_depth(void) { gl.InvalidateFramebuffer(GL_FRAMEBUFFER, 1, (GLenum[]){GL_DEPTH_ATTACHMENT}); }

void render_frame(const Game *s, int lights, int width, int height) {
  resize(width, height);
  const Cam *cam = &s->cam; const Car *car = &s->car; int w = hdr.w, h = hdr.h;
  float cy = cosf(cam->yaw), sy = sinf(cam->yaw), cp = cosf(cam->pitch), sp = sinf(cam->pitch), cr = cosf(cam->roll), sr = sinf(cam->roll);
  float f[3] = {cy * cp, sp, sy * cp}, r0[3] = {-sy, 0, cy}, u0[3] = {-cy * sp, cp, -sy * sp}, r[3], u[3];
  for (int k = 0; k < 3; k++) { r[k] = r0[k] * cr + u0[k] * sr; u[k] = u0[k] * cr - r0[k] * sr; }
  float near = .25f, far = q.view * 1.6f, ty = tanf(cam->fov / 2), tx = ty * w / h, A = (far + near) / (near - far), B = 2 * far * near / (near - far);
  float F[48] = {0};
  for (int k = 0; k < 3; k++) { F[k * 4] = r[k] / tx; F[k * 4 + 1] = u[k] / ty; F[k * 4 + 2] = -A * f[k]; F[k * 4 + 3] = f[k]; }
  F[14] = B;
  // Ray through a pixel: the inverse is only used for directions.
  float inv[16] = {r[0] * tx, r[1] * tx, r[2] * tx, 0, u[0] * ty, u[1] * ty, u[2] * ty, 0, 0, 0, 0, 0, f[0], f[1], f[2], 1};
  float axes[4] = {r0[0], r0[2], cy, sy}, hx = cos(car->h), hz = sin(car->h);
  float rest[32] = {wrap(cam->x, 512), cam->y, wrap(cam->z, 512), fmod(s->time, 3600), cam->x - gx, cam->z - gz, 0, 0,
    car->x + hx * 2.2 - cam->x, .62f, car->z + hz * 2.2 - cam->z, lights, hx, -.035f, hz, s->flash, s->fog[0], s->fog[1], s->fog[2], .0021f,
    q.view, 1, w, h, car->x - hx * 2.4 - cam->x, .7f, car->z - hz * 2.4 - cam->z, lights ? .10f + .5f * car->brake : 0, hx, hz, .88f, 0};
  memcpy(F + 16, rest, sizeof rest);
  for (int k = 0; k < 2; k++) {
    if (k) { F[16 + 21] = -1; F[16 + 22] = mirror.w; F[16 + 23] = mirror.h; }
    gl.BindBuffer(GL_UNIFORM_BUFFER, ubo[k]); gl.BufferSubData(GL_UNIFORM_BUFFER, 0, sizeof F, F);
  }
  bind(0, cells); bind(1, light_data);

  n_vis = 0;
  for (int k = 0; k < n_chunks; k++) {
    const Chunk *c = &chunks[k]; float x = c->x - cam->x, z = c->z - cam->z, H = c->b[4];
    float dx = fmaxf(fmaxf(x + c->b[0], -x - c->b[2]), 0), dz = fmaxf(fmaxf(z + c->b[1], -z - c->b[3]), 0), dist = hypotf(dx, dz);
    if (dist > q.view || !in_view(F, x + c->b[0], -cam->y - H, z + c->b[1], x + c->b[2], H - cam->y, z + c->b[3])) continue;
    vis[n_vis++] = (Seen){c, x, z, dist};
  }
  if (q.no_city) n_vis = 0;
  qsort(vis, n_vis, sizeof *vis, nearer);
  static float shade[160 * 8]; int ns = 0;
  for (int k = 0; k < (int)s->vehicles && ns < 160; k++) {
    const Vehicle *t = &game_vehicles()[k]; float x = t->x - cam->x, z = t->z - cam->z; int van = t->kind == 2;
    if (x * x + z * z < 250 * 250) memcpy(shade + 8 * ns++, (float[]){x, .02f, z, van ? 2.7f : 2.25f, cosf(t->h), sinf(t->h), van ? 1.02f : .98f, .88f}, 32);
  }
  upload(&shadows, shade, ns); upload(&dyn_halo, game_halos(), s->halos); upload(&puffs, game_puffs(), s->puffs);

  // 1. The city upside down, for the wet ground to reflect.
  gl.ClearColor(0, 0, 0, 0);
  gl.BindBufferBase(GL_UNIFORM_BUFFER, 0, ubo[1]);
  gl.BindFramebuffer(GL_FRAMEBUFFER, mirror.fb); gl.Viewport(0, 0, mirror.w, mirror.h);
  if (q.no_mirror) gl.Clear(GL_COLOR_BUFFER_BIT); else scene(s, lights, inv, axes, 1);
  drop_depth();
  bind(2, mirror.tex); gl.GenerateMipmap(GL_TEXTURE_2D);

  // 2. The scene itself.
  gl.BindBufferBase(GL_UNIFORM_BUFFER, 0, ubo[0]);
  gl.BindFramebuffer(GL_FRAMEBUFFER, ms.fb ? ms.fb : hdr.fb); gl.Viewport(0, 0, w, h);
  scene(s, lights, inv, axes, 0);
  if (ms.fb) {
    gl.BindFramebuffer(GL_READ_FRAMEBUFFER, ms.fb); gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, hdr.fb);
    gl.BlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    gl.InvalidateFramebuffer(GL_READ_FRAMEBUFFER, 2, (GLenum[]){GL_COLOR_ATTACHMENT0, GL_DEPTH_ATTACHMENT});
  } else drop_depth();

  // 3. Bloom, then tone mapping to the screen.
  gl.Disable(GL_DEPTH_TEST); gl.Disable(GL_CULL_FACE); gl.Disable(GL_BLEND); gl.BindVertexArray(empty);
  Program *p;
  if (!q.no_bloom) {
    const Target *src = &hdr; p = use(P_down);
    for (int k = 0; k < 6; k++) { pass(p, src, &bloom[k], 1.f / src->w, 1.f / src->h, k ? 0 : 1); src = &bloom[k]; }
    p = use(P_up); gl.Enable(GL_BLEND); gl.BlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ZERO);
    for (int k = 5; k > 0; k--) pass(p, &bloom[k], &bloom[k - 1], 1.f / bloom[k].w, 1.f / bloom[k].h, .62f);
    gl.Disable(GL_BLEND);
  }
  p = use(P_final); gl.BindFramebuffer(GL_FRAMEBUFFER, sharp.fb); gl.Viewport(0, 0, sharp.fb ? w : width, sharp.fb ? h : height); gl.Clear(GL_COLOR_BUFFER_BIT);
  bind(3, hdr.tex); bind(4, q.no_bloom ? hdr.tex : bloom[0].tex);
  gl.Uniform4f(p->uP, 1.25f, 0, 0, 0); gl.Uniform4f(p->uQ, fmod(s->time, 3600), s->drops, (float)w / h, s->fade); gl.DrawArrays(GL_TRIANGLES, 0, 3);
  if (sharp.fb) {
    // Enlarge by a whole number, so that all pixels are equally big, and centre what that leaves.
    int x = (width - w * pixels) / 2, y = (height - h * pixels) / 2;
    gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, 0); gl.Viewport(0, 0, width, height); gl.Clear(GL_COLOR_BUFFER_BIT);
    gl.BlitFramebuffer(0, 0, w, h, x, y, x + w * pixels, y + h * pixels, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
  }
}
