# Third-party notices

This file lists third-party software used by TowelOffice. Every dependency must be GPLv3-compatible.

## Rust crates (workspace)

The authoritative list is produced by `cargo metadata` / `cargo deny`. Key runtime crates:

| Crate | License | Use |
|---|---|---|
| serde / serde_json | MIT OR Apache-2.0 | Serialization |
| quick-xml | MIT | XML parsing/writing |
| zip | MIT | ZIP container |
| thiserror | MIT OR Apache-2.0 | Error types |
| sha2 | MIT OR Apache-2.0 | SHA-256 hashing |
| hex | MIT OR Apache-2.0 | Hex encoding |
| rusqlite (bundled SQLite) | MIT | SQLite storage implementation; SQLite itself is public domain |
| image | MIT OR Apache-2.0 | Image decoding |
| ttf-parser | MIT OR Apache-2.0 | Font parsing |
| rustybuzz | MIT | Text shaping (HarfBuzz-derived) |
| cbindgen (build) | MPL-2.0 | C header generation (build-time only) |
| corrosion (CMake fetch) | MIT | CMake/Cargo integration (build-time only) |

All licenses above are GPLv3-compatible. `cargo deny` enforces this in CI.

## Qt

- Qt 6 (Widgets, PrintSupport, Svg, SvgWidgets, LinguistTools) - LGPL-3.0-only / GPL-2.0-only / GPL-3.0-only / commercial. TowelOffice uses Qt under **LGPLv3** with dynamic linking.
- Qt license texts must be shipped with the installer in `installer/resources/licenses/qt/`.

## Fonts (bundled)

| Font | License | Source |
|---|---|---|
| Liberation Serif / Sans / Mono | SIL Open Font License 1.1 | https://github.com/liberationfonts/liberation-fonts |
| Noto Sans / Noto Serif | SIL Open Font License 1.1 | https://fonts.google.com/noto |

Font license texts are shipped in `installer/resources/licenses/fonts/`. Font binaries are vendored into `installer/resources/fonts/` for release packaging.

## Dictionaries

Bundled spell-check dictionaries and their licenses are tracked in `dictionaries/data/README.md` and shipped alongside the data.

The starter English word list at `installer/resources/dictionaries/en_US.txt` is a hand-curated list of common English words and TowelOffice terminology released under CC0-1.0 / public domain. It is a deterministic offline fallback; release packaging may replace it with a full Hunspell-compatible dictionary (with its own license file).

## Notes

- No dependency may be AGPL-only, proprietary, or otherwise GPLv3-incompatible.
- Build-time-only tools do not become part of the distributed binary unless shipped; their licenses are still recorded here.
