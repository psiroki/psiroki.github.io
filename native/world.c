// Ported from web/js/main.js. Step 3 of the native plan moves the shared rules to src/game.c.
#include <math.h>
#include <string.h>
#include "core.h"
#include "world.h"

#define CHUNK 240.0
static double clamp(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
static double ease(double rate, double dt) { return 1 - exp(-rate * dt); }

static double at_x, at_z, view;
static int in_range(int i, int j) {
  // Shifted boundaries reach up to 0.26 of a chunk past the grid square; allow 0.3.
  double dx = fmax(fmax((i - .3) * CHUNK - at_x, at_x - (i + 1.3) * CHUNK), 0), dz = fmax(fmax((j - .3) * CHUNK - at_z, at_z - (j + 1.3) * CHUNK), 0);
  return hypot(dx, dz) <= view ? dx < 90 && dz < 90 ? 2 : 1 : 0;
}
static void refresh(World *w, double x, double z) {
  if (!w->fresh && hypot(x - w->refreshed[0], z - w->refreshed[1]) < 40) return;
  w->fresh = 0; w->refreshed[0] = x; w->refreshed[1] = z; at_x = x; at_z = z; view = w->q.view;
  int ci = floor(x / CHUNK), cj = floor(z / CHUNK), n = ceil(view / CHUNK) + 1;
  double ox = floor(x / 8) * 8 - 512, oz = floor(z / 8) * 8 - 512;
  sim_clear(); grid_begin(ox, oz);
  render_keep_chunks(in_range);
  for (int j = cj - n; j <= cj + n; j++) for (int i = ci - n; i <= ci + n; i++) {
    int k = in_range(i, j); if (!k) continue;
    sim_add_chunk(i, j, k == 2);
    if (!render_has_chunk(i, j)) { gen_chunk(i, j); render_add_chunk(i, j); }
  }
  render_grid(ox, oz);
}

static void read_car(World *w) {
  const double *a = car_ptr(); Car *c = &w->f.car;
  c->x = a[0]; c->z = a[1]; c->h = a[2]; c->vx = a[3]; c->vz = a[4]; c->steer = a[6]; c->roll = a[7]; c->pitch = a[8]; c->y = a[9];
  c->spin = fmod(a[10], 6.28318530718); c->slip = a[11]; c->wet = a[12]; c->impact = a[13]; c->speed = a[14];
}
static void read_traffic(World *w) {
  static const float PAINT[7][3] = {{.02f, .02f, .025f}, {.25f, .26f, .28f}, {.30f, .02f, .02f}, {.02f, .05f, .16f}, {.30f, .20f, .03f}, {.12f, .13f, .14f}, {.02f, .10f, .09f}};
  const double *a = traffic_ptr(); int n = 0;
  for (int k = 0; k < 160; k++, a += 9) {
    if (!a[5]) continue;
    if (k >= w->q.traffic && n > w->q.traffic) break;
    w->traffic[n++] = (Vehicle){.x = a[0], .z = a[1], .h = a[2], .brake = a[4], .kind = a[5], .color = PAINT[(int)a[6] % 7], .knocked = a[7], .signal = a[8]};
  }
  w->f.traffic = w->traffic; w->f.n_traffic = n;
}

void world_init(World *w, uint32_t seed) {
  *w = (World){.fresh = 1, .since_fog = 9}; set_seed(seed);
  Frame *f = &w->f; f->lights = 1; f->show_car = 1; f->drops = .55f;
  for (int k = 0; k < 3; k++) f->fog[k] = w->fog_goal[k] = (float[]){.05f, .035f, .08f}[k];
}
void world_quality(World *w, const Quality *q) { w->q = *q; w->fresh = 1; render_quality(q); traffic_want(q->traffic); }
void world_go(World *w, double x, double z, int fresh) {
  w->fresh = 1; refresh(w, x, z); car_reset(x, z, fresh); sim_step(0, 0, 0, 0, 0); read_car(w); refresh(w, w->f.car.x, w->f.car.z); w->f.fade = 0;
}
void world_step(World *w, double dt, double gas, double brake, double steer, double hand) {
  static const float NEON[4][3] = {{1, .08f, .45f}, {1, .25f, .05f}, {.1f, 1, .5f}, {.15f, .45f, 1}};
  Frame *f = &w->f; f->time += dt;
  sim_step(dt, gas, brake, steer, hand); read_car(w); read_traffic(w);
  f->car.brake = (brake > 0 && f->car.speed > .5) || hand;
  if (w->fly) f->cam = w->fly_cam;
  else f->cam = (Cam){f->car.x - cos(f->car.h) * 6.6, 2.15, f->car.z - sin(f->car.h) * 6.6, f->car.h, -.1f, 0, 1.05f};
  refresh(w, w->fly ? f->cam.x : f->car.x, w->fly ? f->cam.z : f->car.z);
  if ((w->since_fog += dt) > .5) {                          // fog takes the colour of the local neon
    w->since_fog = 0; double x = f->cam.x, z = f->cam.z;
    double n = clamp((field(30, x / 700, z / 700) - .22) / .45, .12, 1), h = clamp((field(20, x / 1100, z / 1100) - .28) / .42, 0, 1);
    const float *p = NEON[(int)clamp((field(40, x / 1300, z / 1300) - .2) / .6 * 4, 0, 3)];
    w->fog_goal[0] = .016 + .030 * n * p[0] + .010 * h; w->fog_goal[1] = .018 + .024 * n * p[1] + .012 * h; w->fog_goal[2] = .034 + .034 * n * p[2] + .018 * h;
  }
  for (int k = 0; k < 3; k++) f->fog[k] += (w->fog_goal[k] - f->fog[k]) * ease(.8, dt);
  f->vel[0] = w->fly ? 0 : f->car.vx; f->vel[2] = w->fly ? 0 : f->car.vz;
  f->fade = fmin(1, f->fade + dt * 1.2);
}
