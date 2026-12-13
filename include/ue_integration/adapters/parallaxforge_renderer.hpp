#pragma once
// Optional bridge to ljrseals-dev/Parallaxforge's native CPU renderers.
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License. See this repository's LICENSE.
//
// The external Parallaxforge project remains independently maintained.
// Its C++23 renderer is built only when the opt-in CMake adapter is enabled.
#include "ue_integration/renderer_interface.hpp"
#include "parallaxforge/renderer.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

namespace ue::integration {

enum class ParallaxForgeRenderMode : std::uint8_t {
    Layered2D,
    Perspective3D
};

class ParallaxForgeRenderer final : public RendererInterface {
public:
    ParallaxForgeRenderer(pf::Scene scene, pf::Camera camera,
                          double time_seconds = 0.0,
                          ParallaxForgeRenderMode mode =
                              ParallaxForgeRenderMode::Layered2D)
        : scene_(std::move(scene)), camera_(camera),
          time_seconds_(time_seconds), mode_(mode) {}

    const char* name() const noexcept override {
        return "parallaxforge-cpu";
    }

    // ParallaxForge exposes complete-image entry points, not disjoint tile
    // rendering. Keep the adapter serial rather than inventing tile safety.
    ExecutionCapability capability() const noexcept override {
        return ExecutionCapability::Serial;
    }

    bool render(const SceneData& scene_data, FramebufferView& target) override {
        (void)scene_data; // Native pf::Scene / pf::Camera are owned by this adapter.
        if (!target.valid() || target.origin_x != 0 || target.origin_y != 0 ||
            target.width != target.frame_width ||
            target.height != target.frame_height ||
            target.width > static_cast<std::uint32_t>(
                std::numeric_limits<int>::max()) ||
            target.height > static_cast<std::uint32_t>(
                std::numeric_limits<int>::max()) ||
            scene_.width <= 0 || scene_.height <= 0 ||
            static_cast<std::uint32_t>(scene_.width) != target.width ||
            static_cast<std::uint32_t>(scene_.height) != target.height ||
            !std::isfinite(time_seconds_) ||
            !std::isfinite(camera_.position.x) ||
            !std::isfinite(scene_.horizon) ||
            scene_.horizon <= 0.0 || scene_.horizon >= 1.0 ||
            !std::isfinite(scene_.horizon_falloff) ||
            scene_.horizon_falloff < 0.0) {
            return false;
        }

        const std::size_t pixels = checked_multiply(
            static_cast<std::size_t>(target.width), target.height,
            "ParallaxForge pixel count overflow");
        const std::size_t rgb_bytes = checked_multiply(
            pixels, 3u, "ParallaxForge RGB buffer size overflow");
        if (rgb_bytes > std::vector<std::uint8_t>().max_size()) return false;

        // Both ParallaxForge modes produce a full-frame, 8-bit RGB image.
        // No parallel/tile calls are made into its full-image render functions.
        pf::Image image(static_cast<int>(target.width),
                        static_cast<int>(target.height));
        if (mode_ == ParallaxForgeRenderMode::Layered2D) {
            image = renderer_.render(scene_, camera_, time_seconds_);
        } else if (mode_ == ParallaxForgeRenderMode::Perspective3D) {
            pf::Renderer::render_3d_demo(image, scene_, camera_, time_seconds_);
        } else {
            return false;
        }

        if (image.width != static_cast<int>(target.width) ||
            image.height != static_cast<int>(target.height) ||
            image.pixels.size() != rgb_bytes) {
            return false;
        }

        // ParallaxForge's public image buffer is quantized RGB8. Preserve
        // those encoded channel values exactly as normalized floats; this
        // boundary does not claim HDR or perform a second transfer transform.
        for (std::uint32_t y = 0; y < target.height; ++y) {
            float* row = target.row(y);
            for (std::uint32_t x = 0; x < target.width; ++x) {
                const std::size_t src =
                    (static_cast<std::size_t>(y) * target.width + x) * 3u;
                const std::size_t dst = static_cast<std::size_t>(x) * 4u;
                row[dst] = static_cast<float>(image.pixels[src]) / 255.0F;
                row[dst + 1u] =
                    static_cast<float>(image.pixels[src + 1u]) / 255.0F;
                row[dst + 2u] =
                    static_cast<float>(image.pixels[src + 2u]) / 255.0F;
                row[dst + 3u] = 1.0F;
            }
        }
        return true;
    }

private:
    pf::Scene scene_;
    pf::Camera camera_;
    double time_seconds_;
    ParallaxForgeRenderMode mode_;
    pf::Renderer renderer_;
};

} // namespace ue::integration
