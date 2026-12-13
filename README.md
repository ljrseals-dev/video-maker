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
| `im/` | `color_metadata.hpp`, `resolution.hpp`, `png_writer.hpp`, `exr_writer.hpp`, `jxl_writer.hpp` | Colour science, resolution/tiles/SSAA, image codecs |
| `eng/` | `video_writer.hpp`, `timeline.hpp` | Abstract VideoWriter (PNG seq / raw / FFmpeg pipe), deterministic timeline |

All public colour math stays **linear scene-referred** until the final display transform.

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

## Dependencies

| Feature | Requirement |
|---------|-------------|
| Core + PNG + timeline | C++17 stdlib only |
| OpenEXR | `-DHAVE_OPENEXR=ON` + OpenEXR 3.x |
| JPEG XL | `-DHAVE_JXL=ON` + libjxl |
| FFmpeg backend | `ffmpeg` binary in `PATH` |

## License

MIT (same as Unrealistic Engine / procedural-anim).

## Credits

- Base engine & ACES matrices: [ljrseals-dev/Unrealistic-Engine](https://github.com/ljrseals-dev/Unrealistic-Engine)
- AMPAS aces-dev transforms
- Narkowicz filmic approximation
