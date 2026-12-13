#pragma once
// RGBA32F full-reference metrics. SSIM uses an 11x11 Gaussian window,
// sigma 1.5, clipped and renormalized at image boundaries.
// Samples must already share a comparison domain; no transfer conversion occurs.
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License. See repository LICENSE.
#include "framebuffer.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>
namespace ue::integration {
struct QualityResult { double mse=0, psnr_db=0, ssim=0; std::size_t samples=0; };
inline void validate_frame_pair(const Framebuffer& a,const Framebuffer& b) {
    if(a.width()!=b.width()||a.height()!=b.height()) throw std::invalid_argument("Image dimensions differ");
    const auto& x=a.metadata(); const auto& y=b.metadata();
    if(x.primaries!=y.primaries||x.transfer!=y.transfer||x.matrix!=y.matrix)
        throw std::invalid_argument("Image color metadata differs");
}
inline void validate_comparison(const Framebuffer& a,const Framebuffer& b,double peak) {
    validate_frame_pair(a,b);
    if(!(peak>0.0)||!std::isfinite(peak)) throw std::invalid_argument("Peak must be finite and positive");
}
inline double framebuffer_mse(const Framebuffer& a,const Framebuffer& b) {
    validate_frame_pair(a,b);
    const auto& x=a.pixels(); const auto& y=b.pixels(); double sum=0.0; std::size_t n=0;
    for(std::size_t i=0;i<x.size();i+=4) for(std::size_t c=0;c<3;++c) {
        if(!std::isfinite(x[i+c])||!std::isfinite(y[i+c])) throw std::invalid_argument("Quality metrics reject NaN/Inf samples");
        const double d=static_cast<double>(x[i+c])-y[i+c]; sum+=d*d; ++n;
    }
    return sum/static_cast<double>(n);
}
inline double framebuffer_psnr(const Framebuffer& a,const Framebuffer& b,double peak) {
    validate_comparison(a,b,peak); const double mse=framebuffer_mse(a,b);
    return mse==0.0?std::numeric_limits<double>::infinity():10.0*std::log10((peak*peak)/mse);
}
inline std::array<double,3> luma_coefficients(im::ColorPrimaries p) {
    switch(p) {
        case im::ColorPrimaries::sRGB:
        case im::ColorPrimaries::Rec709:return {{.2126729,.7151522,.0721750}};
        case im::ColorPrimaries::Rec2020:return {{.2627,.6780,.0593}};
        case im::ColorPrimaries::DCI_P3:
        case im::ColorPrimaries::Display_P3:return {{.2289746,.6917385,.0792869}};
        case im::ColorPrimaries::ACEScg:return {{.2722287,.6740818,.0536895}};
        case im::ColorPrimaries::ACES2065_1:return {{.3439664,.7281661,-.0721325}};
        case im::ColorPrimaries::XYZ:return {{0.0,1.0,0.0}};
        default:throw std::invalid_argument("SSIM requires known color primaries");
    }
}
inline double framebuffer_ssim(const Framebuffer& a,const Framebuffer& b,double peak) {
    validate_comparison(a,b,peak);
    constexpr int radius=5; constexpr double sigma=1.5;
    double kernel[11],ks=0.0;
    for(int i=-radius;i<=radius;++i){kernel[i+radius]=std::exp(-static_cast<double>(i*i)/(2*sigma*sigma));ks+=kernel[i+radius];}
    for(double& v:kernel)v/=ks;
    const std::uint32_t w=a.width(),h=a.height(); const auto& x=a.pixels(); const auto& y=b.pixels();
    const auto coeff=luma_coefficients(a.metadata().primaries);
    auto lum=[&](const std::vector<float>& p,std::uint32_t px,std::uint32_t py){
        const std::size_t i=(static_cast<std::size_t>(py)*w+px)*4;
        return coeff[0]*p[i]+coeff[1]*p[i+1]+coeff[2]*p[i+2];
    };
    const double c1=std::pow(.01*peak,2),c2=std::pow(.03*peak,2);
    double total=0.0; std::size_t count=0;
    for(std::uint32_t py=0;py<h;++py)for(std::uint32_t px=0;px<w;++px){
        double mx=0,my=0,ex2=0,ey2=0,exy=0,weights=0;
        for(int dy=-radius;dy<=radius;++dy){
            const std::int64_t sy=static_cast<std::int64_t>(py)+dy;
            if(sy<0||sy>=static_cast<std::int64_t>(h))continue;
            for(int dx=-radius;dx<=radius;++dx){
                const std::int64_t sx=static_cast<std::int64_t>(px)+dx;
                if(sx<0||sx>=static_cast<std::int64_t>(w))continue;
                const double wt=kernel[dy+radius]*kernel[dx+radius];
                const double va=lum(x,static_cast<std::uint32_t>(sx),static_cast<std::uint32_t>(sy));
                const double vb=lum(y,static_cast<std::uint32_t>(sx),static_cast<std::uint32_t>(sy));
                if(!std::isfinite(va)||!std::isfinite(vb))throw std::invalid_argument("Quality metrics reject NaN/Inf samples");
                mx+=wt*va;my+=wt*vb;ex2+=wt*va*va;ey2+=wt*vb*vb;exy+=wt*va*vb;weights+=wt;
            }
        }
        mx/=weights;my/=weights;
        const double vx=std::max(0.0,ex2/weights-mx*mx),vy=std::max(0.0,ey2/weights-my*my),cov=exy/weights-mx*my;
        const double den=(mx*mx+my*my+c1)*(vx+vy+c2),num=(2*mx*my+c1)*(2*cov+c2);
        total+=den==0.0?1.0:num/den;++count;
    }
    return total/static_cast<double>(count);
}
inline QualityResult evaluate_framebuffer_quality(const Framebuffer& a,const Framebuffer& b,double peak) {
    validate_comparison(a,b,peak);QualityResult r;r.mse=framebuffer_mse(a,b);
    r.psnr_db=r.mse==0.0?std::numeric_limits<double>::infinity():10.0*std::log10((peak*peak)/r.mse);
    r.ssim=framebuffer_ssim(a,b,peak);r.samples=static_cast<std::size_t>(a.width())*a.height()*3;return r;
}
} // namespace ue::integration
