#pragma once
#include <pebble.h>

void data_unpack_menu(uint8_t *data, int data_size);
void data_persist_menu(uint8_t *data, int data_size);
bool data_retrieve_persist(void);
void data_clear_persist(void);
void data_free(void);
void data_push_root_window(void);
