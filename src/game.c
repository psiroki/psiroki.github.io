/**
 * @file
 * The game's rules, see game.h.
 */
#include "base.h"
#include "maths.h"
#include "core.h"
#include "game.h"

#define MAX_VEHICLES 160
#define MAX_HALOS 1200
#define MAX_PUFFS 500

static Game G = {.cam = {.y = 3, .fov = 1.05}, .fog = {.05, .035, .08}, .drops = .55, .show_car = 1};
static Controls C;
static Vehicle vehicles[MAX_VEHICLES];
static float halos[MAX_HALOS * 8], puff_data[MAX_PUFFS * 8];

EXPORT(game_state) Game *game_state(void) { return &G; }
EXPORT(game_size) int game_size(void) { return sizeof G / sizeof(double); }
EXPORT(game_controls) Controls *game_controls(void) { return &C; }
EXPORT(game_vehicles) Vehicle *game_vehicles(void) { return vehicles; }
EXPORT(game_halos) float *game_halos(void) { return halos; }
EXPORT(game_puffs) float *game_puffs(void) { return puff_data; }

/** How much of the way to a goal to go in dt seconds, whatever the frame rate. */
static double ease(double rate, double dt) { return 1 - exp_(-rate * dt); }
static double len(double x, double z) { return sqrt_(x * x + z * z); }

/** Chance that only matters for effects. One draw per statement, see MAP_GENERATION.md. */
static Rng dice;
/** A random number from 0 to 1, for things that needn't be the same next time. */
static double chance(void) { return rng(&dice); }
/** -.5 to .5 */
static double jitter(void) { return rng(&dice) - .5; }
EXPORT(game_shuffle) void game_shuffle(uint32_t seed) { dice = (Rng){seed, 0}; }

// ---------------------------------------------------------------- streaming
#define MAX_CHUNKS 256
/** The car can hit things in chunks that were this close when loading began, in metres. */
#define NEAR 90
static int chunks[MAX_CHUNKS * 2], near_car[MAX_CHUNKS], stale = 1;
static double loaded_at[2], origin[2];
EXPORT(stream_chunks) int *stream_chunks(void) { return chunks; }
EXPORT(stream_origin) double *stream_origin(void) { return origin; }
EXPORT(stream_reset) void stream_reset(void) { stale = 1; }

/** How many frames a load is spread over. */
#define STREAM_FRAMES 12
/** The load in progress: the next chunk, or -1 if there is none; chunks per frame, and left in this one. */
static int at = -1, count, share, left;

/** Decides which chunks are needed around (x, z), and starts loading them. */
static void stream_start(double x, double z, double view) {
  loaded_at[0] = x; loaded_at[1] = z; at = count = 0;
  origin[0] = fl(x / 8) * 8 - 512; origin[1] = fl(z / 8) * 8 - 512;
  int ci = (int)fl(x / D), cj = (int)fl(z / D), n = (int)-fl(-view / D) + 1;
  sim_begin(); grid_begin(origin[0], origin[1]);
  for (int j = cj - n; j <= cj + n; j++) for (int i = ci - n; i <= ci + n; i++) {
    // Shifted boundaries reach up to 0.26 D past the grid square; allow 0.3 D.
    double dx = maxd(maxd((i - .3) * D - x, x - (i + 1.3) * D), 0), dz = maxd(maxd((j - .3) * D - z, z - (j + 1.3) * D), 0);
    if (len(dx, dz) > view || count == MAX_CHUNKS) continue;
    near_car[count] = dx < NEAR && dz < NEAR;
    chunks[count * 2] = i; chunks[count * 2 + 1] = j; count++;
  }
}
EXPORT(stream_count) int stream_count(void) { return count; }
EXPORT(stream_next) int stream_next(double x, double z, double view, int all) {
  double moved = len(x - loaded_at[0], z - loaded_at[1]);
  int jumped = stale || moved > NEAR;
  if (jumped || (at < 0 && moved >= 30)) {
    stream_start(x, z, view); stale = 0;
    // After a jump there is nothing around the car yet, so it can't wait.
    left = share = jumped ? count : (count + STREAM_FRAMES - 1) / STREAM_FRAMES;
  }
  if (at < 0) return 0;
  if (at == count) { at = -1; sim_commit(); return -1; }
  if (!all && !left) { left = share; return 0; }
  left--; sim_add_chunk(chunks[at * 2], chunks[at * 2 + 1], near_car[at]);
  return ++at;
}
EXPORT(stream_update) int stream_update(double x, double z, double view) {
  int got; while ((got = stream_next(x, z, view, 1)) > 0) {}
  return got ? count : 0;
}

// ---------------------------------------------------------------- walls near the car
typedef struct { double x0, z0, x1, z1; } Box;
#define MAX_NEAR 4000
static Box near[MAX_NEAR];
static int n_near, near_known;
static double near_at[2];

/** Collects the buildings around the car, for the camera and for echoes. */
static void find_walls(void) {
  double x = G.car.x, z = G.car.z;
  if (near_known && len(x - near_at[0], z - near_at[1]) <= 60) return;
  near_known = 1; near_at[0] = x; near_at[1] = z; n_near = 0;
  int ci = (int)fl(x / D), cj = (int)fl(z / D);
  for (int j = cj - 1; j <= cj + 1; j++) for (int i = ci - 1; i <= ci + 1; i++) {
    gen_chunk(i, j); const float *p = col_ptr(); double ox = (double)i * D, oz = (double)j * D;
    for (int k = col_count(); k--; p += 4) {
      Box b = {p[0] + ox, p[1] + oz, p[2] + ox, p[3] + oz};
      if (b.x1 - b.x0 > 2 && b.x0 < x + 90 && b.x1 > x - 90 && b.z0 < z + 90 && b.z1 > z - 90 && n_near < MAX_NEAR) near[n_near++] = b;
    }
  }
}
/** Whether there is a building at (x, z). */
static int solid_at(double x, double z) {
  for (int k = 0; k < n_near; k++) if (x > near[k].x0 - .4 && x < near[k].x1 + .4 && z > near[k].z0 - .4 && z < near[k].z1 + .4) return 1;
  return 0;
}
/** Narrows the stretch t0..t1 of a ray to where it is between lo and hi on one axis. */
static void clip(double p, double d, double lo, double hi, double *t0, double *t1) {
  if (absd(d) < 1e-6) { if (p < lo || p > hi) *t1 = -1; return; }
  double u = (lo - p) / d, v = (hi - p) / d;
  *t0 = maxd(*t0, mind(u, v)); *t1 = mind(*t1, maxd(u, v));
}
/**
 * What the car's sound bounces off: three rays to each side. A gap between buildings or a side
 * street lets some or all of them through, so it is heard as you pass.
 */
static void listen(void) {
  const double EAR = 26; double c = cos_(G.car.h), s = sin_(G.car.h);
  for (int k = 0; k < 2; k++) {
    double side = k ? 1 : -1, dx = -s * side, dz = c * side, sum = 0, dist = EAR;
    for (int along = -3; along <= 3; along += 3) {
      double x = G.car.x + c * along, z = G.car.z + s * along, hit = EAR;
      for (int b = 0; b < n_near; b++) {
        double t0 = 0, t1 = hit;
        clip(x, dx, near[b].x0, near[b].x1, &t0, &t1); clip(z, dz, near[b].z0, near[b].z1, &t0, &t1);
        if (t0 < t1) hit = t0;
      }
      sum += pow_(1 - hit / EAR, 1.3); dist = mind(dist, hit);
    }
    G.walls[k] = (Wall){sum / 3, dist};
  }
}

// ---------------------------------------------------------------- car and traffic
static int want = MAX_VEHICLES;
/** Copies the player's car out of the simulation. */
static void read_car(void) {
  const double *a = car_ptr(); Car *c = &G.car;
  c->x = a[0]; c->z = a[1]; c->h = a[2]; c->vx = a[3]; c->vz = a[4]; c->steer = a[6]; c->roll = a[7]; c->pitch = a[8]; c->y = a[9];
  c->spin = a[10] - fl(a[10] / (2 * PI)) * 2 * PI; c->slip = a[11]; c->wet = a[12]; c->impact = a[13]; c->speed = a[14];
}
/** Takes over the traffic from sim.c and gives every car its paint. */
static void read_traffic(void) {
  static const double PAINT[7][3] = {{.02, .02, .025}, {.25, .26, .28}, {.30, .02, .02}, {.02, .05, .16}, {.30, .20, .03}, {.12, .13, .14}, {.02, .10, .09}};
  const double *a = traffic_ptr(); int n = 0;
  for (int k = 0; k < MAX_VEHICLES; k++, a += 9) {
    if (!a[5]) continue;
    if (k >= want && n > want) break;
    const double *p = PAINT[(int)a[6] % 7];
    vehicles[n++] = (Vehicle){.x = a[0], .z = a[1], .h = a[2], .brake = a[4], .kind = a[5], .knocked = a[7], .signal = a[8], .color = {p[0], p[1], p[2]}};
  }
  G.vehicles = n;
}

static int n_halos;
/** Adds a glow of radius r. */
static void halo(double x, double y, double z, double r, double red, double green, double blue, double type) {
  if (n_halos == MAX_HALOS) return;
  float *h = halos + 8 * n_halos++;
  h[0] = x; h[1] = y; h[2] = z; h[3] = r; h[4] = red; h[5] = green; h[6] = blue; h[7] = type;
}
/** Head and tail lights of traffic, and the pools of light ahead of it. */
static void light_traffic(void) {
  n_halos = 0;
  for (int k = 0; k < (int)G.vehicles; k++) {
    const Vehicle *t = &vehicles[k]; double dx = t->x - G.cam.x, dz = t->z - G.cam.z, d = len(dx, dz); if (d > 500) continue;
    double c = cos_(t->h), s = sin_(t->h), L = t->kind == 2 ? 2.7 : 2.25, facing = -(dx * c + dz * s) / (d + .1);   // 1: we are in front of it
    for (int side = -1; side <= 1; side += 2) {
      double e = .62 * side;
      if (facing > -.1) { double f = maxd(0, facing), g = .5 + 1.6 * f * f * f * f * f * f; halo(dx + c * L - s * e, .6, dz + s * L + c * e, 1.5, g, g * .93, g * .8, 2); }
      if (facing < .2) { double g = t->brake ? 1 : .35; halo(dx - c * L - s * e, .75, dz - s * L + c * e, 1.1, g, g * .03, g * .02, 2); }
    }
    halo(dx + c * (L + 7), 0, dz + s * (L + 7), 4.6, .085, .08, .07, 20 + t->h);
  }
  G.halos = n_halos;
}

// ---------------------------------------------------------------- spray and sparks
/** r radius, grow its growth, a opacity, life 1 to 0 at the given rate, glow brightness (sparks above 1.5). */
typedef struct { double x, y, z, vx, vy, vz, r, grow, a, life, rate, glow; } Puff;
static Puff puffs[MAX_PUFFS];
static int n_puffs;
static double shake, last_impact;

/** Moves the spray and sparks, and adds new ones behind the wheels and after a crash. */
static void particles(double dt) {
  const Car *car = &G.car;
  double sp = absd(car->speed), c = cos_(car->h), s = sin_(car->h);
  double n = clampd(sp - 5, 0, 40) * (2 + 4 * car->wet) + car->slip * 90;
  for (n = n * dt + chance(); n >= 1 && n_puffs < MAX_PUFFS; n--) {
    double e = chance() < .5 ? .85 : -.85, a = jitter(), b = chance(), d = jitter();
    puffs[n_puffs++] = (Puff){.x = car->x - c * 1.7 - s * e, .y = .15, .z = car->z - s * 1.7 + c * e, .vx = car->vx * .55 + a * 2, .vy = 1 + b * (1 + sp * .05), .vz = car->vz * .55 + d * 2,
      .r = .15, .grow = 1.4 + sp * .04, .a = .16 + .10 * car->wet, .life = 1, .rate = 1.5, .glow = .34};
  }
  G.crash = 0;
  if (car->impact > last_impact + 1.5) {
    G.crash = car->impact; shake = mind(1, car->impact / 12);
    for (int k = 0; k < car->impact * 5 && n_puffs < MAX_PUFFS; k++) {
      double x = jitter(), z = jitter(), vx = jitter(), vy = chance(), vz = jitter();
      puffs[n_puffs++] = (Puff){.x = car->x + c * 2 + x * 2, .y = .5, .z = car->z + s * 2 + z * 2, .vx = car->vx * .4 + vx * 10, .vy = vy * 6, .vz = car->vz * .4 + vz * 10,
        .r = .035, .a = 1, .life = 1, .rate = 1.6, .glow = 14};
    }
  }
  last_impact = car->impact;
  for (int k = n_puffs - 1; k >= 0; k--) {
    Puff *p = &puffs[k]; p->life -= dt * p->rate;
    if (p->life <= 0) { *p = puffs[--n_puffs]; continue; }
    p->vy -= (p->glow > 1.5 ? 12 : 3) * dt; double f = 1 - 1.5 * dt; p->vx *= f; p->vz *= f;
    p->x += p->vx * dt; p->y = maxd(.03, p->y + p->vy * dt); p->z += p->vz * dt; p->r += p->grow * dt;
  }
  float *o = puff_data;
  for (int k = 0; k < n_puffs; k++, o += 8) {
    const Puff *p = &puffs[k]; int spark = p->glow > 1.5;
    o[0] = p->x - G.cam.x; o[1] = p->y; o[2] = p->z - G.cam.z; o[3] = p->r;
    o[4] = p->glow; o[5] = spark ? p->glow * .55 : p->glow; o[6] = spark ? p->glow * .2 : p->glow; o[7] = p->a * p->life;
  }
  G.puffs = n_puffs;
}

// ---------------------------------------------------------------- camera
static double cam_yaw;
EXPORT(game_camera) void game_camera(int mode) { G.mode = mode; G.flying = 0; }
EXPORT(game_fly) void game_fly(double x, double y, double z, double yaw, double pitch) { G.flying = 1; G.cam = (Cam){x, y, z, yaw, pitch, 0, 1.05}; }
EXPORT(game_land) void game_land(void) { G.flying = 0; }

/** Moves the free camera by the controls. */
static void fly(double dt) {
  Cam *m = &G.cam;
  m->yaw += C.look_x; m->pitch = clampd(m->pitch - C.look_y, -1.5, 1.5); C.look_x = C.look_y = 0;
  double v = (C.fly_fast ? 120 : 30) * dt, fw = C.fly_ahead * v, rt = C.fly_side * v, up = C.fly_up * v;
  double c = cos_(m->yaw), s = sin_(m->yaw), cp = cos_(m->pitch);
  m->x += c * cp * fw - s * rt; m->z += s * cp * fw + c * rt; m->y = clampd(m->y + sin_(m->pitch) * fw + up, 1, 600);
  m->roll = 0; m->fov = 1.05;
}
/** Moves the camera after the car, in the current camera mode. */
static void move_camera(double dt) {
  const Car *car = &G.car; Cam *m = &G.cam;
  C.look_idle += dt;
  if (!G.flying && C.look_idle > 1.5 && absd(car->speed) > 2) { double k = 1 - ease(3, dt); C.look_x *= k; C.look_y *= k; }
  if (G.flying) { fly(dt); return; }
  shake *= 1 - ease(5, dt);
  double jx = jitter() * shake * .12, jy = jitter() * shake * .12, jz = jitter() * shake * .12;
  double sp = absd(car->speed), c = cos_(car->h), s = sin_(car->h);
  if (G.mode == CAM_BONNET) {
    *m = (Cam){car->x + c * .35, 1.22 + car->y + jy, car->z + s * .35, car->h + C.look_x, -.05 - C.look_y + car->pitch * .6, -car->roll * .5, 1.15 + sp * .003};
    return;
  }
  double dist = G.mode ? 11.5 : 6.6, high = G.mode ? 4.2 : 2.15;
  // Look where the car is going, not only where it points, so slides stay readable.
  double drift = car->speed > 5 ? clampd(atan2_(-car->vx * s + car->vz * c, car->speed), -.6, .6) * .55 : 0;
  double d = car->h + drift - cam_yaw; d = atan2_(sin_(d), cos_(d)); cam_yaw += d * ease(5.5, dt);
  double yaw = cam_yaw + C.look_x, back = dist + sp * .025, y = maxd(.5, high + C.look_y * 4), k = 1, bx = cos_(yaw), bz = sin_(yaw);
  while (k > .35 && solid_at(car->x - bx * back * k, car->z - bz * back * k)) k -= .06;
  double e = ease(14, dt);
  m->x = car->x - bx * back * k + jx; m->z = car->z - bz * back * k + jz; m->y = lerpd(m->y, y + car->y, e) + jy;
  m->yaw = yaw; m->pitch = lerpd(m->pitch, -atan2_(y - 1.25, back + 2.5), e); m->roll = 0; m->fov = 1.0 + sp * .0048;
}

// ---------------------------------------------------------------- weather and place
static double since_fog = 9, fog_goal[3] = {.05, .035, .08}, next_strike = 8, bolt;

/** Fog takes the colour of the local neon. */
static void drift_fog(double dt) {
  static const double NEON[4][3] = {{1, .08, .45}, {1, .25, .05}, {.1, 1, .5}, {.15, .45, 1}};
  if ((since_fog += dt) > .5) {
    since_fog = 0; double x = G.cam.x, z = G.cam.z;
    double n = clampd((field(30, x / 700, z / 700) - .22) / .45, .12, 1), h = clampd((field(20, x / 1100, z / 1100) - .28) / .42, 0, 1);
    const double *p = NEON[(int)clampd((field(40, x / 1300, z / 1300) - .2) / .6 * 4, 0, 3)];
    fog_goal[0] = .016 + .030 * n * p[0] + .010 * h; fog_goal[1] = .018 + .024 * n * p[1] + .012 * h; fog_goal[2] = .034 + .034 * n * p[2] + .018 * h;
  }
  for (int k = 0; k < 3; k++) G.fog[k] = lerpd(G.fog[k], fog_goal[k], ease(.8, dt));
}
/** Strikes now and then, and announces the thunder that follows. */
static void lightning(double dt) {
  G.thunder = 0; next_strike -= dt;
  if (next_strike < 0) { bolt = 1; next_strike = 14 + chance() * 40; G.thunder = .6 + chance() * 2.5; }
  bolt = maxd(0, bolt - dt * 2.2);
  G.flash = bolt * bolt * (sin_(bolt * 40) > 0 ? 1 : .35) * .5;
}

EXPORT(game_want) void game_want(int n) { want = imin(n, MAX_VEHICLES); traffic_want(n); }
EXPORT(game_go) void game_go(double x, double z, int fresh) {
  car_reset(x, z, fresh); sim_step(0, 0, 0, 0, 0); read_car();
  cam_yaw = G.car.h; G.cam.x = G.car.x - cos_(G.car.h) * 7; G.cam.z = G.car.z - sin_(G.car.h) * 7; G.cam.y = 2.4;
  G.fade = 0; n_puffs = 0; G.puffs = 0;
}
EXPORT(game_step) void game_step(double dt) {
  G.time += dt;
  if (G.flying) { C.gas = C.brake = C.steer = 0; C.hand = 1; }
  sim_step(dt, C.gas, C.brake, C.steer, C.hand); read_car(); read_traffic();
  G.car.brake = (C.brake > 0 && G.car.speed > .5) || C.hand; G.car.gas = C.gas;
  find_walls(); move_camera(dt); listen(); drift_fog(dt); lightning(dt);
  G.fade = mind(1, G.fade + dt * 1.2);
  particles(dt); light_traffic();
  int bonnet = G.mode == CAM_BONNET;
  G.show_car = G.flying || !bonnet; G.drops = bonnet ? 1 : .55;
  G.wind[0] = G.flying ? 0 : G.car.vx; G.wind[2] = G.flying ? 0 : G.car.vz;
  uint32_t h = sq((uint32_t)(int64_t)fl(G.car.z / 900), sq((uint32_t)(int64_t)fl(G.car.x / 900), S));
  G.zone = (h >> 28) * 16 + ((h >> 20) & 15);
}

EXPORT(game_zone_name) const char *game_zone_name(void) {
  static const char FIRST[16][9] = {"Velvet", "Cinder", "Static", "Lantern", "Mercury", "Hollow", "Saffron", "Cobalt", "Widow", "Paper", "Obsidian", "Tidal", "Orchid", "Iron", "Vesper", "Glass"};
  static const char SECOND[16][9] = {"Quarter", "Heights", "Row", "Basin", "Terminal", "Gardens", "Ward", "Exchange", "Docks", "Parade", "Hollows", "Mile", "Junction", "Arcades", "Reach", "Steps"};
  static char name[20]; int n = 0, zone = (int)G.zone & 255;
  for (const char *p = FIRST[zone >> 4]; *p; p++) name[n++] = *p;
  name[n++] = ' ';
  for (const char *p = SECOND[zone & 15]; *p; p++) name[n++] = *p;
  name[n] = 0; return name;
}

// ---------------------------------------------------------------- automatic resolution
static double times[90], ceiling = 1, total, least = .35;
static int n_times, good;
void adapt_least(double resolution) { least = resolution; }
EXPORT(adapt_reset) void adapt_reset(void) { n_times = good = 0; total = 0; ceiling = 1; }
EXPORT(adapt) double adapt(double ms, double goal, double scale, double full, int may_lower) {
  if (G.time < 3 || ms > 1000) return scale;
  // Insertion sort as they come in, so the median is at hand.
  int k = n_times++; while (k > 0 && times[k - 1] > ms) { times[k] = times[k - 1]; k--; }
  times[k] = ms; total += ms;
  if (n_times < 90 && (n_times < 9 || total < 2000)) return scale;
  // late: how much longer than the goal a frame takes. Measured times vary, so 5% is on time.
  double late = times[n_times >> 1] / goal, lowest = least / full;
  n_times = 0; total = 0; good = late < 1.056 ? good + 1 : 0;
  if (late > 1.2 && scale > lowest) {
    int far_too_slow = late > 2.28; double next = maxd(lowest, scale * (far_too_slow ? .7 : .9));
    if (may_lower && (far_too_slow || next * full < .5)) return -1;
    ceiling = scale; return next;
  }
  if (good > 6 && scale < ceiling * .95) { good = 0; return mind(ceiling * .95, scale * 1.06); }
  return scale;
}
