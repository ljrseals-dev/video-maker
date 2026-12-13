#!/usr/bin/env python3
# Copyright (c) 2026 Lewis James Seals Jr. (ljrseals-dev)
# SPDX-License-Identifier: MIT
"""Optional two-stage LTX-2 19B high-quality verification runner.

This adapter is separate from Motif parameter search. Model weights are governed
by the upstream LTX-2 Community License, not this repository's MIT license.
"""
from __future__ import annotations

import argparse
import json
import math
import sys
import time
from pathlib import Path
from typing import Any

MODEL_ID = "Lightricks/LTX-2"
STAGE2_LORA = "ltx-2-19b-distilled-lora-384.safetensors"
DEFAULT_NEGATIVE = (
    "shaky, glitchy, low quality, worst quality, deformed, distorted, "
    "disfigured, motion smear, motion artifacts, fused fingers, bad anatomy, "
    "weird hand, ugly, transition, static"
)


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prompt", required=True)
    parser.add_argument("--output", default="ltx2-verification.mp4")
    parser.add_argument("--width", type=int, default=768,
                        help="Stage-1 width; two-stage output is 2x spatially")
    parser.add_argument("--height", type=int, default=512,
                        help="Stage-1 height; two-stage output is 2x spatially")
    parser.add_argument("--frames", type=int, default=121)
    parser.add_argument("--fps", type=float, default=24.0)
    parser.add_argument("--steps", type=int, default=40)
    parser.add_argument("--guidance-scale", type=float, default=4.0)
    parser.add_argument("--seed", type=int, default=42)
    parser.add_argument("--device", default="cuda:0")
    parser.add_argument("--negative-prompt", default=DEFAULT_NEGATIVE)
    parser.add_argument("--dover-repo", default=None,
                        help="Optional local official DOVER checkout for a separate proxy score")
    parser.add_argument("--dover-config", default=None)
    parser.add_argument("--dover-device", default="cuda")
    return parser


def validate_args(args: argparse.Namespace) -> None:
    if not args.prompt.strip():
        raise ValueError("Prompt must not be empty")
    if args.width < 64 or args.height < 64 or args.width % 32 or args.height % 32:
        raise ValueError("Stage-1 width and height must be >=64 and divisible by 32")
    if args.frames < 9 or (args.frames - 1) % 8 != 0 or not math.isfinite(args.fps) or args.fps <= 0 or args.steps < 1:
        raise ValueError("Frames must be 8k+1; fps and inference steps must be positive")
    if not math.isfinite(args.guidance_scale) or args.guidance_scale < 0:
        raise ValueError("guidance scale must be finite and non-negative")
    if args.width * 2 > 3840 or args.height * 2 > 2176:
        raise ValueError("Two-stage output is capped at 3840x2176 in this runner")


def generate(args: argparse.Namespace) -> dict[str, Any]:
    try:
        import torch
        from diffusers import FlowMatchEulerDiscreteScheduler
        from diffusers.pipelines.ltx2 import LTX2Pipeline, LTX2LatentUpsamplePipeline
        from diffusers.pipelines.ltx2.latent_upsampler import LTX2LatentUpsamplerModel
        from diffusers.pipelines.ltx2.utils import STAGE_2_DISTILLED_SIGMA_VALUES
        from diffusers.pipelines.ltx2.export_utils import encode_video
    except ImportError as exc:
        raise RuntimeError(
            "LTX-2 requires a recent Diffusers main/source install; see T2V_SEARCH.md"
        ) from exc

    device = args.device
    if device.startswith("cuda") and not torch.cuda.is_available():
        raise RuntimeError("CUDA was requested but is unavailable")
    dtype = torch.bfloat16
    generator = torch.Generator(device=device).manual_seed(args.seed)
    output = Path(args.output)
    output.parent.mkdir(parents=True, exist_ok=True)

    if device.startswith("cuda"):
        torch.cuda.reset_peak_memory_stats(device)
        torch.cuda.synchronize(device)
    started = time.perf_counter()

    # Official LTX-2 two-stage path: stage 1 at target base resolution,
    # latent x2 spatial upsample, then distilled-LoRA refinement.
    pipe = LTX2Pipeline.from_pretrained(MODEL_ID, torch_dtype=dtype)
    pipe.enable_sequential_cpu_offload(device=device)
    video_latent, audio_latent = pipe(
        prompt=args.prompt,
        negative_prompt=args.negative_prompt,
        width=args.width,
        height=args.height,
        num_frames=args.frames,
        frame_rate=args.fps,
        num_inference_steps=args.steps,
        sigmas=None,
        guidance_scale=args.guidance_scale,
        generator=generator,
        output_type="latent",
        return_dict=False,
    )

    latent_upsampler = LTX2LatentUpsamplerModel.from_pretrained(
        MODEL_ID, subfolder="latent_upsampler", torch_dtype=dtype
    )
    upsample_pipe = LTX2LatentUpsamplePipeline(
        vae=pipe.vae, latent_upsampler=latent_upsampler
    )
    upsample_pipe.enable_model_cpu_offload(device=device)
    upscaled_video_latent = upsample_pipe(
        latents=video_latent, output_type="latent", return_dict=False
    )[0]

    pipe.load_lora_weights(
        MODEL_ID, adapter_name="stage_2_distilled", weight_name=STAGE2_LORA
    )
    pipe.set_adapters("stage_2_distilled", 1.0)
    pipe.vae.enable_tiling()
    pipe.scheduler = FlowMatchEulerDiscreteScheduler.from_config(
        pipe.scheduler.config, use_dynamic_shifting=False, shift_terminal=None
    )
    video, audio = pipe(
        latents=upscaled_video_latent,
        audio_latents=audio_latent,
        prompt=args.prompt,
        negative_prompt=args.negative_prompt,
        num_inference_steps=3,
        noise_scale=STAGE_2_DISTILLED_SIGMA_VALUES[0],
        sigmas=STAGE_2_DISTILLED_SIGMA_VALUES,
        generator=generator,
        guidance_scale=1.0,
        output_type="np",
        return_dict=False,
    )
    encode_video(
        video[0],
        fps=args.fps,
        audio=audio[0].float().cpu(),
        audio_sample_rate=pipe.vocoder.config.output_sampling_rate,
        output_path=str(output),
    )
    if device.startswith("cuda"):
        torch.cuda.synchronize(device)
        peak_vram = int(torch.cuda.max_memory_allocated(device))
    else:
        peak_vram = None
    elapsed = time.perf_counter() - started
    if not output.is_file() or output.stat().st_size == 0:
        raise RuntimeError(f"LTX-2 produced no usable output at {output}")

    result: dict[str, Any] = {
        "model_id": MODEL_ID,
        "model_family": "LTX-2 19B",
        "model_license": "LTX-2 Community License Agreement (not MIT)",
        "code_license": "MIT",
        "pipeline": "official two-stage latent x2 upsample + distilled LoRA refinement",
        "prompt": args.prompt,
        "stage1_width": args.width,
        "stage1_height": args.height,
        "output_width": args.width * 2,
        "output_height": args.height * 2,
        "frames": args.frames,
        "fps": args.fps,
        "steps_stage1": args.steps,
        "seed": args.seed,
        "elapsed_time_s": round(elapsed, 3),
        "peak_allocated_vram_bytes": peak_vram,
        "file_size_bytes": output.stat().st_size,
        "output": str(output),
    }
    if args.dover_repo:
        from vqa_scorer import score_dover
        score, components = score_dover(
            output, args.dover_repo, args.dover_config, args.dover_device
        )
        result["dover_fused_proxy_score"] = score
        result["dover_components"] = components
        result["dover_interpretation"] = (
            "No-reference quality proxy; not ground truth or prompt-faithfulness"
        )
    return result


def main() -> int:
    args = build_parser().parse_args()
    try:
        validate_args(args)
        result = generate(args)
        sidecar = Path(args.output).with_suffix(".json")
        sidecar.write_text(json.dumps(result, indent=2, allow_nan=False) + "\n",
                           encoding="utf-8")
        print(json.dumps(result, indent=2, allow_nan=False))
        return 0
    except Exception as exc:
        print(f"FATAL: {type(exc).__name__}: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
