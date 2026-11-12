// SPDX-License-Identifier: GPL-3.0-or-later
// Included after delta LE/math helpers. Portable volume grids (V2): Cinema VolumeObject grids as
// NanoVDB buffers (VolumeToolsInterface::GetNanoVDBCopy), rendered by the pinned Cycles
// VDBImageLoader. No SDK/OpenVDB/NanoVDB structs cross this boundary; worker parses NanoVDB.
namespace volumes {
constexpr unsigned kVersion=1,kHeader=16,kRecord=128,kMaxGrids=64,kNameBytes=40;
// NanoVDB GridData alone is 672 bytes; anything shorter cannot be a grid.
constexpr unsigned kMinGridBytes=672;
// One entity may be up to the mailbox revision chunk; all volumes share the same bound.
constexpr U64 kBudget=256ull*1024*1024;
enum Field:unsigned { Present=0,Geometry=1,Material=2,Transform=3,Properties=4,Settings=5 };
// Settings 16B: step size Float32 metres (0 = automatic from voxel size), clipping Float32 0..1
// (VDBImageLoader), object space U32 0|1 (step scales with the object), reserved0.
inline bool ValidSettings(const unsigned char* p,unsigned n)
{
 return p&&n==16&&Finite(RF(p))&&RF(p)>=0&&RF(p)<=1e6f&&Finite(RF(p+4))&&RF(p+4)>=0&&RF(p+4)<=1&&R32(p+8)<=1&&!R32(p+12);
}
inline bool HasCapability(const char* p,unsigned n)
{
 const char token[]="VolumeDesc=1";
 for(unsigned i=0;i+sizeof(token)-1<=n;++i)
  if((!i||p[i-1]==' ')&&!memcmp(p+i,token,sizeof(token)-1)&&
     (i+sizeof(token)-1==n||p[i+sizeof(token)-1]==' '))return true;
 return false;
}
// Header: version/grid_count/reserved0/reserved0 U32. Then per grid a 128-byte record followed by
// its NanoVDB bytes:
//  +0 nano_bytes U32 (multiple of 4), +4 channels U32 (1 scalar, 3 vector), +8 reserved0, +12 reserved0,
//  +16 Float32 3x4 row-major matrix grid space -> entity local (rotation/scale unitless,
//      translation in metres; grid coordinates are Cinema units and get the 0.01 scale in the worker),
//  +64 Float32 Cinema world bounding box of the grid min XYZ, max XYZ (Cinema units, grid space),
//  +88 grid name, UTF-8 without NUL inside, NUL padded to 40 bytes (1..39 bytes), unique per entity.
inline bool ValidName(const unsigned char* p)
{
 unsigned length=0;while(length<kNameBytes&&p[length])++length;
 if(!length||length>=kNameBytes)return false;
 for(unsigned i=length;i<kNameBytes;++i)if(p[i])return false;
 for(unsigned i=0;i<length;++i)if(p[i]<0x20||p[i]==0x7f)return false;
 return true;
}
inline bool Valid(const unsigned char* p,unsigned n)
{
 if(!p||n<kHeader||U64(n)>kBudget||R32(p)!=kVersion||R32(p+8)||R32(p+12))return false;
 const unsigned count=R32(p+4);
 if(!count||count>kMaxGrids)return false;
 U64 cursor=kHeader;
 for(unsigned g=0;g<count;++g) {
  if(U64(n)-cursor<kRecord)return false;
  const auto* r=p+cursor;const unsigned bytes=R32(r),channels=R32(r+4);
  if(bytes<kMinGridBytes||bytes%4||(channels!=1&&channels!=3)||R32(r+8)||R32(r+12))return false;
  for(unsigned i=0;i<12;++i)if(!Finite(RF(r+16+i*4)))return false;
  for(unsigned i=0;i<6;++i)if(!Finite(RF(r+64+i*4),1e12f))return false;
  for(unsigned axis=0;axis<3;++axis)if(RF(r+64+axis*4)>RF(r+76+axis*4))return false;
  if(!ValidName(r+88))return false;
  for(U64 other=kHeader;other<cursor;other+=kRecord+R32(p+other))
   if(!memcmp(p+other+88,r+88,kNameBytes))return false;
  cursor+=kRecord;
  if(U64(n)-cursor<bytes||memcmp(p+cursor,"NanoVDB",7))return false;
  cursor+=bytes;
 }
 return cursor==n;
}
}
