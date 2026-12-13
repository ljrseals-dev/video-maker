#pragma once
// Optional bridge to ljrseals-dev/ParallaxForge-V2's native CPU renderers.
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// Adapter license: MIT. The external V2 repository retains its own license.
//
// IMPORTANT: ParallaxForge and ParallaxForge-V2 both export namespace pf and
// the same public include paths. Build this adapter in its own optional CMake
// configuration; do not include/link both backend versions in one program.
#include "ue_integration/renderer_interface.hpp"
#include "parallaxforge/renderer.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

namespace ue::integration {

enum class ParallaxForgeV2RenderMode : std::uint8_t {
    Layered2D,
    RayMarched3D
};

class ParallaxForgeV2Renderer final : public RendererInterface {
public:
    ParallaxForgeV2Renderer(pf::Scene scene, pf::Camera camera,
                            double time_seconds = 0.0,
                            ParallaxForgeV2RenderMode mode =
                                ParallaxForgeV2RenderMode::Layered2D)
        : scene_(std::move(scene)), camera_(camera),
          time_seconds_(time_seconds), mode_(mode) {}

    const char* name() const noexcept override {
        return "parallaxforge-v2-cpu";
    }

    // V2's 2D and 3D implementations parallelize rows internally with
    // std::jthread. The adapter calls each full-frame entry point once.
    ExecutionCapability capability() const noexcept override {
        return ExecutionCapability::InternalParallel;
    }

    bool render(const SceneData& scene_data, FramebufferView& target) override {
        (void)scene_data; // Native scene/camera state is owned by this adapter.
        constexpr int max_width = 7680;
        constexpr int max_height = 4320;
        constexpr double pi = 3.14159265358979323846;
        if (!target.valid() || target.origin_x != 0 || target.origin_y != 0 ||
            target.width != target.frame_width ||
            target.height != target.frame_height ||
            target.width > static_cast<std::uint32_t>(max_width) ||
            target.height > static_cast<std::uint32_t>(max_height) ||
            scene_.width <= 0 || scene_.height <= 0 ||
            static_cast<std::uint32_t>(scene_.width) != target.width ||
            static_cast<std::uint32_t>(scene_.height) != target.height ||
            !std::isfinite(time_seconds_) ||
            !std::isfinite(camera_.position.x) ||
            !std::isfinite(camera_.position.y) ||
            !std::isfinite(camera_.position3d.x) ||
            !std::isfinite(camera_.position3d.y) ||
            !std::isfinite(camera_.position3d.z) ||
            !std::isfinite(scene_.vertical_fov) ||
            scene_.vertical_fov <= 0.0 || scene_.vertical_fov >= pi) {
            return false;
        }

        const std::size_t pixels = checked_multiply(
            static_cast<std::size_t>(target.width), target.height,
            "ParallaxForge-V2 pixel count overflow");
        const std::size_t rgb_bytes = checked_multiply(
            pixels, 3u, "ParallaxForge-V2 RGB buffer size overflow");
        if (rgb_bytes > std::vector<std::uint8_t>().max_size()) return false;

        // V2 clamps and quantizes its display-referred sRGB output to RGB8.
        // Keep the native renderer's full-frame implementation intact.
        pf::Image image(static_cast<int>(target.width),
                        static_cast<int>(target.height));
        switch (mode_) {
        case ParallaxForgeV2RenderMode::Layered2D:
            pf::Renderer::render_demo_scene(image, scene_, camera_,
                                            time_seconds_);
            break;
        case ParallaxForgeV2RenderMode::RayMarched3D:
            pf::Renderer::render_3d_demo(image, scene_, camera_,
                                         time_seconds_);
            break;
        default:
            return false;
        }

        if (image.width != static_cast<int>(target.width) ||
            image.height != static_cast<int>(target.height) ||
            image.pixels.size() != rgb_bytes) {
            return false;
        }

        // Both native paths finish with linear_to_srgb and RGB8 quantization.
        // Preserve encoded channel values; do not apply another transfer.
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
    ParallaxForgeV2RenderMode mode_;
};

} // namespace ue::integration
