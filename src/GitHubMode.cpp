#include "GitHubMode.h"

#ifdef DISPLAY_MODES

#include "GitHubFonts.h"
#include "GitHubLogo.h"

// ---- Colors (24-bit RGB); the activity colors come with the data ----
#define GITHUB_TEXT_RGB 0xFFFFFF
#define GITHUB_LABEL_RGB 0x909090
#define GITHUB_CAPTION_RGB 0xD0D0D0
#define GITHUB_TODAY_RGB 0xFFFFFF
#define GITHUB_AVATAR_RGB 0x303030 // placeholder frame

// ---- Layout (pixels, portrait display) ----
#ifdef DISPLAY_SMALL // 80 x 160
#define GITHUB_LINE_H 20 // from one line of text to the next
#define GITHUB_PITCH 19 // distance from one day to the next
#define GITHUB_GAP 2    // black space between two days
#define GITHUB_GRID_Y 27
#define GITHUB_LABEL_Y 3
#define GITHUB_AVATAR_SIZE 64
#define GITHUB_USER_Y 75
#define GITHUB_LOGO_Y 104
#define GITHUB_GLOW_W 10 // width of the glow at the edges
#define GITHUB_BARS_Y 24
#define GITHUB_BARS_H 32
#define GITHUB_BARS_MAX_PITCH 10
#define GITHUB_RING_Y 64 // center
#define GITHUB_RING_R 36
#define GITHUB_RING_W 6
#define GITHUB_RING_VALUE_W 48
#define GITHUB_STAT_VALUE_Y 72  // below the bars
#define GITHUB_STAT_NUMBER_Y 52 // without a picture
#define GITHUB_STAT_CAPTION_Y 114
#else // 135 x 240
#define GITHUB_LINE_H 25 // from one line of text to the next
#define GITHUB_PITCH 30
#define GITHUB_GAP 3
#define GITHUB_GRID_Y 30
#define GITHUB_LABEL_Y 4
#define GITHUB_AVATAR_SIZE 128
#define GITHUB_USER_Y 146
#define GITHUB_LOGO_Y 184
#define GITHUB_GLOW_W 16
#define GITHUB_BARS_Y 40
#define GITHUB_BARS_H 72
#define GITHUB_BARS_MAX_PITCH 18
#define GITHUB_RING_Y 103
#define GITHUB_RING_R 58
#define GITHUB_RING_W 10
#define GITHUB_RING_VALUE_W 82
#define GITHUB_STAT_VALUE_Y 133
#define GITHUB_STAT_NUMBER_Y 92
#define GITHUB_STAT_CAPTION_Y 182
#endif
#define GITHUB_ACTIVITY_CORNER_RADIUS 3

// ---- Animation (times in ms, strengths in % towards a light version of the brightest activity color) ----
#define GITHUB_DRAW_BUDGET_MS 10 // for the activity, per main loop (which takes about 20 ms)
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
#define GITHUB_STAT_FADE_MS 350  // stats: in and out
#define GITHUB_STAT_GROW_MS 1100 // counting up, bars and ring
#define GITHUB_BARS_DELAY_MS 35  // from one bar to the next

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

const char *GitHubMode::parseStat(JsonObjectConst json, Stat &stat)
{
  if (!copyText(stat.value, sizeof(stat.value), json["value"]))
    return "stat value";
  if (!copyText(stat.caption[0], sizeof(stat.caption[0]), json["caption"][0]))
    return "stat caption";
  if (!json["caption"][1].isNull() && !copyText(stat.caption[1], sizeof(stat.caption[1]), json["caption"][1]))
    return "stat caption";
  stat.highlight = NO_HIGHLIGHT;

  const char *type = json["type"] | "";
  if (strcmp(type, "number") == 0)
  {
    stat.type = stat_number;
    return nullptr;
  }

  if (strcmp(type, "ring") == 0)
  {
    stat.type = stat_ring;
    const int percent = json["percent"] | -1;
    if (percent < 0 || percent > 100)
      return "stat percent";
    stat.percent = percent;
    return nullptr;
  }

  if (strcmp(type, "bars") != 0)
    return "stat type";
  stat.type = stat_bars;
  const JsonArrayConst bars = json["bars"];
  if (bars.size() < 2 || bars.size() > MAX_BARS)
    return "stat bars";
  stat.numBars = bars.size();
  float highest = 0.0f;
  for (const JsonVariantConst bar : bars)
  {
    if (!bar.is<float>() || bar.as<float>() < 0.0f)
      return "stat bars";
    highest = max(highest, bar.as<float>());
  }
  for (uint8_t i = 0; i < stat.numBars && highest > 0.0f; i++)
  {
    const float bar = bars[i].as<float>();
    stat.bars[i] = bar > 0.0f ? max(1, int(bar / highest * 100.0f + 0.5f)) : 0;
  }

  if (!json["ticks"].isNull() && (!copyText(stat.ticks, sizeof(stat.ticks), json["ticks"]) || strlen(stat.ticks) != stat.numBars))
    return "stat ticks";
  if (!json["highlight"].isNull())
  {
    const int highlight = json["highlight"] | -1;
    if (highlight < 0 || highlight >= stat.numBars)
      return "stat highlight";
    stat.highlight = highlight;
  }
  return nullptr;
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
  const JsonArrayConst stats = doc["stats"];
  if (stats.size() < 1 || stats.size() > MAX_STATS)
    return "number of stats";
  for (const JsonObjectConst stat : stats)
  {
    const char *problem = parseStat(stat, data.stats[data.numStats++]);
    if (problem)
      return problem;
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
  else
  {
    updateStat(now);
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
      startStat(millis());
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

// Redraws the squares whose brightness changed, the biggest change first, until the time budget is used.
void GitHubMode::animateActivity(uint32_t now)
{
  const uint32_t drawStart = millis();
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
  } while (millis() - drawStart < GITHUB_DRAW_BUDGET_MS);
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
  const int16_t y = TFT_HEIGHT / 2 - 2 * GITHUB_LINE_H;
  drawFittedText("NEW", y, GITHUB_TEXT_RGB);
  drawFittedText("COMMIT", y + GITHUB_LINE_H, GITHUB_TEXT_RGB);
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
  _tfts->fillRect(0, 0, TFT_WIDTH, GITHUB_GRID_Y, TFT_BLACK); // startStat() clears the rest
  drawStatsLabel();
  startStat(now);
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

  const int16_t w = TFT_WIDTH - 2 * GITHUB_GLOW_W; // overwrite the old text, but not the glow
  drawFittedText(text, TFT_HEIGHT / 2, GITHUB_LABEL_RGB, w);
  drawFittedText("ago", TFT_HEIGHT / 2 + GITHUB_LINE_H, GITHUB_LABEL_RGB, w);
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

// Clears the area of the stats and starts the animation of the current one. It is drawn by updateStat().
void GitHubMode::startStat(uint32_t now)
{
  if (_currentStatIndex >= _data.numStats)
    _currentStatIndex = 0;
  _statStartMillis = now;
  _shownStatFade = 0;
  _shownStatTime = 0;
  _shownStatValue[0] = '\0';

  selectTube(tubes[NUM_ACTIVITY_TUBES]);
  _tfts->fillRect(0, GITHUB_GRID_Y, TFT_WIDTH, TFT_HEIGHT - GITHUB_GRID_Y, TFT_BLACK);
}

// Fast at first, then slower. time and result: 0 to 1.
static float easeOut(float time)
{
  const float left = 1.0f - constrain(time, 0.0f, 1.0f);
  return 1.0f - left * left * left;
}

// The value while it counts up: "1284" or "1,284". Other text does not change.
static void countUp(char *text, size_t text_size, const char *value, float progress)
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
  uint64_t number = uint64_t(target * progress);

  // Digits from right to left.
  char reversed[16];
  uint8_t n = 0;
  uint8_t digits = 0;
  do
  {
    if (commas && digits > 0 && digits % 3 == 0)
      reversed[n++] = ',';
    reversed[n++] = '0' + number % 10;
    digits++;
    number /= 10;
  } while (number > 0 && n < sizeof(reversed) - 1);
  uint8_t i = 0;
  while (n > 0 && i < text_size - 1)
    text[i++] = reversed[--n];
  text[i] = '\0';
}

// Like the activity: what should be shown right now depends on the time, and only what changed is drawn.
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
  const uint16_t animation = min(time, uint32_t(GITHUB_STAT_GROW_MS));
  char value[sizeof(stat.value)];
  countUp(value, sizeof(value), stat.value, easeOut(float(time) / GITHUB_STAT_GROW_MS));

  const bool fadeChanged = fade != _shownStatFade;
  selectTube(tubes[NUM_ACTIVITY_TUBES]);
  if (fadeChanged || animation != _shownStatTime)
  {
    if (stat.type == stat_bars)
      drawStatBars(stat, animation, fade);
    else if (stat.type == stat_ring)
      drawStatRing(stat, animation, fade);
  }
  if (fadeChanged || strcmp(value, _shownStatValue) != 0)
    drawStatValue(stat, value, fade);
  if (fadeChanged)
    drawStatCaption(stat, fade);

  _shownStatFade = fade;
  _shownStatTime = animation;
  strcpy(_shownStatValue, value);
}

void GitHubMode::drawWaiting()
{
  selectTube(tubes[0]);
  drawFittedText("GitHub", TFT_HEIGHT / 2 - GITHUB_LINE_H, GITHUB_TEXT_RGB);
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

void GitHubMode::drawStatValue(const Stat &stat, const char *value, uint8_t fade)
{
  static const SmoothFont *const fonts[] = {&numberFont, &captionFont, &smallFont};
  int16_t y = GITHUB_STAT_VALUE_Y;
  int16_t w = TFT_WIDTH;
  if (stat.type == stat_ring)
  { // inside of the ring
    y = GITHUB_RING_Y - numberFont.height / 2 + 4; // + 4: digits have nothing below the baseline
    w = GITHUB_RING_VALUE_W;
  }
  else if (stat.type == stat_number)
  {
    y = GITHUB_STAT_NUMBER_Y;
  }

  // Choose the font for the final value, so it does not change while counting.
  uint8_t first = 0;
  while (first < 2 && smoothTextWidth(*fonts[first], stat.value) > w)
    first++;
  y += (numberFont.height - fonts[first]->height) / 2;
  drawSmoothText(*_tfts, *fonts[first], value, (TFT_WIDTH - w) / 2, y, w, color(blend(0x000000, GITHUB_TEXT_RGB, fade)));
}

void GitHubMode::drawStatCaption(const Stat &stat, uint8_t fade)
{
  drawFittedText(stat.caption[0], GITHUB_STAT_CAPTION_Y, blend(0x000000, GITHUB_CAPTION_RGB, fade));
  drawFittedText(stat.caption[1], GITHUB_STAT_CAPTION_Y + GITHUB_LINE_H, blend(0x000000, GITHUB_LABEL_RGB, fade));
}

// The bars grow from the bottom, one after the other.
void GitHubMode::drawStatBars(const Stat &stat, uint32_t time, uint8_t fade)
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

    const float progress = easeOut((float(time) - i * GITHUB_BARS_DELAY_MS) / growTime);
    const int16_t height = max(2, int(GITHUB_BARS_H * stat.bars[i] * progress / 100.0f + 0.5f)); // at least a line
    const int16_t x = left + i * pitch;
    if (height < GITHUB_BARS_H)
      _tfts->fillRect(x, GITHUB_BARS_Y, pitch - gap, GITHUB_BARS_H - height, TFT_BLACK);
    _tfts->fillRect(x, GITHUB_BARS_Y + GITHUB_BARS_H - height, pitch - gap, height, color(blend(0x000000, _data.colors[level], fade)));

    if (stat.ticks[0] != '\0' && fade != _shownStatFade)
    {
      const char tick[] = {stat.ticks[i], '\0'};
      const uint32_t rgb = (i == stat.highlight) ? GITHUB_TEXT_RGB : GITHUB_LABEL_RGB;
      drawSmoothText(*_tfts, smallFont, tick, x - gap / 2, GITHUB_BARS_Y + GITHUB_BARS_H + 3, pitch, color(blend(0x000000, rgb, fade)));
    }
  }
}

// The ring fills clockwise from the top. It is sent in two pieces per row, left and right of the value inside.
void GitHubMode::drawStatRing(const Stat &stat, uint32_t time, uint8_t fade)
{
  const float outer = GITHUB_RING_R;
  const float inner = GITHUB_RING_R - GITHUB_RING_W;
  const float part = stat.percent / 100.0f * easeOut(float(time) / GITHUB_STAT_GROW_MS);
  const float endX = sinf(2.0f * float(PI) * part); // direction of the end of the filled part
  const float endY = -cosf(2.0f * float(PI) * part);
  const uint32_t track = blend(0x000000, _data.colors[0], fade);
  const uint32_t filled = blend(0x000000, _data.colors[NUM_LEVELS - 1], fade);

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

        // And inside of the filled part. Right half: before the end if part > 50 %, else it depends on the end line.
        const float beforeEnd = constrain(x * endY - y * endX, -0.5f, 0.5f) + 0.5f;
        float fill;
        if (part >= 0.999f)
          fill = 1.0f;
        else if (part <= 0.0f)
          fill = 0.0f;
        else if (part <= 0.5f)
          fill = x >= 0 ? beforeEnd : 0.0f;
        else
          fill = x >= 0 ? 1.0f : beforeEnd;
        line[i] = color(blend(0x000000, blend(track, filled, uint8_t(fill * 100)), uint8_t(cover * 100)));
      }
      _tfts->setAddrWindow(TFT_WIDTH / 2 + first, GITHUB_RING_Y + y, count, 1);
      _tfts->pushColors(line, count, true);
    }
  }
  _tfts->endWrite();
}

void GitHubMode::drawProfile()
{
  // Placeholder until the avatar is implemented.
  _tfts->drawRect((TFT_WIDTH - GITHUB_AVATAR_SIZE) / 2, 4, GITHUB_AVATAR_SIZE, GITHUB_AVATAR_SIZE, color(GITHUB_AVATAR_RGB));

  drawFittedText(_data.user, GITHUB_USER_Y, GITHUB_TEXT_RGB);
  _tfts->drawBitmap((TFT_WIDTH - GITHUB_LOGO_SIZE) / 2, GITHUB_LOGO_Y, githubLogo, GITHUB_LOGO_SIZE, GITHUB_LOGO_SIZE, color(GITHUB_TEXT_RGB));
}

// One line on the selected tube, centered in a box of width w: in the normal font, else in the small font,
// else cut off with "..". Clears the rest of the box.
void GitHubMode::drawFittedText(const char *text, int16_t y, uint32_t rgb, int16_t w)
{
  char line[sizeof(_data.user) + 2]; // the longest text plus ".."
  snprintf(line, sizeof(line), "%s", text);

  const SmoothFont *font = &captionFont;
  if (smoothTextWidth(*font, line) > w)
  {
    font = &smallFont;
    y += (captionFont.height - smallFont.height) / 2; // centered in the line
  }
  for (size_t length = strlen(line); length > 0 && smoothTextWidth(*font, line) > w;)
  {
    length--;
    strcpy(line + length, ".."); // replaces the last character that is left
  }
  drawSmoothText(*_tfts, *font, line, (TFT_WIDTH - w) / 2, y, w, color(rgb));
}

#endif // DISPLAY_MODES
