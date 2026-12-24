#pragma once
// Deterministic procedural underwater caustics animation.
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License. See repository LICENSE.

#include "../renderer_interface.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ue::integration {
class UnderwaterCausticsRenderer final : public RendererInterface {
public:
    explicit UnderwaterCausticsRenderer(double time_seconds) noexcept : time_(time_seconds) {}
    const char* name() const noexcept override { return "underwater-caustics"; }
    ExecutionCapability capability() const noexcept override { return ExecutionCapability::TileParallel; }

    bool render(const SceneData&, FramebufferView& target) override {
        if (!target.valid() || !std::isfinite(time_)) return false;
        const float t=static_cast<float>(time_);
        for(std::uint32_t ly=0;ly<target.height;++ly) {
            float* row=target.row(ly);
            const float v=static_cast<float>(target.origin_y+ly)/target.frame_height;
            for(std::uint32_t lx=0;lx<target.width;++lx) {
                const float u=static_cast<float>(target.origin_x+lx)/target.frame_width;
                // Depth-dependent blue-green absorption and ambient illumination.
                const float depth=std::clamp(v,0.0f,1.0f);
                const float light=0.28f+0.72f*std::exp(-depth*1.7f);
                float r=0.006f+0.025f*light;
                float g=0.045f+0.24f*light;
                float b=0.095f+0.34f*light;

                // Interference-style caustic network: smooth, moving wave fields.
                const float x=u*17.0f, y=v*12.0f;
                const float wave1=std::sin(x+std::sin(y*1.7f+t*0.72f)*1.8f+t*0.8f);
                const float wave2=std::sin(y*1.35f+std::sin(x*1.4f-t*0.61f)*1.6f-t*0.63f);
                const float wave3=std::sin((x+y)*0.72f+t*0.37f);
                const float network=std::pow(std::max(0.0f,0.5f+0.5f*wave1*wave2),5.0f);
                const float caustic=(network*0.72f+std::pow(std::max(0.0f,wave3),8.0f)*0.28f)*
                                    std::exp(-depth*2.3f);
                r+=0.10f*caustic;g+=0.42f*caustic;b+=0.39f*caustic;

                // Soft shafts from the surface, gently modulated by moving water.
                for(int shaft=0;shaft<5;++shaft) {
                    const float origin=0.09f+0.205f*static_cast<float>(shaft);
                    const float drift=0.035f*std::sin(t*0.28f+shaft*1.7f);
                    const float width=0.012f+depth*0.055f;
                    const float beam=std::exp(-std::pow((u-origin-drift)/width,2.0f))*
                                     std::exp(-depth*2.8f);
                    const float modulation=0.65f+0.35f*std::sin(t*0.9f+shaft+v*4.0f);
                    g+=0.12f*beam*modulation;b+=0.19f*beam*modulation;
                }

                // Suspended plankton / particles: stable lattice, animated drift.
                const int cx=static_cast<int>(u*57.0f),cy=static_cast<int>(v*39.0f);
                const float h=hash01(static_cast<std::uint32_t>(cx)*73856093u ^
                                     static_cast<std::uint32_t>(cy)*19349663u);
                if(h>0.955f) {
                    const float px=fract(h*91.7f+static_cast<float>(cx)*0.37f+
                                         t*(0.025f+0.04f*h));
                    const float py=fract(h*43.1f+static_cast<float>(cy)*0.29f-
                                         t*(0.035f+0.02f*h));
                    const float dist=std::sqrt(std::pow((u-px)*target.frame_width/target.frame_height,2.0f)+
                                               (v-py)*(v-py));
                    const float particle=std::exp(-dist*dist*42000.0f)*(0.35f+0.65f*h);
                    r+=0.18f*particle;g+=0.46f*particle;b+=0.48f*particle;
                }

                // Sandy seabed and scattered luminous coral-like silhouettes.
                const float seabed=0.82f+0.025f*std::sin(u*21.0f)+0.012f*std::sin(u*57.0f);
                if(v>seabed) {
                    const float sand=0.11f+0.035f*(0.5f+0.5f*std::sin(u*38.0f+v*12.0f));
                    r+=sand*0.65f;g+=sand*0.54f;b+=sand*0.24f;
                }
                for(int coral=0;coral<4;++coral) {
                    const float base=0.19f+0.21f*coral;
                    const float height=0.045f+0.035f*hash01(static_cast<std::uint32_t>(coral+81));
                    const float stem=std::fabs(u-base-0.009f*std::sin(v*85.0f+coral));
                    if(v>0.76f && v<0.76f+height && stem<0.0045f) {
                        r+=0.045f;g+=0.16f;b+=0.13f;
                    }
                }
                // Blue-green distance haze and bounded scene-linear output.
                const float haze=0.025f+0.055f*depth;
                r+=haze*0.15f;g+=haze*0.75f;b+=haze;
                const std::size_t i=static_cast<std::size_t>(lx)*4u;
                row[i]=r;row[i+1]=g;row[i+2]=b;row[i+3]=1.0f;
            }
        }
        return true;
    }
private:
    static float fract(float x) noexcept { return x-std::floor(x); }
    static float hash01(std::uint32_t x) noexcept {
        x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;
        return static_cast<float>(x&0x00ffffffu)/16777216.0f;
    }
    double time_;
};
} // namespace ue::integration
