// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside delta, after byte/float helpers. Existing fields 0..11 retained.
namespace lighting
{
constexpr unsigned kVersion=1,kField=12,kImage=13,kIes=14,kBytes=48,kMaxPath=32768;
enum Type:unsigned {Point=0,Rectangle=1,Ellipse=2,Spot=3,Sun=4,Dome=5};
enum Flag:unsigned {CastShadow=1,Mis=2,Caustics=4,Normalize=8,Portal=16,Flip=32};
inline bool Valid(const unsigned char *p,unsigned n)
{
 if(!p || n!=kBytes || R32(p)!=kVersion || (R32(p+4)&~63u) || R32(p+8)>1024 ||
    R32(p+12)>1 || R32(p+16)>2 || R32(p+36) || R32(p+40) || R32(p+44))return false;
 return Finite(RF(p+20)) && RF(p+20)>0 && RF(p+20)<=3.14159265f &&
  Finite(RF(p+24)) && RF(p+24)>=0 && RF(p+24)<=1 &&
  Finite(RF(p+28)) && RF(p+28)>=0 && RF(p+28)<=3.14159265f &&
  Finite(RF(p+32)) && RF(p+32)>=0 && RF(p+32)<=1e9;
}
inline bool ValidPath(const unsigned char *p,unsigned n)
{
 if(!p || !n || n>kMaxPath || p[n-1])return false;
 for(unsigned i=0;i+1<n;++i)if(!p[i])return false;
 return true;
}
inline bool HasCapability(const char *p,unsigned n)
{
 const char token[]="LightDesc=1";
 for(unsigned i=0;i+sizeof(token)-1<=n;++i)
  if((!i || p[i-1]==' ') && !memcmp(p+i,token,sizeof(token)-1) &&
      (i+sizeof(token)-1==n || p[i+sizeof(token)-1]==' '))return true;
 return false;
}
}
