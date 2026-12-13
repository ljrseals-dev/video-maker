// Procedural data-video packing demonstration; synthetic source, not engine geometry.
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License.
#include "im/data_video_packer.hpp"
#include "im/y_plane_writer.hpp"
#include "im/data_video_reader.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
static std::vector<im::data_video::VertexSample> sample(std::uint32_t f){using namespace im::data_video;std::vector<VertexSample> v(max_vertices);const float t=float(f)/30;for(std::uint32_t i=0;i<max_vertices;++i){const float u=float(i%panel_width)/(panel_width-1),w=float(i/panel_width)/(panel_height-1),z=std::sin(u*6.2831853f+t*3)*.05f;const auto n=normalize({-.31415927f*std::cos(u*6.2831853f+t*3),0,1});v[i]={u,w,z,n.x,n.y,n.z};}return v;}
int main(int argc,char** argv){using namespace im::data_video;const auto count=argc>1?static_cast<std::uint32_t>(std::stoul(argv[1])):30;if(!count)return 2;std::vector<DataVideoFrame> frames;try{for(std::uint32_t i=0;i<count;++i)frames.push_back(pack_frame(sample(i),i));}catch(const std::exception& e){std::fprintf(stderr,"pack failed: %s\n",e.what());return 1;}if(!write_pgm_sequence("data_video_frames",frames)||!write_metadata_json("data_video_frames/data_video.json",frames)){std::fprintf(stderr,"write failed\n");return 1;}std::vector<std::uint8_t> y;if(!read_pgm_y("data_video_frames/frame_000000.pgm",y))return 1;const auto a=sample(0),b=decode_frame(y,frames[0].vertex_count,frames[0].range);float max_pos=0,max_angle=0;for(std::size_t i=0;i<a.size();++i){max_pos=std::max(max_pos,std::max(std::fabs(a[i].x-b[i].x),std::max(std::fabs(a[i].y-b[i].y),std::fabs(a[i].z-b[i].z))));const float d=std::max(-1.0f,std::min(1.0f,a[i].nx*b[i].nx+a[i].ny*b[i].ny+a[i].nz*b[i].nz));max_angle=std::max(max_angle,std::acos(d)*57.2957795f);}std::printf("Wrote %u frames. Pre-encode max position error %.8f; max normal error %.5f degrees\n",count,max_pos,max_angle);return 0;}
