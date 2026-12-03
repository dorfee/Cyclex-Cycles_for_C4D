// SPDX-License-Identifier: GPL-3.0-or-later
// Included after delta LE/math helpers. Portable native Cycles Hair geometry.
namespace curves {
constexpr unsigned kVersion=2,kHeader=24,kMaxCurves=4194304,kMaxKeys=16777216;
constexpr U64 kBudget=512ull*1024*1024;
// attrs bits (header word 4): optional per-strand data appended after the key block.
constexpr unsigned kAttrUv=1,kAttrColor=2,kAttrMask=kAttrUv|kAttrColor;
enum Field:unsigned { Present=0,Geometry=1,Material=2,Transform=3,Properties=4 };
inline bool HasCapability(const char* p,unsigned n)
{
 const char token[]="CurveDesc=2";
 for(unsigned i=0;i+sizeof(token)-1<=n;++i)
  if((!i||p[i-1]==' ')&&!memcmp(p+i,token,sizeof(token)-1)&&
     (i+sizeof(token)-1==n||p[i+sizeof(token)-1]==' '))return true;
 return false;
}
inline U64 PayloadSize(unsigned count,unsigned keys,unsigned attrs)
{
 return U64(kHeader)+U64(count)*4+U64(keys)*16+((attrs&kAttrUv)?U64(count)*8:0)+((attrs&kAttrColor)?U64(keys)*16:0);
}
// Header version/curves/keys/shape/attrs/reserved, first-key U32[curves], interleaved
// Float32 local XYZ + radius (metres)[keys], then optional Float32 U,V[curves] (root UV)
// and linear Float32 RGBA[keys] (per-key strand colour + opacity 0..1). No SDK/Cycles structs.
inline bool Valid(const unsigned char* p,unsigned n)
{
 if(!p||n<kHeader||R32(p)!=kVersion||R32(p+12)>2||(R32(p+16)&~kAttrMask)||R32(p+20))return false;
 const unsigned count=R32(p+4),keys=R32(p+8),attrs=R32(p+16);
 if(!count||count>kMaxCurves||keys>kMaxKeys||keys<U64(count)*2||
    PayloadSize(count,keys,attrs)!=n||n>kBudget)return false;
 const auto* starts=p+kHeader;const auto* values=starts+count*4;
 for(unsigned c=0;c<count;++c) {
  const unsigned first=R32(starts+c*4),end=c+1<count?R32(starts+c*4+4):keys;
  if((!c&&first)||first>=keys||end>keys||end<first||end-first<2)return false;
  bool radius=false,nonzero=false;
  for(unsigned k=first;k<end;++k) {
   const auto* v=values+k*16;
   for(unsigned axis=0;axis<4;++axis)if(!Finite(RF(v+axis*4)))return false;
   if(RF(v+12)<0||RF(v+12)>1e6f)return false;
   radius=radius||RF(v+12)>0;
   if(k>first)nonzero=nonzero||RF(v)!=RF(v-16)||RF(v+4)!=RF(v-12)||RF(v+8)!=RF(v-8);
  }
  if(!radius||!nonzero)return false;
 }
 const auto* extra=values+U64(keys)*16;
 if(attrs&kAttrUv){for(unsigned i=0;i<count*2;++i)if(!Finite(RF(extra+i*4)))return false;extra+=count*8;}

 if(attrs&kAttrColor)for(unsigned i=0;i<keys*4;++i){const float v=RF(extra+i*4);if(!Finite(v)||v<0||v>(i%4==3?1.f:1e6f))return false;}
 return true;
}
}
