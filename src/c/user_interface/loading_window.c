#include <pebble.h>
#include "c/shortcuts.h"
#include "c/user_interface/loading_window.h"

static Window *s_loading_window;
static TextLayer *s_text_layer;
static const char *s_message;

static void loading_window_load(Window *window) {
  Layer *window_layer = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(window_layer);

  s_text_layer = text_layer_create(GRect(0, bounds.size.h / 2 - 20, bounds.size.w, 40));
  text_layer_set_text_alignment(s_text_layer, GTextAlignmentCenter);
  text_layer_set_font(s_text_layer, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
  text_layer_set_text(s_text_layer, s_message ? s_message : "Loading...");
  layer_add_child(window_layer, text_layer_get_layer(s_text_layer));
}

static void loading_window_unload(Window *window) {
  if (s_loading_window) {
    text_layer_destroy(s_text_layer);
    s_text_layer = NULL;
    window_destroy(s_loading_window);
    s_loading_window = NULL;
  }
}

void loading_window_push(const char *message) {
  s_message = message;
  if (!s_loading_window) {
    s_loading_window = window_create();
    window_set_background_color(s_loading_window, GColorBlack);
    window_set_window_handlers(s_loading_window, (WindowHandlers) {
      .load = loading_window_load,
      .unload = loading_window_unload,
    });
  } else if (s_text_layer) {
    text_layer_set_text(s_text_layer, s_message ? s_message : "Loading...");
    return;
  }
  window_stack_push(s_loading_window, true);
}
