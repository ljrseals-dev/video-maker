# Text-to-video parameter search

Author: Lewis James Seals Jr. (@ljrseals-dev)  
License: MIT. The repository's existing LICENSE remains authoritative.

This is a separate Python workflow. It does not modify the C++ frame renderer,
procedural data-video format, or existing encoding evaluator.

## Architecture

1. Read a plain mapping of dimension names to value lists from search_space.json.
2. Enumerate candidates lazily. When --brute-genius-root points to a trusted
   local redesigned-fiesta checkout, use its enumerator.count() and
   enumerator.cartesian(). Otherwise use an equivalent standard-library iterator.
3. Load one Motif-Video 2B Diffusers pipeline and reuse it for all candidates.
4. Set Diffusers AdaptiveProjectedGuidance for each candidate, then run the
   official DOVER single-video CLI as a separate process.
5. Append candidate results to a resumable JSONL checkpoint and rank successful
   candidates in summary.json.

Brute Genius boundary: redesigned-fiesta enumerator.py accepts a plain mapping
of dimensions to lists. Its fixed numeric objective registry cannot run DOVER
or accept an arbitrary external callback. This implementation uses Brute Genius
for enumeration only when its local checkout is explicitly supplied. DOVER
scoring and ranking remain in this external orchestrator. There is no fake MCP
plan/launch job, synthetic per-candidate price, or claim that Brute Genius
receives external scores.

## Search space

The initial grid is 48 combinations:
4 guidance values × 3 step counts × 2 negative-prompt modes × 2 seeds × 1 SR mode.

Super-resolution is disabled (post_sr is ["none"]) until a reproducible SR
adapter and its extra runtime/cost are implemented. FP8 is not enabled.
Inference uses BF16 and supports CUDA placement or Diffusers model CPU offload.
Guidance is applied through Diffusers AdaptiveProjectedGuidance, not a
guidance_scale argument to the Motif pipeline call. This searches inference
parameters, not pretrained model weights; it does not fine-tune Motif or train
LoRA adapters.

## Requirements

- Python 3.10+ and CUDA-compatible PyTorch.
- Motif model access and sufficient checkpoint/cache storage.
- FFmpeg support for Diffusers video export.
- Local official VQAssessment/DOVER checkout, dependencies, and official
  pretrained_weights/DOVER.pth checkpoint. No DOVER code or weights are
  downloaded by this project.
- Optional trusted local redesigned-fiesta checkout.

Install inference dependencies in a dedicated environment:

    python -m venv .venv
    . .venv/bin/activate
    python -m pip install --upgrade pip
    python -m pip install -r requirements-t2v.txt

Install DOVER separately using its official instructions. Its code and
checkpoint have their own upstream provenance and licenses.

## Budget controls

No model is loaded during --dry-run. An actual run requires explicit
--usd-per-hour. Preflight estimate:

    candidate_count × seconds_per_candidate × USD_per_hour / 3600

Default reservation: 900 seconds per candidate. Default ceiling: $20.
Default execution limit: 20 candidates (not all 48). The run is rejected before
loading Motif if the reservation exceeds the ceiling. The reserve is checked
again before every candidate.

For a local machine with no GPU rental charge, explicitly pass
--usd-per-hour 0. This is a compute-rental estimate, not an electricity bill
or provider billing integration. For rented hardware, supply the actual rate.
The script cannot enforce provider-side billing, startup charges, storage
charges, or charges outside this process. A single generation can exceed its
runtime reservation; this is a conservative guard, not a billing guarantee.

Dry run:

    python orchestrator.py --prompt "A cinematic cat in a garden." --limit 20 --usd-per-hour 2.00 --dry-run

Actual run (example; confirm hardware and budget first):

    python orchestrator.py --prompt "A cinematic cat in a garden." --limit 2 --max-cost-usd 20 --usd-per-hour 2.00 --seconds-per-candidate 900 --memory-mode offload --brute-genius-root ../redesigned-fiesta --dover-repo ../DOVER --dover-device cuda --resume

For local inference with no rental charge, use --usd-per-hour 0. Do not use
that value for rented hardware.

## Outputs

- brute_genius_space.json: exact plain mapping consumed by Brute Genius enumerator.
- results.jsonl: append-only candidate records. Failures are recorded and abort;
  they are never assigned fabricated zero scores.
- summary.json: ranked successful candidates.
- candidate-id.mp4: generated video.

Use --resume to skip candidates with prior status=complete records. Corrupt
JSONL checkpoints fail closed. Records include prompt, parameters, generation
time, DOVER time, peak PyTorch allocated VRAM during generation, file size,
score, and estimated compute cost.

## Failure behavior

- CUDA unavailable: stop before generation.
- CUDA OOM: clear cache where possible, record failure, abort; no score is fabricated.
- DOVER missing, nonzero exit, unparsable score, NaN/Inf, or score outside
  [0,1]: record failure and abort.
- Search space above 500 combinations: reject.
- Budget preflight above ceiling: reject before loading Motif.
- Unsupported negative-prompt or SR mode: reject.

## Quality-score interpretation

DOVER is a no-reference video-quality model with technical and aesthetic
branches. Its fused normalized output is a proxy learned from human-rated UGC
datasets, not objective ground truth and not a direct measure of prompt
faithfulness. A high score may prefer pleasing but semantically incorrect
outputs. Use prompt-specific human review. Do not compare scores across
different evaluator/checkpoint versions without recording their versions and
checkpoint hashes.

The official DOVER CLI uses evaluate_one_video.py --fusion and emits a
normalized fused score in [0,1]. The adapter validates that exact output rather
than scraping arbitrary numbers from logs.

## Model and hardware notes

The Motif model card documents Diffusers MotifVideoPipeline, BF16 loading,
1280×736, 121 frames, 50 steps, and model CPU offload for lower-VRAM devices.
The current Diffusers API accepts num_inference_steps but receives guidance
through a BaseGuidance object; this adapter sets AdaptiveProjectedGuidance
for each candidate. Actual VRAM and speed depend on software versions,
resolution, frame count, attention backend, and GPU. FP8, GGUF, SageAttention,
I2V, and Real-ESRGAN are not enabled. No benchmark or speedup claim is made
until run on target hardware.

## Tests

CI runs dependency-free Python syntax and search-contract tests. It does not
download Motif weights, install CUDA, run DOVER, or perform GPU inference.
GPU/model/VQA integration remains NOT RUN until tested on compatible hardware.

## Licensing

All new project code is MIT licensed and carries SPDX MIT headers. The
existing repository MIT LICENSE is unchanged. Motif-Video 2B's model card
identifies that model as Apache-2.0; DOVER and dependencies retain their own
upstream licenses and notices.
