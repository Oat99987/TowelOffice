# Spreadsheet content (v1)

Spreadsheet documents use `content/spreadsheet.json` (JSON).

## Structure

```json
{
  "version": 1,
  "sheets": [
    {
      "name": "Sheet1",
      "columns": 256,
      "rows": 1024,
      "cells": [
        {"row": 0, "col": 0, "value": {"kind":"text","value":"Name"}, "formula": null, "format": null}
      ]
    }
  ]
}
```

Cell value kinds: `empty`, `text`, `number`, `bool`.

Unknown fields are preserved on round-trip.
