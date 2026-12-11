# Corpus

This directory contains sample TowelOffice files from every format version.

Rules:
- Files here are never deleted.
- Every test run must open every corpus file.
- Add a new file when the format version changes or when a new document kind is introduced.
- Name files as `v<major>.<minor>-<kind>-<description>.<ext>`.

Current corpus (v1.0 foundation):
- `v1/v1.0-writer-empty.twd` (generated in tests / by packaging step when available)
