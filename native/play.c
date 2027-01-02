/**
 * @file
 * The game loop, see play.h.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "app.h"
#include "game.h"
#include "hud.h"
#include "input.h"
#include "menu.h"
#include "play.h"
#include "render.h"
#include "settings.h"
#include "sound.h"
#include "tests.h"
#include "ui.h"
#include "world.h"

static int state;
static uint32_t seed;
/** The quality level in use, which follows settings.quality when the menu closes. */
static int quality = -1;
/** Automatic resolution, relative to the quality level's. */
static double scale = 1;
/** Something changed while paused, so the picture has to be drawn again. */
static int redraw;
static double fps = 60;
/** Button presses and checks for testing, or NULL. */
static FILE *script;

void show_loading(void) {
  ui_begin(width, height); ui_rect(0, 0, width, height, 0x05060bff);
  ui_text(F_TEXT, CENTRE, width / 2.f, (height - ui_line(F_TEXT)) / 2, 2 * ui_scale, UI_TEXT, "Raining..."); ui_end(); present();
}

// ---------------------------------------------------------------- where the time goes
enum { T_RULES, T_STREETS, T_DRAW, T_WAIT, PARTS };
static const char *const PART[PARTS] = {"rules", "streets", "drawing", "waiting"};
#define MAX_TIMES 60000
static struct { double sum[PARTS], worst[PARTS]; int frames, slow, loads; double loading, last; float ms[MAX_TIMES]; } stats;

/** Notes how long a frame took in total and in parts, in seconds. Prints the first slow ones. */
static void count(double total, const double *part, int streets) {
  for (int k = 0; k < PARTS; k++) { stats.sum[k] += part[k]; stats.worst[k] = fmax(stats.worst[k], part[k]); }
  if (stats.frames < MAX_TIMES) stats.ms[stats.frames] = total * 1000;
  stats.frames++; stats.loads += streets; stats.loading += part[T_STREETS];
  if (total < 1.7 / settings.fps) return;
  if (stats.slow++ < 60) say("slow frame at %.1f s: %.0f ms = rules %.1f, streets %.1f, drawing %.1f, waiting %.1f\n", game_state()->time, total * 1000, part[0] * 1000, part[1] * 1000, part[2] * 1000, part[3] * 1000);
}
/** Logs how the city is being drawn. */
static void say_picture(const char *when) {
  int w, h; render_size(&w, &h);
  say("%s %s quality at %dx%d of %dx%d, %s, %d samples\n", when, QUALITY[quality].name, w, h, width, height, settings.pixels ? "sharp" : "smooth", render_samples());
}
static int by_size(const void *a, const void *b) { float d = *(const float *)a - *(const float *)b; return (d > 0) - (d < 0); }
static void summary(void) {
  int n = stats.frames < MAX_TIMES ? stats.frames : MAX_TIMES; if (!n) return;
  qsort(stats.ms, n, sizeof *stats.ms, by_size);
  say("\n%d frames driven, goal %d fps\n", stats.frames, settings.fps); say_picture("Finally");
  say("Frame: median %.1f ms, 95%% within %.1f, 99%% within %.1f, slowest %.1f; %d slow ones\n", stats.ms[n / 2], stats.ms[n * 95 / 100], stats.ms[n * 99 / 100], stats.ms[n - 1], stats.slow);
  for (int k = 0; k < PARTS; k++) say("  %-8s %6.2f ms on average, %6.1f at most\n", PART[k], stats.sum[k] / stats.frames * 1000, stats.worst[k] * 1000);
  if (stats.loads) say("  Streets were loaded %d times, %.1f ms each over several frames\n", stats.loads, stats.loading / stats.loads * 1000);
}

// ---------------------------------------------------------------- settings
/** Whether the resolution adapts to the speed. */
static int automatic(void) { return !settings.resolution && !settings.pixels; }
/** Puts the settings into effect that take no time, so they can be seen behind the menu. */
static void apply_picture(void) {
  render_pixels(settings.pixels); render_antialias(settings.antialias);
  render_scale(settings.resolution ? settings.resolution / 100. : QUALITY[quality].scale * scale);
}
/** Puts all settings into effect. A new quality level may have to compile its shaders. */
static void apply(void) {
  static int fps_before, antialias_before;
  if (settings.quality != quality) { if (quality >= 0) show_loading(); quality = settings.quality; scale = 1; world_quality(&QUALITY[quality]); }
  // What the automatic resolution has learnt no longer holds.
  if (settings.fps != fps_before || settings.antialias != antialias_before) { scale = 1; adapt_reset(); }
  fps_before = settings.fps; antialias_before = settings.antialias;
  apply_picture();
  // Two screen refreshes per frame are steadier than one that is sometimes missed.
  SDL_GL_SetSwapInterval(settings.fps == 30 ? 2 : 1);
}

/** Opens or closes the audio device as the player wishes, and is quiet while paused. */
static void apply_sound(void) {
  if (script) return;
  if (sound_buffer() > settings.buffer) settings.buffer = sound_buffer();     // it needed the large one
  if (settings.sound) sound_start(settings.buffer); else sound_stop();
  sound_switch(state != PAUSED);
}

// ---------------------------------------------------------------- what the player asks for
static void go(double x, double z, int fresh) { world_go(x, z, fresh); hud_reset(); }
static void far_away(void) { double x = rand() / (double)RAND_MAX * 2 - 1, z = rand() / (double)RAND_MAX * 2 - 1; go(x * 5e9, z * 5e9, 1); }
static void set_state(int s) {
  state = s; redraw = 1; input_menu(s != PLAY); apply_sound();
  if (s != PLAY) menu_open(s == PAUSED); else { if (!script) settings_save(); apply(); }
  // Notes the speed of each drive, so that settings can be compared in the log.
  if (s == PAUSED && !script) { say("%.0f fps. ", fps); say_picture("That was"); }
}
static void handle(int action) {
  const Car *car = &game_state()->car;
  if (state != PLAY) {
    redraw = 1;
    switch (menu_nav(action)) {
      case MENU_DRIVE: set_state(PLAY); break;
      case MENU_RESET: set_state(PLAY); go(car->x, car->z, 0); break;
      case MENU_FAR: set_state(PLAY); far_away(); break;
      case MENU_CITY: set_state(PLAY); seed = 1 + rand() % 999999; world_start(seed); go(0, 0, 1); break;
      case MENU_CHANGED: apply_picture(); apply_sound(); break;
      case MENU_QUIT: quit = 1; break;
    }
    return;
  }
  const Game *g = game_state();
  switch (action) {
    case ACT_PAUSE: set_state(PAUSED); break;
    case ACT_CAMERA: game_camera(((int)g->mode + 1) % CAMERAS); break;
    case ACT_RESET: go(car->x, car->z, 0); break;
    case ACT_FAR: far_away(); break;
    case ACT_LIGHTS: settings.lights = !settings.lights; break;
    case ACT_SOUND: settings.sound = !settings.sound; apply_sound(); break;
    case ACT_FLY: if (g->flying) game_land(); else { game_fly(g->cam.x, g->cam.y + 2, g->cam.z, g->cam.yaw, g->cam.pitch); *game_controls() = (Controls){0}; } break;
  }
}

/** Draws the city with the menu or the HUD over it. */
static void draw(double dt) {
  const Game *g = game_state(); char text[80], size[24]; int w, h;
  render_frame(g, settings.lights, width, height); render_size(&w, &h);
  if (settings.pixels) snprintf(size, sizeof size, "%dx%d", w, h); else snprintf(size, sizeof size, "%d%%", (int)lround(100. * w / width));
  ui_begin(width, height);
  if (state == PLAY) { snprintf(text, sizeof text, "%d fps  %s", (int)lround(fps), size); hud_draw(g, dt, width, height, text); }
  else {
    if (state == PAUSED) snprintf(text, sizeof text, "City %u.  Last drive: %d fps.  Now at %s", seed, (int)lround(fps), size);
    else snprintf(text, sizeof text, "City %u", seed);
    menu_draw(width, height, input_is_pad(), text);
  }
  ui_end();
}

// ---------------------------------------------------------------- scripted play, for tests
static int failed;
/** Carries out the script's commands that are due at time t. Returns 0 at its end. */
static int run_script(double t) {
  static char line[200]; static double due = -1; static char what[32], arg[100];
  for (;;) {
    if (due < 0) {
      do if (!fgets(line, sizeof line, script)) return 0; while (line[0] == '#' || line[0] == '\n');
      arg[0] = 0; if (sscanf(line, "%lf %31s %99s", &due, what, arg) < 2) fail("Script: %s", line);
    }
    if (due > t) return 1;
    due = -1; SDL_Event e = {0}; const Game *g = game_state(); double want = 0; int down = what[0] == '+', ok = 1;
    const char *name = what + 1;
    if (!strcmp(name, "key")) { e.type = down ? SDL_KEYDOWN : SDL_KEYUP; e.key.keysym.scancode = SDL_GetScancodeFromName(arg); SDL_PushEvent(&e); }
    else if (!strcmp(name, "button")) { e.type = down ? SDL_CONTROLLERBUTTONDOWN : SDL_CONTROLLERBUTTONUP; e.cbutton.button = SDL_GameControllerGetButtonFromString(arg); SDL_PushEvent(&e); }
    else if (!strcmp(name, "axis")) { e.type = SDL_CONTROLLERAXISMOTION; e.caxis.axis = SDL_GameControllerGetAxisFromString(arg); e.caxis.value = down ? 32767 : 0; SDL_PushEvent(&e); }
    else if (!strcmp(what, "shot")) save_shot(arg);
    else {
      // name=value, name<value or name>value
      char *op = strpbrk(arg, "=<>"); if (strcmp(what, "expect") || !op) fail("Script: %s", line);
      char sign = *op; *op = 0; want = atof(op + 1);
      int w, h; render_size(&w, &h);
      double is = !strcmp(arg, "width") ? w : !strcmp(arg, "samples") ? render_samples() : !strcmp(arg, "rumble") ? settings.rumble : !strcmp(arg, "sound") ? settings.sound : !strcmp(arg, "hand") ? game_controls()->hand
        : !strcmp(arg, "gas") ? game_controls()->gas : !strcmp(arg, "brake") ? game_controls()->brake : !strcmp(arg, "state") ? state : !strcmp(arg, "speed") ? g->car.speed * 3.6 : !strcmp(arg, "steer") ? g->car.steer : !strcmp(arg, "lights") ? settings.lights : !strcmp(arg, "mode") ? g->mode
        : !strcmp(arg, "fps") ? settings.fps : !strcmp(arg, "quality") ? quality : !strcmp(arg, "quit") ? quit : !strcmp(arg, "x") ? fabs(g->car.x) : !strcmp(arg, "slip") ? g->car.slip : NAN;
      ok = sign == '=' ? is == want : sign == '<' ? is < want : is > want;
      if (!ok) failed++;
      say("%s %5.1f s: %s%c%g%s", ok ? "ok  " : "FAIL", t, arg, sign, want, ok ? "\n" : ""); if (!ok) say(", but it is %g\n", is);
    }
  }
}

int play(uint32_t first_seed, const char *script_path) {
  seed = first_seed; srand(SDL_GetPerformanceCounter());
  if (script_path && !(script = fopen(script_path, "r"))) fail("Can't read %s", script_path);
  settings_defaults(height);
  if (!script_path) { settings_load(); if (settings.sound) sound_start(settings.buffer); }
  adapt_least(.2); apply(); world_go(0, 0, 1); set_state(START);
  const Game *g = game_state(); double last = now(), script_time = 0, due = last; int skip = 1;
  while (!quit || script) {
    double begin = now(), total = begin - last, dt = script ? 1. / 30 : fmin(total, .1), part[PARTS] = {0}; last = begin;
    if (script && !run_script(script_time += dt)) break;
    events(); input_poll(dt);
    for (int a; !quit && (a = input_next()); ) { handle(a); skip = 1; }
    if (quit && !script) break;
    if (state == PAUSED) {
      // While paused, only draw when something has changed.
      if (redraw) { redraw = 0; draw(0); present(); } else if (!script) SDL_Delay(15);
      skip = 1; last = now(); continue;
    }
    if (!skip && state == PLAY) fps += (1 / fmax(total, .001) - fps) * .05;
    if (!skip && !script && automatic()) {
      double s = adapt(total * 1000, 1000. / settings.fps, scale, QUALITY[quality].scale, 0);
      if (s != scale) { scale = s; apply_picture(); }
    }
    Controls *c = game_controls();
    if (state == PLAY) input_read(dt, g->car.speed, g->flying, c); else { c->gas = c->brake = c->steer = 0; c->hand = 1; }
    int loads = world_loads(); world_step(dt); double stepped = now();
    part[T_STREETS] = world_load_time(); part[T_RULES] = stepped - begin - part[T_STREETS];
    sound_update(g);
    if (g->crash && settings.rumble) input_rumble(g->crash / 12, 120 + g->crash * 15);
    draw(dt); double drawn = now(); present();
    // If the driver ignores the swap interval, wait here. A little short, so as not to miss a refresh.
    if (settings.fps == 30 && !script) { due = fmax(due + .032, now() - .032); double left = due - now(); if (left > .001) SDL_Delay(left * 1000); }
    part[T_DRAW] = drawn - stepped; part[T_WAIT] = now() - drawn;
    if (state == PLAY && !skip && !script) count(now() - begin, part, world_loads() - loads);
    skip = 0;
  }
  if (script) fclose(script); else { apply_sound(); settings_save(); summary(); sound_stop(); }
  return failed;
}
