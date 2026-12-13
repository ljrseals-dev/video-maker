// Real consuming executable for the ParallaxForge-V2 ray-marched 3D path.
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License. See the repository LICENSE.
#include "ue_integration/adapters/parallaxforge_v2_renderer.hpp"
#include "parallaxforge/volumetric.hpp"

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

    // Exercise the newly added world-space volumetric API through the
    // exact backend library linked by the PR #17 adapter consumer.
    pf::Image volume_image(32, 24);
    pf::VolumeScene volume;
    volume.signed_distance = [](pf::Vec3) { return 1000.0; };
    volume.density = [](pf::Vec3 p) {
        return 0.25 + 0.05 * std::abs(std::sin(p.x + p.y + p.z));
    };
    pf::VolumeLight flashlight;
    flashlight.position = {0.0, 0.0, -4.0};
    flashlight.direction = {0.0, 0.0, 1.0};
    flashlight.intensity = 60.0;
    flashlight.radius = 9.0;
    flashlight.inner_cone_cos = 0.1;
    flashlight.outer_cone_cos = -0.2;
    pf::VolumetricSettings volume_settings;
    volume_settings.view_steps = 48;
    volume_settings.shadow_steps = 24;
    pf::apply_volumetric_lighting(
        volume_image,
        [](int x, int y) {
            const double dx = (static_cast<double>(x) - 15.5) * 0.008;
            const double dy = (12.0 - static_cast<double>(y)) * 0.008;
            const double norm = std::sqrt(dx*dx + dy*dy + 1.0);
            return pf::VolumeRay{{0.0, 0.0, 0.0},
                                 {dx/norm, dy/norm, -1.0/norm}};
        },
        flashlight, volume_settings, volume);
    bool volume_visible = false;
    for (int y = 0; y < volume_image.height; ++y) {
        for (int x = 0; x < volume_image.width; ++x) {
            const auto pixel = volume_image.get(x, y);
            if (!std::isfinite(pixel.r) || !std::isfinite(pixel.g) ||
                !std::isfinite(pixel.b)) {
                std::fprintf(stderr, "non-finite volumetric overlay pixel\n");
                return 1;
            }
            volume_visible = volume_visible || pixel.r > 0.0 ||
                             pixel.g > 0.0 || pixel.b > 0.0;
        }
    }
    if (!volume_visible) {
        std::fprintf(stderr, "world-space volumetric overlay produced no light\n");
        return 1;
    }

    // Also exercise the integrated ParallaxForge 3D renderer entry point.
    pf::Scene volumetric_scene = pf::forest_ruins_scene();
    volumetric_scene.castle = false;
    pf::Image integrated_image(24, 16);
    pf::VolumeLight integrated_light;
    integrated_light.position = {0.0, 3.0, 0.0};
    integrated_light.direction = {0.0, 0.0, 1.0};
    integrated_light.intensity = 80.0;
    integrated_light.radius = 40.0;
    integrated_light.inner_cone_cos = 0.4;
    integrated_light.outer_cone_cos = -0.9;
    pf::VolumetricSettings integrated_settings;
    integrated_settings.view_steps = 12;
    integrated_settings.shadow_steps = 8;
    pf::render_3d_volumetric_demo(
        integrated_image, volumetric_scene, pf::Camera{}, 0.0,
        integrated_light, integrated_settings);
    for (auto channel : integrated_image.pixels) {
        if (!std::isfinite(static_cast<double>(channel))) {
            std::fprintf(stderr, "integrated 3D volumetric render emitted non-finite data\n");
            return 1;
        }
    }

    std::printf("PR17_RAYMARCH_CONSUMER_PASS checksum=%llu range=[%.6f,%.6f] volumetric=PASS integrated3d=PASS\n",
                static_cast<unsigned long long>(checksum),
                static_cast<double>(minimum),
                static_cast<double>(maximum));
    return 0;
}
