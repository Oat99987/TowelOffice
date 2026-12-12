#!/usr/bin/env python3
"""Validate the bundled Hunspell dictionary pair and generated word list.

Checks performed:
  * the ``.aff`` and ``.dic`` files exist and are non-empty;
  * the ``.dic`` word count header matches the number of entries;
  * a license/notice file is present;
  * the generated ``en_US.txt`` word list exists, is valid UTF-8, and contains
    only one word per line with no duplicates.

Exit status is 0 when every check passes, 1 otherwise.
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

SKIP_FLAGS = {"M"}  # possessives are intentionally expanded only on demand


def check_aff(path: Path) -> list[str]:
    errors: list[str] = []
    if not path.is_file() or path.stat().st_size == 0:
        return [f"missing or empty affix file: {path}"]
    text = path.read_text(encoding="utf-8", errors="replace")
    if "SET UTF-8" not in text:
        errors.append(f"{path}: expected 'SET UTF-8'")
    rules = sum(1 for line in text.splitlines() if line.startswith(("PFX ", "SFX ")))
    if rules == 0:
        errors.append(f"{path}: no PFX/SFX rules found")
    return errors


def check_dic(path: Path) -> list[str]:
    errors: list[str] = []
    if not path.is_file() or path.stat().st_size == 0:
        return [f"missing or empty dictionary file: {path}"]
    lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    if not lines:
        return [f"{path}: empty"]
    try:
        declared = int(lines[0].strip())
    except ValueError:
        return [f"{path}: first line is not an entry count"]
    entries = [line for line in lines[1:] if line.strip() and not line.startswith("#")]
    if declared != len(entries):
        errors.append(f"{path}: header says {declared} entries, found {len(entries)}")
    return errors


def check_word_list(path: Path) -> list[str]:
    errors: list[str] = []
    if not path.is_file() or path.stat().st_size == 0:
        return [f"missing or empty word list: {path}"]
    try:
        text = path.read_text(encoding="utf-8")
    except UnicodeDecodeError as exc:
        return [f"{path}: not valid UTF-8: {exc}"]

    seen: set[str] = set()
    duplicates = 0
    words = 0
    for line in text.splitlines():
        word = line.strip()
        if not word or word.startswith("#"):
            continue
        words += 1
        if word != word.lower():
            errors.append(f"{path}: word is not lowercase: {word!r}")
        if word in seen:
            duplicates += 1
        seen.add(word)
    if duplicates:
        errors.append(f"{path}: {duplicates} duplicate word(s)")
    if words < 10_000:
        errors.append(f"{path}: only {words} words; expected a full dictionary")
    return errors


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--data-dir", type=Path, default=Path("dictionaries/data"))
    parser.add_argument(
        "--word-list",
        type=Path,
        default=Path("installer/resources/dictionaries/en_US.txt"),
    )
    args = parser.parse_args(argv)

    errors: list[str] = []
    errors += check_aff(args.data_dir / "en_US.aff")
    errors += check_dic(args.data_dir / "en_US.dic")
    if not (args.data_dir / "en_US.LICENSE.txt").is_file():
        errors.append(f"missing license file: {args.data_dir / 'en_US.LICENSE.txt'}")
    errors += check_word_list(args.word_list)

    if errors:
        for error in errors:
            print(f"ERROR: {error}", file=sys.stderr)
        return 1
    print("Dictionary validation passed.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
