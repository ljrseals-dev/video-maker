# Engine Cinema Adapter

Author: Lewis James Seals Jr. (@ljrseals-dev)  
License: MIT (adapter); engine-cinema retains its own MIT license.

## Actual API and scope

`ue::integration::EngineCinemaRenderer` is a header-only C++20 bridge to
`ljrseals-dev/engine-cinema`. It borrows immutable
`engine::cinema::Scene`, `Camera`, and `CinemaParams` objects and calls the
real `engine::cinema::render(scene, camera, params, width, height, result,
&error)` entry point. It copies the backend's final `Frame` RGB float
samples to the unified RGBA32F framebuffer and sets alpha to 1.0.

The backend target is `Engine::Cinema` (an alias of the static
`engine-cinema` target). The external workspace also supplies the
`engine_cinema_scene` sample consumer. There is no `Adapter::Render(uint8_t*,
..., steps)` API and no negative-step argument; frame variation is controlled
by `CinemaParams::frame_index`.

The adapter reports `Serial`: the backend exposes a full-frame render call
and no tile-render contract. It rejects partial-frame views and validates
all returned RGB samples before writing destination pixels.

## Color metadata

The backend documents linear float RGB but does not declare RGB primaries in
its public frame type. The adapter performs no transfer-function or gamut
conversion. Do not label its output ACEScg, Rec.709, or another named gamut.
When constructing the unified framebuffer, set primaries to
`im::ColorPrimaries::Unknown`, transfer to `im::TransferFunction::Linear`,
and matrix coefficients to `im::MatrixCoefficients::Identity`; do not rely
on the framebuffer's default ACEScg metadata.

## Consumer build and tests

The default video-maker C++17 build remains dependency-free. The optional
consumer build requires a local checkout of the external repository:

```sh
cmake -S . -B build-engine-cinema \
  -DUE_BUILD_TESTS=ON \
  -DUE_ENABLE_ENGINE_CINEMA_ADAPTER=ON \
  -DUE_ENGINE_CINEMA_SOURCE_DIR=/path/to/engine-cinema
cmake --build build-engine-cinema --target test_engine_cinema_adapter engine_cinema_scene --parallel
ctest --test-dir build-engine-cinema -R '^engine_cinema_adapter$' --output-on-failure
./build-engine-cinema/external-engine-cinema/samples/engine_cinema_scene build-engine-cinema/cinema-output
```

The adapter test is a real consuming executable. It renders a non-empty
procedural sky scene through the backend's direct reference entry point and
through the adapter, then compares every RGB float exactly and checks opaque
alpha. It also verifies serial capability, partial-frame rejection without
destination mutation, and rejection of an invalid native scene without
publishing a partial frame. Exact comparison is appropriate because the
adapter copies the backend's float samples without arithmetic.

Negative-step rejection is not applicable: this backend API accepts no step
count. The test does not invent one.

## CI access to the private dependency

The `engine-cinema` repository is private. The dedicated CI matrix is
therefore gated by repository variable
`ENGINE_CINEMA_READ_ENABLED=true` and requires a read-only repository secret
named `ENGINE_CINEMA_READ_TOKEN`. It runs both a strict-warning Debug
consumer and an ASan+UBSan consumer. If the variable is not enabled, that
matrix is skipped and the consuming build remains UNVERIFIED; a green
unrelated default workflow is not evidence for this adapter.

## Validation boundaries

Pixel equivalence here means adapter-copy equivalence to the same backend's
native final frame, not independent validation of the nine-stage algorithm.
The existing backend tests and sample are separate evidence. No GPU execution,
HDR primaries correctness, cross-platform determinism, performance result,
or speedup is claimed. The external engine-cinema repository is not modified
or vendored by this adapter.
