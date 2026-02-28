var Clay = require('@rebble/clay');
var clayConfig = require('./config.js');
var clay = new Clay(clayConfig, null, { autoHandleEvents: false });

var VERCEL_URL = "https://iphone-shortcuts-backend.vercel.app";
var APP_SECRET = "OwJnTi-mG3ex5-iB4kU7-4huzQF-Ex4i-NYqaSt-ZzHslz-9p1nRi-l89hL3-umI3";

Pebble.addEventListener('showConfiguration', function(e) {
  console.log(">>> showConfiguration event fired. Opening Clay...");
  Pebble.openURL(clay.generateUrl());
});

Pebble.addEventListener('webviewclosed', function(e) {
  console.log(">>> webviewclosed event fired!");
  
  if (e && !e.response) {
    console.warn(">>> webview closed, but no response data was found.");
    return;
  }

  console.log(">>> Raw response from Clay: " + e.response);

  // THE FIX: Decode the URL string and parse it as standard JSON
  var dict = JSON.parse(decodeURIComponent(e.response));
  console.log(">>> Parsed pure JSON dictionary: " + JSON.stringify(dict));
  
  // 1. Save the recipient email
  if (dict.to_email && dict.to_email.value !== "") {
    localStorage.setItem('to_email', dict.to_email.value);
    console.log(">>> Recipient email saved to localStorage: " + dict.to_email.value);
  } else {
    console.warn(">>> No 'to_email' found in dictionary, or it was empty.");
  }

  // 2. If the user pasted a new Auth Code, exchange it!
  if (dict.auth_code && dict.auth_code.value !== "") {
    console.log(">>> Auth code found! Exchanging code: " + dict.auth_code.value);
    exchangeAuthCode(dict.auth_code.value);
  } else {
    console.warn(">>> No 'auth_code' found in dictionary, or it was empty.");
  }
});

function exchangeAuthCode(authCode) {
  console.log(">>> Sending XHR to /api/auth.py...");
  var xhr = new XMLHttpRequest();
  xhr.open('POST', VERCEL_URL + '/api/auth.py', true);
  xhr.setRequestHeader('Content-Type', 'application/json');
  
  xhr.onload = function() {
    console.log(">>> /api/auth.py returned Status: " + xhr.status);
    console.log(">>> /api/auth.py returned Body: " + xhr.responseText);
    
    if (xhr.status === 200) {
      var response = JSON.parse(xhr.responseText);
      if (response.refresh_token) {
        localStorage.setItem('refresh_token', response.refresh_token);
        console.log(">>> SUCCESS! Refresh token saved to localStorage: " + response.refresh_token);
        Pebble.showSimpleNotificationOnPebble("Setup Complete", "Google Auth successful!");
      } else {
         console.error(">>> ERROR: 200 OK, but no 'refresh_token' key in JSON response!");
      }
    } else {
      console.error(">>> Auth failed.");
      Pebble.showSimpleNotificationOnPebble("Setup Failed", "Could not verify Google code.");
    }
  };
  
  xhr.onerror = function() {
    console.error(">>> Network error occurred while contacting /api/auth.py");
  };
  
  xhr.send(JSON.stringify({ auth_code: authCode }));
}

// 3. Listen for the watch button
Pebble.addEventListener('appmessage', function(e) {
  console.log(">>> appmessage event fired! Payload: " + JSON.stringify(e.payload));
  
  if (e.payload.SEND_EMAIL) {
    var refreshToken = localStorage.getItem('refresh_token');
    var toEmail = localStorage.getItem('to_email');
    
    console.log(">>> Checking localStorage before sending...");
    console.log(">>> stored refresh_token: " + refreshToken);
    console.log(">>> stored to_email: " + toEmail);
    
    if (!refreshToken || !toEmail) {
      console.error(">>> Missing setup data. Aborting send.");
      Pebble.showSimpleNotificationOnPebble("Error", "Please complete setup in the Pebble app first.");
      return;
    }

    console.log(">>> Setup data found. Triggering email dispatch...");
    triggerEmail(refreshToken, toEmail);
  }
});

function triggerEmail(refreshToken, toEmail) {
  console.log(">>> Sending XHR to /api/send_email.py...");
  var xhr = new XMLHttpRequest();
  xhr.open('POST', VERCEL_URL + '/api/send_email.py', true); 
  xhr.setRequestHeader('Authorization', 'Bearer ' + APP_SECRET);
  xhr.setRequestHeader('Content-Type', 'application/json');
  
  xhr.onload = function() {
    console.log(">>> /api/send_email.py returned Status: " + xhr.status);
    console.log(">>> /api/send_email.py returned Body: " + xhr.responseText);
    
    if (xhr.status === 200) {
      console.log(">>> Email Sent Successfully!");
    } else {
      console.error(">>> Failed to send.");
    }
  };

  xhr.onerror = function() {
    console.error(">>> Network error occurred while contacting /api/send_email.py");
  };
  
  xhr.send(JSON.stringify({ 
    refresh_token: refreshToken, 
    to_email: toEmail 
  }));
}