#pragma once
// Optional bridge to ljrseals-dev/procedural-anim's native C++17 software Canvas.
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License. See this repository's LICENSE.
// The external procedural-anim repository is not vendored or modified.
#include "ue_integration/renderer_interface.hpp"
#include "eng/eng.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace ue::integration {

class ProceduralAnimRenderer final : public RendererInterface {
public:
    ProceduralAnimRenderer(::eng::World& world,
                           const std::vector<::eng::View>& views,
                           int simulation_steps_per_frame = 1)
        : world_(world), views_(views), simulation_steps_(simulation_steps_per_frame) {}

    const char* name() const noexcept override { return "procedural-anim-canvas"; }

    // World::Step and World::Draw access mutable simulation state.
    ExecutionCapability capability() const noexcept override {
        return ExecutionCapability::Serial;
    }

    bool render(const SceneData& scene_data, FramebufferView& target) override {
        (void)scene_data; // Native eng::World/View objects are supplied at construction.
        if (!target.valid() || target.origin_x != 0 || target.origin_y != 0 ||
            target.width != target.frame_width || target.height != target.frame_height ||
            target.width > static_cast<std::uint32_t>(std::numeric_limits<int>::max()) ||
            target.height > static_cast<std::uint32_t>(std::numeric_limits<int>::max()) ||
            simulation_steps_ < 0) {
            return false;
        }

        const std::size_t pixels = checked_multiply(
            static_cast<std::size_t>(target.width), target.height,
            "procedural-anim pixel count overflow");
        const std::size_t rgb_bytes = checked_multiply(
            pixels, 3u, "procedural-anim RGB buffer size overflow");
        if (rgb_bytes > std::vector<std::uint8_t>().max_size()) return false;

        for (const auto& view : views_) {
            if (view.x < 0 || view.y < 0 || view.w <= 0 || view.h <= 0 ||
                view.x > static_cast<int>(target.width) ||
                view.y > static_cast<int>(target.height) ||
                view.w > static_cast<int>(target.width) - view.x ||
                view.h > static_cast<int>(target.height) - view.y ||
                !std::isfinite(view.ppu) || !(view.ppu > 0.0f) ||
                !std::isfinite(view.cx) || !std::isfinite(view.cy) ||
                !std::isfinite(view.bg.r) || !std::isfinite(view.bg.g) ||
                !std::isfinite(view.bg.b)) {
                return false;
            }
        }

        for (int i = 0; i < simulation_steps_; ++i) world_.Step();

        ::eng::Canvas canvas(static_cast<int>(target.width),
                             static_cast<int>(target.height));
        canvas.Clear(::eng::col::Bg());
        world_.Draw(canvas, views_);

        const std::uint8_t* rgb = canvas.Data();
        if (!rgb) return false;

        // Canvas stores quantized 8-bit RGB. This preserves those display-
        // referred values; it is not a linear-light or HDR conversion.
        for (std::uint32_t y = 0; y < target.height; ++y) {
            float* row = target.row(y);
            for (std::uint32_t x = 0; x < target.width; ++x) {
                const std::size_t src =
                    (static_cast<std::size_t>(y) * target.width + x) * 3u;
                const std::size_t dst = static_cast<std::size_t>(x) * 4u;
                row[dst] = static_cast<float>(rgb[src]) / 255.0F;
                row[dst + 1u] = static_cast<float>(rgb[src + 1u]) / 255.0F;
                row[dst + 2u] = static_cast<float>(rgb[src + 2u]) / 255.0F;
                row[dst + 3u] = 1.0F;
            }
        }
        return true;
    }

private:
    ::eng::World& world_;
    const std::vector<::eng::View>& views_;
    int simulation_steps_;
};

} // namespace ue::integration
