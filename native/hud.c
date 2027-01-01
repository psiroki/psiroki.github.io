/**
 * @file
 * The display while driving, see hud.h.
 */
#include <math.h>
#include <stdio.h>
#include "hud.h"
#include "ui.h"
#include "world.h"

static int zone = -1;
/** Seconds since the district's name appeared. */
static double shown;
void hud_reset(void) { zone = -1; }

/** The map turns with the car, which sits below the middle so that more of the road ahead is in view. */
static void draw_map(const Game *g, float x, float y, float r) {
  static const uint32_t COLOR[5] = {0x1d2440cc, 0x12302acc, 0x7a1f6acc, 0x8a5a18cc, 0x7d6440cc};   // by kind of block
  float k = r / 210, a = -g->car.h - 1.5707963f, c = cosf(a) * k, s = sinf(a) * k, cy = y + r * .24f, unit = r / 85; int n;
  const MapChunk *chunks = world_map(&n);
  ui_clip(x, y, r); ui_rect(x - r, y - r, 2 * r, 2 * r, 0x070a14aa);
  #define AT(dx, dz) x + (dx) * c - (dz) * s, cy + (dx) * s + (dz) * c
  for (int pass = 0; pass < 2; pass++) for (int j = 0; j < n; j++) {
    float ox = chunks[j].x - g->car.x, oz = chunks[j].z - g->car.z; if (fabsf(ox + 120) > 480 || fabsf(oz + 120) > 480) continue;
    for (int b = 0; b < chunks[j].n; b++) {
      const float *p = chunks[j].blocks + b * 5; int kind = p[4]; float x0 = ox + p[0], z0 = oz + p[1], x1 = ox + p[2], z1 = oz + p[3];
      if (!pass) { ui_quad((float[]){AT(x0, z0), AT(x1, z0), AT(x1, z1), AT(x0, z1)}, COLOR[kind]); continue; }
      if (kind != 4) continue;
      // A cross on every church, upright whichever way the map turns.
      float at[2] = {AT((x0 + x1) / 2, (z0 + z1) / 2)}, h = 12 * unit, w = 1.6f * unit;
      ui_rect(at[0] - w / 2, at[1] - h / 2, w, h, 0xffd9a0ff); ui_rect(at[0] - h * .3f, at[1] - h * .24f, h * .6f, w, 0xffd9a0ff);
    }
  }
  for (int j = 0; j < (int)g->vehicles; j++) {
    const Vehicle *t = &game_vehicles()[j]; float dx = t->x - g->car.x, dz = t->z - g->car.z, at[2] = {AT(dx, dz)}, w = 1.3f * unit;
    ui_rect(at[0] - w, at[1] - w, 2 * w, 2 * w, 0xff5c4dff);
  }
  #undef AT
  float u = 7 * unit; ui_quad((float[]){x, cy - u, x, cy - u, x + u * .7f, cy + u * .8f, x - u * .7f, cy + u * .8f}, UI_CYAN);
  ui_clip(0, 0, 0); ui_ring(x, y, r, fmaxf(1, ui_scale), 0x5cf2ff66);
}

void hud_draw(const Game *g, double dt, int width, int height, const char *stats) {
  float s = ui_scale, r = 62 * s, margin = 16 * s; char text[16];
  draw_map(g, margin + r, height - margin - r, r);
  snprintf(text, sizeof text, "%d", (int)lround(fabs(g->car.speed) * 3.6));
  float y = height - margin - ui_line(F_SMALL);
  ui_text(F_SMALL, RIGHT, width - margin, y, 0, UI_DIM, "km/h"); ui_text(F_SPEED, RIGHT, width - margin, y - ui_line(F_SPEED) * .84f, 0, UI_TEXT, text);
  ui_text(F_SMALL, RIGHT, width - margin, 8 * s, 0, 0xdfe8ff88, stats);
  if ((int)g->zone != zone) { zone = g->zone; shown = 0; }
  float seen = fmin(shown / 1.2, (3.5 + 1.2 - shown) / 1.2); shown += dt;
  if (seen > 0) ui_text(F_TITLE, CENTRE, width / 2.f, height * .13f, 5 * s, ui_fade(UI_TEXT, seen), game_zone_name());
}
