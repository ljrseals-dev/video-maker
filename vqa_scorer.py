#!/usr/bin/env python3
# Copyright (c) 2026 Lewis James Seals Jr. (ljrseals-dev)
# SPDX-License-Identifier: MIT
"""Strict subprocess adapter for official VQAssessment/DOVER CLI."""
from __future__ import annotations
import math
import re
import subprocess
import sys
from pathlib import Path

_SCORE_RE = re.compile(
    r"Normalized fused overall score\s*\(scale in \[0,1\]\)\s*:\s*"
    r"([-+]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][-+]?\d+)?)"
)

def score_dover(video_path: str | Path, dover_repo: str | Path,
                config_path: str | Path | None = None, device: str = "cuda",
                timeout_s: int = 600) -> tuple[float, dict[str, float]]:
    video = Path(video_path).resolve(strict=True)
    repo = Path(dover_repo).resolve(strict=True)
    script = repo / "evaluate_one_video.py"
    config = Path(config_path).resolve(strict=True) if config_path else repo / "dover.yml"
    if not script.is_file():
        raise FileNotFoundError(f"DOVER evaluator not found: {script}")
    if not config.is_file():
        raise FileNotFoundError(f"DOVER config not found: {config}")
    command = [sys.executable, str(script), "--opt", str(config),
               "--video_path", str(video), "--device", device, "--fusion"]
    completed = subprocess.run(command, cwd=str(repo), capture_output=True,
                               text=True, timeout=timeout_s, check=False)
    output = completed.stdout + "\n" + completed.stderr
    if completed.returncode != 0:
        raise RuntimeError(f"DOVER exit {completed.returncode}:\n{output[-4000:]}")
    matches = _SCORE_RE.findall(output)
    if len(matches) != 1:
        raise RuntimeError("Expected exactly one official DOVER fused score:\n" + output[-4000:])
    value = float(matches[0])
    if not math.isfinite(value):
        raise ValueError(f"DOVER returned non-finite score: {value}")
    if not 0.0 <= value <= 1.0:
        raise ValueError(f"DOVER score outside [0,1]: {value}")
    return value, {"dover_fused": value}

def score_video(video_path: str | Path, dover_repo: str | Path,
                config_path: str | Path | None = None, device: str = "cuda") -> float:
    return score_dover(video_path, dover_repo, config_path, device)[0]
