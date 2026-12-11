# Container format

A TowelOffice file is a ZIP archive.

## Entry rules

1. The first entry is `mimetype`.
   - Name: exactly `mimetype`
   - Compression: **stored** (uncompressed)
   - Content: the document MIME type, ASCII, no newline required
2. `manifest.json` is required.
3. `metadata.json` is required.
4. `thumbnail.png` is required (may be a minimal placeholder).
5. Content payload is required (type-specific path).
6. `resources/` contains embedded images/fonts/attachments. Resource entries are stored uncompressed.
7. `data/` is used by Database files (e.g. `data/database.sqlite`).

## MIME types

- Writer: `application/vnd.toweloffice.writer+zip` (`.twd`)
- Spreadsheet: `application/vnd.toweloffice.spreadsheet+zip` (`.tws`)
- Slideshow: `application/vnd.toweloffice.slideshow+zip` (`.twl`)
- Desktop Publishing: `application/vnd.toweloffice.desktop_publishing+zip` (`.twp`)
- Vector: `application/vnd.toweloffice.vector+zip` (`.twv`)
- Database: `application/vnd.toweloffice.database+zip` (`.twdb`)

## Manifest

`manifest.json` fields:

- `format_major` (integer): major format version.
- `format_minor` (integer): minor format version.
- `document_kind` (string): one of the kinds above.
- `created_by_app` (string)
- `created_by_version` (string)
- `created_utc` (RFC 3339 string)
- `modified_utc` (RFC 3339 string)
- `entries` (object): map of entry name -> SHA-256 hex digest. Includes every payload entry except `mimetype`, `manifest.json`, and `metadata.json`.
- `storage_engine` (string|null): for database files, the engine that wrote `data/` (e.g. `sqlite`).

The manifest's `entries` map is the integrity source of truth. Readers verify hashes.

## Security

Readers MUST:

- reject paths that are absolute, contain `..`, contain backslashes, contain NUL, or contain a drive prefix
- reject total uncompressed size above 512 MiB
- reject more than 10,000 entries
- reject a single entry above 256 MiB uncompressed
- reject suspicious compression ratios (above 200:1)
- refuse to execute embedded scripts/macros (none are defined)
- reject unknown major format versions with a clear message

Writers MUST:

- write `mimetype` first, stored
- write canonical forward-slash paths
- compute SHA-256 for every listed entry
- use safe save (temp file, flush, rename)
- use a lock file to prevent concurrent writes

## Safe save

1. Write `<dir>/.<name>.tmp`
2. Flush and close
3. Remove existing target (platform-specific)
4. Rename temp to target
5. Remove stale recovery temp on successful open

## Lock file

`.<filename>.lock` in the same directory. Contains plain text. Presence indicates the file may be open; the UI warns and offers read-only open.
