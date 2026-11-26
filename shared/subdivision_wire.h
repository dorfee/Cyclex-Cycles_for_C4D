// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "scene_delta_wire.h"
// G3b Cycles subdivision (adaptive dicing) of one mesh: Mesh field 7, present only when the
// object's Cyclex tag enables Subdivision. Mesh field 1 stays the triangulated surface; this
// field maps every triangle back to its source C4D polygon so the worker rebuilds the
// quads/triangles as Cycles subdivision faces (no SDK types, explicit little-endian wire).
//   header (40 bytes): version 1, triangle count, type (1 Linear "Simple", 2 Catmull-Clark),
//     adaptive space (0 Pixel, 1 Object), boundary smooth (0 Keep Corners, 1 All),
//     UV smooth (0 None, 1 Keep Corners, 2 Keep Corners+Junctions, 3 Keep Corners+Junctions+Concave,
//     4 Keep Boundaries, 5 All), f32 dicing scale (x render Dicing Rate, Pixel space),
//     f32 object dicing rate (edge length in worker metres, Object space), 2 reserved zero words;
//   then per triangle (Mesh field 1 order): u32 source polygon, u8 polygon corners 0..3 of the
//     emitted triangle corners, u8 zero.
// Type 0 is "Off": a 40-byte header with every other word zero and no records. Fields cannot be
// deleted on the wire, so switching Subdivision off publishes this tombstone.
// The render settings Dicing Rate / Offscreen Dicing Scale / Max Subdivisions apply to all meshes.
namespace cinecycles::delta::subdivision {
constexpr unsigned kField=7,kVersion=1,kHeader=40,kRecord=8;
enum Type : unsigned { Linear=1, CatmullClark=2 };
inline bool Valid(const unsigned char* p,unsigned n){
 if(!p||n<kHeader||R32(p)!=kVersion)return false;
 if(!R32(p+8)){for(unsigned i=4;i<kHeader;i+=4)if(R32(p+i))return false;return n==kHeader;} // Off
 if(!R32(p+4)||U64(kHeader)+U64(R32(p+4))*kRecord!=n)return false;
 if(R32(p+8)<Linear||R32(p+8)>CatmullClark||R32(p+12)>1||R32(p+16)>1||R32(p+20)>5||R32(p+32)||R32(p+36))return false;
 const float scale=RF(p+24),rate=RF(p+28);
 if(!Finite(scale)||scale<0.01f||scale>1000.0f||!Finite(rate)||rate<1.0e-6f||rate>1.0e6f)return false;
 for(unsigned t=0;t<R32(p+4);++t){
  const unsigned char* r=p+kHeader+t*kRecord;
  if(r[4]>3||r[5]>3||r[6]>3||r[7]||r[4]==r[5]||r[4]==r[6]||r[5]==r[6])return false;
 }
 return true;
}
inline bool Enabled(const unsigned char* p){return R32(p+8)!=0;}
} // namespace cinecycles::delta::subdivision
