# Video Maker Browser Frontend

Author: Lewis James Seals Jr. (@ljrseals-dev)

## Scope

This is additive. Native C++17 headers, native CMakeLists.txt, example source
and CLI are unchanged. The bridge includes examples/video_maker.cpp with its
main symbol renamed, then calls the real generate_test_frame function. No
fictional World or SceneLoader API and no duplicated procedural generator.

The bridge converts linear float RGB to sRGB RGBA8 for preview and WebCodecs.

## Build

Install Emscripten SDK and Node.js, then run:

    emcmake cmake -S emscripten -B emscripten/build -DCMAKE_BUILD_TYPE=Release
    cmake --build emscripten/build
    cd web
    npm install
    npm run dev

Open the local URL printed by Vite. The build copies generated JS and WASM
artifacts into web/public. Production: npm run build and npm run preview.
Serve over HTTP(S); file URLs are unsupported.

## Runtime

- ES module worker imports the modularized Emscripten ES module.
- Worker copies each frame once from WASM memory, transfers that copy, then
  waits for acknowledgement. At most one frame is in flight.
- Main thread caps encodeQueueSize at two and waits for the dequeue event.
- Timestamps are round(frame_index * 1000000 / fps), never wall-clock time.
- VP9 encoder and decoder support are checked before rendering. Unsupported
  APIs/configurations fail explicitly. No canvas.captureStream fallback.
- WebCodecs chunks are muxed into WebM using webm-muxer.
- Encoded frames are decoded and matched by timestamp to source frames.
  Candidate JSON contains aggregate RGB PSNR, block-window SSIM, output size
  and elapsed time.

PSNR is derived from aggregate RGB8 MSE. SSIM uses non-overlapping uniform
luminance blocks, not canonical Gaussian-window SSIM. Comparisons require
matching dimensions, timestamps, color space and range. Browser decoder color
conversion can vary; validate against a trusted reference for scientific use.

## Brute Genius

web/scripts/parameter-grid.mjs exports a bounded exhaustive Cartesian grid.
It does not connect to Brute Genius or execute custom evaluators. External
orchestration must submit permitted combinations, measure every candidate
through this frontend or a native evaluator, attach measured PSNR/SSIM/size,
and rank the results. Estimate costs and enforce a maximum spend before any
paid exhaustive run.

## Native/browser comparison

Export browser candidate JSON and prepare a native record with
metrics.psnr_db, metrics.ssim_block_window, elapsed_ms and output_bytes.
Run:

    node scripts/compare-benchmarks.mjs native.json browser.json

Meaningful comparison requires same source frames, dimensions, color transform,
frame count, codec settings and controlled hardware/software. Ratios are
reported; no speedup is asserted.

## Limitations

- This bridges the procedural example generator, not a complete scene renderer
  or scene parser.
- Audio is not included.
- VP9 WebCodecs support depends on browser/platform.
- Inputs are limited to 16 megapixels and 300 seconds; practical memory limits
  may be lower.
- Serialized frame handoff favors bounded memory over peak throughput.
- CPU utilization and peak resident memory are not portably available from
  browser APIs. No VMAF, audio metric, speedup or resource reduction is claimed.
- Browser compilation, runtime, equivalence benchmarks and Brute Genius
  execution remain unverified until actually run.

## Documentation path

No root docs directory existed in the repository tree. To honor the restriction
that new directories are limited to emscripten/ and web/, this file is at
web/BROWSER_FRONTEND.md rather than creating docs/ as a third new directory.
