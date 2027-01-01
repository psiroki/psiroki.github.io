/**
 * @file
 * What is on the screen while driving: speed, map, the name of the district. As in the web version.
 */
#pragma once
#include "game.h"

/** Shows the district's name again, after a jump to another place. */
void hud_reset(void);
/**
 * Draws it all. Call it between ui_begin() and ui_end().
 * @param dt seconds since the last time
 * @param stats a few words for the corner
 */
void hud_draw(const Game *g, double dt, int width, int height, const char *stats);
