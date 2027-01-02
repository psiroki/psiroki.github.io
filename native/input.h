/**
 * @file
 * Keyboard, mouse and game controllers. It works without sticks, as most handhelds have none.
 */
#pragma once
#include <SDL.h>
#include "game.h"

/** What a button press asks for: the first group while driving, the second in the menu. */
enum {
  ACT_NONE, ACT_PAUSE, ACT_CAMERA, ACT_RESET, ACT_FAR, ACT_LIGHTS, ACT_FLY, ACT_SOUND,
  NAV_UP, NAV_DOWN, NAV_LEFT, NAV_RIGHT, NAV_SELECT, NAV_BACK,
  NAV_RESUME                        /**< straight back to driving, from any page */
};

/** Takes in an event. Guide, or Select + X, sets `quit` at once. */
void input_event(const SDL_Event *e);
/** The next thing the player has asked for, or ACT_NONE. Call until it returns that. */
int input_next(void);
/** Tells whether the menu is open, which changes what the buttons mean. Lets go of everything. */
void input_menu(int open);
/** Call once per frame, also in the menu: repeats a held direction. */
void input_poll(double dt);
/** Fills in the pedals, steering and looking around. */
void input_read(double dt, double speed, int flying, Controls *out);
/** Whether a controller was used last, rather than the keyboard. */
int input_is_pad(void);
/** Shakes the controller, strength 0 to 1. */
void input_rumble(double strength, int ms);
