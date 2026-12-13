// Unrealistic Video Maker — procedural vertex data packer.
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License.
#pragma once
#include "im/octahedral.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>
namespace im::data_video {
constexpr std::uint32_t panel_width=64,panel_height=64,panel_count=5,frame_width=320,frame_height=64;
constexpr std::size_t max_vertices=4096;
constexpr std::uint8_t legal_min=16,legal_max=235;
struct VertexSample {float x,y,z,nx,ny,nz;};
struct PositionRange {
 float min_x=0,max_x=0,min_y=0,max_y=0,min_z=0,max_z=0;
 static PositionRange from(const std::vector<VertexSample>& v) {
  if(v.empty()) throw std::invalid_argument("vertex buffer is empty");
  PositionRange r{v[0].x,v[0].x,v[0].y,v[0].y,v[0].z,v[0].z};
  for(const auto& s:v) {
   const float a[]={s.x,s.y,s.z,s.nx,s.ny,s.nz};for(float q:a)if(!std::isfinite(q))throw std::invalid_argument("vertex buffer contains NaN or infinity");
   r.min_x=std::min(r.min_x,s.x);r.max_x=std::max(r.max_x,s.x);r.min_y=std::min(r.min_y,s.y);r.max_y=std::max(r.max_y,s.y);r.min_z=std::min(r.min_z,s.z);r.max_z=std::max(r.max_z,s.z);
  } return r;
 }
};
inline std::uint8_t quantize_unit(float t){t=std::max(0.0f,std::min(1.0f,t));return static_cast<std::uint8_t>(std::lround(legal_min+t*(legal_max-legal_min)));}
inline float dequantize_unit(std::uint8_t q){return (float(q)-legal_min)/(legal_max-legal_min);}
inline std::uint8_t quantize_signed(float v){return quantize_unit(v*.5f+.5f);}
inline float dequantize_signed(std::uint8_t q){return dequantize_unit(q)*2-1;}
inline std::uint8_t quantize_position(float v,float lo,float hi){return quantize_unit(hi==lo?.5f:(v-lo)/(hi-lo));}
inline float dequantize_position(std::uint8_t q,float lo,float hi){return lo+dequantize_unit(q)*(hi-lo);}
struct DataVideoFrame {std::vector<std::uint8_t> y_plane;std::uint32_t frame_index=0,vertex_count=0;PositionRange range{};};
inline DataVideoFrame pack_frame(const std::vector<VertexSample>& v,std::uint32_t index) {
 if(v.empty())throw std::invalid_argument("cannot pack empty vertex buffer");
 if(v.size()>max_vertices)throw std::length_error("vertex count exceeds 4096-frame capacity");
 DataVideoFrame o;o.frame_index=index;o.vertex_count=static_cast<std::uint32_t>(v.size());o.range=PositionRange::from(v);o.y_plane.assign(frame_width*frame_height,legal_min);
 for(std::size_t i=0;i<v.size();++i){const auto& s=v[i];const auto px=std::uint32_t(i%panel_width),py=std::uint32_t(i/panel_width);auto put=[&](std::uint32_t p,std::uint8_t q){o.y_plane[std::size_t(py)*frame_width+p*panel_width+px]=q;};const auto n=oct_encode({s.nx,s.ny,s.nz});put(0,quantize_position(s.x,o.range.min_x,o.range.max_x));put(1,quantize_position(s.y,o.range.min_y,o.range.max_y));put(2,quantize_position(s.z,o.range.min_z,o.range.max_z));put(3,quantize_signed(n[0]));put(4,quantize_signed(n[1]));}
 return o;
}
inline std::vector<VertexSample> unpack_frame(const std::vector<std::uint8_t>& y,std::uint32_t count,const PositionRange& r) {
 if(y.size()!=std::size_t(frame_width)*frame_height)throw std::invalid_argument("incorrect Y-plane byte length");
 if(count==0||count>max_vertices)throw std::invalid_argument("invalid vertex count");
 std::vector<VertexSample> out;out.reserve(count);
 for(std::uint32_t i=0;i<count;++i){const auto px=i%panel_width,py=i/panel_width;auto get=[&](std::uint32_t p){return y[std::size_t(py)*frame_width+p*panel_width+px];};const auto n=oct_decode(dequantize_signed(get(3)),dequantize_signed(get(4)));out.push_back({dequantize_position(get(0),r.min_x,r.max_x),dequantize_position(get(1),r.min_y,r.max_y),dequantize_position(get(2),r.min_z,r.max_z),n.x,n.y,n.z});}
 return out;
}
} // namespace im::data_video
