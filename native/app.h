/**
 * @file
 * The window, the clock and messages: what the rest of the native program shares. In main.c.
 */
#pragma once
#include <stdint.h>

/** The size of the window in pixels. */
extern int width, height;
/** Set when the player wants to leave. */
extern int quit;

/** Seconds since some fixed moment. */
double now(void);
/** Handles everything that has happened since the last call. */
void events(void);
/** Shows the finished frame, waiting for the screen. */
void present(void);
/** Prints a message, and also writes it to the report if there is one. */
void say(const char *format, ...) __attribute__((format(printf, 1, 2)));
/** Prints what went wrong and ends the program. */
void fail(const char *format, ...) __attribute__((format(printf, 1, 2), noreturn));
