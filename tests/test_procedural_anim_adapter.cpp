#include "ue_integration/adapters/procedural_anim_renderer.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

int main() {
    ::eng::World world;
    auto& actor = world.Spawn("animated-ball", {0.0f, 2.0f, 0.0f});
    actor.AddComponent<::eng::BallComponent>();

    std::vector<::eng::View> views(1);
    views[0].x = 0;
    views[0].y = 0;
    views[0].w = 32;
    views[0].h = 32;
    views[0].grid = false;

    ue::integration::Framebuffer framebuffer(
        32, 32, im::ColorMetadata::sRGB());
    ue::integration::ProceduralAnimRenderer renderer(world, views, 1);
    if (renderer.capability() !=
        ue::integration::ExecutionCapability::Serial) {
        std::fprintf(stderr, "procedural-anim adapter must be serial\n");
        return 1;
    }

    ue::integration::SceneData scene;
    auto target = framebuffer.full_view();
    if (!renderer.render(scene, target) || world.Frame() != 1) {
        std::fprintf(stderr, "adapter did not advance and render the world\n");
        return 1;
    }

    // Independently execute the same native simulation and Canvas path.
    ::eng::World reference_world;
    auto& reference_actor =
        reference_world.Spawn("animated-ball", {0.0f, 2.0f, 0.0f});
    reference_actor.AddComponent<::eng::BallComponent>();
    reference_world.Step();
    ::eng::Canvas reference(32, 32);
    reference.Clear(::eng::col::Bg());
    reference_world.Draw(reference, views);

    const std::uint8_t* expected = reference.Data();
    const std::vector<float>& actual = framebuffer.pixels();
    for (std::size_t pixel = 0; pixel < 32u * 32u; ++pixel) {
        for (std::size_t channel = 0; channel < 3; ++channel) {
            const float value =
                static_cast<float>(expected[pixel * 3u + channel]) / 255.0F;
            if (std::fabs(actual[pixel * 4u + channel] - value) > 1e-7F) {
                std::fprintf(stderr,
                    "native pixel mismatch at %zu channel %zu\n",
                    pixel, channel);
                return 1;
            }
        }
        if (actual[pixel * 4u + 3u] != 1.0F) {
            std::fprintf(stderr, "alpha mismatch at pixel %zu\n", pixel);
            return 1;
        }
    }

    auto partial = framebuffer.tile_view(0, 0, 16, 32);
    if (renderer.render(scene, partial)) {
        std::fprintf(stderr, "adapter accepted a partial-frame target\n");
        return 1;
    }

    ue::integration::ProceduralAnimRenderer invalid_steps(
        reference_world, views, -1);
    auto full = framebuffer.full_view();
    if (invalid_steps.render(scene, full)) {
        std::fprintf(stderr, "adapter accepted negative simulation steps\n");
        return 1;
    }
    return 0;
}
