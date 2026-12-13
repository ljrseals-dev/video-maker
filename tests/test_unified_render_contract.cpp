#include "ue_integration/executor.hpp"
#include "ue_integration/quality.hpp"
#include "ue_integration/adapters/procedural_gradient_renderer.hpp""
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace ue::integration;
static int failures=0;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL: " #x " at "<<__LINE__<<"\n";++failures;}}while(0)
class FillRenderer final:public RendererInterface{
public:
 explicit FillRenderer(ExecutionCapability c):cap_(c){}
 const char* name()const noexcept override{return "test-fill";}
 ExecutionCapability capability()const noexcept override{return cap_;}
 bool render(const SceneData&,FramebufferView& v)override{
  if(!v.valid())return false;
  for(std::uint32_t y=0;y<v.height;++y){float* row=v.row(y);for(std::uint32_t x=0;x<v.width;++x){
   const std::size_t i=static_cast<std::size_t>(x)*4;row[i]=.25f;row[i+1]=.5f;row[i+2]=.75f;row[i+3]=1.f;
  }}return true;
 }
private:ExecutionCapability cap_;
};
class FailingRenderer final:public RendererInterface{
public:const char* name()const noexcept override{return "test-fail";}
 ExecutionCapability capability()const noexcept override{return ExecutionCapability::TileParallel;}
 bool render(const SceneData&,FramebufferView&)override{return false;}
};
class ThrowingRenderer final:public RendererInterface{
public:const char* name()const noexcept override{return "test-throw";}
 ExecutionCapability capability()const noexcept override{return ExecutionCapability::TileParallel;}
 bool render(const SceneData&,FramebufferView&)override{throw 7;}
};
int main(){
 bool zero=false;try{Framebuffer bad(0,1);}catch(const std::invalid_argument&){zero=true;}CHECK(zero);
 Framebuffer fb(17,9);CHECK(fb.full_view().valid());CHECK(fb.full_view().byte_stride==272);
 CHECK(fb.tile_view(16,8,1,1).valid());
 bool bounds=false;try{(void)fb.tile_view(std::numeric_limits<std::uint32_t>::max(),0,2,1);}catch(const std::out_of_range&){bounds=true;}CHECK(bounds);
 Framebuffer tiled(17,9);FillRenderer tile(ExecutionCapability::TileParallel);TileConfig cfg;cfg.width=4;cfg.height=3;cfg.worker_count=3;
 auto tr=execute_render(tile,SceneData{},tiled,cfg);CHECK(tr.success);CHECK(tr.completed_tiles==15);
 CHECK(std::fabs(tiled.pixels()[0]-.25f)<1e-6f);CHECK(std::fabs(tiled.pixels().back()-1.f)<1e-6f);
 Framebuffer serial(3,2);FillRenderer one(ExecutionCapability::Serial);auto sr=execute_render(one,SceneData{},serial);CHECK(sr.success);CHECK(sr.completed_tiles==1);
 Framebuffer procedural(32,24), procedural_full(32,24);
 ProceduralGradientRenderer gradient(0.75);
 TileConfig pcfg;pcfg.width=7;pcfg.height=5;pcfg.worker_count=4;
 auto pr=execute_render(gradient,SceneData{},procedural,pcfg);
 CHECK(pr.success);CHECK(pr.completed_tiles==25);
 auto full_view=procedural_full.full_view();CHECK(gradient.render(SceneData{},full_view));
 CHECK(framebuffer_mse(procedural,procedural_full)==0.0);
 bool has_signal=false;for(float value:procedural.pixels())if(value>0.001f){has_signal=true;break;}
 CHECK(has_signal);
 FailingRenderer fail;auto fr=execute_render(fail,SceneData{},serial,cfg);CHECK(!fr.success);CHECK(!fr.error_message.empty());
 ThrowingRenderer throwing;auto er=execute_render(throwing,SceneData{},serial,cfg);CHECK(!er.success);CHECK(er.error_message.find("non-standard")!=std::string::npos);
 Framebuffer a(8,8),b(8,8);CHECK(execute_render(one,SceneData{},a).success);CHECK(execute_render(one,SceneData{},b).success);
 auto q=evaluate_framebuffer_quality(a,b,1.0);CHECK(q.mse==0);CHECK(std::isinf(q.psnr_db));CHECK(std::fabs(q.ssim-1)<1e-9);CHECK(q.samples==192);
 Framebuffer mismatch(8,8,im::ColorMetadata::sRGB());bool rejected=false;
 try{(void)framebuffer_psnr(a,mismatch,1);}catch(const std::invalid_argument&){rejected=true;}CHECK(rejected);
 if(failures)return 1;std::cout<<"All unified rendering contract tests passed\n";return 0;
}
