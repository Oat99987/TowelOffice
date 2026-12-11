# Offline UI translations

TowelOffice loads optional Qt translation catalogs at startup with no network
access:

- `resources/i18n/toweloffice_<locale>.qm`

Example: `toweloffice_de_DE.qm`, `toweloffice_fr_FR.qm`.

Catalogs are compiled from `.ts` sources with Qt Linguist (`lrelease`) during
release packaging. If no matching catalog exists, the UI falls back to English.
