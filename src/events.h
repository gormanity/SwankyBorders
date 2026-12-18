#pragma once
#include <CoreGraphics/CoreGraphics.h>
#include <stdbool.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

#define EVENT_WINDOW_UPDATE  723

#define EVENT_WINDOW_CLOSE   804
#define EVENT_WINDOW_MOVE    806
#define EVENT_WINDOW_RESIZE  807
#define EVENT_WINDOW_REORDER 808
#define EVENT_WINDOW_LEVEL   811
#define EVENT_WINDOW_UNHIDE  815
#define EVENT_WINDOW_HIDE    816

#define EVENT_WINDOW_TITLE   1322
#define EVENT_WINDOW_CREATE  1325
#define EVENT_WINDOW_DESTROY 1326

#define EVENT_SPACE_CHANGE   1401

#define EVENT_FRONT_CHANGE   1508

// SkyLight sends a 64-bit space ID and a 32-bit window ID. The wire
// payload can be unaligned and lacks the trailing padding of a C struct.
static inline bool decode_window_spawn(const void* data, size_t length,
                                       uint64_t* sid, uint32_t* wid) {
  if (!data || length < sizeof(*sid) + sizeof(*wid)) return false;
  memcpy(sid, data, sizeof(*sid));
  memcpy(wid, (const char*)data + sizeof(*sid), sizeof(*wid));
  return true;
}

static inline bool overview_matches_display(int level, CGRect frame, CGRect screen) {
  if (level == 19) return CGRectEqualToRect(frame, screen);
  return level == 14 && CGPointEqualToPoint(frame.origin, screen.origin)
         && frame.size.width == screen.size.width
         && frame.size.height > 0 && frame.size.height < screen.size.height;
}

// Allow the last few points of easing. Compare edges so a resize cannot
// hide a translation in the opposite direction.
static inline bool overview_window_settled(CGRect current, CGRect target) {
  return fabs(CGRectGetMinX(current) - CGRectGetMinX(target)) <= 3
      && fabs(CGRectGetMaxX(current) - CGRectGetMaxX(target)) <= 3
      && fabs(CGRectGetMinY(current) - CGRectGetMinY(target)) <= 3
      && fabs(CGRectGetMaxY(current) - CGRectGetMaxY(target)) <= 3;
}

// The bar alone means entry until a backdrop has actually been on screen.
// A failed window list query (-1) is not an exit signal.
static inline bool overview_finished(int level, bool exit_settled) {
  return level == 0 || (level == 14 && exit_settled);
}

bool mission_control_active(void);
void events_register(int cid);
