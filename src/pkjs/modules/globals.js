var self = module.exports = {
  DEBUG: 0,

  TransferType: {
    MENU:   0,
    FIRE:   1,
    READY:  2,
    ACK:    3,
    NO_CFG: 4
  },

  MAX_NAME_LENGTH: 20,
  MAX_MENU_ITEMS: 16,
  MAX_FOLDER_ITEMS: 8,

  getPlatformLimits: function() {
    var aplite = (Pebble.getActiveWatchInfo().platform === 'aplite');
    return {
      maxChunkSize: aplite ? 200 : 8000
    };
  },

  debug: function(level, msg) {
    if (level <= self.DEBUG) {
      console.log('[shortcuts] ' + msg);
    }
  },

  messageSuccess: function() {
    self.debug(3, 'Message sent successfully');
  },

  messageFailure: function() {
    self.debug(2, 'Message send failed');
  }
};
