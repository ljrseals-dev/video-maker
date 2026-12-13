#include "ue_integration/adapters/parallaxforge_renderer.hpp"

#include <cmath>
#include <cstdio>
#include <cstdint>

namespace {
bool compare_rgb8(const pf::Image& expected,
                  const ue::integration::Framebuffer& actual) {
    const auto& samples = actual.pixels();
    if (samples.size() != expected.pixels.size() / 3u * 4u) return false;
    for (std::uint32_t y = 0; y < actual.height(); ++y) {
        for (std::uint32_t x = 0; x < actual.width(); ++x) {
            const std::size_t src =
                (static_cast<std::size_t>(y) * actual.width() + x) * 3u;
            const std::size_t dst =
                (static_cast<std::size_t>(y) * actual.width() + x) * 4u;
            const float expected_rgb[3] = {
                static_cast<float>(expected.pixels[src]) / 255.0F,
                static_cast<float>(expected.pixels[src + 1u]) / 255.0F,
                static_cast<float>(expected.pixels[src + 2u]) / 255.0F
            };
            for (std::size_t c = 0; c < 3; ++c) {
                if (std::fabs(samples[dst + c] - expected_rgb[c]) > 1e-7F)
                    return false;
            }
            if (samples[dst + 3u] != 1.0F) return false;
        }
    }
    return true;
}
}

int main() {
    constexpr std::uint32_t width = 64;
    constexpr std::uint32_t height = 48;
    pf::Scene scene = pf::forest_ruins_scene();
    scene.width = static_cast<int>(width);
    scene.height = static_cast<int>(height);
    pf::Camera camera;
    camera.position = {13.0, -2.0};
    constexpr double time_seconds = 1.25;

    ue::integration::SceneData unused_scene_data;
    ue::integration::Framebuffer layered(
        width, height, im::ColorMetadata::sRGB());
    ue::integration::ParallaxForgeRenderer layered_adapter(
        scene, camera, time_seconds,
        ue::integration::ParallaxForgeRenderMode::Layered2D);
    if (layered_adapter.capability() !=
        ue::integration::ExecutionCapability::Serial) {
        std::fprintf(stderr, "ParallaxForge adapter must be serial\n");
        return 1;
    }
    auto layered_view = layered.full_view();
    if (!layered_adapter.render(unused_scene_data, layered_view)) {
        std::fprintf(stderr, "layered 2D render was rejected\n");
        return 1;
    }
    pf::Renderer native_renderer;
    const pf::Image expected_layered =
        native_renderer.render(scene, camera, time_seconds);
    if (!compare_rgb8(expected_layered, layered)) {
        std::fprintf(stderr, "layered 2D pixels differ from native output\n");
        return 1;
    }

    ue::integration::Framebuffer perspective(
        width, height, im::ColorMetadata::sRGB());
    ue::integration::ParallaxForgeRenderer perspective_adapter(
        scene, camera, time_seconds,
        ue::integration::ParallaxForgeRenderMode::Perspective3D);
    auto perspective_view = perspective.full_view();
    if (!perspective_adapter.render(unused_scene_data, perspective_view)) {
        std::fprintf(stderr, "perspective 3D render was rejected\n");
        return 1;
    }
    pf::Image expected_perspective(static_cast<int>(width),
                                   static_cast<int>(height));
    pf::Renderer::render_3d_demo(expected_perspective, scene, camera,
                                 time_seconds);
    if (!compare_rgb8(expected_perspective, perspective)) {
        std::fprintf(stderr, "perspective 3D pixels differ from native output\n");
        return 1;
    }

    auto tile = layered.tile_view(1, 1, 8, 8);
    if (layered_adapter.render(unused_scene_data, tile)) {
        std::fprintf(stderr, "adapter accepted a partial-frame target\n");
        return 1;
    }
    return 0;
}
