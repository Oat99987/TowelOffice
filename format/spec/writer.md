# Writer content (v1)

Writer documents use `content/document.json` (JSON) in format v1.0.

## Rationale

v1 uses JSON for the initial writer payload to align with the core's serde-based model and keep the first implementation small and testable. The container format is content-agnostic; a future minor/major version may introduce an XML writer payload, and the XSD in `schemas/` reserves that path. Readers must use the manifest version and entry type to decide.

## Structure

```json
{
  "version": 1,
  "body": {
    "paragraphs": [
      {
        "style": "Normal",
        "runs": [
          { "text": "Hello", "bold": false, "italic": false, "underline": false }
        ]
      }
    ]
  }
}
```

## Rules

- Unknown fields are preserved on round-trip.
- Styles are referenced by name; style definitions live in `styles/styles.json` (optional in v1).
- Embedded images reference `resources/<name>`.
