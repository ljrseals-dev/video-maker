#!/usr/bin/env python3
# Copyright (c) 2026 Lewis James Seals Jr. (ljrseals-dev)
# SPDX-License-Identifier: MIT
"""Reusable Motif-Video 2B T2V pipeline wrapper. Loads once per search."""
from __future__ import annotations
import os
os.environ.setdefault("PYTORCH_CUDA_ALLOC_CONF", "expandable_segments:True")
import time
from dataclasses import dataclass
from pathlib import Path
from typing import Any

MODEL_ID = "Motif-Technologies/Motif-Video-2B"
BUILTIN_NEGATIVE_PROMPT = (
    "text overlay, graphic overlay, watermark, logo, subtitles, timestamp, "
    "broadcast graphics, UI elements, random letters, frozen pose, rigid, "
    "static expression, jerky motion, mechanical motion, discontinuous motion, "
    "flat framing, depthless, dull lighting, monotone, crushed shadows, "
    "blown-out highlights, shifting background, fading background, poor continuity, "
    "identity drift, deformation, flickering, ghosting, smearing, duplication, "
    "mutated proportions, inconsistent clothing, flat colors, desaturated, "
    "tonally compressed, poor background separation, exposure shift, "
    "uneven brightness, color balance shift"
)

@dataclass(frozen=True)
class GenerationMetrics:
    output_path: str
    generation_time_s: float
    vram_peak_bytes: int
    file_size_bytes: int

class MotifGenerator:
    """Owns one pipeline instance and reuses it across candidates."""
    def __init__(self, memory_mode: str = "offload", model_id: str = MODEL_ID,
                 local_files_only: bool = False) -> None:
        if memory_mode not in {"cuda", "offload"}:
            raise ValueError("memory_mode must be 'cuda' or 'offload'")
        self.memory_mode, self.model_id = memory_mode, model_id
        self.local_files_only = local_files_only
        self._pipe: Any = None
        self._torch: Any = None
        self._apg_type: Any = None
        self._export_to_video: Any = None

    def load(self) -> None:
        if self._pipe is not None:
            return
        try:
            import torch
            from diffusers import AdaptiveProjectedGuidance, MotifVideoPipeline
            from diffusers.utils import export_to_video
        except ImportError as exc:
            raise RuntimeError("Install requirements-t2v.txt in a compatible CUDA environment") from exc
        if not torch.cuda.is_available():
            raise RuntimeError("Motif-Video inference requires an available CUDA device")
        pipe = MotifVideoPipeline.from_pretrained(
            self.model_id, torch_dtype=torch.bfloat16,
            local_files_only=self.local_files_only,
        )
        if self.memory_mode == "offload":
            pipe.enable_model_cpu_offload()
        else:
            pipe = pipe.to("cuda")
        self._torch, self._pipe = torch, pipe
        self._apg_type, self._export_to_video = AdaptiveProjectedGuidance, export_to_video

    def generate(self, prompt: str, params: dict[str, Any], output_path: str | Path,
                 width: int = 1280, height: int = 736, num_frames: int = 121,
                 fps: int = 24) -> GenerationMetrics:
        self.load()
        torch, pipe = self._torch, self._pipe
        out = Path(output_path)
        out.parent.mkdir(parents=True, exist_ok=True)
        mode = params.get("negative_prompt_mode", "builtin")
        if mode == "none":
            negative_prompt = None
        elif mode == "builtin":
            negative_prompt = BUILTIN_NEGATIVE_PROMPT
        else:
            raise ValueError(f"Unsupported negative_prompt_mode: {mode!r}")
        if params.get("post_sr", "none") != "none":
            raise ValueError("post_sr is restricted to 'none'; SR adapter is not implemented")

        # Current Diffusers MotifVideoPipeline takes guidance through its guider,
        # not a guidance_scale keyword on __call__. APG is rebuilt per candidate.
        pipe.guider = self._apg_type(
            guidance_scale=float(params["guidance_scale"]),
            adaptive_projected_guidance_norm_dim=(-1, -2, -4),
        )
        generator = torch.Generator(device="cuda").manual_seed(int(params["seed"]))
        torch.cuda.synchronize()
        torch.cuda.reset_peak_memory_stats()
        started = time.perf_counter()
        try:
            with torch.inference_mode():
                result = pipe(
                    prompt=prompt, negative_prompt=negative_prompt,
                    width=width, height=height, num_frames=num_frames,
                    num_inference_steps=int(params["num_inference_steps"]),
                    generator=generator,
                )
            torch.cuda.synchronize()
            self._export_to_video(result.frames[0], str(out), fps=fps)
            torch.cuda.synchronize()
        except RuntimeError as exc:
            if "out of memory" in str(exc).lower():
                torch.cuda.empty_cache()
                raise RuntimeError("CUDA_OUT_OF_MEMORY: candidate aborted; no score recorded") from exc
            raise
        elapsed = time.perf_counter() - started
        if not out.is_file() or out.stat().st_size == 0:
            raise RuntimeError(f"Generator produced no usable video at {out}")
        return GenerationMetrics(str(out), elapsed,
            int(torch.cuda.max_memory_allocated()), out.stat().st_size)
