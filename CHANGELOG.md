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
