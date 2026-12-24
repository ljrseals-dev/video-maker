// Data-video pack/unpack and PGM reader contract tests; checks remain active in Release builds.
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License.
#include "im/data_video_packer.hpp"
#include "im/data_video_reader.hpp"
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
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

 const auto pgm=std::filesystem::temp_directory_path()/"ue_data_video_crlf_test.pgm";
 std::vector<std::uint8_t> expected(std::size_t(frame_width)*frame_height);
 for(std::size_t i=0;i<expected.size();++i)expected[i]=static_cast<std::uint8_t>(i%251);
 expected[0]=0x0a; // A newline-valued first pixel must not be eaten as header whitespace.
 {
  std::ofstream out(pgm,std::ios::binary);
  out<<"P5\r\n"<<frame_width<<" "<<frame_height<<"\r\n255\r\n";
  out.write(reinterpret_cast<const char*>(expected.data()),static_cast<std::streamsize>(expected.size()));
  if(!out)return 7;
 }
 std::vector<std::uint8_t> actual;
 if(!read_pgm_y(pgm,actual)||actual!=expected){std::filesystem::remove(pgm);return 8;}
 std::filesystem::remove(pgm);

 const auto malformed=std::filesystem::temp_directory_path()/"ue_data_video_bad_header_test.pgm";
 {std::ofstream out(malformed,std::ios::binary);out<<"P5\n320x 64\n255\n";}
 actual.clear();
 const bool rejected=!read_pgm_y(malformed,actual);
 std::filesystem::remove(malformed);
 if(!rejected)return 9;
 std::puts("data-video pack/unpack and PGM reader contracts passed");return 0;
}
