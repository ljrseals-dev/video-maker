#pragma once
// Optional adapter for the external engine-cinema CPU reference pipeline.
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License. See the video-maker LICENSE.
//
// Include this header only in a C++20 target that links Engine::Cinema.
// engine-cinema remains an independent backend; this adapter does not vendor,
// fork, or alter its implementation.
#include "ue_integration/renderer_interface.hpp"
#include "engine/cinema/cinema.hpp"

#include <cmath>
#include <cstdint>
#include <string>

namespace ue::integration {

class EngineCinemaRenderer final : public RendererInterface {
public:
    EngineCinemaRenderer(const engine::cinema::Scene& scene,
                         const engine::cinema::Camera& camera,
                         const engine::cinema::CinemaParams& params)
        : scene_(scene), camera_(camera), params_(params) {}

    const char* name() const noexcept override { return "engine-cinema-cpu"; }

    // engine-cinema's current reference render() executes the full image
    // pipeline synchronously. Do not schedule concurrent tile calls.
    ExecutionCapability capability() const noexcept override {
        return ExecutionCapability::Serial;
    }

    bool render(const SceneData& scene_data, FramebufferView& target) override {
        (void)scene_data; // Backend-native Scene is supplied at construction.
        if (!target.valid() || target.origin_x != 0 || target.origin_y != 0 ||
            target.width != target.frame_width || target.height != target.frame_height) {
            return false;
        }

        engine::cinema::CinemaResult result;
        std::string error;
        if (!engine::cinema::render(scene_, camera_, params_, target.width,
                                    target.height, result, &error)) {
            return false;
        }

        const engine::cinema::Frame& frame = result.final_frame();
        if (frame.width() != target.width || frame.height() != target.height ||
            frame.size() != checked_multiply(static_cast<std::size_t>(target.width), target.height, "engine-cinema frame size overflow")) {
            return false;
        }

        // Validate the complete backend result before writing any destination
        // pixels, so a non-finite sample cannot publish a partial frame.
        for (std::size_t i = 0; i < frame.size(); ++i) {
            const auto& pixel = frame.data()[i];
            if (!std::isfinite(pixel.x) || !std::isfinite(pixel.y) ||
                !std::isfinite(pixel.z)) {
                return false;
            }
        }

        for (std::uint32_t y = 0; y < target.height; ++y) {
            float* row = target.row(y);
            for (std::uint32_t x = 0; x < target.width; ++x) {
                const auto& pixel = frame.data()[static_cast<std::size_t>(y) *
                                                   target.width + x];
                const std::size_t offset = static_cast<std::size_t>(x) * 4u;
                row[offset] = pixel.x;
                row[offset + 1u] = pixel.y;
                row[offset + 2u] = pixel.z;
                row[offset + 3u] = 1.0F;
            }
        }
        return true;
    }

private:
    const engine::cinema::Scene& scene_;
    const engine::cinema::Camera& camera_;
    const engine::cinema::CinemaParams& params_;
};

} // namespace ue::integration
