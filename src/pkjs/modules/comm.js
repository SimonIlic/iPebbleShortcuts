var globals = require('./globals');

var self = module.exports = {

  //! Convert ArrayBuffer to array and start chunked transmission
  processData: function(data, type, session) {
    var byteArray = new Uint8Array(data);
    var array = [];
    for (var i = 0; i < byteArray.byteLength; i++) {
      array.push(byteArray[i]);
    }
    self.transmitData(array, type, session);
  },

  //! Send the total length first, then start sending chunks
  transmitData: function(array, type, session) {
    var arrayLength = array.length;

    Pebble.sendAppMessage({
      'TransferLength': arrayLength,
      'TransferType': type,
      'Session': session
    }, function() {
      // Length sent successfully, start sending chunks
      self.sendChunk(array, 0, arrayLength, type, session);
    }, function() {
      globals.debug(2, 'Failed to send data length, retrying...');
      setTimeout(function() { self.transmitData(array, type, session); }, 1000);
    });
  },

  //! Send individual data chunks with retry logic
  sendChunk: function(array, index, arrayLength, type, session) {
    var chunkSize = globals.getPlatformLimits().maxChunkSize - (29 * 2);
    if (arrayLength - index < chunkSize) {
      chunkSize = arrayLength - index;
    }

    var dict = {
      'TransferChunk': array.slice(index, index + chunkSize),
      'TransferChunkLength': chunkSize,
      'TransferIndex': index,
      'TransferType': type,
      'Session': session
    };

    Pebble.sendAppMessage(dict, function() {
      index += chunkSize;
      if (index < arrayLength) {
        // More chunks to send
        self.sendChunk(array, index, arrayLength, type, session);
      } else {
        // All chunks sent, send completion signal
        Pebble.sendAppMessage({
          'TransferComplete': arrayLength,
          'TransferType': type,
          'Session': session
        }, null, function() {
          globals.debug(2, 'Failed to send complete message, retrying...');
          setTimeout(function() {
            self.sendChunk(array, index, arrayLength, type, session);
          }, 1000);
        });
      }
    }, function() {
      globals.debug(2, 'Failed to send chunk at index ' + index + ', retrying...');
      setTimeout(function() {
        self.sendChunk(array, index, arrayLength, type, session);
      }, 1000);
    });
  }
};
