# GLB Asset Ingestion Boundary

Author: Lewis James Seals Jr. (@ljrseals-dev)  
License: MIT

## Current implementation

`ue_integration/assets/glb_container.hpp` provides a C++17, dependency-free
GLB 2.0 container inspector. It checks the magic, version, declared file size,
chunk-header and payload bounds, four-byte chunk alignment, JSON-first ordering,
and duplicate JSON/BIN chunks. It exposes non-owning views of the JSON and
optional BIN payloads; it does not copy the file or allocate while inspecting.

The caller owns the input byte vector. The vector must remain alive and
unmodified while either returned view is used.

## Deliberate limits

This is the container-validation stage, not a complete glTF importer. It does
not parse JSON, resolve external buffer/image URIs, decode accessors, validate
mesh topology, construct nodes or skins, sample animation channels, or render
a GLB. Unknown chunk types are skipped after their bounds are checked.
Malformed input fails with a typed error; no partial document is published.

## Next integration stages

1. Add a strict JSON parser or an explicitly selected, license-reviewed
   dependency and validate the glTF 2.0 schema subset used by the renderer.
2. Decode buffer views and accessors with overflow-safe offset/stride checks.
3. Import node transforms, meshes, skins, and animation samplers/channels into
   owned typed scene data.
4. Sample animation by integer frame index against the existing deterministic
   timeline; do not use wall-clock time.
5. Add a deterministic resource cache with explicit ownership, stable handles,
   bounded memory policy, and failure-safe publication.
6. Add SVG geometry through a separate adapter; keep svgpp2 DOM ownership and
   parser diagnostics behind that boundary.

The external `patch-gg/anymove` pipeline remains an upstream motion-capture
producer. Its GLB files can be consumed by a future importer, but its Python,
Blender, CUDA, model-training, and API-key workflow is not embedded here.

## Validation

The `glb_container_contract` CTest checks valid JSON-only and JSON+BIN
containers, bad magic/version/declared length, undersized input, and truncated
chunk payload/header paths. Build and test status must be read from the
corresponding CI run; creating this test does not itself prove it compiles.
