# Aetherion production-manifest handoff

This contract is the first stable boundary between Aetherion Studio and
Unrealistic Video Maker. Aetherion remains responsible for producing images,
editable layers, and model provenance. Video Maker remains responsible for
timeline placement, rendering, encoding, and measured output quality.

## Version 1 fields

The C++ consumer contract is `include/ue_integration/production_manifest.hpp`.
It validates an already-parsed typed manifest; it deliberately does not add a
JSON parser or a third-party dependency to the C++17 renderer.

A JSON manifest exchanged between applications has this shape:

```json
{
  "schema_version": 1,
  "project_id": "campaign-001",
  "producer": "aetherion-studio",
  "producer_version": "0.3.0",
  "model_id": "inclusionAI/Ming-Image-0.2-Design",
  "model_revision": "immutable-upstream-commit",
  "prompt_sha256": "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
  "seed": "42",
  "artifact": {
    "artifact_id": "hero-frame",
    "media_type": "image",
    "relative_path": "images/hero.png",
    "sha256": "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb",
    "width": 1024,
    "height": 1024,
    "frame_rate": {"numerator": 0, "denominator": 1},
    "color_space": "sRGB",
    "transfer_function": "sRGB"
  }
}
```

## Validation rules

- Schema version must be exactly 1.
- Project, producer, producer version, and artifact ID are required.
- Artifact paths are relative to the manifest directory. Absolute paths,
  parent traversal, empty path components, drive syntax, and backslashes are
  rejected. The host importer must still canonicalize the resolved path and
  verify it remains inside the project root.
- Every artifact carries a 64-character hexadecimal SHA-256 digest. The
  importer must hash the actual file bytes and compare before use.
- Media types are `image`, `image_sequence`, `video`, or `audio`.
- Visual assets require nonzero dimensions and explicit color-space and
  transfer-function declarations. No implicit color conversion is allowed.
- Video and image sequences require a positive rational frame rate.
- Model-produced assets require an immutable model revision. Prompt text is
  optional and may remain private; when supplied as a hash, it must be SHA-256.

## Deliberate limits

The C++ header validates typed metadata only. It does not parse JSON, open
files, hash files, decode images/video, import editable layers, construct a
timeline, or launch FFmpeg. Those belong to the host-side importer milestone.
The contract does not assert that a Ming-Image model ran or that a referenced
artifact exists; the producer must only emit manifests after verifying outputs.

## Validation

The focused C++17 test covers valid image/video metadata, path traversal,
digest format, and frame-rate requirements. Full importer and end-to-end
Aetherion-to-Video-Maker execution remain future work.
