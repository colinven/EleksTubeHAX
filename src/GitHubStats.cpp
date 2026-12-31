#include "GitHubMode.h"

#ifdef DISPLAY_MODES

#include "Easing.h"
#include "GitHubFonts.h"
#include "GitHubSettings.h"

// Tube 5: one stat at a time. Each one fades in, its number counts up while its bars or its ring grow, and it fades
// out before the next one.

// Clears the area of the stats and starts the animation of the current one. It is drawn by updateStat().
void GitHubMode::startStat(uint32_t now)
{
  if (_currentStatIndex >= _data.numStats)
    _currentStatIndex = 0;
  _statStartMillis = now;
  _shownStatFade = 0;
  _shownStatTime = 0;
  _shownStatValue[0] = '\0';

  selectTubeFromLeft(STATS_TUBE);
  const int16_t top = GITHUB_LABEL_Y + captionFont.height; // keeps the label
  _tfts->fillRect(0, top, TFT_WIDTH, TFT_HEIGHT - top, TFT_BLACK);
}

// Works out what should be visible right now, and moves on to the next stat when the time is over.
void GitHubMode::updateStat(uint32_t now)
{
  const uint32_t duration = GITHUB_STAT_ROTATION_SEC * 1000UL;
  const bool rotates = _data.numStats > 1;
  const uint32_t time = now - _statStartMillis;
  if (rotates && time >= duration)
  {
    _currentStatIndex = (_currentStatIndex + 1) % _data.numStats;
    startStat(now);
    return;
  }

  const Stat &stat = _data.stats[_currentStatIndex];
  uint8_t fade = 100;
  if (time < GITHUB_STAT_FADE_MS)
    fade = time * 100 / GITHUB_STAT_FADE_MS;
  else if (rotates && duration - time < GITHUB_STAT_FADE_MS)
    fade = (duration - time) * 100 / GITHUB_STAT_FADE_MS;
  const uint16_t growTime = min(time, uint32_t(GITHUB_STAT_GROW_MS)); // stays at the end, so nothing is drawn again
  char value[sizeof(stat.value)];
  countUp(value, sizeof(value), stat.value, easeOut(float(time) / GITHUB_STAT_GROW_MS));

  drawStat(growTime, value, fade);
}

// Draws what changed of the current stat. time: how long the bars or the ring have been growing.
void GitHubMode::drawStat(uint16_t time, const char *value, uint8_t fade)
{
  const Stat &stat = _data.stats[_currentStatIndex];
  const bool fadeChanged = fade != _shownStatFade;
  selectTubeFromLeft(STATS_TUBE);
  if (fadeChanged || time != _shownStatTime)
  {
    if (stat.type == stat_bars)
      drawStatBars(stat, time, fade);
    else if (stat.type == stat_ring)
      drawStatRing(stat, time, fade);
  }
  if (fadeChanged || strcmp(value, _shownStatValue) != 0)
    drawStatValue(stat, value, fade);
  if (fadeChanged)
    drawStatCaption(stat, fade);

  _shownStatFade = fade;
  _shownStatTime = time;
  if (value != _shownStatValue) // updateCommit() passes the shown value itself
    strcpy(_shownStatValue, value);
}

void GitHubMode::drawStatsLabel(uint8_t fade)
{
  selectTubeFromLeft(STATS_TUBE);
  drawLine("Stats", GITHUB_LABEL_Y, dimmed(GITHUB_LABEL_RGB, fade));
}

void GitHubMode::drawStatValue(const Stat &stat, const char *value, uint8_t fade)
{
  const uint32_t rgb = dimmed(GITHUB_TEXT_RGB, fade);
  switch (stat.type)
  {
  case stat_ring: // inside of the ring; + 4 because digits have nothing below the baseline
    drawCounter(numberFont, value, stat.value, GITHUB_RING_Y - numberFont.height / 2 + 4, GITHUB_RING_VALUE_W, rgb);
    break;
  case stat_bars:
    drawCounter(numberFont, value, stat.value, GITHUB_STAT_VALUE_Y, TFT_WIDTH, rgb);
    break;
  case stat_number:
    drawCounter(numberFont, value, stat.value, GITHUB_STAT_NUMBER_Y, TFT_WIDTH, rgb);
    break;
  }
}

void GitHubMode::drawStatCaption(const Stat &stat, uint8_t fade)
{
  drawLine(stat.caption[0], GITHUB_STAT_CAPTION_Y, dimmed(GITHUB_CAPTION_RGB, fade));
  drawLine(stat.caption[1], GITHUB_STAT_CAPTION_Y + GITHUB_LINE_H, dimmed(GITHUB_LABEL_RGB, fade));
}

// The bars grow from the bottom, one after the other.
void GitHubMode::drawStatBars(const Stat &stat, uint16_t time, uint8_t fade)
{
  const int16_t pitch = min(GITHUB_BARS_MAX_PITCH, (TFT_WIDTH - 6) / stat.numBars);
  const int16_t gap = pitch >= 14 ? 4 : 2;
  const int16_t left = (TFT_WIDTH - (stat.numBars * pitch - gap)) / 2;
  const float growTime = GITHUB_STAT_GROW_MS - (stat.numBars - 1) * GITHUB_BARS_DELAY_MS;

  for (uint8_t i = 0; i < stat.numBars; i++)
  {
    // The color follows the height, like the levels of the activity, or shows the highlight.
    uint8_t level = stat.bars[i] == 0 ? 0 : min(1 + stat.bars[i] / 25, NUM_LEVELS - 1);
    if (stat.highlight != NO_HIGHLIGHT)
      level = (i == stat.highlight) ? NUM_LEVELS - 1 : 1;

    const float grown = easeOut((float(time) - i * GITHUB_BARS_DELAY_MS) / growTime);
    const int16_t height = max(2, int(GITHUB_BARS_H * stat.bars[i] * grown / 100.0f + 0.5f)); // at least a line
    const int16_t x = left + i * pitch;
    if (height < GITHUB_BARS_H)
      _tfts->fillRect(x, GITHUB_BARS_Y, pitch - gap, GITHUB_BARS_H - height, TFT_BLACK);
    _tfts->fillRect(x, GITHUB_BARS_Y + GITHUB_BARS_H - height, pitch - gap, height, color(dimmed(_data.colors[level], fade)));

    if (stat.ticks[0] != '\0' && fade != _shownStatFade)
    {
      const char tick[] = {stat.ticks[i], '\0'};
      const uint32_t rgb = (i == stat.highlight) ? GITHUB_TEXT_RGB : GITHUB_LABEL_RGB;
      drawSmoothText(*_tfts, smallFont, tick, x - gap / 2, GITHUB_BARS_Y + GITHUB_BARS_H + 3, pitch, color(dimmed(rgb, fade)));
    }
  }
}

// How much of a pixel of the ring is filled, 0 to 1. part: how much of the whole ring is filled, clockwise from the top.
// beforeEnd: on which side of the end line the pixel is, 1 = the filled side. The line goes through the whole circle,
// so it only counts in the half where the filled part ends.
static float ringFill(float part, int16_t x, float beforeEnd)
{
  if (part <= 0.0f)
    return 0.0f;
  if (part >= 0.999f)
    return 1.0f;
  const bool rightHalf = x >= 0;
  if (part <= 0.5f)
    return rightHalf ? beforeEnd : 0.0f; // ends in the right half, the left one is empty
  return rightHalf ? 1.0f : beforeEnd;   // the right half is full, ends in the left one
}

// The ring fills clockwise from the top. It is sent in two pieces per row, left and right of the value inside.
void GitHubMode::drawStatRing(const Stat &stat, uint16_t time, uint8_t fade)
{
  const float outer = GITHUB_RING_R;
  const float inner = GITHUB_RING_R - GITHUB_RING_W;
  const float part = stat.percent / 100.0f * easeOut(float(time) / GITHUB_STAT_GROW_MS);
  const float endX = sinf(2.0f * float(PI) * part); // direction of the end of the filled part
  const float endY = -cosf(2.0f * float(PI) * part);
  const uint32_t track = dimmed(_data.colors[0], fade);
  const uint32_t filled = dimmed(brightestColor(), fade);

  _tfts->startWrite();
  for (int16_t y = -GITHUB_RING_R; y <= GITHUB_RING_R; y++)
  {
    const float outerSquare = (outer + 1) * (outer + 1) - y * y;
    const float innerSquare = (inner - 1) * (inner - 1) - y * y;
    const int16_t xEnd = min(int16_t(sqrtf(outerSquare)), int16_t(GITHUB_RING_R));
    const int16_t xStart = innerSquare > 0 ? int16_t(sqrtf(innerSquare)) : 0;

    uint16_t line[GITHUB_RING_R + 1];
    for (int8_t side = -1; side <= 1; side += 2)
    {
      const int16_t first = side < 0 ? -xEnd : xStart;
      const int16_t count = xEnd - xStart + 1;
      for (int16_t i = 0; i < count; i++)
      {
        const int16_t x = first + i;
        const float distance = sqrtf(float(x * x + y * y));
        // How much of the pixel is inside of the ring: smooth edges.
        const float cover = constrain(min(outer - distance, distance - inner) + 0.5f, 0.0f, 1.0f);

        const float fill = ringFill(part, x, constrain(x * endY - y * endX, -0.5f, 0.5f) + 0.5f);
        line[i] = color(dimmed(blend(track, filled, uint8_t(fill * 100)), uint8_t(cover * 100)));
      }
      _tfts->setAddrWindow(TFT_WIDTH / 2 + first, GITHUB_RING_Y + y, count, 1);
      _tfts->pushColors(line, count, true);
    }
  }
  _tfts->endWrite();
}

// ---- Numbers that count up ----

void GitHubMode::formatNumber(char *text, size_t text_size, uint64_t number, bool commas)
{
  // Take the digits from right to left, then turn them around.
  char reversed[28];
  uint8_t n = 0;
  uint8_t digits = 0;
  do
  {
    if (commas && digits > 0 && digits % 3 == 0)
      reversed[n++] = ',';
    reversed[n++] = '0' + number % 10;
    digits++;
    number /= 10;
  } while (number > 0);
  uint8_t i = 0;
  while (n > 0 && i < text_size - 1)
    text[i++] = reversed[--n];
  text[i] = '\0';
}

void GitHubMode::countUp(char *text, size_t text_size, const char *value, float progress)
{
  const size_t length = strlen(value);
  if (progress >= 1.0f || strspn(value, "0123456789,") != length)
  {
    snprintf(text, text_size, "%s", value);
    return;
  }

  uint64_t target = 0; // up to 11 digits
  bool commas = false;
  for (const char *c = value; *c; c++)
  {
    if (*c == ',')
      commas = true;
    else
      target = target * 10 + (*c - '0');
  }
  formatNumber(text, text_size, uint64_t(target * progress), commas);
}

#endif // DISPLAY_MODES
