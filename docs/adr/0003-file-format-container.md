# ADR 0003: File format container

- Status: Accepted
- Date: 2026-12-11

## Context

All apps need a safe, versioned, extensible document container.

## Decision

- Use a ZIP container.
- First entry is `mimetype`, stored uncompressed.
- `manifest.json` records format version, document kind, metadata, and SHA-256 hashes for all payload entries.
- Enforce strict safety limits on open (entry count, total size, per-entry size, compression ratio, path validation).
- Use safe-save (temp + flush + rename) and lock files.
- No embedded scripts/macros.

## Consequences

- Files are inspectable and diff-friendly.
- Corruption/tampering is detected via hashes.
- Zip-slip and zip-bomb style inputs are rejected.
