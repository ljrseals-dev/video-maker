# Unified Rendering Contract

Author: Lewis James Seals Jr. (@ljrseals-dev)  
License: MIT

## Scope
This additive C++17 layer in video-maker defines shared framebuffer, scene,
execution, and quality contracts. It does not replace renderer algorithms.
Adapters must invoke real implementations and report failure when unavailable.

## Framebuffer
Framebuffer owns RGBA32F storage. FramebufferView is non-owning and records
its local extent, global origin, parent dimensions, byte stride, format, and
accessible byte count. Views are valid only while their owner remains alive
and its storage is not resized. RGBA32F is an interchange format, not a
requirement for backend-internal storage.

## Scene
SceneData provides typed position/normal/UV vertices, uint32 indices, camera
matrices, and an explicit coordinate-system tag. It is non-owning; buffers
must remain alive and immutable throughout rendering. Backend-specific scene
payloads remain in their adapters.

## Execution
Serial and InternalParallel renderers receive one full-frame call.
TileParallel explicitly promises concurrent calls on one renderer instance
are safe for immutable scene data and disjoint output views. Unsupported
renderers are rejected. The executor bounds workers, checks tile arithmetic,
joins all started workers, catches standard and non-standard exceptions, and
reports incomplete work as failure. Cancellation is best-effort; failed
frames must not be published.

## Quality
PSNR requires an explicit finite positive peak. SSIM uses an 11x11 Gaussian
window with sigma 1.5 and edge-clipped, renormalized neighborhoods. Samples
are compared as supplied; callers must first place frames in the same
comparison domain. No transfer conversion or VMAF equivalence is implied.
Alpha is excluded from RGB MSE/PSNR and SSIM.

## First concrete adapter
The procedural gradient adapter is a real pixel-producing implementation of
the procedural gradient scene already demonstrated by this repository. It
supports disjoint tile writes and is tested against its full-frame output.
It is not an adapter for Unrealistic Engine, procedural-anim, Parallaxforge,
ParallaxForge-V2, or engine-cinema; those integrations require separate source
inspection and backend-specific adapters.

## Validation boundary
The contract tests exercise view geometry, tile execution, failure propagation,
exception containment, tile/full-frame pixel equivalence, and identical-frame
metrics. They do not claim cross-repository renderer integration or benchmark
performance.
