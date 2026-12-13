# ParallaxForge-V2 CPU Renderer Adapter

Author: Lewis James Seals Jr. (@ljrseals-dev)  
Adapter license: MIT. The external ParallaxForge-V2 repository retains its own license; this integration does not modify it.

## Connected native render paths

The optional adapter connects both public full-frame entry points:

- Layered seven-plane 2D: `pf::Renderer::render_demo_scene`.
- Ray-marched 3D: `pf::Renderer::render_3d_demo`.

The adapter owns copies of `pf::Scene` and `pf::Camera`, requires exact
scene/target dimension agreement, checks V2's documented 7680×4320 image
bounds, validates finite camera/time inputs and the 3D vertical field of
view, and checks RGB buffer arithmetic before rendering.

Both renderers finish with the backend's own linear-to-sRGB transform and
RGB8 quantization. The adapter copies those encoded RGB bytes to normalized
float channels and sets alpha to 1. Create the target with
`im::ColorMetadata::sRGB()`; the adapter does not apply a second transfer
function or claim linear HDR output.

## Execution model

Both V2 paths parallelize rows internally with `std::jthread`. The adapter
therefore declares `InternalParallel` and invokes the backend's complete-frame
function once. It rejects partial-frame views; it does not wrap V2's internal
parallelism in the video-maker tile scheduler.

## Build isolation

ParallaxForge and ParallaxForge-V2 both use namespace `pf`, the same
`parallaxforge/...` include paths, and the same CMake target name
`parallaxforge`. They must not be included or linked together in one
translation unit or build. The CMake options are mutually exclusive.

The default video-maker build remains C++17 and dependency-free. The optional
V2 build requires CMake 3.20+, a C++23 compiler, and a checkout of
`ljrseals-dev/ParallaxForge-V2`:

```sh
cmake -S . -B build-parallaxforge-v2 \
  -DUE_BUILD_TESTS=ON \
  -DUE_ENABLE_PARALLAXFORGE_V2_ADAPTER=ON \
  -DUE_PARALLAXFORGE_V2_SOURCE_DIR=/path/to/ParallaxForge-V2
cmake --build build-parallaxforge-v2 --target test_parallaxforge_v2_adapter --parallel 2
ctest --test-dir build-parallaxforge-v2 -R parallaxforge_v2_adapter --output-on-failure
```

The smoke test compares every RGB channel against each corresponding native
renderer and verifies opaque alpha and partial-frame rejection. It validates
the adapter boundary, not artistic quality, animation continuity, or
performance. No speedup claim is made.
