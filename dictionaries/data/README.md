# Bundled Dictionaries

TowelOffice uses offline Hunspell-compatible dictionaries.

The `en_US.aff` / `en_US.dic` pair is the English (United States) Hunspell
dictionary maintained by SCOWL and repackaged by the `wooorm/dictionaries`
project. It is licensed under the permissive MIT/BSD terms reproduced in
`en_US.LICENSE.txt`, which are compatible with this project's GPL-3.0-or-later
license.

`installer/resources/dictionaries/en_US.txt` is generated from this pair by
`scripts/generate_dictionaries.py`. To regenerate it:

```sh
python scripts/generate_dictionaries.py \
    --aff dictionaries/data/en_US.aff \
    --dic dictionaries/data/en_US.dic \
    --out installer/resources/dictionaries/en_US.txt
```

No network download is performed by the apps or launcher. Dictionary files are
bundled at build/package time, and spell checking is deterministic and offline.
