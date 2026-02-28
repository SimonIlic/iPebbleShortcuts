var Clay = require('@rebble/clay');
var clayConfig = require('./config.js');
var clay = new Clay(clayConfig, null, { autoHandleEvents: false });

var globals = require('./modules/globals');
var Data = require('./modules/data');

var VERCEL_URL = "https://iphone-shortcuts-backend.vercel.app";
var APP_SECRET = "OwJnTi-mG3ex5-iB4kU7-4huzQF-Ex4i-NYqaSt-ZzHslz-9p1nRi-l89hL3-umI3";

var currentSession = 0;

// ─── App Message Handler ─────────────────────────────────────────────────────

Pebble.addEventListener('appmessage', function(e) {
  var dict = e.payload;
  globals.debug(3, 'Got message: ' + JSON.stringify(dict));

  switch (dict.TransferType) {
    case globals.TransferType.FIRE:
      // Watch wants to fire a shortcut
      if (!dict.ShortcutName) {
        globals.debug(2, 'Fire message missing ShortcutName');
        return;
      }
      var shortcutName = dict.ShortcutName;
      globals.debug(2, 'Firing shortcut: ' + shortcutName);

      var refreshToken = localStorage.getItem('refresh_token');
      var toEmail = localStorage.getItem('to_email');

      if (!refreshToken || !toEmail) {
        globals.debug(2, 'Missing setup data, cannot fire shortcut');
        Pebble.showSimpleNotificationOnPebble('Error',
          'Please complete setup in Settings first.');
        Pebble.sendAppMessage({
          'TransferType': globals.TransferType.ACK
        }, globals.messageSuccess, globals.messageFailure);
        return;
      }

      triggerEmail(refreshToken, toEmail, shortcutName);
      break;

    case globals.TransferType.READY:
      globals.debug(2, 'Received READY from watch');
      Pebble.sendAppMessage({
        'TransferType': globals.TransferType.READY
      }, globals.messageSuccess, globals.messageFailure);
      break;

    case globals.TransferType.MENU:
      // Watch is requesting menu data
      if (dict.Session !== undefined) {
        currentSession = dict.Session;
      }
      globals.debug(2, 'Menu request, session: ' + currentSession);
      Data.packMenu(currentSession);
      break;

    default:
      globals.debug(2, 'Unknown transfer type: ' + dict.TransferType);
      break;
  }
});

// ─── Ready Event ─────────────────────────────────────────────────────────────

Pebble.addEventListener('ready', function() {
  globals.debug(2, 'PebbleKit JS ready');
  Pebble.sendAppMessage({
    'TransferType': globals.TransferType.READY
  }, globals.messageSuccess, globals.messageFailure);
});

// ─── Configuration Events ────────────────────────────────────────────────────

Pebble.addEventListener('showConfiguration', function(e) {
  globals.debug(2, 'Opening Clay configuration');
  Pebble.openURL(clay.generateUrl());
});

Pebble.addEventListener('webviewclosed', function(e) {
  globals.debug(2, 'Clay webview closed');

  if (e && !e.response) {
    globals.debug(2, 'No response data from Clay');
    return;
  }

  var dict;
  try {
    dict = JSON.parse(decodeURIComponent(e.response));
  } catch (err) {
    globals.debug(2, 'Failed to parse Clay response: ' + err.message);
    return;
  }

  globals.debug(3, 'Clay response: ' + JSON.stringify(dict));

  // 1. Save recipient email
  if (dict.to_email && dict.to_email.value !== '') {
    localStorage.setItem('to_email', dict.to_email.value);
    globals.debug(2, 'Saved to_email: ' + dict.to_email.value);
  }

  // 2. Exchange auth code if provided
  if (dict.auth_code && dict.auth_code.value !== '') {
    globals.debug(2, 'Exchanging auth code');
    exchangeAuthCode(dict.auth_code.value);
  }

  // 3. Save and push menu config if provided
  if (dict.menu_json && dict.menu_json.value !== '') {
    var menu = Data.validateMenu(dict.menu_json.value);
    if (menu) {
      localStorage.setItem('menu_config', JSON.stringify(menu));
      globals.debug(2, 'Saved menu config: ' + menu.length + ' items');
      // Push new menu to watch
      currentSession++;
      Data.packMenu(currentSession);
    } else {
      globals.debug(2, 'Invalid menu JSON from Clay');
      Pebble.showSimpleNotificationOnPebble('Config Error',
        'Invalid menu JSON. Check format.');
    }
  }
});

// ─── Auth Code Exchange ──────────────────────────────────────────────────────

function exchangeAuthCode(authCode) {
  var xhr = new XMLHttpRequest();
  xhr.open('POST', VERCEL_URL + '/api/auth.py', true);
  xhr.setRequestHeader('Content-Type', 'application/json');

  xhr.onload = function() {
    globals.debug(2, '/api/auth.py status: ' + xhr.status);
    if (xhr.status === 200) {
      var response = JSON.parse(xhr.responseText);
      if (response.refresh_token) {
        localStorage.setItem('refresh_token', response.refresh_token);
        globals.debug(2, 'Refresh token saved');
        Pebble.showSimpleNotificationOnPebble('Setup Complete',
          'Google Auth successful!');
      }
    } else {
      Pebble.showSimpleNotificationOnPebble('Setup Failed',
        'Could not verify Google code.');
    }
  };

  xhr.onerror = function() {
    globals.debug(2, 'Network error during auth exchange');
  };

  xhr.send(JSON.stringify({ auth_code: authCode }));
}

// ─── Email Trigger ───────────────────────────────────────────────────────────

function triggerEmail(refreshToken, toEmail, shortcutName) {
  globals.debug(2, 'Sending email for shortcut: ' + shortcutName);
  var xhr = new XMLHttpRequest();
  xhr.open('POST', VERCEL_URL + '/api/send_email.py', true);
  xhr.setRequestHeader('Authorization', 'Bearer ' + APP_SECRET);
  xhr.setRequestHeader('Content-Type', 'application/json');

  xhr.onload = function() {
    globals.debug(2, '/api/send_email.py status: ' + xhr.status);
    Pebble.sendAppMessage({
      'TransferType': globals.TransferType.ACK
    }, globals.messageSuccess, globals.messageFailure);
  };

  xhr.onerror = function() {
    globals.debug(2, 'Network error during email send');
    Pebble.sendAppMessage({
      'TransferType': globals.TransferType.ACK
    }, globals.messageSuccess, globals.messageFailure);
  };

  xhr.send(JSON.stringify({
    refresh_token: refreshToken,
    to_email: toEmail,
    shortcut_name: shortcutName
  }));
}
