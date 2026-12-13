#include "ue_integration/adapters/unrealistic_engine_renderer.hpp"

#include <cmath>
#include <cstdio>
#include <vector>

int main() {
    ::eng::World world;
    std::vector<::eng::View> views(1);
    views[0].x = 0;
    views[0].y = 0;
    views[0].w = 8;
    views[0].h = 8;
    views[0].grid = false;

    ue::integration::Framebuffer framebuffer(8, 8, im::ColorMetadata::sRGB());
    ue::integration::UnrealisticEngineRenderer renderer(world, views, 0);
    if (renderer.capability() != ue::integration::ExecutionCapability::Serial) {
        std::fprintf(stderr, "adapter must declare serial execution\\n");
        return 1;
    }

    ue::integration::SceneData scene;
    auto target = framebuffer.full_view();
    if (!renderer.render(scene, target)) {
        std::fprintf(stderr, "adapter rejected a valid full-frame target\\n");
        return 1;
    }

    const float* pixel = target.row(4) + 4u * 4u;
    const float expected[4] = {
        24.0f / 255.0f, 28.0f / 255.0f, 34.0f / 255.0f, 1.0f
    };
    for (int channel = 0; channel < 4; ++channel) {
        if (std::fabs(pixel[channel] - expected[channel]) > 1e-6f) {
            std::fprintf(stderr, "channel %d mismatch: got %.9f expected %.9f\\n",
                         channel, pixel[channel], expected[channel]);
            return 1;
        }
    }
    return 0;
}
