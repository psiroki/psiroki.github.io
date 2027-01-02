/**
 * @file
 * What the player has chosen, kept in settings.txt next to the program.
 */
#pragma once

typedef struct {
  int quality;                      /**< Q_HANDHELD and so on */
  int resolution;                   /**< percent of the screen, 0 for automatic */
  int pixels;                       /**< 0 for a smooth picture, 1 to 5 for sharp pixels of that size, instead of `resolution` */
  int antialias;                    /**< samples per pixel: 0, 2 or 4, -1 for what the quality level has */
  int fps;                          /**< 30 or 60 */
  int lights;                       /**< headlights, 0 or 1 */
  int rumble;                       /**< whether crashes shake the controller, 0 or 1 */
  int sound;                        /**< 0 or 1 */
  int buffer;                       /**< samples per sound buffer. Not in the menu: see sound_start() */
} Settings;
extern Settings settings;

/** Chooses what suits this kind of device and the height of its screen in pixels. */
void settings_defaults(int height);
/** Reads the file. Whatever it lacks keeps the default for this kind of device. */
void settings_load(void);
void settings_save(void);
