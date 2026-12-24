# WO-MEDIA-01 — FFmpeg Optional LGPL Media Profile

**Target:** video-maker  
**Upstream:** https://github.com/FFmpeg/FFmpeg  
**Disposition:** optional external executable/library profile; no mandatory runtime dependency.

## Audit findings

- video-maker's README describes a C++17 standard-library CPU path and optional OpenEXR/JPEG XL/FFmpeg behind compile-time guards.
- The project already has a framebuffer contract and separate optional engine/backend adapters. FFmpeg should follow the same isolated adapter principle.
- The repository LICENSE is MIT; it does not override FFmpeg's LGPL/GPL obligations.
- FFmpeg's own license page says most code is LGPL-2.1-or-later; optional GPL components change the combined FFmpeg build to GPL when enabled.

## Work

- Select a specific FFmpeg release/commit and produce a configure/build manifest.
- Build a strict LGPL-only profile; explicitly disable GPL and nonfree components and capture full configure output.
- Inventory enabled codecs, protocols, filters, libraries, external libraries and patents/redistribution obligations.
- Provide an optional subprocess or adapter path with explicit executable path; no shell interpolation, no implicit network protocols, bounded timeout/output and controlled filesystem paths.
- Add offline fixtures for image sequences, PCM audio, supported container encode/decode and malformed media.
- Verify deterministic frame count, timestamps, pixel format, color metadata and audio sample count.
- Keep PNG writer/default CPU output working with FFmpeg absent.
- Produce an SBOM and license report for the exact FFmpeg binary and libraries.

## Acceptance

- [ ] Pinned release/commit and SHA-256 for source and binary.
- [ ] LGPL-only configure flags verified; GPL/nonfree options demonstrably absent.
- [ ] License/codec/patent review documented for each enabled feature.
- [ ] Offline-only tests pass with network disabled.
- [ ] No FFmpeg installed: default C++17 build and tests still pass.
- [ ] Enabled FFmpeg profile passes media fixture and metadata tests.
- [ ] SBOM, notices, build logs, tests and CI run IDs retained.

## Sources

- FFmpeg license details: https://github.com/FFmpeg/FFmpeg/blob/master/LICENSE.md
- FFmpeg legal compliance guidance: https://ffmpeg.org/legal.html
- FFmpeg media libraries and offline docs: https://github.com/FFmpeg/FFmpeg

**Not run:** no FFmpeg binary was built, configured or tested in the catalog audit.
