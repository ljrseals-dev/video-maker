# Meteor Shower Over Neon City — animation sample

Author: Lewis James Seals Jr. (@ljrseals-dev)  
License: MIT (see repository LICENSE)

## Render

```sh
cmake -S . -B build -DUE_BUILD_TESTS=ON
cmake --build build --target ue_video_maker
./build/ue_video_maker \
  --scene meteor-city \
  --animate-look \
  --res 1080p --fps 24 --duration 6 \
  --backend png \
  --out frames/meteor_city_%06d.png
```

To encode the generated sequence with the existing FFmpeg writer, use
`--backend ffmpeg --out meteor_city.mp4` on a build/runtime with FFmpeg
available on PATH. PNG sequence output is the dependency-light preview path.

## What the sample contains

- Six staggered, deterministic meteor trajectories with glowing heads and
  tapered streaks.
- Static procedural stars with deterministic time-based twinkle.
- Three skyline depth layers with lit windows.
- A cool night-sky gradient and a warm atmospheric horizon.
- Analytic haze and a stylized wet-rooftop reflection band.
- The existing animated warm-fade-to-cool-dusk grading pipeline.

This is a procedural 2D CPU animation sample. Its horizon haze is an analytic
screen-space approximation, not physically based volumetric ray marching.
The skyline is stylized geometry represented by deterministic screen-space
shapes; it is not a 3D city asset or a photorealistic scene.

## Determinism and verification

The renderer derives every pixel from normalized pixel coordinates and the
explicit frame timestamp. It does not use wall-clock time, random-device
entropy, network resources, or external assets. The renderer advertises
TileParallel and writes only within its supplied framebuffer view.

`meteor_shower_city_contract` verifies repeatability at identical timestamps,
visible frame changes at different timestamps, finite output, opaque alpha,
and agreement between full-frame and tiled execution.

Run the complete suite with:

```sh
ctest --test-dir build --output-on-failure
```
