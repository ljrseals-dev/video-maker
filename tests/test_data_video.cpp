// Data-video pack/unpack contract tests; checks remain active in Release builds.
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License.
#include "im/data_video_packer.hpp"
#include <cmath>
#include <cstdio>
#include <stdexcept>
using namespace im::data_video;
int main(){
 std::vector<VertexSample> a(257);
 for(std::size_t i=0;i<a.size();++i){const float x=float(i)/256;const auto n=normalize({x-.5f,.25f,1});a[i]={x,2*x,1-x,n.x,n.y,n.z};}
 const auto p=pack_frame(a,7);if(p.vertex_count!=a.size()||p.y_plane.size()!=std::size_t(frame_width)*frame_height)return 1;
 const auto b=unpack_frame(p.y_plane,p.vertex_count,p.range);if(b.size()!=a.size())return 2;
 for(std::size_t i=0;i<a.size();++i){if(std::fabs(a[i].x-b[i].x)>=.005f||std::fabs(a[i].y-b[i].y)>=.005f||std::fabs(a[i].z-b[i].z)>=.005f)return 3;if(a[i].nx*b[i].nx+a[i].ny*b[i].ny+a[i].nz*b[i].nz<=.999f)return 4;}
 bool empty=false;try{(void)pack_frame({},0);}catch(const std::invalid_argument&){empty=true;}if(!empty)return 5;
 bool overflow=false;try{std::vector<VertexSample> v(max_vertices+1);(void)pack_frame(v,0);}catch(const std::length_error&){overflow=true;}if(!overflow)return 6;
 std::puts("data-video round-trip contract passed");return 0;
}
