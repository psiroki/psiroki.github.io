/**
 * @file
 * City generator. x grows east, z grows south, y is up. Units are metres.
 *
 * The plane is tiled by a basketweave of districts (cells and the hubs between them).
 * Districts are cut into blocks by streets. Roads are the space left over, so every
 * block has road on all four sides and the whole road network is connected.
 * Everything a chunk returns is relative to (i*D, j*D), so numbers stay small anywhere.
 *
 * CHANNELS: 10 district stream, 11 block stream, 20-21 height, 30-31 neon, 40-41 palette,
 *           60-63 megatowers, 70-72 parishes, 80-81/84-85 avenue runs, 82/86 edge shifts
 */
#include "base.h"

uint32_t S = 1;
EXPORT(set_seed) void set_seed(uint32_t s) { S = s; }
EXPORT(hash) uint32_t hash(uint32_t p, uint32_t s) { return sq(p, s); }
EXPORT(field) double field(int ch, double x, double y) { return fbm(ch, x, y); }

// ---------------------------------------------------------------- outputs
#define INST_F 12        // x y z kind | sx sy sz seed | r g b param
#define LIGHT_F 8        // x y z radius | r g b type
#define MAX_INST 24000
#define MAX_LIGHT 4000
#define MAX_ROAD 400
#define MAX_BLOCK 400
#define MAX_COL 3000
static float inst[MAX_INST * INST_F];
static float lights[MAX_LIGHT * LIGHT_F];
static float roads[MAX_ROAD * 5];     // axis(0 = along x, 1 = along z) centre lo hi width
static float blocks[MAX_BLOCK * 5];   // x0 z0 x1 z1 kind
static float cols[MAX_COL * 4];       // solid rectangles x0 z0 x1 z1
static int nInst, nLight, nRoad, nBlock, nCol;
static float maxH;

EXPORT(inst_ptr) float *inst_ptr(void) { return inst; }
EXPORT(inst_count) int inst_count(void) { return nInst; }
EXPORT(light_ptr) float *light_ptr(void) { return lights; }
EXPORT(light_count) int light_count(void) { return nLight; }
EXPORT(road_ptr) float *road_ptr(void) { return roads; }
EXPORT(road_count) int road_count(void) { return nRoad; }
EXPORT(block_ptr) float *block_ptr(void) { return blocks; }
EXPORT(block_count) int block_count(void) { return nBlock; }
EXPORT(col_ptr) float *col_ptr(void) { return cols; }
EXPORT(col_count) int col_count(void) { return nCol; }
EXPORT(max_height) float max_height(void) { return maxH; }

enum { K_BUILD, K_DARK, K_SIGN, K_POLE, K_LAMP, K_SLAB, K_BEACON, K_MARK, K_ZEBRA, K_HOLO, K_TREE, K_STONE, K_ROOF };
enum { B_BUILT, B_PARK, B_PLAZA, B_MEGA, B_CHURCH };

typedef struct { float r, g, b; } Col;

static void box(double x, double y, double z, double sx, double sy, double sz,
                int kind, uint32_t seed, Col c, double param) {
  if (nInst >= MAX_INST || sx <= 0 || sy <= 0 || sz <= 0) return;
  float *p = inst + INST_F * nInst++;
  p[0] = x; p[1] = y; p[2] = z; p[3] = kind;
  p[4] = sx; p[5] = sy; p[6] = sz; p[7] = seed & 0xfffff;   // exact as a float
  p[8] = c.r; p[9] = c.g; p[10] = c.b; p[11] = param;
  if (y + sy > maxH) maxH = y + sy;
}
static void light(double x, double y, double z, double rad, Col c, double gain, int type) {
  if (nLight >= MAX_LIGHT) return;
  float *p = lights + LIGHT_F * nLight++;
  p[0] = x; p[1] = y; p[2] = z; p[3] = rad;
  p[4] = c.r * gain; p[5] = c.g * gain; p[6] = c.b * gain; p[7] = type;
}
static void solid(double x0, double z0, double x1, double z1) {
  if (nCol >= MAX_COL) return;
  float *p = cols + 4 * nCol++;
  p[0] = x0; p[1] = z0; p[2] = x1; p[3] = z1;
}

// ---------------------------------------------------------------- the basketweave
static int fmod6(int a) { int m = a % 6; return m < 0 ? m + 6 : m; }

/**
 * Where the run of segment idx begins. Straight avenues are runs of 1, 3 or 5 segments. Runs
 * have odd length, which keeps the jog direction right wherever one run ends and the next begins.
 */
static int runStart(int ch, int line, int idx) {
  int phase = H2(ch, line, 0) % 6;
  int base = idx - fmod6(idx - phase), pos = 0;
  while (pos < 6) {
    double r = R2(ch + 1, line, base + pos);
    int len = 1;
    if (r < 0.40 && pos + 5 <= 6) len = 5;
    else if (r < 0.85 && pos + 3 <= 6) len = 3;
    if (idx < base + pos + len) return base + pos;
    pos += len;
  }
  return idx;
}
static int par(int n) { return (n & 1) ? -1 : 1; }

/** edge_x and edge_z: offsets of the shared boundaries from their grid lines, in whole metres. */
EXPORT(edge_x) int edge_x(int i, int j) {
  int j0 = runStart(80, i, j);
  return (int)roundd(par(i + j0) * D * (0.10 + 0.16 * R2(82, i, j0)));
}
EXPORT(edge_z) int edge_z(int i, int j) {
  int i0 = runStart(84, j, i);
  return (int)roundd(-par(i0 + j) * D * (0.10 + 0.16 * R2(86, j, i0)));
}

typedef struct { double x0, z0, x1, z1; } Rect;
/** The ground of cell (i, j), and below of hub (i, j), both relative to (i*D, j*D). */
static Rect cellRect(int i, int j) {
  return (Rect){edge_x(i, j), edge_z(i, j), D + edge_x(i + 1, j), D + edge_z(i, j + 1)};
}
static Rect hubRect(int i, int j) {
  double a = edge_x(i, j - 1), b = edge_x(i, j), p = edge_z(i - 1, j), q = edge_z(i, j);
  return (Rect){mind(a, b), mind(p, q), maxd(a, b), maxd(p, q)};
}
static double rectOut[4];
EXPORT(rect_ptr) double *rect_ptr(void) { return rectOut; }
EXPORT(district_rect) void district_rect(int t, int i, int j) {
  Rect r = t ? hubRect(i, j) : cellRect(i, j);
  rectOut[0] = r.x0; rectOut[1] = r.z0; rectOut[2] = r.x1; rectOut[3] = r.z1;
}

// ---------------------------------------------------------------- districts into blocks
#define AVE 28.0         // avenue width
#define B 58.0           // typical block edge
#define WALK 4.0         // pavement width
typedef struct { double x0, z0, x1, z1, il, it, ir, ib; } Node;
typedef struct {
  int i, j, t, nAvoid;
  double avoidX[4], avoidZ[4];
  double cx, cz;                       // absolute centre
  double height, neon; int pal; Col lamp;
  Rng rng;
  int church, nLeaf;                   // a parish church stands here: collect the blocks, then choose
  Node leaf[64];
} Dist;

/** How high the city builds at (x, z): 0 lowrise to 1 highrise. */
static double heightAt(double x, double z) { return clampd((fbm(20, x / 1100, z / 1100) - .28) / .42, 0, 1); }

/** How wide a street is, by how many cuts came before it. */
static double cutWidth(int depth) { return depth == 0 ? 16 : depth == 1 ? 12 : 9; }

static double clearOf(const double *l, int n, double s, double lo, double hi) {
  const double g = 26;
  for (int k = 0; k < n; k++) {
    double f = l[k];
    if (absd(s - f) >= g) continue;
    if (f + g <= hi && (s >= f || f - g < lo)) s = f + g;
    else if (f - g >= lo) s = f - g;
  }
  return s;
}

static const Col WHITE = {1, 1, 1};
static void road(int axis, double c, double lo, double hi, double w, double trimLo, double trimHi) {
  if (hi - lo < 1 || nRoad >= MAX_ROAD) return;
  float *p = roads + 5 * nRoad++;
  p[0] = axis; p[1] = c; p[2] = lo; p[3] = hi; p[4] = w;
  // Markings stop short of the junctions; side streets get a crossing at each mouth.
  double a = lo + trimLo, b = hi - trimHi, z = w > 20 ? 0 : 3.5;
  if (b - a < 12) return;
  double hw = w / 2;
  if (z > 0) {
    if (axis == 0) {
      box(a + 1, 0, c - hw + .5, 3, .01, w - 1, K_ZEBRA, 0, WHITE, axis);
      box(b - 4, 0, c - hw + .5, 3, .01, w - 1, K_ZEBRA, 0, WHITE, axis);
    } else {
      box(c - hw + .5, 0, a + 1, w - 1, .01, 3, K_ZEBRA, 0, WHITE, axis);
      box(c - hw + .5, 0, b - 4, w - 1, .01, 3, K_ZEBRA, 0, WHITE, axis);
    }
  }
  a += z + 1.5; b -= z + 1.5;
  if (axis == 0) box(a, 0, c - hw, b - a, .01, w, K_MARK, 0, WHITE, w);
  else box(c - hw, 0, a, w, .01, b - a, K_MARK, 0, WHITE, -w);
}

static void fillBlock(Dist *d, Node n, int idx, int church);

/** Cuts a piece of a district by a street, again and again until the pieces are blocks. */
static void split(Dist *d, Node n, int depth, int *idx) {
  const double maxB = 1.6 * B, minB = 0.40 * B, tmin = 0.30;
  double vw = n.x1 - n.x0 - n.il - n.ir, vh = n.z1 - n.z0 - n.it - n.ib, cw = cutWidth(depth);
  int canV = vw - cw >= 2 * minB, canH = vh - cw >= 2 * minB;
  int stop = (!canV && !canH) || depth > 10;
  if (!stop && vw <= maxB && vh <= maxB) {
    double pr = clampd((maxd(vw, vh) / B - 0.8) / 0.9, 0, 0.95);
    if (rng(&d->rng) > pr) stop = 1;
  }
  if (stop) {
    if (d->church && d->nLeaf < 64) d->leaf[d->nLeaf++] = n;
    else fillBlock(d, n, (*idx)++, 0);
    return;
  }
  int vert = canV;
  if (canV && canH) {
    double a = vw / vh;
    vert = a > 1.25 ? 1 : a < 0.8 ? 0 : rng(&d->rng) < 0.5;
  }
  double span = vert ? vw : vh, u = tmin + rng(&d->rng) * (1 - 2 * tmin);
  double off = minB + (span - cw - 2 * minB) * u + cw / 2;
  double near = vert ? n.x0 + n.il : n.z0 + n.it;
  double s = roundd(near + off);
  s = clearOf(vert ? d->avoidX : d->avoidZ, d->nAvoid, s, near + minB + cw / 2, near + span - minB - cw / 2);
  Node a = n, b = n;
  if (vert) {
    a.x1 = s; a.ir = cw / 2; b.x0 = s; b.il = cw / 2;
    road(1, s, n.z0, n.z1, cw, n.it, n.ib);
  } else {
    a.z1 = s; a.ib = cw / 2; b.z0 = s; b.it = cw / 2;
    road(0, s, n.x0, n.x1, cw, n.il, n.ir);
  }
  split(d, a, depth + 1, idx);
  split(d, b, depth + 1, idx);
}

// ---------------------------------------------------------------- blocks into buildings
static const Col PAL[4][5] = {
  {{1, .08, .45}, {.05, .75, 1}, {.55, .15, 1}, {1, .25, .75}, {.1, .35, 1}},      // magenta and cyan
  {{1, .22, .04}, {1, .55, .08}, {1, .06, .08}, {.1, .8, .9}, {1, .75, .35}},      // ember
  {{.1, 1, .45}, {.05, .8, .75}, {.75, 1, .15}, {.9, .1, .7}, {.2, .6, 1}},        // acid
  {{.15, .4, 1}, {.4, .75, 1}, {.9, .95, 1}, {1, .1, .25}, {.35, .2, 1}},          // ice
};
/** One of the district's neon colours. */
static Col neonCol(Dist *d, Rng *r) { return PAL[d->pal][rngu(r) % 5]; }

/** Signs on one street face of a building. side: 0 west, 1 north, 2 east, 3 south. */
static void faceSigns(Dist *d, Rng *r, Rect q, double h, int side) {
  int alongZ = side == 0 || side == 2;
  double lo = alongZ ? q.z0 : q.x0, hi = alongZ ? q.z1 : q.x1;
  double face = side == 0 ? q.x0 : side == 1 ? q.z0 : side == 2 ? q.x1 : q.z1;
  double dir = side < 2 ? -1 : 1, len = hi - lo;
  #define FBOX(a, y, la, ly, dep, gap, kind, c, prm) do { \
    double _n = dir > 0 ? face + (gap) : face - (gap) - (dep); \
    if (alongZ) box(_n, y, a, dep, ly, la, kind, rngu(r), c, prm); \
    else box(a, y, _n, la, ly, dep, kind, rngu(r), c, prm); } while (0)
  #define FLIGHT(a, y, dist, rad, c, g) do { double _n = face + dir * (dist); \
    if (alongZ) light(_n, y, a, rad, c, g, 1); else light(a, y, _n, rad, c, g, 1); } while (0)

  if (rng(r) < 0.35 + d->neon * 0.6) {            // a tube of light above the shopfronts
    Col c = neonCol(d, r);
    FBOX(lo + .6, 4.5, len - 1.2, .14, .14, .08, K_BEACON, c, 0);
    FLIGHT((lo + hi) / 2, 3.6, 2.5, clampd(len * .8, 12, 22), c, .8);
  }
  double p = lo + 2 + rng(r) * 6;
  while (p < hi - 3) {
    double roll = rng(r);
    if (roll < d->neon * 0.75 && h > 11) {         // vertical blade sign
      Col c = neonCol(d, r);
      double sh = clampd(5 + rng(r) * 14, 5, h - 6.5), y = 5.6 + rng(r) * (h - 6 - sh), dep = 1.4 + rng(r) * 1.1;
      FBOX(p, y, .35, sh, dep, .25, K_SIGN, c, alongZ ? 1 : 0);
      if (y < 14) FLIGHT(p, mind(y, 8), 3, 17, c, 1.0);
      p += 5 + rng(r) * 12;
    } else if (roll < d->neon && h > 14 && p + 7 < hi) {   // billboard flat on the wall
      Col c = neonCol(d, r);
      double w = mind(6 + rng(r) * 9, hi - p - 1), sh = mind(3 + rng(r) * 6, h - 8), y = 6.5 + rng(r) * mind(h - 7 - sh, 22);
      FBOX(p, y, w, sh, .3, .1, K_SIGN, c, alongZ ? 3 : 2);
      if (y < 14) FLIGHT(p + w / 2, y, 4, 22, c, 1.2);
      p += w + 3 + rng(r) * 10;
    } else p += 8 + rng(r) * 12;
  }
}

/** What stands on a flat roof at height y. */
static void roof(Rng *r, Rect q, double y, int tall) {
  double w = q.x1 - q.x0, l = q.z1 - q.z0;
  int n = 1 + rngu(r) % 4;
  for (int k = 0; k < n; k++) {
    double sx = 2 + rng(r) * mind(6, w * .3), sz = 2 + rng(r) * mind(6, l * .3), sy = 1.2 + rng(r) * 3;
    double x = q.x0 + rng(r) * (w - sx), z = q.z0 + rng(r) * (l - sz);
    box(x, y, z, sx, sy, sz, K_DARK, rngu(r), WHITE, 0);
  }
  if (tall || rng(r) < .2) {
    double x = q.x0 + w * (.3 + .4 * rng(r)), z = q.z0 + l * (.3 + .4 * rng(r)), sy = 6 + rng(r) * (tall ? 26 : 8);
    box(x, y, z, .35, sy, .35, K_DARK, 0, WHITE, 0);
    box(x - .2, y + sy, z - .2, .75, .75, .75, K_BEACON, rngu(r), (Col){1, .05, .03}, 1);
  }
}

static Rect shrink(Rect q, double m) { return (Rect){q.x0 + m, q.z0 + m, q.x1 - m, q.z1 - m}; }

/** One building on the lot q. mask is as in lots(). */
static void building(Dist *d, Rng *r, Rect q, int mask) {
  double w = q.x1 - q.x0, l = q.z1 - q.z0, m = mind(w, l);
  double e = rng(r), h = (10 + 26 * rng(r)) * (.7 + d->height) + e * e * e * d->height * d->height * 230;
  h = mind(h, m * 9);
  Col c = neonCol(d, r);
  uint32_t seed = rngu(r);
  double style = rngu(r) % 4;
  if (rng(r) < d->neon * .6) style += 4;                               // neon-trimmed
  if (h < 34 || m < 15 || rng(r) < .25) {
    box(q.x0, 0, q.z0, w, h, l, K_BUILD, seed, c, style);
    roof(r, q, h, h > 90);
    for (int s = 0; s < 4; s++) if (mask >> s & 1) faceSigns(d, r, q, h, s);
    return;
  }
  double ph = 9 + rng(r) * 14, y = ph;
  box(q.x0, 0, q.z0, w, ph, l, K_BUILD, seed, c, style);
  for (int s = 0; s < 4; s++) if (mask >> s & 1) faceSigns(d, r, q, ph, s);
  int tiers = h > 80 ? 1 + rngu(r) % 3 : 1;
  Rect t = shrink(q, m * (.06 + .1 * rng(r)));
  for (int k = 0; k < tiers; k++) {
    double top = k == tiers - 1 ? h : y + (h - y) * (.45 + .25 * rng(r));
    box(t.x0, y, t.z0, t.x1 - t.x0, top - y, t.z1 - t.z0, K_BUILD, seed, c, style);
    y = top;
    if (k < tiers - 1) t = shrink(t, mind(t.x1 - t.x0, t.z1 - t.z0) * (.07 + .09 * rng(r)));
  }
  roof(r, t, y, h > 70);
}

/** Divides q into lots and builds on them. mask: which sides of this lot face the street. */
static void lots(Dist *d, Rng *r, Rect q, int mask, int depth) {
  double w = q.x1 - q.x0, l = q.z1 - q.z0, big = maxd(w, l), target = 26 + 18 * rng(r);
  if (big <= target || big < 26 || depth > 6) {
    if (mind(w, l) < 5) return;
    solid(q.x0, q.z0, q.x1, q.z1);
    building(d, r, q, mask);
    return;
  }
  double gap = rng(r) < .3 ? 2.5 : 0, u = .36 + .28 * rng(r);
  Rect a = q, b = q;
  if (w >= l) { double s = q.x0 + w * u; a.x1 = s - gap / 2; b.x0 = s + gap / 2;
    lots(d, r, a, mask & ~4, depth + 1); lots(d, r, b, mask & ~1, depth + 1); }
  else { double s = q.z0 + l * u; a.z1 = s - gap / 2; b.z0 = s + gap / 2;
    lots(d, r, a, mask & ~8, depth + 1); lots(d, r, b, mask & ~2, depth + 1); }
}

/** Street lamps along one side of a block. */
static void lampRow(Dist *d, Rect q, int side) {
  int alongZ = side == 0 || side == 2;
  double lo = (alongZ ? q.z0 : q.x0) + 7, hi = (alongZ ? q.z1 : q.x1) - 7, len = hi - lo;
  if (len < 4) return;
  int n = (int)(len / 27) + 1;
  double dir = side < 2 ? -1 : 1;
  double kerb = side == 0 ? q.x0 : side == 1 ? q.z0 : side == 2 ? q.x1 : q.z1;
  double pc = kerb - dir * .7, hc = kerb + dir * 1.3;      // pole and lamp head
  for (int k = 0; k < n; k++) {
    double a = lo + len * (k + .5) / n, m = mind(pc, hc), arm = absd(hc - pc);
    if (alongZ) {
      box(pc - .08, 0, a - .08, .16, 7.6, .16, K_POLE, 0, WHITE, 0);
      box(m, 7.5, a - .05, arm, .1, .1, K_POLE, 0, WHITE, 0);
      box(hc - .5, 7.38, a - .16, 1, .12, .32, K_LAMP, 0, d->lamp, 0);
      light(hc, 7.3, a, 26, d->lamp, 1, 0);
      solid(pc - .12, a - .12, pc + .12, a + .12);
    } else {
      box(a - .08, 0, pc - .08, .16, 7.6, .16, K_POLE, 0, WHITE, 0);
      box(a - .05, 7.5, m, .1, .1, arm, K_POLE, 0, WHITE, 0);
      box(a - .16, 7.38, hc - .5, .32, .12, 1, K_LAMP, 0, d->lamp, 0);
      light(a, 7.3, hc, 26, d->lamp, 1, 0);
      solid(a - .12, pc - .12, a + .12, pc + .12);
    }
  }
}

/**
 * Whether block n has a megatower. There is one possible megatower per 900 m square; it belongs
 * to the block whose territory holds it.
 */
static int megaIn(Dist *d, Node n) {
  const double L = 900, ox = (double)d->i * D, oz = (double)d->j * D;
  for (double cz = fl((oz + n.z0) / L); cz * L < oz + n.z1; cz++)
    for (double cx = fl((ox + n.x0) / L); cx * L < ox + n.x1; cx++) {
      int a = (int)(int64_t)cx, b = (int)(int64_t)cz;
      if (R2(60, a, b) > .85) continue;
      double x = (cx + R2(61, a, b)) * L - ox, z = (cz + R2(62, a, b)) * L - oz;
      if (x >= n.x0 && x < n.x1 && z >= n.z0 && z < n.z1) return 1;
    }
  return 0;
}

static void megatower(Dist *d, Rng *r, Rect q) {
  double h = 260 + 190 * rng(r), y = 0; Col c = neonCol(d, r); uint32_t seed = rngu(r);
  solid(q.x0, q.z0, q.x1, q.z1);
  Rect t = q;
  int tiers = 4 + rngu(r) % 3;
  for (int k = 0; k < tiers; k++) {
    double sy = k == 0 ? 20 : (h - 20) / (tiers - 1) * (1.25 - .5 * k / (tiers - 1));
    box(t.x0, y, t.z0, t.x1 - t.x0, sy, t.z1 - t.z0, K_BUILD, seed, c, 6);
    y += sy;
    Rect g = shrink(t, -.25);                      // glowing collar at every setback
    box(g.x0, y - .7, g.z0, g.x1 - g.x0, .5, g.z1 - g.z0, K_BEACON, 0, c, 0);
    if (k < tiers - 1) t = shrink(t, mind(t.x1 - t.x0, t.z1 - t.z0) * (k == 0 ? .14 : .085));
  }
  for (int s = 0; s < 4; s++) faceSigns(d, r, q, 20, s);
  // Giant screens on two faces of the second tier.
  Rect u = shrink(q, mind(q.x1 - q.x0, q.z1 - q.z0) * .14);
  double w = (u.x1 - u.x0) * .6, l = (u.z1 - u.z0) * .6;
  uint32_t ad;
  ad = rngu(r); c = neonCol(d, r); box((u.x0 + u.x1 - w) / 2, 30, u.z1 + .1, w, w * .9, .5, K_SIGN, ad, c, 2);
  ad = rngu(r); c = neonCol(d, r); box((u.x0 + u.x1 - w) / 2, 30, u.z0 - .6, w, w * .9, .5, K_SIGN, ad, c, 2);
  ad = rngu(r); c = neonCol(d, r); box(u.x1 + .1, 30, (u.z0 + u.z1 - l) / 2, .5, l * .9, l, K_SIGN, ad, c, 3);
  ad = rngu(r); c = neonCol(d, r); box(u.x0 - .6, 30, (u.z0 + u.z1 - l) / 2, .5, l * .9, l, K_SIGN, ad, c, 3);
  double x = (t.x0 + t.x1) / 2, z = (t.z0 + t.z1) / 2;
  box(x - .6, y, z - .6, 1.2, 45, 1.2, K_DARK, 0, WHITE, 0);
  box(x - .8, y + 45, z - .8, 1.6, 1.6, 1.6, K_BEACON, rngu(r), (Col){1, .05, .03}, 1);
}

// ---------------------------------------------------------------- parishes and their churches
/**
 * The measurements of a church. A parish is 3 x 3 grid cells with their hubs, so its borders run
 * along avenues. It has exactly one church. The height field decides how big: a village church,
 * a town church or a cathedral.
 */
typedef struct { double len, wid, nave, aisle, arm, wall; int rank; } Plan;
/** The church for a place with heightAt() h. */
static Plan planChurch(double h) {
  Plan p; p.rank = h > .66 ? 2 : h > .33 ? 1 : 0;
  p.len = 24 + 58 * h; p.nave = 8 + 7 * h; p.wall = 6.5 + 15 * h;
  p.aisle = p.rank == 2 ? 5.5 : 0;                     // side aisles
  p.arm = p.rank ? p.aisle + 3 + 3 * h : 0;            // how far the transept reaches past the nave
  p.wid = p.nave + 2 * maxd(p.aisle, p.arm);
  return p;
}
/** How much of its intended size the church keeps on this ground, 1 = all of it. */
static double churchFit(Plan p, double w, double l) {
  return mind(1, mind((maxd(w, l) - 2 * WALK - 2) / p.len, (mind(w, l) - 2 * WALK - 2) / p.wid));
}
static int div3(int a) { return a >= 0 ? a / 3 : -((2 - a) / 3); }

/** Where the church of parish (a, b) stands: cell (t = 0) or hub (t = 1) number (i, j). */
typedef struct { int t, i, j; } Site;
static Site churchSite(int a, int b) {
  static Site last; static int la, lb, have; static uint32_t ls;
  if (have && la == a && lb == b && ls == S) return last;
  int k = H2(70, a, b) % 9;
  Site s = {0, 3 * a + k % 3, 3 * b + k / 3};
  double best = .8;                                    // a hub has to suit the church to get it
  if (R2(71, a, b) < .65) for (k = 0; k < 9; k++) {
    int i = 3 * a + k % 3, j = 3 * b + k / 3; Rect q = hubRect(i, j);
    double w = q.x1 - q.x0 - AVE, l = q.z1 - q.z0 - AVE;
    if (w < 20 || l < 20) continue;
    double f = churchFit(planChurch(heightAt((double)i * D + (q.x0 + q.x1) / 2, (double)j * D + (q.z0 + q.z1) / 2)), w, l);
    if (f > best) { best = f; s = (Site){1, i, j}; }
  }
  last = s; la = a; lb = b; ls = S; have = 1;
  return s;
}
static int siteOut[3];
EXPORT(site_ptr) int *site_ptr(void) { return siteOut; }
EXPORT(church_site) void church_site(int a, int b) { Site s = churchSite(a, b); siteOut[0] = s.t; siteOut[1] = s.i; siteOut[2] = s.j; }

/**
 * Church coordinates: u runs from the front door (0) to the altar, v across, 0 in the middle.
 * k shrinks it to fit the ground; height gives way less (kv), so a tight site makes a slender church.
 */
typedef struct { double x, z, k, kv; int alongZ, flip; } Frame;
static Rect place(Frame f, double u0, double u1, double v0, double v1) {
  if (f.flip) { double t = u0; u0 = -u1; u1 = -t; }
  u0 *= f.k; u1 *= f.k; v0 *= f.k; v1 *= f.k;
  return f.alongZ ? (Rect){f.x + v0, f.z + u0, f.x + v1, f.z + u1} : (Rect){f.x + u0, f.z + v0, f.x + u1, f.z + v1};
}
static void part(Frame f, double u0, double u1, double v0, double v1, double y, double h, int kind, uint32_t seed, Col c, double param) {
  Rect q = place(f, u0, u1, v0, v1);
  box(q.x0, y * f.kv, q.z0, q.x1 - q.x0, h * f.kv, q.z1 - q.z0, kind, seed, c, param);
}
static void cross(Frame f, double u, double v, double y, double s) {
  const Col c = {1, .80, .52};
  part(f, u - .07 * s, u + .07 * s, v - .07 * s, v + .07 * s, y, s, K_BEACON, 0, c, 0);
  part(f, u - .07 * s, u + .07 * s, v - .33 * s, v + .33 * s, y + .58 * s, .14 * s, K_BEACON, 0, c, 0);
}
/** Builds the church on q. rank: 0 village church, 1 town church, 2 cathedral. */
static void church(Dist *d, Rng *r, Rect q, int rank) {
  // The stones are repeated in BOX_FS.
  static const Col STONE[4] = {{.33, .30, .25}, {.27, .13, .09}, {.35, .28, .18}, {.31, .32, .33}};   // limestone, brick, ochre plaster, pale
  static const Col ROOF[3] = {{.045, .048, .058}, {.13, .055, .035}, {.07, .15, .12}};                // slate, tile, green copper
  double w = q.x1 - q.x0, l = q.z1 - q.z0, tr = rng(r); Plan p = planChurch(d->height);
  uint32_t si = rank == 2 ? 3 * (tr < .4) : rngu(r) % 4;   // roofs carry it as their seed, for the gable ends
  Col st = STONE[si], rf = ROOF[rank == 2 ? 2 * (tr < .5) : rngu(r) % 3], sp = ROOF[rng(r) < .5 ? 2 : 0];
  uint32_t seed = rngu(r);
  double fit = churchFit(p, w, l);
  Frame f = {(q.x0 + q.x1) / 2, (q.z0 + q.z1) / 2, fit, __builtin_sqrt(fit), l > w, 0};
  // Altar to the east where the ground allows it, otherwise to either end.
  if (f.alongZ) f.flip = rng(r) < .5;
  double half = p.len * f.k / 2, dir = f.flip ? -1 : 1;
  if (f.alongZ) f.z -= dir * half; else f.x -= dir * half;
  int front = 4 + (f.alongZ ? (f.flip ? 3 : 1) : 0), ridge = f.alongZ, across = !f.alongZ;
  double n = p.nave / 2, L = p.len, H = p.wall, rise = p.nave * .72, tw = rank == 2 ? 8 : 4.6 + 3 * d->height;
  double u0 = rank == 2 ? 1.2 : tw * .6, choir = L * .84;

  part(f, u0, choir, -n, n, 0, H, K_STONE, seed, st, 1);
  part(f, u0 - .3, choir + .3, -n - .5, n + .5, H, rise, K_ROOF, si, rf, ridge);
  part(f, choir - .5, L, -n * .72, n * .72, 0, H * .86, K_STONE, seed + 1, st, 1);
  part(f, choir - .5, L + .3, -n * .72 - .4, n * .72 + .4, H * .86, rise * .75, K_ROOF, si, rf, ridge);
  Rect hull = place(f, 0, L, -n, n); solid(hull.x0, hull.z0, hull.x1, hull.z1);
  if (p.arm > 0) {                                     // transept: the arms of the cross
    double a = n + p.arm, c = L * .64, hw = n * .8;
    part(f, c - hw, c + hw, -a, a, 0, H * .97, K_STONE, seed + 2, st, 1);
    part(f, c - hw - .5, c + hw + .5, -a - .3, a + .3, H * .97, rise * .85, K_ROOF, si, rf, across);
    hull = place(f, c - hw, c + hw, -a, a); solid(hull.x0, hull.z0, hull.x1, hull.z1);
  }
  if (rank == 2) {
    double o = n + p.aisle, ah = H * .5, th = H * 2.1 + 9, sh = 27 + 12 * rng(r), c = L * .64;
    part(f, tw - 1, choir - 1, -o, o, 0, ah, K_STONE, seed + 3, st, 1);
    hull = place(f, 0, choir, -o, o); solid(hull.x0, hull.z0, hull.x1, hull.z1);
    part(f, .5, 1.5, -n, n, 0, H + 1, K_STONE, seed + 4, st, front);
    for (int s = -1; s <= 1; s += 2) {
      double v = s * (o - tw / 2 + .8);                // twin towers
      part(f, 0, tw, v - tw / 2, v + tw / 2, 0, th * .62, K_STONE, seed + 5, st, 1);
      part(f, .35, tw - .35, v - tw / 2 + .35, v + tw / 2 - .35, th * .62, th * .38, K_STONE, seed + 6, st, 3);
      part(f, .1, tw - .1, v - tw / 2 + .1, v + tw / 2 - .1, th, sh, K_ROOF, si, sp, 2);
      cross(f, tw / 2, v, th + sh - .6, 3);
      for (double u = tw + 3; u < choir - 2; u += 6.5) {   // buttresses
        if (absd(u - c) < n * .8 + 1) continue;
        double e = s * o; part(f, u - .5, u + .5, mind(e, e + s * 1.3), maxd(e, e + s * 1.3), 0, ah * .9, K_STONE, 0, st, 0);
      }
    }
    part(f, c - 1.1, c + 1.1, -1.1, 1.1, H + rise - 1.5, 4, K_STONE, 0, st, 0);
    part(f, c - 1.3, c + 1.3, -1.3, 1.3, H + rise + 2.5, 15, K_ROOF, si, sp, 2);
    cross(f, c, 0, H + rise + 17, 2);
  } else {
    double th = H + rise + 4 + 14 * d->height, sh = rank ? 13 + 8 * rng(r) : 6 + 5 * rng(r), bel = 5 + 4 * d->height;
    part(f, 0, tw, -tw / 2, tw / 2, 0, th - bel, K_STONE, seed + 5, st, front);
    part(f, .2, tw - .2, -tw / 2 + .2, tw / 2 - .2, th - bel, bel, K_STONE, seed + 6, st, 3);
    part(f, -.3, tw + .3, -tw / 2 - .3, tw / 2 + .3, th, sh, K_ROOF, si, sp, 2);
    cross(f, tw / 2, 0, th + sh - .4, 1.8);
  }
  // Floodlights by the door and along both sides.
  const Col warm = {1, .76, .50}; double o = p.wid / 2 + 2.5;
  double at[4][2] = {{-4, -n}, {-4, n}, {L * .4, -o}, {L * .4, o}};
  for (int k = 0; k < 4; k++) { Rect g = place(f, at[k][0], at[k][0], at[k][1], at[k][1]); light(g.x0, 2.2, g.z0, rank == 2 ? 30 : 22, warm, .9, 1); }
}

/** Decides what block number idx of the district becomes, and builds it. */
static void fillBlock(Dist *d, Node n, int idx, int isChurch) {
  if (nBlock >= MAX_BLOCK) return;
  Rng r = {H3(11, d->i, d->j, idx * 2 + d->t), 0};
  Rect q = {n.x0 + n.il, n.z0 + n.it, n.x1 - n.ir, n.z1 - n.ib};
  double w = q.x1 - q.x0, l = q.z1 - q.z0;
  int kind = B_BUILT;
  double roll = rng(&r);
  int rank = planChurch(d->height).rank;
  if (isChurch) kind = B_CHURCH;
  else if (megaIn(d, n) && mind(w, l) > 34) kind = B_MEGA;
  else if (d->t == 1 && maxd(w, l) < 52) kind = B_PLAZA;
  else if (roll < .07) kind = B_PARK;

  float *p = blocks + 5 * nBlock++;
  p[0] = q.x0; p[1] = q.z0; p[2] = q.x1; p[3] = q.z1; p[4] = kind;
  box(q.x0, 0, q.z0, w, .14, l, K_SLAB, rngu(&r), WHITE, kind == B_CHURCH && rank < 2 ? B_PARK : kind);   // grass round smaller churches
  for (int s = 0; s < 4; s++) lampRow(d, q, s);
  int own0 = nCol;

  if (kind == B_BUILT) lots(d, &r, shrink(q, WALK), 15, 0);
  else if (kind == B_MEGA) megatower(d, &r, shrink(q, WALK + 1));
  else if (kind == B_CHURCH) church(d, &r, q, rank);
  else if (kind == B_PLAZA) {                       // a hologram on a plinth
    double x = (q.x0 + q.x1) / 2, z = (q.z0 + q.z1) / 2, hw = clampd(mind(w, l) * .16, 2, 5), h = 12 + rng(&r) * 16;
    Col c = neonCol(d, &r);
    box(x - hw - 1, .14, z - hw - 1, 2 * hw + 2, .9, 2 * hw + 2, K_DARK, 0, WHITE, 0);
    box(x - hw - 1.1, .9, z - hw - 1.1, 2 * hw + 2.2, .12, 2 * hw + 2.2, K_BEACON, 0, c, 0);
    box(x - hw, 1.1, z - hw, 2 * hw, h, 2 * hw, K_HOLO, rngu(&r), c, 0);
    solid(x - hw - 1, z - hw - 1, x + hw + 1, z + hw + 1);
    light(x, 7, z, 42, c, 2.2, 1);
  }
  if (kind == B_PARK || (kind == B_CHURCH && rank < 2)) {
    int nt = (int)(w * l / 90);
    for (int k = 0; k < nt; k++) {
      double x = q.x0 + 5 + rng(&r) * (w - 10), z = q.z0 + 5 + rng(&r) * (l - 10), s = 1.6 + rng(&r) * 2, h = 3 + rng(&r) * 5;
      int hit = 0;                                     // keep the churchyard's trees off the church
      for (int c = own0; kind == B_CHURCH && c < nCol; c++) { float *o = cols + 4 * c; hit |= x > o[0] - 3 && x < o[2] + 3 && z > o[1] - 3 && z < o[3] + 3; }
      if (hit) continue;
      box(x - .15, 0, z - .15, .3, h, .3, K_DARK, 0, WHITE, 0);
      box(x - s / 2, h * .55, z - s / 2, s, h * .8, s, K_TREE, rngu(&r), WHITE, 0);
      solid(x - .2, z - .2, x + .2, z + .2);
    }
  }
}

/** Builds cell (t = 0) or hub (t = 1) number (i, j). */
static void district(int t, int i, int j) {
  Rect q = t ? hubRect(i, j) : cellRect(i, j);
  if (q.x1 - q.x0 < 1 || q.z1 - q.z0 < 1) return;   // inside a run there is no hub
  Dist d = {.i = i, .j = j, .t = t};
  d.rng = (Rng){H3(10, i, j, t), 0};
  d.cx = (double)i * D + (q.x0 + q.x1) / 2; d.cz = (double)j * D + (q.z0 + q.z1) / 2;
  d.height = heightAt(d.cx, d.cz);
  Site site = churchSite(div3(i), div3(j));
  d.church = site.t == t && site.i == i && site.j == j;
  d.neon = clampd((fbm(30, d.cx / 700, d.cz / 700) - .22) / .45, .12, 1);
  d.pal = (int)clampd((fbm(40, d.cx / 1300, d.cz / 1300) - .2) / .6 * 4, 0, 3);
  // Sodium in the poorer quarters, cold white downtown.
  d.lamp = d.height > .5 ? (Col){.62, .80, 1.0} : (Col){1.0, .55, .20};
  if (!t) {
    d.nAvoid = 4;
    d.avoidX[0] = edge_x(i, j - 1);     d.avoidX[1] = D + edge_x(i + 1, j - 1);
    d.avoidX[2] = edge_x(i, j + 1);     d.avoidX[3] = D + edge_x(i + 1, j + 1);
    d.avoidZ[0] = edge_z(i - 1, j);     d.avoidZ[1] = D + edge_z(i - 1, j + 1);
    d.avoidZ[2] = edge_z(i + 1, j);     d.avoidZ[3] = D + edge_z(i + 1, j + 1);
  }
  int idx = 0;
  double h = AVE / 2;
  Node all = {q.x0, q.z0, q.x1, q.z1, h, h, h, h};
  if (d.church && t) { fillBlock(&d, all, 0, 1); return; }   // the hub becomes an island for the church
  split(&d, all, 0, &idx);
  if (!d.church) return;
  // The block that keeps the church biggest; among equals, the smallest.
  int pick = 0; double best = -1; Plan p = planChurch(d.height);
  for (int k = 0; k < d.nLeaf; k++) {
    Node n = d.leaf[k]; double w = n.x1 - n.x0 - n.il - n.ir, l = n.z1 - n.z0 - n.it - n.ib;
    double v = churchFit(p, w, l) - w * l * 1e-7 - (megaIn(&d, n) ? 2 : 0);
    if (k == 0 || v > best) { best = v; pick = k; }
  }
  for (int k = 0; k < d.nLeaf; k++) fillBlock(&d, d.leaf[k], idx++, k == pick);
}

/**
 * Chunk (i, j): cell (i, j), the hub at its top-left corner, and the avenue segments on
 * its left and top sides.
 */
EXPORT(gen_chunk) void gen_chunk(int i, int j) {
  nInst = nLight = nRoad = nBlock = nCol = 0; maxH = 0;
  double h = AVE / 2;
  double z0 = mind(edge_z(i - 1, j), edge_z(i, j)), z1 = D + maxd(edge_z(i - 1, j + 1), edge_z(i, j + 1));
  double x0 = mind(edge_x(i, j - 1), edge_x(i, j)), x1 = D + maxd(edge_x(i + 1, j - 1), edge_x(i + 1, j));
  // Trim the markings past every avenue that crosses or joins near the ends.
  double tz0 = absd(edge_z(i - 1, j) - edge_z(i, j)), tz1 = absd(edge_z(i - 1, j + 1) - edge_z(i, j + 1));
  double tx0 = absd(edge_x(i, j - 1) - edge_x(i, j)), tx1 = absd(edge_x(i + 1, j - 1) - edge_x(i + 1, j));
  road(1, edge_x(i, j), z0, z1, AVE, tz0 + h, tz1 + h);
  road(0, edge_z(i, j), x0, x1, AVE, tx0 + h, tx1 + h);
  district(0, i, j);
  district(1, i, j);
}
