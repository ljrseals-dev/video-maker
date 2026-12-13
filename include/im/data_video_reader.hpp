// Unrealistic Video Maker — PGM Y-plane reader.
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License.
#pragma once
#include "im/data_video_packer.hpp"
#include <cctype>
#include <filesystem>
#include <fstream>
#include <string>
namespace im::data_video {
inline bool pgm_token(std::istream& in,std::string& t){t.clear();char c;while(in.get(c)){if(c=='#'){std::string s;std::getline(in,s);continue;}if(!std::isspace(static_cast<unsigned char>(c))){t.push_back(c);break;}}while(in.get(c)){if(std::isspace(static_cast<unsigned char>(c)))break;if(c=='#'){std::string s;std::getline(in,s);break;}t.push_back(c);}return !t.empty();}
inline bool read_pgm_y(const std::filesystem::path& p,std::vector<std::uint8_t>& pixels){std::ifstream in(p,std::ios::binary);if(!in)return false;std::string m,w,h,max;if(!pgm_token(in,m)||!pgm_token(in,w)||!pgm_token(in,h)||!pgm_token(in,max)||m!="P5")return false;try{if(std::stoul(w)!=frame_width||std::stoul(h)!=frame_height||std::stoul(max)!=255)return false;}catch(...){return false;}std::vector<std::uint8_t> tmp(std::size_t(frame_width)*frame_height);in.read(reinterpret_cast<char*>(tmp.data()),static_cast<std::streamsize>(tmp.size()));if(in.gcount()!=static_cast<std::streamsize>(tmp.size()))return false;pixels.swap(tmp);return true;}
inline std::vector<VertexSample> decode_frame(const std::vector<std::uint8_t>& y,std::uint32_t n,const PositionRange& r){return unpack_frame(y,n,r);}
} // namespace im::data_video
