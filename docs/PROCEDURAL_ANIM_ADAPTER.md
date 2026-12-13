# procedural-anim adapter

The optional adapter connects the external
[procedural-anim](https://github.com/ljrseals-dev/procedural-anim) C++17
runtime to video-maker's unified RGBA32F framebuffer.

## Actual integration boundary

The backend provides two related layers:

- `pa::`: procedural animation primitives (springs, IK, Verlet chains,
  seeded noise, cartoon timing, and boids).
- `eng::`: a fixed-timestep `World`, component lifecycle, 2D software
  `Canvas`, native drawing components, and a GIF encoder.

The adapter uses the real `eng::World::Step()` and `eng::World::Draw()`
entry points. It renders the native Canvas at the requested framebuffer size
and copies its 8-bit RGB pixels to normalized RGBA32F, with alpha set to one.
The exact-pixel test independently runs the same world and native Canvas
sequence and compares every RGB channel.

This is a display-referred 8-bit software-rendering path. The repository does
not currently expose raw mesh vertex/normal buffers, a 3D rasterizer, or a
linear-HDR framebuffer API. This adapter therefore does not claim geometry
export, 3D rendering, or scene-linear output. It does not modify or vendor the
external repository.

## Execution and ownership

The adapter advertises `Serial`: simulation and drawing share mutable
`World` state, and the native API does not provide a tile-render contract.
The world and view vector are borrowed; both must outlive the adapter and
remain stable while rendering. Each successful call advances exactly the
configured number of fixed simulation steps before drawing. A zero step count
is valid for rendering the current world state; negative counts are rejected.

Only a full-frame target is accepted. View rectangles and camera values are
validated before constructing the native Canvas. The backend's quantized
RGB values are preserved; no transfer-function or gamut conversion is
invented.

## Build

The default video-maker C++17 build remains dependency-free. Configure with:

```sh
cmake -S . -B build-procedural-anim \
  -DUE_BUILD_TESTS=ON \
  -DUE_ENABLE_PROCEDURAL_ANIM_ADAPTER=ON \
  -DUE_PROCEDURAL_ANIM_INCLUDE_DIR=/path/to/procedural-anim/include
cmake --build build-procedural-anim --target test_procedural_anim_adapter
ctest --test-dir build-procedural-anim -R procedural_anim_adapter --output-on-failure
```

The `procedural-anim` and `Unrealistic-Engine` adapters are mutually
exclusive in one build because both currently expose the same global
`eng` namespace and `eng/eng.hpp` include path. They are tested in separate
consumer builds.

## Validation limits

The integration test validates native simulation stepping, exact RGB pixel
equivalence, opaque alpha, serial capability, and rejection of partial-frame
and negative-step requests. It does not establish animation quality,
determinism across different platforms/compilers, geometry export, GIF
encoding quality, or performance. No speedup or benchmark claim is made.
