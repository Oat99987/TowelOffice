# ADR 0001: Repository and language boundaries

- Status: Accepted
- Date: 2026-12-11

## Context

TowelOffice handles untrusted document files and needs a cross-platform desktop UI.

## Decision

- Use a single repository (`toweloffice`) for core, apps, installer, format spec, and tooling.
- Put all parsing and document logic in Rust (`crates/core`) with `#![forbid(unsafe_code)]`.
- Expose the core through a thin C ABI (`crates/ffi`), the only crate allowed to contain `unsafe`.
- Build desktop UI in C++20 with Qt 6 Widgets.
- Use SQLite via `rusqlite` (bundled) as the first storage implementation behind a Rust trait.

## Consequences

- Memory-safety boundary is explicit and testable.
- UI code cannot parse or inspect raw file bytes.
- The storage engine can be replaced without UI changes.
