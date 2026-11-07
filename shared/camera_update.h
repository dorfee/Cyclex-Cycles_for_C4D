// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <string.h>
#include "gpu_backend.h"

// Fixed wire values shared by the SDK adapter and native worker. No STL/SDK
// types, pointers or native struct dumps cross this interface.
namespace cinecycles::camera_wire {
static_assert(sizeof(unsigned)==4 && sizeof(unsigned long long)==8 && sizeof(float)==4);
inline constexpr unsigned kFeature = 1u << 11;
inline constexpr unsigned kMessage = 12;
inline constexpr unsigned kSize = 96, kValuesSize = 56;
inline constexpr unsigned kRevision = 0, kWidth = 8, kHeight = 12, kSamples = 16, kDevice = 20;
inline constexpr unsigned kBaseRevision = 24, kVersion = 32, kFlags = 36;
inline constexpr unsigned kMatrix = 40, kFov = 88, kProjection = 92;
inline constexpr unsigned kInteractive = 1, kFollowCameraLight = 2;
struct Update {
  unsigned long long revision = 0, base_revision = 0;
  unsigned width = 0, height = 0, samples = 0, device = 0, flags = 0;
  float matrix[12]{};
  float fov = 0;
  unsigned projection = 0;
};
inline unsigned Read32(const unsigned char* p) {
  return unsigned(p[0]) | (unsigned(p[1]) << 8) | (unsigned(p[2]) << 16) | (unsigned(p[3]) << 24);
}
inline unsigned long long Read64(const unsigned char* p) {
  return Read32(p) | (static_cast<unsigned long long>(Read32(p + 4)) << 32);
}
inline void Write32(unsigned char* p, unsigned v) {
  for (unsigned i=0;i<4;++i) p[i]=static_cast<unsigned char>(v >> (8*i));
}
inline void Write64(unsigned char* p, unsigned long long v) {
  Write32(p,unsigned(v)); Write32(p+4,unsigned(v>>32));
}
inline float ReadFloat(const unsigned char* p) {
  const unsigned bits=Read32(p); float value; memcpy(&value,&bits,4); return value;
}
inline void WriteFloat(unsigned char* p, float value) {
  unsigned bits; memcpy(&bits,&value,4); Write32(p,bits);
}
inline unsigned long long Fingerprint(const unsigned char* values) {
  unsigned long long hash=14695981039346656037ull;
  for (unsigned i=0;i<kValuesSize;++i) hash=(hash^values[i])*1099511628211ull;
  return hash;
}
inline bool ValidValues(const unsigned char* values) {
  double m[12];
  for (unsigned i=0;i<12;++i) {
    m[i]=ReadFloat(values+i*4);
    if (!(m[i]>=-1e9 && m[i]<=1e9)) return false;
  }
  const double determinant=m[0]*(m[5]*m[10]-m[6]*m[9])-
    m[1]*(m[4]*m[10]-m[6]*m[8])+m[2]*(m[4]*m[9]-m[5]*m[8]);
  const float fov=ReadFloat(values+48);
  return (determinant>1e-12 || determinant< -1e-12) &&
    fov>0 && fov<3.14159265f && Read32(values+52)<=1;
}
inline bool Decode(const unsigned char* bytes, unsigned size, Update& result) {
  if (!bytes || size!=kSize || Read32(bytes+kVersion)!=1 ||
      !ValidValues(bytes+kMatrix)) return false;
  Update value;
  value.revision=Read64(bytes+kRevision); value.base_revision=Read64(bytes+kBaseRevision);
  value.width=Read32(bytes+kWidth); value.height=Read32(bytes+kHeight);
  value.samples=Read32(bytes+kSamples); value.device=Read32(bytes+kDevice);
  value.flags=Read32(bytes+kFlags);
  if (!value.revision || !value.base_revision || value.revision<=value.base_revision ||
      !value.width || !value.height || static_cast<unsigned long long>(value.width)*value.height>16777216 ||
      !value.samples || value.samples>1048576 || value.device>cinecycles::backend::kMetal || (value.flags&~3u)) return false;
  for (unsigned i=0;i<12;++i) value.matrix[i]=ReadFloat(bytes+kMatrix+4*i);
  value.fov=ReadFloat(bytes+kFov); value.projection=Read32(bytes+kProjection);
  result=value; return true;
}
inline void Encode(unsigned char (&bytes)[kSize], unsigned long long revision,
  unsigned long long base, unsigned width, unsigned height, unsigned samples,
  unsigned device, unsigned flags, const unsigned char (&values)[kValuesSize]) {
  memset(bytes,0,kSize);
  Write64(bytes+kRevision,revision); Write64(bytes+kBaseRevision,base);
  Write32(bytes+kWidth,width); Write32(bytes+kHeight,height);
  Write32(bytes+kSamples,samples); Write32(bytes+kDevice,device);
  Write32(bytes+kVersion,1); Write32(bytes+kFlags,flags);
  memcpy(bytes+kMatrix,values,kValuesSize);
}
}
