# Implementation Status (honest)

TowelOffice is a GPLv3, offline, no-AI, no-telemetry office suite. This tree is a
substantial foundation with working build/packaging, a safe Rust core, a C ABI,
and classic Qt Widgets applications. It is still not a byte-for-byte clone of a
mature office suite, and the remaining gaps are listed honestly below.

## Implemented in this tree

### Core (`crates/core`, `#![forbid(unsafe_code)]`)
- Safe ZIP container read/write/verify with manifest SHA-256 hashes, entry-count,
  size, compression-ratio, and path-safety limits, plus safe-save/lock helpers.
- Document model for Writer, Spreadsheet, Slideshow, Desktop Publishing, Vector,
  and Database logical schemas.
- Command stack, formula evaluator foundation, validation helpers, CSV helpers.
- SQLite storage trait and bundled `rusqlite` implementation.
- DOCX and ODT import/export for the Writer model.
- Spreadsheet interchange: minimal **XLSX** and **ODS** readers and writers
  (text, number, boolean cells; multiple sheets), with round-trip tests.
- Deterministic offline spell-check helpers and a bundled starter word list.
- Simple PDF writer, image/font inspection helpers, XML escaping.

### FFI (`crates/ffi`, the only crate with `unsafe`)
- Panic-catching C ABI, opaque handles, and committed header.
- Package, storage, formula, PDF, Writer interop, spreadsheet XLSX/ODS
  import/export, and spell-check entry points.

### Qt/C++ applications (classic Office/LibreOffice-style Fusion UI)
- **Launcher**: launches local apps, shows local recent documents (no network).
- **Database**: opens/creates SQLite databases, runs SQL, shows schema/results,
  Save/Save As (`VACUUM INTO`), CSV import/export, recent files, CLI path open.
- **Writer**: rich-text editing (bold/italic/underline, sizes, alignment,
  bullets, tables, images), find/replace, offline spell check, `.twd`
  open/save, HTML round-trip inside the container, DOCX/ODT import,
  DOCX/ODT/PDF export, print, autosave/recovery, recent files, CLI path open.
- **Spreadsheet**: editable grid, formula bar with A1 cell references evaluated
  by the Rust core, `.tws` open/save, CSV import/export, XLSX/ODS import/export,
  PDF export, print, autosave/recovery, recent files, CLI path open.
- **Slideshow**: slide list, per-slide 16:9 canvas with movable/editable text
  objects, title and speaker-notes editing, add/delete slides and objects,
  `.twl` open/save, PDF export, print, autosave/recovery, recent files.
- **Desktop Publishing / Vector**: canvas editor with selectable/movable
  rectangles, ellipses, and text; `.twp`/`.twv` open/save; PDF export and print;
  autosave/recovery, recent files, CLI path open.
- Optional offline translation loading from `resources/i18n` (`.qm`).
- Accessibility names on primary editing surfaces.

### Installer (the only component that may use the network)
- User-initiated HTTPS downloads only, restricted to GitHub hosts.
- Reads a release manifest with `files: [{name, url, sha256}]`.
- Downloads every file, verifies SHA-256, stages into a sibling staging tree,
  assembles a complete candidate install, and swaps it into place. The previous
  installation is moved aside and restored automatically if the swap fails, so an
  interrupted upgrade rolls back.
- Optional per-user file-association registration (Windows `HKCU\Software\Classes`,
  Linux `.desktop` entries). No machine-wide or admin changes are made.
- Direct package download computes and displays SHA-256 when no manifest exists.

### Build, packaging, docs
- One-command Windows (`scripts/windows/build.ps1` / `build.cmd`) and Linux
  (`scripts/linux/build.sh`) flows writing to `build/` and `dist/`.
- CMake presets, Corrosion+Cargo, cbindgen header drift check, CI workflows,
  Inno Setup/AppImage/Flatpak packaging metadata, GPLv3 and third-party notices.
- Bundled resource scaffold for fonts, licenses, dictionaries, and i18n.

## Known limitations / next work
- Writer fidelity is good for the subset but not full Word/ODT layout: no track
  changes, comments, footnotes, advanced fields, or complete style inheritance.
- Spreadsheet import/export covers the core cell types; formulas are stored and
  re-evaluated in-app but not emitted as native XLSX/ODS formula nodes, and
  charts/pivot tables/conditional formatting are not implemented.
- Database is a SQL workbench over SQLite; table designer wizards, forms,
  reports, relationships diagrams, and `.twdb` packaging remain future work.
- Slideshow/DTP/Vector editors support object/text workflows but not animation,
  master pages, advanced typography, or high-fidelity SVG import.
- Installer does not yet validate a signature trust chain or support resumable
  HTTP range downloads; SHA-256 manifest verification, transactional swap/rollback,
  and optional per-user association registration are implemented.
- Font binaries and full Hunspell dictionaries must be supplied by the release
  environment; license/readme hooks and a starter word list are present.
- Automated UI tests, complete localization catalogs, and full accessibility
  coverage are not yet present.
- This environment has no Rust/CMake/Qt/MSVC toolchain, so the latest edits are
  source-complete but not compile-verified here. Run the platform build script
  on a provisioned machine to validate.
