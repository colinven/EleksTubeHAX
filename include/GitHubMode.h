#ifndef GITHUB_MODE_H
#define GITHUB_MODE_H

#include "DisplayModes.h"

#ifdef DISPLAY_MODES

#include <ArduinoJson.h>

#include "PixelRow.h"
#include "SmoothFont.h"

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
 * New commit: publish this to <root>/<GITHUB_TOPIC>/commit, right after the commit was found:
 *
 *   {
 *     "repo": "EleksTubeHAX",                             1 to 100 characters
 *     "added": 128, "removed": 34                         changed lines, up to 9999999. Optional, but only together
 *   }
 *
 * The stats tube shows it for a few seconds as "just now", and a ripple runs through the activity. Do NOT retain
 * this message, or the clock celebrates an old commit after every reconnect. It is ignored while another mode is
 * shown.
 *
 * How it works
 *
 * 1. A message arrives: onPayload() checks it and stores it. Nothing is drawn yet.
 * 2. loop() runs about 50 times per second. It works out what should be visible right now, and draws only what is
 *    different from what is on the displays. Members that start with _shown remember what is on the displays.
 *
 * Animations have no steps to keep track of: each one is a formula of the time since it started (see Easing.h).
 * So it does not matter if a loop takes longer, and an animation can start again at any time.
 *
 * Where to find what:
 *   GitHubSettings.h     colors, positions, times
 *   GitHubMode.cpp       enter and exit, loop(), the profile tube, helpers for text
 *   GitHubMessages.cpp   receives and checks the messages
 *   GitHubActivity.cpp   tubes 1-4: the days, and everything that makes them shine
 *   GitHubStats.cpp      tube 5: the stats
 *   GitHubCommit.cpp     tube 5: the scene of a new commit
 *   PixelRow.h           shapes with smooth edges
 *   SmoothFont.h         text with smooth edges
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
  static const int32_t MAX_DIFF = 9999999;

  // Positions of the tubes, from the left. The activity is on 0 to 3.
  static const uint8_t LAST_ACTIVITY_TUBE = NUM_ACTIVITY_TUBES - 1;
  static const uint8_t STATS_TUBE = NUM_ACTIVITY_TUBES;

  // ---- What the messages contain. Text sizes include the NUL at the end. ----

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

  struct Data
  {
    char user[40];
    char days[NUM_DAYS + 1]; // activity level '0' to '4', or '-' = future
    uint8_t today;
    char labels[NUM_ACTIVITY_TUBES][12];
    Stat stats[MAX_STATS];
    uint8_t numStats;
    uint32_t colors[NUM_LEVELS];
  };

  struct Commit
  {
    char repo[101];
    bool hasDiff; // added and removed are known
    uint32_t added;
    uint32_t removed;
  };

  // ---- State of the whole mode ----

  Data _data = {};
  bool _hasData = false;
  bool _active = false;    // this mode is shown
  uint8_t _dirtyTubes = 0; // one bit per tube, bit 0 = leftmost: must be drawn completely
  static const uint8_t ALL_TUBES_DIRTY = (1 << NUM_DIGITS) - 1; // 0b111111

  // ---- GitHubMessages.cpp ----

  void onDataMessage(const uint8_t *payload, size_t length);
  void onCommitMessage(const uint8_t *payload, size_t length);

  // They read a message into a struct. They return nullptr if it is valid, else what is wrong with it.
  static const char *parseData(const uint8_t *payload, size_t length, Data &data);
  static const char *parseStat(JsonObjectConst json, Stat &stat);
  static const char *parseCommit(const uint8_t *payload, size_t length, Commit &commit);

  // ---- GitHubMode.cpp ----

  bool drawDirtyTube();
  void drawWaiting();
  void drawProfile();

  // Selects a tube for drawing, counted from the left.
  void selectTubeFromLeft(uint8_t position);
  // The brightest activity color.
  uint32_t brightestColor() const { return _data.colors[NUM_LEVELS - 1]; }
  // Sends a finished row to the selected tube.
  void pushRow(const PixelRow &row, int16_t x, int16_t y);

  // Returns the preferred font if the text fits into the width w, else a smaller one.
  static const SmoothFont &fittingFont(const SmoothFont &preferred, const char *text, int16_t w);
  // Draws one centered line of text over the full width, in the caption font. Text that is too wide gets a smaller
  // font, and is cut off with ".." if that is not enough.
  void drawLine(const char *text, int16_t y, uint32_t rgb);
  // Draws a number that counts up, centered in a box of width w. The font is chosen for the final text, so it does
  // not change on the way. y belongs to the preferred font; a smaller font is centered in the same place.
  void drawCounter(const SmoothFont &preferred, const char *text, const char *finalText, int16_t y, int16_t w, uint32_t rgb);

  // ---- GitHubActivity.cpp ----

  // Brightness of a day: 0 = black, SHADE_NORMAL = its own color, 200 = brightest.
  static const uint8_t SHADE_NORMAL = 100;
  static const uint8_t SHADE_UNKNOWN = 255; // only in _shownShade: must be drawn again

  uint8_t _shownShade[NUM_DAYS] = {};

  bool _introPending = false; // the build-up starts when all tubes are drawn; until then the days are black
  uint32_t _introStartMillis = 0;
  uint32_t _shimmerStartMillis = 0; // the shimmer runs at the end of each period, counted from here

  // Random active days that light up for a moment.
  static const uint8_t NUM_TWINKLES = 10;
  struct
  {
    uint8_t day;
    uint16_t duration; // 0 = not used
    uint32_t startMillis;
  } _twinkles[NUM_TWINKLES] = {};

  void startIntro(uint32_t now);
  void drawActivityTube(uint8_t tube, uint32_t now);
  void updateActivity(uint32_t now);
  uint8_t weekShade(uint8_t week, uint32_t now) const;
  uint8_t dayShade(uint8_t day, uint32_t now) const;
  void updateTwinkles(uint32_t now);
  bool pickTwinkleDay(uint8_t &day) const;

  // Position of a day on its tube.
  static int16_t dayX(uint8_t day);
  static int16_t dayY(uint8_t day);
  uint32_t dayColor(uint8_t day, uint8_t shade) const;
  void drawDay(uint8_t day, uint8_t shade); // expects that the tube is selected

  // ---- GitHubStats.cpp ----

  uint8_t _currentStatIndex = 0;
  uint32_t _statStartMillis = 0; // when the current stat appeared
  uint8_t _shownStatFade = 0;    // brightness, 0-100 %
  uint16_t _shownStatTime = 0;   // time in the animation of the bars or the ring
  char _shownStatValue[12] = "";

  void startStat(uint32_t now);
  void updateStat(uint32_t now);
  void drawStat(uint16_t time, const char *value, uint8_t fade);
  void drawStatsLabel(uint8_t fade = 100);
  void drawStatValue(const Stat &stat, const char *value, uint8_t fade);
  void drawStatCaption(const Stat &stat, uint8_t fade);
  void drawStatBars(const Stat &stat, uint16_t time, uint8_t fade);
  void drawStatRing(const Stat &stat, uint16_t time, uint8_t fade);

  // "1284", or "1,284" with commas.
  static void formatNumber(char *text, size_t text_size, uint64_t number, bool commas);
  // The value while it counts up, progress 0 to 1. Text that is not a number does not change.
  static void countUp(char *text, size_t text_size, const char *value, float progress);

  // ---- GitHubCommit.cpp: times are counted from the start of the scene ----

  // Which part of the graph is visible. It changes when the view zooms in.
  struct GraphView
  {
    float zoom;   // 0 = the whole graph, 1 = only the top
    float top;    // y of the new commit
    float height; // from the new commit to the bottom of the graph, can be more than what is visible
    int16_t end;  // first row below the graph
  };

  struct FlyingSquare
  {
    float centerX; // seen from the stats tube: negative = left of it
    float centerY;
    float size;
  };

  Commit _commit = {};
  bool _commitPending = false; // the scene starts when all tubes are drawn
  bool _commitRunning = false;
  uint32_t _commitStartMillis = 0;
  uint8_t _statFadeStart = 0;  // brightness of the stat when the commit arrived
  bool _graphStarted = false;  // the stat is gone
  bool _squareFlying = false;  // over the activity

  uint32_t _shownGraphRows[TFT_HEIGHT]; // a checksum of each row, set by startGraph()
  int16_t _shownGraphEnd = 0;
  int16_t _shownSquareTop = 0; // rows of the flying square and its trail
  int16_t _shownSquareBottom = 0;
  uint8_t _shownDiffFade = 0;
  uint8_t _shownRepoFade = 0;
  uint8_t _shownNowFade = 0;
  uint32_t _shownAdded = 0;
  uint32_t _shownRemoved = 0;
  int16_t _shownBarWidth = 0;
  int16_t _shownRepoShift = 0;

  void startCommit(uint32_t now);
  void updateCommit(uint32_t now);
  void endCommit(uint32_t now);
  // True after the flying square landed on today. sinceLanding: how long ago.
  bool commitLanded(uint32_t now, uint32_t &sinceLanding) const;

  void startGraph();
  void drawGraph(uint32_t time);
  uint32_t rowChecksum(const PixelRow &row);
  GraphView graphView(uint32_t time) const;
  void addBranches(PixelRow &row, int16_t y, const GraphView &view, uint32_t time) const;
  void addNewCommit(PixelRow &row, int16_t y, const GraphView &view, uint32_t time) const;

  bool squareFlies(uint32_t time) const;
  bool squareAt(uint32_t time, uint8_t trail, FlyingSquare &square) const;
  void addFlyingSquare(PixelRow &row, int16_t left, int16_t y, uint32_t time) const;
  void drawSquareOverActivity(uint32_t time);
  void removeSquareFromActivity();
  void drawActivityRows(int16_t firstRow, int16_t lastRow, uint32_t time);

  void drawDiff(uint32_t time);
  void drawDiffNumber(char sign, uint32_t number, uint32_t finalNumber, int16_t y, uint32_t rgb);
  void drawDiffBar(float grown, uint32_t green, uint32_t red);
  void drawCommitCaption(uint32_t time);
};

#endif // DISPLAY_MODES
#endif // GITHUB_MODE_H
