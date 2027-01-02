/**
 * @file
 * The player's settings, see settings.h. The file has a name and a value on each line.
 */
#include <stdio.h>
#include <string.h>
#include <SDL.h>
#include "app.h"
#include "render.h"
#include "settings.h"

Settings settings;

void settings_defaults(int height) {
  settings = (Settings){.quality = Q_MEDIUM, .antialias = -1, .fps = 60, .lights = 1, .rumble = 1, .sound = 1, .buffer = 1024};
#ifdef HANDHELD
  // Few but antialiased pixels, about 160 lines of them. Tried on the RG35XXSP (480 lines) and the
  // TrimUI Brick (768 lines), whose GPU copes with more. See PLAN.md.
  int big = height >= 768, size = (height + 80) / 160;
  settings.quality = big ? Q_HIGH : Q_MEDIUM; settings.antialias = 4; settings.fps = 30;
  settings.pixels = size < 1 ? 1 : size > 5 ? 5 : size;
#else
  (void)height;
#endif
}

static FILE *open_file(const char *mode) {
  char path[1024]; char *dir = SDL_GetBasePath();
  snprintf(path, sizeof path, "%ssettings.txt", dir ? dir : ""); SDL_free(dir);
  return fopen(path, mode);
}
void settings_load(void) {
  FILE *f = open_file("r"); if (!f) return;
  char name[32], value[32];
  while (fscanf(f, "%31s %31s", name, value) == 2) {
    int n = SDL_atoi(value);
    if (!strcmp(name, "quality")) { for (int k = 0; k < QUALITIES; k++) if (!strcmp(value, QUALITY[k].name)) settings.quality = k; }
    else if (!strcmp(name, "resolution")) { if (n == 0 || (n >= 20 && n <= 100)) settings.resolution = n; }
    else if (!strcmp(name, "pixels")) { if (n >= 0 && n <= 5) settings.pixels = n; }
    else if (!strcmp(name, "antialias")) { if (n == -1 || n == 0 || n == 2 || n == 4) settings.antialias = n; }
    else if (!strcmp(name, "rumble")) settings.rumble = n != 0;
    else if (!strcmp(name, "sound")) settings.sound = n != 0;
    else if (!strcmp(name, "buffer")) settings.buffer = n;
    else if (!strcmp(name, "fps")) settings.fps = n == 30 ? 30 : 60;
    else if (!strcmp(name, "lights")) settings.lights = n != 0;
  }
  fclose(f);
}
void settings_save(void) {
  FILE *f = open_file("w"); if (!f) { say("Can't save the settings\n"); return; }
  fprintf(f, "quality %s\nresolution %d\npixels %d\nantialias %d\n", QUALITY[settings.quality].name, settings.resolution, settings.pixels, settings.antialias);
  fprintf(f, "fps %d\nlights %d\nrumble %d\nsound %d\nbuffer %d\n", settings.fps, settings.lights, settings.rumble, settings.sound, settings.buffer);
  fclose(f);
}
