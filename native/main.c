/**
 * @file
 * The native version. For now it is the speed test, and a way to take pictures for comparing
 * with the web version:
 *
 *     nocturnia [--seed N] [--window WxH] [--length 0.2]
 *     nocturnia --shot out.ppm --window 640x360 --quality high --at X,Z --cam Y,YAW,PITCH
 *     nocturnia --shot out.ppm --drive 5             drives for 5 seconds first
 *     nocturnia --shot check --window 512x384        looks for invalid pixels along a drive
 */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "app.h"
#include "game.h"
#include "gl.h"
#include "tests.h"
#include "world.h"

int width, height, quit;
static SDL_Window *window;
/** The speed test's results file, or NULL. */
static FILE *report;

void say(const char *format, ...) {
  va_list a; va_start(a, format); vprintf(format, a); va_end(a); fflush(stdout);
  if (report) { va_start(a, format); vfprintf(report, format, a); va_end(a); fflush(report); }
}
void fail(const char *format, ...) {
  char text[6000]; va_list a; va_start(a, format); vsnprintf(text, sizeof text, format, a); va_end(a);
  say("ERROR: %s\n", text); SDL_Quit(); exit(1);
}
double now(void) { return (double)SDL_GetPerformanceCounter() / SDL_GetPerformanceFrequency(); }
void present(void) { SDL_GL_SwapWindow(window); }

void events(void) {
  for (SDL_Event e; SDL_PollEvent(&e); ) switch (e.type) {
    case SDL_QUIT: quit = 1; break;
    case SDL_KEYDOWN: if (e.key.keysym.sym == SDLK_ESCAPE) quit = 1; break;
    case SDL_CONTROLLERDEVICEADDED: {
      SDL_GameController *c = SDL_GameControllerOpen(e.cdevice.which); char *m = c ? SDL_GameControllerMapping(c) : NULL;
      say("  controller: %s\n  mapping: %s\n", c ? SDL_GameControllerName(c) : "?", m ? m : "none"); SDL_free(m); break; }
  }
}

/** What the command line asks for. */
typedef struct {
  uint32_t seed;
  const char *shot, *quality;       /**< where to save a picture, and at which quality level */
  double x, z, drive, length;
  float cam_y, yaw, pitch;
  int plain;                        /**< the PLAIN number for the shaders */
} Options;

/** Reads the command line. Returns 0 if there is something in it that it doesn't know. */
static int parse(int argc, char **argv, Options *o) {
  for (int k = 1; k < argc; k += 2) {
    const char *a = argv[k], *v = k + 1 < argc ? argv[k + 1] : "";
    if (!strcmp(a, "--seed")) o->seed = strtoul(v, NULL, 10);
    else if (!strcmp(a, "--window")) sscanf(v, "%dx%d", &width, &height);
    else if (!strcmp(a, "--length")) o->length = atof(v);
    else if (!strcmp(a, "--shot")) o->shot = v;
    else if (!strcmp(a, "--quality")) o->quality = v;
    else if (!strcmp(a, "--at")) sscanf(v, "%lf,%lf", &o->x, &o->z);
    else if (!strcmp(a, "--cam")) sscanf(v, "%f,%f,%f", &o->cam_y, &o->yaw, &o->pitch);
    else if (!strcmp(a, "--drive")) o->drive = atof(v);
    else if (!strcmp(a, "--plain")) o->plain = atoi(v);
    else { fprintf(stderr, "Unknown option %s\n", a); return 0; }
  }
  return 1;
}

/** Opens the window, with OpenGL ES 3 ready to use. Full screen unless a size was given. */
static void open_window(int hidden) {
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER)) fail("SDL: %s", SDL_GetError());
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);               // depth is only needed in our own buffers
  Uint32 flags = SDL_WINDOW_OPENGL | (hidden ? SDL_WINDOW_HIDDEN : 0) | (width ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
  window = SDL_CreateWindow("Nocturnia", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, width ? width : 640, height ? height : 480, flags);
  if (!window) fail("Window: %s", SDL_GetError());
  if (!SDL_GL_CreateContext(window)) fail("OpenGL ES 3: %s", SDL_GetError());
  if (!gl_load()) fail("The GL driver is missing functions");
  SDL_GL_SetSwapInterval(hidden ? 0 : 1); SDL_ShowCursor(SDL_DISABLE); SDL_GL_GetDrawableSize(window, &width, &height);
}

/** Saves one picture, either from a fixed camera or after driving for a while. */
static void take_shot(const Options *o) {
  int k = 0; while (k < QUALITIES && strcmp(QUALITY[k].name, o->quality)) k++;
  if (k == QUALITIES) fail("No such quality: %s", o->quality);
  Quality q = QUALITY[k]; q.plain = o->plain; world_quality(&q); world_go(0, 0, 1); world_go(o->x, o->z, 1);
  const Game *g = game_state();
  if (o->drive) for (int n = 0; n < o->drive * 30; n++) { *game_controls() = (Controls){.gas = .7}; world_step(1. / 30); }
  else { game_fly(g->car.x, o->cam_y, g->car.z, o->yaw, o->pitch); for (int n = 0; n < 30; n++) world_step(1. / 30); }
  render_frame(g, 1, width, height); save_shot(o->shot);
  GLenum e = gl.GetError(); if (e) fail("GL error 0x%x", e);
}

/** Prints what the device is and can do. */
static void describe(double compile_time) {
  SDL_version v; SDL_GetVersion(&v); SDL_DisplayMode mode = {0}; SDL_GetCurrentDisplayMode(0, &mode);
  say("GPU: %s, %s\nVersion: %s\nShaders: %s\n", gl.GetString(GL_VENDOR), gl.GetString(GL_RENDERER), gl.GetString(GL_VERSION), gl.GetString(GL_SHADING_LANGUAGE_VERSION));
  say("Screen: %dx%d at %d Hz, SDL %d.%d.%d, video %s\n", width, height, mode.refresh_rate, v.major, v.minor, v.patch, SDL_GetCurrentVideoDriver());
  say("Colour buffers: float %d, half float %d\nShaders compiled in %.1f s\n", gl_has("GL_EXT_color_buffer_float"), gl_has("GL_EXT_color_buffer_half_float"), compile_time);
}

int main(int argc, char **argv) {
  Options o = {.seed = 1, .quality = "low", .length = 1, .cam_y = 2}; int bad = 0;
  if (!parse(argc, argv, &o)) return 2;
  if (!o.shot) { report = fopen("speedtest.txt", "w"); say("Nocturnia native speed test, seed %u\n", o.seed); }
  open_window(o.shot != NULL); render_init(); world_start(o.seed);
  if (o.shot && !strcmp(o.shot, "check")) bad = check_pixels(600);
  else if (o.shot) take_shot(&o);
  else {
    double t0 = now(); world_quality(&QUALITY[Q_LOW]); describe(now() - t0);
    speed_test(o.length); check_pixels(250 * o.length); say("Done.\n");
  }
  if (report) fclose(report);
  SDL_Quit();
  return bad ? 1 : 0;
}
