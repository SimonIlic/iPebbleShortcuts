#include <pebble.h>
#include "c/shortcuts.h"
#include "c/modules/comm.h"
#include "c/user_interface/menu_window.h"
#include "c/user_interface/quickfire_window.h"

#define CELL_HEIGHT ((const int16_t) 44)

static Window *s_menu_window;
static MenuLayer *s_menu_layer;
static MenuItem *s_items;
static uint8_t s_item_count;
static TextLayer *s_sending_layer;
static AppTimer *s_sending_timer;

//! Get the display name for a menu item
static const char *item_display_name(MenuItem *item) {
  return (item->type == MENU_ITEM_FOLDER) ? item->folder.name : item->shortcut.name;
}

//! Hide the "Sending..." overlay
static void hide_sending_overlay(void *data) {
  s_sending_timer = NULL;
  if (s_sending_layer) {
    layer_set_hidden(text_layer_get_layer(s_sending_layer), true);
  }
}

//! Show brief "Sending..." overlay
static void show_sending_overlay(void) {
  if (s_sending_layer) {
    layer_set_hidden(text_layer_get_layer(s_sending_layer), false);
    if (s_sending_timer) { app_timer_cancel(s_sending_timer); }
    s_sending_timer = app_timer_register(1500, hide_sending_overlay, NULL);
  }
}

static uint16_t get_num_rows_callback(MenuLayer *menu_layer, uint16_t section_index, void *context) {
  return s_item_count;
}

static int16_t get_cell_height_callback(struct MenuLayer *menu_layer, MenuIndex *cell_index, void *context) {
  #ifdef PBL_ROUND
  return menu_layer_is_index_selected(menu_layer, cell_index) ?
    MENU_CELL_ROUND_FOCUSED_SHORT_CELL_HEIGHT : MENU_CELL_ROUND_UNFOCUSED_TALL_CELL_HEIGHT;
  #else
  return CELL_HEIGHT;
  #endif
}

//! Draw a menu row with the item name; folders get a ">" suffix
static void draw_row_callback(GContext *ctx, const Layer *cell_layer, MenuIndex *cell_index, void *context) {
  if (cell_index->row >= s_item_count) { return; }

  MenuItem *item = &s_items[cell_index->row];
  const char *name = item_display_name(item);

  GRect bounds = layer_get_bounds(cell_layer);
  GRect text_rect = GRect(
    PBL_IF_RECT_ELSE(8, 20),
    (bounds.size.h - 24) / 2,
    bounds.size.w - PBL_IF_RECT_ELSE(16, 40),
    24
  );

  if (item->type == MENU_ITEM_FOLDER) {
    // Draw folder name with ">" suffix
    static char buf[MAX_NAME_LENGTH + 4];
    snprintf(buf, sizeof(buf), "%s  >", name);
    graphics_draw_text(ctx, buf,
      fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD),
      text_rect, GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  } else {
    graphics_draw_text(ctx, name,
      fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD),
      text_rect, GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);
  }
}

//! Handle selection of a menu item
static void select_callback(ClickRecognizerRef ref, void *ctx) {
  uint8_t row = menu_layer_get_selected_index(s_menu_layer).row;
  if (row >= s_item_count) { return; }

  MenuItem *item = &s_items[row];

  if (item->type == MENU_ITEM_SHORTCUT) {
    vibes_short_pulse();
    show_sending_overlay();
    comm_fire_shortcut(item->shortcut.name);

  } else if (item->type == MENU_ITEM_FOLDER) {
    Folder *folder = &item->folder;
    if (folder->child_count == 0) { return; }

    // Allocate MenuItems for folder children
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

//! Wrap-around up navigation
static void up_callback(ClickRecognizerRef ref, void *ctx) {
  if (menu_layer_get_selected_index(s_menu_layer).row == 0) {
    menu_layer_set_selected_index(s_menu_layer,
      (MenuIndex) { .row = s_item_count - 1, .section = 0 },
      MenuRowAlignCenter, true);
  } else {
    menu_layer_set_selected_next(s_menu_layer, true, MenuRowAlignCenter, true);
  }
}

//! Wrap-around down navigation
static void down_callback(ClickRecognizerRef ref, void *ctx) {
  if (menu_layer_get_selected_index(s_menu_layer).row == s_item_count - 1) {
    menu_layer_set_selected_index(s_menu_layer,
      (MenuIndex) { .row = 0, .section = 0 },
      MenuRowAlignCenter, true);
  } else {
    menu_layer_set_selected_next(s_menu_layer, false, MenuRowAlignCenter, true);
  }
}

static void click_config_handler(void *ctx) {
  window_single_repeating_click_subscribe(BUTTON_ID_UP, 200, up_callback);
  window_single_repeating_click_subscribe(BUTTON_ID_DOWN, 200, down_callback);
  window_single_click_subscribe(BUTTON_ID_SELECT, select_callback);
}

static void menu_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  // Create the menu layer
  s_menu_layer = menu_layer_create(bounds);
  menu_layer_pad_bottom_enable(s_menu_layer, false);
  window_set_click_config_provider(window, (ClickConfigProvider) click_config_handler);
  menu_layer_set_callbacks(s_menu_layer, NULL, (MenuLayerCallbacks) {
    .get_num_rows = get_num_rows_callback,
    .draw_row = draw_row_callback,
    .get_cell_height = get_cell_height_callback,
  });

  menu_layer_set_highlight_colors(s_menu_layer, GColorCobaltBlue, GColorWhite);
  menu_layer_set_normal_colors(s_menu_layer, GColorBlack, GColorWhite);

  layer_add_child(window_layer, menu_layer_get_layer(s_menu_layer));

  // Create the "Sending..." overlay (hidden by default)
  s_sending_layer = text_layer_create(GRect(0, bounds.size.h / 2 - 15, bounds.size.w, 30));
  text_layer_set_background_color(s_sending_layer, GColorBlack);
  text_layer_set_text_color(s_sending_layer, GColorWhite);
  text_layer_set_font(s_sending_layer, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
  text_layer_set_text_alignment(s_sending_layer, GTextAlignmentCenter);
  text_layer_set_text(s_sending_layer, "Sending...");
  layer_set_hidden(text_layer_get_layer(s_sending_layer), true);
  layer_add_child(window_layer, text_layer_get_layer(s_sending_layer));
}

static void menu_window_unload(Window *window) {
  if (s_sending_timer) { app_timer_cancel(s_sending_timer); s_sending_timer = NULL; }
  if (s_sending_layer) { text_layer_destroy(s_sending_layer); s_sending_layer = NULL; }
  if (s_menu_layer) { menu_layer_destroy(s_menu_layer); s_menu_layer = NULL; }

  // Free heap-allocated children if this was a sub-window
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

  window_destroy(s_menu_window);
  s_menu_window = NULL;
}

void menu_window_push(MenuItem *items, uint8_t count) {
  if (s_menu_window) { return; }

  s_items = items;
  s_item_count = count;
  s_sending_timer = NULL;

  s_menu_window = window_create();
  window_set_background_color(s_menu_window, GColorBlack);
  window_set_window_handlers(s_menu_window, (WindowHandlers) {
    .load = menu_window_load,
    .unload = menu_window_unload,
  });
  window_stack_push(s_menu_window, true);
}
