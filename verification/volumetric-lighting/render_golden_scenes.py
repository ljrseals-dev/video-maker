#!/usr/bin/env python3
"""Render deterministic candidate images; never promotes them to goldens."""
from __future__ import annotations
import argparse
from pathlib import Path
import subprocess
import sys

SCENES = (
    "flashlight-through-forest",
    "screen-space-fallback",
    "fully-occluded-light",
    "light-intersects-camera-near-plane",
)

def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--renderer", required=True, type=Path)
    parser.add_argument("--output-dir", required=True, type=Path)
    args = parser.parse_args()
    if not args.renderer.is_file():
        print(f"renderer executable missing: {args.renderer}", file=sys.stderr)
        return 1
    args.output_dir.mkdir(parents=True, exist_ok=True)
    result = subprocess.run(
        [str(args.renderer), str(args.output_dir)],
        check=False,
        text=True,
        capture_output=True,
    )
    print(result.stdout, end="")
    if result.stderr:
        print(result.stderr, file=sys.stderr, end="")
    if result.returncode:
        return result.returncode
    missing = [name for name in SCENES
               if not (args.output_dir / f"{name}.ppm").is_file()]
    if missing:
        print("renderer omitted candidate scenes: " + ", ".join(missing),
              file=sys.stderr)
        return 1
    print("CANDIDATE_SCENES_PASS count=4; outputs are not approved goldens")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
