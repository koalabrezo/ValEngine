#!/usr/bin/env python3
"""Validate ValEngine's UTF-8 JSON language catalogs.

Checks: strict UTF-8 (no BOM), flat string objects, duplicate keys, equal key sets,
non-empty values, valid named placeholders, and identical placeholder sets in both languages.
Exit status is 1 for any error. Only the Python standard library is required.
"""
from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

NAME = re.compile(r"^[A-Za-z0-9_]+$")


def placeholders(text: str) -> tuple[set[str], str | None]:
    names: set[str] = set()
    i = 0
    while i < len(text):
        c = text[i]
        if c == "{":
            if i + 1 < len(text) and text[i + 1] == "{":
                i += 2
                continue
            end = text.find("}", i + 1)
            if end < 0:
                return names, f"unclosed '{{' at character {i + 1}"
            name = text[i + 1:end]
            if not NAME.match(name):
                return names, f"bad placeholder {{{name}}}"
            names.add(name)
            i = end + 1
        elif c == "}":
            if i + 1 < len(text) and text[i + 1] == "}":
                i += 2
                continue
            return names, f"unmatched '}}' at character {i + 1}"
        else:
            i += 1
    return names, None


def load(path: Path, errors: list[str]) -> dict[str, str] | None:
    try:
        raw = path.read_bytes()
    except OSError as exc:
        errors.append(f"{path.name}: cannot read: {exc}")
        return None
    if raw.startswith(b"\xef\xbb\xbf"):
        errors.append(f"{path.name}: UTF-8 BOM is not allowed")
        raw = raw[3:]
    try:
        text = raw.decode("utf-8", errors="strict")
    except UnicodeDecodeError as exc:
        errors.append(f"{path.name}: invalid UTF-8 at byte {exc.start}: {exc.reason}")
        return None
    duplicates: list[str] = []

    def pairs(items: list[tuple[str, object]]) -> dict[str, object]:
        result: dict[str, object] = {}
        for key, value in items:
            if key in result:
                duplicates.append(key)
            result[key] = value
        return result

    try:
        data = json.loads(text, object_pairs_hook=pairs)
    except json.JSONDecodeError as exc:
        errors.append(f"{path.name}: invalid JSON at line {exc.lineno}, column {exc.colno}: {exc.msg}")
        return None
    for key in duplicates:
        errors.append(f"{path.name}: duplicate key {key!r}")
    if not isinstance(data, dict):
        errors.append(f"{path.name}: root must be an object")
        return None
    good: dict[str, str] = {}
    for key, value in data.items():
        if not isinstance(key, str) or not key:
            errors.append(f"{path.name}: empty key")
            continue
        if not isinstance(value, str):
            errors.append(f"{path.name}: {key!r} must map to a string, got {type(value).__name__}")
            continue
        if not value:
            errors.append(f"{path.name}: {key!r} is empty")
            continue
        good[key] = value
    return good


def main() -> int:
    repo = Path(__file__).resolve().parents[2]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", nargs="?", type=Path, default=repo / "resources" / "lang")
    parser.add_argument("--unused", action="store_true", help="also list keys not found literally in src (heuristic)")
    args = parser.parse_args()
    errors: list[str] = []
    en = load(args.directory / "en-US.json", errors)
    zh = load(args.directory / "zh-CN.json", errors)
    if en is None or zh is None:
        print("\n".join(errors))
        return 1
    for key in sorted(en.keys() - zh.keys()):
        errors.append(f"zh-CN.json: missing translation {key!r}")
    for key in sorted(zh.keys() - en.keys()):
        errors.append(f"zh-CN.json: extra key {key!r} (not in en-US.json)")
    for key in sorted(en.keys() & zh.keys()):
        pe, e1 = placeholders(en[key])
        pz, e2 = placeholders(zh[key])
        if e1:
            errors.append(f"en-US.json: {key!r}: {e1}")
        if e2:
            errors.append(f"zh-CN.json: {key!r}: {e2}")
        if not e1 and not e2 and pe != pz:
            errors.append(f"{key!r}: placeholders differ: English {sorted(pe)}, Chinese {sorted(pz)}")
    if len(en) == len(zh):
        value_groups: dict[str, list[str]] = {}
        for key, value in en.items():
            value_groups.setdefault(value, []).append(key)
        collisions = {v: ks for v, ks in value_groups.items() if len(ks) > 1}
        if collisions:
            print(f"note: {len(collisions)} English source values are shared by several keys (contextual duplicates)")
    if args.unused:
        corpus = "\n".join(p.read_text(encoding="utf-8", errors="ignore") for p in (repo / "src").rglob("*") if p.suffix in (".cpp", ".h", ".rc", ".inc") or p.name.endswith(".in"))
        # Templates and keys assembled from prefixes do not always appear literally; this is advisory only.
        unused = sorted(k for k in en if f'"{k}' not in corpus and k not in corpus)
        print(f"note: {len(unused)} keys not found literally in src (advisory)")
        for key in unused[:30]:
            print("  ", key)
    if errors:
        print(f"FAILED: {len(errors)} error(s)")
        for error in errors:
            print("  -", error)
        return 1
    templates = sum(1 for v in en.values() if placeholders(v)[0])
    print(f"OK: {len(en)} entries ({len(en) - templates} static, {templates} templates); keys and placeholders match in en-US and zh-CN")
    return 0


if __name__ == "__main__":
    sys.exit(main())
