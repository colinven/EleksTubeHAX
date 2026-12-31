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
#define GITHUB_GLOW_W 10 // width of the glow at the edges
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
#define GITHUB_GLOW_W 16
#endif
#define GITHUB_TEXT_FONT_H (GITHUB_TEXT_FONT == 4 ? 26 : 16)
#define GITHUB_SMALL_FONT 2 // for text that is too wide for GITHUB_TEXT_FONT
#define GITHUB_ACTIVITY_CORNER_RADIUS 3

// ---- Animation (times in ms, strengths in % towards a light version of the brightest activity color) ----
#define GITHUB_DRAW_BUDGET_MS 10 // per main loop, which takes about 20 ms
#define GITHUB_PULSE_MS 2500     // today: one breath
#define GITHUB_PULSE_STRENGTH 80
#define GITHUB_INTRO_WEEK_MS 70 // build-up: delay from one week to the next
#define GITHUB_INTRO_FADE_MS 350
#define GITHUB_SHIMMER_EVERY_MS 9000
#define GITHUB_SHIMMER_MS 1800 // from the first to the last week
#define GITHUB_SHIMMER_STRENGTH 18
#define GITHUB_SHIMMER_WEEKS 2.5f // half width of the band
#define GITHUB_TWINKLE_MIN_MS 1500 // how long one twinkle takes, random between these two
#define GITHUB_TWINKLE_MAX_MS 3000
#define GITHUB_RIPPLE_MS 1500     // from the last to the first week
#define GITHUB_RIPPLE_STRENGTH 75
#define GITHUB_RIPPLE_WEEKS 2.0f
#define GITHUB_FLASH_MS 500 // today: one flash
#define GITHUB_FLASH_COUNT 3
#define GITHUB_FLASH_STRENGTH 90
#define GITHUB_CELEBRATION_MS 10000
#define GITHUB_GLOW_FADE_MS 1200 // in and out
#define GITHUB_GLOW_BREATH_MS 2500
#define GITHUB_GLOW_FRAME_MS 40

// Left to right (the constants take care of clocks with reversed digit order).
static const uint8_t tubes[NUM_DIGITS] = {HOURS_TENS, HOURS_ONES, MINUTES_TENS, MINUTES_ONES, SECONDS_TENS, SECONDS_ONES};
static const uint8_t ALL_TUBES = (1 << NUM_DIGITS) - 1; // 0b111111
static const char *statsLabel = "Stats";

// Twinkle by activity level 0-4. Low levels stay dimmer, so they stay darker than the next level.
static const uint8_t twinkleChance[] = {0, 1, 2, 4, 7};
static const uint8_t twinkleStrength[] = {0, 9, 19, 28, 60};

// ---- Math ----

// Moves an RGB color towards another one: percent 0 = from, 100 = to.
static uint32_t blend(uint32_t from, uint32_t to, uint8_t percent)
{
  uint32_t rgb = 0;
  for (int8_t shift = 16; shift >= 0; shift -= 8)
  {
    const int32_t a = (from >> shift) & 0xFF;
    const int32_t b = (to >> shift) & 0xFF;
    rgb |= uint32_t(a + (b - a) * percent / 100) << shift;
  }
  return rgb;
}

// A smooth wave: 0 at the start of each period, 1 in the middle.
static float wave(uint32_t time, uint32_t period)
{
  return 0.5f - 0.5f * cosf(2.0f * float(PI) * float(time % period) / float(period));
}

// A smooth bump: 1 in the center, 0 from halfWidth on.
static float bump(float distance, float halfWidth)
{
  distance = fabsf(distance);
  return distance >= halfWidth ? 0.0f : 0.5f + 0.5f * cosf(float(PI) * distance / halfWidth);
}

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

enum topic_t
{
  topic_data,
  topic_commit,
};

const char *GitHubMode::dataTopic(uint8_t index) const
{
  switch (index)
  {
  case topic_data:
    return GITHUB_TOPIC;
  case topic_commit:
    return GITHUB_TOPIC "/commit";
  default:
    return nullptr;
  }
}

void GitHubMode::onPayload(uint8_t topicIndex, const uint8_t *payload, size_t length)
{
  if (topicIndex == topic_commit)
    onCommitMessage(payload, length);
  else
    onDataMessage(payload, length);
}

// Payload: the age of the commit in seconds, digits only.
void GitHubMode::onCommitMessage(const uint8_t *payload, size_t length)
{
  if (!_active || !_hasData)
    return; // only celebrated while it can be seen

  char text[9]; // up to 8 digits, about 3 years
  if (length == 0 || length >= sizeof(text))
  {
    Serial.printf("WARNING: github commit ignored (%u bytes), expected seconds\n", unsigned(length));
    return;
  }
  memcpy(text, payload, length);
  text[length] = '\0';
  if (strspn(text, "0123456789") != length)
  {
    Serial.printf("WARNING: github commit ignored, not a number: \"%s\"\n", text);
    return;
  }

  _commitAgeSec = strtoul(text, nullptr, 10);
  _commitReceivedMillis = millis();
  _commitPending = true; // also restarts a running celebration
}

void GitHubMode::onDataMessage(const uint8_t *payload, size_t length)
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
  if (!_hasData)
  { // the first data: start as if the mode was just entered
    _introPending = true;
    _currentStatIndex = 0;
    _lastStatRotationMillis = millis();
  }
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

  _active = true;
  _introPending = true;
  _commitPending = false;
  _celebrating = false;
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
  if (!_celebrating && statTimerExpired())
    rotateStats();

  if (drawDirtyTube())
    return;

  // Animations start when all tubes are drawn, so their first frames are not skipped.
  if (_introPending)
  {
    _introPending = false;
    _introStartMillis = now;
    _shimmerStartMillis = now;
  }
  if (_commitPending)
  {
    _commitPending = false;
    startCelebration(now);
  }
  else if (_celebrating)
  {
    updateCelebration(now);
  }
  animateActivity(now);
}

// Draws the first tube that needs it. False if there is none.
bool GitHubMode::drawDirtyTube()
{
  if (_celebrating)
    _dirtyTubes &= ~(1 << NUM_ACTIVITY_TUBES); // taken over; endCelebration() draws the stats again

  for (uint8_t i = 0; i < NUM_DIGITS; i++)
  {
    if (!(_dirtyTubes & (1 << i)))
      continue;
    _dirtyTubes &= ~(1 << i);

    selectTube(tubes[i]);
    if (i != NUM_ACTIVITY_TUBES)
      _tfts->fillScreen(TFT_BLACK); // simple and rare: only when the data changed
    if (i < NUM_ACTIVITY_TUBES)
      drawActivity(i, millis());
    else if (i == NUM_ACTIVITY_TUBES)
      drawStat();
    else
      drawProfile();
    return true;
  }
  return false;
}

// ---- Animation of the activity ----

// Brightness of a week right now. Each effect is a formula of the week and the time.
uint8_t GitHubMode::weekShade(uint8_t week, uint32_t now) const
{
  if (_introPending)
    return 0;

  // Build-up: each week fades in a bit later than the one before.
  const uint32_t introTime = now - _introStartMillis;
  const uint32_t weekStart = week * GITHUB_INTRO_WEEK_MS;
  if (introTime < weekStart)
    return 0;
  if (introTime < weekStart + GITHUB_INTRO_FADE_MS)
    return (introTime - weekStart) * SHADE_NORMAL / GITHUB_INTRO_FADE_MS;

  float light = 0.0f;

  // Shimmer, left to right, at the end of each period. It starts and ends outside of the tubes.
  const uint32_t shimmerTime = (now - _shimmerStartMillis) % GITHUB_SHIMMER_EVERY_MS;
  if (shimmerTime >= GITHUB_SHIMMER_EVERY_MS - GITHUB_SHIMMER_MS)
  {
    const float progress = float(shimmerTime - (GITHUB_SHIMMER_EVERY_MS - GITHUB_SHIMMER_MS)) / GITHUB_SHIMMER_MS;
    const float center = -GITHUB_SHIMMER_WEEKS + progress * (NUM_WEEKS - 1 + 2 * GITHUB_SHIMMER_WEEKS);
    light = GITHUB_SHIMMER_STRENGTH * bump(week - center, GITHUB_SHIMMER_WEEKS);
  }

  // Ripple of a new commit, right to left: from the stats tube to the leftmost week.
  if (_celebrating)
  {
    const float center = NUM_WEEKS - NUM_WEEKS * float(now - _celebrationStartMillis) / GITHUB_RIPPLE_MS;
    light = fmaxf(light, GITHUB_RIPPLE_STRENGTH * bump(week - center, GITHUB_RIPPLE_WEEKS));
  }
  return SHADE_NORMAL + uint8_t(light + 0.5f);
}

// Brightness of a day right now: that of its week, or its own light if that is stronger.
uint8_t GitHubMode::dayShade(uint8_t day, uint32_t now) const
{
  const uint8_t shade = weekShade(day / DAYS_PER_WEEK, now);
  if (shade < SHADE_NORMAL)
    return shade; // build-up

  float light = 0.0f;
  if (day == _data.today)
  { // breathes, or flashes on a new commit
    light = GITHUB_PULSE_STRENGTH * wave(now - _introStartMillis, GITHUB_PULSE_MS);
    const uint32_t celebrationTime = now - _celebrationStartMillis;
    if (_celebrating && celebrationTime < GITHUB_FLASH_MS * GITHUB_FLASH_COUNT)
      light = fmaxf(light, GITHUB_FLASH_STRENGTH * wave(celebrationTime, GITHUB_FLASH_MS));
  }
  else if (_data.days[day] != '-')
  {
    for (const auto &twinkle : _twinkles)
    {
      const uint32_t time = now - twinkle.startMillis;
      if (twinkle.day == day && time < twinkle.duration)
        light = twinkleStrength[_data.days[day] - '0'] * wave(time, twinkle.duration);
    }
  }
  return max(shade, uint8_t(SHADE_NORMAL + uint8_t(light + 0.5f)));
}

// Replaces the twinkles that are over, so there are always some.
void GitHubMode::updateTwinkles(uint32_t now)
{
  for (auto &twinkle : _twinkles)
  {
    if (twinkle.duration != 0 && now - twinkle.startMillis < twinkle.duration)
      continue;
    twinkle.duration = 0;
    if (!pickTwinkleDay(twinkle.day))
      return; // no active days
    twinkle.startMillis = now;
    twinkle.duration = random(GITHUB_TWINKLE_MIN_MS, GITHUB_TWINKLE_MAX_MS); // random, so they do not run in step
  }
}

// Picks a random day; days with a higher level have a higher chance. False if there is none.
bool GitHubMode::pickTwinkleDay(uint8_t &day) const
{
  uint8_t chance[NUM_DAYS];
  uint16_t total = 0;
  for (uint8_t i = 0; i < NUM_DAYS; i++)
  {
    const char level = _data.days[i];
    chance[i] = (level == '-' || i == _data.today) ? 0 : twinkleChance[level - '0'];
    for (const auto &twinkle : _twinkles)
    {
      if (twinkle.duration != 0 && twinkle.day == i)
        chance[i] = 0; // twinkles already
    }
    total += chance[i];
  }
  if (total == 0)
    return false;

  // Like a raffle: each day has as many tickets as its chance.
  uint16_t ticket = random(total);
  day = 0;
  while (ticket >= chance[day])
    ticket -= chance[day++];
  return true;
}

// Redraws the squares whose brightness changed, the biggest change first, until the time budget of
// this loop (which started at now) is used.
void GitHubMode::animateActivity(uint32_t now)
{
  updateTwinkles(now);

  uint8_t shade[NUM_DAYS];
  for (uint8_t day = 0; day < NUM_DAYS; day++)
    shade[day] = _data.days[day] == '-' ? _shownShade[day] : dayShade(day, now); // future days are not drawn

  do
  {
    uint8_t day = 0;
    uint8_t biggest = 0;
    for (uint8_t i = 0; i < NUM_DAYS; i++)
    {
      const uint8_t change = abs(int16_t(shade[i]) - _shownShade[i]);
      if (change > biggest)
      {
        biggest = change;
        day = i;
      }
    }
    if (biggest == 0)
      return;
    selectTube(tubes[day / DAYS_PER_TUBE]);
    drawDay(day, shade[day]);
  } while (millis() - now < GITHUB_DRAW_BUDGET_MS);
}

// ---- New commit celebration (on the stats tube) ----

void GitHubMode::startCelebration(uint32_t now)
{
  _celebrating = true;
  _celebrationStartMillis = now;
  _shimmerStartMillis = now; // a full period until the next shimmer, so it does not cross the ripple
  _shownGlow = 0;
  _lastGlowMillis = now;

  selectTube(tubes[NUM_ACTIVITY_TUBES]);
  _tfts->fillScreen(TFT_BLACK);
  const int16_t y = TFT_HEIGHT / 2 - 2 * GITHUB_TEXT_FONT_H;
  drawFittedText("NEW", y, GITHUB_TEXT_RGB);
  drawFittedText("COMMIT", y + GITHUB_TEXT_FONT_H, GITHUB_TEXT_RGB);
  drawCommitAge(now);
}

void GitHubMode::updateCelebration(uint32_t now)
{
  const uint32_t time = now - _celebrationStartMillis;
  if (time >= GITHUB_CELEBRATION_MS)
  {
    endCelebration(now);
    return;
  }

  selectTube(tubes[NUM_ACTIVITY_TUBES]);
  if (_commitAgeSec + (now - _commitReceivedMillis) / 1000 != _shownAgeSec)
    drawCommitAge(now);

  if (now - _lastGlowMillis < GITHUB_GLOW_FRAME_MS)
    return;
  _lastGlowMillis = now;

  // Fades in, breathes between 50 and 100 %, and fades out.
  float glow = 100.0f - 50.0f * wave(time, GITHUB_GLOW_BREATH_MS);
  const uint32_t timeLeft = GITHUB_CELEBRATION_MS - time;
  const uint32_t fade = min(time, timeLeft);
  if (fade < GITHUB_GLOW_FADE_MS)
    glow = glow * fade / GITHUB_GLOW_FADE_MS;
  if (uint8_t(glow) != _shownGlow)
    drawGlow(uint8_t(glow));
}

// Gives the tube back to the stats.
void GitHubMode::endCelebration(uint32_t now)
{
  _celebrating = false;
  selectTube(tubes[NUM_ACTIVITY_TUBES]);
  _tfts->fillScreen(TFT_BLACK);
  drawStatsLabel();
  drawStat();
  _lastStatRotationMillis = now;
}

// "30 sec" / "ago", counting up.
void GitHubMode::drawCommitAge(uint32_t now)
{
  const uint32_t age = _commitAgeSec + (now - _commitReceivedMillis) / 1000;
  _shownAgeSec = age;

  char text[16];
  if (age < 60)
    snprintf(text, sizeof(text), "%u sec", unsigned(age));
  else if (age < 3600)
    snprintf(text, sizeof(text), "%u min", unsigned(age / 60));
  else if (age < 86400)
    snprintf(text, sizeof(text), "%u hr", unsigned(age / 3600));
  else
    snprintf(text, sizeof(text), age < 2 * 86400 ? "%u day" : "%u days", unsigned(age / 86400));

  _tfts->setTextPadding(TFT_WIDTH - 2 * GITHUB_GLOW_W); // overwrite the old text, but not the glow
  drawFittedText(text, TFT_HEIGHT / 2, GITHUB_LABEL_RGB);
  drawFittedText("ago", TFT_HEIGHT / 2 + GITHUB_TEXT_FONT_H, GITHUB_LABEL_RGB);
  _tfts->setTextPadding(0);
}

// Nested frames in the brightest activity color, darker towards the center. glow: 0 to 100 %.
void GitHubMode::drawGlow(uint8_t glow)
{
  _shownGlow = glow;
  for (uint8_t i = 0; i < GITHUB_GLOW_W; i++)
  {
    const float edge = 1.0f - float(i) / GITHUB_GLOW_W;
    const uint32_t rgb = blend(0x000000, _data.colors[NUM_LEVELS - 1], uint8_t(glow * edge * edge));
    _tfts->drawRect(i, i, TFT_WIDTH - 2 * i, TFT_HEIGHT - 2 * i, color(rgb));
  }
}

// ---- Stats ----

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
void GitHubMode::drawActivity(uint8_t part, uint32_t now)
{
  drawFittedText(_data.labels[part], GITHUB_LABEL_Y, GITHUB_LABEL_RGB);

  for (uint8_t i = 0; i < DAYS_PER_TUBE; i++)
  {
    const uint8_t day = part * DAYS_PER_TUBE + i;
    drawDay(day, dayShade(day, now));
  }
}

// One square. Drawn over the old one without clearing first (no flicker).
void GitHubMode::drawDay(uint8_t day, uint8_t shade)
{
  _shownShade[day] = shade;
  const char level = _data.days[day];
  if (level == '-')
    return; // future

  const int16_t size = GITHUB_PITCH - GITHUB_GAP;
  const int16_t left = (TFT_WIDTH - (WEEKS_PER_TUBE * GITHUB_PITCH - GITHUB_GAP)) / 2;
  const int16_t x = left + (day / DAYS_PER_WEEK % WEEKS_PER_TUBE) * GITHUB_PITCH;
  const int16_t y = GITHUB_GRID_Y + (day % DAYS_PER_WEEK) * GITHUB_PITCH;

  const uint32_t rgb = _data.colors[level - '0'];
  const uint32_t lightRgb = blend(_data.colors[NUM_LEVELS - 1], 0xFFFFFF, 50); // keeps the light in the palette
  const uint16_t fill = color(shade < SHADE_NORMAL ? blend(0x000000, rgb, shade) : blend(rgb, lightRgb, shade - SHADE_NORMAL));
  if (day != _data.today)
  {
    _tfts->fillRoundRect(x, y, size, size, GITHUB_ACTIVITY_CORNER_RADIUS, fill);
    return;
  }

  // Today: an outline, 2 pixels wide, that only changes during the build-up. The fill stays inside of it.
  const uint16_t outline = color(blend(0x000000, GITHUB_TODAY_RGB, min(shade, uint8_t(SHADE_NORMAL))));
  _tfts->fillRect(x + 2, y + 2, size - 4, size - 4, fill);
  _tfts->drawRoundRect(x, y, size, size, GITHUB_ACTIVITY_CORNER_RADIUS, outline);
  _tfts->drawRoundRect(x + 1, y + 1, size - 2, size - 2, GITHUB_ACTIVITY_CORNER_RADIUS, outline);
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
