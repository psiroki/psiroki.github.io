/**
 * @file
 * Ties the shared rules to the native renderer, see world.h.
 */
#include "core.h"
#include "game.h"
#include "world.h"

/** How far chunks are needed, in metres. Set by the quality level. */
static double view;

/** Brings the renderer's chunks and lights up to date for a viewer at (x, z). */
static void load(double x, double z) {
  int n = stream_update(x, z, view); if (!n) return;
  const int *list = stream_chunks(); const double *corner = stream_origin();
  render_keep_chunks(list, n);
  for (int k = 0; k < n; k++) {
    int i = list[2 * k], j = list[2 * k + 1];
    if (!render_has_chunk(i, j)) { gen_chunk(i, j); render_add_chunk(i, j); }
  }
  render_grid(corner[0], corner[1]);
}

void world_start(uint32_t seed) { set_seed(seed); game_shuffle(seed); }
void world_quality(const Quality *q) { view = q->view; render_quality(q); game_want(q->traffic); stream_reset(); adapt_reset(); }
void world_go(double x, double z, int fresh) {
  const Car *car = &game_state()->car;
  stream_reset(); load(x, z); game_go(x, z, fresh); load(car->x, car->z);
}
void world_step(double dt) {
  const Game *g = game_state(); game_step(dt);
  if (g->flying) load(g->cam.x, g->cam.z); else load(g->car.x, g->car.z);
}
