# Underwater Caustics — animation sample

Author: Lewis James Seals Jr. (@ljrseals-dev)  
License: MIT (see repository LICENSE)

## Render

```sh
cmake -S . -B build -DUE_BUILD_TESTS=ON
cmake --build build --target ue_video_maker
./build/ue_video_maker \
  --scene underwater \
  --animate-look \
  --res 1080p --fps 24 --duration 6 \
  --backend png \
  --out frames/underwater_%06d.png
```

For a direct compiler path, use the project's documented C++17 compile
command with `examples/video_maker.cpp`; the sample adds no third-party
runtime assets or network dependencies.

## Visual elements

- Animated interference-style caustic networks across the water column.
- Five soft surface light shafts that drift and modulate over time.
- Deterministic suspended plankton particles with gentle apparent drift.
- Blue-green depth attenuation and distance haze.
- A sandy seabed and restrained coral-like silhouettes.
- Existing animated color grading and optional validated 3D LUT processing.

This is a stylized 2D CPU renderer. The light shafts and water caustics are
analytic screen-space approximations; they are not physically based fluid
simulation, ray-traced caustics, or true 3D volumetric light transport.

## Determinism and tests

The renderer uses the explicit frame timestamp and pixel coordinates only.
It does not use wall-clock time, random-device entropy, external assets, or
network access. It advertises TileParallel and writes only within its target
framebuffer view.

The `underwater_caustics_contract` test checks same-time determinism,
time-varying output, finite samples, opaque alpha, caustic intensity variation,
and full-frame versus tiled output equivalence.

Run all tests with:

```sh
ctest --test-dir build --output-on-failure
```
