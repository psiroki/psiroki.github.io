/**
 * @file
 * The menu, see menu.h.
 */
#include <math.h>
#include <stdio.h>
#include "input.h"
#include "menu.h"
#include "render.h"
#include "settings.h"
#include "ui.h"

/** The rows of the main page, then from R_QUALITY on those of the graphics page. */
enum {
  R_DRIVE, R_RESET, R_FAR, R_CITY, R_GRAPHICS, R_LIGHTS, R_SOUND, R_RUMBLE, R_QUIT,
  R_QUALITY, R_RESOLUTION, R_PIXELS, R_ANTIALIAS, R_FPS, R_BACK, ROWS
};
static const int RESOLUTION[] = {0, 20, 25, 30, 35, 40, 50, 60, 75, 100}, ANTIALIAS[] = {-1, 0, 2, 4};
#define COUNT(list) ((int)(sizeof list / sizeof *list))
/** at: the selected row, which also tells the page. */
static int at, paused;

static int graphics(void) { return at >= R_QUALITY; }
/** Whether a row is on the current page. Only the pause menu can put the car back on the road. */
static int visible(int row) { return (row >= R_QUALITY) == graphics() && (row != R_RESET || paused); }
static int has_value(int row) { return (row >= R_LIGHTS && row <= R_RUMBLE) || (row >= R_QUALITY && row <= R_FPS); }
void menu_open(int is_paused) { paused = is_paused; if (!graphics()) at = R_DRIVE; }

/** The value `by` steps after v in a list of n, wrapping around. */
static int next(const int *list, int n, int v, int by) { int k = 0; while (k < n - 1 && list[k] != v) k++; return list[(k + by + n) % n]; }
/** Changes the value of a row by one step, wrapping around. */
static void change(int row, int by) {
  switch (row) {
    case R_QUALITY: settings.quality = (settings.quality + by + QUALITIES) % QUALITIES; break;
    // Sharp pixels have the resolution that their size gives.
    case R_RESOLUTION: if (!settings.pixels) settings.resolution = next(RESOLUTION, COUNT(RESOLUTION), settings.resolution, by); break;
    case R_PIXELS: settings.pixels = (settings.pixels + by + 6) % 6; break;
    case R_ANTIALIAS: settings.antialias = next(ANTIALIAS, COUNT(ANTIALIAS), settings.antialias, by); break;
    case R_FPS: settings.fps = settings.fps == 30 ? 60 : 30; break;
    case R_LIGHTS: settings.lights = !settings.lights; break;
    case R_SOUND: settings.sound = !settings.sound; break;
    case R_RUMBLE: settings.rumble = !settings.rumble; break;
  }
}
int menu_nav(int action) {
  int step = action == NAV_UP ? ROWS - 1 : action == NAV_DOWN ? 1 : 0;
  if (step) { int k = at; do k = (k + step) % ROWS; while (!visible(k)); at = k; return MENU_NONE; }
  if (action == NAV_RESUME) return MENU_DRIVE;
  if (action == NAV_BACK || (action == NAV_SELECT && at == R_BACK)) { if (!graphics()) return MENU_DRIVE; at = R_GRAPHICS; return MENU_NONE; }
  if (has_value(at)) { change(at, action == NAV_LEFT ? -1 : 1); return MENU_CHANGED; }
  if (action != NAV_SELECT) return MENU_NONE;
  switch (at) {
    case R_DRIVE: return MENU_DRIVE;
    case R_RESET: return MENU_RESET;
    case R_FAR: return MENU_FAR;
    case R_CITY: return MENU_CITY;
    case R_QUIT: return MENU_QUIT;
    case R_GRAPHICS: at = R_QUALITY;
  }
  return MENU_NONE;
}

/** What a row's value is called, for a window of this size. */
static const char *value(int row, int width, int height) {
  static char text[24]; static const char *const QUALITY_NAME[QUALITIES] = {"Handheld", "Low", "Medium", "High", "Ultra"};
  int n = settings.antialias;
  switch (row) {
    case R_QUALITY: return QUALITY_NAME[settings.quality];
    case R_RESOLUTION:
      if (settings.pixels) snprintf(text, sizeof text, "%d x %d", width / settings.pixels, height / settings.pixels);
      else if (settings.resolution) snprintf(text, sizeof text, "%d%%", settings.resolution);
      else return "Automatic";
      return text;
    case R_PIXELS: if (!settings.pixels) return "Smooth"; snprintf(text, sizeof text, "Sharp %dx", settings.pixels); return text;
    case R_ANTIALIAS:
      if (!n) return "Off";
      if (n < 0) { n = QUALITY[settings.quality].msaa; if (!n) return "Auto (off)"; snprintf(text, sizeof text, "Auto (%dx)", n); }
      else snprintf(text, sizeof text, "%dx", n);
      return text;
    case R_FPS: return settings.fps == 30 ? "30 fps" : "60 fps";
    case R_SOUND: return settings.sound ? "On" : "Off";
    case R_RUMBLE: return settings.rumble ? "On" : "Off";
    default: return settings.lights ? "On" : "Off";
  }
}
void menu_draw(int width, int height, int pad, const char *status) {
  static const char *const NAME[ROWS] = {
    "Drive", "Back onto the road", "Travel very far away", "Another city", "Graphics...", "Headlights", "Sound", "Rumble", "Quit",
    "Quality", "Resolution", "Pixels", "Antialiasing", "Frame rate", "Back"};
  static const char *const HELP[2][3] = {
    {"WASD or arrows drive   Space handbrake   C camera", "R back on the road   L lights   T far away   F fly", "Drag to look around   M sound   Esc pause"},
    {"D-pad steer   R1 R2 B gas   L1 L2 brake   A handbrake", "X lights   Y camera   Select back on the road", "Start pause   Guide or Select + X quit"}};
  static const char *const GRAPHICS_HELP[2][3] = {
    {"Sharp pixels set the resolution themselves.", "A new quality takes effect when you drive.", "P drive and back here   Esc back"},
    {"Sharp pixels set the resolution themselves.", "A new quality takes effect when you drive.", "Start drive and back here   B back"}};
  int rows = 0; for (int k = 0; k < ROWS; k++) rows += visible(k);
  float s = ui_scale, row = 30 * s, w = fminf(480 * s, width - 24 * s), h = 54 * s + rows * row + 96 * s;
  float x = roundf((width - w) / 2), y = roundf((height - h) / 2), edge = fmaxf(1, roundf(s)), pad_x = 20 * s;
  // The graphics page leaves the picture around it as it is.
  if (!graphics()) ui_rect(0, 0, width, height, paused ? 0x05060b99 : 0x05060b44);
  ui_rect(x, y, w, h, 0x070a14dd);
  ui_rect(x, y, w, edge, 0x5cf2ff44); ui_rect(x, y + h - edge, w, edge, 0x5cf2ff44); ui_rect(x, y, edge, h, 0x5cf2ff44); ui_rect(x + w - edge, y, edge, h, 0x5cf2ff44);
  ui_text(F_TITLE, LEFT, x + pad_x, y + 6 * s, 6 * s, UI_TEXT, graphics() ? "GRAPHICS" : "NOCTURNIA");
  if (paused) ui_text(F_TEXT, RIGHT, x + w - pad_x, y + 15 * s, 0, UI_DIM, "Paused");
  y += 54 * s;
  for (int k = 0; k < ROWS; k++) {
    if (!visible(k)) continue;
    int on = k == at, fixed = k == R_RESOLUTION && settings.pixels; float ty = y + (row - ui_line(F_TEXT)) / 2;
    if (on) ui_rect(x + 8 * s, y + edge, w - 16 * s, row - 2 * edge, has_value(k) ? 0x5cf2ff33 : UI_CYAN);
    ui_text(F_TEXT, LEFT, x + pad_x, ty, 0, on && !has_value(k) ? 0x04121aff : UI_TEXT, k == R_DRIVE && paused ? "Resume" : NAME[k]);
    if (has_value(k)) {
      float right = x + w - pad_x, middle = right - 75 * s;
      ui_text(F_TEXT, CENTRE, middle, ty, 0, on && !fixed ? UI_TEXT : UI_DIM, value(k, width, height));
      if (on && !fixed) { ui_text(F_TEXT, RIGHT, right, ty, 0, UI_CYAN, ">"); ui_text(F_TEXT, LEFT, right - 150 * s, ty, 0, UI_CYAN, "<"); }
    }
    y += row;
  }
  y += 8 * s;
  for (int k = 0; k < 3; k++, y += 19 * s) ui_text(F_SMALL, LEFT, x + pad_x, y, 0, UI_DIM, (graphics() ? GRAPHICS_HELP : HELP)[pad][k]);
  ui_text(F_SMALL, LEFT, x + pad_x, y + 2 * s, 0, UI_CYAN, status);
}
