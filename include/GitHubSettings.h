#ifndef GITHUB_SETTINGS_H
#define GITHUB_SETTINGS_H

#include "GLOBAL_DEFINES.h" // DISPLAY_SMALL

/*
 * How the GitHub mode looks: colors, positions, times and strengths. To adjust the design, start here.
 * What can be set per clock (topic, stat rotation) is in _USER_DEFINES.h.
 */

// ---- Colors (24-bit RGB); the activity colors come with the data ----
#define GITHUB_TEXT_RGB 0xFFFFFF
#define GITHUB_LABEL_RGB 0x909090
#define GITHUB_CAPTION_RGB 0xD0D0D0
#define GITHUB_TODAY_RGB 0xFFFFFF
#define GITHUB_AVATAR_RGB 0x303030 // placeholder frame
#define GITHUB_GRAPH_LINE_RGB 0x48505A
#define GITHUB_GRAPH_DOT_RGB 0x7D8590
#define GITHUB_REMOVED_RGB 0xF85149 // removed lines; added lines have the brightest activity color

// ---- Layout (pixels, portrait display) ----
#ifdef DISPLAY_SMALL // 80 x 160
#define GITHUB_LINE_H 20 // from one line of text to the next
#define GITHUB_PITCH 19 // distance from one day to the next
#define GITHUB_GAP 2    // black space between two days
#define GITHUB_GRID_Y 27 // top of the first day
#define GITHUB_LABEL_Y 3
#define GITHUB_AVATAR_SIZE 64
#define GITHUB_USER_Y 75
#define GITHUB_LOGO_Y 104
#define GITHUB_BARS_Y 24
#define GITHUB_BARS_H 32
#define GITHUB_BARS_MAX_PITCH 10
#define GITHUB_RING_Y 64 // center
#define GITHUB_RING_R 36
#define GITHUB_RING_W 6
#define GITHUB_RING_VALUE_W 48
#define GITHUB_STAT_VALUE_Y 72  // below the bars
#define GITHUB_STAT_NUMBER_Y 52 // without a picture
#define GITHUB_STAT_CAPTION_Y 114
#define GITHUB_GRAPH_X 28      // new commit: the main branch
#define GITHUB_GRAPH_SIDE_X 54 // and the side branch
#define GITHUB_GRAPH_W 64      // the graph is drawn from x = 0 to here
#define GITHUB_GRAPH_LINE_W 3
#define GITHUB_GRAPH_DOT_R 5    // old commits
#define GITHUB_GRAPH_COMMIT_R 9 // the new commit
#define GITHUB_GRAPH_RING_R 24  // of the rings around it
#define GITHUB_GRAPH_TOP 22     // y of the new commit
#define GITHUB_GRAPH_ZOOM_TOP 14     // the same after zooming in
#define GITHUB_GRAPH_ZOOM_BOTTOM 105 // where the graph would end then,
#define GITHUB_GRAPH_ZOOM_END 56     // but it is cut off here, to make room for the text
#define GITHUB_GRAPH_NO_DIFF_END 106 // the same without changed lines
#define GITHUB_GRAPH_FADE_H 16       // it gets darker towards the end
#define GITHUB_DIFF_Y 58
#define GITHUB_DIFF_LINE_H 22
#define GITHUB_DIFF_FONT captionFont
#define GITHUB_DIFF_BAR_Y 104
#define GITHUB_DIFF_BAR_H 5
#define GITHUB_COMMIT_CAPTION_Y 114
#else // 135 x 240
#define GITHUB_LINE_H 25 // from one line of text to the next
#define GITHUB_PITCH 30
#define GITHUB_GAP 3
#define GITHUB_GRID_Y 30
#define GITHUB_LABEL_Y 4
#define GITHUB_AVATAR_SIZE 128
#define GITHUB_USER_Y 146
#define GITHUB_LOGO_Y 184
#define GITHUB_BARS_Y 40
#define GITHUB_BARS_H 72
#define GITHUB_BARS_MAX_PITCH 18
#define GITHUB_RING_Y 103
#define GITHUB_RING_R 58
#define GITHUB_RING_W 10
#define GITHUB_RING_VALUE_W 82
#define GITHUB_STAT_VALUE_Y 133
#define GITHUB_STAT_NUMBER_Y 92
#define GITHUB_STAT_CAPTION_Y 182
#define GITHUB_GRAPH_X 48
#define GITHUB_GRAPH_SIDE_X 88
#define GITHUB_GRAPH_W 99
#define GITHUB_GRAPH_LINE_W 5
#define GITHUB_GRAPH_DOT_R 8
#define GITHUB_GRAPH_COMMIT_R 14
#define GITHUB_GRAPH_RING_R 38
#define GITHUB_GRAPH_TOP 34
#define GITHUB_GRAPH_ZOOM_TOP 22
#define GITHUB_GRAPH_ZOOM_BOTTOM 175
#define GITHUB_GRAPH_ZOOM_END 94
#define GITHUB_GRAPH_NO_DIFF_END 178
#define GITHUB_GRAPH_FADE_H 26
#define GITHUB_DIFF_Y 99
#define GITHUB_DIFF_LINE_H 32
#define GITHUB_DIFF_FONT diffFont
#define GITHUB_DIFF_BAR_Y 168
#define GITHUB_DIFF_BAR_H 8
#define GITHUB_COMMIT_CAPTION_Y 186
#endif
#define GITHUB_DAY_SIZE (GITHUB_PITCH - GITHUB_GAP)
#define GITHUB_CORNER_RADIUS 3 // of the days, the flying square and the bar of a commit
#define GITHUB_TUBE_GAP 12 // between two displays, for the square that flies across
#define GITHUB_DIFF_BAR_MARGIN 8
#define GITHUB_DIFF_BAR_GAP 3

// ---- Activity (times in ms, strengths in % towards a light version of the brightest activity color) ----
#define GITHUB_DRAW_BUDGET_MS 10 // for the activity, per main loop (which takes about 20 ms)
#define GITHUB_PULSE_MS 2500     // today: one breath
#define GITHUB_PULSE_STRENGTH 80
#define GITHUB_INTRO_WEEK_MS 70 // build-up: delay from one week to the next
#define GITHUB_INTRO_FADE_MS 350
#define GITHUB_SHIMMER_EVERY_MS 9000
#define GITHUB_SHIMMER_MS 1800 // from the first to the last week
#define GITHUB_SHIMMER_STRENGTH 18
#define GITHUB_SHIMMER_WEEKS 2.5f // half width of the band
#define GITHUB_TWINKLE_MIN_MS 1500 // how long one twinkle takes, random between these two
#define GITHUB_TWINKLE_MAX_MS 3000
#define GITHUB_RIPPLE_MS 1500     // from the last to the first week
#define GITHUB_RIPPLE_STRENGTH 75
#define GITHUB_RIPPLE_WEEKS 2.0f
#define GITHUB_FLASH_MS 500 // today: one flash
#define GITHUB_FLASH_COUNT 3
#define GITHUB_FLASH_STRENGTH 90

// ---- Stats ----
#define GITHUB_STAT_FADE_MS 350  // stats: in and out
#define GITHUB_STAT_GROW_MS 1100 // counting up, bars and ring
#define GITHUB_BARS_DELAY_MS 35  // from one bar to the next

// ---- New commit ----
// When each part of the scene starts, counted from the arrival of the message, and how long it takes.
#define GITHUB_COMMIT_STAT_FADE_MS 300
#define GITHUB_COMMIT_GRAPH_AT_MS 350 // the graph draws itself
#define GITHUB_COMMIT_GRAPH_MS 1150
#define GITHUB_COMMIT_POP_AT_MS 1500 // the new commit appears
#define GITHUB_COMMIT_POP_MS 350
#define GITHUB_COMMIT_WHITE_MS 500 // it is white at first
#define GITHUB_COMMIT_RING_MS 900
#define GITHUB_COMMIT_RING_EVERY_MS 2600
#define GITHUB_COMMIT_FLY_AT_MS 2000 // a square flies to today
#define GITHUB_COMMIT_LAND_AT_MS 2600 // and starts the ripple
#define GITHUB_COMMIT_ZOOM_AT_MS 2700
#define GITHUB_COMMIT_ZOOM_MS 700
#define GITHUB_COMMIT_DIFF_AT_MS 3200
#define GITHUB_COMMIT_DIFF_MS 1100
#define GITHUB_COMMIT_REPO_AT_MS 3700
#define GITHUB_COMMIT_NOW_AT_MS 3900
#define GITHUB_COMMIT_TEXT_FADE_MS 350
#define GITHUB_COMMIT_FADE_OUT_AT_MS 11500
#define GITHUB_COMMIT_END_MS 12000
#define GITHUB_COMMIT_TRAIL 6     // pictures of the flying square, including itself
#define GITHUB_COMMIT_TRAIL_MS 22 // from one to the next
#define GITHUB_REPO_SLIDE_MS_PER_PIXEL 28 // a long name slides from side to side

#endif // GITHUB_SETTINGS_H
