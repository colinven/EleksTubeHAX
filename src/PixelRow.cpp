#include "PixelRow.h"

uint32_t blend(uint32_t from, uint32_t to, uint8_t percent)
{
  uint32_t rgb = 0;
  for (int8_t shift = 16; shift >= 0; shift -= 8) // red, green, blue
  {
    const int32_t a = (from >> shift) & 0xFF;
    const int32_t b = (to >> shift) & 0xFF;
    rgb |= uint32_t(a + (b - a) * percent / 100) << shift;
  }
  return rgb;
}

// Smooth edges: a pixel that is only partly inside of the shape gets a mix of both colors.
void PixelRow::addPixel(int16_t x, uint32_t rgb, float cover)
{
  if (cover > 0.0f)
    pixels[x] = blend(pixels[x], rgb, uint8_t(fminf(cover, 1.0f) * 100.0f));
}

// In all shapes: "+ 0.5" because the edge goes through the middle of a pixel that is half covered.

void PixelRow::addDot(float centerX, float y, float radius, uint32_t rgb)
{
  const float square = (radius + 1) * (radius + 1) - y * y; // Pythagoras: half of the width in this row, squared
  if (radius <= 0.0f || square <= 0.0f)
    return;
  const float half = sqrtf(square);
  const int16_t end = lastX(centerX + half);
  for (int16_t x = firstX(centerX - half); x <= end; x++)
    addPixel(x, rgb, radius + 0.5f - sqrtf((x - centerX) * (x - centerX) + y * y));
}

void PixelRow::addRing(float centerX, float y, float radius, float lineWidth, uint32_t rgb, float strength)
{
  const float square = (radius + 1) * (radius + 1) - y * y;
  if (square <= 0.0f)
    return;
  const float half = sqrtf(square);
  const float inner = radius - lineWidth;
  const float innerSquare = inner > 1.0f ? (inner - 1) * (inner - 1) - y * y : 0.0f;
  const float hole = innerSquare > 0.0f ? sqrtf(innerSquare) : 0.0f; // half of the empty part in the middle
  const int16_t end = lastX(centerX + half);
  for (int16_t x = firstX(centerX - half); x <= end; x++)
  {
    if (fabsf(x - centerX) < hole - 1.0f)
    {
      x = int16_t(centerX + hole) - 1; // jump over the hole, to save time
      continue;
    }
    const float distance = sqrtf((x - centerX) * (x - centerX) + y * y);
    addPixel(x, rgb, constrain(min(radius - distance, distance - inner) + 0.5f, 0.0f, 1.0f) * strength);
  }
}

void PixelRow::addRoundBox(float centerX, float y, float boxWidth, float boxHeight, float cornerRadius, uint32_t rgb, float strength)
{
  const float halfWidth = boxWidth / 2;
  const float halfHeight = boxHeight / 2;
  // Distance from an inner box without the corners: up to cornerRadius is inside.
  const float cornerY = fmaxf(fabsf(y) - (halfHeight - cornerRadius), 0.0f);
  if (cornerY > cornerRadius + 1.0f)
    return;
  const int16_t end = lastX(centerX + halfWidth + 1);
  for (int16_t x = firstX(centerX - halfWidth - 1); x <= end; x++)
  {
    const float cornerX = fmaxf(fabsf(x - centerX) - (halfWidth - cornerRadius), 0.0f);
    addPixel(x, rgb, constrain(cornerRadius + 0.5f - sqrtf(cornerX * cornerX + cornerY * cornerY), 0.0f, 1.0f) * strength);
  }
}

void PixelRow::addLine(float centerX, float slope, float lineWidth, uint32_t rgb)
{
  const float narrow = 1.0f / sqrtf(1.0f + slope * slope); // a slanted line is wider within a row
  const float half = (lineWidth / 2 + 0.5f) / narrow;
  const int16_t end = lastX(centerX + half + 1);
  for (int16_t x = firstX(centerX - half); x <= end; x++)
    addPixel(x, rgb, lineWidth / 2 + 0.5f - fabsf(x - centerX) * narrow);
}

void PixelRow::dim(uint8_t percent)
{
  for (int16_t x = 0; x < width; x++)
    pixels[x] = dimmed(pixels[x], percent);
}
