#!/usr/bin/env python3
"""Generate TowelOffice's offline spell-check word lists.

The apps ship a plain UTF-8 word list (one word per line) and never touch the
network.  This script turns a Hunspell-compatible ``.aff``/``.dic`` pair into
that list by expanding the affix rules, so inflected forms such as "walking"
or "happier" are recognised without a Hunspell runtime.

Usage (from the repository root):

    python scripts/generate_dictionaries.py \
        --aff dictionaries/data/en_US.aff \
        --dic dictionaries/data/en_US.dic \
        --out installer/resources/dictionaries/en_US.txt

The conversion is deterministic: the same inputs always produce byte-for-byte
the same output.  No third-party Python packages are used.
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path
from typing import Dict, Iterable, List, Optional, Sequence, Set, Tuple

# Affix flags that only add possessives.  Expanding these roughly doubles the
# list with "word's" entries, which are not useful for spelling suggestions.
SKIP_FLAGS = {"M"}

WORD_RE = re.compile(r"^[a-z][a-z'\-]*$", re.IGNORECASE)


class AffixRule:
    __slots__ = ("flag", "strip", "add", "condition")

    def __init__(self, flag: str, strip: str, add: str, condition: str) -> None:
        self.flag = flag
        self.strip = "" if strip == "0" else strip
        self.add = "" if add == "0" else add
        self.condition = condition

    def prefix_form(self, word: str) -> Optional[str]:
        if not re.search(r"^(?:" + self.condition + r")", word):
            return None
        if self.strip and not word.startswith(self.strip):
            return None
        return self.add + word[len(self.strip):]

    def suffix_form(self, word: str) -> Optional[str]:
        if not re.search(r"(?:" + self.condition + r")$", word):
            return None
        if self.strip and not word.endswith(self.strip):
            return None
        end = len(word) - len(self.strip) if self.strip else len(word)
        return word[:end] + self.add


def parse_aff(path: Path) -> Tuple[Dict[str, List[AffixRule]], Dict[str, List[AffixRule]], Dict[str, bool]]:
    prefixes: Dict[str, List[AffixRule]] = {}
    suffixes: Dict[str, List[AffixRule]] = {}
    cross: Dict[str, bool] = {}

    for raw in path.read_text(encoding="utf-8", errors="replace").splitlines():
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        parts = line.split()
        if parts[0] not in {"PFX", "SFX"}:
            continue
        if len(parts) < 4:
            continue
        flag = parts[1]
        if len(parts) == 4 and parts[2] in {"Y", "N"}:
            # Header line: ``PFX A Y 1``.
            cross[flag] = parts[2] == "Y"
            continue
        if len(parts) < 5:
            continue
        strip, add, condition = parts[2], parts[3], parts[4]
        if "/" in add:
            add = add.split("/", 1)[0]
        rule = AffixRule(flag, strip, add, condition)
        target = prefixes if parts[0] == "PFX" else suffixes
        target.setdefault(flag, []).append(rule)

    return prefixes, suffixes, cross


def parse_dic(path: Path) -> Iterable[Tuple[str, str]]:
    lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    for raw in lines[1:] if lines else []:
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        # A slash separates the word from its flags; a tab may start a comment.
        line = line.split("\t", 1)[0]
        if "/" in line:
            word, flags = line.split("/", 1)
            flags = flags.split()[0] if flags.split() else ""
        else:
            word, flags = line, ""
        word = word.strip()
        if not word:
            continue
        yield word, flags


def expand(
    entries: Iterable[Tuple[str, str]],
    prefixes: Dict[str, List[AffixRule]],
    suffixes: Dict[str, List[AffixRule]],
    cross: Dict[str, bool],
) -> Set[str]:
    forms: Set[str] = set()

    for raw_word, flag_text in entries:
        word = raw_word.strip()
        if not word or not WORD_RE.match(word):
            continue
        word = word.lower()
        forms.add(word)

        flags = [f for f in flag_text if f not in SKIP_FLAGS]
        prefix_hits: List[AffixRule] = []
        suffix_hits: List[AffixRule] = []

        for flag in flags:
            for rule in prefixes.get(flag, ()):
                form = rule.prefix_form(word)
                if form and WORD_RE.match(form):
                    forms.add(form.lower())
                    prefix_hits.append(rule)
            for rule in suffixes.get(flag, ()):
                form = rule.suffix_form(word)
                if form and WORD_RE.match(form):
                    forms.add(form.lower())
                    suffix_hits.append(rule)

        # Cross-product prefixes and suffixes (Hunspell "Y" flags).
        for pre in prefix_hits:
            if not cross.get(pre.flag, False):
                continue
            for suf in suffix_hits:
                if not cross.get(suf.flag, False):
                    continue
                if pre.strip and not word.startswith(pre.strip):
                    continue
                if suf.strip and not word.endswith(suf.strip):
                    continue
                start = len(pre.strip)
                end = len(word) - len(suf.strip) if suf.strip else len(word)
                if end < start:
                    continue
                combined = pre.add + word[start:end] + suf.add
                if WORD_RE.match(combined):
                    forms.add(combined.lower())

    return forms


def write_word_list(path: Path, words: Sequence[str], source: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    header = [
        "# TowelOffice offline word list",
        f"# Generated from {source} by scripts/generate_dictionaries.py.",
        "# One lowercase word per line. Deterministic, non-AI, no network access.",
        "# Do not edit by hand: regenerate from the Hunspell source instead.",
        "",
    ]
    with path.open("w", encoding="utf-8", newline="\n") as handle:
        handle.write("\n".join(header))
        for word in words:
            handle.write(word)
            handle.write("\n")


def main(argv: Optional[Sequence[str]] = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--aff", required=True, type=Path, help="Hunspell .aff file")
    parser.add_argument("--dic", required=True, type=Path, help="Hunspell .dic file")
    parser.add_argument("--out", required=True, type=Path, help="Output word list (.txt)")
    parser.add_argument(
        "--locale",
        default=None,
        help="Locale label used only in the generated header (default: output stem)",
    )
    args = parser.parse_args(argv)

    if not args.aff.is_file():
        parser.error(f"affix file not found: {args.aff}")
    if not args.dic.is_file():
        parser.error(f"dictionary file not found: {args.dic}")

    prefixes, suffixes, cross = parse_aff(args.aff)
    words = expand(parse_dic(args.dic), prefixes, suffixes, cross)

    # Deterministic ordering.  Shorter words first is friendlier for prefix
    # suggestions; ties are broken lexicographically.
    ordered = sorted(words, key=lambda w: (len(w), w))
    source = args.locale or f"{args.dic.name} + {args.aff.name}"
    write_word_list(args.out, ordered, source)

    print(f"Wrote {len(ordered)} words to {args.out}")
    print(f"  prefixes: {sum(len(v) for v in prefixes.values())} rules")
    print(f"  suffixes: {sum(len(v) for v in suffixes.values())} rules")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
