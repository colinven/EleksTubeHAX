#ifndef PIXEL_ROW_H
#define PIXEL_ROW_H

#include "TFTs.h"

/*
 * One row of pixels in memory, and shapes with smooth edges that can be added to it.
 *
 * A picture is made row by row: start with a black row, add what each shape covers in this row, then send the row to
 * the display. So shapes can overlap and move without flicker, because each pixel is sent only once. A picture of a
 * whole tube would need 64 KB of memory, a row needs about 500 bytes.
 *
 * Shapes only know their own center: centerX is the x position in the row, and y is the distance of this row from
 * the center (negative = above). What is outside of the row is cut off.
 */
struct PixelRow
{
  uint32_t pixels[TFT_WIDTH] = {}; // 24-bit RGB
  const int16_t width;             // how many of them are used

  explicit PixelRow(int16_t width) : width(width) {}

  void addDot(float centerX, float y, float radius, uint32_t rgb);
  // strength: 0 = invisible, 1 = covers what is below
  void addRing(float centerX, float y, float radius, float lineWidth, uint32_t rgb, float strength);
  void addRoundBox(float centerX, float y, float boxWidth, float boxHeight, float cornerRadius, uint32_t rgb, float strength = 1.0f);
  // A line from top to bottom. slope: how far it moves to the side from one row to the next.
  void addLine(float centerX, float slope, float lineWidth, uint32_t rgb);

  // Makes the row darker: 0 = black, 100 = no change.
  void dim(uint8_t percent);

private:
  int16_t firstX(float x) const { return max(int16_t(x), int16_t(0)); }
  int16_t lastX(float x) const { return min(int16_t(x), int16_t(width - 1)); }
  void addPixel(int16_t x, uint32_t rgb, float cover); // cover: how much of the pixel is inside of the shape, 0 to 1
};

// Moves a 24-bit color towards another one: percent 0 = from, 100 = to.
uint32_t blend(uint32_t from, uint32_t to, uint8_t percent);

// A darker version of a 24-bit color: percent 0 = black, 100 = no change.
inline uint32_t dimmed(uint32_t rgb, uint8_t percent) { return blend(0x000000, rgb, percent); }

#endif // PIXEL_ROW_H
