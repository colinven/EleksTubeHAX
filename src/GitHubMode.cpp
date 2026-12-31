#include "GitHubMode.h"

#ifdef DISPLAY_MODES

#include <ArduinoJson.h>
#include "GitHubLogo.h"

// ---- Colors (24-bit RGB); the activity colors come with the data ----
#define GITHUB_TEXT_RGB 0xFFFFFF
#define GITHUB_LABEL_RGB 0x909090
#define GITHUB_TODAY_RGB 0xFFFFFF
#define GITHUB_AVATAR_RGB 0x303030 // placeholder frame

// ---- Layout (pixels, portrait display) ----
#ifdef DISPLAY_SMALL // 80 x 160
#define GITHUB_TEXT_FONT 2
#define GITHUB_PITCH 19 // distance from one day to the next
#define GITHUB_GAP 2    // black space between two days
#define GITHUB_GRID_Y 27
#define GITHUB_LABEL_Y 5
#define GITHUB_BIG_FONT 4
#define GITHUB_BIG_H 26
#define GITHUB_AVATAR_SIZE 64
#define GITHUB_USER_Y 76
#define GITHUB_LOGO_Y 104
#else // 135 x 240
#define GITHUB_TEXT_FONT 4
#define GITHUB_PITCH 30
#define GITHUB_GAP 3
#define GITHUB_GRID_Y 30
#define GITHUB_LABEL_Y 2
#define GITHUB_BIG_FONT 7 // 7-segment, 48 pixels high
#define GITHUB_BIG_H 48
#define GITHUB_AVATAR_SIZE 128
#define GITHUB_USER_Y 142
#define GITHUB_LOGO_Y 184
#endif
#define GITHUB_TEXT_FONT_H (GITHUB_TEXT_FONT == 4 ? 26 : 16)
#define GITHUB_SMALL_FONT 2 // for text that is too wide for GITHUB_TEXT_FONT
#define GITHUB_ACTIVITY_CORNER_RADIUS 3

// Left to right (the constants take care of clocks with reversed digit order).
static const uint8_t tubes[NUM_DIGITS] = {HOURS_TENS, HOURS_ONES, MINUTES_TENS, MINUTES_ONES, SECONDS_TENS, SECONDS_ONES};
static const uint8_t ALL_TUBES = (1 << NUM_DIGITS) - 1; // 0b111111
static const char *statsLabel = "Stats";

// ---- Data ----

// Copies text into a fixed-size buffer. False if it is missing, empty or too long.
static bool copyText(char *dest, size_t dest_size, const char *text)
{
  if (text == nullptr)
    return false;
  const size_t length = strlen(text);
  if (length == 0 || length >= dest_size)
    return false;
  memcpy(dest, text, length + 1); // including the NUL
  return true;
}

// "39d353" -> 0x39D353. False if it is not exactly 6 hex digits.
static bool parseColor(const char *text, uint32_t *rgb)
{
  if (text == nullptr || strlen(text) != 6 || strspn(text, "0123456789abcdefABCDEF") != 6)
    return false;
  *rgb = strtoul(text, nullptr, 16);
  return true;
}

const char *GitHubMode::parse(const uint8_t *payload, size_t length, Data &data)
{
  JsonDocument doc; // owns the text it returns: everything we keep is copied into data
  const DeserializationError error = deserializeJson(doc, payload, length);
  if (error)
    return error.c_str();

  if (!copyText(data.user, sizeof(data.user), doc["user"]))
    return "user";

  if (!copyText(data.days, sizeof(data.days), doc["days"]) || strlen(data.days) != NUM_DAYS ||
      strspn(data.days, "01234-") != NUM_DAYS)
    return "days";

  const int today = doc["today"] | -1; // -1 if missing or not a number
  if (today < 0 || today >= NUM_DAYS || data.days[today] == '-')
    return "today";
  data.today = today;

  for (uint8_t i = 0; i < NUM_ACTIVITY_TUBES; i++)
  {
    if (!copyText(data.labels[i], sizeof(data.labels[i]), doc["labels"][i]))
      return "labels";
  }
  for (uint8_t i = 0; i < NUM_STATS; i++)
  {
    if (!copyText(data.stats[i].value, sizeof(data.stats[i].value), doc["stats"][i][0]) ||
        !copyText(data.stats[i].caption, sizeof(data.stats[i].caption), doc["stats"][i][1]))
      return "stats";
  }
  for (uint8_t i = 0; i < NUM_LEVELS; i++)
  {
    if (!parseColor(doc["colors"][i], &data.colors[i]))
      return "colors";
  }
  return nullptr;
}

void GitHubMode::onPayload(const uint8_t *payload, size_t length)
{
  Data data = {}; // all zero, so equal messages give equal bytes
  const char *problem = parse(payload, length, data);
  if (problem)
  {
    Serial.printf("WARNING: github payload ignored (%u bytes), problem: %s\n", unsigned(length), problem);
    return;
  }

  if (_hasData && memcmp(&data, &_data, sizeof(data)) == 0)
    return; // nothing new, keep the displays as they are
  _data = data;
  _hasData = true;
  _dirtyTubes = ALL_TUBES;
}

// ---- Drawing ----

void GitHubMode::enter()
{
  clearAllTubes();
  _dirtyTubes = ALL_TUBES; // drawn by loop()
  if (!_hasData)
    drawWaiting();
  drawStatsLabel();
  _currentStatIndex = 0;
  _lastStatRotationMillis = millis();
}

// Draws at most one tube per call, so each main loop stays short.
void GitHubMode::loop()
{
  if (!_hasData)
    return;

  if (statTimerExpired())
    rotateStats();

  for (uint8_t i = 0; i < NUM_DIGITS; i++)
  {
    if (!(_dirtyTubes & (1 << i)))
      continue;
    _dirtyTubes &= ~(1 << i);

    selectTube(tubes[i]);
    if (i != NUM_ACTIVITY_TUBES)
      _tfts->fillScreen(TFT_BLACK); // simple and rare: only when the data changed
    if (i < NUM_ACTIVITY_TUBES)
      drawActivity(i);
    else if (i == NUM_ACTIVITY_TUBES)
      drawStat();
    else
      drawProfile();
    return;
  }
}

bool GitHubMode::statTimerExpired()
{
  return (millis() - _lastStatRotationMillis) > (GITHUB_STAT_ROTATION_SEC * 1000UL);
}

void GitHubMode::rotateStats()
{
  _currentStatIndex = (_currentStatIndex + 1) % NUM_STATS;
  _dirtyTubes |= (1 << NUM_ACTIVITY_TUBES);
  _lastStatRotationMillis = millis();
}

void GitHubMode::drawWaiting()
{
  selectTube(tubes[0]);
  drawFittedText("GitHub", TFT_HEIGHT / 2 - GITHUB_TEXT_FONT_H, GITHUB_TEXT_RGB);
  drawFittedText("waiting...", TFT_HEIGHT / 2, GITHUB_LABEL_RGB);
}

// 4 weeks: one column per week, one row per day (Sunday at the top).
void GitHubMode::drawActivity(uint8_t part)
{
  drawFittedText(_data.labels[part], GITHUB_LABEL_Y, GITHUB_LABEL_RGB);

  const int16_t size = GITHUB_PITCH - GITHUB_GAP;
  const int16_t left = (TFT_WIDTH - (WEEKS_PER_TUBE * GITHUB_PITCH - GITHUB_GAP)) / 2;
  for (uint8_t i = 0; i < DAYS_PER_TUBE; i++)
  {
    const uint8_t day = part * DAYS_PER_TUBE + i;
    const char level = _data.days[day];
    if (level == '-')
      continue; // future

    const int16_t x = left + (i / DAYS_PER_WEEK) * GITHUB_PITCH;
    const int16_t y = GITHUB_GRID_Y + (i % DAYS_PER_WEEK) * GITHUB_PITCH;
    _tfts->fillRoundRect(x, y, size, size, GITHUB_ACTIVITY_CORNER_RADIUS, color(_data.colors[level - '0']));
    if (day == _data.today)
    { // outline, 2 pixels wide
      _tfts->drawRoundRect(x, y, size, size, GITHUB_ACTIVITY_CORNER_RADIUS, color(GITHUB_TODAY_RGB));
      _tfts->drawRoundRect(x + 1, y + 1, size - 2, size - 2, GITHUB_ACTIVITY_CORNER_RADIUS, color(GITHUB_TODAY_RGB));
    }
  }
}

void GitHubMode::drawStatsLabel()
{
  selectTube(tubes[NUM_ACTIVITY_TUBES]);
  drawFittedText(statsLabel, GITHUB_LABEL_Y, GITHUB_LABEL_RGB);
}

void GitHubMode::drawStat()
{
  const int16_t y = (TFT_HEIGHT - GITHUB_BIG_H - GITHUB_TEXT_FONT_H) / 2;
  const char *value = _data.stats[_currentStatIndex].value;
  const char *caption = _data.stats[_currentStatIndex].caption;

  // The big font only has digits (no comma, no letters).
  const bool valueUsesBigFont = strspn(value, "0123456789") == strlen(value) && _tfts->textWidth(value, GITHUB_BIG_FONT) <= TFT_WIDTH;
  const bool captionUsesSmallFont = _tfts->textWidth(caption, GITHUB_TEXT_FONT) > TFT_WIDTH;
  // if the value or caption uses the smaller font, fill drawn area with black to cover last stat's edges
  if (!valueUsesBigFont || captionUsesSmallFont)
    _tfts->fillRect(0, y, TFT_WIDTH, (GITHUB_BIG_H + GITHUB_TEXT_FONT_H), TFT_BLACK);
  if (valueUsesBigFont)
  {
    _tfts->setTextDatum(TC_DATUM);
    _tfts->setTextPadding(TFT_WIDTH);
    _tfts->setTextColor(color(GITHUB_TEXT_RGB), TFT_BLACK);
    _tfts->drawString(value, TFT_WIDTH / 2, y, GITHUB_BIG_FONT);
    _tfts->setTextDatum(TL_DATUM);
  }
  else
  {
    drawFittedText(value, y + (GITHUB_BIG_H - GITHUB_TEXT_FONT_H) / 2, GITHUB_TEXT_RGB);
  }
  drawFittedText(caption, y + GITHUB_BIG_H, GITHUB_LABEL_RGB);
  _tfts->setTextPadding(0);
}

void GitHubMode::drawProfile()
{
  // Placeholder until the avatar is implemented.
  _tfts->drawRect((TFT_WIDTH - GITHUB_AVATAR_SIZE) / 2, 4, GITHUB_AVATAR_SIZE, GITHUB_AVATAR_SIZE, color(GITHUB_AVATAR_RGB));

  drawFittedText(_data.user, GITHUB_USER_Y, GITHUB_TEXT_RGB);
  _tfts->drawBitmap((TFT_WIDTH - GITHUB_LOGO_SIZE) / 2, GITHUB_LOGO_Y, githubLogo, GITHUB_LOGO_SIZE, GITHUB_LOGO_SIZE, color(GITHUB_TEXT_RGB));
}

// One centered line on the selected tube: in the normal font, else in the small font, else cut off with "..".
void GitHubMode::drawFittedText(const char *text, int16_t y, uint32_t rgb)
{
  char line[sizeof(_data.user) + 2]; // the longest text plus ".."
  snprintf(line, sizeof(line), "%s", text);

  uint8_t font = GITHUB_TEXT_FONT;
  if (_tfts->textWidth(line, font) > TFT_WIDTH)
    font = GITHUB_SMALL_FONT;
  for (size_t length = strlen(line); length > 0 && _tfts->textWidth(line, font) > TFT_WIDTH;)
  {
    length--;
    strcpy(line + length, ".."); // replaces the last character that is left
  }

  _tfts->setTextDatum(TC_DATUM);
  _tfts->setTextColor(color(rgb), TFT_BLACK);
  _tfts->drawString(line, TFT_WIDTH / 2, y, font);
  _tfts->setTextDatum(TL_DATUM);
}

#endif // DISPLAY_MODES
