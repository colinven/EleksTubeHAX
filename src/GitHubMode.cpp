#include "GitHubMode.h"

#ifdef DISPLAY_MODES

#include "GitHubFonts.h"
#include "GitHubLogo.h"
#include "GitHubSettings.h"

// The main part of the GitHub mode. See GitHubMode.h for how it works and what is in the other files.

void GitHubMode::enter()
{
  clearAllTubes();
  _dirtyTubes = ALL_TUBES_DIRTY; // drawn by loop()
  if (!_hasData)
    drawWaiting();
  drawStatsLabel();

  _active = true;
  _currentStatIndex = 0;
  _introPending = true;
  _commitPending = false;
  _commitRunning = false;
  _squareFlying = false;
}

void GitHubMode::exit()
{
  _active = false;
}

// Draws one whole tube, or a few animated parts per call, so each main loop stays short.
void GitHubMode::loop()
{
  if (!_hasData)
    return;

  const uint32_t now = millis();
  if (drawDirtyTube())
    return;

  // Animations start when all tubes are drawn, so their first moments are not skipped.
  if (_introPending)
    startIntro(now);

  // The stats tube shows a stat or a new commit.
  if (_commitPending)
    startCommit(now);
  else if (_commitRunning)
    updateCommit(now);
  else
    updateStat(now);

  updateActivity(now);
}

// Draws the first tube that needs it. False if there is none.
bool GitHubMode::drawDirtyTube()
{
  if (_commitRunning)
    _dirtyTubes &= ~(1 << STATS_TUBE); // in use; endCommit() starts the stats again

  for (uint8_t tube = 0; tube < NUM_DIGITS; tube++)
  {
    if (!(_dirtyTubes & (1 << tube)))
      continue;
    _dirtyTubes &= ~(1 << tube);

    if (tube == STATS_TUBE)
    {
      startStat(millis());
      return true;
    }
    selectTubeFromLeft(tube);
    _tfts->fillScreen(TFT_BLACK); // simple and rare: only when the data changed
    if (tube < NUM_ACTIVITY_TUBES)
      drawActivityTube(tube, millis());
    else
      drawProfile();
    return true;
  }
  return false;
}

void GitHubMode::drawWaiting()
{
  selectTubeFromLeft(0);
  drawLine("GitHub", TFT_HEIGHT / 2 - GITHUB_LINE_H, GITHUB_TEXT_RGB);
  drawLine("waiting...", TFT_HEIGHT / 2, GITHUB_LABEL_RGB);
}

void GitHubMode::drawProfile()
{
  // Placeholder until the avatar is implemented.
  _tfts->drawRect((TFT_WIDTH - GITHUB_AVATAR_SIZE) / 2, 4, GITHUB_AVATAR_SIZE, GITHUB_AVATAR_SIZE, color(GITHUB_AVATAR_RGB));

  drawLine(_data.user, GITHUB_USER_Y, GITHUB_TEXT_RGB);
  _tfts->drawBitmap((TFT_WIDTH - GITHUB_LOGO_SIZE) / 2, GITHUB_LOGO_Y, githubLogo, GITHUB_LOGO_SIZE, GITHUB_LOGO_SIZE, color(GITHUB_TEXT_RGB));
}

// ---- Helpers for all tubes ----

void GitHubMode::selectTubeFromLeft(uint8_t position)
{
  // These constants take care of clocks with reversed digit order.
  static const uint8_t tubes[NUM_DIGITS] = {HOURS_TENS, HOURS_ONES, MINUTES_TENS, MINUTES_ONES, SECONDS_TENS, SECONDS_ONES};
  selectTube(tubes[position]);
}

void GitHubMode::pushRow(const PixelRow &row, int16_t x, int16_t y)
{
  uint16_t line[TFT_WIDTH]; // in the color format of the display
  for (int16_t i = 0; i < row.width; i++)
    line[i] = color(row.pixels[i]);
  _tfts->startWrite();
  _tfts->setAddrWindow(x, y, row.width, 1);
  _tfts->pushColors(line, row.width, true);
  _tfts->endWrite();
}

const SmoothFont &GitHubMode::fittingFont(const SmoothFont &preferred, const char *text, int16_t w)
{
  if (smoothTextWidth(preferred, text) <= w)
    return preferred;
  return smoothTextWidth(captionFont, text) <= w ? captionFont : smallFont;
}

void GitHubMode::drawLine(const char *text, int16_t y, uint32_t rgb)
{
  char line[sizeof(_data.user) + 2]; // the longest text plus ".."
  snprintf(line, sizeof(line), "%s", text);

  const SmoothFont &font = fittingFont(captionFont, line, TFT_WIDTH);
  for (size_t length = strlen(line); length > 0 && smoothTextWidth(font, line) > TFT_WIDTH;)
  {
    length--;
    strcpy(line + length, ".."); // replaces the last character that is left
  }
  y += (captionFont.height - font.height) / 2;
  drawSmoothText(*_tfts, font, line, 0, y, TFT_WIDTH, color(rgb));
}

void GitHubMode::drawCounter(const SmoothFont &preferred, const char *text, const char *finalText, int16_t y, int16_t w, uint32_t rgb)
{
  const SmoothFont &font = fittingFont(preferred, finalText, w);
  y += (preferred.height - font.height) / 2;
  drawSmoothText(*_tfts, font, text, (TFT_WIDTH - w) / 2, y, w, color(rgb));
}

#endif // DISPLAY_MODES
