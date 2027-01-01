/**
 * @file
 * Driving simulation: the player's car, collisions and traffic. The world is flat, so
 * bodies move in x, z and heading; roll, pitch and heave are springs for show.
 * Forward is (cos h, sin h) in (x, z); right is (-sin h, cos h); +h turns right.
 */
#include "base.h"
#include "maths.h"

void gen_chunk(int i, int j);
float *road_ptr(void); int road_count(void);
float *block_ptr(void); int block_count(void);
float *col_ptr(void); int col_count(void);
float *light_ptr(void); int light_count(void);
void grid_add(const float *l, int n, double cx, double cz);

// ---------------------------------------------------------------- nearby world, absolute
typedef struct { double x0, z0, x1, z1; } Box;
typedef struct { int axis; double c, lo, hi, w; } Road;
#define MAX_C 12000
#define MAX_B 1200
#define MAX_R 6000
/** Two sets, so that the car and traffic keep the old streets until all the new ones are in. */
typedef struct { Box cols[MAX_C], blocks[MAX_B]; Road roads[MAX_R]; int nCols, nBlocks, nRoads; } Streets;
static Streets sets[2], *live = &sets[0], *fill = &sets[0];

EXPORT(sim_clear) void sim_clear(void) { fill = live; fill->nCols = fill->nBlocks = fill->nRoads = 0; }
void sim_begin(void) { fill = live == sets ? sets + 1 : sets; fill->nCols = fill->nBlocks = fill->nRoads = 0; }
void sim_commit(void) { live = fill; }
// Roads are needed wherever traffic drives; colliders only near the player.
EXPORT(sim_add_chunk) void sim_add_chunk(int i, int j, int near) {
  gen_chunk(i, j);
  double ox = (double)i * D, oz = (double)j * D;
  grid_add(light_ptr(), light_count(), ox, oz);
  float *p = road_ptr();
  for (int k = road_count(); k-- && fill->nRoads < MAX_R; p += 5) {
    double a = p[0] == 0 ? ox : oz, c = p[0] == 0 ? oz : ox;
    fill->roads[fill->nRoads++] = (Road){(int)p[0], p[1] + c, p[2] + a, p[3] + a, p[4]};
  }
  if (!near) return;
  p = col_ptr();
  for (int k = col_count(); k-- && fill->nCols < MAX_C; p += 4)
    fill->cols[fill->nCols++] = (Box){p[0] + ox, p[1] + oz, p[2] + ox, p[3] + oz};
  p = block_ptr();
  for (int k = block_count(); k-- && fill->nBlocks < MAX_B; p += 5)
    fill->blocks[fill->nBlocks++] = (Box){p[0] + ox, p[1] + oz, p[2] + ox, p[3] + oz};
}

// ---------------------------------------------------------------- puddles
/** The same noise as in puddle() in the ground shader. It repeats every 512 m. */
static double pn(double x, double z, double s, uint32_t mask, uint32_t seed) {
  x /= s; z /= s;
  double fx = fl(x), fz = fl(z), u = x - fx, v = z - fz;
  uint32_t a = (uint32_t)(int64_t)fx, b = (uint32_t)(int64_t)fz;
  u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
  #define P(i, j) u01(sq((a + i) & mask, sq((b + j) & mask, seed)))
  return lerpd(lerpd(P(0, 0), P(1, 0), u), lerpd(P(0, 1), P(1, 1), u), v);
}
EXPORT(puddle) double puddle(double x, double z) {
  double n = .6 * pn(x, z, 16, 31, 501) + .3 * pn(x, z, 4, 127, 502) + .1 * pn(x, z, 1, 511, 503);
  double t = clampd((n - .5) / .12, 0, 1);
  return t * t * (3 - 2 * t);
}

// ---------------------------------------------------------------- bodies and collision
/** Anything that moves: position, heading, speed, turning speed w, half length and half width. */
typedef struct { double x, z, h, vx, vz, w, hl, hw; } Body;

/**
 * Overlap depth of body a and an oriented box at (bx, bz), or 0.
 * @param bh,bl,bw the box's heading, half length and half width
 * @param nx,nz out: the normal, pointing towards a
 * @param px,pz out: the point of contact
 */
static double overlap(const Body *a, double bx, double bz, double bh, double bl, double bw,
                      double *nx, double *nz, double *px, double *pz) {
  double ca = cos_(a->h), sa = sin_(a->h), cb = cos_(bh), sb = sin_(bh);
  double ax[4][2] = {{ca, sa}, {-sa, ca}, {cb, sb}, {-sb, cb}};
  double dx = a->x - bx, dz = a->z - bz, best = 1e9;
  for (int k = 0; k < 4; k++) {
    double x = ax[k][0], z = ax[k][1], dist = dx * x + dz * z;
    double ra = a->hl * absd(x * ca + z * sa) + a->hw * absd(-x * sa + z * ca);
    double rb = bl * absd(x * cb + z * sb) + bw * absd(-x * sb + z * cb);
    double pen = ra + rb - absd(dist);
    if (pen <= 0) return 0;
    if (pen < best) { best = pen; double s = dist < 0 ? -1 : 1; *nx = x * s; *nz = z * s; }
  }
  // Contact point: the average of the corners that lie inside the other shape.
  double sx = 0, sz = 0; int n = 0;
  for (int k = 0; k < 4; k++) {
    double l = (k & 1) ? 1 : -1, m = (k & 2) ? 1 : -1;
    double x = a->x + ca * l * a->hl - sa * m * a->hw, z = a->z + sa * l * a->hl + ca * m * a->hw;
    double u = (x - bx) * cb + (z - bz) * sb, v = -(x - bx) * sb + (z - bz) * cb;
    if (absd(u) <= bl + .02 && absd(v) <= bw + .02) { sx += x; sz += z; n++; }
    x = bx + cb * l * bl - sb * m * bw; z = bz + sb * l * bl + cb * m * bw;
    u = (x - a->x) * ca + (z - a->z) * sa; v = -(x - a->x) * sa + (z - a->z) * ca;
    if (absd(u) <= a->hl + .02 && absd(v) <= a->hw + .02) { sx += x; sz += z; n++; }
  }
  if (n) { *px = sx / n; *pz = sz / n; } else { *px = a->x; *pz = a->z; }
  return best;
}

/** Moment of inertia / mass, m^2. */
#define INERTIA 1.7
/** Collision response between a and an optional movable b. Returns the closing speed. */
static double bounce(Body *a, Body *b, double nx, double nz, double px, double pz) {
  double rx = px - a->x, rz = pz - a->z, qx = 0, qz = 0;
  double vx = a->vx - a->w * rz, vz = a->vz + a->w * rx;
  double ca = rx * nz - rz * nx, inv = 1 + ca * ca / INERTIA;
  if (b) {
    qx = px - b->x; qz = pz - b->z;
    vx -= b->vx - b->w * qz; vz -= b->vz + b->w * qx;
    double cb = qx * nz - qz * nx;
    inv += 1 + cb * cb / INERTIA;
  }
  double vn = vx * nx + vz * nz;
  if (vn >= 0) return 0;
  double j = -(vn < -3 ? 1.25 : 1) * vn / inv;
  double tx = -nz, tz = nx, vt = vx * tx + vz * tz, f = clampd(-vt * .5, -.25 * j, .25 * j);   // scrape
  double ix = nx * j + tx * f, iz = nz * j + tz * f;
  a->vx += ix; a->vz += iz; a->w += (rx * iz - rz * ix) / INERTIA;
  if (b) { b->vx -= ix; b->vz -= iz; b->w -= (qx * iz - qz * ix) / INERTIA; }
  return -vn;
}

/** Pushes a out of every building it touches. Returns the hardest closing speed, 0 for none. */
static double hitWorld(Body *a) {
  double hit = 0, r = a->hl + a->hw;
  for (int k = 0; k < live->nCols; k++) {
    Box *c = &live->cols[k];
    if (a->x + r < c->x0 || a->x - r > c->x1 || a->z + r < c->z0 || a->z - r > c->z1) continue;
    double nx, nz, px, pz;
    double pen = overlap(a, (c->x0 + c->x1) / 2, (c->z0 + c->z1) / 2, 0,
                         (c->x1 - c->x0) / 2, (c->z1 - c->z0) / 2, &nx, &nz, &px, &pz);
    if (pen <= 0) continue;
    a->x += nx * pen; a->z += nz * pen;
    hit = maxd(hit, bounce(a, 0, nx, nz, px, pz));
  }
  return hit;
}

// ---------------------------------------------------------------- traffic
#define MAX_T 160
#define T_OUT 9          // x z h | speed brake kind(0 none, 1 car, 2 van) | id knocked indicator
/** A car in traffic. It follows lanes, until the player knocks it out of them. */
typedef struct {
  Body b;
  Road r;                           /**< the road it is on */
  int dir;                          /**< 1 towards the road's hi end, -1 towards lo */
  int on, knocked, turning;
  double s, off, v;                 /**< position along the road, lane offset from its centre, speed */
  double brake, stuck;              /**< stuck: seconds without moving */
  double ghost;                     /**< seconds left of ignoring others, to break gridlock */
  Road nr;                          /**< the road it takes next */
  int ndir, next;                   /**< next: 0 nothing, 1 a turn, 2 straight on */
  double noff, turnAt;              /**< turnAt: where along the current road to change over */
  double p[6], t, len;              /**< a turn: 3 points of a curve, progress 0 to 1, length */
  uint32_t id;
} Agent;
static Agent ag[MAX_T];
static double tout[MAX_T * T_OUT];
static int nWant;
static uint32_t spawnN;
static Rng tr = {77, 0};
EXPORT(traffic_ptr) double *traffic_ptr(void) { return tout; }
EXPORT(traffic_want) void traffic_want(int n) { nWant = imin(n, MAX_T); }

/** How far a lane is from the centre of a road of width w. Avenues have two; h picks one. */
static double laneOff(double w, uint32_t h) { return w > 20 ? (h & 1 ? 4.2 : 9.4) : w / 4; }
/** Where the lane runs on the cross axis. Nocturnia drives on the right. */
static double laneC(const Road *r, int dir, double off) { return r->c + (r->axis == 0 ? 1 : -1) * dir * off; }
/** The usual speed on a road, in m/s. */
static double limitV(const Road *r) { return r->w > 20 ? 17 : r->w > 11 ? 11 : 7; }
/** Where the road ends in the direction of travel. */
static double endOf(const Agent *a) { return a->dir > 0 ? a->r.hi : a->r.lo; }
/** Whether the next turn is a right turn, as from +x to +z. */
static int isRight(const Agent *a) { return (a->r.axis == 0) == (a->dir == a->ndir); }

/** Picks one of the junctions ahead at random. */
static void plan(Agent *a) {
  a->next = 0;
  double n = 0;
  for (int k = 0; k < live->nRoads; k++) {
    Road *q = &live->roads[k];
    if (q->axis == a->r.axis) {                       // the same avenue, continued
      if (absd(q->c - a->r.c) > .5 || q->w != a->r.w) continue;
      double end = endOf(a), start = a->dir > 0 ? q->lo : q->hi;
      if (absd(end - start) > 130 || (a->dir > 0 ? q->hi <= a->r.hi : q->lo >= a->r.lo)) continue;
      if (a->dir > 0 ? start > end + 1 : start < end - 1) continue;
      n += 2;
      if (rng(&tr) * n < 2) { a->nr = *q; a->ndir = a->dir; a->noff = a->off; a->turnAt = end; a->next = 2; }
      continue;
    }
    if ((q->c - a->s) * a->dir < 25 || q->c < a->r.lo - 1 || q->c > a->r.hi + 1) continue;
    if (a->r.c < q->lo - 1 || a->r.c > q->hi + 1) continue;
    for (int dir = -1; dir <= 1; dir += 2) {
      if ((dir > 0 ? q->hi - a->r.c : a->r.c - q->lo) < 40) continue;
      if (rng(&tr) * ++n < 1) {
        a->nr = *q; a->ndir = dir; a->noff = laneOff(q->w, rngu(&tr));
        a->turnAt = laneC(q, dir, a->noff); a->next = 1;
      }
    }
  }
}

/** Puts the body where its lane position says. */
static void place(Agent *a) {
  double c = laneC(&a->r, a->dir, a->off);
  if (a->r.axis == 0) { a->b.x = a->s; a->b.z = c; a->b.h = a->dir > 0 ? 0 : PI; }
  else { a->b.z = a->s; a->b.x = c; a->b.h = a->dir > 0 ? PI / 2 : -PI / 2; }
}

/** Starts a on a random road, minR to maxR metres from the player. May find no room; try again later. */
static void spawn(Agent *a, const Body *me, double minR, double maxR) {
  a->on = 0;
  if (!live->nRoads) return;
  for (int tries = 0; tries < 12; tries++) {
    Road *r = &live->roads[rngu(&tr) % live->nRoads];
    if (r->hi - r->lo < 60 || (r->w < 10 && rng(&tr) < .7)) continue;
    *a = (Agent){0};
    a->r = *r; a->dir = rng(&tr) < .5 ? 1 : -1;
    a->off = laneOff(r->w, rngu(&tr));
    a->s = r->lo + 18 + rng(&tr) * (r->hi - r->lo - 36);
    a->id = sq(++spawnN, 4242);
    int van = a->id % 5 == 0;
    a->b.hl = van ? 2.7 : 2.25; a->b.hw = van ? 1.02 : .95;
    place(a);
    double dx = a->b.x - me->x, dz = a->b.z - me->z, d2 = dx * dx + dz * dz;
    if (d2 < minR * minR || d2 > maxR * maxR) continue;
    int clear = 1;
    for (int k = 0; k < MAX_T && clear; k++) if (ag[k].on && &ag[k] != a) {
      double ex = ag[k].b.x - a->b.x, ez = ag[k].b.z - a->b.z;
      if (ex * ex + ez * ez < 144) clear = 0;
    }
    if (!clear) continue;
    a->on = 1; a->v = limitV(r) * .8;
    plan(a);
    return;
  }
}

/** A car that the player has hit slides to a stop. */
static void slideStep(Agent *a, double dt) {
  Body *b = &a->b;
  double v = sqrt_(b->vx * b->vx + b->vz * b->vz), k = v > 0 ? maxd(0, v - 6 * dt) / v : 0;
  b->vx *= k; b->vz *= k; b->w *= 1 - 2 * dt;
  b->x += b->vx * dt; b->z += b->vz * dt; b->h += b->w * dt;
  if (v > .1) hitWorld(b);
  a->v = 0; a->brake = 1;
}

/** Drives a, which is number self in ag, for dt seconds. */
static void agentStep(Agent *a, int self, const Body *me, double dt) {
  if (a->knocked) { slideStep(a, dt); return; }
  double c = cos_(a->b.h), s = sin_(a->b.h);
  double want = limitV(&a->r) * (.85 + .3 * u01(a->id));
  if (a->turning) want = 6;
  else if (a->next == 1) want = mind(want, sqrt_(36 + 7 * maxd(0, absd(a->turnAt - a->s) - 9)));
  else if (!a->next) want = mind(want, sqrt_(maxd(0, 6 * (absd(endOf(a) - a->s) - 22))));
  // Keep clear of whoever is ahead.
  a->ghost -= dt;
  if (a->ghost <= 0) for (int k = -1; k < MAX_T; k++) {
    if (k == self || (k >= 0 && !ag[k].on)) continue;
    const Body *o = k < 0 ? me : &ag[k].b;
    double dx = o->x - a->b.x, dz = o->z - a->b.z, f = dx * c + dz * s, l = absd(-dx * s + dz * c);
    if (f < 0 || f > a->v * 1.6 + 12 || l > 2.3) continue;
    want = mind(want, maxd(0, (f - o->hl - a->b.hl - 2.5) * .9));
  }
  double acc = clampd((want - a->v) * 2.5, -8, 2.6);
  a->brake = acc < -.6 || (a->v < .3 && want < .3);
  a->v = maxd(0, a->v + acc * dt);
  a->stuck = a->v < .3 ? a->stuck + dt : 0;
  if (a->stuck > 5 + 4 * u01(a->id)) { a->stuck = 0; a->ghost = 2.5; }   // breaks gridlock

  if (a->turning) {
    a->t += a->v * dt / a->len;
    double t = mind(a->t, 1), u = 1 - t, *p = a->p;
    a->b.x = u * u * p[0] + 2 * u * t * p[2] + t * t * p[4];
    a->b.z = u * u * p[1] + 2 * u * t * p[3] + t * t * p[5];
    a->b.h = atan2_(u * (p[3] - p[1]) + t * (p[5] - p[3]), u * (p[2] - p[0]) + t * (p[4] - p[2]));
    if (a->t >= 1) {
      a->turning = 0; a->r = a->nr; a->dir = a->ndir; a->off = a->noff;
      a->s = a->r.axis == 0 ? p[4] : p[5];
      plan(a);
    }
  } else {
    a->s += a->dir * a->v * dt;
    place(a);
    double left = (a->turnAt - a->s) * a->dir, r = isRight(a) ? 6.5 : 9;
    if (a->next == 2 && left <= 0) { a->r = a->nr; plan(a); }
    else if (a->next == 1 && left <= r) {
      double nc = a->turnAt, lc = laneC(&a->r, a->dir, a->off), e = lc + a->ndir * r, *p = a->p;
      p[0] = a->b.x; p[1] = a->b.z;
      if (a->r.axis == 0) { p[2] = nc; p[3] = lc; p[4] = nc; p[5] = e; }
      else { p[2] = lc; p[3] = nc; p[4] = e; p[5] = nc; }
      a->turning = 1; a->t = 0; a->len = r * 1.62;
    }
  }
  a->b.vx = cos_(a->b.h) * a->v; a->b.vz = sin_(a->b.h) * a->v; a->b.w = 0;
}

// ---------------------------------------------------------------- the player's car
static Body me = {.hl = 2.25, .hw = .98};
static double steer, roll, pitch, heave, vRoll, vPitch, vHeave, spin, slip, wet, impact, accF, accR, acc0;
#define C_OUT 20         // see the end of sim_step
static double carOut[C_OUT];
EXPORT(car_ptr) double *car_ptr(void) { return carOut; }

/** How high the ground is at (x, z): pavements are a little above the road. */
static double kerbAt(double x, double z) {
  const Box *b = live->blocks;
  for (int k = live->nBlocks; k--; b++) if (x > b->x0 && x < b->x1 && z > b->z0 && z < b->z1) return .14;
  return 0;
}

/**
 * Magic-formula tyre: sideways force as a share of the available grip. The first number sets
 * how much is lost in a full slide: 1.3 keeps 89%, a realistic 1.55 only 65%.
 */
static double tyre(double slipAngle) { return sin_(1.3 * atan2_(11 * slipAngle, 1)); }

/** Moves the player's car. A bicycle model, with all forces per unit of mass. */
static void carStep(double dt, double gas, double brake, double st, double hand) {
  const double G = 9.81, La = 1.32, Lb = 1.38, LL = La + Lb;
  double c = cos_(me.h), s = sin_(me.h);
  double vf = me.vx * c + me.vz * s, vr = -me.vx * s + me.vz * c, sp = absd(vf);

  // Steering narrows with speed; a little automatic countersteer keeps slides catchable.
  double maxSt = .62 / (1 + (sp / 15) * (sp / 15)) + .045;
  double beta = vf > 4 ? atan2_(vr, sp) : 0;
  double want = clampd(st * maxSt + clampd(beta * .55, -.4, .4), -.65, .65);
  steer += clampd(want - steer, -3.2 * dt, 3.2 * dt);

  wet = puddle(me.x, me.z);
  double mu = 1.4 * (1 - .2 * wet * clampd(sp / 25, 0, 1));
  double shift = clampd(accF / G * .5 / LL, -.2, .2);          // weight moves back under power
  double Nf = G * (Lb / LL - shift), Nr = G * (La / LL + shift);

  // Along the car. Rear-wheel drive; the brake pedal reverses once stopped.
  double drive = 0, bf = 0, br = 0;
  if (vf < 1 && brake > 0 && gas == 0) drive = vf > -9 ? -4.5 * brake : 0;
  else if (vf < -.5 && gas > 0) { bf = gas * 7; br = gas * 3.6; }
  else {
    drive = gas * mind(8.2, 150 / maxd(sp, 1));
    bf = brake * 7; br = brake * 3.6;
  }
  br += hand * 5.5;
  double sgn = clampd(vf * 2, -1, 1);
  double Xf = -sgn * mind(bf, mu * Nf), Xr = clampd(drive - sgn * br, -mu * Nr, mu * Nr);

  // Across the car. Grip spent on driving or braking is not there for cornering.
  double low = maxd(sp, 3), dirf = vf < -.5 ? -1 : 1;
  double af = atan2_(vr + La * me.w, low) - steer * dirf, ar = atan2_(vr - Lb * me.w, low);
  double uf = Xf / (mu * Nf), ur = Xr / (mu * Nr);
  double gf = sqrt_(1 - uf * uf * .5), gr = sqrt_(1 - ur * ur * .5) * (1 - .55 * hand);
  // The rear tyres grip better than the front, so without the handbrake the tail falls in line.
  double Yf = -mu * Nf * tyre(af) * gf, Yr = -mu * 1.15 * Nr * tyre(ar) * gr;

  double cs = cos_(steer), ss = sin_(steer);
  double Fx = Xf * cs - Yf * ss + Xr - .00065 * vf * sp - .012 * vf;
  double Fz = Yf * cs + Xf * ss + Yr;
  accF += (Fx - accF) * 14 * dt; accR += (Fz - accR) * 14 * dt;
  me.vx += (Fx * c - Fz * s) * dt; me.vz += (Fx * s + Fz * c) * dt;
  me.w += (La * (Yf * cs + Xf * ss) - Lb * Yr) / INERTIA * dt;
  me.w *= 1 - .6 * dt;

  // Slide assist, for fun over realism. Past a small angle, sideways speed turns into forward
  // speed, and rotation that would widen the slide is damped. The handbrake mostly disables it.
  double side = atan2_(vr, sp), total = sqrt_(vf * vf + vr * vr);
  double over = clampd((absd(side) - .10) / .35, 0, 1) * clampd(total / 4, 0, 1) * (1 - .85 * hand);
  if (over > 0) {
    double take = vr * 2.6 * over * dt, fwd = absd(take) * .7 * (vf < (gas > 0 ? -4 : 0) ? -1 : 1);
    me.vx += fwd * c + take * s; me.vz += fwd * s - take * c;
    if (me.w * side < 0) me.w *= 1 - 7 * over * dt;
  }
  if (sp < .4 && gas == 0 && brake == 0) { me.vx *= 1 - 4 * dt; me.vz *= 1 - 4 * dt; me.w *= 1 - 6 * dt; }
  me.x += me.vx * dt; me.z += me.vz * dt; me.h += me.w * dt;

  double slide = absd(vr - Lb * me.w);
  slip += (clampd((slide - 1.2) / 5, 0, 1) * clampd(sp / 6, 0, 1) - slip) * 10 * dt;
  spin += vf / .34 * dt;

  impact = maxd(impact * (1 - 3 * dt), hitWorld(&me));
  for (int k = 0; k < MAX_T; k++) if (ag[k].on) {
    Body *o = &ag[k].b;
    double dx = o->x - me.x, dz = o->z - me.z, nx, nz, px, pz;
    if (dx * dx + dz * dz > 36) continue;
    double pen = overlap(&me, o->x, o->z, o->h, o->hl, o->hw, &nx, &nz, &px, &pz);
    if (pen <= 0) continue;
    me.x += nx * pen * .5; me.z += nz * pen * .5;
    double hit = bounce(&me, o, nx, nz, px, pz);
    if (hit > 1.5) ag[k].knocked = 1;
    if (ag[k].knocked) { o->x -= nx * pen * .5; o->z -= nz * pen * .5; }
    impact = maxd(impact, hit);
  }

  double ground = 0;                                          // body springs
  for (int k = 0; k < 4; k++) {
    double l = (k & 1) ? La : -Lb, m = (k & 2) ? .8 : -.8;
    ground += .25 * kerbAt(me.x + c * l - s * m, me.z + s * l + c * m);
  }
  vHeave += ((ground - heave) * 260 - vHeave * 17) * dt; heave += vHeave * dt;
  vRoll += ((-accR * .0075 - roll) * 130 - vRoll * 13) * dt; roll += vRoll * dt;
  vPitch += ((accF * .0055 - pitch) * 120 - vPitch * 12) * dt; pitch += vPitch * dt;
}

EXPORT(car_place) void car_place(double x, double z, double h) {
  me.x = x; me.z = z; me.h = h;
  me.vx = me.vz = me.w = steer = roll = pitch = heave = 0;
  vRoll = vPitch = vHeave = accF = accR = slip = impact = 0;
}

/**
 * Puts the car in a lane of the road nearest to (x, z). A fresh start prefers an avenue and
 * faces the longer way; otherwise the car keeps its rough heading. fresh = 2 is a spot picked
 * on the street plan: the nearest street counts, however small.
 */
EXPORT(car_reset) void car_reset(double x, double z, int fresh) {
  double best = 1e30, bs = 0; Road *r = 0;
  for (int k = 0; k < live->nRoads; k++) {
    Road *q = &live->roads[k];
    double a = q->axis == 0 ? x : z, c = q->axis == 0 ? z : x;
    if (q->hi - q->lo < (fresh == 2 ? 50 : 80) || (q->w < 11 && fresh != 2)) continue;
    double m = fresh == 2 ? 18 : 30;     // stay clear of the junctions at the ends
    double p = clampd(a, q->lo + m, q->hi - m), d = (p - a) * (p - a) + (q->c - c) * (q->c - c);
    if (fresh == 1 && q->w < 20) d += 1e6;
    if (d < best) { best = d; r = q; bs = p; }
  }
  if (!r) { car_place(x, z, me.h); return; }
  int dir = fresh ? (r->hi - bs > bs - r->lo ? 1 : -1) : (r->axis == 0 ? cos_(me.h) : sin_(me.h)) >= 0 ? 1 : -1;
  double c = laneC(r, dir, laneOff(r->w, 1));
  if (r->axis == 0) car_place(bs, c, dir > 0 ? 0 : PI);
  else car_place(c, bs, dir > 0 ? PI / 2 : -PI / 2);
  for (int k = 0; k < MAX_T; k++) {
    double dx = ag[k].b.x - me.x, dz = ag[k].b.z - me.z;
    if (dx * dx + dz * dz < 400) ag[k].on = 0;
  }
}

EXPORT(sim_step) void sim_step(double dt, double gas, double brake, double st, double hand) {
  const double H = 1.0 / 120;
  static int warm;                    // the first cars may appear close by, later ones only far away
  acc0 = mind(acc0 + dt, .1);
  while (acc0 >= H) {
    acc0 -= H;
    carStep(H, gas, brake, st, hand);
    for (int k = 0; k < MAX_T; k++) if (ag[k].on) agentStep(&ag[k], k, &me, H);
  }
  // Positions are extrapolated over the unsimulated remainder, so motion stays smooth.
  for (int k = 0; k < MAX_T; k++) {
    Agent *a = &ag[k];
    double dx = a->b.x - me.x, dz = a->b.z - me.z, d2 = dx * dx + dz * dz;
    if (a->on && (d2 > 480 * 480 || (a->stuck > 3 && !a->next && d2 > 150 * 150))) a->on = 0;
    if (!a->on && k < nWant) spawn(a, &me, warm ? 260 : 25, 450);
    else if (k >= nWant && d2 > 200 * 200) a->on = 0;
    int signal = a->turning || (a->next == 1 && absd(a->turnAt - a->s) < 35);
    double v[T_OUT] = {a->b.x + a->b.vx * acc0, a->b.z + a->b.vz * acc0, a->b.h, a->v, a->brake,
      !a->on ? 0 : a->b.hl > 2.5 ? 2 : 1, a->id & 0xffffff, a->knocked, !signal ? 0 : isRight(a) ? 1 : -1};
    for (int n = 0; n < T_OUT; n++) tout[k * T_OUT + n] = v[n];
  }
  if (nWant && live->nRoads) warm = 1;
  double c = cos_(me.h), s = sin_(me.h);
  double v[C_OUT] = {me.x + me.vx * acc0, me.z + me.vz * acc0, me.h + me.w * acc0, me.vx, me.vz, me.w,
    steer, roll, pitch, heave, spin, slip, wet, impact,
    me.vx * c + me.vz * s, accF, accR, -me.vx * s + me.vz * c};       // 14 forward speed, 17 sideways speed
  for (int k = 0; k < C_OUT; k++) carOut[k] = v[k];
}
