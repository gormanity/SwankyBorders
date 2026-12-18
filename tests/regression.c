// Exercise the real parser without registering a port or touching user windows.
#define main borders_main
#include "../src/main.c"
#undef main
#include <assert.h>

int main(void) {
  table_init(&g_windows, 16, hash_windows, cmp_windows);
  table_init(&g_blacklist, 16, hash_blacklist, cmp_blacklist);
  table_init(&g_whitelist, 16, hash_blacklist, cmp_blacklist);
  char incomplete[] = "width=12\0width=9";
  message_handler(incomplete, sizeof(incomplete) - 1);
  assert(g_settings.border_width == 4);
  char legacy[] = "width=7\0\0padding";
  message_handler(legacy, sizeof(legacy) - 1);
  assert(g_settings.border_width == 7);

  struct settings override = g_settings;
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
