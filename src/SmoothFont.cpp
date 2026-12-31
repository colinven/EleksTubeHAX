#include "SmoothFont.h"

// Characters that are not in the font are shown as '?'.
static const SmoothGlyph &glyphOf(const SmoothFont &font, char c)
{
  return font.glyphs[(c >= 32 && c <= 126 ? c : '?') - 32];
}

int16_t smoothTextWidth(const SmoothFont &font, const char *text, int8_t spacing)
{
  int16_t width = 0;
  for (; *text; text++)
    width += glyphOf(font, *text).advance + (text[1] ? spacing : 0);
  return width;
}

void drawSmoothText(TFTs &tfts, const SmoothFont &font, const char *text, int16_t x, int16_t y, int16_t w, uint16_t color, int16_t shift,
                    int8_t spacing)
{
  if (w > TFT_WIDTH)
    w = TFT_WIDTH;

  // The 16 colors from black to the text color.
  uint16_t shades[16];
  for (uint8_t i = 0; i < 16; i++)
  {
    const uint16_t r = (color >> 11) * i / 15;
    const uint16_t g = ((color >> 5) & 0x3F) * i / 15;
    const uint16_t b = (color & 0x1F) * i / 15;
    shades[i] = (r << 11) | (g << 5) | b;
  }

  const int16_t start = (w - smoothTextWidth(font, text, spacing)) / 2 + shift;
  tfts.startWrite();
  tfts.setAddrWindow(x, y, w, font.height);
  for (int16_t row = 0; row < font.height; row++)
  {
    uint8_t brightness[TFT_WIDTH] = {};
    int16_t cursor = start;
    for (const char *c = text; *c; c++)
    {
      const SmoothGlyph &glyph = glyphOf(font, *c);
      const int16_t glyphRow = row - font.ascent - glyph.top;
      if (glyphRow >= 0 && glyphRow < glyph.height)
      {
        uint32_t pixel = glyphRow * glyph.width;
        for (int16_t i = cursor + glyph.left; i < cursor + glyph.left + glyph.width; i++, pixel++)
        {
          const uint8_t pair = font.bitmap[glyph.offset + pixel / 2];
          const uint8_t value = (pixel & 1) ? (pair & 0x0F) : (pair >> 4);
          if (i >= 0 && i < w && value > brightness[i])
            brightness[i] = value; // neighbors can overlap a little
        }
      }
      cursor += glyph.advance + spacing;
    }

    uint16_t line[TFT_WIDTH];
    for (int16_t i = 0; i < w; i++)
      line[i] = shades[brightness[i]];
    tfts.pushColors(line, w, true);
  }
  tfts.endWrite();
}
