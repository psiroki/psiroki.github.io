/**
 * @file
 * All sound is synthesised: rain, engine, tyres, echoes, crashes, thunder. It is a port of
 * web/js/audio.js: change both together. SDL mixes it on a thread of its own, so it runs on
 * another core than the game. Only sound_update() and sound_switch() talk to that thread.
 */
#pragma once
#include "game.h"

/**
 * Opens the audio device and fades in. Without one, the game stays silent.
 * @param samples how much to make at a time, 1024 or 4096. SDL keeps about two of these buffers, so
 *   the large one survives longer stalls, but everything is heard later. After two dropouts, the
 *   small one is given up for it.
 */
void sound_start(int samples);
/** The size of the buffer now, to start with it next time. */
int sound_buffer(void);
/** Closes the device. Logs how busy the thread was. */
void sound_stop(void);
/** Fits the sound to what has just happened. Call it after every game_step(). */
void sound_update(const Game *g);
/** Fades out quickly when on is 0, for the pause menu, and back in. */
void sound_switch(int on);

/** For tests: gets ready without a device, for the given samples per second. */
void sound_init(int rate);
/** For tests, and what the thread calls: makes n more stereo samples, left and right in turn. */
void sound_render(float *out, int n);
