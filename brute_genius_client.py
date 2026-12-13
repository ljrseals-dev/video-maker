#!/usr/bin/env python3
# Copyright (c) 2026 Lewis James Seals Jr. (ljrseals-dev)
# SPDX-License-Identifier: MIT
"""Brute Genius-compatible Cartesian enumeration/export boundary.

redesigned-fiesta enumerator.py accepts dict[str,list] and lazily yields
Cartesian candidates. Its fixed numeric objective registry cannot run DOVER.
Only its enumeration functions are used; scoring remains external.
"""
from __future__ import annotations
import itertools
import json
from pathlib import Path
from typing import Any, Iterator

def load_space(path: str | Path) -> dict[str, list[Any]]:
    with Path(path).open("r", encoding="utf-8") as handle:
        value = json.load(handle)
    if not isinstance(value, dict) or not value:
        raise ValueError("Search space must be a non-empty JSON object")
    for key, values in value.items():
        if not isinstance(key, str) or not key or not isinstance(values, list) or not values:
            raise ValueError(f"Invalid search dimension: {key!r}")
    return value

def count_combinations(space: dict[str, list[Any]]) -> int:
    total = 1
    for values in space.values():
        total *= len(values)
    return total

def enumerate_candidates(space: dict[str, list[Any]],
                          brute_genius_root: str | Path | None = None) -> Iterator[dict[str, Any]]:
    if brute_genius_root is not None:
        enumerator_path = Path(brute_genius_root).resolve(strict=True) / "enumerator.py"
        if not enumerator_path.is_file():
            raise FileNotFoundError(f"Brute Genius enumerator.py not found: {enumerator_path}")
        namespace: dict[str, Any] = {}
        source = enumerator_path.read_text(encoding="utf-8")
        exec(compile(source, str(enumerator_path), "exec"), namespace)
        total = namespace["count"](space)
        hard_cap = int(namespace.get("MAX_COMBINATIONS", 10**9))
        if total > hard_cap:
            raise ValueError(f"Brute Genius hard cap exceeded: {total} > {hard_cap}")
        yield from namespace["cartesian"](space)
        return
    keys = list(space)
    for values in itertools.product(*(space[key] for key in keys)):
        yield dict(zip(keys, values))

def export_brute_genius_space(space: dict[str, list[Any]], output_path: str | Path) -> None:
    target = Path(output_path)
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(json.dumps(space, indent=2, sort_keys=True) + "\n", encoding="utf-8")
