// Unrealistic Video Maker — PGM writer and per-frame metadata sidecar.
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License.
#pragma once
#include "im/data_video_packer.hpp"
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
namespace im::data_video {
inline bool write_pgm_y(const std::filesystem::path& p,const DataVideoFrame& f){if(f.y_plane.size()!=std::size_t(frame_width)*frame_height)return false;std::ofstream o(p,std::ios::binary);if(!o)return false;o<<"P5\n"<<frame_width<<" "<<frame_height<<"\n255\n";o.write(reinterpret_cast<const char*>(f.y_plane.data()),static_cast<std::streamsize>(f.y_plane.size()));return bool(o);}
inline bool write_pgm_sequence(const std::filesystem::path& dir,const std::vector<DataVideoFrame>& fs){std::error_code ec;std::filesystem::create_directories(dir,ec);if(ec)return false;for(const auto& f:fs){std::ostringstream n;n<<"frame_"<<std::setw(6)<<std::setfill('0')<<f.frame_index<<".pgm";if(!write_pgm_y(dir/n.str(),f))return false;}return true;}
inline bool write_metadata_json(const std::filesystem::path& p,const std::vector<DataVideoFrame>& fs){std::ofstream o(p);if(!o||fs.empty())return false;o<<std::setprecision(std::numeric_limits<float>::max_digits10)<<"{\n  \"format\": \"im-data-video-v1\",\n  \"width\": "<<frame_width<<",\n  \"height\": "<<frame_height<<",\n  \"range\": [16,235],\n  \"frames\": [\n";for(std::size_t i=0;i<fs.size();++i){const auto& f=fs[i];const auto& r=f.range;o<<"    {\"index\":"<<f.frame_index<<",\"vertices\":"<<f.vertex_count<<",\"bounds\":["<<r.min_x<<","<<r.max_x<<","<<r.min_y<<","<<r.max_y<<","<<r.min_z<<","<<r.max_z<<"]}"<<(i+1==fs.size()?"":",")<<"\n";}o<<"  ]\n}\n";return bool(o);}
} // namespace im::data_video
