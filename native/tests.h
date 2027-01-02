/**
 * @file
 * Measuring and checking the renderer: the speed test, the search for invalid pixels, pictures.
 */
#pragma once
#include "render.h"

/**
 * Drives the same stretch of avenue again and again, changing one thing at a time, and prints
 * how long a frame takes. The web version does the same with ?bench=1.
 * @param length 1 for the usual 3.3 seconds per test, less for a quick look
 */
void speed_test(double length);
/**
 * Drives along and looks for pixels that are no valid colour, which bloom would spread over the
 * whole screen, and for frames whose overall colour jumps. Runs without and with the shaders'
 * guards, and above 300 frames also on High.
 * @param count frames per run
 * @return how many problems were found with the guards
 */
int check_pixels(int count);
/**
 * Makes 16 seconds of sound without a device: standing, full throttle, sliding between walls, a
 * crash, thunder. Checks how loud each part is.
 * @param path where to save it as a WAV file, or "check" not to
 * @return how many checks failed
 */
int check_sound(const char *path);
/** Saves the current picture as a PPM file. */
void save_shot(const char *path);
