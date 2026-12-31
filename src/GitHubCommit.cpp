#include "GitHubMode.h"

#ifdef DISPLAY_MODES

#include "Easing.h"
#include "GitHubFonts.h"
#include "GitHubSettings.h"

// Tube 5, for 12 seconds after a new commit:
//
//   the stat fades out -> a git graph draws itself -> the new commit pops in -> a square flies from it to today, on
//   tube 4 -> the view zooms in on the top of the graph -> the changed lines count up -> the repository and
//   "just now" appear -> everything fades out -> the stats come back
//
// The times are in GitHubSettings.h (GITHUB_COMMIT_...). Each part calculates what it looks like from the time since
// the start of the scene. The ripple and the flashes after the landing are in GitHubActivity.cpp.

// How much the end of the scene has faded out: 0 = not yet, 1 = black.
static float fadedOut(uint32_t time)
{
  return easeInOut(progress(time, GITHUB_COMMIT_FADE_OUT_AT_MS, GITHUB_COMMIT_END_MS - GITHUB_COMMIT_FADE_OUT_AT_MS));
}

// Brightness of a text that fades in at start, and out at the end of the scene, in %.
static uint8_t textFade(uint32_t time, uint32_t start)
{
  return uint8_t(100 * easeInOut(progress(time, start, GITHUB_COMMIT_TEXT_FADE_MS)) * (1.0f - fadedOut(time)));
}

// ---- The scene ----

void GitHubMode::startCommit(uint32_t now)
{
  _commitPending = false;
  if (_squareFlying)
    removeSquareFromActivity();

  // If a scene is running already, start again with the graph: there is no stat to fade out.
  _commitStartMillis = _commitRunning ? now - GITHUB_COMMIT_GRAPH_AT_MS : now;
  _commitRunning = true;
  _shimmerStartMillis = now; // a full period until the next shimmer, so it does not cross the ripple
  _statFadeStart = _shownStatFade;
  _graphStarted = false;
}

void GitHubMode::updateCommit(uint32_t now)
{
  const uint32_t time = now - _commitStartMillis;
  if (time >= GITHUB_COMMIT_END_MS)
  {
    endCommit(now);
    return;
  }

  if (time < GITHUB_COMMIT_GRAPH_AT_MS)
  { // the stat fades out, without counting any further
    const float left = 1.0f - progress(time, 0, GITHUB_COMMIT_STAT_FADE_MS);
    drawStatsLabel(100 * left);
    if (uint8_t(_statFadeStart * left) != _shownStatFade)
      drawStat(_shownStatTime, _shownStatValue, _statFadeStart * left);
    return;
  }

  if (!_graphStarted)
    startGraph();
  selectTubeFromLeft(STATS_TUBE);
  drawGraph(time);
  if (_commit.hasDiff)
    drawDiff(time);
  drawCommitCaption(time);

  // Last, because this selects another tube.
  if (squareFlies(time))
    drawSquareOverActivity(time);
  else if (_squareFlying)
    removeSquareFromActivity();
}

// Gives the tube back to the stats, with the next one.
void GitHubMode::endCommit(uint32_t now)
{
  _commitRunning = false;
  selectTubeFromLeft(STATS_TUBE);
  _tfts->fillRect(0, 0, TFT_WIDTH, GITHUB_LABEL_Y + captionFont.height, TFT_BLACK); // startStat() clears the rest
  drawStatsLabel();
  _currentStatIndex++; // startStat() goes back to the first one after the last one
  startStat(now);
}

bool GitHubMode::commitLanded(uint32_t now, uint32_t &sinceLanding) const
{
  const uint32_t time = now - _commitStartMillis;
  sinceLanding = time - GITHUB_COMMIT_LAND_AT_MS;
  return _commitRunning && time >= GITHUB_COMMIT_LAND_AT_MS;
}

// ---- The git graph ----

// A short number that is (almost certainly) different if any pixel is different (FNV-1a hash). It uses the colors of
// the display: it has fewer of them, so a small change is often not visible and the row does not need to be sent.
uint32_t GitHubMode::rowChecksum(const PixelRow &row)
{
  uint32_t sum = 2166136261u;
  for (int16_t x = 0; x < row.width; x++)
    sum = (sum ^ color(row.pixels[x])) * 16777619u;
  return sum;
}

// Clears the tube, and remembers that all rows are black.
void GitHubMode::startGraph()
{
  _graphStarted = true;
  selectTubeFromLeft(STATS_TUBE);
  _tfts->fillScreen(TFT_BLACK);

  const uint32_t blackRow = rowChecksum(PixelRow(GITHUB_GRAPH_W));
  for (uint32_t &row : _shownGraphRows)
    row = blackRow;
  _shownGraphEnd = TFT_HEIGHT;
  _shownDiffFade = 0;
  _shownRepoFade = 0;
  _shownNowFade = 0;
  _shownBarWidth = 0;
}

// Sending the whole graph takes about 20 ms, too long for every loop. So each row is made in memory, and only sent
// if it is different from what is on the display. To know that without storing all pixels, we keep a checksum per row.
void GitHubMode::drawGraph(uint32_t time)
{
  const GraphView view = graphView(time);
  const uint8_t fade = 100 - uint8_t(100 * fadedOut(time));
  const int16_t lastRow = max(view.end, _shownGraphEnd); // also clears the rows that are no longer part of it
  _shownGraphEnd = view.end;

  for (int16_t y = 0; y < lastRow; y++)
  {
    PixelRow row(GITHUB_GRAPH_W);
    if (y < view.end)
    {
      addBranches(row, y, view, time);
      addNewCommit(row, y, view, time);
      addFlyingSquare(row, 0, y, time);
      // Zoomed in, the graph gets darker towards its end. Without zoom, this is always 1.
      const float edge = fminf((view.end - y) / (GITHUB_GRAPH_FADE_H * view.zoom + 0.01f), 1.0f);
      row.dim(fade * edge);
    }

    const uint32_t checksum = rowChecksum(row);
    if (checksum == _shownGraphRows[y])
      continue;
    _shownGraphRows[y] = checksum;
    pushRow(row, 0, y);
  }
}

GitHubMode::GraphView GitHubMode::graphView(uint32_t time) const
{
  // Without changed lines there is more room, so the graph stays larger.
  const int16_t zoomBottom = _commit.hasDiff ? GITHUB_GRAPH_ZOOM_BOTTOM : TFT_HEIGHT;
  const int16_t zoomEnd = _commit.hasDiff ? GITHUB_GRAPH_ZOOM_END : GITHUB_GRAPH_NO_DIFF_END;

  GraphView view;
  view.zoom = easeInOut(progress(time, GITHUB_COMMIT_ZOOM_AT_MS, GITHUB_COMMIT_ZOOM_MS));
  view.top = GITHUB_GRAPH_TOP + (GITHUB_GRAPH_ZOOM_TOP - GITHUB_GRAPH_TOP) * view.zoom;
  view.height = TFT_HEIGHT + (zoomBottom - TFT_HEIGHT) * view.zoom - view.top;
  view.end = TFT_HEIGHT + (zoomEnd - TFT_HEIGHT) * view.zoom;
  return view;
}

// Adds one row of the two branches and the old commits. The graph is only decoration, it looks the same for every commit.
void GitHubMode::addBranches(PixelRow &row, int16_t y, const GraphView &view, uint32_t time) const
{
  // Positions in the graph: 0 = the new commit, 1 = the bottom.
  static const float mergeAt = 0.12f; // the side branch comes back to the main branch
  static const float mergeLength = 0.18f;
  static const float splitAt = 0.80f; // the side branch leaves the main branch
  static const float splitLength = 0.16f;
  static const struct
  {
    bool side; // on the side branch
    float position;
  } oldCommits[] = {{false, 0.93f}, {false, 0.74f}, {false, 0.50f}, {false, 0.24f}, {true, 0.60f}, {true, 0.42f}};

  const float position = (y - view.top) / view.height;
  // The graph draws itself from the bottom (a bit more than 1, to start outside of the display) to the top.
  const float drawnTo = 1.08f * (1.0f - easeInOut(progress(time, GITHUB_COMMIT_GRAPH_AT_MS, GITHUB_COMMIT_GRAPH_MS)));

  if (position >= drawnTo && position >= mergeAt && position <= splitAt)
  { // The side branch bends away from the main branch at both ends, and is straight in between.
    const bool lowerHalf = position > 0.5f;
    const float bendLength = lowerHalf ? splitLength : mergeLength;
    const float bend = (lowerHalf ? splitAt - position : position - mergeAt) / bendLength; // 1 or more = straight
    const float distance = GITHUB_GRAPH_SIDE_X - GITHUB_GRAPH_X;
    float slope = 0.0f;
    if (bend < 1.0f)
      slope = distance * 6.0f * bend * (1.0f - bend) / (bendLength * view.height); // the derivative of easeInOut()
    row.addLine(GITHUB_GRAPH_X + distance * easeInOut(bend), slope, GITHUB_GRAPH_LINE_W, _data.colors[2]);
  }
  if (position >= drawnTo && position >= 0.0f)
    row.addLine(GITHUB_GRAPH_X, 0.0f, GITHUB_GRAPH_LINE_W, GITHUB_GRAPH_LINE_RGB);

  for (const auto &commit : oldCommits)
  {
    if (commit.position < drawnTo)
      continue;
    const float x = commit.side ? GITHUB_GRAPH_SIDE_X : GITHUB_GRAPH_X;
    const float fromCenter = y - (view.top + commit.position * view.height);
    const float grown = easeOvershoot((commit.position - drawnTo) / 0.12f); // pops in when the line gets there
    const float radius = GITHUB_GRAPH_DOT_R * (1.0f - 0.25f * view.zoom) * grown;
    row.addDot(x, fromCenter, radius + 2, 0x000000); // a black edge, to separate it from the line
    row.addDot(x, fromCenter, radius, commit.side ? _data.colors[3] : GITHUB_GRAPH_DOT_RGB);
  }
}

// Adds one row of the new commit and the rings around it.
void GitHubMode::addNewCommit(PixelRow &row, int16_t y, const GraphView &view, uint32_t time) const
{
  if (time <= GITHUB_COMMIT_POP_AT_MS)
    return;
  const uint32_t popTime = time - GITHUB_COMMIT_POP_AT_MS;
  const float fromCenter = y - view.top;

  // Rings that grow and fade: two when the commit appears, then one from time to time.
  const uint8_t rings = popTime < GITHUB_COMMIT_RING_EVERY_MS ? 2 : 1;
  for (uint8_t i = 0; i < rings; i++)
  {
    const float grown = progress(popTime % GITHUB_COMMIT_RING_EVERY_MS, i * GITHUB_COMMIT_RING_MS / 4, GITHUB_COMMIT_RING_MS);
    if (grown <= 0.0f || grown >= 1.0f)
      continue;
    const float left = 1.0f - grown;
    const float startRadius = GITHUB_GRAPH_RING_R / 4.0f;
    const float endRadius = GITHUB_GRAPH_RING_R * (1.0f - 0.15f * view.zoom);
    const float radius = startRadius + (endRadius - startRadius) * easeOut(grown);
    row.addRing(GITHUB_GRAPH_X, fromCenter, radius, 1.0f + 3.0f * left, brightestColor(), left * (0.9f - 0.35f * view.zoom));
  }

  // The commit: a white dot that turns into a green one with a hole.
  const float radius = GITHUB_GRAPH_COMMIT_R * (1.0f - 0.2f * view.zoom) * easeOvershoot(progress(popTime, 0, GITHUB_COMMIT_POP_MS));
  const uint8_t whiteness = 100 - uint8_t(100 * progress(popTime, 0, GITHUB_COMMIT_WHITE_MS));
  row.addDot(GITHUB_GRAPH_X, fromCenter, radius + 3, 0x000000);
  row.addDot(GITHUB_GRAPH_X, fromCenter, radius, blend(brightestColor(), 0xFFFFFF, whiteness));
  row.addDot(GITHUB_GRAPH_X, fromCenter, radius * 0.42f, blend(0x000000, 0xFFFFFF, whiteness));
}

// ---- The square that flies from the new commit to today ----
// It crosses two tubes. All its positions are seen from the stats tube, so on the tube to the left they are negative.

// It only flies to the tube next to the stats. That is where today is, unless the sender arranges the days differently.
bool GitHubMode::squareFlies(uint32_t time) const
{
  return time >= GITHUB_COMMIT_FLY_AT_MS && time < GITHUB_COMMIT_LAND_AT_MS && _data.today / DAYS_PER_TUBE == LAST_ACTIVITY_TUBE;
}

// Where the square is. trail: 0 = the square itself, 1, 2, ... = where it was a moment earlier. False if it was not
// flying yet.
bool GitHubMode::squareAt(uint32_t time, uint8_t trail, FlyingSquare &square) const
{
  const uint32_t start = GITHUB_COMMIT_FLY_AT_MS + trail * GITHUB_COMMIT_TRAIL_MS;
  if (time < start)
    return false;
  const float flight = float(time - start) / (GITHUB_COMMIT_LAND_AT_MS - GITHUB_COMMIT_FLY_AT_MS);
  const float way = flight * flight * (1.6f - 0.6f * flight); // gets faster; 0 = at the commit, 1 = at today

  const float todayX = dayX(_data.today) + (GITHUB_DAY_SIZE - 1) / 2.0f - (TFT_WIDTH + GITHUB_TUBE_GAP);
  const float todayY = dayY(_data.today) + (GITHUB_DAY_SIZE - 1) / 2.0f;
  const float arc = GITHUB_GRAPH_TOP * sinf(float(PI) * way);
  square.centerX = GITHUB_GRAPH_X + (todayX - GITHUB_GRAPH_X) * way;
  square.centerY = GITHUB_GRAPH_TOP + (todayY - GITHUB_GRAPH_TOP) * way - arc;
  square.size = GITHUB_DAY_SIZE * (0.66f + 0.34f * way) * (1.0f - 0.08f * trail); // grows to the size of a day
  return true;
}

// Adds one row of the square and its trail. left: position of the first pixel of the row.
void GitHubMode::addFlyingSquare(PixelRow &row, int16_t left, int16_t y, uint32_t time) const
{
  if (!squareFlies(time))
    return;

  for (int8_t trail = GITHUB_COMMIT_TRAIL - 1; trail >= 0; trail--) // the square itself comes last, on top
  {
    FlyingSquare square;
    if (!squareAt(time, trail, square))
      continue;
    const uint32_t rgb = trail == 0 ? blend(brightestColor(), 0xFFFFFF, 60) : brightestColor();
    const float strength = trail == 0 ? 1.0f : 0.45f * (1.0f - float(trail) / GITHUB_COMMIT_TRAIL);
    row.addRoundBox(square.centerX - left, y - square.centerY, square.size, square.size, GITHUB_CORNER_RADIUS, rgb, strength);
  }
}

// Draws the part of the last activity tube where the square is, and where it was in the last loop.
void GitHubMode::drawSquareOverActivity(uint32_t time)
{
  int16_t top = TFT_HEIGHT;
  int16_t bottom = 0;
  for (uint8_t trail = 0; trail < GITHUB_COMMIT_TRAIL; trail++)
  {
    FlyingSquare square;
    if (!squareAt(time, trail, square) || square.centerX - square.size / 2 > -GITHUB_TUBE_GAP)
      continue; // not on this tube yet
    top = min(top, int16_t(square.centerY - square.size / 2 - 1));
    bottom = max(bottom, int16_t(square.centerY + square.size / 2 + 2));
  }
  if (top > bottom)
    return;
  top = max(top, int16_t(GITHUB_GRID_Y)); // keeps the label
  bottom = min(bottom, int16_t(TFT_HEIGHT - 1));

  if (_squareFlying)
    drawActivityRows(min(top, _shownSquareTop), max(bottom, _shownSquareBottom), time);
  else
    drawActivityRows(top, bottom, time);
  _squareFlying = true; // from now on, updateActivity() leaves this tube alone
  _shownSquareTop = top;
  _shownSquareBottom = bottom;
}

void GitHubMode::removeSquareFromActivity()
{
  drawActivityRows(_shownSquareTop, _shownSquareBottom, GITHUB_COMMIT_LAND_AT_MS); // the square is gone at this time
  _squareFlying = false;

  // updateActivity() draws the days again: their corners look slightly different here.
  for (uint8_t day = LAST_ACTIVITY_TUBE * DAYS_PER_TUBE; day < NUM_DAYS; day++)
    _shownShade[day] = SHADE_UNKNOWN;
}

// Draws rows of the last activity tube, from the column of today to the right edge: the days, with the square on top.
void GitHubMode::drawActivityRows(int16_t firstRow, int16_t lastRow, uint32_t time)
{
  const int16_t left = dayX(_data.today);
  selectTubeFromLeft(LAST_ACTIVITY_TUBE);
  for (int16_t y = firstRow; y <= lastRow; y++)
  {
    PixelRow row(TFT_WIDTH - left);
    const uint8_t weekday = (y - GITHUB_GRID_Y) / GITHUB_PITCH;
    // One day per week, starting with the week of today.
    const uint8_t firstDay = _data.today / DAYS_PER_WEEK * DAYS_PER_WEEK + weekday;
    for (uint8_t day = firstDay; weekday < DAYS_PER_WEEK && day < NUM_DAYS; day += DAYS_PER_WEEK)
    {
      if (_data.days[day] == '-')
        continue; // future
      const float centerX = dayX(day) + (GITHUB_DAY_SIZE - 1) / 2.0f - left;
      const float fromCenter = y - (dayY(day) + (GITHUB_DAY_SIZE - 1) / 2.0f);
      float size = GITHUB_DAY_SIZE;
      if (day == _data.today)
      { // the outline: a white square with a smaller one on top
        row.addRoundBox(centerX, fromCenter, size, size, GITHUB_CORNER_RADIUS, GITHUB_TODAY_RGB);
        size -= 4;
      }
      row.addRoundBox(centerX, fromCenter, size, size, GITHUB_CORNER_RADIUS, dayColor(day, _shownShade[day]));
    }
    addFlyingSquare(row, left - (TFT_WIDTH + GITHUB_TUBE_GAP), y, time);
    pushRow(row, left, y);
  }
}

// ---- Changed lines ----

// "+128", "-34" and a bar with their shares. They count up and grow together.
void GitHubMode::drawDiff(uint32_t time)
{
  const uint8_t fade = textFade(time, GITHUB_COMMIT_DIFF_AT_MS);
  const bool fadeChanged = fade != _shownDiffFade;
  const uint32_t green = dimmed(brightestColor(), fade);
  const uint32_t red = dimmed(GITHUB_REMOVED_RGB, fade);

  const float grown = easeOut(progress(time, GITHUB_COMMIT_DIFF_AT_MS, GITHUB_COMMIT_DIFF_MS));
  const uint32_t added = _commit.added * grown;
  const uint32_t removed = _commit.removed * grown;
  const int16_t barWidth = (TFT_WIDTH - 2 * GITHUB_DIFF_BAR_MARGIN) * grown;

  if (fadeChanged || added != _shownAdded)
    drawDiffNumber('+', added, _commit.added, GITHUB_DIFF_Y, green);
  if (fadeChanged || removed != _shownRemoved)
    drawDiffNumber('-', removed, _commit.removed, GITHUB_DIFF_Y + GITHUB_DIFF_LINE_H, red);
  if (fadeChanged || barWidth != _shownBarWidth)
    drawDiffBar(grown, green, red);

  _shownDiffFade = fade;
  _shownAdded = added;
  _shownRemoved = removed;
  _shownBarWidth = barWidth;
}

void GitHubMode::drawDiffNumber(char sign, uint32_t number, uint32_t finalNumber, int16_t y, uint32_t rgb)
{
  char text[16] = {sign};
  char finalText[16] = {sign};
  formatNumber(text + 1, sizeof(text) - 1, number, true);
  formatNumber(finalText + 1, sizeof(finalText) - 1, finalNumber, true);
  drawCounter(GITHUB_DIFF_FONT, text, finalText, y, TFT_WIDTH, rgb);
}

// Green for the added lines, red for the removed ones. grown: 0 = nothing yet, 1 = full width.
void GitHubMode::drawDiffBar(float grown, uint32_t green, uint32_t red)
{
  const uint32_t total = _commit.added + _commit.removed;
  if (total == 0)
    return;

  float greenShare = float(_commit.added) / total;
  float gap = 0;
  if (_commit.added > 0 && _commit.removed > 0)
  {
    greenShare = constrain(greenShare, 0.08f, 0.92f); // even a small share stays visible
    gap = GITHUB_DIFF_BAR_GAP;
  }
  const int16_t fullWidth = TFT_WIDTH - 2 * GITHUB_DIFF_BAR_MARGIN;
  const float greenWidth = (fullWidth - gap) * greenShare * grown;
  const float redWidth = (fullWidth - gap) * (1.0f - greenShare) * grown;

  for (int16_t y = 0; y < GITHUB_DIFF_BAR_H; y++)
  {
    const float fromCenter = y - (GITHUB_DIFF_BAR_H - 1) / 2.0f;
    PixelRow row(fullWidth);
    if (greenWidth >= 1.0f)
      row.addRoundBox(greenWidth / 2, fromCenter, greenWidth, GITHUB_DIFF_BAR_H, GITHUB_CORNER_RADIUS, green);
    if (redWidth >= 1.0f)
      row.addRoundBox(greenWidth + gap + redWidth / 2, fromCenter, redWidth, GITHUB_DIFF_BAR_H, GITHUB_CORNER_RADIUS, red);
    pushRow(row, GITHUB_DIFF_BAR_MARGIN, GITHUB_DIFF_BAR_Y + y);
  }
}

// ---- Repository and "just now" ----

// Always in the caption font, to stay readable. So a name that is too wide is not made smaller: its letters move
// closer together, and if that is not enough, it slides from side to side.
void GitHubMode::drawCommitCaption(uint32_t time)
{
  const int8_t spacing = smoothTextWidth(captionFont, _commit.repo) > TFT_WIDTH ? -1 : 0;
  const int16_t hidden = smoothTextWidth(captionFont, _commit.repo, spacing) - TFT_WIDTH; // pixels that do not fit
  int16_t shift = 0; // 0 = centered
  if (hidden > 0 && time > GITHUB_COMMIT_REPO_AT_MS)
  {
    // A very long name slides faster, so its end is reached before the scene is over.
    const uint32_t longest = GITHUB_COMMIT_FADE_OUT_AT_MS - GITHUB_COMMIT_REPO_AT_MS - 500;
    const uint32_t oneWay = constrain(uint32_t(hidden * GITHUB_REPO_SLIDE_MS_PER_PIXEL), uint32_t(2000), longest);
    shift = hidden * (0.5f - wave(time - GITHUB_COMMIT_REPO_AT_MS, 2 * oneWay)); // from the first letter to the last one and back
  }

  const uint8_t repoFade = textFade(time, GITHUB_COMMIT_REPO_AT_MS);
  if (repoFade != _shownRepoFade || (repoFade > 0 && shift != _shownRepoShift))
  {
    const uint16_t repoColor = color(dimmed(GITHUB_CAPTION_RGB, repoFade));
    drawSmoothText(*_tfts, captionFont, _commit.repo, 0, GITHUB_COMMIT_CAPTION_Y, TFT_WIDTH, repoColor, shift, spacing);
  }
  _shownRepoFade = repoFade;
  _shownRepoShift = shift;

  const uint8_t nowFade = textFade(time, GITHUB_COMMIT_NOW_AT_MS);
  if (nowFade != _shownNowFade)
    drawLine("just now", GITHUB_COMMIT_CAPTION_Y + GITHUB_LINE_H, dimmed(GITHUB_LABEL_RGB, nowFade));
  _shownNowFade = nowFade;
}

#endif // DISPLAY_MODES
