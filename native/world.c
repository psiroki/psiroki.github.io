/**
 * @file
 * Ties the shared rules to the native renderer, see world.h.
 */
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "core.h"
#include "game.h"
#include "world.h"

/** How far chunks are needed, in metres. Set by the quality level. */
static double view;
static int loads;
static double load_time;

static MapChunk map[400];
static int n_map;
const MapChunk *world_map(int *count) { *count = n_map; return map; }
/** Forgets the map of chunks that aren't in the list. */
static void map_keep(const int *list, int n) {
  for (int k = n_map - 1; k >= 0; k--) {
    int at = 0; while (at < n && (list[2 * at] != map[k].i || list[2 * at + 1] != map[k].j)) at++;
    if (at == n) { free(map[k].blocks); map[k] = map[--n_map]; }
  }
}
/** Keeps the blocks of the chunk that has just been generated. */
static void map_add(int i, int j) {
  if (n_map == (int)(sizeof map / sizeof *map)) return;
  MapChunk c = {i, j, i * 240., j * 240., block_count(), NULL}; size_t size = c.n * 5 * sizeof(float);
  c.blocks = malloc(size + 1); memcpy(c.blocks, block_ptr(), size); map[n_map++] = c;
}

/** Brings the renderer's chunks and lights up to date for a viewer at (x, z). */
static void load(double x, double z) {
  double begin = now(); int n = stream_update(x, z, view); if (!n) return;
  const int *list = stream_chunks(); const double *corner = stream_origin();
  render_keep_chunks(list, n); map_keep(list, n);
  for (int k = 0; k < n; k++) {
    int i = list[2 * k], j = list[2 * k + 1];
    if (!render_has_chunk(i, j)) { gen_chunk(i, j); render_add_chunk(i, j); map_add(i, j); }
  }
  render_grid(corner[0], corner[1]);
  loads++; load_time += now() - begin;
}
int world_loads(void) { return loads; }
double world_load_time(void) { return load_time; }

void world_start(uint32_t seed) { set_seed(seed); game_shuffle(seed); render_keep_chunks(NULL, 0); map_keep(NULL, 0); }
void world_quality(const Quality *q) { view = q->view; render_quality(q); game_want(q->traffic); stream_reset(); adapt_reset(); }
void world_go(double x, double z, int fresh) {
  const Car *car = &game_state()->car;
  stream_reset(); load(x, z); game_go(x, z, fresh); load(car->x, car->z);
}
void world_step(double dt) {
  const Game *g = game_state(); load_time = 0; game_step(dt);
  if (g->flying) load(g->cam.x, g->cam.z); else load(g->car.x, g->car.z);
}
