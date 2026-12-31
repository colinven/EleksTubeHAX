#ifndef GITHUB_MODE_H
#define GITHUB_MODE_H

#include "DisplayModes.h"

#ifdef DISPLAY_MODES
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
 *     "stats": [["1284", "past year"], ["12", "streak"], ["34", "repos"]],   value and caption
 *     "colors": ["161b22", "0e4429", "006d32", "26a641", "39d353"]           RGB of level 0-4
 *   }
 *
 * Tubes 1-4: activity, tube 5: stats, tube 6: profile.
 * The clock only knows this format, not what it means: labels, stats and colors can be changed by the sender.
 * Messages that do not match are ignored. The last good data stays on the displays, there is no timeout.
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
  const char *dataTopic() const override { return GITHUB_TOPIC; }

  void onPayload(const uint8_t *payload, size_t length) override;
  void enter() override;
  void loop() override;

private:
  static const uint8_t NUM_ACTIVITY_TUBES = 4;
  static const uint8_t WEEKS_PER_TUBE = 4;
  static const uint8_t DAYS_PER_WEEK = 7;
  static const uint8_t DAYS_PER_TUBE = WEEKS_PER_TUBE * DAYS_PER_WEEK;
  static const uint8_t NUM_DAYS = NUM_ACTIVITY_TUBES * DAYS_PER_TUBE;
  static const uint8_t NUM_LEVELS = 5;
  static const uint8_t NUM_STATS = 3;

  // Everything from one message. Text sizes include the terminating NUL.
  struct Data
  {
    char user[40];
    char days[NUM_DAYS + 1];
    uint8_t today;
    char labels[NUM_ACTIVITY_TUBES][12];
    struct
    {
      char value[12];
      char caption[16];
    } stats[NUM_STATS];
    uint32_t colors[NUM_LEVELS];
  };

  Data _data = {};
  bool _hasData = false;
  uint8_t _dirtyTubes = 0; // one bit per tube, bit 0 = leftmost: must be redrawn
  uint8_t _currentStatIndex = 0;
  uint32_t _lastStatRotationMillis = 0;

  // Reads a message into data. Returns nullptr if it is valid, else what is wrong with it.
  static const char *parse(const uint8_t *payload, size_t length, Data &data);

  bool statTimerExpired();
  void rotateStats();
  void drawWaiting();
  void drawActivity(uint8_t part); // part 0 = leftmost tube, oldest weeks
  void drawStatsLabel();
  void drawStat();
  void drawProfile();
  void drawFittedText(const char *text, int16_t y, uint32_t rgb);
};

#endif // DISPLAY_MODES
#endif // GITHUB_MODE_H
