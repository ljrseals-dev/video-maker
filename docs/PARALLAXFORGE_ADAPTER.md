# ParallaxForge CPU Renderer Adapter

Author: Lewis James Seals Jr. (@ljrseals-dev)  
Adapter license: MIT. The external ParallaxForge repository retains its own MIT license and is not modified by this integration.

## Connected render paths

`ue_integration/adapters/parallaxforge_renderer.hpp` adapts the actual public
ParallaxForge C++23 APIs:

- Layered 2D / 2.5D: `pf::Renderer::render(scene, camera, time)`.
- Perspective 3D: `pf::Renderer::render_3d_demo(image, scene, camera, time)`.

The adapter owns copies of `pf::Scene` and `pf::Camera`, requires the scene
dimensions to match the target, and writes the backend's RGB8 image into the
unified RGBA32F framebuffer. RGB bytes are normalized to [0,1] without
changing their numeric values; alpha is set to 1. The destination should be
created with `im::ColorMetadata::sRGB()`.

This is an 8-bit display-RGB path, not linear HDR. The adapter does not invent
a gamut conversion, apply a second transfer transform, or claim precision
beyond the source's RGB8 buffer. ParallaxForge exposes complete-frame render
functions rather than a tile API, so the adapter declares `Serial` and
rejects partial-frame targets.

## Optional build and exact-pixel smoke test

The default video-maker build remains C++17 and does not require ParallaxForge.
The opt-in build requires a C++23-capable compiler, CMake 3.20+, and a checkout
of `ljrseals-dev/Parallaxforge`:

```sh
cmake -S . -B build-parallaxforge \
  -DUE_BUILD_TESTS=ON \
  -DUE_ENABLE_PARALLAXFORGE_ADAPTER=ON \
  -DUE_PARALLAXFORGE_SOURCE_DIR=/path/to/Parallaxforge
cmake --build build-parallaxforge --target test_parallaxforge_adapter --parallel 2
ctest --test-dir build-parallaxforge -R parallaxforge_adapter --output-on-failure
```

The smoke test renders both modes with the native backend and compares every
RGB channel against the adapter output, including opaque alpha. It also checks
that a partial-frame target is rejected. This validates byte-preserving
integration, not artistic quality, animation continuity, or performance.

## Validation boundary

The adapter's exact-pixel test is intended to run in the dedicated GitHub
Actions job. No benchmark or speedup is claimed. The external ParallaxForge
source tree is checked out as a build dependency; it is not copied into this
repository or changed by the adapter.
