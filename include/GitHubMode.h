#ifndef GITHUB_MODE_H
#define GITHUB_MODE_H

#include "DisplayModes.h"

#ifdef DISPLAY_MODES

#include <ArduinoJson.h>

/*
 * GitHub activity: shows the commit activity, a few stats and the profile of a GitHub account. Account stats
 * rotate at the rate of GITHUB_STAT_ROTATION_SEC. A computer (e.g. a Raspberry Pi) talks to GitHub and
 * publishes one retained JSON message to <root>/<GITHUB_TOPIC>:
 *
 *   {
 *     "user": "octocat",                                  1 to 39 characters
 *     "days": "0012340...",                               112 characters (16 weeks), oldest first, Sunday to
 *                                                         Saturday: activity level 0-4, '-' = future day
 *     "today": 108,                                       index into days, gets an outline
 *     "labels": ["Sep 13", "Oct 11", "Nov 8", "Dec 6"],   above each activity tube
 *     "stats": [ ... ],                                   1 to 6 stats, shown in turn, see below
 *     "colors": ["161b22", "0e4429", "006d32", "26a641", "39d353"]           RGB of level 0-4
 *   }
 *
 * A stat has a value (1 to 11 characters), a caption of 1 or 2 lines (1 to 23 characters each), and a type:
 *
 *   {"type": "number", "value": "69", "caption": ["repositories"]}
 *   {"type": "bars", "value": "1284", "caption": ["contributions", "past year"],
 *    "bars": [64, 81, 120],                               2 to 12 numbers, the largest one fills the height
 *    "ticks": "JFM",                                      optional: one letter below each bar
 *    "highlight": 2}                                      optional: this bar is bright, the others are dark
 *   {"type": "ring", "value": "12", "caption": ["day streak", "best: 40"], "percent": 30}
 *
 * A value of digits (with or without commas) counts up when it appears.
 *
 * Tubes 1-4: activity, tube 5: stats, tube 6: profile.
 * The clock only knows this format, not what it means: labels, stats and colors can be changed by the sender.
 * Messages that do not match are ignored. The last good data stays on the displays, there is no timeout.
 *
 * New commit: publish its age in seconds (e.g. "30") to <root>/<GITHUB_TOPIC>/commit. The stats tube shows it for
 * a few seconds and a ripple runs through the activity. Do NOT retain this message, or the clock celebrates an
 * old commit after every reconnect. It is ignored while another mode is shown.
 *
 * Animation: the brightness of a square depends only on its day and the time (see dayShade()). loop() redraws
 * the squares whose brightness changed, within a small time budget. The stats work the same way (see updateStat()).
 */

#ifndef GITHUB_TOPIC
#define GITHUB_TOPIC "github"
#endif
#ifndef GITHUB_STAT_ROTATION_SEC
#define GITHUB_STAT_ROTATION_SEC 5
#endif

class GitHubMode : public DisplayMode
{
public:
  const char *name() const override { return "github"; }
  const char *dataTopic(uint8_t index) const override;

  void onPayload(uint8_t topicIndex, const uint8_t *payload, size_t length) override;
  void enter() override;
  void exit() override;
  void loop() override;

private:
  static const uint8_t NUM_ACTIVITY_TUBES = 4;
  static const uint8_t WEEKS_PER_TUBE = 4;
  static const uint8_t DAYS_PER_WEEK = 7;
  static const uint8_t NUM_WEEKS = NUM_ACTIVITY_TUBES * WEEKS_PER_TUBE;
  static const uint8_t DAYS_PER_TUBE = WEEKS_PER_TUBE * DAYS_PER_WEEK;
  static const uint8_t NUM_DAYS = NUM_ACTIVITY_TUBES * DAYS_PER_TUBE;
  static const uint8_t NUM_LEVELS = 5;
  static const uint8_t MAX_STATS = 6;
  static const uint8_t MAX_BARS = 12;
  static const uint8_t NO_HIGHLIGHT = 255;

  enum stat_type_t : uint8_t
  {
    stat_number,
    stat_bars,
    stat_ring,
  };

  struct Stat
  {
    stat_type_t type;
    char value[12];
    char caption[2][24]; // the second line can be empty
    uint8_t numBars;
    uint8_t bars[MAX_BARS]; // height, 0-100 %
    char ticks[MAX_BARS + 1];
    uint8_t highlight; // bar, or NO_HIGHLIGHT
    uint8_t percent;   // ring
  };

  // Everything from one message. Text sizes include the terminating NUL.
  struct Data
  {
    char user[40];
    char days[NUM_DAYS + 1];
    uint8_t today;
    char labels[NUM_ACTIVITY_TUBES][12];
    Stat stats[MAX_STATS];
    uint8_t numStats;
    uint32_t colors[NUM_LEVELS];
  };

  Data _data = {};
  bool _hasData = false;
  uint8_t _dirtyTubes = 0; // one bit per tube, bit 0 = leftmost: must be redrawn
  uint8_t _currentStatIndex = 0;
  uint32_t _statStartMillis = 0; // when the current stat appeared
  uint8_t _shownStatFade = 0;    // as drawn: brightness of the stat, 0-100 %
  uint16_t _shownStatTime = 0;   // as drawn: time in the animation of the bars or the ring
  char _shownStatValue[12] = "";

  bool _active = false; // this mode is shown

  // Build-up of the activity. Until it starts, the squares are black.
  bool _introPending = false;
  uint32_t _introStartMillis = 0;

  // New commit celebration. It starts in loop(), once all tubes are drawn.
  bool _commitPending = false;
  bool _celebrating = false;
  uint32_t _celebrationStartMillis = 0;
  uint32_t _commitAgeSec = 0; // when the message arrived
  uint32_t _commitReceivedMillis = 0;
  uint32_t _shownAgeSec = 0;
  uint8_t _shownGlow = 0;
  uint32_t _lastGlowMillis = 0;

  // Brightness of the squares: 0 = black, SHADE_NORMAL = their own color, 200 = brightest.
  static const uint8_t SHADE_NORMAL = 100;
  uint8_t _shownShade[NUM_DAYS] = {}; // as drawn

  uint32_t _shimmerStartMillis = 0; // the shimmer runs at the end of each period, counted from here

  // Random active days that light up for a moment.
  static const uint8_t NUM_TWINKLES = 10;
  struct
  {
    uint8_t day;
    uint16_t duration; // 0 = not used
    uint32_t startMillis;
  } _twinkles[NUM_TWINKLES] = {};

  // Reads a message into data. Returns nullptr if it is valid, else what is wrong with it.
  static const char *parse(const uint8_t *payload, size_t length, Data &data);

  void onDataMessage(const uint8_t *payload, size_t length);
  void onCommitMessage(const uint8_t *payload, size_t length);

  bool drawDirtyTube();
  uint8_t weekShade(uint8_t week, uint32_t now) const;
  uint8_t dayShade(uint8_t day, uint32_t now) const;
  void updateTwinkles(uint32_t now);
  bool pickTwinkleDay(uint8_t &day) const;
  void animateActivity(uint32_t now);
  void startCelebration(uint32_t now);
  void updateCelebration(uint32_t now);
  void endCelebration(uint32_t now);
  void drawCommitAge(uint32_t now);
  void drawGlow(uint8_t glow);

  static const char *parseStat(JsonObjectConst json, Stat &stat);

  void startStat(uint32_t now);
  void updateStat(uint32_t now);
  void drawWaiting();
  void drawActivity(uint8_t part, uint32_t now); // part 0 = leftmost tube, oldest weeks
  void drawDay(uint8_t day, uint8_t shade);      // expects that the tube is selected
  void drawStatsLabel();
  void drawStatValue(const Stat &stat, const char *value, uint8_t fade);
  void drawStatCaption(const Stat &stat, uint8_t fade);
  void drawStatBars(const Stat &stat, uint32_t time, uint8_t fade);
  void drawStatRing(const Stat &stat, uint32_t time, uint8_t fade);
  void drawProfile();
  void drawFittedText(const char *text, int16_t y, uint32_t rgb, int16_t w = TFT_WIDTH);
};

#endif // DISPLAY_MODES
#endif // GITHUB_MODE_H
