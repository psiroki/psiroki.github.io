/**
 * @file
 * The native version: the window, the command line, and what it starts.
 *
 *     nocturnia [--seed N] [--window WxH]            the game, full screen unless a size is given
 *     nocturnia --bench 1                            the speed test, a smaller number is shorter
 *     nocturnia --script test/play.txt               presses buttons by itself and checks the result
 *     nocturnia --sound out.wav                      checks the sound and saves it, or only checks: --sound check
 *     nocturnia --shot out.ppm --window 640x360 --quality high --at X,Z --cam Y,YAW,PITCH
 *     nocturnia --shot out.ppm --drive 5             drives for 5 seconds first
 *     nocturnia --shot out.ppm --pixels 5 --antialias 4   sharp pixels of 5x5, 4 samples each
 *     nocturnia --shot check --window 512x384        looks for invalid pixels along a drive
 */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <SDL.h>
#include "app.h"
#include "game.h"
#include "gl.h"
#include "input.h"
#include "play.h"
#include "tests.h"
#include "ui.h"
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
  for (SDL_Event e; SDL_PollEvent(&e); ) if (e.type == SDL_QUIT) quit = 1; else input_event(&e);
}

/** What the command line asks for. */
typedef struct {
  uint32_t seed;
  const char *shot, *quality;       /**< where to save a picture, and at which quality level */
  const char *script, *sound;
  double x, z, drive;
  double bench;                     /**< how long the speed test is, 0 to play instead */
  float cam_y, yaw, pitch;
  int plain;                        /**< the PLAIN number for the shaders, -1 for the level's own */
  int pixels, antialias;            /**< see render_pixels() and render_antialias() */
} Options;

/** Reads the command line. Returns 0 if there is something in it that it doesn't know. */
static int parse(int argc, char **argv, Options *o) {
  for (int k = 1; k < argc; k += 2) {
    const char *a = argv[k], *v = k + 1 < argc ? argv[k + 1] : "";
    if (!strcmp(a, "--seed")) o->seed = strtoul(v, NULL, 10);
    else if (!strcmp(a, "--window")) sscanf(v, "%dx%d", &width, &height);
    else if (!strcmp(a, "--bench")) o->bench = atof(v);
    else if (!strcmp(a, "--script")) o->script = v;
    else if (!strcmp(a, "--sound")) o->sound = v;
    else if (!strcmp(a, "--shot")) o->shot = v;
    else if (!strcmp(a, "--quality")) o->quality = v;
    else if (!strcmp(a, "--at")) sscanf(v, "%lf,%lf", &o->x, &o->z);
    else if (!strcmp(a, "--cam")) sscanf(v, "%f,%f,%f", &o->cam_y, &o->yaw, &o->pitch);
    else if (!strcmp(a, "--drive")) o->drive = atof(v);
    else if (!strcmp(a, "--plain")) o->plain = atoi(v);
    else if (!strcmp(a, "--pixels")) o->pixels = atoi(v);
    else if (!strcmp(a, "--antialias")) o->antialias = atoi(v);
    else { fprintf(stderr, "Unknown option %s\n", a); return 0; }
  }
  return 1;
}

/** Opens the window, with OpenGL ES 3 ready to use. Full screen unless a size was given. */
static void open_window(int hidden) {
  // Real controllers would disturb the scripted tests.
  if (SDL_Init(SDL_INIT_VIDEO | (hidden ? 0 : SDL_INIT_GAMECONTROLLER))) fail("SDL: %s", SDL_GetError());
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
  Quality q = QUALITY[k]; if (o->plain >= 0) q.plain = o->plain;
  render_pixels(o->pixels); render_antialias(o->antialias); world_quality(&q); world_go(0, 0, 1); world_go(o->x, o->z, 1);
  const Game *g = game_state();
  if (o->drive) for (int n = 0; n < o->drive * 30; n++) { *game_controls() = (Controls){.gas = .7}; world_step(1. / 30); }
  else { game_fly(g->car.x, o->cam_y, g->car.z, o->yaw, o->pitch); for (int n = 0; n < 30; n++) world_step(1. / 30); }
  render_frame(g, 1, width, height); save_shot(o->shot);
  GLenum e = gl.GetError(); if (e) fail("GL error 0x%x", e);
}

/** Prints the first line of a file, if there is such a file. */
static void say_file(const char *name, const char *path) {
  char line[100]; FILE *f = fopen(path, "r"); if (!f) return;
  if (fgets(line, sizeof line, f)) { line[strcspn(line, "\n")] = 0; say("%s%s", name, line); }
  fclose(f);
}
/** Prints what the device is and can do. */
static void describe(void) {
  say_file("CPU: cores ", "/sys/devices/system/cpu/online"); say_file(", governor ", "/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor");
  say_file(", up to kHz ", "/sys/devices/system/cpu/cpu0/cpufreq/scaling_max_freq"); say("\n");
  SDL_version v; SDL_GetVersion(&v); SDL_DisplayMode mode = {0}; SDL_GetCurrentDisplayMode(0, &mode);
  say("GPU: %s, %s\nVersion: %s\nShaders: %s\n", gl.GetString(GL_VENDOR), gl.GetString(GL_RENDERER), gl.GetString(GL_VERSION), gl.GetString(GL_SHADING_LANGUAGE_VERSION));
  say("Screen: %dx%d at %d Hz, SDL %d.%d.%d, video %s\n", width, height, mode.refresh_rate, v.major, v.minor, v.patch, SDL_GetCurrentVideoDriver());
  say("Colour buffers: float %d, half float %d\n", gl_has("GL_EXT_color_buffer_float"), gl_has("GL_EXT_color_buffer_half_float"));
}

int main(int argc, char **argv) {
  Options o = {.quality = "low", .cam_y = 2, .plain = -1, .antialias = -1}; int bad = 0;
  if (!parse(argc, argv, &o)) return 2;
  if (o.sound) return check_sound(o.sound) ? 1 : 0;
  int playing = !o.shot && !o.bench;
  // A different city every time, but always the same one for tests.
  if (!o.seed) o.seed = playing && !o.script ? 1 + time(NULL) % 999999 : 1;
  if (o.bench) { report = fopen("speedtest.txt", "w"); say("Nocturnia native speed test, seed %u\n", o.seed); }
  open_window(o.shot || o.script); ui_init(height); render_init(); world_start(o.seed);
  if (playing) { show_loading(); describe(); bad = play(o.seed, o.script); }
  else if (o.bench) { describe(); speed_test(o.bench); check_pixels(250 * o.bench); say("Done.\n"); }
  else if (!strcmp(o.shot, "check")) bad = check_pixels(600);
  else take_shot(&o);
  if (report) fclose(report);
  SDL_Quit();
  return bad ? 1 : 0;
}
