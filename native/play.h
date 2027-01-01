/**
 * @file
 * The game itself: start menu, driving, pause menu.
 */
#pragma once
#include <stdint.h>

/** What is going on. */
enum { START, PLAY, PAUSED };

/** Shows one line on a dark screen, for the seconds that compiling shaders takes on a handheld. */
void show_loading(void);
/**
 * Runs the game until the player quits. Prints slow frames and a summary of where the time went.
 * @param script a file with button presses and checks for testing, or NULL; see test/play.txt
 * @return 0, or how many of the script's checks failed
 */
int play(uint32_t seed, const char *script);
