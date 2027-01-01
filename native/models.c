/**
 * @file
 * Vehicle meshes, built from lofted cross-sections, see models.h.
 * Materials: 0 paint, 1 glass, 2 rubber and trim, 3 headlight, 4 tail light, 5 metal.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "models.h"

typedef struct { double x, y, z; } V3;
const float WHEELS[4][2] = {{1.32f, 1}, {1.32f, -1}, {-1.38f, 1}, {-1.38f, -1}};

/** Adds a triangle, flat shaded. Skips it if it has no area. */
static void tri(Mesh *m, V3 a, V3 b, V3 c, int mat) {
  V3 u = {b.x - a.x, b.y - a.y, b.z - a.z}, w = {c.x - a.x, c.y - a.y, c.z - a.z};
  V3 n = {u.y * w.z - u.z * w.y, u.z * w.x - u.x * w.z, u.x * w.y - u.y * w.x};
  double l = sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
  if (l < 1e-9) return;
  if (m->n + 21 > m->room) { m->room = m->room ? m->room * 2 : 4096; m->v = realloc(m->v, m->room * sizeof(float)); }
  V3 p[3] = {a, b, c};
  for (int k = 0; k < 3; k++) {
    float f[7] = {p[k].x, p[k].y, p[k].z, mat, n.x / l, n.y / l, n.z / l};
    memcpy(m->v + m->n, f, sizeof f); m->n += 7;
  }
}
/** Adds a flat four-sided face, its corners in order around the edge. */
static void quad(Mesh *m, V3 a, V3 b, V3 c, V3 d, int mat) { tri(m, a, b, c, mat); tri(m, a, c, d, mat); }

/**
 * Joins cross-sections into a closed body.
 * @param st n stations {x, yBottom, yTop, halfWidthBottom, halfWidthTop} from the nose backwards
 * @param side the material
 * @param tops the material of the top face between two stations, or NULL for the same as the sides
 */
static void loft(Mesh *m, const double (*st)[5], int n, int side, const int *tops) {
  #define RING(s) {{s[0], s[1], s[3]}, {s[0], s[2], s[4]}, {s[0], s[2], -s[4]}, {s[0], s[1], -s[3]}}
  for (int k = 0; k + 1 < n; k++) {
    V3 a[4] = RING(st[k]), b[4] = RING(st[k + 1]);
    for (int e = 0; e < 4; e++) quad(m, a[e], a[(e + 1) % 4], b[(e + 1) % 4], b[e], e == 1 && tops ? tops[k] : side);
  }
  V3 f[4] = RING(st[0]), r[4] = RING(st[n - 1]);
  quad(m, f[3], f[2], f[1], f[0], side); quad(m, r[0], r[1], r[2], r[3], side);
}
/** loft() with the stations written in place. */
#define LOFT(m, side, tops, ...) do { static const double st[][5] = __VA_ARGS__; loft(m, st, sizeof st / sizeof *st, side, tops); } while (0)
/** A box centred on (x, y, z). */
static void box(Mesh *m, double x, double y, double z, double sx, double sy, double sz, int mat) {
  int from = m->n;
  double st[2][5] = {{x + sx / 2, y - sy / 2, y + sy / 2, sz / 2, sz / 2}, {x - sx / 2, y - sy / 2, y + sy / 2, sz / 2, sz / 2}};
  loft(m, (const double (*)[5])st, 2, mat, NULL);
  for (int k = from; k < m->n; k += 7) m->v[k + 2] += z;
}
/** A wheel of radius r and width w, with its rim facing dir: 1 right, -1 left. */
static void wheel(Mesh *m, double x, double y, double z, double r, double w, int dir) {
  double zo = z + dir * w / 2, zi = z - dir * w / 2;
  #define P(k, q, zz) (V3){x + cos((k) / 18. * 6.2832) * (q), y + sin((k) / 18. * 6.2832) * (q), zz}
  #define FACE(a, b, c, d, mat) do { if (dir > 0) quad(m, d, c, b, a, mat); else quad(m, a, b, c, d, mat); } while (0)
  for (int k = 0; k < 18; k++) {
    FACE(P(k, r, zi), P(k, r, zo), P(k + 1, r, zo), P(k + 1, r, zi), 2);
    FACE(P(k, r, zo), P(k, r * .7, zo), P(k + 1, r * .7, zo), P(k + 1, r, zo), 2);
    if (k % 3) FACE(P(k, r * .7, zo), P(k, 0, zo + dir * .01), P(k + 1, 0, zo + dir * .01), P(k + 1, r * .7, zo), 5);
    else FACE(P(k, r * .7, zo - dir * .04), P(k, 0, zo - dir * .02), P(k + 1, 0, zo - dir * .02), P(k + 1, r * .7, zo - dir * .04), 2);
  }
}

/** The player's car, and with wheels also the cars in traffic. */
static void coupe(Mesh *m, int wheels) {
  LOFT(m, 0, NULL, {{2.25, .30, .47, .74, .72}, {2.05, .22, .56, .92, .84}, {1.75, .21, .67, .96, .88}, {1.0, .20, .73, .97, .88}, {.55, .20, .77, .97, .88},
    {-1.2, .20, .85, .98, .88}, {-2.05, .26, .90, .95, .84}, {-2.26, .42, .88, .88, .80}});
  LOFT(m, 1, ((const int[]){1, 0, 1}), {{.95, .70, .74, .80, .78}, {-.15, .76, 1.14, .84, .60}, {-.85, .80, 1.16, .84, .60}, {-1.95, .84, .91, .80, .70}});
  for (int k = 0; k < 4; k++) box(m, k < 2 ? 1.32 : -1.38, .37, WHEELS[k][1] * .855, .80, .48, .25, 2);   // wheel arches
  box(m, 2.17, .49, 0, .10, .045, 1.50, 3);
  box(m, -2.25, .74, 0, .06, .06, 1.62, 4);
  box(m, -2.20, .33, 0, .14, .14, 1.30, 2);
  box(m, -2.12, 1.0, 0, .26, .035, 1.55, 2);                                                                // spoiler
  for (int s = 1; s >= -1; s -= 2) { box(m, -2.12, .94, s * .62, .10, .12, .04, 2); box(m, .42, .84, s * .90, .15, .11, .20, 0); }
  if (wheels) for (int k = 0; k < 4; k++) wheel(m, k < 2 ? 1.32 : -1.38, .34, WHEELS[k][1] * .87, .34, .26, WHEELS[k][1]);
}
/** The van in traffic. */
static void van(Mesh *m) {
  LOFT(m, 0, NULL, {{2.70, .30, .75, .90, .86}, {2.55, .24, 1.0, .99, .92}, {1.95, .22, 1.1, 1.02, .95}, {-2.6, .22, 1.1, 1.02, .98}, {-2.70, .3, 1.1, 1.0, .96}});
  LOFT(m, 1, ((const int[]){1, 0}), {{2.35, 1.02, 1.05, .93, .92}, {1.45, 1.08, 2.0, .95, .84}, {.75, 1.08, 2.06, .95, .85}});
  LOFT(m, 0, NULL, {{.76, 1.08, 2.08, .97, .87}, {-2.68, 1.08, 2.08, .98, .88}});
  for (int a = 0; a < 2; a++) for (int s = 1; s >= -1; s -= 2) { double x = a ? -1.7 : 1.7; box(m, x, .42, s * .90, .86, .54, .26, 2); wheel(m, x, .36, s * .92, .36, .26, s); }
  for (int s = 1; s >= -1; s -= 2) { box(m, 2.66, .72, s * .68, .10, .12, .34, 3); box(m, -2.70, .95, s * .86, .06, .42, .14, 4); }
}
void build_model(int which, Mesh *m) {
  *m = (Mesh){0};
  if (which == M_VAN) van(m); else if (which == M_WHEEL) wheel(m, 0, 0, 0, .34, .26, 1); else coupe(m, which == M_CAR);
}
