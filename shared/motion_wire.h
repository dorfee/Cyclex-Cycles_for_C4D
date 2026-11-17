// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "scene_delta_wire.h"
// Motion blur / motion vector samples. The plugin evaluates the document at N (odd) times
// spread uniformly over the shutter (Cycles Object::motion_time order, centre = N/2) and sends:
//  - transforms: N * 48-byte matrices (same layout as Object field 1) for Object field 9,
//    Particle field 16, Curves/Volumes field 17 and Camera field 7;
//  - deformation: Mesh field 6 = version, N, point count, 0, then N * points * Float32 XYZ.
// Entities without a field have no motion. No SDK/STL types; explicit little-endian wire.
namespace cinecycles::motion {
constexpr unsigned kVersion=1,kMinSamples=3,kMaxSamples=15,kHeader=16;
constexpr unsigned kObjectField=9,kParticleField=16,kGeometryField=17,kCameraField=7,kMeshField=6; // Mesh 4/5 = material binding map/meta
inline bool IsField(unsigned kind,unsigned field){
 return (kind==delta::Object&&field==kObjectField)||(kind==delta::Particle&&field==kParticleField)||
  ((kind==delta::Curves||kind==delta::Volumes)&&field==kGeometryField)||(kind==delta::Camera&&field==kCameraField)||
  (kind==delta::Mesh&&field==kMeshField);
}
inline bool ValidSamples(unsigned n){return n>=kMinSamples&&n<=kMaxSamples&&(n&1);}
inline bool ValidTransforms(const unsigned char* p,unsigned n){
 if(!p||!n||n%48||!ValidSamples(n/48))return false;
 for(unsigned o=0;o<n;o+=48)if(!delta::ValidScalar({1,delta::Object,1},p+o,48))return false;
 return true;
}
inline bool ValidMesh(const unsigned char* p,unsigned n){
 if(!p||n<kHeader||delta::R32(p)!=kVersion||!ValidSamples(delta::R32(p+4))||delta::R32(p+12))return false;
 const unsigned samples=delta::R32(p+4),points=delta::R32(p+8);
 if(!points||delta::U64(kHeader)+delta::U64(samples)*points*12!=n)return false;
 for(unsigned o=kHeader;o<n;o+=4)if(!delta::Finite(delta::RF(p+o)))return false;
 return true;
}
inline bool Valid(unsigned kind,const unsigned char* p,unsigned n){
 return kind==delta::Mesh?ValidMesh(p,n):ValidTransforms(p,n);
}
// Sample k of N in shutter units (-0.5 .. +0.5), as Cycles Object/Geometry::motion_time()*0.5.
inline float SampleOffset(unsigned k,unsigned n){return n>1?float(k)/float(n-1)-0.5f:0.0f;}
}
