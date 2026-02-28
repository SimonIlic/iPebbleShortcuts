#pragma once
#include <pebble.h>

// Debug macro - set DEBUG to 1+ for verbose logging
#define DEBUG 0
#define debug(level, ...) \
  do { if (level <= DEBUG) APP_LOG(APP_LOG_LEVEL_DEBUG, __VA_ARGS__); } while (0)

// Menu structure limits
#define MAX_NAME_LENGTH 21    // 20 chars + null terminator
#define MAX_MENU_ITEMS 16
#define MAX_FOLDER_ITEMS 8

// AppMessage buffer sizes
#ifdef PBL_APLITE
#define INBOX_SIZE 256
#define OUTBOX_SIZE 256
#else
#define INBOX_SIZE 8200
#define OUTBOX_SIZE 512
#endif

// Persistent storage keys
#define PERSIST_MENU_START 100
#define PERSIST_MENU_SIZE  99

// Ready handshake timing
#define RETRY_READY_TIMEOUT 500

// Transfer types for C <-> JS communication
typedef enum {
  TRANSFER_TYPE_MENU   = 0,  // JS -> C: menu config data
  TRANSFER_TYPE_FIRE   = 1,  // C -> JS: fire a shortcut
  TRANSFER_TYPE_READY  = 2,  // Bidirectional: ready handshake
  TRANSFER_TYPE_ACK    = 3,  // JS -> C: shortcut acknowledged
  TRANSFER_TYPE_NO_CFG = 4   // JS -> C: no menu configured
} TransferType;

// Menu item types
typedef enum {
  MENU_ITEM_SHORTCUT = 0,
  MENU_ITEM_FOLDER   = 1
} MenuItemType;

// A shortcut: fires an email with this name
typedef struct {
  char name[MAX_NAME_LENGTH];
} Shortcut;

// A folder: contains child shortcuts
typedef struct {
  char name[MAX_NAME_LENGTH];
  Shortcut children[MAX_FOLDER_ITEMS];
  uint8_t child_count;
} Folder;

// A single menu item: either a shortcut or a folder
typedef struct {
  MenuItemType type;
  union {
    Shortcut shortcut;
    Folder folder;
  };
} MenuItem;

// The entire menu configuration
typedef struct {
  MenuItem items[MAX_MENU_ITEMS];
  uint8_t item_count;
} MenuConfig;

// Global menu config pointer
extern MenuConfig *menu_config;

#define MIN(a,b) (((a)<(b))?(a):(b))
#define MAX(a,b) (((a)>(b))?(a):(b))
