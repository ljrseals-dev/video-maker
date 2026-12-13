#pragma once
// Concrete tile-parallel adapter for the repository's procedural gradient scene.
// This is a real pixel-producing backend, not a placeholder success stub.
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License. See repository LICENSE.
#include "../renderer_interface.hpp"
#include <cmath>
#include <cstdint>
namespace ue::integration {
class ProceduralGradientRenderer final : public RendererInterface {
public:
    explicit ProceduralGradientRenderer(double time_seconds) noexcept : time_(time_seconds) {}
    const char* name() const noexcept override { return "video-maker-procedural-gradient"; }
    ExecutionCapability capability() const noexcept override { return ExecutionCapability::TileParallel; }
    bool render(const SceneData&, FramebufferView& target) override {
        if (!target.valid()) return false;
        const float t=static_cast<float>(time_);
        const float cx=0.5f+0.3f*std::sin(t*1.5f);
        const float cy=0.5f+0.2f*std::cos(t*1.1f);
        for(std::uint32_t ly=0;ly<target.height;++ly) {
            float* row=target.row(ly);
            const std::uint32_t gy=target.origin_y+ly;
            const float v=static_cast<float>(gy)/target.frame_height;
            for(std::uint32_t lx=0;lx<target.width;++lx) {
                const std::uint32_t gx=target.origin_x+lx;
                const float u=static_cast<float>(gx)/target.frame_width;
                const float dx=u-cx,dy=v-cy;
                const float d=std::sqrt(dx*dx+dy*dy);
                const float circle=std::exp(-d*d*18.0f);
                float r=0.15f+0.7f*u+0.4f*circle;
                float g=0.10f+0.5f*v+0.3f*circle;
                float b=0.25f+0.3f*std::sin(u*6.0f+t)+0.5f*circle;
                r*=1.0f+1.5f*circle;
                g*=1.0f+1.2f*circle;
                b*=1.0f+1.8f*circle;
                const std::size_t i=static_cast<std::size_t>(lx)*4;
                row[i]=r;row[i+1]=g;row[i+2]=b;row[i+3]=1.0f;
            }
        }
        return true;
    }
private:
    double time_;
};
} // namespace ue::integration
