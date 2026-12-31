#ifndef DISPLAY_MODES_H
#define DISPLAY_MODES_H

#include "GLOBAL_DEFINES.h"

#ifdef DISPLAY_MODES
/*
 * Display modes: alternative screens next to the normal clock (system monitor, ...).
 *
 * Mode 0 is always the clock itself (drawn by main.cpp). While any other mode is active it owns the six
 * displays: the clock redraw and the menu are paused, and the mode draws whatever it wants.
 *
 * Switching: hold POWER (clocks with a power button) or publish to <root>/<device>/mode/set with a mode
 * name ("clock", "sysmon", ...) or "next". The active mode is reported on <root>/<device>/mode.
 *
 * Data: each mode can name data topics relative to MQTT_ROOT_TOPIC (e.g. "sysmon" -> "<root>/sysmon").
 * Data topics are not per device, so one data source can feed several clocks.
 *
 * Adding a mode: derive from DisplayMode, then add one line to DisplayModeManager::begin() in DisplayModes.cpp.
 */

#include "TFTs.h"

class DisplayMode
{
public:
  virtual ~DisplayMode() {}

  virtual const char *name() const = 0;                 // used in mode/set and the mode report, lower case, no spaces
  // Data topics, relative to MQTT_ROOT_TOPIC: index 0, 1, ... until nullptr.
  virtual const char *dataTopic(uint8_t index) const { (void)index; return nullptr; }

  // Called in the MQTT callback: only parse and store, never draw here.
  // Override one of these two:
  // - onData():    short text, already NUL-terminated (up to MAX_TEXT_PAYLOAD characters, longer text is cut off).
  // - onPayload(): the raw bytes, for long or binary payloads. They are NOT NUL-terminated and are only valid
  //                during the call (they sit in the MQTT client's buffer), so copy what you want to keep.
  static const size_t MAX_TEXT_PAYLOAD = 255;
  virtual void onData(const char *payload) { (void)payload; }
  virtual void onPayload(uint8_t topicIndex, const uint8_t *payload, size_t length); // default: makes the text copy and calls onData()

  virtual void enter() = 0; // the displays are ours: draw everything (also called again for a full redraw)
  virtual void exit() {}    // the displays are given back
  virtual void loop() = 0;  // called every main loop while active and the displays are on; keep it short

protected:
  TFTs *_tfts = nullptr;
  friend class DisplayModeManager;

  // Select one tube for drawing (handles the shift register, direct GPIO and I2C expander variants).
  void selectTube(uint8_t digit);
  // Black on all six tubes.
  void clearAllTubes();
  // 24-bit RGB -> RGB565, scaled by the current brightness on clocks without hardware dimming.
  uint16_t color(uint32_t rgb);
};

class DisplayModeManager
{
public:
  static const uint8_t MAX_MODES = 8; // including the clock

  void begin(TFTs *tfts); // registers all modes; call before MQTTStart() so their topics get subscribed
  void loop(bool paused); // paused = something else (the alarm countdown) owns the displays right now

  void next();                      // switch to the next mode (button)
  void request(const char *name);   // switch by name or "next" (MQTT), applied in loop()
  bool handleData(const char *topic, const uint8_t *payload, size_t length); // topic relative to MQTT_ROOT_TOPIC; true if a mode took it

  bool isActive() const { return _current != 0; } // a mode other than the clock owns the displays
  const char *currentName() const;
  uint8_t count() const { return _count; }
  const char *dataTopicAt(uint8_t mode, uint8_t index) const; // nullptr after the last topic, and for the clock

  // True once after switching back to the clock: the caller redraws the clock.
  bool clockRedrawNeeded()
  {
    bool redraw = _redrawClock;
    _redrawClock = false;
    return redraw;
  }

private:
  TFTs *_tfts = nullptr;
  DisplayMode *_modes[MAX_MODES] = {}; // index 0 = clock (nullptr)
  uint8_t _count = 1;
  uint8_t _current = 0;

  char _requested[16] = ""; // pending mode/set from MQTT
  bool _needsEnter = false; // active mode must draw everything on the next chance
  bool _wasPaused = false;
  bool _wasEnabled = true;
  uint8_t _lastDimming = 255;
  bool _redrawClock = false;

  void add(DisplayMode *mode);
  void switchTo(uint8_t index);
};

extern DisplayModeManager displayModes;

#endif // DISPLAY_MODES
#endif // DISPLAY_MODES_H
