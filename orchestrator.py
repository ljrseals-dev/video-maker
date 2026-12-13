#!/usr/bin/env python3
# Copyright (c) 2026 Lewis James Seals Jr. (ljrseals-dev)
# SPDX-License-Identifier: MIT
"""Budget-gated Motif-Video parameter search with external DOVER scoring."""
from __future__ import annotations
import argparse
import hashlib
import json
import math
import os
import sys
import time
from pathlib import Path
from typing import Any
from brute_genius_client import count_combinations, enumerate_candidates, export_brute_genius_space, load_space

MAX_COMBINATIONS = 500
DEFAULT_MAX_COST_USD = 20.0
DEFAULT_SECONDS_PER_CANDIDATE = 900.0

def canonical_id(prompt: str, params: dict[str, Any]) -> str:
    value = json.dumps({"prompt": prompt, "model": "Motif-Technologies/Motif-Video-2B",
                        "params": params}, sort_keys=True, separators=(",", ":"))
    return hashlib.sha256(value.encode()).hexdigest()[:16]

def estimate_cost_usd(candidates: int, seconds_per_candidate: float,
                      usd_per_hour: float) -> float:
    if (candidates < 0 or not math.isfinite(seconds_per_candidate)
            or not math.isfinite(usd_per_hour)
            or seconds_per_candidate <= 0 or usd_per_hour < 0):
        raise ValueError("Invalid cost-estimation inputs")
    return candidates * seconds_per_candidate * usd_per_hour / 3600.0

def load_completed(path: Path) -> set[str]:
    found: set[str] = set()
    if not path.exists():
        return found
    with path.open("r", encoding="utf-8") as handle:
        for line_no, line in enumerate(handle, 1):
            if not line.strip():
                continue
            try:
                item = json.loads(line)
            except json.JSONDecodeError as exc:
                raise RuntimeError(f"Corrupt checkpoint at line {line_no}; refusing resume") from exc
            if item.get("status") == "complete":
                found.add(str(item.get("candidate_id", "")))
    return found

def append_jsonl(path: Path, record: dict[str, Any]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("a", encoding="utf-8") as handle:
        handle.write(json.dumps(record, sort_keys=True, allow_nan=False) + "\n")
        handle.flush()
        os.fsync(handle.fileno())

def build_parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--prompt", required=True)
    p.add_argument("--search-space", default="search_space.json")
    p.add_argument("--output-dir", default="t2v-search-results")
    p.add_argument("--limit", type=int, default=20)
    p.add_argument("--max-cost-usd", type=float, default=DEFAULT_MAX_COST_USD)
    p.add_argument("--usd-per-hour", type=float, default=None,
                   help="Explicit GPU hourly rate; pass 0 only for local compute with no rental charge")
    p.add_argument("--seconds-per-candidate", type=float, default=DEFAULT_SECONDS_PER_CANDIDATE)
    p.add_argument("--brute-genius-root", default=None)
    p.add_argument("--dover-repo", default=None)
    p.add_argument("--dover-config", default=None)
    p.add_argument("--dover-device", default="cuda")
    p.add_argument("--memory-mode", choices=("offload", "cuda"), default="offload")
    p.add_argument("--width", type=int, default=1280)
    p.add_argument("--height", type=int, default=736)
    p.add_argument("--frames", type=int, default=121)
    p.add_argument("--fps", type=int, default=24)
    p.add_argument("--dry-run", action="store_true")
    p.add_argument("--resume", action="store_true")
    return p

def run(args: argparse.Namespace) -> int:
    if not args.prompt.strip() or args.limit < 1 or args.seconds_per_candidate <= 0:
        raise ValueError("Prompt, positive --limit and positive runtime reservation are required")
    if not math.isfinite(args.max_cost_usd) or args.max_cost_usd < 0:
        raise ValueError("--max-cost-usd must be finite and non-negative")
    if args.usd_per_hour is not None and (
        not math.isfinite(args.usd_per_hour) or args.usd_per_hour < 0
    ):
        raise ValueError("--usd-per-hour must be finite and non-negative")
    space = load_space(args.search_space)
    total = count_combinations(space)
    if total > MAX_COMBINATIONS:
        raise ValueError(f"Search space {total} exceeds project cap {MAX_COMBINATIONS}")
    candidates = list(enumerate_candidates(space, args.brute_genius_root))[:args.limit]
    if not candidates:
        raise ValueError("No candidates selected")
    output_dir = Path(args.output_dir)
    output_dir.mkdir(parents=True, exist_ok=True)
    export_brute_genius_space(space, output_dir / "brute_genius_space.json")

    if args.dry_run:
        estimate = None if args.usd_per_hour is None else estimate_cost_usd(
            len(candidates), args.seconds_per_candidate, args.usd_per_hour)
        print(json.dumps({
            "mode": "dry-run", "total_combinations": total,
            "selected_candidates": len(candidates), "estimated_cost_usd": estimate,
            "max_cost_usd": args.max_cost_usd,
            "within_budget": estimate is None or estimate <= args.max_cost_usd,
            "enumerator": "Brute Genius" if args.brute_genius_root else "local compatible fallback",
            "model_loaded": False, "inference_started": False,
        }, indent=2))
        return 0

    if args.usd_per_hour is None:
        raise ValueError("Refusing inference without explicit --usd-per-hour (0 for local compute)")
    if not math.isfinite(args.usd_per_hour) or args.usd_per_hour < 0:
        raise ValueError("--usd-per-hour must be finite and non-negative")
    if not args.dover_repo:
        raise ValueError("--dover-repo is required; no substitute metric is silently selected")
    results_path = output_dir / "results.jsonl"
    if results_path.exists() and not args.resume:
        raise RuntimeError("results.jsonl already exists; choose a new output directory or pass --resume")
    completed = load_completed(results_path) if args.resume else set()
    prior_cost = 0.0
    if args.resume and results_path.exists():
        for line in results_path.read_text(encoding="utf-8").splitlines():
            item = json.loads(line)
            if item.get("status") == "complete":
                prior_cost += float(item.get("estimated_compute_cost_usd", 0.0))
    pending = [item for item in candidates if canonical_id(args.prompt, item) not in completed]
    reserve = estimate_cost_usd(len(pending), args.seconds_per_candidate, args.usd_per_hour)
    if prior_cost + reserve > args.max_cost_usd:
        raise RuntimeError(
            f"Budget preflight rejected: prior spend plus reserve {prior_cost + reserve:.4f} USD "
            f"exceeds ceiling {args.max_cost_usd:.4f} USD"
        )
    from motif_inference import MotifGenerator
    from vqa_scorer import score_dover
    generator = MotifGenerator(memory_mode=args.memory_mode)
    actual_cost = 0.0
    successful = 0
    for index, params in enumerate(candidates, 1):
        cid = canonical_id(args.prompt, params)
        if cid in completed:
            print(f"[{index}/{len(candidates)}] complete already: {cid}")
            continue
        reserve_one = estimate_cost_usd(1, args.seconds_per_candidate, args.usd_per_hour)
        if prior_cost + actual_cost + reserve_one > args.max_cost_usd:
            raise RuntimeError("Budget reserve exhausted before next candidate")
        budget_overrun = False
        video_path = output_dir / f"{cid}.mp4"
        record: dict[str, Any] = {
            "candidate_id": cid, "index": index, "params": params,
            "prompt": args.prompt, "model_id": "Motif-Technologies/Motif-Video-2B",
            "status": "running",
        }
        started = time.perf_counter()
        try:
            metrics = generator.generate(args.prompt, params, video_path,
                width=args.width, height=args.height, num_frames=args.frames, fps=args.fps)
            vqa_started = time.perf_counter()
            score, components = score_dover(video_path, args.dover_repo,
                                             args.dover_config, args.dover_device)
            vqa_time = time.perf_counter() - vqa_started
            if not math.isfinite(score):
                raise ValueError(f"DOVER returned NaN/Inf: {score}")
            elapsed = time.perf_counter() - started
            candidate_cost = estimate_cost_usd(
                1, metrics.generation_time_s + vqa_time, args.usd_per_hour)
            actual_cost += candidate_cost
            budget_overrun = prior_cost + actual_cost > args.max_cost_usd
            record.update({
                "status": "complete", "budget_overrun": budget_overrun,
                "vqa_score": score, "vqa_components": components,
                "generation_time_s": metrics.generation_time_s, "vqa_time_s": vqa_time,
                "elapsed_time_s": elapsed, "vram_peak_bytes": metrics.vram_peak_bytes,
                "vram_peak_gib": round(metrics.vram_peak_bytes / (1024 ** 3), 3),
                "file_size_bytes": metrics.file_size_bytes, "video_path": str(video_path),
                "estimated_compute_cost_usd": round(candidate_cost, 6),
            })
            append_jsonl(results_path, record)
            successful += 1
            print(f"[{index}/{len(candidates)}] DOVER={score:.5f} generation={metrics.generation_time_s:.1f}s VRAM_peak={record['vram_peak_gib']:.2f}GiB")
        except Exception as exc:
            record.update({"status": "failed", "error_type": type(exc).__name__, "error": str(exc)})
            append_jsonl(results_path, record)
            raise
        if budget_overrun:
            raise RuntimeError(
                "Measured runtime exceeded the cost reservation after this candidate; "
                "its result was saved and no further candidate will run"
            )

    records = []
    if results_path.exists():
        for line in results_path.read_text(encoding="utf-8").splitlines():
            item = json.loads(line)
            if item.get("status") == "complete":
                records.append(item)
    ranked = sorted(records, key=lambda item: item["vqa_score"], reverse=True)
    summary = {
        "model_id": "Motif-Technologies/Motif-Video-2B", "prompt": args.prompt,
        "total_space_combinations": total, "selected_candidates": len(candidates),
        "successful_candidates_this_run": successful, "max_cost_usd": args.max_cost_usd,
        "estimated_compute_cost_usd_this_run": round(actual_cost, 6),
        "ranking_metric": "DOVER fused no-reference proxy; not ground truth",
        "top_candidates": ranked[:5],
    }
    (output_dir / "summary.json").write_text(
        json.dumps(summary, indent=2, allow_nan=False) + "\n", encoding="utf-8")
    print(f"Saved {results_path} and {output_dir / 'summary.json'}")
    return 0

def main() -> int:
    args = build_parser().parse_args()
    try:
        return run(args)
    except Exception as exc:
        print(f"FATAL: {type(exc).__name__}: {exc}", file=sys.stderr)
        return 2

if __name__ == "__main__":
    raise SystemExit(main())
