# Changelog

All notable changes to this project will be documented in this file.

The format is based on Keep a Changelog, and this project adheres to Semantic Versioning for the repository release version. The on-disk file format has its own major/minor version recorded in `format/spec/` and in every file manifest.

## [0.1.0] - 2026-12-11

### Added
- Initial repository structure for TowelOffice.
- Rust workspace (`toweloffice-core`, `toweloffice-ffi`, `toweloffice-spec`).
- CMake-based Qt application skeletons for Launcher, Database, Writer, Spreadsheet, Slideshow, Desktop Publishing, Vector, and Installer.
- File format specification skeleton and corpus directory.
- Windows and Linux build scripts.
- CI, sanitizer, fuzz, and release workflow skeletons.
- GPLv3 licensing and third-party notices scaffolding.
- Safe ZIP container with manifest SHA-256 verification, size/ratio/path limits, and safe-save/lock helpers.
- Rust core document model, command stack, formula evaluator, SQLite storage, CSV helpers, DOCX/ODT interop, XLSX/ODS spreadsheet interop, PDF writer, and offline spell-check helpers.
- Panic-catching C ABI with committed header for packages, storage, formulas, PDF, Writer interop, spreadsheet interop, and spell checking.
- Writer rich-text editor with formatting, tables, images, find/replace, spell check, DOCX/ODT import/export, PDF export, print, autosave/recovery, and recent files.
- Spreadsheet editor with A1 formula evaluation, CSV/XLSX/ODS import/export, PDF export, print, autosave/recovery, and recent files.
- Slideshow editor with slide list, per-slide canvas and text objects, titles,
  speaker notes, PDF export, print, and autosave/recovery.
- Vector and Desktop Publishing canvas editors with rectangle/ellipse/text objects, PDF export, print, and autosave/recovery.
- Database SQL workbench with schema/results views, Save/Save As, CSV import/export, and recent files.
- Installer with user-initiated GitHub-only HTTPS downloads, per-file SHA-256 verification, staging, rollback, and direct-package checksum display.
- Bundled starter English word list, font/license/i18n resource hooks, and offline translation loading.

### Changed (2026-12-12)
- Replaced the starter word list with a generated SCOWL-derived `en_US` word
  list (88,414 surface forms) and added `scripts/generate_dictionaries.py`,
  `dictionaries/tools/validate_dictionaries.py`, and the vendored Hunspell
  source pair with its MIT/BSD notice.
- Made CMake's `LinguistTools` component optional and added
  `TOWELOFFICE_PREBUILT_FFI`/`TOWELOFFICE_PREBUILT_FFI_DIR` for toolchains that
  link an already-built FFI library.
- Added the common UI headers to the Qt AUTOMOC target so `AppWindow`'s
  metaobject is generated on GCC/MinGW as well as MSVC.
- Fixed private destructors in Writer/Spreadsheet and a missing `QStatusBar`
  include in Launcher.
- The cbindgen config no longer applies a redundant `Towel` prefix, so the
  committed header matches the generator and the C++ code's names.
- Cleaned clippy pedantic findings across the Rust core and FFI and verified
  fmt/clippy/test, the full Qt build, and the C++ smoke test with GCC 16.2 +
  Qt 6.12 (MinGW) and Rust 1.100 GNU.
