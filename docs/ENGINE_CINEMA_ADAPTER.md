# Engine Cinema Adapter

Author: Lewis James Seals Jr. (@ljrseals-dev)  
License: MIT (adapter); engine-cinema retains its own repository license.

## Scope

`ue_integration/adapters/engine_cinema_renderer.hpp` is an optional, non-owning
bridge to the external `ljrseals-dev/engine-cinema` CPU reference pipeline.
It invokes the backend's real `engine::cinema::render` function, copies its
final RGB float frame into the unified RGBA32F framebuffer, and sets alpha to
1.0. The backend's scene, camera, and parameter objects must outlive the
adapter and remain immutable during rendering.

The adapter reports `Serial`: engine-cinema currently runs its ordered
nine-stage pipeline as a full-frame call. It rejects tile views and does not
claim that the backend is tile-parallel or internally parallel.

## Build integration

The header requires C++20 and the external engine-cinema CMake target
`Engine::Cinema`. Configure the engine-cinema workspace separately, or add
that workspace to a consuming superbuild, then link the consumer against
`Engine::Cinema` and include the video-maker `include/` directory. The
default video-maker C++17 build does not include this optional header and
does not acquire an engine-cinema dependency.

## Color and validation boundary

The adapter copies RGB samples without transfer-function or primaries
conversion. The engine-cinema source documents linear float RGB, but does not
declare RGB primaries in its public frame type. Consumers must preserve that
uncertainty in downstream color metadata and must not label the result ACEScg,
Rec.709, or another specific gamut without an independently established
mapping. The adapter checks dimensions and rejects non-finite output before
writing the destination.

This is an integration boundary, not a performance claim. No engine-cinema
adapter build, pixel comparison, or benchmark is claimed until a consuming
C++20 superbuild supplies the external dependency and runs those checks.
