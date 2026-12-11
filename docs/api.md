# TowelOffice FFI automation / API surface

This is the stable C ABI for driving TowelOffice core features from outside (automation, tests, future integrations).
It never executes code embedded in documents.

## Rules
- Opaque handles only.
- Caller owns returned strings and frees them with `towel_string_free`.
- Every function returns `TOWEL_OK` (0) on success or an error code; details via `towel_last_error_message()`.
- Panics are caught at the boundary.

## Current functions (v0.1.0 foundation)
- Version/error: `towel_version`, `towel_last_error_message`, `towel_string_free`
- Package: `towel_package_new/open/save/free/get_title/set_title/get_kind/get_content_json/set_content_json/manifest_json`
- Storage (SQLite impl): `towel_storage_open_sqlite/open_sqlite_memory/free/execute/query_json/schema_json`

## Planned (next)
- Command/undo-redo handles
- Document model mutation operations
- Import/export (ODT/DOCX/CSV/PDF) entry points
- Formula evaluation
- Search/index helpers
