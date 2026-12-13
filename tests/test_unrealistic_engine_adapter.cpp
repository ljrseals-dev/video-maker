#pragma once
#include "ue_integration/adapters/unrealistic_engine_renderer.hpp"

#include <cassert>
#include <cmath>
#include <cstdint>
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
    assert(renderer.capability() == ue::integration::ExecutionCapability::Serial);

    ue::integration::SceneData scene;
    auto target = framebuffer.full_view();
    assert(renderer.render(scene, target));

    const float* pixel = target.row(0);
    assert(std::fabs(pixel[0] - 24.0f / 255.0f) < 1e-6f);
    assert(std::fabs(pixel[1] - 28.0f / 255.0f) < 1e-6f);
    assert(std::fabs(pixel[2] - 34.0f / 255.0f) < 1e-6f);
    assert(pixel[3] == 1.0f);
    return 0;
}
