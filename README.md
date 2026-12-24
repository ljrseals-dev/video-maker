# Unrealistic Video Maker

**HD → 4K → 8K → 2045+ offline video & image pipeline for Unrealistic Engine.**

**Author and project maintainer:** Lewis James Seals Jr. (@ljrseals-dev)

**Live repository:** [github.com/ljrseals-dev/video-maker](https://github.com/ljrseals-dev/video-maker)

Header-only C++17 extension of [Unrealistic Engine](https://github.com/ljrseals-dev/Unrealistic-Engine).  
Pure standard-library CPU path; optional OpenEXR / JPEG XL / FFmpeg behind `#ifdef` guards.

## Quick start

```bash
cmake -S . -B build && cmake --build build
./build/ue_video_maker --res 720p --duration 2 --backend png --out frames/frame_%06d.png
ctest --test-dir build --output-on-failure
```

Or without CMake:

```bash
g++ -std=c++17 -O2 -Iinclude examples/video_maker.cpp -o ue_video_maker
./ue_video_maker --help
```

## Architecture

| Layer | Headers | Role |
|-------|---------|------|
| `im/` | `color_metadata.hpp`, `resolution.hpp`, `quality.hpp`, `png_writer.hpp`, `exr_writer.hpp`, `jxl_writer.hpp` | Colour science, quality metrics, resolution/tiles/SSAA, image codecs |
| `eng/` | `video_writer.hpp`, `timeline.hpp`, `rate_distortion.hpp` | Video output, deterministic timeline, measured encoding search |

All public colour math stays **linear scene-referred** until the final display transform.

## Unified rendering contract

The additive C++17 layer in `include/ue_integration/` defines an owned
RGBA32F framebuffer, bounded non-owning tile views, typed scene buffers,
renderer execution capabilities, and full-reference frame metrics. The CLI's
procedural gradient generator now runs through the tile-parallel adapter and
the same framebuffer contract before handing pixels to the existing video
writers. Backend-native renderers may keep their own storage and algorithms;
conversion belongs at adapter boundaries.

Execution capabilities are explicit: Serial, InternalParallel, TileParallel,
or Unsupported. TileParallel is a renderer promise that concurrent calls on
the same instance are safe for immutable scene data and disjoint output views.
The contract's Gaussian-window SSIM is not VMAF; inputs must already be in the
same declared comparison domain. See
[UNIFIED_RENDER_CONTRACT.md](docs/UNIFIED_RENDER_CONTRACT.md) for lifetime,
threading, metric, and validation boundaries.

## Optional engine-cinema backend

A header-only C++20 consumer adapter connects the external
[engine-cinema](https://github.com/ljrseals-dev/engine-cinema) nine-stage CPU
pipeline to the unified RGBA32F framebuffer. It calls the actual
`engine::cinema::render` API, preserves its linear float RGB samples without
inventing primaries or a gamut transform, and advertises serial execution.
Its exact-pixel test compares every adapter RGB float against the native
backend result and checks alpha, partial-frame rejection, and failure
non-publication. Enable it with
`UE_ENABLE_ENGINE_CINEMA_ADAPTER=ON` and
`UE_ENGINE_CINEMA_SOURCE_DIR=/path/to/engine-cinema`. Because the dependency
repository is private, its CI matrix requires repository variable
`ENGINE_CINEMA_READ_ENABLED=true` and secret `ENGINE_CINEMA_READ_TOKEN`.
See [ENGINE_CINEMA_ADAPTER.md](docs/ENGINE_CINEMA_ADAPTER.md).

## Optional Unrealistic Engine backend

An opt-in adapter connects the external
[Unrealistic Engine](https://github.com/ljrseals-dev/Unrealistic-Engine)
`eng::World` / `eng::View` CPU Canvas path to the unified framebuffer. It
uses the backend's real simulation step and `World::Draw`, converts its
8-bit RGB output to normalized float RGBA, and explicitly remains serial.
This is display-referred RGB, not linear HDR. The adapter does not vendor or
modify the engine. The default build has no external dependency; see
[UNREALISTIC_ENGINE_ADAPTER.md](docs/UNREALISTIC_ENGINE_ADAPTER.md) for the
opt-in build and smoke-test command.

## Optional procedural-anim backend

An opt-in C++17 adapter connects the independent
[procedural-anim](https://github.com/ljrseals-dev/procedural-anim) runtime to
the unified RGBA32F framebuffer. It advances the real `eng::World`, invokes
the native `World::Draw` software Canvas, and copies its display-referred
RGB8 pixels into normalized float RGB with opaque alpha. It declares serial
execution because simulation and drawing share mutable world state.

This backend is an animation/runtime source plus a 2D software renderer; it
does not expose raw mesh vertex/normal buffers or a 3D rasterizer. The adapter
therefore does not claim geometry export, 3D rendering, or linear HDR. Its
optional build is mutually exclusive with the Unrealistic-Engine adapter
because both projects currently export the same `eng` namespace and
`eng/eng.hpp` include path. Enable it with
`UE_ENABLE_PROCEDURAL_ANIM_ADAPTER=ON` and
`UE_PROCEDURAL_ANIM_INCLUDE_DIR=/path/to/procedural-anim/include`.
See [PROCEDURAL_ANIM_ADAPTER.md](docs/PROCEDURAL_ANIM_ADAPTER.md) for the
integration boundary and exact-pixel test.

## Optional ParallaxForge backend

The C++23 adapter bridges ParallaxForge's actual CPU renderers into the
unified RGBA32F framebuffer: layered 2D/2.5D via `pf::Renderer::render`
and perspective 3D via `pf::Renderer::render_3d_demo`. Both preserve the
native RGB8 pixels as normalized float RGB with opaque alpha. The adapter
declares serial execution and rejects partial-frame targets; it does not
pretend the full-frame backend exposes a tile API or linear HDR output.
ParallaxForge remains an external build dependency and is not modified.
The default project remains C++17; enable the optional C++23 test with
`UE_ENABLE_PARALLAXFORGE_ADAPTER=ON` and
`UE_PARALLAXFORGE_SOURCE_DIR=/path/to/Parallaxforge`. See
[PARALLAXFORGE_ADAPTER.md](docs/PARALLAXFORGE_ADAPTER.md) for the exact-pixel
test and integration boundaries.

## Optional ParallaxForge-V2 backend

A separate C++23 adapter connects ParallaxForge-V2's seven-plane 2D renderer
and ray-marched 3D renderer to the unified framebuffer. V2 internally
parallelizes rows with `std::jthread`, so the adapter advertises
`InternalParallel` and calls each full-frame renderer once. It preserves
the backend's final sRGB RGB8 values as normalized float channels with
opaque alpha and rejects partial-frame targets. The V2 integration has its
own isolated build because V1 and V2 export the same `pf` namespace,
include paths, and CMake target name; CMake prevents enabling both at once.
The default C++17 build remains dependency-free. Enable the optional adapter
with `UE_ENABLE_PARALLAXFORGE_V2_ADAPTER=ON` and
`UE_PARALLAXFORGE_V2_SOURCE_DIR=/path/to/ParallaxForge-V2`. See
[PARALLAXFORGE_V2_ADAPTER.md](docs/PARALLAXFORGE_V2_ADAPTER.md) for build
instructions and exact-pixel validation boundaries.

## Scene-linear grading and 3D LUTs

The C++17 color pipeline provides non-destructive scene-linear grading, deterministic timeline interpolation, synthetic creative looks, and a strict standard-library parser for 3D `.cube` LUTs. The CLI supports `--look neutral|warm-fade|cool-dusk`, `--animate-look`, and `--lut <file.cube>`. LUT input/output color spaces are never guessed; the LUT must match the framebuffer's declared working domain. See [COLOR_GRADING.md](docs/COLOR_GRADING.md) for the supported format subset, pipeline placement, and validation contract.
## Animation sample: meteor shower over a neon city

A second deterministic CPU-rendered sample is available with
`--scene meteor-city`. It combines animated meteor streaks, procedural
stars, a layered neon skyline, analytic atmospheric haze, and wet-roof
reflections. Pair it with `--animate-look` for a warm-to-cool grade transition:

```sh
./build/ue_video_maker --scene meteor-city --animate-look \
  --res 1080p --fps 24 --duration 6 --backend png \
  --out frames/meteor_city_%06d.png
```

This is an explicitly stylized 2D procedural renderer, not a physically based
3D volumetric simulation. Its determinism and full-frame/tiled equivalence are
covered by `meteor_shower_city_contract`. See
[METEOR_SHOWER_CITY_SAMPLE.md](docs/METEOR_SHOWER_CITY_SAMPLE.md).

## Mathematical video-quality evaluation

The `im/quality.hpp` header provides dependency-free, full-reference frame metrics for interleaved float samples:

- MSE across all supplied channels.
- PSNR in dB with configurable peak value; identical frames correctly return positive infinity.
- SSIM-style local comparison using deterministic non-overlapping uniform blocks.
- Strict dimension/channel checks and rejection of NaN/Inf samples.

**Metric qualification:** this SSIM implementation is a documented block-window variant, not the standard Gaussian-window SSIM used by benchmark suites. For publication-grade comparisons, validate against a trusted implementation and use VMAF (typically through FFmpeg) as an additional perceptual metric. Metrics require reference and distorted frames aligned in dimensions, color space, transfer function, range, and frame index.

Example:

```cpp
#include "im/quality.hpp"

im::ImageView ref{reference_rgba.data(), width, height, 4};
im::ImageView rec{encoded_rgba.data(), width, height, 4};
const auto q = im::evaluate_quality(ref, rec, 1.0, 8);
```

## Rate-distortion search

`eng/rate_distortion.hpp` supplies:

- A bounded Cartesian grid over CRF, encoder preset, resolution, and pixel format.
- Deterministic candidate enumeration with a hard candidate-count limit.
- A measured objective: `(1 - SSIM) + lambda * (bitrate_kbps / bitrate_scale_kbps)`.
- Optional bitrate and minimum-SSIM constraints.
- Selection only from measured candidate records; it never fabricates quality or bitrate estimates.

The `evaluate_encoding_grid` runner calls a caller-supplied measurement adapter
once for every candidate, validates that returned evidence belongs to that
candidate, and selects the best feasible result. The adapter is where a real
encoder/decoder and aligned frame-metric pipeline must run; exceptions abort
the search rather than silently dropping failed candidates. The runner does
not itself launch FFmpeg, decode frames, or connect to Brute Genius. No
benchmark is claimed until an adapter has measured real footage. The
optimizer's lambda and bitrate scale must be calibrated for the target
workload.

## Video Maker: HD to 2045+

### Immediate (2025-2026) formats

| Format | Use when | Notes |
|--------|----------|-------|
| PNG 8-bit | Quick previews, web | sRGB encoded, gAMA/cHRM chunks |
| PNG 16-bit | Intermediate archives, linear | Prefer over 8-bit for grading |
| OpenEXR half | VFX / ACES masters | ZIP/PIZ, chromaticities, AOVs (optional) |
| Raw RGBA/YUV | Debug, zero-dep | Simple dump |
| FFmpeg pipe | Final delivery (H.264/AV1/…) | Subprocess, no link-time dep |

### Next-gen (2045 horizon)

| Format | Guard | Notes |
|--------|-------|-------|
| JPEG XL | `HAVE_JXL` | Lossless + lossy, >8-bit, HDR |
| AVIF | (future) | Via libavif |
| AV1 / VVC | FFmpeg or native | HDR10+ / Dolby Vision metadata path |
| ACEScg / ACES2065-1 EXR | `HAVE_OPENEXR` | Master deliverables |
| Light-field sidecar | planned | depth + normals + motion vectors |

### Format decision matrix

```
Need interactive grading / VFX?     → OpenEXR (ACEScg linear)
Need archival lossless stills?      → JPEG XL lossless or 16-bit PNG
Need web / quick review?            → 8-bit PNG or AVIF
Need final theatrical / HDR stream? → AV1 / VVC with PQ + mastering metadata
Need zero dependencies?             → PNG sequence or raw dump
```

### Colour workflow

```
Scene-linear float RGBA  (ACEScg or Rec.2020)
        │
        ▼
┌───────────────────┐
│  Optional bloom   │  (resolution-aware mip chain)
│  Exposure / grade │
└───────────────────┘
        │
        ▼
  Display transform
  (sRGB / PQ / HLG / gamma)
        │
        ▼
  Encoder + colour sidecar JSON
```

Primaries, transfer, MaxCLL/MaxFALL and mastering luminance are written to a JSON sidecar for every sequence.

## CLI

```bash
./ue_video_maker \
  --out master_%06d.png \
  --res 4k \
  --fps 24 \
  --duration 5 \
  --backend png16 \
  --exr-half
```

Unknown options fail loudly (matching Unrealistic Engine philosophy).

## Resolution manager

Presets: `HD720`, `HD1080`, `DCI2K`, `UHD4K`, `DCI4K`, `UHD8K`, `Future16K`.  
Tile-based rendering helper for 8K+ on CPU. SSAA 2×/4× with box downsample. Bloom mip count is resolution-aware.

## Tests

- Linear ↔ ACEScg matrix round-trip < 1e-4
- sRGB / PQ transfer round-trip
- PNG 8-bit & 16-bit write smoke tests
- Deterministic timeline (same scene → identical frame count & PTS)
- PSNR identity, MSE, block-SSIM response, mismatched-frame rejection, and NaN rejection
- Cartesian grid cardinality/limit and rate-distortion constraint selection

## Dependencies

| Feature | Requirement |
|---------|-------------|
| Core + PNG + timeline + quality metrics + search grid | C++17 stdlib only |
| OpenEXR | `-DHAVE_OPENEXR=ON` + OpenEXR 3.x |
| JPEG XL | `-DHAVE_JXL=ON` + libjxl |
| FFmpeg backend | `ffmpeg` binary in `PATH` |

## License

MIT (same as Unrealistic Engine / procedural-anim).

## Credits

- Base engine & ACES matrices: [ljrseals-dev/Unrealistic-Engine](https://github.com/ljrseals-dev/Unrealistic-Engine)
- AMPAS aces-dev transforms
- Narkowicz filmic approximation

## FFmpeg measured optimization adapter

`include/eng/ffmpeg_evaluator.hpp` provides `FfmpegRateDistortionMeasurer`
for use as the callback to `evaluate_encoding_grid`. It invokes FFmpeg with
an argv vector (no shell interpolation), encodes each candidate, decodes the
source and result to RGB24 at matching dimensions, rejects empty, truncated,
or frame-count-mismatched streams, and computes per-frame MSE, PSNR, and the
documented block-window SSIM.

This adapter currently strips audio, uses configured duration for bitrate,
requires FFmpeg and a writable temporary directory, and supports POSIX
process launching only. Frame order and count are checked, but exact
timestamp-level VFR alignment is not yet implemented. VMAF is not included.
The adapter has not been benchmarked on real footage; no performance or
quality gain is claimed.

## Text-to-video parameter search

A separate budget-gated Python workflow for Motif-Video 2B inference-parameter
search, Brute Genius-compatible Cartesian enumeration, and external DOVER
no-reference quality scoring is documented in [T2V_SEARCH.md](T2V_SEARCH.md).
It does not retrain model weights or change the C++ renderer. GPU/model/VQA
integration has not yet been run; see the validation boundaries in that guide.
An optional, separate LTX-2 19B two-stage audio/video verification runner is
also documented there; its model weights use the LTX-2 Community License,
not this repository's MIT license.
