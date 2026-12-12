# Bundled word lists

`en_US.txt` is the offline English (United States) word list used by Writer's
spell checker. It is generated from the SCOWL-derived Hunspell pair in
`dictionaries/data/` with:

```sh
python scripts/generate_dictionaries.py \
    --aff dictionaries/data/en_US.aff \
    --dic dictionaries/data/en_US.dic \
    --out installer/resources/dictionaries/en_US.txt
```

The generated file contains surface forms (including common inflections), one
lowercase word per line. Do not edit it by hand; update the Hunspell source or
the generator instead.

Spell checking is deterministic and never uses the network. The scripts are not
bundled with the installed apps.
