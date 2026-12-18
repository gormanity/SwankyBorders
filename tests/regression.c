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

  table_free(&g_windows);
  table_free(&g_blacklist);
  table_free(&g_whitelist);
  return 0;
}
