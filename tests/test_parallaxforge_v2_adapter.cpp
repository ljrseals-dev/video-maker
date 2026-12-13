#include "ue_integration/adapters/parallaxforge_v2_renderer.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace {
bool compare_rgb8(const pf::Image& expected,
                  const ue::integration::Framebuffer& actual) {
    const auto& samples = actual.pixels();
    if (expected.width != static_cast<int>(actual.width()) ||
        expected.height != static_cast<int>(actual.height()) ||
        samples.size() != expected.pixels.size() / 3u * 4u) return false;

    for (std::uint32_t y = 0; y < actual.height(); ++y) {
        for (std::uint32_t x = 0; x < actual.width(); ++x) {
            const std::size_t src =
                (static_cast<std::size_t>(y) * actual.width() + x) * 3u;
            const std::size_t dst =
                (static_cast<std::size_t>(y) * actual.width() + x) * 4u;
            for (std::size_t c = 0; c < 3; ++c) {
                const float expected_value =
                    static_cast<float>(expected.pixels[src + c]) / 255.0F;
                if (std::fabs(samples[dst + c] - expected_value) > 1e-7F)
                    return false;
            }
            if (samples[dst + 3u] != 1.0F) return false;
        }
    }
    return true;
}
}

int main() {
    constexpr std::uint32_t width = 48;
    constexpr std::uint32_t height = 32;
    constexpr double time_seconds = 1.25;

    pf::Scene scene = pf::forest_ruins_scene();
    scene.width = static_cast<int>(width);
    scene.height = static_cast<int>(height);
    pf::Camera camera;
    camera.position = {17.0, -3.0};
    camera.position3d = {0.85, 0.25, -0.4};

    ue::integration::SceneData unused_scene_data;
    if (ue::integration::ParallaxForgeV2Renderer(
            scene, camera, time_seconds).capability() !=
        ue::integration::ExecutionCapability::InternalParallel) {
        std::fprintf(stderr, "V2 adapter must expose internal parallelism\n");
        return 1;
    }

    ue::integration::Framebuffer layered(
        width, height, im::ColorMetadata::sRGB());
    ue::integration::ParallaxForgeV2Renderer layered_adapter(
        scene, camera, time_seconds,
        ue::integration::ParallaxForgeV2RenderMode::Layered2D);
    auto layered_view = layered.full_view();
    if (!layered_adapter.render(unused_scene_data, layered_view)) {
        std::fprintf(stderr, "V2 layered 2D render was rejected\n");
        return 1;
    }
    pf::Image expected_layered(static_cast<int>(width),
                               static_cast<int>(height));
    pf::Renderer::render_demo_scene(expected_layered, scene, camera,
                                    time_seconds);
    if (!compare_rgb8(expected_layered, layered)) {
        std::fprintf(stderr, "V2 layered 2D pixels differ from native output\n");
        return 1;
    }

    ue::integration::Framebuffer raymarched(
        width, height, im::ColorMetadata::sRGB());
    ue::integration::ParallaxForgeV2Renderer raymarched_adapter(
        scene, camera, time_seconds,
        ue::integration::ParallaxForgeV2RenderMode::RayMarched3D);
    auto raymarched_view = raymarched.full_view();
    if (!raymarched_adapter.render(unused_scene_data, raymarched_view)) {
        std::fprintf(stderr, "V2 ray-marched 3D render was rejected\n");
        return 1;
    }
    pf::Image expected_3d(static_cast<int>(width), static_cast<int>(height));
    pf::Renderer::render_3d_demo(expected_3d, scene, camera, time_seconds);
    if (!compare_rgb8(expected_3d, raymarched)) {
        std::fprintf(stderr, "V2 3D pixels differ from native output\n");
        return 1;
    }

    auto tile = layered.tile_view(1, 1, 8, 8);
    if (layered_adapter.render(unused_scene_data, tile)) {
        std::fprintf(stderr, "V2 adapter accepted a partial-frame target\n");
        return 1;
    }
    return 0;
}
