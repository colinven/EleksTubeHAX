#include "GitHubMode.h"

#ifdef DISPLAY_MODES

#include "Easing.h"
#include "GitHubFonts.h"
#include "GitHubSettings.h"

// Tubes 1-4: one square per day, one column per week, with Sunday at the top.
//
// weekShade() and dayShade() calculate how bright a day should be right now. updateActivity() compares that with what
// is on the displays and draws the days that changed. All effects are in these two formulas: the build-up, the
// shimmer, the ripple of a new commit, the breathing of today, and the twinkles.

// Twinkle by activity level 0-4. Low levels stay dimmer, so they stay darker than the next level.
static const uint8_t twinkleChance[] = {0, 1, 2, 4, 7};
static const uint8_t twinkleStrength[] = {0, 9, 19, 28, 60};

void GitHubMode::startIntro(uint32_t now)
{
  _introPending = false;
  _introStartMillis = now;
  _shimmerStartMillis = now;
}

void GitHubMode::drawActivityTube(uint8_t tube, uint32_t now)
{
  drawLine(_data.labels[tube], GITHUB_LABEL_Y, GITHUB_LABEL_RGB);

  const uint8_t firstDay = tube * DAYS_PER_TUBE;
  for (uint8_t day = firstDay; day < firstDay + DAYS_PER_TUBE; day++)
    drawDay(day, dayShade(day, now));
}

// Draws the days whose brightness changed, the biggest change first, until the time budget is used. What is left
// is drawn in the next loop.
void GitHubMode::updateActivity(uint32_t now)
{
  const uint32_t drawStart = millis();
  updateTwinkles(now);

  uint8_t shade[NUM_DAYS];
  for (uint8_t day = 0; day < NUM_DAYS; day++)
  {
    const bool future = _data.days[day] == '-';
    const bool underSquare = _squareFlying && day / DAYS_PER_TUBE == LAST_ACTIVITY_TUBE; // see drawSquareOverActivity()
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
    selectTubeFromLeft(day / DAYS_PER_TUBE);
    drawDay(day, shade[day]);
  } while (millis() - drawStart < GITHUB_DRAW_BUDGET_MS);
}

// ---- Brightness ----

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
  const uint32_t shimmerStart = GITHUB_SHIMMER_EVERY_MS - GITHUB_SHIMMER_MS;
  if (shimmerTime >= shimmerStart)
  {
    const float way = progress(shimmerTime, shimmerStart, GITHUB_SHIMMER_MS);
    const float center = -GITHUB_SHIMMER_WEEKS + way * (NUM_WEEKS - 1 + 2 * GITHUB_SHIMMER_WEEKS);
    light = GITHUB_SHIMMER_STRENGTH * bump(week - center, GITHUB_SHIMMER_WEEKS);
  }

  // Ripple of a new commit, right to left. It starts when the flying square lands on today.
  uint32_t sinceLanding;
  if (commitLanded(now, sinceLanding))
  {
    const float center = NUM_WEEKS - NUM_WEEKS * float(sinceLanding) / GITHUB_RIPPLE_MS;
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
    uint32_t sinceLanding;
    if (commitLanded(now, sinceLanding) && sinceLanding < GITHUB_FLASH_MS * GITHUB_FLASH_COUNT)
      light = fmaxf(light, GITHUB_FLASH_STRENGTH * wave(sinceLanding + GITHUB_FLASH_MS / 2, GITHUB_FLASH_MS)); // bright at once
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

// ---- Drawing a day ----

int16_t GitHubMode::dayX(uint8_t day)
{
  const int16_t left = (TFT_WIDTH - (WEEKS_PER_TUBE * GITHUB_PITCH - GITHUB_GAP)) / 2;
  return left + day / DAYS_PER_WEEK % WEEKS_PER_TUBE * GITHUB_PITCH;
}

int16_t GitHubMode::dayY(uint8_t day)
{
  return GITHUB_GRID_Y + day % DAYS_PER_WEEK * GITHUB_PITCH;
}

// 24-bit color of a day that is not in the future.
uint32_t GitHubMode::dayColor(uint8_t day, uint8_t shade) const
{
  const uint32_t rgb = _data.colors[_data.days[day] - '0'];
  const uint32_t lightRgb = blend(brightestColor(), 0xFFFFFF, 50); // keeps the light in the palette
  return shade < SHADE_NORMAL ? dimmed(rgb, shade) : blend(rgb, lightRgb, shade - SHADE_NORMAL);
}

// Drawn over the old square without clearing it first, so there is no flicker.
void GitHubMode::drawDay(uint8_t day, uint8_t shade)
{
  _shownShade[day] = shade;
  if (_data.days[day] == '-')
    return; // future

  const int16_t size = GITHUB_DAY_SIZE;
  const int16_t x = dayX(day);
  const int16_t y = dayY(day);
  const uint16_t fill = color(dayColor(day, shade));
  if (day != _data.today)
  {
    _tfts->fillRoundRect(x, y, size, size, GITHUB_CORNER_RADIUS, fill);
    return;
  }

  // Today: an outline, 2 pixels wide, that only changes during the build-up. The fill stays inside of it.
  const uint16_t outline = color(dimmed(GITHUB_TODAY_RGB, min(shade, uint8_t(SHADE_NORMAL))));
  _tfts->fillRect(x + 2, y + 2, size - 4, size - 4, fill);
  _tfts->drawRoundRect(x, y, size, size, GITHUB_CORNER_RADIUS, outline);
  _tfts->drawRoundRect(x + 1, y + 1, size - 2, size - 2, GITHUB_CORNER_RADIUS, outline);
}

#endif // DISPLAY_MODES
