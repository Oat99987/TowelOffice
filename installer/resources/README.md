# Installer Resources

- `fonts/`: bundled font files (Inter, Roboto, EB Garamond, Source Sans 3, Source Serif 4) to be added as licensed binaries.
- `licenses/`: font and third-party license texts.
- `theme/`: QSS and color tokens shared by installer/apps.

Note: font binaries are not committed in this foundation snapshot because this environment cannot fetch them from the network; the build/packaging scripts expect them in `installer/resources/fonts/` when producing a release package.
