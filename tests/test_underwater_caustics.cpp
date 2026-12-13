// Underwater caustics renderer contract tests
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License. See repository LICENSE.

#include "ue_integration/adapters/underwater_caustics_renderer.hpp"
#include "ue_integration/executor.hpp"
#include <cmath>
#include <iostream>

static int failures=0;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL: " #x " at "<<__LINE__<<"\n";++failures;}}while(0)

int main(){
    using namespace ue::integration;
    auto meta=im::ColorMetadata::sRGB();
    meta.transfer=im::TransferFunction::Linear;
    meta.matrix=im::MatrixCoefficients::Identity;
    Framebuffer first(320,180,meta),repeat(320,180,meta),later(320,180,meta),tiled(320,180,meta);
    TileConfig full;full.width=320;full.height=180;full.worker_count=1;
    TileConfig tiles;tiles.width=37;tiles.height=29;tiles.worker_count=4;
    UnderwaterCausticsRenderer a(1.25),b(1.25),c(2.75),d(1.25);
    CHECK(execute_render(a,SceneData{},first,full).success);
    CHECK(execute_render(b,SceneData{},repeat,full).success);
    CHECK(execute_render(c,SceneData{},later,full).success);
    CHECK(execute_render(d,SceneData{},tiled,tiles).success);
    const auto&p=first.pixels();const auto&q=repeat.pixels();
    const auto&n=later.pixels();const auto&z=tiled.pixels();
    CHECK(p.size()==q.size()&&p.size()==n.size()&&p.size()==z.size());
    bool animated=false,caustic_variation=false;
    float min_green=1.0e9f,max_green=-1.0e9f;
    for(std::size_t i=0;i<p.size();++i){
        CHECK(std::isfinite(p[i]));
        CHECK(p[i]==q[i]);
        CHECK(std::fabs(p[i]-z[i])<1e-6f);
        if(p[i]!=n[i])animated=true;
        if(i%4==1){min_green=std::min(min_green,p[i]);max_green=std::max(max_green,p[i]);}
    }
    caustic_variation=(max_green-min_green)>0.05f;
    CHECK(animated);
    CHECK(caustic_variation);
    for(std::size_t i=3;i<p.size();i+=4)CHECK(p[i]==1.0f);
    if(failures)return 1;
    std::cout<<"Underwater caustics deterministic, animated, tile-consistent render passed\n";
    return 0;
}
