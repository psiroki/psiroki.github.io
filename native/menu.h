/**
 * @file
 * The start and pause menu, with a second page for the graphics: lists of rows, some with a value
 * to change. It changes `settings` itself; the rest is up to the caller.
 */
#pragma once

/** What the player has chosen. MENU_CHANGED: one of the settings. */
enum { MENU_NONE, MENU_DRIVE, MENU_RESET, MENU_FAR, MENU_CITY, MENU_CHANGED, MENU_QUIT };

/**
 * Opens the menu. If the player went straight from the graphics page to driving, it opens there
 * again, which makes trying out settings quick.
 * @param paused 1 for the pause menu, 0 for the start menu
 */
void menu_open(int paused);
/** Handles one of the NAV_ actions. Returns one of the MENU_ values. */
int menu_nav(int action);
/**
 * Draws the menu. Call it between ui_begin() and ui_end().
 * @param pad 1 to explain the controller, 0 the keyboard
 * @param status a line about the city and the speed
 */
void menu_draw(int width, int height, int pad, const char *status);
