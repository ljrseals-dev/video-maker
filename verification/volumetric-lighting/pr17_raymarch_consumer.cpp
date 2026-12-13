// Real consuming executable for the ParallaxForge-V2 ray-marched 3D path.
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License. See the repository LICENSE.
#include "ue_integration/adapters/parallaxforge_v2_renderer.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>

int main() {
    constexpr std::uint32_t width = 96;
    constexpr std::uint32_t height = 64;

    pf::Scene scene = pf::forest_ruins_scene();
    scene.width = static_cast<int>(width);
    scene.height = static_cast<int>(height);
    scene.castle = true;
    scene.seed = 17;

    pf::Camera camera;
    camera.position3d = {0.85, 0.25, -0.4};

    ue::integration::Framebuffer target(
        width, height, im::ColorMetadata::sRGB());
    ue::integration::ParallaxForgeV2Renderer renderer(
        scene, camera, 1.25,
        ue::integration::ParallaxForgeV2RenderMode::RayMarched3D);
    ue::integration::SceneData scene_data;
    auto view = target.full_view();

    if (renderer.capability() !=
            ue::integration::ExecutionCapability::InternalParallel ||
        !renderer.render(scene_data, view)) {
        std::fprintf(stderr, "PR #17 ray-marched consumer render failed\n");
        return 1;
    }

    const auto& pixels = target.pixels();
    std::uint64_t checksum = 1469598103934665603ULL;
    float minimum = 1.0F;
    float maximum = 0.0F;
    for (float sample : pixels) {
        if (!std::isfinite(sample)) {
            std::fprintf(stderr, "non-finite framebuffer sample\n");
            return 1;
        }
        minimum = sample < minimum ? sample : minimum;
        maximum = sample > maximum ? sample : maximum;
        const auto quantized = static_cast<std::uint32_t>(sample * 1000003.0F);
        checksum ^= quantized;
        checksum *= 1099511628211ULL;
    }
    if (pixels.empty() || maximum <= minimum) {
        std::fprintf(stderr, "ray-marched consumer produced no image variation\n");
        return 1;
    }

    std::printf("PR17_RAYMARCH_CONSUMER_PASS checksum=%llu range=[%.6f,%.6f]\n",
                static_cast<unsigned long long>(checksum),
                static_cast<double>(minimum),
                static_cast<double>(maximum));
    return 0;
}
