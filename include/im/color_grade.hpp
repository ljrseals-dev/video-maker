#pragma once
// Unrealistic Video Maker – scene-linear colour grading and 3D LUT support
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License. Preserve this header.
//
// Apply grading to scene-linear RGB before the display transform. This module
// never clamps graded RGB to [0,1]; alpha is preserved unchanged.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace im {

struct Color3f {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
};

struct GradeParams {
    Color3f lift{0.0f, 0.0f, 0.0f};
    Color3f gain{1.0f, 1.0f, 1.0f};
    float exposure_stops = 0.0f;
    float contrast = 1.0f;
    float pivot = 0.18f;
    float saturation = 1.0f;
    float gamma = 1.0f;
};

inline bool valid_grade(const GradeParams& p) noexcept {
    const float values[] = {p.lift.r, p.lift.g, p.lift.b,
        p.gain.r, p.gain.g, p.gain.b, p.exposure_stops,
        p.contrast, p.pivot, p.saturation, p.gamma};
    for (float v : values) if (!std::isfinite(v)) return false;
    return p.contrast >= 0.0f && p.saturation >= 0.0f && p.gamma > 0.0f;
}

// Compact, explicitly synthetic looks. These are creative starting points,
// not measured film-stock or historical dye reproductions.
struct PaletteProfile {
    const char* name;
    GradeParams grade;
};

inline PaletteProfile palette_neutral() noexcept {
    return {"neutral", GradeParams{}};
}

inline PaletteProfile palette_warm_fade() noexcept {
    GradeParams p;
    p.lift = {0.012f, 0.004f, -0.006f};
    p.gain = {1.035f, 1.005f, 0.965f};
    p.contrast = 0.94f;
    p.pivot = 0.18f;
    p.saturation = 0.88f;
    p.gamma = 1.015f;
    return {"warm-fade-synthetic", p};
}

inline PaletteProfile palette_cool_dusk() noexcept {
    GradeParams p;
    p.lift = {-0.004f, 0.002f, 0.014f};
    p.gain = {0.975f, 1.005f, 1.045f};
    p.contrast = 1.04f;
    p.saturation = 0.92f;
    return {"cool-dusk-synthetic", p};
}

inline Color3f grade_rgb(Color3f c, const GradeParams& p) noexcept {
    const float exposure = std::exp2(p.exposure_stops);
    c.r = ((c.r + p.lift.r) * p.gain.r * exposure - p.pivot) * p.contrast + p.pivot;
    c.g = ((c.g + p.lift.g) * p.gain.g * exposure - p.pivot) * p.contrast + p.pivot;
    c.b = ((c.b + p.lift.b) * p.gain.b * exposure - p.pivot) * p.contrast + p.pivot;

    // Preserve signed scene-linear values for the identity gamma. For a
    // nonlinear gamma, negative values are outside the real-valued domain.
    if (p.gamma != 1.0f) {
        c.r = std::pow(std::max(0.0f, c.r), 1.0f / p.gamma);
        c.g = std::pow(std::max(0.0f, c.g), 1.0f / p.gamma);
        c.b = std::pow(std::max(0.0f, c.b), 1.0f / p.gamma);
    }

    const float y = 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b;
    c.r = y + (c.r - y) * p.saturation;
    c.g = y + (c.g - y) * p.saturation;
    c.b = y + (c.b - y) * p.saturation;
    return c;
}

// Interpolate every animatable control deterministically from normalized time.
// Values outside [0,1] hold the nearest endpoint.
inline GradeParams interpolate_grade(const GradeParams& a,
                                      const GradeParams& b,
                                      float t) noexcept {
    t = std::max(0.0f, std::min(1.0f, t));
    const auto mix = [t](float x, float y) { return x + (y - x) * t; };
    GradeParams p;
    p.lift = {mix(a.lift.r,b.lift.r), mix(a.lift.g,b.lift.g), mix(a.lift.b,b.lift.b)};
    p.gain = {mix(a.gain.r,b.gain.r), mix(a.gain.g,b.gain.g), mix(a.gain.b,b.gain.b)};
    p.exposure_stops = mix(a.exposure_stops,b.exposure_stops);
    p.contrast = mix(a.contrast,b.contrast);
    p.pivot = mix(a.pivot,b.pivot);
    p.saturation = mix(a.saturation,b.saturation);
    p.gamma = mix(a.gamma,b.gamma);
    return p;
}

class Lut3D {
public:
    Lut3D() = default;

    // Values are RGB triples, with red varying fastest, then green, then blue.
    // The supported domain is [0,1]^3. Values outside the domain are clamped.
    Lut3D(std::uint32_t edge, std::vector<Color3f> values)
        : edge_(edge), values_(std::move(values)) {
        if (edge_ < 2) throw std::invalid_argument("3D LUT edge must be >= 2");
        const std::size_t n = static_cast<std::size_t>(edge_);
        if (n > std::numeric_limits<std::size_t>::max() / n ||
            n * n > std::numeric_limits<std::size_t>::max() / n)
            throw std::invalid_argument("3D LUT dimensions overflow");
        if (values_.size() != n * n * n)
            throw std::invalid_argument("3D LUT data size does not match edge");
        for (const auto& v : values_) {
            if (!std::isfinite(v.r) || !std::isfinite(v.g) || !std::isfinite(v.b))
                throw std::invalid_argument("3D LUT contains non-finite values");
        }
    }

    bool valid() const noexcept {
        return edge_ >= 2 && values_.size() ==
            static_cast<std::size_t>(edge_) * edge_ * edge_;
    }

    Color3f sample(Color3f c) const noexcept {
        if (!valid()) return c;
        const float x = std::max(0.0f, std::min(1.0f, c.r)) * (edge_ - 1);
        const float y = std::max(0.0f, std::min(1.0f, c.g)) * (edge_ - 1);
        const float z = std::max(0.0f, std::min(1.0f, c.b)) * (edge_ - 1);
        const std::uint32_t x0 = static_cast<std::uint32_t>(x);
        const std::uint32_t y0 = static_cast<std::uint32_t>(y);
        const std::uint32_t z0 = static_cast<std::uint32_t>(z);
        const std::uint32_t x1 = std::min(x0 + 1, edge_ - 1);
        const std::uint32_t y1 = std::min(y0 + 1, edge_ - 1);
        const std::uint32_t z1 = std::min(z0 + 1, edge_ - 1);
        const float fx = x - x0, fy = y - y0, fz = z - z0;
        const auto at = [this](std::uint32_t ix, std::uint32_t iy, std::uint32_t iz) -> const Color3f& {
            return values_[(static_cast<std::size_t>(iz) * edge_ + iy) * edge_ + ix];
        };
        const auto lerp = [](const Color3f& a, const Color3f& b, float t) {
            return Color3f{a.r+(b.r-a.r)*t, a.g+(b.g-a.g)*t, a.b+(b.b-a.b)*t};
        };
        const Color3f c00 = lerp(at(x0,y0,z0), at(x1,y0,z0), fx);
        const Color3f c10 = lerp(at(x0,y1,z0), at(x1,y1,z0), fx);
        const Color3f c01 = lerp(at(x0,y0,z1), at(x1,y0,z1), fx);
        const Color3f c11 = lerp(at(x0,y1,z1), at(x1,y1,z1), fx);
        return lerp(lerp(c00,c10,fy), lerp(c01,c11,fy), fz);
    }

private:
    std::uint32_t edge_ = 0;
    std::vector<Color3f> values_;
};

// RGBA float framebuffer helpers. Invalid inputs fail without partial writes.
inline bool apply_grade(float* rgba, std::size_t pixel_count,
                        const GradeParams& p) noexcept {
    if ((!rgba && pixel_count != 0) || !valid_grade(p) ||
        pixel_count > std::numeric_limits<std::size_t>::max() / 4u) return false;
    // Preflight the entire frame so malformed samples or overflow cannot leave
    // a partially graded image behind.
    for (std::size_t i = 0; i < pixel_count; ++i) {
        const std::size_t k = i * 4u;
        const float values[] = {rgba[k],rgba[k+1],rgba[k+2],rgba[k+3]};
        for (float v : values) if (!std::isfinite(v)) return false;
        const Color3f out = grade_rgb({values[0],values[1],values[2]}, p);
        if (!std::isfinite(out.r) || !std::isfinite(out.g) || !std::isfinite(out.b)) return false;
    }
    for (std::size_t i = 0; i < pixel_count; ++i) {
        const std::size_t k = i * 4u;
        const Color3f out = grade_rgb({rgba[k], rgba[k+1], rgba[k+2]}, p);
        rgba[k] = out.r; rgba[k+1] = out.g; rgba[k+2] = out.b;
    }
    return true;
}

inline bool apply_lut(float* rgba, std::size_t pixel_count,
                      const Lut3D& lut) noexcept {
    if ((!rgba && pixel_count != 0) || !lut.valid() ||
        pixel_count > std::numeric_limits<std::size_t>::max() / 4u) return false;
    for (std::size_t i = 0; i < pixel_count; ++i) {
        const std::size_t k = i * 4u;
        for (int c = 0; c < 4; ++c) if (!std::isfinite(rgba[k+c])) return false;
        const Color3f in{rgba[k], rgba[k+1], rgba[k+2]};
        const float scale = std::max(1.0f, std::max(in.r, std::max(in.g, in.b)));
        const Color3f mapped = lut.sample({in.r/scale, in.g/scale, in.b/scale});
        if (!std::isfinite(mapped.r*scale) || !std::isfinite(mapped.g*scale) ||
            !std::isfinite(mapped.b*scale)) return false;
    }
    for (std::size_t i = 0; i < pixel_count; ++i) {
        const std::size_t k = i * 4u;
        const Color3f in{rgba[k], rgba[k+1], rgba[k+2]};
        const float scale = std::max(1.0f, std::max(in.r, std::max(in.g, in.b)));
        const Color3f mapped = lut.sample({in.r/scale, in.g/scale, in.b/scale});
        rgba[k] = mapped.r * scale;
        rgba[k+1] = mapped.g * scale;
        rgba[k+2] = mapped.b * scale;
    }
    return true;
}

} // namespace im
