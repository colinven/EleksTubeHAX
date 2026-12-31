#ifndef SMOOTH_FONT_H
#define SMOOTH_FONT_H

#include "TFTs.h"

/*
 * Small renderer for text with smooth edges, on a black background.
 *
 * It sends the whole text box in one go, so every pixel is written once: text can be faded or replaced without
 * flicker. Unlike the smooth fonts of TFT_eSPI it needs no heap. Fonts are made with tools/make_smooth_font.py.
 */

struct SmoothGlyph
{
  uint16_t offset; // of the first pixel in the bitmap
  uint8_t width;
  uint8_t height;
  uint8_t advance; // distance to the next character
  int8_t left;     // first column, relative to the cursor
  int8_t top;      // first row, relative to the baseline (negative = above)
};

struct SmoothFont
{
  const SmoothGlyph *glyphs; // ASCII 32 to 126
  const uint8_t *bitmap;     // brightness 0-15, two pixels per byte
  uint8_t ascent;            // from the top of the text box to the baseline
  uint8_t height;            // of the text box
};

// spacing: extra pixels between the characters (negative: closer together).
int16_t smoothTextWidth(const SmoothFont &font, const char *text, int8_t spacing = 0);

// Draws text centered in the box (x, y, w, font.height) of the selected tube and clears the rest of the box.
// shift moves the text to the right (negative: left); what is outside of the box is cut off.
void drawSmoothText(TFTs &tfts, const SmoothFont &font, const char *text, int16_t x, int16_t y, int16_t w, uint16_t color, int16_t shift = 0,
                    int8_t spacing = 0);

#endif // SMOOTH_FONT_H
