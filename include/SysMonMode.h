#ifndef SYSMON_MODE_H
#define SYSMON_MODE_H

#include "DisplayModes.h"

#ifdef DISPLAY_MODES
/*
 * System monitor: shows the load of a computer (e.g. a Raspberry Pi) that publishes one line per second to
 * <root>/<SYSMON_TOPIC>, as comma-separated numbers:
 *
 *   cpu0,cpu1,cpu2,cpu3,mem,temp,net      e.g. "12,5,3,8,41,52,120"
 *   (CPU load % per core, memory used %, CPU temperature °C, network download KB/s)
 *
 * Tubes 1-4: CPU cores, tube 5: memory, tube 6: temperature (top) and network (bottom).
 * If no data arrives for SYSMON_STALE_SEC seconds, the values show "--".
 */

#ifndef SYSMON_TOPIC
#define SYSMON_TOPIC "sysmon"
#endif
#ifndef SYSMON_STALE_SEC
#define SYSMON_STALE_SEC 5
#endif

class SysMonMode : public DisplayMode
{
public:
  const char *name() const override { return "sysmon"; }
  const char *dataTopic(uint8_t index) const override { return index == 0 ? SYSMON_TOPIC : nullptr; }

  void onData(const char *payload) override;
  void enter() override;
  void loop() override;

private:
  // What is shown: 4 cores, memory, temperature, network.
  static const uint8_t NUM_ITEMS = 7;
  enum item_t
  {
    item_core0,
    item_core1,
    item_core2,
    item_core3,
    item_mem,
    item_temp,
    item_net,
  };

  float _values[NUM_ITEMS] = {};
  uint32_t _lastDataMillis = 0;
  bool _hasData = false;

  // Last drawn state per item, so only changed values are redrawn.
  char _shownText[NUM_ITEMS][8];
  bool _shownStale[NUM_ITEMS];

  bool isStale();
  void formatItem(uint8_t item, bool stale, char *text, size_t text_size, const char **unit, uint32_t *rgb);
  void drawLabels();
  void drawItem(uint8_t item, bool stale, const char *text, const char *unit, uint32_t rgb);
};

#endif // DISPLAY_MODES
#endif // SYSMON_MODE_H
