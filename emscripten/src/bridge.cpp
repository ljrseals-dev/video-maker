// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License. Reuse the existing procedural generator without changing native files.
#define main video_maker_cli_main
#include "../../examples/video_maker.cpp"
#undef main
#include <emscripten/emscripten.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>
namespace {
int g_width=0,g_height=0,g_fps=0,g_total_frames=0,g_current_frame=0;
std::vector<float> g_linear_rgba;
std::vector<std::uint8_t> g_srgb_rgba;
float linear_to_srgb(float v) {
  v=std::max(0.0f,std::min(1.0f,v));
  return v<=0.0031308f?12.92f*v:1.055f*std::pow(v,1.0f/2.4f)-0.055f;
}
}
extern "C" {
EMSCRIPTEN_KEEPALIVE int vm_init(int w,int h,int fps,double duration) {
  if(w<=0||h<=0||fps<=0||!std::isfinite(duration)||duration<=0.0||duration>300.0)return 1;
  const std::uint64_t pixels=static_cast<std::uint64_t>(w)*static_cast<std::uint64_t>(h);
  if(pixels>16777216ULL)return 2;
  const double frames=std::round(duration*fps);
  if(!std::isfinite(frames)||frames<1.0||frames>static_cast<double>(std::numeric_limits<int>::max()))return 3;
  try {
    g_width=w;g_height=h;g_fps=fps;g_total_frames=static_cast<int>(frames);g_current_frame=0;
    g_linear_rgba.resize(static_cast<std::size_t>(pixels)*4U);
    g_srgb_rgba.resize(static_cast<std::size_t>(pixels)*4U);
  } catch(...) {g_width=g_height=g_fps=g_total_frames=g_current_frame=0;g_linear_rgba.clear();g_srgb_rgba.clear();return 4;}
  return 0;
}
EMSCRIPTEN_KEEPALIVE std::uintptr_t vm_render_next_frame() {
  if(g_current_frame>=g_total_frames||g_width<=0||g_height<=0)return 0;
  const double t=static_cast<double>(g_current_frame)/static_cast<double>(g_fps);
  // Calls the actual generator compiled from examples/video_maker.cpp.
  generate_test_frame(g_linear_rgba.data(),g_width,g_height,t,static_cast<double>(g_fps));
  for(std::size_t i=0;i<g_srgb_rgba.size();i+=4U) {
    g_srgb_rgba[i]=static_cast<std::uint8_t>(std::lround(linear_to_srgb(g_linear_rgba[i])*255.0f));
    g_srgb_rgba[i+1U]=static_cast<std::uint8_t>(std::lround(linear_to_srgb(g_linear_rgba[i+1U])*255.0f));
    g_srgb_rgba[i+2U]=static_cast<std::uint8_t>(std::lround(linear_to_srgb(g_linear_rgba[i+2U])*255.0f));
    g_srgb_rgba[i+3U]=255U;
  }
  ++g_current_frame;return reinterpret_cast<std::uintptr_t>(g_srgb_rgba.data());
}
EMSCRIPTEN_KEEPALIVE int vm_total_frames(){return g_total_frames;}
EMSCRIPTEN_KEEPALIVE int vm_frame_width(){return g_width;}
EMSCRIPTEN_KEEPALIVE int vm_frame_height(){return g_height;}
EMSCRIPTEN_KEEPALIVE int vm_frame_bytes(){return static_cast<int>(g_srgb_rgba.size());}
}
