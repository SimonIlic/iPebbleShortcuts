#include <pebble.h>
#include "c/shortcuts.h"
#include "c/modules/comm.h"
#include "c/modules/data.h"
#include "c/user_interface/loading_window.h"

static uint8_t *s_raw_data;
static AppTimer *s_ready_timer;
static bool s_is_ready = false;
static bool s_data_transfer_lock = false;
static bool s_needs_config = false;
static int s_outbox_attempts = 0;
static uint8_t s_session_id = 0;
static bool s_fast_menu = true;

static void comm_bluetooth_event(bool connected);

//! Assemble chunks into a complete buffer and parse when done
static void process_data(DictionaryIterator *dict, uint8_t **data) {
  // Allocate buffer on first chunk (contains TransferLength)
  Tuple *size_t = dict_find(dict, MESSAGE_KEY_TransferLength);
  if (size_t) {
    int size = size_t->value->int32;
    *data = (uint8_t*) malloc(size * sizeof(uint8_t));
    debug(2, "Allocated %d bytes for menu transfer", size);
  }

  // Copy chunk data into buffer
  Tuple *chunk_t = dict_find(dict, MESSAGE_KEY_TransferChunk);
  if (chunk_t) {
    uint8_t *chunk_data = chunk_t->value->data;
    Tuple *chunk_size_t = dict_find(dict, MESSAGE_KEY_TransferChunkLength);
    int chunk_size = chunk_size_t->value->int32;
    Tuple *index_t = dict_find(dict, MESSAGE_KEY_TransferIndex);
    int index = index_t->value->int32;
    memcpy(&(*data)[index], chunk_data, chunk_size);
    debug(3, "Received chunk at index %d, size %d", index, chunk_size);
  }

  // Final chunk received - parse the assembled data
  Tuple *complete_t = dict_find(dict, MESSAGE_KEY_TransferComplete);
  if (complete_t) {
    int total_size = complete_t->value->int32;
    data_unpack_menu(*data, total_size);
    data_persist_menu(*data, total_size);
    free(*data);
    *data = NULL;
    s_data_transfer_lock = false;

    // Pop loading window and push the root menu
    window_stack_pop_all(true);
    data_push_root_window();
  }
}

//! Handle incoming messages from JS
static void inbox(DictionaryIterator *dict, void *context) {
  Tuple *type_t = dict_find(dict, MESSAGE_KEY_TransferType);
  if (!type_t) { return; }

  Tuple *session_t = dict_find(dict, MESSAGE_KEY_Session);

  switch (type_t->value->int32) {
    case TRANSFER_TYPE_MENU:
      if (session_t && session_t->value->uint8 != s_session_id) {
        debug(2, "Rejecting menu chunk: session mismatch (%d vs %d)",
              (int) session_t->value->uint8, (int) s_session_id);
        return;
      }
      debug(3, "Received menu chunk, free: %dB", (int) heap_bytes_free());
      s_needs_config = false;
      process_data(dict, &s_raw_data);
      break;

    case TRANSFER_TYPE_READY:
      debug(2, "JS ready, session id: %d", (int) s_session_id);
      s_is_ready = true;
      // If no menu loaded yet, request it from JS
      if (s_raw_data) { free(s_raw_data); s_raw_data = NULL; }
      if (!menu_config && !data_retrieve_persist()) {
        comm_menu_request();
      } else if (menu_config) {
        // Already have data from persist, just show it
        window_stack_pop_all(true);
        data_push_root_window();
      }
      break;

    case TRANSFER_TYPE_ACK:
      debug(2, "Shortcut acknowledged by JS");
      // ACK received - the quickfire/menu window handles visual feedback
      break;

    case TRANSFER_TYPE_NO_CFG:
      debug(2, "No menu configured on JS side");
      if (!s_needs_config) {
        s_needs_config = true;
        data_clear_persist();
        window_stack_pop_all(true);
        loading_window_push("Open Settings\nto configure");
      }
      break;

    default:
      debug(2, "Unknown transfer type: %d", (int) type_t->value->int32);
      break;
  }
}

//! Send a shortcut fire message to JS
void comm_fire_shortcut(const char *name) {
  if (!s_is_ready) {
    debug(2, "Cannot fire shortcut: JS not ready");
    return;
  }
  DictionaryIterator *dict;
  uint32_t result = app_message_outbox_begin(&dict);
  if (result == APP_MSG_OK) {
    dict_write_uint8(dict, MESSAGE_KEY_TransferType, TRANSFER_TYPE_FIRE);
    dict_write_cstring(dict, MESSAGE_KEY_ShortcutName, name);
    dict_write_end(dict);
    app_message_outbox_send();
    debug(2, "Fired shortcut: %s", name);
  } else {
    debug(2, "Failed to fire shortcut: outbox error %d", (int) result);
  }
}

//! Request menu config from JS
void comm_menu_request(void) {
  if (s_data_transfer_lock) { return; }
  DictionaryIterator *dict;
  uint32_t result = app_message_outbox_begin(&dict);
  if (result == APP_MSG_OK) {
    s_data_transfer_lock = true;
    dict_write_uint8(dict, MESSAGE_KEY_TransferType, TRANSFER_TYPE_MENU);
    dict_write_uint8(dict, MESSAGE_KEY_Session, s_session_id);
    dict_write_end(dict);
    app_message_outbox_send();
    debug(2, "Requested menu data from JS");
  }
}

//! Timer callback: repeatedly send READY until JS responds
static void comm_ready_callback(void *data) {
  if (s_needs_config) {
    s_ready_timer = NULL;
    return;
  }

  if (!s_is_ready) {
    DictionaryIterator *dict;
    uint32_t result = app_message_outbox_begin(&dict);
    if (result == APP_MSG_OK) {
      s_session_id++;
      dict_write_uint8(dict, MESSAGE_KEY_TransferType, TRANSFER_TYPE_READY);
      dict_write_end(dict);
      app_message_outbox_send();
    }
    s_outbox_attempts = MIN(30, s_outbox_attempts + 1);
    debug(3, "Ready attempt %d, waiting %d ms",
          s_outbox_attempts, RETRY_READY_TIMEOUT * s_outbox_attempts);
    s_ready_timer = app_timer_register(
      RETRY_READY_TIMEOUT * s_outbox_attempts, comm_ready_callback, NULL);
  } else {
    s_ready_timer = NULL;
  }
}

//! Start the comm system: called on bluetooth connect or app start
static void comm_callback_start(void *data) {
  data_free();
  s_is_ready = false;
  s_data_transfer_lock = false;
  s_needs_config = false;
  s_outbox_attempts = 0;

  if (s_ready_timer) { app_timer_cancel(s_ready_timer); s_ready_timer = NULL; }

  // Try loading from persistent storage for instant display
  if (s_fast_menu) {
    s_fast_menu = false;
    if (data_retrieve_persist()) {
      window_stack_pop_all(true);
      data_push_root_window();
    }
  }

  app_timer_register(RETRY_READY_TIMEOUT, comm_ready_callback, NULL);
}

//! Handle bluetooth connection state changes
static void comm_bluetooth_event(bool connected) {
  debug(2, "Connection state: %u", connected);
  if (connected) {
    window_stack_pop_all(true);
    loading_window_push(NULL);
    // Delay to avoid SDK race conditions (from Stateful pattern)
    app_timer_register(0, comm_callback_start, NULL);
  } else {
    window_stack_pop_all(true);
    loading_window_push("No connection\nto phone");
  }
}

//! Initialize the communication module
void comm_init(void) {
  s_ready_timer = NULL;
  s_raw_data = NULL;

  app_message_register_inbox_received(inbox);
  app_message_open(INBOX_SIZE, OUTBOX_SIZE);

  connection_service_subscribe((ConnectionHandlers) {
    .pebble_app_connection_handler = comm_bluetooth_event,
    .pebblekit_connection_handler = comm_bluetooth_event
  });
  comm_bluetooth_event(connection_service_peek_pebble_app_connection());
}

//! Deinitialize the communication module
void comm_deinit(void) {
  connection_service_unsubscribe();
  app_message_deregister_callbacks();
  if (s_raw_data) { free(s_raw_data); s_raw_data = NULL; }
  data_free();
  if (s_ready_timer) { app_timer_cancel(s_ready_timer); s_ready_timer = NULL; }
}
