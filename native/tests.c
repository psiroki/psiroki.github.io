/**
 * @file
 * Measuring and checking the renderer, see tests.h.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "game.h"
#include "gl.h"
#include "input.h"
#include "sound.h"
#include "tests.h"
#include "world.h"

int check_sound(const char *path) {
  enum { RATE = 48000, SECONDS = 16 };
  static float out[RATE * SECONDS][2]; double loud[SECONDS], peak = 0; int failed = 0;
  sound_init(RATE); double begin = now();
  for (int f = 0; f < SECONDS * 30; f++) {
    double t = f / 30.; Game g = {.walls = {{0, 20}, {0, 20}}};
    if (t >= 3 && t < 8) { g.car.speed = 25; g.car.gas = t < 6; g.car.wet = .5; }
    if (t >= 6 && t < 8) { g.car.slip = .8; g.walls[0] = (Wall){1, 6}; g.walls[1] = (Wall){1, 15}; }
    if (f == 8 * 30) g.crash = 10;
    if (f == 10 * 30) g.thunder = .5;
    sound_update(&g); sound_render(out[f * RATE / 30], RATE / 30);
  }
  double took = now() - begin;
  for (int s = 0; s < SECONDS; s++) {
    double sum = 0;
    for (int k = s * RATE; k < (s + 1) * RATE; k++) for (int c = 0; c < 2; c++) { double v = out[k][c]; if (!(fabs(v) <= 1)) failed++; sum += v * v; peak = fmax(peak, fabs(v)); }
    loud[s] = sqrt(sum / RATE / 2); say("  second %2d: %.4f\n", s, loud[s]);
  }
  const struct { const char *name; int ok; } checks[] = {
    {"every sample is valid", !failed}, {"rain can be heard standing still", loud[2] > .005}, {"full throttle is louder", loud[5] > 1.5 * loud[2]},
    {"so are sliding and echoes", loud[7] > 1.5 * loud[2]}, {"and a crash", loud[8] > 1.25 * loud[9]}, {"thunder is louder than rain", loud[10] > 1.25 * loud[9]},
    {"and fades", loud[15] < 1.1 * loud[9]}, {"nothing is distorted", peak < .95}};
  for (size_t k = 0; k < sizeof checks / sizeof *checks; k++) { say("%s %s\n", checks[k].ok ? "ok  " : "FAIL", checks[k].name); failed += !checks[k].ok; }
  say("Peak %.2f, %.2f%% of one core\n", peak, took / SECONDS * 100);
  if (strcmp(path, "check")) {
    FILE *f = fopen(path, "wb"); if (!f) fail("Can't write %s", path);
    // 32-bit float samples, format 3.
    uint32_t size = sizeof out, head[11] = {0x46464952, 36 + size, 0x45564157, 0x20746d66, 16, 3 | 2 << 16, RATE, RATE * 8, 8 | 32 << 16, 0x61746164, size};
    fwrite(head, 4, 11, f); fwrite(out, 1, size, f); fclose(f);
  }
  return failed;
}

/** One test: a name for the report, the 3D resolution relative to the screen, and the settings. */
typedef struct { const char *name; float scale; Quality q; } Test;

/** Handles events. Esc or Start ends the test. */
static void watch(void) { events(); for (int a; (a = input_next()); ) if (a == ACT_PAUSE) quit = 1; }
/** For qsort. */
static int by_size(const void *a, const void *b) { double d = *(const double *)a - *(const double *)b; return (d > 0) - (d < 0); }

/** Goes to the test route with the given settings and returns where it starts. */
static Car start(const Quality *q, float scale) {
  world_quality(q); render_scale(scale); game_land(); world_go(5000, -3000, 1);
  return game_state()->car;
}
/** Puts the camera `along` metres down the route, turned by yaw and pitch. */
static void fly_along(const Car *from, double along, double yaw, double pitch) {
  game_fly(from->x + cos(from->h) * along, 2.4, from->z + sin(from->h) * along, from->h + yaw, pitch);
}

/** Runs one test and prints its line of the report. */
static void run(const Test *t, double length) {
  static double gaps[2000];
  Car from = start(&t->q, t->scale); int ng = 0, nc = 0; double cost = 0, cpu = 0, t0 = now(), last = t0;
  for (;;) {
    watch(); double at = now(), s = at - t0, dt = at - last; last = at; if (s > 3.3 * length || quit) break;
    int timed = s > 2.4 * length; double begin = now();
    fly_along(&from, s * 18, 0, -.03); world_step(dt > .1 ? .1 : dt); render_frame(game_state(), 1, width, height);
    // The last part waits for each frame to be really finished, and doesn't show it, as that would
    // wait for the screen. The first such frame may still do so and isn't counted.
    if (timed) {
      double c = now() - begin; unsigned char px[4]; gl.ReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
      if (nc++) { cpu += c; cost += now() - begin; }
      continue;
    }
    if (s > .7 * length && ng < 2000) gaps[ng++] = dt;
    present();
  }
  qsort(gaps, ng, sizeof *gaps, by_size); int w, h; render_size(&w, &h);
  if (ng && nc > 1) say("%-28s %8.1f %9.1f %9.1f   %4dx%d\n", t->name, 1 / gaps[ng / 2], cost / (nc - 1) * 1000, cpu / (nc - 1) * 1000, w, h);
}

void speed_test(double length) {
  Quality low = QUALITY[Q_LOW]; Test t[20]; int n = 0;
  #define TEST(label, s, ...) do { Quality q = low; __VA_ARGS__; t[n++] = (Test){label, s, q}; } while (0)
  #define SAVE q.plain = 7, q.small = 1, q.lights = 2, q.view = 260, q.rain = 1000, q.splash = 0
  TEST("Low at 50%", .5f, );
  TEST("50%, empty city", .5f, q.no_city = 1);
  TEST("50%, empty, plain final", .5f, q.no_city = q.plain = 1);
  TEST("50%, plain final pass", .5f, q.plain = 1);
  TEST("50%, plain ground", .5f, q.plain = 2);
  TEST("50%, plain walls", .5f, q.plain = 4);
  TEST("50%, no glows", .5f, q.no_glow = 1);
  TEST("50%, all plain", .5f, q.plain = 7);
  TEST("35%, plain and savings", .35f, SAVE);
  TEST("50%, plain and savings", .5f, SAVE);
  TEST("75%, plain and savings", .75f, SAVE);
  TEST("50%, and no reflections", .5f, SAVE, q.no_mirror = 1);
  TEST("Low at 50%, again", .5f, );
  #undef SAVE
  #undef TEST
  say("\n%-28s %8s %9s %9s %9s\n", "", "fps", "ms", "ms CPU", "3D");
  for (int k = 0; k < n && !quit; k++) run(&t[k], length);
  GLenum e = gl.GetError(); if (e) say("GL error 0x%x\n", e);
}

void save_shot(const char *path) {
  unsigned char *px = malloc((size_t)width * height * 4); FILE *f = fopen(path, "wb"); if (!f) fail("Can't write %s", path);
  gl.PixelStorei(GL_PACK_ALIGNMENT, 1); gl.ReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, px); fprintf(f, "P6 %d %d 255\n", width, height);
  for (int y = height - 1; y >= 0; y--) for (int x = 0; x < width; x++) fwrite(px + 4 * ((size_t)y * width + x), 1, 3, f);
  fclose(f); free(px);
}

/** One run of check_pixels(). Saves pictures of the first few colour jumps as flash0.ppm and so on. */
static int check(const char *name, const Quality *q, float scale, int count) {
  int bad = 0, frames = 0, jumps = 0; static int saved; double last[3] = {0};
  unsigned char *px = malloc((size_t)width * height * 4);
  Car from = start(q, scale);
  for (int k = 0; k < count && !quit; k++) {
    watch(); fly_along(&from, k * .25, sin(k * .02) * .8, .2 * sin(k * .013)); world_step(.05); render_frame(game_state(), 1, width, height);
    double mean[3] = {0}, most = 0; int n = 0;
    gl.ReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, px);
    for (long i = 0; i < (long)width * height; i += 37, n++) for (int c = 0; c < 3; c++) mean[c] += px[i * 4 + c];
    for (int c = 0; c < 3; c++) { mean[c] /= n; most = fmax(most, fabs(mean[c] - last[c])); }
    int b = render_bad_pixels(); if (b) { bad += b; if (frames++ < 5) say("  frame %d: %d bad pixels\n", k, b); }
    if (k > 25 && most > 8 && game_state()->flash == 0) {   // the picture fades in before that
      if (jumps++ < 8) say("  frame %d: colour jumps from %.0f %.0f %.0f to %.0f %.0f %.0f\n", k, last[0], last[1], last[2], mean[0], mean[1], mean[2]);
      if (saved < 4) { char path[32]; sprintf(path, "flash%d.ppm", saved++); save_shot(path); }
    }
    memcpy(last, mean, sizeof last); gl.BindFramebuffer(GL_FRAMEBUFFER, 0); present();
  }
  say("%s: %d bad pixels in %d of %d frames, %d colour jumps\n", name, bad, frames, count, jumps);
  free(px); return bad + jumps;
}
int check_pixels(int count) {
  Quality low = QUALITY[Q_LOW], high = QUALITY[Q_HIGH], raw = low, raw_high = high; raw.raw = raw_high.raw = 1; say("\n");
  check("Unguarded", &raw, .5f, count); int bad = check("Guarded", &low, .5f, count);
  if (count > 300) { check("High, unguarded", &raw_high, 1, count); bad += check("High, guarded", &high, 1, count); }
  return bad;
}
