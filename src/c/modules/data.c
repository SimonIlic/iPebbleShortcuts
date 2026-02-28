#include <pebble.h>
#include "c/shortcuts.h"
#include "c/modules/data.h"
#include "c/user_interface/menu_window.h"
#include "c/user_interface/quickfire_window.h"
#include "c/user_interface/loading_window.h"

MenuConfig *menu_config = NULL;

//! Push the appropriate root window based on item count
void data_push_root_window(void) {
  if (!menu_config || menu_config->item_count == 0) { return; }

  if (menu_config->item_count <= 3) {
    quickfire_window_push(menu_config->items, menu_config->item_count);
  } else {
    menu_window_push(menu_config->items, menu_config->item_count);
  }
}

//! Unpack binary menu data into the global MenuConfig struct
//! Binary format:
//!   [item_count: 1B]
//!   Per item:
//!     [type: 1B] [name_len: 1B] [name: name_len bytes, null-terminated]
//!     If folder: [child_count: 1B]
//!       Per child: [name_len: 1B] [name: name_len bytes, null-terminated]
void data_unpack_menu(uint8_t *data, int data_size) {
  data_free();

  menu_config = (MenuConfig*) malloc(sizeof(MenuConfig));
  if (!menu_config) { return; }
  memset(menu_config, 0, sizeof(MenuConfig));

  int ptr = 0;
  if (ptr >= data_size) { return; }

  uint8_t item_count = data[ptr++];
  item_count = MIN(item_count, MAX_MENU_ITEMS);
  menu_config->item_count = item_count;

  for (uint8_t i = 0; i < item_count && ptr < data_size; i++) {
    MenuItem *item = &menu_config->items[i];
    item->type = (MenuItemType) data[ptr++];

    if (ptr >= data_size) break;
    uint8_t name_len = data[ptr++];
    name_len = MIN(name_len, MAX_NAME_LENGTH);

    if (item->type == MENU_ITEM_FOLDER) {
      memset(item->folder.name, 0, MAX_NAME_LENGTH);
      if (ptr + name_len <= data_size) {
        strncpy(item->folder.name, (char*) &data[ptr], name_len);
      }
      ptr += name_len;

      if (ptr >= data_size) break;
      uint8_t child_count = data[ptr++];
      child_count = MIN(child_count, MAX_FOLDER_ITEMS);
      item->folder.child_count = child_count;

      for (uint8_t j = 0; j < child_count && ptr < data_size; j++) {
        uint8_t cname_len = data[ptr++];
        cname_len = MIN(cname_len, MAX_NAME_LENGTH);
        memset(item->folder.children[j].name, 0, MAX_NAME_LENGTH);
        if (ptr + cname_len <= data_size) {
          strncpy(item->folder.children[j].name, (char*) &data[ptr], cname_len);
        }
        ptr += cname_len;
      }
    } else {
      // Shortcut
      memset(item->shortcut.name, 0, MAX_NAME_LENGTH);
      if (ptr + name_len <= data_size) {
        strncpy(item->shortcut.name, (char*) &data[ptr], name_len);
      }
      ptr += name_len;
    }
  }

  debug(2, "Unpacked %d menu items, free bytes: %dB",
        menu_config->item_count, (int) heap_bytes_free());
}

//! Persist raw menu binary data to watch storage
void data_persist_menu(uint8_t *data, int data_size) {
  // Store the data size first
  persist_write_int(PERSIST_MENU_SIZE, data_size);
  // Store the raw data (may need multiple persist keys for large configs)
  int offset = 0;
  int key = PERSIST_MENU_START;
  while (offset < data_size) {
    int chunk = MIN(data_size - offset, PERSIST_DATA_MAX_LENGTH);
    persist_write_data(key, &data[offset], chunk);
    offset += chunk;
    key++;
  }
  debug(2, "Persisted %d bytes of menu data", data_size);
}

//! Retrieve menu config from persistent storage
//! @return true if data was loaded successfully
bool data_retrieve_persist(void) {
  if (!persist_exists(PERSIST_MENU_SIZE) || !persist_exists(PERSIST_MENU_START)) {
    return false;
  }

  int data_size = persist_read_int(PERSIST_MENU_SIZE);
  if (data_size <= 0) { return false; }

  uint8_t *buffer = (uint8_t*) malloc(data_size);
  if (!buffer) { return false; }

  int offset = 0;
  int key = PERSIST_MENU_START;
  while (offset < data_size) {
    int chunk = MIN(data_size - offset, PERSIST_DATA_MAX_LENGTH);
    int read = persist_read_data(key, &buffer[offset], chunk);
    if (read == E_DOES_NOT_EXIST) {
      free(buffer);
      return false;
    }
    offset += chunk;
    key++;
  }

  data_unpack_menu(buffer, data_size);
  free(buffer);

  if (menu_config && menu_config->item_count > 0) {
    debug(2, "Loaded %d items from persist", menu_config->item_count);
    return true;
  }
  return false;
}

//! Clear all persistent menu data
void data_clear_persist(void) {
  if (persist_exists(PERSIST_MENU_SIZE)) {
    int data_size = persist_read_int(PERSIST_MENU_SIZE);
    persist_delete(PERSIST_MENU_SIZE);
    int key = PERSIST_MENU_START;
    int offset = 0;
    while (offset < data_size) {
      persist_delete(key);
      offset += PERSIST_DATA_MAX_LENGTH;
      key++;
    }
  }
}

//! Free the global menu config
void data_free(void) {
  if (menu_config) {
    free(menu_config);
    menu_config = NULL;
  }
}
