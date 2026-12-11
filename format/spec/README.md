# TowelOffice File Format

Version: **1.0** (format major 1, minor 0)

This directory defines the on-disk format used by all TowelOffice apps. The format is a ZIP container with a stable manifest and per-document-type content.

## Goals

- Open, documented, and versioned.
- Safe to open: no embedded scripts/macros, strict container limits, no zip-slip.
- Forward-tolerant within a major version: unknown elements/attributes/entries are preserved on save when possible.
- Cross-app: one container structure, different content payloads.

## Versioning

- `format_major` and `format_minor` are recorded in `manifest.json`.
- Readers accept the same major version and any minor version <= the reader's supported minor.
- Readers reject newer major versions with a clear error.
- Unknown fields are preserved on round-trip within the same major version.

## Container layout

See [container.md](container.md).

## Document types

- Writer: [writer.md](writer.md)
- Spreadsheet: [spreadsheet.md](spreadsheet.md)
- Database files use the same container; the payload is `data/database.sqlite` behind the storage interface.

## Schemas

- `schemas/manifest.schema.json` — manifest JSON Schema
- `schemas/metadata.schema.json` — metadata JSON Schema
- `schemas/writer-content.xsd` — reserved for XML writer content (v1 writer content is JSON; XSD provided for future XML form)

## Corpus

`../corpus/` contains sample files from every format version. Corpus files are never deleted. Every test run must open every corpus file.
