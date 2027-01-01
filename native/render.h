/**
 * @file
 * The native renderer, a port of web/js/renderer.js: change both together.
 */
#pragma once
#include "game.h"

/** What a quality level consists of. The web version has the same levels in renderer.js, except for Q_HANDHELD. */
typedef struct {
  const char *name;
  /** Written into the shaders, see web/shaders.glsl: lights per pixel, reflection samples to each side, rings on puddles. */
  int lights, taps, ripples;
  float scale;                      /**< 3D resolution relative to the screen */
  int msaa;                         /**< samples per pixel, 0 for no antialiasing */
  float mirror;                     /**< resolution of the reflection relative to the 3D resolution */
  float view;                       /**< how far you can see, in metres */
  int rain, splash, traffic;        /**< how many of each */
  /** For handhelds and the speed test: leave out a pass, or use 32 instead of 64 bits per pixel. */
  int no_mirror, no_bloom, small, no_city, no_glow;
  int plain, raw;                   /**< PLAIN and RAW in web/shaders.glsl */
} Quality;
/** The levels in QUALITY. */
enum { Q_HANDHELD, Q_LOW, Q_MEDIUM, Q_HIGH, Q_ULTRA, QUALITIES };
extern const Quality QUALITY[QUALITIES];

/** Creates everything that doesn't depend on the quality. Needs a current GL context. */
void render_init(void);
/** Switches to another quality level. Compiles the shaders that haven't been needed before. */
void render_quality(const Quality *q);
/** Sets the 3D resolution relative to the screen. render_quality() resets it to the level's own. */
void render_scale(float scale);
/**
 * Chooses between a smooth picture and sharp, square pixels.
 * @param size 0 to stretch the picture smoothly to the window. From 1 up, every 3D pixel covers
 *   exactly size x size screen pixels, which replaces render_scale() and may leave a thin black border.
 */
void render_pixels(int size);
/** Overrides the quality level's antialiasing: samples per pixel, 0 for none, -1 for the level's own. */
void render_antialias(int samples);
/** How many samples per pixel are in use, which the driver may limit. 0 for no antialiasing. */
int render_samples(void);
/**
 * Draws a frame to the window, without showing it yet.
 * @param lights 1 if the player's headlights are on
 * @param width,height of the window in pixels
 */
void render_frame(const Game *g, int lights, int width, int height);
/** The size of the 3D picture in pixels. */
void render_size(int *w, int *h);
/** How many pixels of the last 3D picture aren't valid colours. Slow, for tests. */
int render_bad_pixels(void);

/** Whether the chunk at (i, j) has been added. */
int render_has_chunk(int i, int j);
/** Adds the chunk that gen_chunk(i, j) has just made. */
void render_add_chunk(int i, int j);
/** Drops every chunk that isn't in the list of n pairs i, j. */
void render_keep_chunks(const int *list, int n);
/** Takes over the light grid, whose corner is at (ox, oz). */
void render_grid(double ox, double oz);
