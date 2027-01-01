/**
 * @file
 * Ties the shared rules (src/game.h) to the native renderer: whenever the rules ask for other
 * chunks, they are generated here and handed to the renderer. The web version does this in main.js.
 */
#pragma once
#include <stdint.h>
#include "render.h"

/** Starts a city. Call it once, before anything else here. */
void world_start(uint32_t seed);
/** Changes the quality level: shaders, view distance and traffic. */
void world_quality(const Quality *q);
/** Loads the streets around (x, z) and puts the car there. fresh is as in car_reset(). */
void world_go(double x, double z, int fresh);
/** Advances the game by dt seconds and loads streets as needed. Set game_controls() first. */
void world_step(double dt);
