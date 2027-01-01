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
} Settings;
extern Settings settings;

/** Reads the file. Whatever it lacks keeps the default for this kind of device. */
void settings_load(void);
void settings_save(void);
