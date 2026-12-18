#include "events.h"
#include <libproc.h>
#include <string.h>
#include "misc/extern.h"
#include "windows.h"
#include "border.h"
#include "misc/window.h"

extern struct table g_windows;
extern pid_t g_pid;

#ifdef DEBUG
static void dump_event(void* data, size_t data_length) {
  for (int i = 0; i < data_length; i++) {
    printf("%02x ", *((unsigned char*)data + i));
  }
  printf("\n");
}

static void event_watcher(uint32_t event, void* data, size_t data_length, void* context) {
  static int count = 0;
  printf("(%d) Event: %d; Payload:\n", ++count, event);
  dump_event(data, data_length);
}
#endif

static bool is_own_window(int cid, uint32_t wid) {
  int wid_cid = 0;
  SLSGetWindowOwner(cid, wid, &wid_cid);
  pid_t pid = 0;
  SLSConnectionGetPID(wid_cid, &pid);
  return pid == g_pid;
}

static bool overview_active;

bool mission_control_active(void) {
  return overview_active;
}

// On macOS 27 the Spaces bar can appear before the full-display backdrop
// during an interactive swipe. Either window is enough to hide borders.
static bool overview_frame(int level, CGRect frame) {
  CGDirectDisplayID display;
  uint32_t count = 0;
  CGPoint center = CGPointMake(CGRectGetMidX(frame), CGRectGetMidY(frame));
  if (CGGetDisplaysWithPoint(center, 1, &display, &count) || !count) return false;
  return overview_matches_display(level, frame, CGDisplayBounds(display));
}

static int overview_level(int cid, uint32_t wid) {
  int64_t level = 0;
  int owner = 0;
  pid_t pid = 0;
  char name[64];
  CGRect frame;
  return !SLSGetWindowLevel(cid, wid, &level) && (level == 14 || level == 19)
         && !SLSGetWindowOwner(cid, wid, &owner)
         && !SLSConnectionGetPID(owner, &pid)
         && proc_name(pid, name, sizeof(name)) > 0
         && !strcmp(name, "WindowManager")
         && !SLSGetWindowBounds(cid, wid, &frame)
         && overview_frame(level, frame) ? (int)level : 0;
}

// The Spaces bar appears first on entry and lingers after the desktop
// has settled on exit. Prefer the backdrop when both are present.
static int visible_overview_level(uint32_t* backdrop) {
  CFArrayRef list = CGWindowListCreate(kCGWindowListOptionOnScreenOnly, 0);
  if (!list) return -1;
  // During overview, checking the known ID avoids querying every window
  // through SkyLight on every tick. Rescan if another display takes over.
  if (*backdrop && CFArrayContainsValue(list, CFRangeMake(0, CFArrayGetCount(list)),
                                        (void*)(uintptr_t)*backdrop)) {
    CFRelease(list);
    return 19;
  }
  int cid = SLSMainConnectionID();
  int level = 0;
  for (CFIndex i = 0; i < CFArrayGetCount(list); ++i) {
    uint32_t wid = (uint32_t)(uintptr_t)CFArrayGetValueAtIndex(list, i);
    int candidate = overview_level(cid, wid);
    if (!candidate) continue;
    level = candidate;
    if (level == 19) {
      *backdrop = wid;
      break;
    }
  }
  CFRelease(list);
  return level;
}

// Quartz reports animated positions. SkyLight reports the destination.
static bool windows_settled(void) {
  CFArrayRef list = CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly, 0);
  if (!list) return false;
  bool matched = false;
  for (CFIndex i = 0; i < CFArrayGetCount(list); ++i) {
    CFDictionaryRef info = CFArrayGetValueAtIndex(list, i);
    CFNumberRef number = CFDictionaryGetValue(info, kCGWindowNumber);
    uint32_t wid;
    if (!number || !CFNumberGetValue(number, kCFNumberSInt32Type, &wid)) continue;
    struct border* border = table_find(&g_windows, &wid);
    if (!border || !border->wid) continue;
    CGRect current, target;
    CFDictionaryRef bounds = CFDictionaryGetValue(info, kCGWindowBounds);
    if (!bounds || !CGRectMakeWithDictionaryRepresentation(bounds, &current)
        || SLSGetWindowBounds(border->cid, wid, &target)
        || !overview_window_settled(current, target)) {
      matched = false;
      break;
    }
    matched = true;
  }
  CFRelease(list);
  return matched;
}

static void check_overview_exit(uint32_t backdrop) {
  int delay_ms = backdrop ? 16 : 50;
  dispatch_after(dispatch_time(DISPATCH_TIME_NOW, delay_ms * NSEC_PER_MSEC),
                 dispatch_get_main_queue(), ^{
    uint32_t current = backdrop;
    int level = visible_overview_level(&current);
    // A trackpad swipe can drop the backdrop hundreds of milliseconds
    // before the windows finish moving. Keep checking through that tail.
    bool settling = level == 14 && backdrop;
    if (!overview_finished(level, settling && windows_settled())) {
      check_overview_exit(current);
      return;
    }
    overview_active = false;
    windows_draw_borders_on_current_spaces(&g_windows, true);
    windows_determine_and_focus_active_window(&g_windows);
  });
}

static void enter_overview(uint32_t backdrop) {
  overview_active = true;
  // Order all overlays out in one commit before the first animated frame.
  CFTypeRef transaction = SLSTransactionCreate(SLSMainConnectionID());
  for (int i = 0; i < g_windows.capacity; ++i) {
    for (struct bucket* b = g_windows.buckets[i]; b; b = b->next) {
      struct border* border = b->value;
      if (!border) continue;
      if (border->proxy) border_hide(border->proxy);
      if (!transaction) border_hide(border);
      else if (border->wid)
        SLSTransactionOrderWindow(transaction, border->wid, 0, border->target_wid);
    }
  }
  if (transaction) {
    SLSTransactionCommit(transaction, 0);
    CFRelease(transaction);
  }
  // Creation can precede visibility. Only an on-screen backdrop arms early exit.
  check_overview_exit(backdrop);
}

static void window_spawn_handler(uint32_t event, void* data, size_t length, int cid) {
  struct table* windows = &g_windows;
  uint32_t wid;
  uint64_t sid;
  if (!decode_window_spawn(data, length, &sid, &wid)) return;

  if (!wid || !sid || is_own_window(cid, wid)) return;

  if (event == EVENT_WINDOW_CREATE) {
    if (!overview_active && overview_level(cid, wid)) enter_overview(0);
    if (windows_window_create(windows, wid, sid)) {
      debug("Window Created: %d %d\n", wid, sid);
      windows_determine_and_focus_active_window(windows);
    }
  } else if (event == EVENT_WINDOW_DESTROY) {
    if (windows_window_destroy(windows, wid, sid)) {
      debug("Window Destroyed: %d %d\n", wid, sid);
    }
    windows_determine_and_focus_active_window(windows);
  }
}

static void window_modify_handler(uint32_t event, void* data, size_t length, int cid) {
  uint32_t wid;
  if (!data || length < sizeof(wid)) return;
  memcpy(&wid, data, sizeof(wid));
  struct table* windows = &g_windows;

  if (is_own_window(cid, wid)) return;

  if (event == EVENT_WINDOW_MOVE) {
    debug("Window Move: %d\n", wid);
    windows_window_move(windows, wid);
  } else if (event == EVENT_WINDOW_RESIZE) {
    debug("Window Resize: %d\n", wid);
    windows_window_update(windows, wid);
  } else if (event == EVENT_WINDOW_REORDER) {
    debug("Window Reorder (and focus): %d\n", wid);
    windows_window_update(windows, wid);
    DELAY_ASYNC_EXEC_ON_MAIN_THREAD(10000, {
      windows_determine_and_focus_active_window(windows);
    });
  } else if (event == EVENT_WINDOW_LEVEL) {
    debug("Window Level: %d\n", wid);
    windows_window_update(windows, wid);
  } else if (event == EVENT_WINDOW_TITLE || event == EVENT_WINDOW_UPDATE) {
    debug("Window Focus\n");
    DELAY_ASYNC_EXEC_ON_MAIN_THREAD(50000, {
      windows_determine_and_focus_active_window(windows);
    });
  } else if (event == EVENT_WINDOW_UNHIDE) {
    debug("Window Unhide: %d\n", wid);
    windows_window_unhide(windows, wid);
  } else if (event == EVENT_WINDOW_HIDE) {
    debug("Window Hide: %d\n", wid);
    windows_window_hide(windows, wid);
  } else if (event == EVENT_WINDOW_CLOSE) {
    debug("Window Close: %d\n", wid);
    windows_window_destroy(windows, wid, 0);
  }
}

static void front_app_handler() {
  debug("Window Focus\n");
  DELAY_ASYNC_EXEC_ON_MAIN_THREAD(50000, {
    windows_determine_and_focus_active_window(&g_windows);
  });
}

static void space_handler() {
  border_space_change_begin();
  // Not all native-fullscreen windows have yet updated their space id...
  DELAY_ASYNC_EXEC_ON_MAIN_THREAD(20000, {
    windows_draw_borders_on_current_spaces(&g_windows, false);
  });
}

void events_register(int cid) {
  uint32_t backdrop = 0;
  if (visible_overview_level(&backdrop) > 0) enter_overview(backdrop);
  void* cid_ctx = (void*)(intptr_t)cid;

  SLSRegisterNotifyProc(window_modify_handler, EVENT_WINDOW_CLOSE, cid_ctx);
  SLSRegisterNotifyProc(window_modify_handler, EVENT_WINDOW_MOVE, cid_ctx);
  SLSRegisterNotifyProc(window_modify_handler, EVENT_WINDOW_RESIZE, cid_ctx);
  SLSRegisterNotifyProc(window_modify_handler, EVENT_WINDOW_LEVEL, cid_ctx);
  SLSRegisterNotifyProc(window_modify_handler, EVENT_WINDOW_UNHIDE, cid_ctx);
  SLSRegisterNotifyProc(window_modify_handler, EVENT_WINDOW_HIDE, cid_ctx);
  SLSRegisterNotifyProc(window_modify_handler, EVENT_WINDOW_TITLE, cid_ctx);
  SLSRegisterNotifyProc(window_modify_handler, EVENT_WINDOW_REORDER, cid_ctx);
  SLSRegisterNotifyProc(window_modify_handler, EVENT_WINDOW_UPDATE, cid_ctx);
  SLSRegisterNotifyProc(window_spawn_handler, EVENT_WINDOW_CREATE, cid_ctx);
  SLSRegisterNotifyProc(window_spawn_handler, EVENT_WINDOW_DESTROY, cid_ctx);

  SLSRegisterNotifyProc(space_handler, EVENT_SPACE_CHANGE, cid_ctx);

  SLSRegisterNotifyProc(front_app_handler, EVENT_FRONT_CHANGE, cid_ctx);

#ifdef DEBUG
  for (int i = 0; i < 2000; i++) {
    SLSRegisterNotifyProc(event_watcher, i, NULL);
  }
#endif
}
