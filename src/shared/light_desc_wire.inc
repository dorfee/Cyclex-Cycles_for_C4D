// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside delta, after byte/float helpers. Existing fields 0..11 retained.
namespace lighting
{
constexpr unsigned kVersion=1,kField=12,kImage=13,kIes=14,kBytes=48,kMaxPath=32768;
enum Type:unsigned {Point=0,Rectangle=1,Ellipse=2,Spot=3,Sun=4,Dome=5};
enum Flag:unsigned {CastShadow=1,Mis=2,Caustics=4,Normalize=8,Portal=16,Flip=32,
 // With Portal: the window also emits the World it looks at, times the light strength
 // (each unit of Multiplier adds the Dome's own contribution). Without it the portal
 // only guides World sampling and adds no light.
 PortalEmits=64};
// Distance falloff of the emission (Cinema light Falloff as Redshift renders it), bytes 36/40:
// Physical = Cycles inverse square (0, the value of the former reserved word);
// Constant = no distance falloff (Cycles Light Falloff "Constant");
// Linear = Constant * max(0, 1 - distance / radius), radius in metres at byte 40 (> 0).
enum Falloff:unsigned {Physical=0,Constant=1,Linear=2};
inline bool Valid(const unsigned char *p,unsigned n)
{
 if(!p || n!=kBytes || R32(p)!=kVersion || (R32(p+4)&~127u) || R32(p+8)>1024 ||
    R32(p+12)>1 || R32(p+16)>2 || R32(p+36)>Linear || R32(p+44))return false;
 if(!Finite(RF(p+40)) || RF(p+40)<0 || RF(p+40)>1e9 || (R32(p+36)==Linear && !(RF(p+40)>0)))return false;
 return Finite(RF(p+20)) && RF(p+20)>0 && RF(p+20)<=3.14159265f &&
  Finite(RF(p+24)) && RF(p+24)>=0 && RF(p+24)<=1 &&
  Finite(RF(p+28)) && RF(p+28)>=0 && RF(p+28)<=3.14159265f &&
  Finite(RF(p+32)) && RF(p+32)>=0 && RF(p+32)<=1e9;
}
// Light field kSky, sent with every extended light; with Enabled (Dome only) a Cycles Sky Texture replaces the Dome
// image in World. Layout, little endian, 48 bytes:
//  0 version=1 | 4 model (SkyModel) | 8 flags (SkyFlag) | 12 turbidity | 16 ground albedo
// 20 ozone | 24 sun size (rad) | 28 sun disc intensity | 32..40 unit direction toward the
// sun in source world space (the same space as Light fields 5..7) | 44 reserved 0.
constexpr unsigned kSky=15,kSkyBytes=48,kSkyVersion=1;
enum SkyModel:unsigned {Hosek=0,Preetham=1,MultipleScattering=2};
enum SkyFlag:unsigned {SunDisc=1,Enabled=2};
inline bool ValidSky(const unsigned char *p,unsigned n)
{
 if(!p || n!=kSkyBytes || R32(p)!=kSkyVersion || R32(p+4)>MultipleScattering || (R32(p+8)&~3u) || R32(p+44))return false;
 for(unsigned o=12;o<44;o+=4)if(!Finite(RF(p+o)))return false;
 const float x=RF(p+32),y=RF(p+36),z=RF(p+40),length=x*x+y*y+z*z;
 return RF(p+12)>=1 && RF(p+12)<=10 && RF(p+16)>=0 && RF(p+16)<=1 && RF(p+20)>=0 && RF(p+20)<=10 &&
  RF(p+24)>=0 && RF(p+24)<=1.6f && RF(p+28)>=0 && RF(p+28)<=1e6f && length>0.98f && length<1.02f;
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
