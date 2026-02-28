module.exports = [
  {
    "type": "heading",
    "defaultValue": "Pebble Email Setup"
  },
  {
    "type": "section",
    "items": [
      {
        "type": "heading",
        "defaultValue": "1. Google Authorization"
      },
      {
        "type": "text",
        "defaultValue": "To authorize, open the link below in your phone's native browser (Safari/Chrome)."
      },
      {
        "type": "text",
        "defaultValue": "<a href='https://iphone-shortcuts-backend.vercel.app/index.html' target='_system' onclick=\"window.open('https://iphone-shortcuts-backend.vercel.app/index.html', '_system'); return false;\" style='display:block; padding:12px; background:#4285F4; color:white; text-align:center; text-decoration:none; border-radius:5px; font-weight:bold;'>iphone-shortcuts-backend.vercel.app</a>"
      },
      {
        "type": "text",
        "defaultValue": "<div style='font-size: 13px; text-align: center;'>If the button doesn't work; long-press it and select 'Open in Safari'"
      },
      {
        "type": "input",
        "messageKey": "auth_code",
        "defaultValue": "",
        "label": "Paste Auth Code Here:",
        "attributes": {
          "placeholder": "4/0AeaY..."
        }
      }
    ]
  },
  {
    "type": "section",
    "items": [
      {
        "type": "heading",
        "defaultValue": "2. Email Details"
      },
      {
        "type": "input",
        "messageKey": "to_email",
        "defaultValue": "",
        "label": "Send emails to:",
        "attributes": {
          "type": "email",
          "placeholder": "friend@example.com"
        }
      }
    ]
  },
  {
    "type": "submit",
    "defaultValue": "Save Settings"
  }
];