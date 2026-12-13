#!/usr/bin/env python3
"""Compare candidate PPMs with explicitly approved references and thresholds."""
from __future__ import annotations
import argparse
import json
import math
from pathlib import Path
import sys

def read_ppm(path: Path):
    data = path.read_bytes()
    if not data.startswith(b"P6"):
        raise ValueError(f"{path}: expected binary P6 PPM")
    # PPM header tokens; comments are accepted before the binary payload.
    i = 2
    tokens = []
    while len(tokens) < 3:
        while i < len(data) and data[i] in b" \t\r\n":
            i += 1
        if i < len(data) and data[i] == 35:
            while i < len(data) and data[i] not in b"\r\n":
                i += 1
            continue
        start = i
        while i < len(data) and data[i] not in b" \t\r\n":
            i += 1
        if start == i:
            raise ValueError(f"{path}: malformed PPM header")
        tokens.append(int(data[start:i]))
    width, height, maximum = tokens
    if maximum != 255:
        raise ValueError(f"{path}: expected max channel value 255")
    while i < len(data) and data[i] in b" \t\r\n":
        i += 1
    pixels = data[i:]
    if len(pixels) != width * height * 3:
        raise ValueError(f"{path}: pixel payload size mismatch")
    return width, height, pixels

def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--candidate-dir", required=True, type=Path)
    parser.add_argument("--golden-dir", required=True, type=Path)
    parser.add_argument("--manifest", required=True, type=Path)
    parser.add_argument("--report", required=True, type=Path)
    args = parser.parse_args()
    manifest = json.loads(args.manifest.read_text(encoding="utf-8"))
    scenarios = manifest["required_golden_scenarios"]
    thresholds = manifest.get("golden_thresholds", {})
    missing = []
    results = []
    failed = False
    for scene in scenarios:
        candidate = args.candidate_dir / f"{scene}.ppm"
        golden = args.golden_dir / f"{scene}.ppm"
        limits = thresholds.get(scene)
        if (not candidate.is_file() or not golden.is_file() or
                not isinstance(limits, dict) or
                "max_error" not in limits or "mean_error" not in limits):
            missing.append(scene)
            continue
        if (not math.isfinite(float(limits["max_error"])) or
                not math.isfinite(float(limits["mean_error"])) or
                float(limits["max_error"]) < 0 or
                float(limits["mean_error"]) < 0):
            raise ValueError(f"{scene}: invalid max_error/mean_error thresholds")
        cw, ch, cp = read_ppm(candidate)
        gw, gh, gp = read_ppm(golden)
        if (cw, ch) != (gw, gh):
            results.append({"scene": scene, "status": "FAIL",
                            "reason": "dimension mismatch",
                            "candidate": [cw, ch], "golden": [gw, gh]})
            failed = True
            continue
        errors = [abs(a-b)/255.0 for a,b in zip(cp,gp)]
        maximum = max(errors, default=0.0)
        mean = sum(errors)/len(errors) if errors else 0.0
        passed = (maximum <= float(limits["max_error"]) and
                  mean <= float(limits["mean_error"]))
        results.append({"scene": scene, "status": "PASS" if passed else "FAIL",
                        "max_error": maximum, "mean_error": mean,
                        "limits": limits})
        failed = failed or not passed
    report = {"overall": "FAIL" if failed else ("BLOCKED" if missing else "PASS"),
              "missing_references_or_thresholds": missing, "scenes": results}
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text(json.dumps(report, indent=2)+"\n", encoding="utf-8")
    print(json.dumps(report, indent=2))
    if failed:
        return 1
    return 2 if missing else 0

if __name__ == "__main__":
    raise SystemExit(main())
