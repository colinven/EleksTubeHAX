#include "SysMonMode.h"

#ifdef DISPLAY_MODES

// ---- Colors (24-bit RGB) ----
#define SYSMON_LABEL_RGB 0x909090
#define SYSMON_STALE_RGB 0x505050
#define SYSMON_BAR_EMPTY_RGB 0x202020
#define SYSMON_OK_RGB 0x20D040   // green
#define SYSMON_WARN_RGB 0xFFA000 // amber
#define SYSMON_HIGH_RGB 0xFF3030 // red
#define SYSMON_NET_RGB 0x30B0FF  // blue

// Thresholds: below WARN is green, below HIGH amber, else red.
#define SYSMON_LOAD_WARN 50 // CPU and memory, %
#define SYSMON_LOAD_HIGH 80
#define SYSMON_TEMP_WARN 60 // °C (the Raspberry Pi 5 starts throttling at 85 °C)
#define SYSMON_TEMP_HIGH 75

// ---- Layout (pixels, portrait display) ----
#ifdef DISPLAY_SMALL // 80 x 160
#define SYSMON_LABEL_FONT 2
#define SYSMON_VALUE_FONT 4
#define SYSMON_UNIT_FONT 2
#define SYSMON_LABEL_Y 2
#define SYSMON_VALUE_Y 22
#define SYSMON_VALUE_H 26
#define SYSMON_BAR_TOP 58
#define SYSMON_BAR_W 40
#define SYSMON_HALF_LABEL_Y 2 // tube 6, relative to the top of each half
#define SYSMON_HALF_VALUE_Y 20
#define SYSMON_HALF_UNIT_Y 50
#else // 135 x 240
#define SYSMON_LABEL_FONT 4
#define SYSMON_VALUE_FONT 7 // 7-segment, 48 pixels high, digits and '.' only
#define SYSMON_UNIT_FONT 2
#define SYSMON_LABEL_Y 6
#define SYSMON_VALUE_Y 40
#define SYSMON_VALUE_H 48
#define SYSMON_BAR_TOP 104
#define SYSMON_BAR_W 60
#define SYSMON_HALF_LABEL_Y 6
#define SYSMON_HALF_VALUE_Y 38
#define SYSMON_HALF_UNIT_Y 92
#endif
#define SYSMON_BAR_BOTTOM (TFT_HEIGHT - 8)
#define SYSMON_STALE_FONT 4 // the 7-segment font has no '-'

// Tube of each item, left to right (the constants take care of clocks with reversed digit order).
static const uint8_t itemTube[] = {HOURS_TENS, HOURS_ONES, MINUTES_TENS, MINUTES_ONES, SECONDS_TENS, SECONDS_ONES, SECONDS_ONES};
static const char *const itemLabel[] = {"CPU 0", "CPU 1", "CPU 2", "CPU 3", "MEM", "TEMP", "NET"};

// Payload: "cpu0,cpu1,cpu2,cpu3,mem,temp,net" (integers or decimals).
void SysMonMode::onData(const char *payload)
{
  float values[NUM_ITEMS];
  uint8_t n = 0;
  const char *p = payload;
  while (n < NUM_ITEMS)
  {
    char *end;
    values[n] = strtof(p, &end);
    if (end == p)
      break; // not a number
    n++;
    p = end;
    while (*p == ' ')
      p++;
    if (*p != ',')
      break;
    p++;
  }
  if (n != NUM_ITEMS)
  {
    Serial.printf("WARNING: sysmon payload ignored, %u of %u values: \"%s\"\n", n, NUM_ITEMS, payload);
    return;
  }
  memcpy(_values, values, sizeof(_values));
  _lastDataMillis = millis();
  _hasData = true;
}

bool SysMonMode::isStale()
{
  return !_hasData || (millis() - _lastDataMillis) > (SYSMON_STALE_SEC * 1000UL);
}

static uint32_t levelColor(float value, float warn, float high)
{
  if (value < warn)
    return SYSMON_OK_RGB;
  if (value < high)
    return SYSMON_WARN_RGB;
  return SYSMON_HIGH_RGB;
}

// The text, unit and color an item should show right now.
void SysMonMode::formatItem(uint8_t item, bool stale, char *text, size_t text_size, const char **unit, uint32_t *rgb)
{
  float v = _values[item];
  *unit = nullptr;

  if (item == item_temp)
    *unit = "C";
  else if (item == item_net)
    *unit = "KB/s";

  if (stale)
  {
    snprintf(text, text_size, "--");
    *rgb = SYSMON_STALE_RGB;
    return;
  }

  switch (item)
  {
  case item_temp:
    snprintf(text, text_size, "%d", int(v + 0.5f));
    *rgb = levelColor(v, SYSMON_TEMP_WARN, SYSMON_TEMP_HIGH);
    break;

  case item_net:
    *rgb = SYSMON_NET_RGB;
    if (v < 1000)
    {
      snprintf(text, text_size, "%d", int(v + 0.5f));
    }
    else
    { // 3 characters fit the tube: 1.0 .. 9.9, 10 .. 999 MB/s
      float mb = v / 1024.0f;
      *unit = "MB/s";
      if (mb < 9.95f)
        snprintf(text, text_size, "%.1f", mb);
      else
        snprintf(text, text_size, "%d", int(constrain(mb, 0.0f, 999.0f) + 0.5f));
    }
    break;

  default: // CPU cores and memory, %
    v = constrain(v, 0.0f, 100.0f);
    snprintf(text, text_size, "%d", int(v + 0.5f));
    *rgb = levelColor(v, SYSMON_LOAD_WARN, SYSMON_LOAD_HIGH);
    break;
  }
}

void SysMonMode::enter()
{
  clearAllTubes();
  drawLabels();
  for (uint8_t i = 0; i < NUM_ITEMS; i++)
  {
    _shownText[i][0] = '\0'; // nothing drawn yet: loop() draws every item
    _shownStale[i] = false;
  }
}

void SysMonMode::drawLabels()
{
  _tfts->setTextDatum(TC_DATUM);
  _tfts->setTextPadding(0);
  _tfts->setTextColor(color(SYSMON_LABEL_RGB), TFT_BLACK);
  for (uint8_t i = 0; i < NUM_ITEMS; i++)
  {
    selectTube(itemTube[i]);
    int16_t y = SYSMON_LABEL_Y;
    if (i == item_temp)
      y = SYSMON_HALF_LABEL_Y;
    else if (i == item_net)
      y = TFT_HEIGHT / 2 + SYSMON_HALF_LABEL_Y;
    _tfts->drawString(itemLabel[i], TFT_WIDTH / 2, y, SYSMON_LABEL_FONT);
  }
  _tfts->setTextDatum(TL_DATUM);
}

// Draws at most one changed item per call, so each main loop stays short.
void SysMonMode::loop()
{
  const bool stale = isStale();
  for (uint8_t i = 0; i < NUM_ITEMS; i++)
  {
    char text[8];
    const char *unit;
    uint32_t rgb;
    formatItem(i, stale, text, sizeof(text), &unit, &rgb);
    if (stale == _shownStale[i] && strcmp(text, _shownText[i]) == 0)
      continue;

    drawItem(i, stale, text, unit, rgb);
    strcpy(_shownText[i], text);
    _shownStale[i] = stale;
    return;
  }
}

void SysMonMode::drawItem(uint8_t item, bool stale, const char *text, const char *unit, uint32_t rgb)
{
  selectTube(itemTube[item]);

  const bool half = (item == item_temp || item == item_net); // tube 6 is split in two halves
  const int16_t top = (item == item_net) ? TFT_HEIGHT / 2 : 0;
  const int16_t valueY = top + (half ? SYSMON_HALF_VALUE_Y : SYSMON_VALUE_Y);

  // Value. The background color and padding overwrite the old value without clearing first (no flicker).
  // Switching between a value and "--" changes the font, so that clears the area once.
  if (stale != _shownStale[item] || _shownText[item][0] == '\0')
    _tfts->fillRect(0, valueY, TFT_WIDTH, SYSMON_VALUE_H, TFT_BLACK);
  _tfts->setTextDatum(TC_DATUM);
  _tfts->setTextPadding(TFT_WIDTH);
  _tfts->setTextColor(color(rgb), TFT_BLACK);
  _tfts->drawString(text, TFT_WIDTH / 2, valueY, stale ? SYSMON_STALE_FONT : SYSMON_VALUE_FONT);

  if (half)
  {
    // Unit below the value (network switches between KB/s and MB/s).
    _tfts->setTextColor(color(SYSMON_LABEL_RGB), TFT_BLACK);
    _tfts->drawString(unit, TFT_WIDTH / 2, top + SYSMON_HALF_UNIT_Y, SYSMON_UNIT_FONT);
  }
  else
  {
    // Vertical bar: the filled part grows from the bottom, the rest is drawn dark (again: no clearing first).
    const int16_t x = (TFT_WIDTH - SYSMON_BAR_W) / 2;
    const int16_t barH = SYSMON_BAR_BOTTOM - SYSMON_BAR_TOP;
    int16_t filled = stale ? 0 : int16_t(constrain(_values[item], 0.0f, 100.0f) * barH / 100.0f + 0.5f);
    if (filled < barH)
      _tfts->fillRect(x, SYSMON_BAR_TOP, SYSMON_BAR_W, barH - filled, color(SYSMON_BAR_EMPTY_RGB));
    if (filled > 0)
      _tfts->fillRect(x, SYSMON_BAR_BOTTOM - filled, SYSMON_BAR_W, filled, color(rgb));
  }

  _tfts->setTextPadding(0);
  _tfts->setTextDatum(TL_DATUM);
}

#endif // DISPLAY_MODES
