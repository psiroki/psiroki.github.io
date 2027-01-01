// The native version. For now it is the speed test, and a way to take pictures for comparing
// with the web version:
//   nocturnia [--seed N] [--window WxH] [--length 0.2]
//   nocturnia --shot out.ppm --window 640x360 --quality high --at X,Z --cam Y,YAW,PITCH
//   nocturnia --shot check --window 512x384      looks for invalid pixels along a drive
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "core.h"
#include "gl.h"
#include "world.h"

static SDL_Window *window;
static FILE *report;
static int width, height;

static void say(const char *format, ...) {
  va_list a; va_start(a, format); vprintf(format, a); va_end(a); fflush(stdout);
  if (report) { va_start(a, format); vfprintf(report, format, a); va_end(a); fflush(report); }
}
void fail(const char *format, ...) {
  char text[6000]; va_list a; va_start(a, format); vsnprintf(text, sizeof text, format, a); va_end(a);
  say("ERROR: %s\n", text); SDL_Quit(); exit(1);
}
static double now(void) { return (double)SDL_GetPerformanceCounter() / SDL_GetPerformanceFrequency(); }

// ------------------------------------------------------------------ controllers
static int presses, quit;
static void events(void) {
  for (SDL_Event e; SDL_PollEvent(&e); ) switch (e.type) {
    case SDL_QUIT: quit = 1; break;
    case SDL_KEYDOWN: if (!e.key.repeat) { say("  key %s\n", SDL_GetKeyName(e.key.keysym.sym)); presses++; if (e.key.keysym.sym == SDLK_ESCAPE) quit = 1; } break;
    case SDL_CONTROLLERDEVICEADDED: {
      SDL_GameController *c = SDL_GameControllerOpen(e.cdevice.which); char *m = c ? SDL_GameControllerMapping(c) : NULL;
      say("  controller: %s\n  mapping: %s\n", c ? SDL_GameControllerName(c) : "?", m ? m : "none"); SDL_free(m); break; }
    case SDL_CONTROLLERBUTTONDOWN: say("  button %s\n", SDL_GameControllerGetStringForButton(e.cbutton.button)); presses++; break;
    case SDL_CONTROLLERAXISMOTION: { static int high[SDL_CONTROLLER_AXIS_MAX]; int k = e.caxis.axis, on = abs(e.caxis.value) > 16000;
      if (k < SDL_CONTROLLER_AXIS_MAX && on != high[k]) { high[k] = on; if (on) { say("  axis %s %d\n", SDL_GameControllerGetStringForAxis(k), e.caxis.value); presses++; } } break; }
    case SDL_JOYBUTTONDOWN: if (!SDL_GameControllerFromInstanceID(e.jbutton.which)) { say("  joystick button %d (no controller mapping)\n", e.jbutton.button); presses++; } break;
  }
}

// ------------------------------------------------------------------ the speed test
// Like web/js/bench.js: the same stretch of avenue again and again, changing one thing at a time.
typedef struct { const char *name; float scale; Quality q; } Test;
static int by_size(const void *a, const void *b) { double d = *(const double *)a - *(const double *)b; return (d > 0) - (d < 0); }
static void speed_test(World *w, double length) {
  Quality low = QUALITY[Q_LOW]; Test t[20]; int n = 0;
  #define TEST(label, s, ...) do { Quality q = low; __VA_ARGS__; t[n++] = (Test){label, s, q}; } while (0)
  TEST("Low at 50%", .5f, );
  TEST("50%, empty city", .5f, q.no_city = 1);
  TEST("50%, empty, plain final", .5f, q.no_city = q.plain = 1);
  TEST("50%, plain final pass", .5f, q.plain = 1);
  TEST("50%, plain ground", .5f, q.plain = 2);
  TEST("50%, plain walls", .5f, q.plain = 4);
  TEST("50%, no glows", .5f, q.no_glow = 1);
  TEST("50%, all plain", .5f, q.plain = 7);
  #define SAVE q.plain = 7, q.small = 1, q.lights = 2, q.view = 260, q.rain = 1000, q.splash = 0
  TEST("35%, plain and savings", .35f, SAVE);
  TEST("50%, plain and savings", .5f, SAVE);
  TEST("75%, plain and savings", .75f, SAVE);
  TEST("50%, and no reflections", .5f, SAVE, q.no_mirror = 1);
  TEST("Low at 50%, again", .5f, );
  say("\n%-28s %8s %9s %9s %9s\n", "", "fps", "ms", "ms CPU", "3D");
  for (int k = 0; k < n && !quit; k++) {
    world_quality(w, &t[k].q); render_scale(t[k].scale); w->fly = 0; world_go(w, 5000, -3000, 1);
    Car from = w->f.car; w->fly = 1;
    static double gaps[2000]; int ng = 0, nc = 0; double cost = 0, cpu = 0, t0 = now(), last = t0;
    for (;;) {
      events(); double at = now(), s = at - t0, dt = at - last; last = at; if (s > 3.3 * length || quit) break;
      double along = s * 18; w->fly_cam = (Cam){from.x + cos(from.h) * along, 2.4, from.z + sin(from.h) * along, from.h, -.03f, 0, 1.05f};
      int timed = s > 2.4 * length; double begin = now();
      world_step(w, dt > .1 ? .1 : dt, 0, 0, 0, 1); render_frame(&w->f, width, height);
      // The last part waits for each frame to be really finished, and doesn't show it, as that would
      // wait for the screen. The first such frame may still do so and isn't counted.
      if (timed) {
        double c = now() - begin; unsigned char px[4]; gl.ReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
        if (nc++) { cpu += c; cost += now() - begin; }
        continue;
      }
      if (s > .7 * length && ng < 2000) gaps[ng++] = dt;
      SDL_GL_SwapWindow(window);
    }
    qsort(gaps, ng, sizeof *gaps, by_size); int rw, rh; render_size(&rw, &rh);
    if (ng && nc > 1) say("%-28s %8.1f %9.1f %9.1f   %4dx%d\n", t[k].name, 1 / gaps[ng / 2], cost / (nc - 1) * 1000, cpu / (nc - 1) * 1000, rw, rh);
  }
  GLenum e = gl.GetError(); if (e) say("GL error 0x%x\n", e);
}

static void save_shot(const char *path) {
  unsigned char *px = malloc((size_t)width * height * 4); FILE *f = fopen(path, "wb"); if (!f) fail("Can't write %s", path);
  gl.PixelStorei(GL_PACK_ALIGNMENT, 1); gl.ReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, px); fprintf(f, "P6 %d %d 255\n", width, height);
  for (int y = height - 1; y >= 0; y--) for (int x = 0; x < width; x++) fwrite(px + 4 * ((size_t)y * width + x), 1, 3, f);
  fclose(f); free(px);
}

// Drives along and looks for pixels that are no valid colour, which bloom would spread over the
// whole screen, and for frames whose overall colour jumps. Saves pictures of the first few jumps.
static int check_pixels(World *w, const char *name, const Quality *q, float scale, int count) {
  int bad = 0, frames = 0, jumps = 0; static int saved; double last[3] = {0};
  unsigned char *px = malloc((size_t)width * height * 4);
  world_quality(w, q); render_scale(scale); w->fly = 0; world_go(w, 5000, -3000, 1); Car from = w->f.car; w->fly = 1;
  for (int k = 0; k < count && !quit; k++) {
    events(); double along = k * .25; w->fly_cam = (Cam){from.x + cos(from.h) * along, 2.4, from.z + sin(from.h) * along, from.h + sin(k * .02) * .8, .2f * sinf(k * .013f), 0, 1.05f};
    world_step(w, .05, 0, 0, 0, 1); render_frame(&w->f, width, height);
    double mean[3] = {0}, most = 0; int n = 0;
    gl.ReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, px);
    for (long i = 0; i < (long)width * height; i += 37, n++) for (int c = 0; c < 3; c++) mean[c] += px[i * 4 + c];
    for (int c = 0; c < 3; c++) { mean[c] /= n; most = fmax(most, fabs(mean[c] - last[c])); }
    int b = render_bad_pixels(); if (b) { bad += b; if (frames++ < 5) say("  frame %d: %d bad pixels\n", k, b); }
    if (k > 25 && most > 8) {                               // the picture fades in before that
      if (jumps++ < 8) say("  frame %d: colour jumps from %.0f %.0f %.0f to %.0f %.0f %.0f\n", k, last[0], last[1], last[2], mean[0], mean[1], mean[2]);
      if (saved < 4) { char path[32]; sprintf(path, "flash%d.ppm", saved++); save_shot(path); }
    }
    memcpy(last, mean, sizeof last); gl.BindFramebuffer(GL_FRAMEBUFFER, 0); SDL_GL_SwapWindow(window);
  }
  say("%s: %d bad pixels in %d of %d frames, %d colour jumps\n", name, bad, frames, count, jumps);
  free(px); return bad + jumps;
}
static int check_all(World *w, int count) {
  Quality low = QUALITY[Q_LOW], high = QUALITY[Q_HIGH], raw = low, raw_high = high; raw.raw = raw_high.raw = 1; say("\n");
  check_pixels(w, "Unguarded", &raw, .5f, count); int bad = check_pixels(w, "Guarded", &low, .5f, count);
  if (count > 300) { check_pixels(w, "High, unguarded", &raw_high, 1, count); bad += check_pixels(w, "High, guarded", &high, 1, count); }
  return bad;
}

int main(int argc, char **argv) {
  const char *shot = NULL, *quality = "low"; uint32_t seed = 1; double x = 0, z = 0, length = 1; float cy = 2, yaw = 0, pitch = 0; int plain = 0;
  for (int k = 1; k + 1 < argc; k += 2) {
    const char *a = argv[k], *v = argv[k + 1];
    if (!strcmp(a, "--seed")) seed = strtoul(v, NULL, 10); else if (!strcmp(a, "--window")) sscanf(v, "%dx%d", &width, &height); else if (!strcmp(a, "--length")) length = atof(v);
    else if (!strcmp(a, "--shot")) shot = v; else if (!strcmp(a, "--quality")) quality = v; else if (!strcmp(a, "--at")) sscanf(v, "%lf,%lf", &x, &z); else if (!strcmp(a, "--cam")) sscanf(v, "%f,%f,%f", &cy, &yaw, &pitch);
    else if (!strcmp(a, "--plain")) plain = atoi(v);
    else { fprintf(stderr, "Unknown option %s\n", a); return 2; }
  }
  if (!shot) { report = fopen("speedtest.txt", "w"); say("Nocturnia native speed test, seed %u\n", seed); }
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER)) fail("SDL: %s", SDL_GetError());
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
  Uint32 flags = SDL_WINDOW_OPENGL | (shot ? SDL_WINDOW_HIDDEN : 0) | (width ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
  window = SDL_CreateWindow("Nocturnia", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, width ? width : 640, height ? height : 480, flags);
  if (!window) fail("Window: %s", SDL_GetError());
  if (!SDL_GL_CreateContext(window)) fail("OpenGL ES 3: %s", SDL_GetError());
  if (!gl_load()) fail("The GL driver is missing functions");
  SDL_GL_SetSwapInterval(shot ? 0 : 1); SDL_ShowCursor(SDL_DISABLE); SDL_GL_GetDrawableSize(window, &width, &height);

  World *w = malloc(sizeof *w); double t0 = now();
  render_init(); world_init(w, seed);
  if (shot && !strcmp(shot, "check")) {
    int bad = check_all(w, 600); SDL_Quit(); return bad ? 1 : 0;
  } else if (shot) {
    int k = 0; while (k < QUALITIES && strcmp(QUALITY[k].name, quality)) k++;
    if (k == QUALITIES) fail("No such quality: %s", quality);
    Quality q = QUALITY[k]; q.plain = plain; world_quality(w, &q); world_go(w, 0, 0, 1); world_go(w, x, z, 1); w->fly = 1; w->fly_cam = (Cam){w->f.car.x, cy, w->f.car.z, yaw, pitch, 0, 1.05f};
    for (int n = 0; n < 30; n++) world_step(w, 1. / 30, 0, 0, 0, 1);
    render_frame(&w->f, width, height); save_shot(shot);
    GLenum e = gl.GetError(); if (e) fail("GL error 0x%x", e);
  } else {
    world_quality(w, &QUALITY[Q_LOW]); SDL_version v; SDL_GetVersion(&v); SDL_DisplayMode mode = {0}; SDL_GetCurrentDisplayMode(0, &mode);
    say("GPU: %s, %s\nVersion: %s\nShaders: %s\n", gl.GetString(GL_VENDOR), gl.GetString(GL_RENDERER), gl.GetString(GL_VERSION), gl.GetString(GL_SHADING_LANGUAGE_VERSION));
    say("Screen: %dx%d at %d Hz, SDL %d.%d.%d, video %s\n", width, height, mode.refresh_rate, v.major, v.minor, v.patch, SDL_GetCurrentVideoDriver());
    say("Colour buffers: float %d, half float %d\nShaders compiled in %.1f s\n", gl_has("GL_EXT_color_buffer_float"), gl_has("GL_EXT_color_buffer_half_float"), now() - t0);
    speed_test(w, length); check_all(w, 250 * length); say("Done.\n");
  }
  if (report) fclose(report);
  SDL_Quit();
  return 0;
}
