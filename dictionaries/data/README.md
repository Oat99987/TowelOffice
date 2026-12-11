# Bundled Dictionaries

TowelOffice uses offline Hunspell-compatible dictionaries.

Place dictionary pairs here per locale, for example:
- `en_US.aff`
- `en_US.dic`

Each dictionary must include its license/copyright notice (or a sidecar `*.LICENSE.txt`).
The installer/build packages this directory into the application resources.

No network download is performed by the apps or launcher. Dictionary files are bundled at build/package time.
