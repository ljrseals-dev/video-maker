# Procedural data-video export

Author: Lewis James Seals Jr. (@ljrseals-dev)

This is an **additional** path. It does not modify the visible-frame renderer,
root CMake project, CLI, Timeline, or browser frontend.

## Layout and contract

Each grayscale frame is 320×64 pixels, divided into five 64×64 panels:

| Panel | Data |
|---|---|
| 0 | X position |
| 1 | Y position |
| 2 | Z position |
| 3 | Octahedral normal X |
| 4 | Octahedral normal Y |

Samples are quantized into luma values 16–235. A frame supports 1–4096 vertices.
The frame object carries its vertex count and per-frame position bounds. The
writer stores those bounds in `data_video.json`; no header bytes overwrite
pixel data. The sidecar is required for reconstruction.

The octahedral mapping expects finite, non-zero normals and normalizes them.
Invalid values, empty buffers, and vertex overflow fail explicitly.

## Build and run

From the repository root:

    cmake -S data-video -B build-data-video -DCMAKE_BUILD_TYPE=Release
    cmake --build build-data-video
    ctest --test-dir build-data-video --output-on-failure
    ./build-data-video/ue_data_video_demo 30

The demo uses a synthetic curtain-like vertex source to exercise the packer.
It is not connected to a mesh/vertex generator: the current engine example
produces RGBA image frames, not XYZ/normal buffers. Replace the demo's
`sample()` function only when a real generator exposes a compatible vertex
buffer and stable vertex ordering.

## Video encoding is a separate, lossy stage

PGM frames are the canonical output of this module. H.264 CRF 6 is **not**
lossless and does not guarantee that decoded luma values equal the packed
bytes. TV/legal-range handling and browser decoder color conversion can also
change samples. Always decode an encoded test clip and measure per-pixel error
before using it as a reconstruction source.

For an exact x264 experiment, try lossless mode with 4:4:4 and full-range
signaling (then verify the actual decoder output on each target platform):

    ffmpeg -framerate 30 -i data_video_frames/frame_%06d.pgm \
      -c:v libx264 -qp 0 -preset veryslow -pix_fmt yuv444p \
      -color_range pc -x264-params "keyint=30:min-keyint=30:scenecut=0" \
      data_video_lossless.mp4

For a smaller lossy transport experiment, CRF 6 may be evaluated, but must be
treated as approximate data compression, not a reliable exact container:

    ffmpeg -framerate 30 -i data_video_frames/frame_%06d.pgm \
      -c:v libx264 -crf 6 -preset veryslow -tune psnr \
      -pix_fmt yuv420p -color_range pc \
      -x264-params "keyint=30:min-keyint=30:scenecut=0" \
      data_video_lossy.mp4

The encoder command is not invoked by the C++ library. The current reader reads
PGM planes; an MP4 demux/decode adapter and shader-side decoder are future work.

## Limits

- 4096 vertices per frame; no tiling or multi-frame spill is implemented.
- Bounds are per frame, so the sidecar must be kept with the video and indexed
  by frame number.
- 8-bit quantization has finite position/normal precision even before encoding.
- No audio, WebCodecs data-video path, GPU shader decoder, or VMAF integration.
- No performance, file-size, or reconstruction-accuracy claim is made for
  H.264 until a decoded round-trip benchmark is run.
