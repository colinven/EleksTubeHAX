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
#define GITHUB_GRAPH_LINE_RGB 0x48505A
#define GITHUB_GRAPH_DOT_RGB 0x7D8590
#define GITHUB_REMOVED_RGB 0xF85149 // removed lines; added lines have the brightest activity color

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
#define GITHUB_GRAPH_X 28      // new commit: the main branch
#define GITHUB_GRAPH_SIDE_X 54 // and the side branch
#define GITHUB_GRAPH_W 64      // the graph is drawn from x = 0 to here
#define GITHUB_GRAPH_LINE_W 3
#define GITHUB_GRAPH_DOT_R 5    // old commits
#define GITHUB_GRAPH_COMMIT_R 9 // the new commit
#define GITHUB_GRAPH_RING_R 24  // of the rings around it
#define GITHUB_GRAPH_TOP 22     // y of the new commit
#define GITHUB_GRAPH_ZOOM_TOP 14     // the same after zooming in
#define GITHUB_GRAPH_ZOOM_BOTTOM 105 // where the graph would end then,
#define GITHUB_GRAPH_ZOOM_END 56     // but it is cut off here, to make room for the text
#define GITHUB_GRAPH_NO_DIFF_END 106 // the same without changed lines
#define GITHUB_GRAPH_FADE_H 16       // it gets darker towards the end
#define GITHUB_DIFF_Y 58
#define GITHUB_DIFF_LINE_H 22
#define GITHUB_DIFF_FONT captionFont
#define GITHUB_DIFF_BAR_Y 104
#define GITHUB_DIFF_BAR_H 5
#define GITHUB_COMMIT_CAPTION_Y 114
#else // 135 x 240
#define GITHUB_LINE_H 25 // from one line of text to the next
#define GITHUB_PITCH 30
#define GITHUB_GAP 3
#define GITHUB_GRID_Y 30
#define GITHUB_LABEL_Y 4
#define GITHUB_AVATAR_SIZE 128
#define GITHUB_USER_Y 146
#define GITHUB_LOGO_Y 184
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
#define GITHUB_GRAPH_X 48
#define GITHUB_GRAPH_SIDE_X 88
#define GITHUB_GRAPH_W 99
#define GITHUB_GRAPH_LINE_W 5
#define GITHUB_GRAPH_DOT_R 8
#define GITHUB_GRAPH_COMMIT_R 14
#define GITHUB_GRAPH_RING_R 38
#define GITHUB_GRAPH_TOP 34
#define GITHUB_GRAPH_ZOOM_TOP 22
#define GITHUB_GRAPH_ZOOM_BOTTOM 175
#define GITHUB_GRAPH_ZOOM_END 94
#define GITHUB_GRAPH_NO_DIFF_END 178
#define GITHUB_GRAPH_FADE_H 26
#define GITHUB_DIFF_Y 99
#define GITHUB_DIFF_LINE_H 32
#define GITHUB_DIFF_FONT diffFont
#define GITHUB_DIFF_BAR_Y 168
#define GITHUB_DIFF_BAR_H 8
#define GITHUB_COMMIT_CAPTION_Y 186
#endif
#define GITHUB_ACTIVITY_CORNER_RADIUS 3
#define GITHUB_TUBE_GAP 12 // between two displays, for the square that flies across
#define GITHUB_DIFF_BAR_MARGIN 8
#define GITHUB_DIFF_BAR_GAP 3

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
// New commit: when each part of the scene starts, counted from the arrival of the message, and how long it takes.
#define GITHUB_COMMIT_STAT_FADE_MS 300
#define GITHUB_COMMIT_GRAPH_AT_MS 350 // the graph draws itself
#define GITHUB_COMMIT_GRAPH_MS 1150
#define GITHUB_COMMIT_POP_AT_MS 1500 // the new commit appears
#define GITHUB_COMMIT_POP_MS 350
#define GITHUB_COMMIT_RING_MS 900
#define GITHUB_COMMIT_RING_EVERY_MS 2600
#define GITHUB_COMMIT_FLY_AT_MS 2000 // a square flies to today
#define GITHUB_COMMIT_LAND_AT_MS 2600 // and starts the ripple
#define GITHUB_COMMIT_ZOOM_AT_MS 2700
#define GITHUB_COMMIT_ZOOM_MS 700
#define GITHUB_COMMIT_DIFF_AT_MS 3200
#define GITHUB_COMMIT_DIFF_MS 1100
#define GITHUB_COMMIT_REPO_AT_MS 3700
#define GITHUB_COMMIT_NOW_AT_MS 3900
#define GITHUB_COMMIT_TEXT_FADE_MS 350
#define GITHUB_COMMIT_FADE_OUT_AT_MS 11500
#define GITHUB_COMMIT_END_MS 12000
#define GITHUB_COMMIT_TRAIL 6     // pictures of the flying square, including itself
#define GITHUB_COMMIT_TRAIL_MS 22 // from one to the next
#define GITHUB_REPO_SLIDE_MS_PER_PIXEL 28 // a long name slides from side to side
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

// Fast at first, then slower. time and result: 0 to 1.
static float easeOut(float time)
{
  const float left = 1.0f - constrain(time, 0.0f, 1.0f);
  return 1.0f - left * left * left;
}

// Slow at both ends. time and result: 0 to 1.
static float easeInOut(float time)
{
  time = constrain(time, 0.0f, 1.0f);
  return time * time * (3.0f - 2.0f * time);
}

// Goes a little too far, then settles. time and result: 0 to 1.
static float easeOvershoot(float time)
{
  const float left = constrain(time, 0.0f, 1.0f) - 1.0f;
  return 1.0f + 2.7f * left * left * left + 1.7f * left * left;
}

// "1284", or "1,284" with commas.
static void formatNumber(char *text, size_t text_size, uint64_t number, bool commas)
{
  // Digits from right to left.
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

// How much of a part of the scene is over: 0 before it starts, 1 when it is complete.
static float progress(uint32_t time, uint32_t start, uint32_t duration)
{
  return time <= start ? 0.0f : fminf(float(time - start) / duration, 1.0f);
}

// ---- Shapes with smooth edges ----
// They add one row of a shape to a row of 24-bit pixels in memory. So shapes can overlap and move without flicker:
// each pixel is sent to the display once, when the row is complete.

// cover: how much of the pixel is inside of the shape, 0 to 1.
static void addPixel(uint32_t &pixel, uint32_t rgb, float cover)
{
  if (cover > 0.0f)
    pixel = blend(pixel, rgb, uint8_t(fminf(cover, 1.0f) * 100.0f));
}

// y: distance of this row from the center.
static void addDot(uint32_t *row, int16_t w, float centerX, float y, float radius, uint32_t rgb)
{
  const float square = (radius + 1) * (radius + 1) - y * y;
  if (radius <= 0.0f || square <= 0.0f)
    return;
  const float half = sqrtf(square);
  const int16_t end = min(int16_t(centerX + half), int16_t(w - 1));
  for (int16_t x = max(int16_t(centerX - half), int16_t(0)); x <= end; x++)
    addPixel(row[x], rgb, radius + 0.5f - sqrtf((x - centerX) * (x - centerX) + y * y));
}

// strength: 0 to 1
static void addRing(uint32_t *row, int16_t w, float centerX, float y, float radius, float width, uint32_t rgb, float strength)
{
  const float outerSquare = (radius + 1) * (radius + 1) - y * y;
  if (outerSquare <= 0.0f)
    return;
  const float half = sqrtf(outerSquare);
  const float inner = radius - width;
  const float innerSquare = inner > 1.0f ? (inner - 1) * (inner - 1) - y * y : 0.0f;
  const float hole = innerSquare > 0.0f ? sqrtf(innerSquare) : 0.0f; // nothing to draw in there
  const int16_t end = min(int16_t(centerX + half), int16_t(w - 1));
  for (int16_t x = max(int16_t(centerX - half), int16_t(0)); x <= end; x++)
  {
    if (fabsf(x - centerX) < hole - 1.0f)
    {
      x = int16_t(centerX + hole) - 1; // jump to the right side
      continue;
    }
    const float distance = sqrtf((x - centerX) * (x - centerX) + y * y);
    addPixel(row[x], rgb, constrain(min(radius - distance, distance - inner) + 0.5f, 0.0f, 1.0f) * strength);
  }
}

// A box with round corners. y: distance of this row from the center.
static void addBox(uint32_t *row, int16_t w, float centerX, float y, float halfW, float halfH, uint32_t rgb, float strength = 1.0f)
{
  const float radius = GITHUB_ACTIVITY_CORNER_RADIUS;
  const float cornerY = fmaxf(fabsf(y) - (halfH - radius), 0.0f);
  if (cornerY > radius + 1.0f)
    return;
  const int16_t end = min(int16_t(centerX + halfW + 1), int16_t(w - 1));
  for (int16_t x = max(int16_t(centerX - halfW - 1), int16_t(0)); x <= end; x++)
  {
    const float cornerX = fmaxf(fabsf(x - centerX) - (halfW - radius), 0.0f);
    addPixel(row[x], rgb, constrain(radius + 0.5f - sqrtf(cornerX * cornerX + cornerY * cornerY), 0.0f, 1.0f) * strength);
  }
}

// A line from top to bottom. slope: how far it moves to the side from one row to the next.
static void addLine(uint32_t *row, int16_t w, float centerX, float slope, float width, uint32_t rgb)
{
  const float narrow = 1.0f / sqrtf(1.0f + slope * slope); // a slanted line is wider within a row
  const float half = (width / 2 + 0.5f) / narrow;
  const int16_t end = min(int16_t(centerX + half + 1), int16_t(w - 1));
  for (int16_t x = max(int16_t(centerX - half), int16_t(0)); x <= end; x++)
    addPixel(row[x], rgb, width / 2 + 0.5f - fabsf(x - centerX) * narrow);
}

// Sends a finished row to the selected tube.
static void pushRow(TFTs &tfts, int16_t x, int16_t y, uint16_t *line, int16_t w)
{
  tfts.startWrite();
  tfts.setAddrWindow(x, y, w, 1);
  tfts.pushColors(line, w, true);
  tfts.endWrite();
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

const char *GitHubMode::parseCommit(const uint8_t *payload, size_t length, Commit &commit)
{
  JsonDocument doc;
  const DeserializationError error = deserializeJson(doc, payload, length);
  if (error)
    return error.c_str();

  if (!copyText(commit.repo, sizeof(commit.repo), doc["repo"]))
    return "repo";

  commit.hasDiff = !doc["added"].isNull() || !doc["removed"].isNull();
  if (commit.hasDiff)
  {
    const int32_t added = doc["added"] | -1;
    const int32_t removed = doc["removed"] | -1;
    if (added < 0 || added > MAX_DIFF || removed < 0 || removed > MAX_DIFF)
      return "added or removed";
    commit.added = added;
    commit.removed = removed;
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

void GitHubMode::onCommitMessage(const uint8_t *payload, size_t length)
{
  if (!_active || !_hasData)
    return; // only celebrated while it can be seen

  Commit commit = {};
  const char *problem = parseCommit(payload, length, commit);
  if (problem)
  {
    Serial.printf("WARNING: github commit ignored (%u bytes), problem: %s\n", unsigned(length), problem);
    return;
  }
  _commit = commit;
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

  // Ripple of a new commit, right to left. It starts when the flying square lands on today.
  const uint32_t celebrationTime = now - _celebrationStartMillis;
  if (_celebrating && celebrationTime >= GITHUB_COMMIT_LAND_AT_MS)
  {
    const float center = NUM_WEEKS - NUM_WEEKS * float(celebrationTime - GITHUB_COMMIT_LAND_AT_MS) / GITHUB_RIPPLE_MS;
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
  { // breathes, or flashes when a new commit lands on it
    light = GITHUB_PULSE_STRENGTH * wave(now - _introStartMillis, GITHUB_PULSE_MS);
    const uint32_t celebrationTime = now - _celebrationStartMillis;
    if (_celebrating && celebrationTime >= GITHUB_COMMIT_LAND_AT_MS)
    {
      const uint32_t flashTime = celebrationTime - GITHUB_COMMIT_LAND_AT_MS;
      if (flashTime < GITHUB_FLASH_MS * GITHUB_FLASH_COUNT)
        light = fmaxf(light, GITHUB_FLASH_STRENGTH * wave(flashTime + GITHUB_FLASH_MS / 2, GITHUB_FLASH_MS)); // bright at once
    }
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
  {
    const bool future = _data.days[day] == '-';
    const bool underSquare = _squareFlying && day / DAYS_PER_TUBE == NUM_ACTIVITY_TUBES - 1; // drawn with the square
    shade[day] = future || underSquare ? _shownShade[day] : dayShade(day, now);
  }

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
  if (_squareFlying)
    drawSquareOverActivity(0, false);
  // A second commit starts again with the graph: there is no stat to fade out.
  _celebrationStartMillis = _celebrating ? now - GITHUB_COMMIT_GRAPH_AT_MS : now;
  _celebrating = true;
  _shimmerStartMillis = now; // a full period until the next shimmer, so it does not cross the ripple
  _statFadeStart = _shownStatFade;
  _graphStarted = false;
}

// Like the stats: each part of the scene is a formula of the time, and only what changed is drawn.
void GitHubMode::updateCelebration(uint32_t now)
{
  const uint32_t time = now - _celebrationStartMillis;
  if (time >= GITHUB_COMMIT_END_MS)
  {
    endCelebration(now);
    return;
  }

  if (time < GITHUB_COMMIT_GRAPH_AT_MS)
  { // the current stat fades out
    const float left = 1.0f - progress(time, 0, GITHUB_COMMIT_STAT_FADE_MS);
    drawStatsLabel(100 * left);
    if (uint8_t(_statFadeStart * left) != _shownStatFade)
      drawStat(_shownStatTime, _shownStatValue, _statFadeStart * left);
    return;
  }

  if (!_graphStarted)
    startGraph();
  selectTube(tubes[NUM_ACTIVITY_TUBES]);
  drawGraph(time, 100 - uint8_t(100 * easeInOut(progress(time, GITHUB_COMMIT_FADE_OUT_AT_MS, GITHUB_COMMIT_END_MS - GITHUB_COMMIT_FADE_OUT_AT_MS))));
  if (_commit.hasDiff)
    drawDiff(time);
  drawCommitCaption(time);

  const bool flying = time >= GITHUB_COMMIT_FLY_AT_MS && time < GITHUB_COMMIT_LAND_AT_MS;
  if ((flying && todayBesideStats()) || _squareFlying)
    drawSquareOverActivity(time, flying);
}

// Gives the tube back to the stats, with the next one.
void GitHubMode::endCelebration(uint32_t now)
{
  _celebrating = false;
  selectTube(tubes[NUM_ACTIVITY_TUBES]);
  _tfts->fillRect(0, 0, TFT_WIDTH, GITHUB_LABEL_Y + captionFont.height, TFT_BLACK); // startStat() clears the rest
  drawStatsLabel();
  _currentStatIndex++; // startStat() goes back to the first one after the last one
  startStat(now);
}

static uint32_t rowChecksum(const uint16_t *line, int16_t w)
{
  uint32_t sum = 2166136261u; // FNV-1a
  for (int16_t i = 0; i < w; i++)
    sum = (sum ^ line[i]) * 16777619u;
  return sum;
}

// Clears the tube, and remembers that all rows are black.
void GitHubMode::startGraph()
{
  _graphStarted = true;
  selectTube(tubes[NUM_ACTIVITY_TUBES]);
  _tfts->fillScreen(TFT_BLACK);

  const uint16_t black[GITHUB_GRAPH_W] = {};
  const uint32_t checksum = rowChecksum(black, GITHUB_GRAPH_W);
  for (uint32_t &row : _shownGraphRows)
    row = checksum;
  _shownGraphEnd = TFT_HEIGHT;
  _shownDiffFade = 0;
  _shownRepoFade = 0;
  _shownNowFade = 0;
  _shownBarWidth = 0;
}

// Makes each row in memory, and sends only the rows that are different from what is shown.
void GitHubMode::drawGraph(uint32_t time, uint8_t fade)
{
  const float zoom = easeInOut(progress(time, GITHUB_COMMIT_ZOOM_AT_MS, GITHUB_COMMIT_ZOOM_MS));
  const int16_t zoomEnd = _commit.hasDiff ? GITHUB_GRAPH_ZOOM_END : GITHUB_GRAPH_NO_DIFF_END;
  const int16_t end = TFT_HEIGHT + (zoomEnd - TFT_HEIGHT) * zoom;
  const float fadeHeight = GITHUB_GRAPH_FADE_H * zoom;

  const int16_t lastEnd = _shownGraphEnd;
  _shownGraphEnd = end;
  for (int16_t y = 0; y < max(end, lastEnd); y++)
  {
    uint32_t row[GITHUB_GRAPH_W] = {};
    uint8_t rowFade = 0;
    if (y < end)
    {
      addGraphRow(row, y, time);
      rowFade = fade * fminf((end - y) / (fadeHeight + 0.01f), 1.0f); // darker towards the end
    }
    addFlyingSquare(row, GITHUB_GRAPH_W, 0, y, time);

    uint16_t line[GITHUB_GRAPH_W];
    for (int16_t x = 0; x < GITHUB_GRAPH_W; x++)
      line[x] = row[x] == 0 ? TFT_BLACK : color(blend(0x000000, row[x], rowFade));
    const uint32_t checksum = rowChecksum(line, GITHUB_GRAPH_W);
    if (checksum == _shownGraphRows[y])
      continue;
    _shownGraphRows[y] = checksum;
    pushRow(*_tfts, 0, y, line, GITHUB_GRAPH_W);
  }
}

// One row of the branches and commits. Positions in the graph: 0 = the new commit, 1 = the bottom.
void GitHubMode::addGraphRow(uint32_t *row, int16_t y, uint32_t time) const
{
  static const float splitAt = 0.80f; // the side branch leaves the main branch
  static const float mergeAt = 0.12f; // and comes back
  static const struct
  {
    bool side;
    float position;
  } oldCommits[] = {{false, 0.93f}, {false, 0.74f}, {false, 0.50f}, {false, 0.24f}, {true, 0.60f}, {true, 0.42f}};

  const float zoom = easeInOut(progress(time, GITHUB_COMMIT_ZOOM_AT_MS, GITHUB_COMMIT_ZOOM_MS));
  const float top = GITHUB_GRAPH_TOP + (GITHUB_GRAPH_ZOOM_TOP - GITHUB_GRAPH_TOP) * zoom;
  const float zoomBottom = _commit.hasDiff ? GITHUB_GRAPH_ZOOM_BOTTOM : TFT_HEIGHT;
  const float height = TFT_HEIGHT + (zoomBottom - TFT_HEIGHT) * zoom - top;
  const float position = (y - top) / height;

  // The graph is drawn from the bottom up to here.
  const float drawn = 1.08f * (1.0f - easeInOut(progress(time, GITHUB_COMMIT_GRAPH_AT_MS, GITHUB_COMMIT_GRAPH_MS)));

  if (position >= drawn && position >= mergeAt && position <= splitAt)
  {
    const bool lower = position > 0.5f;
    const float bend = lower ? (splitAt - position) / 0.16f : (position - mergeAt) / 0.18f;
    const float side = GITHUB_GRAPH_SIDE_X - GITHUB_GRAPH_X;
    const float slope = bend < 1.0f ? side * 6.0f * bend * (1.0f - bend) / ((lower ? 0.16f : 0.18f) * height) : 0.0f;
    addLine(row, GITHUB_GRAPH_W, GITHUB_GRAPH_X + side * easeInOut(bend), slope, GITHUB_GRAPH_LINE_W, _data.colors[2]);
  }
  if (position >= drawn && position >= 0.0f)
    addLine(row, GITHUB_GRAPH_W, GITHUB_GRAPH_X, 0.0f, GITHUB_GRAPH_LINE_W, GITHUB_GRAPH_LINE_RGB);

  for (const auto &commit : oldCommits)
  {
    if (commit.position < drawn)
      continue;
    const float x = commit.side ? GITHUB_GRAPH_SIDE_X : GITHUB_GRAPH_X;
    const float fromCenter = y - (top + commit.position * height);
    const float radius = GITHUB_GRAPH_DOT_R * (1.0f - 0.25f * zoom) * easeOvershoot((commit.position - drawn) / 0.12f);
    addDot(row, GITHUB_GRAPH_W, x, fromCenter, radius + 2, 0x000000);
    addDot(row, GITHUB_GRAPH_W, x, fromCenter, radius, commit.side ? _data.colors[3] : GITHUB_GRAPH_DOT_RGB);
  }

  if (time <= GITHUB_COMMIT_POP_AT_MS)
    return;

  // The new commit: two rings when it appears, then one from time to time.
  const uint32_t popTime = time - GITHUB_COMMIT_POP_AT_MS;
  const uint32_t ringTime = popTime % GITHUB_COMMIT_RING_EVERY_MS;
  const uint32_t green = _data.colors[NUM_LEVELS - 1];
  const uint8_t rings = popTime < GITHUB_COMMIT_RING_EVERY_MS ? 2 : 1;
  for (uint8_t i = 0; i < rings; i++)
  {
    const float ring = progress(ringTime, i * GITHUB_COMMIT_RING_MS / 4, GITHUB_COMMIT_RING_MS);
    if (ring <= 0.0f || ring >= 1.0f)
      continue;
    const float start = GITHUB_GRAPH_RING_R / 4.0f;
    const float radius = start + (GITHUB_GRAPH_RING_R * (1.0f - 0.15f * zoom) - start) * easeOut(ring);
    addRing(row, GITHUB_GRAPH_W, GITHUB_GRAPH_X, y - top, radius, 1.0f + 3.0f * (1.0f - ring), green, (1.0f - ring) * (0.9f - 0.35f * zoom));
  }

  // The dot itself: white at first, then green with a hole.
  const float radius = GITHUB_GRAPH_COMMIT_R * (1.0f - 0.2f * zoom) * easeOvershoot(progress(popTime, 0, GITHUB_COMMIT_POP_MS));
  const uint8_t whiteness = 100 - uint8_t(100 * progress(popTime, 0, 500));
  addDot(row, GITHUB_GRAPH_W, GITHUB_GRAPH_X, y - top, radius + 3, 0x000000);
  addDot(row, GITHUB_GRAPH_W, GITHUB_GRAPH_X, y - top, radius, blend(green, 0xFFFFFF, whiteness));
  addDot(row, GITHUB_GRAPH_W, GITHUB_GRAPH_X, y - top, radius * 0.42f, blend(0x000000, 0xFFFFFF, whiteness));
}

// ---- The square that flies from the new commit to today ----

// x of the first column of the activity
static int16_t gridLeft(uint8_t columns)
{
  return (TFT_WIDTH - (columns * GITHUB_PITCH - GITHUB_GAP)) / 2;
}

// The square only flies to the tube next to the stats. That is where today is, unless the sender counts differently.
bool GitHubMode::todayBesideStats() const
{
  return _data.today / DAYS_PER_TUBE == NUM_ACTIVITY_TUBES - 1;
}

// Adds one row of the square and its trail. left: x of the first pixel of the row, seen from the stats tube.
void GitHubMode::addFlyingSquare(uint32_t *row, int16_t w, int16_t left, int16_t y, uint32_t time) const
{
  if (time < GITHUB_COMMIT_FLY_AT_MS || time >= GITHUB_COMMIT_LAND_AT_MS || !todayBesideStats())
    return;

  for (int8_t i = GITHUB_COMMIT_TRAIL - 1; i >= 0; i--) // the square itself is on top
  {
    float centerX, centerY, half;
    if (!squareAt(time, i, centerX, centerY, half) || fabsf(y - centerY) > half + 1)
      continue;
    const uint32_t green = _data.colors[NUM_LEVELS - 1];
    if (i == 0)
      addBox(row, w, centerX - left, y - centerY, half, half, blend(green, 0xFFFFFF, 60));
    else
      addBox(row, w, centerX - left, y - centerY, half, half, green, 0.45f * (1.0f - float(i) / GITHUB_COMMIT_TRAIL));
  }
}

// Where the square is, seen from the stats tube. i: 0 = now, 1.. = a moment earlier. False if it did not start yet.
bool GitHubMode::squareAt(uint32_t time, uint8_t i, float &centerX, float &centerY, float &half) const
{
  const uint32_t start = GITHUB_COMMIT_FLY_AT_MS + i * GITHUB_COMMIT_TRAIL_MS;
  if (time < start)
    return false;
  const float flight = float(time - start) / (GITHUB_COMMIT_LAND_AT_MS - GITHUB_COMMIT_FLY_AT_MS);
  const float way = flight * flight * (1.6f - 0.6f * flight); // gets faster

  const float size = GITHUB_PITCH - GITHUB_GAP;
  const uint8_t week = _data.today / DAYS_PER_WEEK % WEEKS_PER_TUBE;
  const float todayX = gridLeft(WEEKS_PER_TUBE) + week * GITHUB_PITCH + (size - 1) / 2 - (TFT_WIDTH + GITHUB_TUBE_GAP);
  const float todayY = GITHUB_GRID_Y + _data.today % DAYS_PER_WEEK * GITHUB_PITCH + (size - 1) / 2;
  centerX = GITHUB_GRAPH_X + (todayX - GITHUB_GRAPH_X) * way;
  centerY = GITHUB_GRAPH_TOP + (todayY - GITHUB_GRAPH_TOP) * way - GITHUB_GRAPH_TOP * sinf(float(PI) * way); // in an arc
  half = size * (0.33f + 0.17f * way) * (1.0f - 0.08f * i);
  return true;
}

// Draws the right part of the last activity tube, with the days below the square. visible = false removes the square.
void GitHubMode::drawSquareOverActivity(uint32_t time, bool visible)
{
  const int16_t size = GITHUB_PITCH - GITHUB_GAP;
  const int16_t gridX = gridLeft(WEEKS_PER_TUBE);
  const int16_t left = gridX + _data.today / DAYS_PER_WEEK % WEEKS_PER_TUBE * GITHUB_PITCH;
  const int16_t w = TFT_WIDTH - left;
  const int16_t toStatsTube = TFT_WIDTH + GITHUB_TUBE_GAP;

  // Which rows: those of the square and its trail, now and when they were last drawn.
  int16_t top = TFT_HEIGHT;
  int16_t bottom = 0;
  for (uint8_t i = 0; visible && i < GITHUB_COMMIT_TRAIL; i++)
  {
    float centerX, centerY, half;
    if (!squareAt(time, i, centerX, centerY, half) || centerX - half > -GITHUB_TUBE_GAP)
      continue; // not on this tube yet
    top = min(top, int16_t(centerY - half - 1));
    bottom = max(bottom, int16_t(centerY + half + 2));
  }
  top = max(top, int16_t(GITHUB_GRID_Y)); // keeps the label
  bottom = min(bottom, int16_t(TFT_HEIGHT - 1));
  const int16_t firstRow = _squareFlying ? min(top, _shownSquareTop) : top;
  const int16_t lastRow = _squareFlying ? max(bottom, _shownSquareBottom) : bottom;
  _shownSquareTop = top;
  _shownSquareBottom = bottom;
  if (firstRow > lastRow)
    return;
  _squareFlying = visible;

  const uint8_t firstDay = (NUM_ACTIVITY_TUBES - 1) * DAYS_PER_TUBE;
  selectTube(tubes[NUM_ACTIVITY_TUBES - 1]);
  for (int16_t y = firstRow; y <= lastRow; y++)
  {
    uint32_t row[TFT_WIDTH] = {};
    const uint8_t weekday = (y - GITHUB_GRID_Y) / GITHUB_PITCH;
    for (uint8_t week = 0; week < WEEKS_PER_TUBE && weekday < DAYS_PER_WEEK; week++)
    {
      const uint8_t day = firstDay + week * DAYS_PER_WEEK + weekday;
      const float centerX = gridX + week * GITHUB_PITCH + (size - 1) / 2.0f - left;
      const float fromCenter = y - (GITHUB_GRID_Y + weekday * GITHUB_PITCH + (size - 1) / 2.0f);
      if (_data.days[day] == '-' || centerX < 0)
        continue;
      if (day == _data.today)
        addBox(row, w, centerX, fromCenter, size / 2.0f, size / 2.0f, GITHUB_TODAY_RGB);
      const float half = size / 2.0f - (day == _data.today ? 2 : 0);
      addBox(row, w, centerX, fromCenter, half, half, dayColor(day, _shownShade[day]));
    }
    if (visible)
      addFlyingSquare(row, w, left - toStatsTube, y, time);

    uint16_t line[TFT_WIDTH];
    for (int16_t x = 0; x < w; x++)
      line[x] = color(row[x]);
    pushRow(*_tfts, left, y, line, w);
  }

  if (!visible)
  { // animateActivity() draws these days again, with their exact corners
    for (uint8_t day = firstDay; day < NUM_DAYS; day++)
      _shownShade[day] = SHADE_UNKNOWN;
  }
}

// ---- Text of a new commit ----

// Brightness of a text that fades in at start, and out at the end of the scene, in %.
static uint8_t textFade(uint32_t time, uint32_t start)
{
  const float in = easeInOut(progress(time, start, GITHUB_COMMIT_TEXT_FADE_MS));
  const float out = easeInOut(progress(time, GITHUB_COMMIT_FADE_OUT_AT_MS, GITHUB_COMMIT_END_MS - GITHUB_COMMIT_FADE_OUT_AT_MS));
  return uint8_t(100 * in * (1.0f - out));
}

// "+128", "-34" and a bar that shows the shares. They count up and grow together.
void GitHubMode::drawDiff(uint32_t time)
{
  const uint8_t fade = textFade(time, GITHUB_COMMIT_DIFF_AT_MS);
  const float grown = easeOut(progress(time, GITHUB_COMMIT_DIFF_AT_MS, GITHUB_COMMIT_DIFF_MS));
  const uint32_t green = blend(0x000000, _data.colors[NUM_LEVELS - 1], fade);
  const uint32_t red = blend(0x000000, GITHUB_REMOVED_RGB, fade);
  const bool fadeChanged = fade != _shownDiffFade;
  _shownDiffFade = fade;

  const uint32_t added = _commit.added * grown;
  const uint32_t removed = _commit.removed * grown;
  if (fadeChanged || added != _shownAdded)
    drawDiffNumber('+', added, _commit.added, GITHUB_DIFF_Y, green);
  if (fadeChanged || removed != _shownRemoved)
    drawDiffNumber('-', removed, _commit.removed, GITHUB_DIFF_Y + GITHUB_DIFF_LINE_H, red);
  _shownAdded = added;
  _shownRemoved = removed;

  // The bar. Even a small share stays visible.
  const uint32_t total = _commit.added + _commit.removed;
  const int16_t fullWidth = TFT_WIDTH - 2 * GITHUB_DIFF_BAR_MARGIN;
  const int16_t barWidth = fullWidth * grown;
  if (total == 0 || (!fadeChanged && barWidth == _shownBarWidth))
    return;
  _shownBarWidth = barWidth;
  float share = float(_commit.added) / total;
  if (_commit.added > 0 && _commit.removed > 0)
    share = constrain(share, 0.08f, 0.92f);
  const float gap = _commit.added > 0 && _commit.removed > 0 ? GITHUB_DIFF_BAR_GAP : 0;
  const float greenWidth = (fullWidth - gap) * share * grown;
  const float redWidth = (fullWidth - gap) * (1.0f - share) * grown;
  for (int16_t y = 0; y < GITHUB_DIFF_BAR_H; y++)
  {
    const float fromCenter = y - (GITHUB_DIFF_BAR_H - 1) / 2.0f;
    uint32_t row[TFT_WIDTH] = {};
    if (greenWidth >= 1.0f)
      addBox(row, fullWidth, greenWidth / 2, fromCenter, greenWidth / 2, GITHUB_DIFF_BAR_H / 2.0f, green);
    if (redWidth >= 1.0f)
      addBox(row, fullWidth, greenWidth + gap + redWidth / 2, fromCenter, redWidth / 2, GITHUB_DIFF_BAR_H / 2.0f, red);
    uint16_t line[TFT_WIDTH];
    for (int16_t x = 0; x < fullWidth; x++)
      line[x] = color(row[x]);
    pushRow(*_tfts, GITHUB_DIFF_BAR_MARGIN, GITHUB_DIFF_BAR_Y + y, line, fullWidth);
  }
}

// The font fits the final number, so it does not change while counting.
void GitHubMode::drawDiffNumber(char sign, uint32_t number, uint32_t finalNumber, int16_t y, uint32_t rgb)
{
  char text[16] = {sign};
  formatNumber(text + 1, sizeof(text) - 1, finalNumber, true);
  static const SmoothFont *const fonts[] = {&GITHUB_DIFF_FONT, &captionFont, &smallFont};
  uint8_t i = 0;
  while (i < 2 && smoothTextWidth(*fonts[i], text) > TFT_WIDTH)
    i++;
  const SmoothFont &font = *fonts[i];
  formatNumber(text + 1, sizeof(text) - 1, number, true);
  y += (GITHUB_DIFF_FONT.height - font.height) / 2;
  drawSmoothText(*_tfts, font, text, 0, y, TFT_WIDTH, color(rgb));
}

// The repository and "just now". Always in the normal font, to stay readable: a long name slides from side to side.
void GitHubMode::drawCommitCaption(uint32_t time)
{
  const uint8_t repoFade = textFade(time, GITHUB_COMMIT_REPO_AT_MS);
  const int8_t spacing = smoothTextWidth(captionFont, _commit.repo) > TFT_WIDTH ? -1 : 0; // maybe it just fits then
  const int16_t hidden = smoothTextWidth(captionFont, _commit.repo, spacing) - TFT_WIDTH;
  int16_t shift = 0;
  if (hidden > 0 && time > GITHUB_COMMIT_REPO_AT_MS)
  { // the end of a very long name is reached before the scene ends
    const uint32_t oneWay = constrain(hidden * GITHUB_REPO_SLIDE_MS_PER_PIXEL, 2000, GITHUB_COMMIT_FADE_OUT_AT_MS - GITHUB_COMMIT_REPO_AT_MS - 500);
    shift = hidden * (0.5f - wave(time - GITHUB_COMMIT_REPO_AT_MS, 2 * oneWay));
  }
  if (repoFade != _shownRepoFade || (repoFade > 0 && shift != _shownRepoShift))
    drawSmoothText(*_tfts, captionFont, _commit.repo, 0, GITHUB_COMMIT_CAPTION_Y, TFT_WIDTH, color(blend(0x000000, GITHUB_CAPTION_RGB, repoFade)), shift, spacing);
  _shownRepoFade = repoFade;
  _shownRepoShift = shift;

  const uint8_t nowFade = textFade(time, GITHUB_COMMIT_NOW_AT_MS);
  if (nowFade != _shownNowFade)
    drawSmoothText(*_tfts, captionFont, "just now", 0, GITHUB_COMMIT_CAPTION_Y + GITHUB_LINE_H, TFT_WIDTH, color(blend(0x000000, GITHUB_LABEL_RGB, nowFade)));
  _shownNowFade = nowFade;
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
  const int16_t top = GITHUB_LABEL_Y + captionFont.height; // keeps the label
  _tfts->fillRect(0, top, TFT_WIDTH, TFT_HEIGHT - top, TFT_BLACK);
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
  formatNumber(text, text_size, uint64_t(target * progress), commas);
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

  drawStat(animation, value, fade);
}

// Draws what changed of the current stat. animation: time in the animation of the bars or the ring.
void GitHubMode::drawStat(uint16_t animation, const char *value, uint8_t fade)
{
  const Stat &stat = _data.stats[_currentStatIndex];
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
  if (value != _shownStatValue)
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

// 24-bit color of a day that is not in the future.
uint32_t GitHubMode::dayColor(uint8_t day, uint8_t shade) const
{
  const uint32_t rgb = _data.colors[_data.days[day] - '0'];
  const uint32_t lightRgb = blend(_data.colors[NUM_LEVELS - 1], 0xFFFFFF, 50); // keeps the light in the palette
  return shade < SHADE_NORMAL ? blend(0x000000, rgb, shade) : blend(rgb, lightRgb, shade - SHADE_NORMAL);
}

// One square. Drawn over the old one without clearing first (no flicker).
void GitHubMode::drawDay(uint8_t day, uint8_t shade)
{
  _shownShade[day] = shade;
  if (_data.days[day] == '-')
    return; // future

  const int16_t size = GITHUB_PITCH - GITHUB_GAP;
  const int16_t x = gridLeft(WEEKS_PER_TUBE) + (day / DAYS_PER_WEEK % WEEKS_PER_TUBE) * GITHUB_PITCH;
  const int16_t y = GITHUB_GRID_Y + (day % DAYS_PER_WEEK) * GITHUB_PITCH;

  const uint16_t fill = color(dayColor(day, shade));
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

void GitHubMode::drawStatsLabel(uint8_t fade)
{
  selectTube(tubes[NUM_ACTIVITY_TUBES]);
  drawFittedText(statsLabel, GITHUB_LABEL_Y, blend(0x000000, GITHUB_LABEL_RGB, fade));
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
