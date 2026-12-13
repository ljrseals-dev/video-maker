// Unrealistic Video Maker — octahedral normal encoding
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License.
#pragma once
#include <array>
#include <cmath>
#include <stdexcept>
namespace im::data_video {
struct Vec3 { float x,y,z; };
inline Vec3 normalize(Vec3 n) {
 const float l2=n.x*n.x+n.y*n.y+n.z*n.z;
 if(!std::isfinite(l2)||l2<=1.0e-20f) throw std::invalid_argument("normal must be finite and non-zero");
 const float k=1.0f/std::sqrt(l2); return {n.x*k,n.y*k,n.z*k};
}
inline std::array<float,2> oct_encode(Vec3 input) {
 const Vec3 n=normalize(input); const float d=std::fabs(n.x)+std::fabs(n.y)+std::fabs(n.z);
 float x=n.x/d,y=n.y/d;
 if(n.z<0){const float ox=(1-std::fabs(y))*(x<0?-1.0f:1.0f);const float oy=(1-std::fabs(x))*(y<0?-1.0f:1.0f);x=ox;y=oy;}
 return {{x,y}};
}
inline Vec3 oct_decode(float x,float y) {
 if(!std::isfinite(x)||!std::isfinite(y)) throw std::invalid_argument("oct coordinates must be finite");
 Vec3 n{x,y,1-std::fabs(x)-std::fabs(y)};
 if(n.z<0){const float ox=(1-std::fabs(n.y))*(n.x<0?-1.0f:1.0f);const float oy=(1-std::fabs(n.x))*(n.y<0?-1.0f:1.0f);n.x=ox;n.y=oy;}
 return normalize(n);
}
} // namespace im::data_video
