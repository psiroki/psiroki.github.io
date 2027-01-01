/**
 * @file
 * Flat shapes and text on top of the 3D picture. Coordinates are pixels from the top left.
 * Everything between ui_begin() and ui_end() goes to the screen in as few draw calls as possible.
 */
#pragma once
#include <stdint.h>

/** The sizes of the one typeface we have. F_SPEED only has digits. */
enum { F_SMALL, F_TEXT, F_TITLE, F_SPEED, FONTS };
/** Where x is in relation to the text. */
enum { LEFT, CENTRE, RIGHT };
/** Colours are 0xRRGGBBAA. */
enum { UI_TEXT = (int)0xdfe8ffff, UI_DIM = (int)0x8fa3ccff, UI_CYAN = 0x5cf2ffff };

/** Pixels per unit of a 480 pixels tall screen. Multiply every size by this. */
extern float ui_scale;

/** Prepares text and shapes for a screen of this height. Needs a current GL context. */
void ui_init(int height);
/** Starts drawing to the window, over whatever is there. */
void ui_begin(int width, int height);
/** Draws everything since ui_begin(). */
void ui_end(void);
/** The same colour with its opacity multiplied by a. */
uint32_t ui_fade(uint32_t color, float a);

void ui_rect(float x, float y, float w, float h, uint32_t color);
/** A four-sided shape, corners in order around the edge: x, y for each. */
void ui_quad(const float p[8], uint32_t color);
/** A ring of the given thickness inside radius r. */
void ui_ring(float x, float y, float r, float thickness, uint32_t color);
/** Cuts off everything that follows outside a circle, until called with r = 0. */
void ui_clip(float x, float y, float r);
/**
 * Writes one line of ASCII text.
 * @param align LEFT, CENTRE or RIGHT
 * @param y the top of the line
 * @param spacing extra pixels between letters
 * @return how wide it is
 */
float ui_text(int font, int align, float x, float y, float spacing, uint32_t color, const char *text);
/** The height of a line. */
float ui_line(int font);
