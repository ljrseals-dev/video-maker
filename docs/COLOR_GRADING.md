# Color grading and 3D .cube LUTs

Author: Lewis James Seals Jr. (@ljrseals-dev)  
License: MIT (see repository LICENSE)

## Pipeline placement

The example renderer stores RGBA32F samples in a linear-light sRGB-primary framebuffer. The `--look` grade uses Rec.709/sRGB luma coefficients and is applied to RGB in that stored working space, followed optionally by the `.cube` LUT, before the existing writer receives the frame. Alpha is preserved. The generic grading helper does not perform a primaries conversion; use it with linear sRGB/Rec.709 primaries unless you deliberately adapt the luma model.

No primaries conversion, transfer-function conversion, gamut mapping, or display transform is inferred by the LUT loader. A LUT must be authored for the actual framebuffer input domain and expected output domain. In particular, do not apply a display-referred Rec.709 LUT to scene-linear data unless that LUT was explicitly designed for that input.

## CLI

```sh
# Existing neutral output remains the default.
./build/ue_video_maker --res 720p --duration 2 --backend png

# A synthetic creative look.
./build/ue_video_maker --look warm-fade --out frames/warm_%06d.png

# Animate smoothly from warm-fade to cool-dusk across the sequence.
./build/ue_video_maker --animate-look --out frames/transition_%06d.png

# Apply a validated 3D .cube LUT after the selected grade.
./build/ue_video_maker --look neutral --lut looks/my_linear_srgb.cube
```

The built-in warm-fade and cool-dusk looks are explicitly synthetic creative presets. They are not measured Polaroid dye curves or claims about any historical film stock.

## Supported .cube subset

The standard-library parser accepts:
- `TITLE` (informational only).
- `LUT_3D_SIZE` from 2 through 129.
- Optional `DOMAIN_MIN` and `DOMAIN_MAX` triples.
- Exactly N³ finite RGB entries, red varying fastest, then green, then blue.
- Blank lines and `#` comments.

It rejects 1D LUTs, unknown directives, malformed or non-finite entries, duplicate domain declarations, out-of-order directives, oversized grids, and incorrect entry counts. The parser bounds LUT storage to a maximum 129³ RGB float entries.

Trilinear interpolation is used. Values outside the declared domain are clamped to the nearest LUT boundary. LUT outputs are used as supplied; no implicit tone mapping or gamut conversion occurs.

## Safety and determinism

- Parsing uses `std::istream`; no external libraries or network access.
- Invalid LUTs fail before frame processing.
- Frame application validates every source and mapped sample before writing, avoiding partial-frame mutation on invalid/non-finite data.
- RGBA alpha is preserved.
- Timeline grading derives only from frame index and normalized timeline position; it does not use wall-clock time.
- The identity look remains the default.

## Verification

The `cube_lut_contract` test covers identity interpolation, non-default input domains, framebuffer application, alpha preservation, malformed input, unsupported 1D input, non-finite values, and the grid-size bound. The grading contract tests additionally cover deterministic interpolation, HDR values, invalid frame rejection, and no partial mutation.

Run:

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```
