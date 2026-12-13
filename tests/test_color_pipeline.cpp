// End-to-end procedural renderer -> animated grade -> 3D LUT contract
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License. See repository LICENSE.

#include "im/cube_lut.hpp"
#include "ue_integration/adapters/procedural_gradient_renderer.hpp"
#include "ue_integration/executor.hpp"
#include "ue_integration/framebuffer.hpp"
#include <cmath>
#include <iostream>
#include <vector>

static int failures=0;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL: " #x " at "<<__LINE__<<"\n";++failures;}}while(0)

static im::Lut3D identity_lut(){
    std::vector<im::Color3f> values;
    for(int z=0;z<2;++z)for(int y=0;y<2;++y)for(int x=0;x<2;++x)
        values.push_back({static_cast<float>(x),static_cast<float>(y),static_cast<float>(z)});
    return im::Lut3D(2,std::move(values));
}

int main(){
    using namespace ue::integration;
    auto working=im::ColorMetadata::sRGB();\n    working.transfer=im::TransferFunction::Linear;\n    working.matrix=im::MatrixCoefficients::Identity;\n    Framebuffer source(32,24,working);
    ProceduralGradientRenderer renderer(0.375);
    TileConfig config;config.width=9;config.height=7;config.worker_count=3;
    const auto rendered=execute_render(renderer,SceneData{},source,config);
    CHECK(rendered.success);
    if(!rendered.success)return 1;

    Framebuffer graded_a(32,24,working);
    Framebuffer graded_b(32,24,working);
    const auto original=source.pixels();
    auto a=graded_a.full_view();auto b=graded_b.full_view();
    for(std::size_t i=0;i<original.size();++i){a.data[i]=original[i];b.data[i]=original[i];}

    const auto from=im::palette_warm_fade().grade;
    const auto to=im::palette_cool_dusk().grade;
    const auto params=im::interpolate_grade(from,to,0.375f);
    const std::size_t count=static_cast<std::size_t>(source.width())*source.height();
    CHECK(im::apply_grade(a.data,count,params));
    CHECK(im::apply_grade(b.data,count,params));
    im::CubeLut cube(identity_lut());
    CHECK(im::apply_cube_lut(a,cube));
    CHECK(im::apply_cube_lut(b,cube));

    bool changed=false, deterministic=true;
    for(std::size_t i=0;i<original.size();++i){
        if(a.data[i]!=original[i] && (i%4)!=3)changed=true;
        if(a.data[i]!=b.data[i])deterministic=false;
    }
    CHECK(changed);
    CHECK(deterministic);
    for(std::size_t i=3;i<original.size();i+=4)CHECK(a.data[i]==original[i]);

    if(failures)return 1;
    std::cout<<"Procedural render, animated grading, and LUT pipeline passed\n";
    return 0;
}
