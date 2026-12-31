#ifndef EASING_H
#define EASING_H

#include <Arduino.h>

/*
 * Small formulas for animations. An animation asks "how far am I?" with progress(), and an ease function turns that
 * into a movement that looks natural. All times are in ms; progress and results are 0 to 1.
 */

// How much of a part of an animation is over: 0 before it starts, 1 when it is complete.
inline float progress(uint32_t time, uint32_t start, uint32_t duration)
{
  return time <= start ? 0.0f : fminf(float(time - start) / duration, 1.0f);
}

// Fast at first, then slower.
inline float easeOut(float progress)
{
  const float left = 1.0f - constrain(progress, 0.0f, 1.0f);
  return 1.0f - left * left * left;
}

// Slow at both ends.
inline float easeInOut(float progress)
{
  progress = constrain(progress, 0.0f, 1.0f);
  return progress * progress * (3.0f - 2.0f * progress);
}

// Goes a little too far (above 1), then settles.
inline float easeOvershoot(float progress)
{
  const float left = constrain(progress, 0.0f, 1.0f) - 1.0f;
  return 1.0f + 2.7f * left * left * left + 1.7f * left * left;
}

// A smooth wave that repeats: 0 at the start of each period, 1 in the middle.
inline float wave(uint32_t time, uint32_t period)
{
  return 0.5f - 0.5f * cosf(2.0f * float(PI) * float(time % period) / float(period));
}

// A smooth bump: 1 in the center, 0 from halfWidth on.
inline float bump(float distance, float halfWidth)
{
  distance = fabsf(distance);
  return distance >= halfWidth ? 0.0f : 0.5f + 0.5f * cosf(float(PI) * distance / halfWidth);
}

#endif // EASING_H
