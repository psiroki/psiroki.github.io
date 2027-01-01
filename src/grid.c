/**
 * @file
 * Light grid: a square of 8 m cells laid over the street plan around the camera. Each cell
 * lists the (up to 8) lights that matter most there, so a pixel only looks at its own cell.
 * The strongest come first: on Low, the shaders only read the first few.
 */
#include "base.h"

#define N 128
#define CELL 8.0
#define SLOTS 8
#define MAX_L 16384
#define NONE 0xffff
static uint16_t cells[N * N * SLOTS];
static float weight[N * N * SLOTS];
static float data[MAX_L * 8];      // x y z radius | r g b type, relative to the grid origin
static int nL;
static double ox, oz;

EXPORT(grid_cells) uint16_t *grid_cells(void) { return cells; }
EXPORT(grid_lights) float *grid_lights(void) { return data; }
EXPORT(grid_count) int grid_count(void) { return nL; }

EXPORT(grid_begin) void grid_begin(double x, double z) {
  ox = x; oz = z; nL = 0;
  for (int k = 0; k < N * N * SLOTS; k++) { cells[k] = NONE; weight[k] = 0; }
}

/** Adds n lights whose positions are relative to (cx, cz). */
void grid_add(const float *l, int n, double cx, double cz) {
  for (; n--; l += 8) {
    double x = l[0] + cx - ox, z = l[2] + cz - oz, r = l[3];
    if (x < -r || z < -r || x > N * CELL + r || z > N * CELL + r || nL >= MAX_L) continue;
    float *p = data + 8 * nL;
    for (int k = 0; k < 8; k++) p[k] = l[k];
    p[0] = x; p[2] = z;
    double lum = l[4] + l[5] + l[6];
    int x0 = (int)maxd(0, fl((x - r) / CELL)), x1 = (int)mind(N - 1, fl((x + r) / CELL));
    int z0 = (int)maxd(0, fl((z - r) / CELL)), z1 = (int)mind(N - 1, fl((z + r) / CELL));
    for (int j = z0; j <= z1; j++) for (int i = x0; i <= x1; i++) {
      double dx = x - clampd(x, i * CELL, i * CELL + CELL), dz = z - clampd(z, j * CELL, j * CELL + CELL);
      double d2 = dx * dx + dz * dz;
      if (d2 >= r * r) continue;
      float w = lum * (1 - d2 / (r * r)) / (d2 + 40);
      int c = (j * N + i) * SLOTS, k = c + SLOTS - 1;
      if (w <= weight[k]) continue;
      for (; k > c && weight[k - 1] < w; k--) { weight[k] = weight[k - 1]; cells[k] = cells[k - 1]; }
      weight[k] = w; cells[k] = nL;
    }
    nL++;
  }
}
