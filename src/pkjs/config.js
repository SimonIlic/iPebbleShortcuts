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
    "type": "section",
    "items": [
      {
        "type": "heading",
        "defaultValue": "3. Menu Configuration"
      },
      {
        "type": "text",
        "defaultValue": "Define your shortcut menu as JSON. Each item is a shortcut or folder:"
      },
      {
        "type": "text",
        "defaultValue": "<div style='font-size:12px; background:#f5f5f5; padding:8px; border-radius:4px; font-family:monospace;'>[{\"type\":\"shortcut\",\"name\":\"open door\"},{\"type\":\"folder\",\"name\":\"msgs\",\"items\":[{\"type\":\"shortcut\",\"name\":\"read\"},{\"type\":\"shortcut\",\"name\":\"send\"}]}]</div>"
      },
      {
        "type": "input",
        "messageKey": "menu_json",
        "defaultValue": "",
        "label": "Menu JSON:",
        "attributes": {
          "placeholder": "[{\"type\":\"shortcut\",\"name\":\"my shortcut\"}]"
        }
      }
    ]
  },
  {
    "type": "submit",
    "defaultValue": "Save Settings"
  }
];