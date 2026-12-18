// Exercise the real parser without registering a port or touching user windows.
#define main borders_main
#include "../src/main.c"
#undef main
#include <assert.h>

void test_animation_startup(void);

int main(void) {
  test_animation_startup();
  table_init(&g_windows, 16, hash_windows, cmp_windows);
  table_init(&g_blacklist, 16, hash_blacklist, cmp_blacklist);
  table_init(&g_whitelist, 16, hash_blacklist, cmp_blacklist);
  char incomplete[] = "width=12\0width=9";
  message_handler(incomplete, sizeof(incomplete) - 1);
  assert(g_settings.border_width == 4);
  char legacy[] = "width=7\0\0padding";
  message_handler(legacy, sizeof(legacy) - 1);
  assert(g_settings.border_width == 7);

  char* invalid[] = {
    "width=nan", "width=inf", "width=-2", "width=5oops", "width=",
    "order=anything", "style=unknown", "apply-to=0", "apply-to=-1",
    "apply-to=4294967296", "apply-to=12x", "active_color=0x123456789",
    "inactive_color=glow(0xff", "background_color=0x1oops",
    "active_color=gradient(top_left=0x1,bottom_right=0x2)junk"
  };
  for (size_t i = 0; i < sizeof(invalid)/sizeof(*invalid); ++i) {
    char* args[] = {"width=3", "blacklist=Finder", invalid[i]};
    assert(!parse_settings(&g_settings, 3, args));
    assert(g_settings.border_width == 7 && !g_blacklist.count);
  }
  char mixed[] = "apply-to=1234\0blacklist=Finder";
  char reverse[] = "whitelist=Preview\0apply-to=1234";
  char partial[] = "width=10\0style=unknown";
  message_handler(mixed, sizeof(mixed));
  message_handler(reverse, sizeof(reverse));
  message_handler(partial, sizeof(partial));
  assert(!g_blacklist.count && !g_whitelist.count && g_settings.border_width == 7);
  struct settings override = g_settings;
  char* valid[] = {"width=0", "active_color=glow(0xff000000)",
                   "inactive_color=gradient(top_right=0x1,bottom_left=0x2)"};
  assert(parse_settings(&override, 3, valid) == BORDER_UPDATE_MASK_ALL);
  assert(override.border_width == 0 && override.active_window.stype == COLOR_STYLE_GLOW);
  assert(override.inactive_window.gradient.direction == TR_TO_BL);
  assert(override.inactive_window.gradient.color2 == 2);
  char* list = "blacklist=Finder,Preview";
  parse_settings(&g_settings, 1, &list);
  parse_settings(&override, 1, &list);
  assert(g_blacklist.count == 2 && table_find(&g_blacklist, "Finder"));
  list = "blacklist=";
  parse_settings(&g_settings, 1, &list);
  assert(!g_blacklist_enabled && !g_blacklist.count);

  struct mach_message msg = {0};
  msg.header.msgh_size = sizeof(msg);
  msg.header.msgh_bits = MACH_MSGH_BITS_COMPLEX;
  msg.msgh_descriptor_count = 1;
  msg.descriptor.type = MACH_MSG_OOL_DESCRIPTOR;
  msg.descriptor.address = legacy;
  msg.descriptor.size = sizeof(legacy);
  assert(mach_message_valid(&msg, sizeof(msg)));
  assert(!mach_message_valid(&msg, sizeof(msg) - 1));
  msg.msgh_descriptor_count = 0;
  assert(!mach_message_valid(&msg, sizeof(msg)));

  uint64_t sid = 0;
  uint32_t wid = 0;
  unsigned char bytes[] = {0, 1,0,0,0,2,0,0,0, 3,0,0,0};
  assert(!decode_window_spawn(bytes + 1, 11, &sid, &wid));
  assert(decode_window_spawn(bytes + 1, 12, &sid, &wid));
  assert(sid == 0x200000001ULL && wid == 3);
  CFArrayRef empty = cfarray_of_cfnumbers(NULL, 4, 0, kCFNumberSInt32Type);
  assert(empty && CFArrayGetCount(empty) == 0);
  CFRelease(empty);

  // A swipe can reverse before the full-screen backdrop ever appears.
  CGRect secondary = CGRectMake(-1920, -180, 1920, 1080);
  CGRect bar = CGRectMake(-1920, -180, 1920, 88);
  assert(overview_matches_display(14, bar, secondary));
  assert(overview_matches_display(19, secondary, secondary));
  assert(!overview_matches_display(19, bar, secondary));
  assert(!overview_matches_display(14, CGRectOffset(bar, 0, 1), secondary));
  assert(!overview_matches_display(14, CGRectInset(bar, 1, 0), secondary));
  assert(!overview_matches_display(14, secondary, secondary));

  // Recorded trackpad exit: the backdrop vanished while windows were
  // still far from home. The Spaces bar persisted past the final frame.
  int offsets[] = {2840, 1867, 15, 8, 4, 2, 1, 0};
  for (int i = 0; i < 8; ++i) {
    bool settled = overview_window_settled(CGRectOffset(secondary, offsets[i], 0), secondary);
    assert(overview_finished(14, settled) == (i >= 5));
  }
  assert(!overview_window_settled(CGRectInset(secondary, 0, 4), secondary));
  assert(!overview_finished(14, false));
  assert(overview_finished(0, false));
  assert(!overview_finished(19, true));
  assert(!overview_finished(-1, true));
  assert(overview_finished(14, true));
  assert(overview_finished(0, true));

  assert(!valid_proxy_size(CGSizeMake(0, 100)));
  assert(!valid_proxy_size(CGSizeMake(100, NAN)));
  assert(valid_proxy_size(CGSizeMake(640, 480)));
  assert(animation_frame_time((CVTime){0}) == 1e6 / 60);
  assert(animation_frame_time((CVTime){1, 120, 0}) == 1e6 / 120);
  struct animation animation;
  animation_init(&animation);
  assert(!animation_start(&animation, NULL, malloc(1)));
  assert(!animation.link && !animation.context);
  animation_stop(&animation);

  struct border b = { .focused = true };
  assert(border_sub_level(&b, &g_settings, 2) == 2);
  g_settings.border_order = BORDER_ORDER_ABOVE;
  assert(border_sub_level(&b, &g_settings, 2) == 3);
  assert(border_sub_level(&b, &g_settings, INT32_MAX) == INT32_MAX);
  b.is_proxy = true;
  assert(border_sub_level(&b, &g_settings, 2) == 2);
  b.is_proxy = b.focused = false;
  assert(border_sub_level(&b, &g_settings, 2) == 2);

  // A window can disappear and its ID be reused within a Space transition.
  struct border* old = calloc(1, sizeof(*old));
  uint32_t target = 123;
  old->target_wid = target;
  old->wid = 1;
  table_add(&g_windows, &target, old);
  border_space_change_begin();
  border_update(old, true);
  uint64_t first = old->pending_update;
  border_unhide(old);
  assert(first && old->pending_update != first);
  table_remove(&g_windows, &target);
  free(old);
  table_add(&g_windows, &target, &b);
  CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.15, false);
  assert(!b.pending_update);
  table_free(&g_windows);
  table_free(&g_blacklist);
  table_free(&g_whitelist);
  return 0;
}
