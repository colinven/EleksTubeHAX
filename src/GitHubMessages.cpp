#include "GitHubMode.h"

#ifdef DISPLAY_MODES

// Receives the messages of the GitHub mode and checks them. A message is used completely or not at all.
// This runs while MQTT is handled, so nothing is drawn here: loop() does that later.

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

void GitHubMode::onDataMessage(const uint8_t *payload, size_t length)
{
  Data data = {}; // all zero, so equal messages give equal bytes (see memcmp below)
  const char *problem = parseData(payload, length, data);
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
  _dirtyTubes = ALL_TUBES_DIRTY;
}

void GitHubMode::onCommitMessage(const uint8_t *payload, size_t length)
{
  if (!_active || !_hasData)
    return; // only shown while this mode is visible

  Commit commit = {};
  const char *problem = parseCommit(payload, length, commit);
  if (problem)
  {
    Serial.printf("WARNING: github commit ignored (%u bytes), problem: %s\n", unsigned(length), problem);
    return;
  }
  _commit = commit;
  _commitPending = true; // starts the scene, or starts it again
}

// ---- Reading JSON ----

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

const char *GitHubMode::parseData(const uint8_t *payload, size_t length, Data &data)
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

  // The heights are relative to the largest number.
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
    stat.bars[i] = bar > 0.0f ? max(1, int(bar / highest * 100.0f + 0.5f)) : 0; // small, but not 0, stays visible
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

#endif // DISPLAY_MODES
