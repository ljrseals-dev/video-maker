# PR #17 ray-march verification harness

Author: Lewis James Seals Jr. (@ljrseals-dev)  
License: MIT. See the repository LICENSE.

This harness targets the merged ParallaxForge-V2 adapter from video-maker
PR #17. It does not modify the renderer backend, the adapter, or unrelated
adapters. The standalone CMake project consumes the existing PR #17 target
and adds a real linked ray-march consumer executable.

## Pinned inputs

- video-maker PR #17 head: b685192dc088d8034618d0840402502a1de8cd1d.
- video-maker verification baseline: e83ceee74b3747213b01cdb235c0729b026739f5.
- ParallaxForge-V2 backend: 861dcb598c269ecf04f2c4a692c5636351abd781.

The workflow pins the backend commit rather than tracking main. The runner
verifies the pin and verifies that PR #17's head is an ancestor of the
tested checkout.

## Four gates

1. Consumer build. Configures an isolated CMake consumer and builds both the
   existing test_parallaxforge_v2_adapter and a standalone
   pr17_raymarch_consumer. The scope guard rejects engine-cinema/cinema paths
   in the PR delta.
2. Pixel equivalence. Runs PR #17's native V2 exact-pixel adapter test. This
   proves adapter-copy equivalence only. The separate golden-scene gate remains
   BLOCKED until the backend exposes volumetric lighting and a screen-space
   fallback, checked-in per-scene golden references, and an executable golden-render/
comparison harness exist. Golden files
   are never generated or updated by this harness.
3. Sample link. Builds and executes a separate C++23 consumer that calls the
   RayMarched3D adapter mode. It checks finite, non-constant output and emits
   a deterministic checksum.
4. Sanitizers. Builds the adapter test and sample with ASan, UBSan, and GCC
   coverage with atomic profile counters (the renderer uses worker threads), then
   executes both. GCC branch coverage must show both outcomes of the fixed
   420-step ray-march loop condition. This proves the sample-count loop branch
   was exercised; it does not claim a runtime-configurable step count.

## Current capability boundary

The pinned backend has a ray-marched mountain/ruins scene, shadow marching,
and Beer-Lambert distance fog. The inspected renderer has a fixed i < 420
march limit. The source does not expose a dedicated volumetric-lighting
module, screen-space fallback, or configurable sample-count parameter.
Those missing capabilities are reported as BLOCKED; the harness does not
label fog as volumetric lighting or treat the existing adapter exact-pixel
test as an artistic golden-image test.

The required scenario names are recorded in scenarios.json:
flashlight-through-forest, screen-space-fallback, fully-occluded-light, and
light-intersects-camera-near-plane. Their expected images and per-scene
max/mean error limits must be supplied from an approved reference renderer
before Gate 2 can pass.

## Run locally

    git clone https://github.com/ljrseals-dev/video-maker.git
    git clone https://github.com/ljrseals-dev/ParallaxForge-V2.git
    git -C video-maker checkout b685192dc088d8034618d0840402502a1de8cd1d
    git -C ParallaxForge-V2 checkout 861dcb598c269ecf04f2c4a692c5636351abd781

    python3 video-maker/verification/volumetric-lighting/run.py \
      --source-root video-maker \
      --backend-source ParallaxForge-V2 \
      --target-commit b685192dc088d8034618d0840402502a1de8cd1d \
      --backend-commit 861dcb598c269ecf04f2c4a692c5636351abd781 \
      --base-ref origin/main

Exit codes: 0 means all gates PASS; 1 means execution/test failure; 2 means
one or more gates BLOCKED. The JSON summary and per-command logs are written
under the selected output directory. A BLOCKED result is not a pass and must
not be waived by an unrelated green workflow.
