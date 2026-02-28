#include <pebble.h>
#include "c/shortcuts.h"
#include "c/modules/comm.h"
#include "c/user_interface/quickfire_window.h"
#include "c/user_interface/menu_window.h"

static Window *s_quickfire_window;
static TextLayer *s_up_label, *s_mid_label, *s_down_label;
static MenuItem *s_items;
static uint8_t s_item_count;
static AppTimer *s_restore_timer;
static uint8_t s_active_slot; // Which label is showing "Sending..."

//! Get the TextLayer for a button slot (0=up, 1=mid, 2=down)
static TextLayer *label_for_slot(uint8_t slot) {
  switch (slot) {
    case 0: return s_up_label;
    case 1: return s_mid_label;
    case 2: return s_down_label;
    default: return NULL;
  }
}

//! Restore the label text after "Sending..." feedback
static void restore_label_callback(void *data) {
  s_restore_timer = NULL;
  if (s_active_slot < s_item_count) {
    TextLayer *label = label_for_slot(s_active_slot);
    if (label) {
      MenuItem *item = &s_items[s_active_slot];
      if (item->type == MENU_ITEM_FOLDER) {
        // Folder label uses static buffer
        static char folder_buf[MAX_NAME_LENGTH + 2];
        snprintf(folder_buf, sizeof(folder_buf), "%s >", item->folder.name);
        text_layer_set_text(label, folder_buf);
      } else {
        text_layer_set_text(label, item->shortcut.name);
      }
    }
  }
}

//! Fire the item at the given slot index
static void fire_item(uint8_t slot) {
  if (slot >= s_item_count) { return; }

  MenuItem *item = &s_items[slot];

  if (item->type == MENU_ITEM_SHORTCUT) {
    // Visual feedback: show "Sending..." and vibrate
    TextLayer *label = label_for_slot(slot);
    if (label) {
      text_layer_set_text(label, "Sending...");
      s_active_slot = slot;
      if (s_restore_timer) { app_timer_cancel(s_restore_timer); }
      s_restore_timer = app_timer_register(1500, restore_label_callback, NULL);
    }
    vibes_short_pulse();
    comm_fire_shortcut(item->shortcut.name);

  } else if (item->type == MENU_ITEM_FOLDER) {
    // Open folder: push appropriate sub-window for folder contents
    // Build a temporary MenuItem array from the folder's children
    // (children are Shortcuts, so we wrap them as MenuItems)
    Folder *folder = &item->folder;
    if (folder->child_count == 0) { return; }

    // Allocate MenuItems for folder children on heap
    // (freed when the sub-window unloads via user_data)
    MenuItem *children = (MenuItem*) malloc(folder->child_count * sizeof(MenuItem));
    if (!children) { return; }

    for (uint8_t i = 0; i < folder->child_count; i++) {
      children[i].type = MENU_ITEM_SHORTCUT;
      memcpy(&children[i].shortcut, &folder->children[i], sizeof(Shortcut));
    }

    if (folder->child_count <= 3) {
      quickfire_window_push(children, folder->child_count);
    } else {
      menu_window_push(children, folder->child_count);
    }
  }
}

//! Button click handlers - positional mapping
static void up_click_handler(ClickRecognizerRef recognizer, void *context) {
  fire_item(0);
}

static void select_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (s_item_count >= 2) {
    fire_item(1);
  }
}

static void down_click_handler(ClickRecognizerRef recognizer, void *context) {
  if (s_item_count >= 3) {
    fire_item(2);
  }
}

static void click_config_provider(void *context) {
  window_single_click_subscribe(BUTTON_ID_UP, up_click_handler);
  window_single_click_subscribe(BUTTON_ID_SELECT, select_click_handler);
  window_single_click_subscribe(BUTTON_ID_DOWN, down_click_handler);
}

//! Create a label in the given zone (0=top third, 1=middle third, 2=bottom third)
static TextLayer *create_zone_label(GRect bounds, uint8_t zone, const char *text) {
  int16_t zone_height = bounds.size.h / 3;
  GRect frame = GRect(
    PBL_IF_RECT_ELSE(5, 20),
    zone * zone_height,
    bounds.size.w - PBL_IF_RECT_ELSE(10, 40),
    zone_height
  );

  TextLayer *label = text_layer_create(frame);
  text_layer_set_background_color(label, GColorClear);
  text_layer_set_text_color(label, GColorWhite);
  text_layer_set_font(label, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
  text_layer_set_text_alignment(label, GTextAlignmentCenter);
  text_layer_set_overflow_mode(label, GTextOverflowModeTrailingEllipsis);
  text_layer_set_text(label, text);
  return label;
}

// Static buffers for folder label text (need to persist while window is alive)
static char s_folder_bufs[3][MAX_NAME_LENGTH + 2];

static void quickfire_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  // Create labels for each item in its positional slot
  for (uint8_t i = 0; i < 3; i++) {
    const char *text = "";
    if (i < s_item_count) {
      MenuItem *item = &s_items[i];
      if (item->type == MENU_ITEM_FOLDER) {
        snprintf(s_folder_bufs[i], sizeof(s_folder_bufs[i]), "%s >", item->folder.name);
        text = s_folder_bufs[i];
      } else {
        text = item->shortcut.name;
      }
    }

    TextLayer *label = create_zone_label(bounds, i, text);

    switch (i) {
      case 0: s_up_label = label; break;
      case 1: s_mid_label = label; break;
      case 2: s_down_label = label; break;
    }

    // Only show labels for existing items
    if (i < s_item_count) {
      layer_add_child(window_layer, text_layer_get_layer(label));
    }
  }
}

static void quickfire_window_unload(Window *window) {
  if (s_restore_timer) { app_timer_cancel(s_restore_timer); s_restore_timer = NULL; }
  text_layer_destroy(s_up_label);
  text_layer_destroy(s_mid_label);
  text_layer_destroy(s_down_label);
  s_up_label = s_mid_label = s_down_label = NULL;

  // Free heap-allocated children if this was a sub-window (folder contents)
  // We check if s_items points inside the global menu_config or was malloc'd
  if (menu_config) {
    bool is_global = (s_items >= menu_config->items &&
                      s_items < menu_config->items + MAX_MENU_ITEMS);
    if (!is_global) {
      free(s_items);
    }
  } else {
    free(s_items);
  }
  s_items = NULL;

  window_destroy(s_quickfire_window);
  s_quickfire_window = NULL;
}

void quickfire_window_push(MenuItem *items, uint8_t count) {
  if (s_quickfire_window) { return; }

  s_items = items;
  s_item_count = MIN(count, 3);
  s_restore_timer = NULL;

  s_quickfire_window = window_create();
  window_set_background_color(s_quickfire_window, GColorBlack);
  window_set_click_config_provider(s_quickfire_window, click_config_provider);
  window_set_window_handlers(s_quickfire_window, (WindowHandlers) {
    .load = quickfire_window_load,
    .unload = quickfire_window_unload,
  });
  window_stack_push(s_quickfire_window, true);
}
