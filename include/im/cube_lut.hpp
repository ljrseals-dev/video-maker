#pragma once
// Unrealistic Video Maker – validated Adobe/IRIDAS .cube 3D LUT loading
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License. See repository LICENSE.
//
// LUT data is applied in the caller's declared working domain. This loader
// does not infer or convert transfer functions / primaries. Apply only where
// the LUT's documented input and output color spaces match the frame.

#include "im/color_grade.hpp"
#include "ue_integration/framebuffer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <istream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace im {

class CubeLut {
public:
    CubeLut(Lut3D lut, Color3f domain_min = {0.f,0.f,0.f},
            Color3f domain_max = {1.f,1.f,1.f})
        : lut_(std::move(lut)), domain_min_(domain_min), domain_max_(domain_max) {
        if (!lut_.valid()) throw std::invalid_argument("Invalid 3D LUT");
        const float lo[] = {domain_min_.r,domain_min_.g,domain_min_.b};
        const float hi[] = {domain_max_.r,domain_max_.g,domain_max_.b};
        for (int i=0;i<3;++i)
            if (!std::isfinite(lo[i]) || !std::isfinite(hi[i]) || !(hi[i] > lo[i]))
                throw std::invalid_argument("Invalid .cube domain range");
    }

    Color3f sample(Color3f input) const noexcept {
        const Color3f normalized{
            (input.r-domain_min_.r)/(domain_max_.r-domain_min_.r),
            (input.g-domain_min_.g)/(domain_max_.g-domain_min_.g),
            (input.b-domain_min_.b)/(domain_max_.b-domain_min_.b)};
        return lut_.sample(normalized);
    }

    bool valid() const noexcept { return lut_.valid(); }

private:
    Lut3D lut_;
    Color3f domain_min_;
    Color3f domain_max_;
};

// Strict 3D .cube parser. Supports TITLE, LUT_3D_SIZE, DOMAIN_MIN and
// DOMAIN_MAX. 1D LUTs and unknown directives are rejected rather than ignored.
// The 129-edge limit bounds memory to about 25.5 MiB of RGB float entries.
inline CubeLut load_cube_lut(std::istream& input) {
    constexpr std::uint32_t max_edge = 129;
    std::uint32_t edge = 0;
    Color3f domain_min{0.f,0.f,0.f}, domain_max{1.f,1.f,1.f};
    bool saw_min=false, saw_max=false, saw_data=false;
    std::vector<Color3f> values;
    std::string line;
    std::size_t line_number=0;

    while (std::getline(input,line)) {
        ++line_number;
        const auto comment=line.find('#');
        if(comment!=std::string::npos) line.erase(comment);
        std::istringstream row(line);
        std::string token;
        if(!(row>>token)) continue;

        if(token=="TITLE") {
            if(saw_data) throw std::runtime_error(".cube TITLE after data at line "+std::to_string(line_number));
            continue; // Remaining title text is descriptive only.
        }
        if(token=="LUT_3D_SIZE") {
            unsigned long long n=0; std::string extra;
            if(saw_data || edge || !(row>>n) || (row>>extra) || n<2 || n>max_edge)
                throw std::runtime_error("Invalid LUT_3D_SIZE at line "+std::to_string(line_number));
            edge=static_cast<std::uint32_t>(n);
            const std::size_t count=static_cast<std::size_t>(edge)*edge*edge;
            values.reserve(count);
            continue;
        }
        if(token=="DOMAIN_MIN" || token=="DOMAIN_MAX") {
            if(saw_data) throw std::runtime_error(".cube domain directive after data at line "+std::to_string(line_number));
            Color3f v; std::string extra;
            if(!(row>>v.r>>v.g>>v.b) || (row>>extra))
                throw std::runtime_error("Invalid .cube domain at line "+std::to_string(line_number));
            if(token=="DOMAIN_MIN") { if(saw_min) throw std::runtime_error("Duplicate DOMAIN_MIN"); domain_min=v; saw_min=true; }
            else { if(saw_max) throw std::runtime_error("Duplicate DOMAIN_MAX"); domain_max=v; saw_max=true; }
            continue;
        }
        if(token=="LUT_1D_SIZE")
            throw std::runtime_error("1D LUTs are not supported; provide a 3D .cube LUT");
        if(!edge) throw std::runtime_error("LUT_3D_SIZE must precede data at line "+std::to_string(line_number));

        Color3f v;
        std::string extra;
        std::istringstream data(line);
        if(!(data>>v.r>>v.g>>v.b) || (data>>extra) ||
           !std::isfinite(v.r) || !std::isfinite(v.g) || !std::isfinite(v.b))
            throw std::runtime_error("Invalid .cube RGB entry at line "+std::to_string(line_number));
        saw_data=true;
        values.push_back(v);
        const std::size_t expected=static_cast<std::size_t>(edge)*edge*edge;
        if(values.size()>expected)
            throw std::runtime_error("Too many .cube entries");
    }
    if(input.bad()) throw std::runtime_error("I/O error while reading .cube LUT");
    if(!edge) throw std::runtime_error("Missing LUT_3D_SIZE");
    const std::size_t expected=static_cast<std::size_t>(edge)*edge*edge;
    if(values.size()!=expected)
        throw std::runtime_error(".cube entry count does not match LUT_3D_SIZE");
    return CubeLut(Lut3D(edge,std::move(values)),domain_min,domain_max);
}

inline bool apply_cube_lut(ue::integration::FramebufferView view,
                           const CubeLut& lut) noexcept {
    if(!view.valid() || !lut.valid()) return false;
    // Validate all source and mapped values before writing any pixel.
    for(std::uint32_t y=0;y<view.height;++y) {
        const float* pixels=view.row(y);
        for(std::uint32_t x=0;x<view.width;++x) {
            const std::size_t i=static_cast<std::size_t>(x)*4u;
            for(int c=0;c<4;++c) if(!std::isfinite(pixels[i+c])) return false;
            const Color3f out=lut.sample({pixels[i],pixels[i+1],pixels[i+2]});
            if(!std::isfinite(out.r)||!std::isfinite(out.g)||!std::isfinite(out.b)) return false;
        }
    }
    for(std::uint32_t y=0;y<view.height;++y) {
        float* pixels=view.row(y);
        for(std::uint32_t x=0;x<view.width;++x) {
            const std::size_t i=static_cast<std::size_t>(x)*4u;
            const Color3f out=lut.sample({pixels[i],pixels[i+1],pixels[i+2]});
            pixels[i]=out.r; pixels[i+1]=out.g; pixels[i+2]=out.b;
        }
    }
    return true;
}

} // namespace im
