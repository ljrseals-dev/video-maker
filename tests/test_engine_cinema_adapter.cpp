// Adapter-to-native pixel equivalence for the real engine-cinema consumer.
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License. See repository LICENSE.
#include "ue_integration/adapters/engine_cinema_renderer.hpp"
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

namespace {
constexpr std::uint32_t kWidth = 48;
constexpr std::uint32_t kHeight = 32;

im::ColorMetadata unknown_linear_metadata() {
    im::ColorMetadata metadata;
    metadata.primaries = im::ColorPrimaries::Unknown;
    metadata.transfer = im::TransferFunction::Linear;
    metadata.matrix = im::MatrixCoefficients::Identity;
    metadata.description =
        "engine-cinema linear float RGB; RGB primaries unspecified by backend";
    return metadata;
}

bool compare_pixels(const std::vector<float>& actual,
                    const engine::cinema::Frame& expected) {
    if (actual.size() != static_cast<std::size_t>(kWidth) * kHeight * 4u ||
        expected.width() != kWidth || expected.height() != kHeight ||
        expected.size() != static_cast<std::size_t>(kWidth) * kHeight) return false;
    for (std::size_t i = 0; i < expected.size(); ++i) {
        const auto& p = expected.data()[i];
        const std::size_t o = i * 4u;
        if (actual[o] != p.x || actual[o + 1u] != p.y ||
            actual[o + 2u] != p.z || actual[o + 3u] != 1.0F ||
            !std::isfinite(actual[o]) || !std::isfinite(actual[o + 1u]) ||
            !std::isfinite(actual[o + 2u])) {
            std::fprintf(stderr, "pixel mismatch at %zu\n", i);
            return false;
        }
    }
    return true;
}
} // namespace

int main() {
    using namespace engine::cinema;
    using namespace ue::integration;
    PlateSpec plate;
    plate.width = 96;
    plate.height = 64;
    plate.seed = 17;
    plate.sky = true;
    plate.moon = true;
    const auto texture_pixels = generate_plate(plate);
    const auto texture = engine::sprites::SpriteTexture::rgba(
        plate.width, plate.height, texture_pixels);
    Scene scene;
    Layer backplate;
    backplate.texture = &texture;
    backplate.scroll_factor = 0.03F;
    backplate.depth01 = 0.0F;
    backplate.backplate = true;
    scene.layers.push_back(backplate);

    Camera camera;
    camera.position_px = {3.0F, 1.0F};
    CinemaParams params = CinemaParams::modern_cinema();
    params.enable_fog = false;
    params.enable_bloom = false;
    params.enable_dof = false;
    params.enable_system_g = false;
    params.enable_grain = false;

    CinemaResult reference;
    std::string error;
    if (!render(scene, camera, params, kWidth, kHeight, reference, &error)) {
        std::fprintf(stderr, "native reference render failed: %s\n", error.c_str());
        return 1;
    }

    // Backend RGB primaries are unspecified. Avoid Framebuffer's ACEScg default.
    Framebuffer framebuffer(kWidth, kHeight, unknown_linear_metadata());
    EngineCinemaRenderer adapter(scene, camera, params);
    if (adapter.capability() != ExecutionCapability::Serial) return 1;
    SceneData scene_data;
    auto full = framebuffer.full_view();
    if (!adapter.render(scene_data, full)) {
        std::fprintf(stderr, "adapter render failed\n");
        return 1;
    }
    if (!compare_pixels(framebuffer.pixels(), reference.final_frame())) return 1;

    const std::vector<float> before_partial = framebuffer.pixels();
    auto partial = framebuffer.tile_view(0, 0, kWidth / 2u, kHeight);
    if (adapter.render(scene_data, partial) ||
        framebuffer.pixels() != before_partial) {
        std::fprintf(stderr, "partial-frame rejection contract failed\n");
        return 1;
    }

    Scene invalid_scene;
    EngineCinemaRenderer invalid_adapter(invalid_scene, camera, params);
    Framebuffer untouched(kWidth, kHeight, unknown_linear_metadata());
    auto invalid_target = untouched.full_view();
    if (invalid_adapter.render(scene_data, invalid_target)) return 1;
    for (float sample : untouched.pixels()) {
        if (sample != 0.0F) {
            std::fprintf(stderr, "failed render modified destination storage\n");
            return 1;
        }
    }
    std::puts("ENGINE_CINEMA_ADAPTER_PIXEL_EQUIVALENCE_PASS");
    return 0;
}
