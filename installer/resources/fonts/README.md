# TowelOffice Font Bundles

This directory contains the font assets bundled by the installer.

## Required families
- Liberation Serif / Sans / Mono (SIL Open Font License 1.1) - metric-compatible defaults
- Noto Sans / Noto Serif (SIL Open Font License 1.1) - broad Unicode coverage

## Packaging note
Binary font files (`.ttf`/`.otf`) must be placed in this directory by the release/build environment.
The build/installer scripts package whatever fonts are present here and include their license texts from `../licenses/`.

For offline deterministic builds, do not download fonts during build; commit or vendor the approved font binaries in the release branch used for packaging.
