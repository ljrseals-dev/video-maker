# Unrealistic Engine Adapter

Author: Lewis James Seals Jr. (@ljrseals-dev)  
Adapter license: MIT. The external backend remains under its own MIT license.

## What is connected

`ue_integration/adapters/unrealistic_engine_renderer.hpp` bridges the native
`eng::World` + `eng::View` software renderer to the unified RGBA32F target.
It advances the simulation by the configured number of fixed steps, calls the
backend's real `World::Draw` into its RGB8 `Canvas`, then normalizes the
quantized RGB bytes to float [0,1] and writes opaque alpha.

This is a display-referred 8-bit RGB path, not a linear HDR renderer. No
additional tonemapping, transfer conversion, or gamut conversion is applied.
The adapter is deliberately `Serial`: stepping a shared `World` and drawing
its mutable component state concurrently would be unsafe. Only full-frame
targets are accepted.

The adapter borrows the `World` and view vector. Both must outlive it and
must not be mutated externally while rendering. The view vector must remain
stable. A non-negative simulation-step count is required.

## Optional build and smoke test

The default video-maker build remains C++17 and does not require the external
repository. To compile the opt-in adapter test, first check out
`ljrseals-dev/Unrealistic-Engine` and configure with its `include/` directory:

```sh
cmake -S . -B build-ue-adapter \
  -DUE_BUILD_TESTS=ON \
  -DUE_ENABLE_UNREALISTIC_ENGINE_ADAPTER=ON \
  -DUE_UNREALISTIC_ENGINE_INCLUDE_DIR=/path/to/Unrealistic-Engine/include
cmake --build build-ue-adapter --target test_unrealistic_engine_adapter
ctest --test-dir build-ue-adapter -R unrealistic_engine_adapter --output-on-failure
```

The smoke test renders an empty 8×8 world and checks the Canvas background
conversion and alpha channel. It is not a full scene-quality or animation
equivalence test.

## Validation status

The adapter source, optional CMake target, smoke test, and this documentation
are committed in the integration branch. The optional external-header build,
smoke test, full test suite, and benchmarks have **not been run** in this
change environment. No speedup claim is made.
