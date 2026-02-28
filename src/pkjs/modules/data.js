var globals = require('./globals');
var Comms = require('./comm');

// Default test config exercising all menu item types:
//  - Top-level shortcuts (quick-fire since root has 3 items)
//  - Folder with <=3 children (quick-fire sub-menu)
//  - Folder with >3 children (scrollable sub-menu)
var DEFAULT_MENU = [
  { "type": "shortcut", "name": "Open Door" },
  { "type": "folder",   "name": "Messages", "items": [
    { "type": "shortcut", "name": "Read Inbox" },
    { "type": "shortcut", "name": "Send Update" }
  ]},
  { "type": "folder",   "name": "Lights", "items": [
    { "type": "shortcut", "name": "Living Room" },
    { "type": "shortcut", "name": "Bedroom" },
    { "type": "shortcut", "name": "Kitchen" },
    { "type": "shortcut", "name": "Porch" }
  ]}
];

var self = module.exports = {

  //! Pack a string into a uint8 array at the given index
  //! Writes: [length_byte, ...chars, null_terminator]
  //! Returns: new index after the packed string
  packString: function(uint8Array, str, idx) {
    for (var c = 0; c < str.length; c++) {
      uint8Array[c + idx] = str.charCodeAt(c);
    }
    uint8Array[str.length + idx] = 0x00;
    return str.length + idx + 1;
  },

  //! Validate menu JSON structure
  //! @returns {Array|null} Validated menu array or null if invalid
  validateMenu: function(menuJSON) {
    var menu;
    if (typeof menuJSON === 'string') {
      try {
        menu = JSON.parse(menuJSON);
      } catch (e) {
        globals.debug(2, 'Invalid menu JSON: ' + e.message);
        return null;
      }
    } else {
      menu = menuJSON;
    }

    if (!Array.isArray(menu) || menu.length === 0) {
      globals.debug(2, 'Menu must be a non-empty array');
      return null;
    }

    // Enforce limits
    menu = menu.slice(0, globals.MAX_MENU_ITEMS);

    for (var i = 0; i < menu.length; i++) {
      var item = menu[i];
      if (!item.type || !item.name) {
        globals.debug(2, 'Menu item missing type or name at index ' + i);
        return null;
      }
      // Truncate names
      item.name = item.name.slice(0, globals.MAX_NAME_LENGTH);

      if (item.type === 'folder') {
        if (!Array.isArray(item.items)) {
          item.items = [];
        }
        item.items = item.items.slice(0, globals.MAX_FOLDER_ITEMS);
        for (var j = 0; j < item.items.length; j++) {
          var child = item.items[j];
          if (!child.name) {
            globals.debug(2, 'Folder child missing name');
            return null;
          }
          child.name = child.name.slice(0, globals.MAX_NAME_LENGTH);
        }
      }
    }

    return menu;
  },

  //! Pack the menu config into a binary uint8 array and transmit to watch
  //! Binary format:
  //!   [item_count: 1B]
  //!   Per item:
  //!     [type: 1B] [name_len: 1B] [name: name_len bytes, null-terminated]
  //!     If folder: [child_count: 1B]
  //!       Per child: [name_len: 1B] [name: name_len bytes, null-terminated]
  packMenu: function(session) {
    var menuStr = localStorage.getItem('menu_config');
    var menu = self.validateMenu(menuStr);

    // Fall back to built-in default config for testing
    if (!menu) {
      globals.debug(2, 'No user config found, loading default test menu');
      menu = self.validateMenu(DEFAULT_MENU);
    }

    if (!menu) {
      globals.debug(2, 'No valid menu config, sending NO_CFG');
      Pebble.sendAppMessage({
        'TransferType': globals.TransferType.NO_CFG
      }, globals.messageSuccess, globals.messageFailure);
      return;
    }

    // Allocate a generous temporary buffer
    var buffer = new ArrayBuffer(10000);
    var uint8 = new Uint8Array(buffer);
    var ptr = 0;

    // Item count
    uint8[ptr++] = menu.length;

    for (var i = 0; i < menu.length; i++) {
      var item = menu[i];

      if (item.type === 'folder') {
        // Type: folder
        uint8[ptr++] = 1;
        // Name
        var fname = item.name.slice(0, globals.MAX_NAME_LENGTH);
        uint8[ptr++] = fname.length + 1; // +1 for null terminator
        ptr = self.packString(uint8, fname, ptr);
        // Child count
        var children = item.items || [];
        uint8[ptr++] = children.length;
        // Children
        for (var j = 0; j < children.length; j++) {
          var cname = children[j].name.slice(0, globals.MAX_NAME_LENGTH);
          uint8[ptr++] = cname.length + 1;
          ptr = self.packString(uint8, cname, ptr);
        }
      } else {
        // Type: shortcut
        uint8[ptr++] = 0;
        // Name
        var sname = item.name.slice(0, globals.MAX_NAME_LENGTH);
        uint8[ptr++] = sname.length + 1;
        ptr = self.packString(uint8, sname, ptr);
      }
    }

    // Trim buffer to actual size
    var finalBuffer = buffer.slice(0, ptr);
    globals.debug(2, 'Packed menu: ' + ptr + ' bytes, ' + menu.length + ' items');
    Comms.processData(finalBuffer, globals.TransferType.MENU, session);
  }
};
