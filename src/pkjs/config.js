module.exports = [
  {
    "type": "heading",
    "defaultValue": "Esoteric Time"
  },
  {
    "type": "text",
    "defaultValue": "Choose how the time is displayed."
  },
  {
    "type": "section",
    "items": [
      {
        "type": "heading",
        "defaultValue": "Format"
      },
      {
        "type": "select",
        "messageKey": "FORMAT",
        "defaultValue": "0",
        "serializeValueAs": "integer",
        "label": "Time format",
        "options": [
          { "label": "Seconds since midnight", "value": "0" },
          { "label": "Seconds to end of day", "value": "1" },
          { "label": "Decimal time", "value": "2" },
          { "label": "SI time (since Jan 1)", "value": "3" }
        ]
      },
      {
        "type": "submit",
        "defaultValue": "Save Settings"
      }
    ]
  }
];
