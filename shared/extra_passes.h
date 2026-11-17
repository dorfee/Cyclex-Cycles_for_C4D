// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "scene_delta_wire.h"
// Light Group and Puzzle Matte passes. They follow the catalog AOV planes of frame format 3
// (render_settings.h): first one RGB plane per light group, then one RGB plane per puzzle matte,
// 3 floats per pixel each, top-down. No SDK/STL types; explicit little-endian wire.
namespace cinecycles::extra {
// Settings kind, id 1, this field: version, group count, matte count, group hashes, matte R/G/B IDs.
constexpr unsigned kField=5,kVersion=1,kMaxLightGroups=32,kMaxMattes=8,kMaxPassId=32767;
// Cryptomatte Object layers used to resolve puzzle mattes (2 ID/weight pairs per layer = 6 ranks).
constexpr unsigned kCryptoLayers=3;
// Object field 8 / Light field 16: light group hash (0 = no group).
constexpr unsigned kObjectField=8,kLightField=16;
struct Spec {
 unsigned groups=0,group[kMaxLightGroups]{}; // sorted ascending, unique, non-zero
 unsigned mattes=0,ids[kMaxMattes][3]{};      // Pass Index per R/G/B channel, 0 = channel unused
};
inline unsigned Planes(const Spec& s){return s.groups+s.mattes;}
inline unsigned Channels(const Spec& s){return 3*Planes(s);}
inline unsigned Bytes(const Spec& s){return 12+4*s.groups+12*s.mattes;}
inline bool Empty(const Spec& s){return !s.groups&&!s.mattes;}
inline bool Same(const Spec& a,const Spec& b){
 if(a.groups!=b.groups||a.mattes!=b.mattes)return false;
 for(unsigned i=0;i<a.groups;++i)if(a.group[i]!=b.group[i])return false;
 for(unsigned i=0;i<a.mattes;++i)for(unsigned c=0;c<3;++c)if(a.ids[i][c]!=b.ids[i][c])return false;
 return true;
}
inline bool Valid(const Spec& s){
 if(s.groups>kMaxLightGroups||s.mattes>kMaxMattes)return false;
 for(unsigned i=0;i<s.groups;++i)if(!s.group[i]||(i&&s.group[i]<=s.group[i-1]))return false;
 for(unsigned i=0;i<s.mattes;++i)for(unsigned c=0;c<3;++c)if(s.ids[i][c]>kMaxPassId)return false;
 return true;
}
inline bool Encode(const Spec& s,unsigned char* p,unsigned n){
 if(!p||!Valid(s)||n!=Bytes(s))return false;
 delta::W32(p,kVersion);delta::W32(p+4,s.groups);delta::W32(p+8,s.mattes);
 unsigned o=12;for(unsigned i=0;i<s.groups;++i,o+=4)delta::W32(p+o,s.group[i]);
 for(unsigned i=0;i<s.mattes;++i)for(unsigned c=0;c<3;++c,o+=4)delta::W32(p+o,s.ids[i][c]);
 return true;
}
inline bool Decode(const unsigned char* p,unsigned n,Spec& s){
 if(!p||n<12||delta::R32(p)!=kVersion)return false;
 s={};s.groups=delta::R32(p+4);s.mattes=delta::R32(p+8);
 if(s.groups>kMaxLightGroups||s.mattes>kMaxMattes||n!=Bytes(s))return false;
 unsigned o=12;for(unsigned i=0;i<s.groups;++i,o+=4)s.group[i]=delta::R32(p+o);
 for(unsigned i=0;i<s.mattes;++i)for(unsigned c=0;c<3;++c,o+=4)s.ids[i][c]=delta::R32(p+o);
 return Valid(s);
}
// Stable light group key of a UTF-8 name (FNV-1a 32; never 0). Names stay on the host.
inline unsigned NameHash(const unsigned char* utf8,unsigned n){
 unsigned h=2166136261u;for(unsigned i=0;i<n;++i)h=(h^utf8[i])*16777619u;return h?h:1u;
}
}
