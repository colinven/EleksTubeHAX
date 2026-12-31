#include "DisplayModes.h"

#ifdef DISPLAY_MODES

#include "GitHubMode.h"
#include "SysMonMode.h"

DisplayModeManager displayModes;

// ---- DisplayMode data ----

void DisplayMode::onPayload(uint8_t topicIndex, const uint8_t *payload, size_t length)
{
  (void)topicIndex;
  char text[MAX_TEXT_PAYLOAD + 1];
  if (length > MAX_TEXT_PAYLOAD)
  {
    Serial.printf("WARNING: Payload for display mode \"%s\" too long, truncated!\n", name());
    length = MAX_TEXT_PAYLOAD;
  }
  memcpy(text, payload, length);
  text[length] = '\0';
  onData(text);
}

// ---- DisplayMode helpers ----

void DisplayMode::selectTube(uint8_t digit)
{
#ifdef CS_DIRECT_GPIO
  _tfts->chip_select.disableAllCSPins(); // setDigit() only releases the previously selected tube
#endif
  _tfts->chip_select.setDigit(digit);
}

void DisplayMode::clearAllTubes()
{
#if defined(HARDWARE_MARVELTUBESMINI_CLOCK)
  // The I2C expander selects one display at a time.
  for (uint8_t digit = 0; digit < NUM_DIGITS; digit++)
  {
    selectTube(digit);
    _tfts->fillScreen(TFT_BLACK);
  }
#else
  _tfts->chip_select.setAll();
  _tfts->fillScreen(TFT_BLACK);
#ifdef CS_DIRECT_GPIO
  _tfts->chip_select.disableAllCSPins();
#endif
#endif
}

uint16_t DisplayMode::color(uint32_t rgb)
{
  uint8_t r = (rgb >> 16) & 0xFF;
  uint8_t g = (rgb >> 8) & 0xFF;
  uint8_t b = rgb & 0xFF;
#if !defined(HARDWARE_MARVELTUBESMINI_CLOCK) && !defined(DIM_WITH_ENABLE_PIN_PWM)
  // No hardware dimming: the clock dims its images in software, so dim our colors the same way.
  uint16_t dim = _tfts->dimming;
  r = (r * dim) / 255;
  g = (g * dim) / 255;
  b = (b * dim) / 255;
#endif
  return _tfts->color565(r, g, b);
}

// ---- DisplayModeManager ----

void DisplayModeManager::begin(TFTs *tfts)
{
  _tfts = tfts;
  _lastDimming = tfts->dimming;

  // All available modes, in button order after the clock. New modes go here.
  static SysMonMode sysmon;
  add(&sysmon);
  static GitHubMode github;
  add(&github);
}

void DisplayModeManager::add(DisplayMode *mode)
{
  if (_count >= MAX_MODES)
  {
    Serial.printf("WARNING: Too many display modes, \"%s\" ignored.\n", mode->name());
    return;
  }
  mode->_tfts = _tfts;
  _modes[_count++] = mode;
}

const char *DisplayModeManager::currentName() const
{
  return _current == 0 ? "clock" : _modes[_current]->name();
}

const char *DisplayModeManager::dataTopicAt(uint8_t mode, uint8_t index) const
{
  if (mode == 0 || mode >= _count)
    return nullptr;
  return _modes[mode]->dataTopic(index);
}

void DisplayModeManager::next()
{
  switchTo((_current + 1) % _count);
}

void DisplayModeManager::request(const char *name)
{
  strncpy(_requested, name, sizeof(_requested) - 1);
  _requested[sizeof(_requested) - 1] = '\0';
}

bool DisplayModeManager::handleData(const char *topic, const uint8_t *payload, size_t length)
{
  for (uint8_t i = 1; i < _count; i++)
  {
    const char *t;
    for (uint8_t n = 0; (t = _modes[i]->dataTopic(n)) != nullptr; n++)
    {
      if (strcmp(topic, t) == 0)
      {
        _modes[i]->onPayload(n, payload, length); // also when not active, so the values are fresh when it is shown
        return true;
      }
    }
  }
  return false;
}

void DisplayModeManager::switchTo(uint8_t index)
{
  if (index == _current || index >= _count)
    return;

  if (_current != 0)
    _modes[_current]->exit();

  _current = index;
  Serial.printf("Display mode: %s\n", currentName());

  if (_current == 0)
  {
    _needsEnter = false;
    _redrawClock = true; // main loop redraws the clock
  }
  else
  {
    _needsEnter = true; // drawn in loop(), once the displays are free and on
  }
}

void DisplayModeManager::loop(bool paused)
{
  // Apply a pending mode/set from MQTT.
  if (_requested[0] != '\0')
  {
    if (strcmp(_requested, "next") == 0)
    {
      next();
    }
    else
    {
      uint8_t found = 255;
      for (uint8_t i = 0; i < _count; i++)
      {
        const char *n = (i == 0) ? "clock" : _modes[i]->name();
        if (strcmp(_requested, n) == 0)
          found = i;
      }
      if (found == 255)
        Serial.printf("WARNING: Unknown display mode \"%s\".\n", _requested);
      else
        switchTo(found);
    }
    _requested[0] = '\0';
  }

  const bool enabled = _tfts->isEnabled();
  const bool dimmingChanged = (_tfts->dimming != _lastDimming);
  _lastDimming = _tfts->dimming;

  if (_current != 0)
  {
    // Full redraw when the displays come back: after the countdown, after power on, or after a brightness
    // change on clocks that dim in software (their colors are scaled at drawing time).
    if (_wasPaused && !paused)
      _needsEnter = true;
    if (enabled && !_wasEnabled)
      _needsEnter = true;
#if !defined(HARDWARE_MARVELTUBESMINI_CLOCK) && !defined(DIM_WITH_ENABLE_PIN_PWM)
    if (dimmingChanged)
      _needsEnter = true;
#else
    (void)dimmingChanged;
#endif

    if (!paused && enabled)
    {
      if (_needsEnter)
      {
        _needsEnter = false;
        _modes[_current]->enter();
      }
      else
      {
        _modes[_current]->loop();
      }
    }
  }

  _wasPaused = paused;
  _wasEnabled = enabled;
}

#endif // DISPLAY_MODES
