#include "parse.h"
#include "border.h"
#include "hashtable.h"
#include <stdlib.h>
#include <errno.h>
#include <math.h>

static bool str_starts_with(char* string, char* prefix) {
  if (!string || !prefix) return false;
  if (strlen(string) < strlen(prefix)) return false;
  if (strncmp(prefix, string, strlen(prefix)) == 0) return true;
  return false;
}

static bool parse_list(struct table* list, char* token) {
  char* copy = strdup(token);
  if (!copy) return false;

  char* name;
  char* cursor = copy;
  bool entry_found = false;

  table_clear(list);
  while((name = strsep(&cursor, ","))) {
    if (strlen(name) > 0) {
      _table_add(list, name, strlen(name) + 1, (void*)true);
      entry_found = true;
    }
  }
  free(copy);
  return entry_found;
}

static bool parse_hex(char** token, uint32_t* color) {
  if (strncmp(*token, "0x", 2)) return false;
  char* digits = *token + 2;
  size_t length = strspn(digits, "0123456789abcdefABCDEF");
  if (!length || length > 8) return false;
  *color = strtoul(digits, token, 16);
  return true;
}

static bool parse_color(struct color_style* style, char* value) {
  if (str_starts_with(value, "glow(")) {
    value += 5;
    style->stype = COLOR_STYLE_GLOW;
    return parse_hex(&value, &style->color) && !strcmp(value, ")");
  }
  if (str_starts_with(value, "gradient(")) {
    value += 9;
    bool left = str_starts_with(value, "top_left=");
    if (!left && !str_starts_with(value, "top_right=")) return false;
    value += left ? strlen("top_left=") : strlen("top_right=");
    char* second = left ? ",bottom_right=" : ",bottom_left=";
    style->stype = COLOR_STYLE_GRADIENT;
    style->gradient.direction = left ? TL_TO_BR : TR_TO_BL;
    if (!parse_hex(&value, &style->gradient.color1)
        || !str_starts_with(value, second)) return false;
    value += strlen(second);
    return parse_hex(&value, &style->gradient.color2) && !strcmp(value, ")");
  }
  style->stype = COLOR_STYLE_SOLID;
  return parse_hex(&value, &style->color) && !*value;
}

uint32_t parse_settings(struct settings* settings, int count, char** arguments) {
  struct settings next = *settings;
  char *blacklist = NULL, *whitelist = NULL;
  uint32_t mask = 0;
  bool global = false;
  for (int i = 0; i < count; i++) {
    char* arg = arguments[i];
    char* value = strchr(arg, '=');
    if (!value) goto invalid;
    ++value;
    if (str_starts_with(arg, "active_color=")) {
      if (!parse_color(&next.active_window, value)) goto invalid;
      mask |= BORDER_UPDATE_MASK_ACTIVE;
    } else if (str_starts_with(arg, "inactive_color=")) {
      if (!parse_color(&next.inactive_window, value)) goto invalid;
      mask |= BORDER_UPDATE_MASK_INACTIVE;
    } else if (str_starts_with(arg, "background_color=")) {
      if (!parse_color(&next.background, value)
          || next.background.stype != COLOR_STYLE_SOLID) goto invalid;
      next.show_background = next.background.color & 0xff000000;
      mask |= BORDER_UPDATE_MASK_ALL;
    } else if (str_starts_with(arg, "blacklist=") || str_starts_with(arg, "whitelist=")) {
      if (*arg == 'b') blacklist = value;
      else whitelist = value;
      global = true;
      mask |= BORDER_UPDATE_MASK_RECREATE_ALL;
    } else if (str_starts_with(arg, "width=")) {
      char* end;
      errno = 0;
      float width = strtof(value, &end);
      if (errno || end == value || *end || !isfinite(width) || width < 0) goto invalid;
      next.border_width = width;
      mask |= BORDER_UPDATE_MASK_ALL;
    } else if (!strcmp(arg, "order=above") || !strcmp(arg, "order=below")) {
      next.border_order = !strcmp(value, "above") ? BORDER_ORDER_ABOVE : BORDER_ORDER_BELOW;
      mask |= BORDER_UPDATE_MASK_ALL;
    } else if (str_starts_with(arg, "style=")) {
      if (!strcmp(value, "round")) next.border_style = BORDER_STYLE_ROUND;
      else if (!strcmp(value, "uniform")) next.border_style = BORDER_STYLE_ROUND_UNIFORM;
      else if (!strcmp(value, "square")) next.border_style = BORDER_STYLE_SQUARE;
      else goto invalid;
      mask |= BORDER_UPDATE_MASK_ALL;
    } else if (!strcmp(arg, "hidpi=on") || !strcmp(arg, "hidpi=off")) {
      next.hidpi = !strcmp(value, "on");
      global = true;
      mask |= BORDER_UPDATE_MASK_RECREATE_ALL;
    } else if (!strcmp(arg, "ax_focus=on") || !strcmp(arg, "ax_focus=off")) {
      next.ax_focus = !strcmp(value, "on");
      global = true;
      mask |= BORDER_UPDATE_MASK_SETTING;
    } else if (str_starts_with(arg, "apply-to=")) {
      if (!*value || value[strspn(value, "0123456789")]) goto invalid;
      unsigned long id = strtoul(value, NULL, 10);
      if (!id || id > UINT32_MAX) goto invalid;
      next.apply_to = id;
      mask |= BORDER_UPDATE_MASK_SETTING;
    } else {
invalid:
      fprintf(stderr, "SwankyBorders: Invalid argument '%s'\n", arg);
      return 0;
    }
  }
  if (next.apply_to && global) {
    fprintf(stderr, "SwankyBorders: Cannot apply global settings to one window.\n");
    return 0;
  }
  if (blacklist) g_blacklist_enabled = parse_list(&g_blacklist, blacklist);
  if (whitelist) g_whitelist_enabled = parse_list(&g_whitelist, whitelist);
  *settings = next;
  return mask;
}
