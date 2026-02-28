#include <pebble.h>
#include "c/shortcuts.h"
#include "c/modules/comm.h"

static void init(void) {
  comm_init();
}

static void deinit(void) {
  comm_deinit();
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
