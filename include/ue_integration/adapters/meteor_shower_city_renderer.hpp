#pragma once
// Deterministic procedural meteor shower over a neon city skyline.
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License. See repository LICENSE.

#include "../renderer_interface.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ue::integration {
class MeteorShowerCityRenderer final : public RendererInterface {
public:
    explicit MeteorShowerCityRenderer(double time_seconds) noexcept : time_(time_seconds) {}
    const char* name() const noexcept override { return "meteor-shower-city"; }
    ExecutionCapability capability() const noexcept override { return ExecutionCapability::TileParallel; }

    bool render(const SceneData&, FramebufferView& target) override {
        if (!target.valid() || !std::isfinite(time_)) return false;
        const float t=static_cast<float>(time_);
        for(std::uint32_t ly=0;ly<target.height;++ly) {
            float* row=target.row(ly);
            const std::uint32_t gy=target.origin_y+ly;
            const float v=static_cast<float>(gy)/static_cast<float>(target.frame_height);
            for(std::uint32_t lx=0;lx<target.width;++lx) {
                const std::uint32_t gx=target.origin_x+lx;
                const float u=static_cast<float>(gx)/static_cast<float>(target.frame_width);
                const float horizon=std::exp(-std::max(0.0f,v-0.57f)*5.5f);
                const float sky=std::clamp(1.0f-v,0.0f,1.0f);
                float r=0.012f+0.035f*sky+0.055f*horizon;
                float g=0.018f+0.045f*sky+0.025f*horizon;
                float b=0.055f+0.11f*sky+0.13f*horizon;

                // Static deterministic stars, softly twinkling over time.
                const int sx=static_cast<int>(u*180.0f), sy=static_cast<int>(v*100.0f);
                const float hash=hash01(sx*73856093u ^ sy*19349663u);
                if(v<0.58f && hash>0.9945f) {
                    const float twinkle=0.35f+0.65f*std::fabs(std::sin(t*2.1f+hash*31.0f));
                    const float star=(hash-0.9945f)*110.0f*twinkle;
                    r+=star*0.65f;g+=star*0.78f;b+=star;
                }

                // Six deterministic meteors with staggered trajectories.
                for(int m=0;m<6;++m) {
                    const float phase=fract(t*0.115f+static_cast<float>(m)*0.173f);
                    const float head_x=fract(phase*1.25f+0.12f*static_cast<float>(m));
                    const float head_y=0.08f+0.055f*static_cast<float>(m)+phase*0.23f;
                    const float dx=u-head_x,dy=v-head_y;
                    const float along=dx*0.82f+dy*0.57f;
                    const float across=std::fabs(-dx*0.57f+dy*0.82f);
                    const float active=(phase<0.72f)?1.0f:0.0f;
                    const float tail=std::exp(-std::max(0.0f,-along)*85.0f);
                    const float line=std::exp(-across*across*18000.0f)*
                                     std::exp(-std::max(0.0f,along)*90.0f)*
                                     tail*active;
                    const float glow=std::exp(-(dx*dx+dy*dy)*420.0f)*active;
                    const float intensity=1.8f*line+0.38f*glow;
                    r+=intensity*1.0f;g+=intensity*0.72f;b+=intensity*0.42f;
                }

                // Layered skyline silhouette with deterministic window lights.
                float city=0.0f;
                for(int layer=0;layer<3;++layer) {
                    const float scale=layer==0?18.0f:(layer==1?31.0f:48.0f);
                    const float xcell=std::floor(u*scale);
                    const float h=0.19f+0.16f*hash01(static_cast<std::uint32_t>(xcell)+
                                                    static_cast<std::uint32_t>(layer*991));
                    const float base=0.70f+0.045f*static_cast<float>(layer);
                    const float top=base-h;
                    if(v>=top && v<=base) {
                        city=1.0f;
                        const float local_x=fract(u*scale);
                        const float local_y=fract((v-top)*85.0f);
                        const float window_hash=hash01(static_cast<std::uint32_t>(xcell*17.0f)+
                                                       static_cast<std::uint32_t>(local_y*13.0f)+
                                                       static_cast<std::uint32_t>(layer*701));
                        if(local_x>0.12f && local_x<0.78f && local_y>0.12f &&
                           local_y<0.82f && window_hash>0.38f) {
                            r+=0.18f;g+=0.12f;b+=0.035f;
                        }
                    }
                }
                if(city>0.0f) { r*=0.19f;g*=0.23f;b*=0.34f; }

                // Wet-roof / water reflection band below the skyline.
                if(v>0.76f) {
                    const float ripple=0.5f+0.5f*std::sin(u*95.0f+v*42.0f+t*1.8f);
                    const float reflection=std::exp(-(v-0.82f)*5.0f)*ripple;
                    r+=0.055f*reflection;g+=0.075f*reflection;b+=0.15f*reflection;
                }
                // Atmospheric horizon haze: smooth analytic scattering approximation.
                r+=0.11f*horizon;g+=0.065f*horizon;b+=0.12f*horizon;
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
