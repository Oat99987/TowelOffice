# Dictionary tools

Python 3 tooling for the bundled offline dictionaries.

- `../../scripts/generate_dictionaries.py` expands a Hunspell `.aff`/`.dic`
  pair into the plain UTF-8 word list used by the apps.
- `validate_dictionaries.py` checks the pair, its license file, and the
  generated word list (UTF-8, lowercase, no duplicates, non-trivial size).

Validate from the repository root:

```sh
python dictionaries/tools/validate_dictionaries.py
```

Regenerate the word list:

```sh
python scripts/generate_dictionaries.py \
    --aff dictionaries/data/en_US.aff \
    --dic dictionaries/data/en_US.dic \
    --out installer/resources/dictionaries/en_US.txt
```

Both scripts use only the Python standard library and never access the network.
