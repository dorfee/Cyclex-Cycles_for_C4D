// SPDX-License-Identifier: GPL-3.0-or-later
// Public SDK native/RS parameter adapter, no private RS structures or graph reads.
#pragma once
#include "c4d.h"
#include "olight.h"
#include "orslight.h"
#include "drsfile.h"
#include "lux_parameter_access.h"
#include "../res/description/tcclight.h"
namespace cinecycles
{
// SDK enums can be LONG or LLONG; never use GetInt32 on an Int64 GeData.
inline cinema::Int32 LightInteger(cinema::C4DAtom& object,cinema::Int32 id,cinema::Int32 fallback=0)
{
 using namespace cinema;
 GeData value;
 if(!object.GetParameter(CreateDescID(DescLevel(id)),value,DESCFLAGS_GET::NONE))return fallback;
 if(value.GetType()==DA_LONG)return value.GetInt32();
 if(value.GetType()==DA_LLONG)
 {
  const Int64 number=value.GetInt64();
  if(number>=(-2147483647LL-1) && number<=2147483647LL)return Int32(number);
 }
 return fallback;
}
// Blackbody color in linear Rec.709, normalized to unit Rec.709 luminance so a color
// temperature changes hue only (RS Color Mode Temperature does not change energy).
// Fit coefficients from Cycles svm_math_blackbody_color_rec709 / kernel/tables.h
// (Apache-2.0, see licenses/PROVENANCE.md).
inline cinema::Vector KelvinRec709(cinema::Float kelvin)
{
 using namespace cinema;
 static const Float r[7][3]={{1.61919106e+03,-2.05010916e-03,5.02995757e+00},{2.48845471e+03,-1.11330907e-03,3.22621544e+00},
  {3.34143193e+03,-4.86551192e-04,1.76486769e+00},{4.09461742e+03,-1.27446582e-04,7.25731635e-01},
  {4.67028036e+03,2.91258199e-05,1.26703442e-01},{4.59509185e+03,2.87495649e-05,1.50345020e-01},
  {3.78717450e+03,9.35907826e-06,3.99075871e-01}};
 static const Float g[7][3]={{-4.88999748e+02,6.04330754e-04,-7.55807526e-02},{-7.55994277e+02,3.16730098e-04,4.78306139e-01},
  {-1.02363977e+03,1.20223470e-04,9.36662319e-01},{-1.26571316e+03,4.87340896e-06,1.27054498e+00},
  {-1.42529332e+03,-4.01150431e-05,1.43972784e+00},{-1.17554822e+03,-2.16378048e-05,1.30408023e+00},
  {-5.00799571e+02,-4.59832026e-06,1.09098763e+00}};
 static const Float b[7][4]={{5.96945309e-11,-4.85742887e-08,-9.70622247e-05,-4.07936148e-03},
  {2.40430366e-11,5.55021075e-08,-1.98503712e-04,2.89312858e-02},{-1.40949732e-11,1.89878968e-07,-3.56632824e-04,9.10767778e-02},
  {-3.61460868e-11,2.84822009e-07,-4.93211319e-04,1.56723440e-01},{-1.97075738e-11,1.75359352e-07,-2.50542825e-04,-2.22783266e-02},
  {-1.61997957e-13,-1.64216008e-08,3.86216271e-04,-7.38077418e-01},{6.72650283e-13,-2.73078809e-08,4.24098264e-04,-7.52335691e-01}};
 Vector c;
 if(!(kelvin==kelvin))kelvin=6500;
 if(kelvin>=12000)c=Vector(0.8262954810464208,0.9945080501520986,1.566307710274283);
 else if(kelvin<800)c=Vector(5.413294490189271,-0.20319390035873933,-0.0822535242887164);
 else
 {
  const Int i=kelvin>=6365?6:kelvin>=3315?5:kelvin>=1902?4:kelvin>=1449?3:kelvin>=1167?2:kelvin>=965?1:0;
  const Float t=kelvin,inv=1.0/kelvin;
  c=Vector(r[i][0]*inv+r[i][1]*t+r[i][2],g[i][0]*inv+g[i][1]*t+g[i][2],((b[i][0]*t+b[i][1])*t+b[i][2])*t+b[i][3]);
 }
 c=Vector(Max(0.0,c.x),Max(0.0,c.y),Max(0.0,c.z));
 const Float luminance=0.2126*c.x+0.7152*c.y+0.0722*c.z;
 return luminance>1e-9?c/luminance:Vector(1);
}
// RS Color Mode: 0 Color, 1 Temperature, 2 Temperature and Color. Returns the linear
// Rec.709 tint to multiply the linearized color with, and whether Color is kept.
inline cinema::Bool RsLightTemperature(cinema::BaseObject *o,cinema::Vector& tint,cinema::Bool& keepColor)
{
 using namespace cinema;
 tint=Vector(1);keepColor=true;
 if(!o || !o->IsInstanceOf(Orslight))return false;
 const Int32 type=LightInteger(*o,REDSHIFT_LIGHT_TYPE);
 if(type==REDSHIFT_LIGHT_TYPE_DOME || type==REDSHIFT_LIGHT_TYPE_PHYSICALSUN || type==REDSHIFT_LIGHT_TYPE_PORTAL)return false;
 const Bool ies=type==REDSHIFT_LIGHT_TYPE_IES;
 const Int32 mode=LightInteger(*o,ies?REDSHIFT_LIGHT_IES_COLORMODE:REDSHIFT_LIGHT_PHYSICAL_COLORMODE,REDSHIFT_LIGHT_COLORMODE_COLOR);
 if(mode!=REDSHIFT_LIGHT_COLORMODE_TEMPERATURE && mode!=REDSHIFT_LIGHT_COLORMODE_TEMPERATURE_AND_COLOR)return false;
 tint=KelvinRec709(lux::Real(*o,ies?REDSHIFT_LIGHT_IES_TEMPERATURE:REDSHIFT_LIGHT_PHYSICAL_TEMPERATURE,6500));
 keepColor=mode==REDSHIFT_LIGHT_COLORMODE_TEMPERATURE_AND_COLOR;
 return true;
}
// RS Sun & Sky (Orssky) has no SDK description header; these are its public description IDs
// (read from the object description in Cinema 4D 2027 / RS 2026).
namespace rssky
{
enum : cinema::Int32 { Multiplier=10001, Turbidity=10003, Ozone=10004, GroundColor=10007, Direction=10011, Sun=10012,
 DiskIntensity=10013, DiskScale=10014, Background=10017, Model=10024, PositionMode=40008, CastShadow=40011,
 Camera=40018, Altitude=50015, Azimuth=50016 };
enum : cinema::Int32 { ModelHosek=0, ModelPreetham=1, ModelClearSky=2 };
enum : cinema::Int32 { PositionDirection=0, PositionWidget=1, PositionTimeLocation=2, PositionAltitudeAzimuth=3 };
}
inline cinema::Bool IsSceneLight(const cinema::BaseObject *o)
{return o && (o->IsInstanceOf(Olight)||o->IsInstanceOf(Orslight)||o->IsInstanceOf(Osky)||o->IsInstanceOf(Orssky));}
inline cinema::Int32 SourceLightType(cinema::BaseObject *o)
{
 using namespace cinema;
 if(o->IsInstanceOf(Osky)||o->IsInstanceOf(Orssky))return 5;
 if(o->IsInstanceOf(Orslight))
 {
  switch(LightInteger(*o,REDSHIFT_LIGHT_TYPE,-1))
  {
   case REDSHIFT_LIGHT_TYPE_PHYSICAL_POINT:case REDSHIFT_LIGHT_TYPE_IES:return 0;
   case REDSHIFT_LIGHT_TYPE_PHYSICAL_SPOT:return 3;
   case REDSHIFT_LIGHT_TYPE_PHYSICAL_INFINITE:case REDSHIFT_LIGHT_TYPE_PHYSICALSUN:return 4;
   case REDSHIFT_LIGHT_TYPE_DOME:return 5;
   case REDSHIFT_LIGHT_TYPE_PORTAL:return 1;
   case REDSHIFT_LIGHT_TYPE_PHYSICAL_AREA:
    switch(LightInteger(*o,REDSHIFT_LIGHT_PHYSICAL_AREA_GEOMETRY))
    {case REDSHIFT_LIGHT_AREA_GEOMETRY_RECTANGLE:return 1;case REDSHIFT_LIGHT_AREA_GEOMETRY_DISC:return 2;case REDSHIFT_LIGHT_AREA_GEOMETRY_SPHERE:return 0;default:return -1;}
    return -1; // SourceProcessor requires an explicit terminator for the outer case.
   default:return -1;
  }
 }
 switch(LightInteger(*o,LIGHT_TYPE,-1))
 {
  case LIGHT_TYPE_OMNI:case LIGHT_TYPE_PHOTOMETRIC:return 0;
  case LIGHT_TYPE_SPOT:case LIGHT_TYPE_SPOTRECT:return 3;
  case LIGHT_TYPE_DISTANT:case LIGHT_TYPE_PARALLEL:return 4;
  case LIGHT_TYPE_AREA:
   switch(LightInteger(*o,LIGHT_AREADETAILS_SHAPE))
   {case LIGHT_AREADETAILS_SHAPE_DISC:return 2;case LIGHT_AREADETAILS_SHAPE_RECTANGLE:return 1;case LIGHT_AREADETAILS_SHAPE_SPHERE:return 0;default:return -1;}
   return -1; // Explicit outer-case terminator for the SDK SourceProcessor.
  default:return -1;
 }
}
// RSFile compound (drsfile.h): the path is the REDSHIFT_FILE_PATH sub-channel. Python's
// light[id, REDSHIFT_FILE_PATH] works, but which DescLevel types RS accepts is not
// documented, so every public combination is tried. `trace` lists each attempt.
inline cinema::String LightFileParameter(cinema::C4DAtom *o,cinema::Int32 id,cinema::String *trace=nullptr)
{
 using namespace cinema;
 auto path=[](const GeData& v)->String
 {return v.GetType()==DA_FILENAME?v.GetFilename().GetString():v.GetType()==DA_STRING?v.GetString():String();};
 auto note=[&](const String& text){if(trace)*trace+=text;};
 GeData value;
 const Bool read=o->GetParameter(CreateDescID(DescLevel(id)),value,DESCFLAGS_GET::NONE);
 note(String("[")+String::IntToString(id)+String("] read=")+String::IntToString(Int32(read))+String(" datatype=")+String::IntToString(read?value.GetType():DA_NIL));
 if(!read)return String();
 const String direct=path(value);
 if(direct.IsPopulated()){note(String(" path=")+direct);return direct;}
 for(const Int32 top:{Int32(0),Int32(CUSTOMDATATYPE_RSFILE)})
  for(const Int32 dtype:{Int32(0),Int32(DTYPE_STRING),Int32(DTYPE_FILENAME)})
  {
   DescID sub;sub.PushId(DescLevel(id,top,0));sub.PushId(DescLevel(REDSHIFT_FILE_PATH,dtype,0));
   GeData item;
   const Bool ok=o->GetParameter(sub,item,DESCFLAGS_GET::NONE);
   const String text=ok?path(item):String();
   note(String(" | sub(")+String::IntToString(top)+String(",")+String::IntToString(dtype)+String(") read=")+String::IntToString(Int32(ok))+
    String(" datatype=")+String::IntToString(ok?item.GetType():DA_NIL)+(text.IsPopulated()?String(" path=")+text:String()));
   if(text.IsPopulated())return text;
  }
 return String();
}
struct LightEmission
{
 cinema::Vector color=cinema::Vector(1);
 // intensity is the source value as the user sees it (the Standard converter uses it);
 // cyclesScale converts it into `units` for Cycles (Cyclex reads intensity*cyclesScale).
 cinema::Float intensity=1,exposure=0,cyclesScale=1;
 cinema::Int32 units=0;
 cinema::Bool normalize=true;
 cinema::Bool unverifiedUnits=false;
 // Distance falloff, delta::lighting::Falloff values (0 Physical, 1 Constant, 2 Linear);
 // falloffRadius in scene units (cm), used by Linear.
 cinema::UInt32 falloff=0;
 cinema::Float falloffRadius=0;
};
// Redshift photometric constant: RS converts lumens to its radiometric scale with 683 lm/W
// (an Image-unit point light is 683 cd). Watt-based RS units first pass through the light's
// Lumens per Watt. Measured against RS renders, see docs/KNOWN_ISSUES.md (L7).
constexpr cinema::Float kRsLumensPerWatt=683.0;
inline LightEmission SourceLightEmission(cinema::BaseObject *o)
{
 using namespace cinema;
 LightEmission e;
 if(o->IsInstanceOf(Osky)){e.units=3;return e;}
 if(o->IsInstanceOf(Orssky)){e.intensity=lux::Real(*o,rssky::Multiplier,1);e.units=3;return e;}
 if(!o->IsInstanceOf(Orslight))
 {
  e.color=lux::Vector(*o,LIGHT_COLOR);e.intensity=lux::Real(*o,LIGHT_BRIGHTNESS,1);
  // Brightness as Redshift renders Cinema lights, measured 2026-12-03 (radial profiles on a
  // gray card, b = Brightness, d = distance, R = Falloff Radius):
  //  Distant: a Cycles Sun of pi*b.
  //  Omni/Spot: irradiance (10/pi)*b*cos for Falloff None; *(1-d/R) for Linear; Inverse
  //   Square, Inverse Square Clamped and Step all give the physical 1/d^2 with
  //   (10/pi)*b*(R[cm]/d[m])^2, i.e. a normalized Cycles point of 40*b*R[cm]^2 W.
  //   A Cycles point of S W with Constant falloff gives S/(4*pi)*cos, so S=40*b.
  //  Area: Inverse Square family = radiance b (Cycles un-normalized strength pi*b, R has no
  //   effect); None/Linear integrate cos*cos without 1/r^2 at radiance b/1000.
  constexpr Float pi=3.141592653589793;
  const Int32 type=LightInteger(*o,LIGHT_TYPE);
  const Int32 mode=LightInteger(*o,LIGHT_DETAILS_FALLOFF,LIGHT_DETAILS_FALLOFF_NONE);
  const Float radius=Max(0.0,lux::Real(*o,LIGHT_DETAILS_OUTERDISTANCE,500));
  const Bool none=mode==LIGHT_DETAILS_FALLOFF_NONE,linear=mode==LIGHT_DETAILS_FALLOFF_LINEAR;
  if(type==LIGHT_TYPE_DISTANT)e.cyclesScale=pi;
  else if(type==LIGHT_TYPE_OMNI || type==LIGHT_TYPE_SPOT || type==LIGHT_TYPE_SPOTRECT || type==LIGHT_TYPE_AREA)
  {
   const Bool area=type==LIGHT_TYPE_AREA;
   e.units=1;
   if(area)e.normalize=false;
   if(none || linear)
   {
    // Linear needs a positive radius; a zero radius (not measured in RS) falls back to None.
    e.falloff=linear && radius>0?2:1;e.falloffRadius=radius;
    e.cyclesScale=area?pi/1000:40;
   }
   else e.cyclesScale=area?pi:40*radius*radius;
  }
  return e;
 }
 const Int32 type=LightInteger(*o,REDSHIFT_LIGHT_TYPE);
 const Bool dome=type==REDSHIFT_LIGHT_TYPE_DOME,ies=type==REDSHIFT_LIGHT_TYPE_IES,
     sun=type==REDSHIFT_LIGHT_TYPE_PHYSICALSUN,portal=type==REDSHIFT_LIGHT_TYPE_PORTAL;
 e.color=lux::Vector(*o,dome?REDSHIFT_LIGHT_DOME_COLOR:ies?REDSHIFT_LIGHT_IES_COLOR:sun?REDSHIFT_LIGHT_PHYSICALSUN_TINT:portal?REDSHIFT_LIGHT_PORTAL_TINT_COLOR:REDSHIFT_LIGHT_PHYSICAL_COLOR);
 e.intensity=lux::Real(*o,dome?REDSHIFT_LIGHT_DOME_MULTIPLIER:ies?REDSHIFT_LIGHT_IES_MULTIPLIER:sun?REDSHIFT_LIGHT_PHYSICALSUN_MULTIPLIER:portal?REDSHIFT_LIGHT_PORTAL_MULTIPLIER:REDSHIFT_LIGHT_PHYSICAL_INTENSITY,1);
 e.exposure=lux::Real(*o,dome?REDSHIFT_LIGHT_DOME_EXPOSURE0:ies?REDSHIFT_LIGHT_IES_EXPOSURE:portal?REDSHIFT_LIGHT_PORTAL_EXPOSURE:REDSHIFT_LIGHT_PHYSICAL_EXPOSURE,0);
 e.units=(dome||sun)?3:1;
 // RS keeps Area-only parameters (Normalize) on every light type: never read them for
 // other shapes. A Cycles Sun or Point/Spot is always normalized here.
 e.normalize=true;
 if(sun)
 {
  // RS Physical Sun without an RS Sky, measured 2026-12-05 (gray card, sun elevations 30/60/90):
  // normal irradiance per Multiplier = K * exp(-tau*(m-1)) per RGB channel, m = 1/sin(elevation).
  // Valid for the RS defaults (Turbidity 2, Ozone 0.35, physical intensity); others are flagged.
  constexpr Float K[3]={173.0,159.5,147.0},tau[3]={0.14,0.17,0.24};
  const Vector dir=o->GetMg().sqmat.v3.GetNormalized();
  const Float elevation=-dir.y;  // sin(elevation): the light shines along its +Z
  if(elevation<=0){e.cyclesScale=0;return e;}
  const Float m=1.0/Max(elevation,0.03);
  Vector c;for(Int32 i=0;i<3;++i)c[i]=K[i]*Exp(-tau[i]*(m-1));
  const Float y=0.2126*c.x+0.7152*c.y+0.0722*c.z;
  e.color=Vector(e.color.x*c.x,e.color.y*c.y,e.color.z*c.z)/y;e.cyclesScale=y;
  // 15001 Non-Physical Intensity, 15003 Turbidity (HAZE), 15004 Ozone, 15006 Red-Blue Shift,
  // 15007 Saturation, 15008 Model (0 = PRG clear sky, measured); numeric for older SDK headers.
  if(LightInteger(*o,15001)!=0 || LightInteger(*o,15008)!=0 || Abs(lux::Real(*o,15003,2)-2)>1e-3 ||
     Abs(lux::Real(*o,15004,0.35)-0.35)>1e-3 || Abs(lux::Real(*o,15006,0))>1e-3 || Abs(lux::Real(*o,15007,1)-1)>1e-3)
   e.unverifiedUnits=true;
  return e;
 }
 if(type==REDSHIFT_LIGHT_TYPE_PHYSICAL_INFINITE)
 {
  // RS Infinite, measured 2026-12-05: Image units = Cycles Sun strength 1:1; Lumens act as
  // lux with sun irradiance = lux/(683*4*pi); Watts pass through Lumens per Watt first.
  constexpr Float fourPi=4*3.141592653589793;
  const Int32 units=LightInteger(*o,REDSHIFT_LIGHT_PHYSICAL_UNITSTYPE);
  const Float efficacy=Max(0.001,lux::Real(*o,REDSHIFT_LIGHT_PHYSICAL_LUMENSPERWATT,17));
  if(units==REDSHIFT_LIGHT_UNITSTYPE_LUMINOUS_POWER_LM)e.cyclesScale=1.0/(kRsLumensPerWatt*fourPi);
  else if(units==REDSHIFT_LIGHT_UNITSTYPE_RADIANT_POWER_W)e.cyclesScale=efficacy/(kRsLumensPerWatt*fourPi);
  else if(units!=REDSHIFT_LIGHT_UNITSTYPE_IMAGE)e.unverifiedUnits=true;
  return e;
 }
 if(!dome&&!sun&&!ies&&!portal&&type!=REDSHIFT_LIGHT_TYPE_PHYSICAL_INFINITE)
 {
  // Converted into Cycles Power (W, units=1) or, for surface units, Cycles un-normalized
  // strength. Image units, Watts and the 683 lm/W constant were measured against RS
  // (2026-12-03, center and per-pixel ratios within 1-2%); Lumens (Point/Area/Spot), cd
  // (Point/Spot), nits, W/sr/m2 and lm/m2 (Area) were measured 2026-12-05 within 0.2%.
  constexpr Float pi=3.141592653589793;
  const Bool area=type==REDSHIFT_LIGHT_TYPE_PHYSICAL_AREA,spot=type==REDSHIFT_LIGHT_TYPE_PHYSICAL_SPOT;
  const Int32 units=LightInteger(*o,REDSHIFT_LIGHT_PHYSICAL_UNITSTYPE);
  const Float efficacy=Max(0.001,lux::Real(*o,REDSHIFT_LIGHT_PHYSICAL_LUMENSPERWATT,17));
  const Float lm=1.0/kRsLumensPerWatt,w=efficacy/kRsLumensPerWatt;
  e.units=1;
  switch(units)
  {
   case REDSHIFT_LIGHT_UNITSTYPE_IMAGE:
    // Point/Spot: radiant intensity (W/sr) -> power 4*pi*I. Area: radiance; Cycles area
    // strength S emits radiance S/pi (un-normalized) or S/(pi*A) (normalized, like RS).
    e.cyclesScale=area?pi:4*pi;
    if(area)e.normalize=LightInteger(*o,REDSHIFT_LIGHT_PHYSICAL_AREA_NORMALIZE,1)!=0;
    break;
   case REDSHIFT_LIGHT_UNITSTYPE_LUMINOUS_POWER_LM:e.cyclesScale=lm;break;
   case REDSHIFT_LIGHT_UNITSTYPE_RADIANT_POWER_W:e.cyclesScale=w;break;
   case 5: // Luminous Intensity (cd); newer RS than the 2026.3 SDK header. Area measured 2026-12-06:
   // 0.998-1.000 at 3000/10000 cd; RS ignores its Normalize in this unit.
   e.cyclesScale=(area?pi:4*pi)*lm;break;
   case REDSHIFT_LIGHT_UNITSTYPE_LUMINANCE_CD_PER_MSQUARED:e.cyclesScale=pi*lm;e.normalize=false;break;
   case REDSHIFT_LIGHT_UNITSTYPE_RADIANCE_W_PER_SR_PER_MSQUARED:e.cyclesScale=pi*w;e.normalize=false;break;
   case 6: // Luminous Exitance (lm/m2); newer RS than the 2026.3 SDK header
   e.cyclesScale=lm;e.normalize=false;break;
   default:e.unverifiedUnits=true;break;
  }
  // RS Spot puts its whole power (lm, W) into the cone, ignoring the falloff band: the
  // intensity is P/Omega with Omega = 2*pi*(1-cos(cone/2)); a Cycles spot is a masked point
  // of intensity P/(4*pi). Measured 2026-12-05 (cone 40 deg: 33.2x, 90 deg: 6.83x).
  if(spot && (units==REDSHIFT_LIGHT_UNITSTYPE_LUMINOUS_POWER_LM || units==REDSHIFT_LIGHT_UNITSTYPE_RADIANT_POWER_W))
  {
   const Float cone=Max(1e-4,Min(2*pi,lux::Real(*o,REDSHIFT_LIGHT_PHYSICAL_SPOT_CONE_ANGLE,0.6981317007977318)));
   e.cyclesScale*=2.0/Max(1e-8,1-Cos(cone*0.5));
  }
  // Surface units on a Point/Spot have no surface: keep the value, flag it.
  if(!area && !e.normalize){e.normalize=true;e.unverifiedUnits=true;}
 }
 return e;
}
inline cinema::Bool NativeLightValue(cinema::BaseObject *o,cinema::Int32 p,cinema::GeData& v)
{
 using namespace cinema;

  const Bool rsLight=o->IsInstanceOf(Orslight);
  const auto emission=SourceLightEmission(o);
  const Int32 kind=SourceLightType(o);
  switch(p)
  {
   case CC_LIGHT_COLOR:v=GeData(emission.color);break;
   case CC_LIGHT_BRIGHTNESS:v=GeData(emission.intensity*emission.cyclesScale);break;
   case CC_LIGHT_EXPOSURE:v=GeData(emission.exposure);break;
   case CC_LIGHT_UNITS:v=GeData(emission.units);break;
   case CC_LIGHT_MULTIPLIER:v=GeData(1.0);break;
   case CC_LIGHT_RADIUS:
   {
    const Bool sphere=rsLight?LightInteger(*o,REDSHIFT_LIGHT_TYPE)==REDSHIFT_LIGHT_TYPE_PHYSICAL_AREA && LightInteger(*o,REDSHIFT_LIGHT_PHYSICAL_AREA_GEOMETRY)==REDSHIFT_LIGHT_AREA_GEOMETRY_SPHERE:
        LightInteger(*o,LIGHT_TYPE)==LIGHT_TYPE_AREA && LightInteger(*o,LIGHT_AREADETAILS_SHAPE)==LIGHT_AREADETAILS_SHAPE_SPHERE;
    // Constant/Linear falloff multiplies by the squared distance to the sampled point on the sphere,
    // not to its centre: a 10 cm Omni/Spot came out 3-6 % darker than RS at 2 m. RS renders them as points.
    v=GeData(sphere?lux::Real(*o,rsLight?REDSHIFT_LIGHT_PHYSICAL_AREA_SIZEX:LIGHT_AREADETAILS_SIZEX,20)*0.5:emission.falloff!=0?0.0:10.0);break;
   }
   case CC_LIGHT_SPREAD:
   {
    // RS Spread 0..1 (1 = Lambertian) maps linearly to the Cycles spread angle 0..pi.
    Float spread=1;
    if(rsLight)spread=lux::Real(*o,LightInteger(*o,REDSHIFT_LIGHT_TYPE)==REDSHIFT_LIGHT_TYPE_PORTAL?
        REDSHIFT_LIGHT_PORTAL_SPREAD:REDSHIFT_LIGHT_PHYSICAL_AREA_SPREAD,1);
    if(!(spread==spread))spread=1;
    v=GeData(Max(0.0,Min(1.0,spread))*3.141592653589793);break;
   }
   case CC_LIGHT_TYPE:
   {
    v=GeData(kind);break;
   }
   case CC_LIGHT_SIZE_X:
   case CC_LIGHT_SIZE_Y:
   {
    const Bool rsPortal=rsLight && LightInteger(*o,REDSHIFT_LIGHT_TYPE)==REDSHIFT_LIGHT_TYPE_PORTAL;
    const Int32 id=p==CC_LIGHT_SIZE_X?
        (rsPortal?REDSHIFT_LIGHT_PORTAL_SIZEX:rsLight?REDSHIFT_LIGHT_PHYSICAL_AREA_SIZEX:LIGHT_AREADETAILS_SIZEX):
        (rsPortal?REDSHIFT_LIGHT_PORTAL_SIZEY:rsLight?REDSHIFT_LIGHT_PHYSICAL_AREA_SIZEY:kind==2?LIGHT_AREADETAILS_SIZEX:LIGHT_AREADETAILS_SIZEY);
    v=GeData(lux::Real(*o,id,100));break;
   }
   case CC_LIGHT_SPOT_ANGLE:v=GeData(lux::Real(*o,rsLight?REDSHIFT_LIGHT_PHYSICAL_SPOT_CONE_ANGLE:LIGHT_DETAILS_OUTERANGLE,0.7853981633974483));break;
   case CC_LIGHT_SPOT_BLEND:
   {
    const Float outer=lux::Real(*o,rsLight?REDSHIFT_LIGHT_PHYSICAL_SPOT_CONE_ANGLE:LIGHT_DETAILS_OUTERANGLE,0.7853981633974483);
    const Float inner=rsLight?Max(0.0,outer-lux::Real(*o,REDSHIFT_LIGHT_PHYSICAL_SPOT_CONE_FALLOFF_ANGLE)):lux::Real(*o,LIGHT_DETAILS_INNERANGLE,0);
    v=GeData(Max(0.0,Min(1.0,1-inner/Max(outer,0.001))));break;
   }
   case CC_LIGHT_SUN_ANGLE:v=GeData(rsLight?0.00918043*lux::Real(*o,REDSHIFT_LIGHT_PHYSICALSUN_SUN_DISK_SCALE,1):0.00918043);break;
   case CC_LIGHT_CAST_SHADOW:v=GeData(Bool(o->IsInstanceOf(Osky) || (o->IsInstanceOf(Orssky) && LightInteger(*o,rssky::CastShadow,1)) || (!o->IsInstanceOf(Orssky) && (rsLight?LightInteger(*o,REDSHIFT_LIGHT_SHADOW,1):LightInteger(*o,LIGHT_SHADOWTYPE)!=LIGHT_SHADOWTYPE_NONE))));break;
   case CC_LIGHT_MIS:v=GeData(true);break;
   case CC_LIGHT_CAUSTICS:v=GeData(false);break;
   case CC_LIGHT_MAX_BOUNCES:v=GeData(Int32(1024));break;
   case CC_LIGHT_NORMALIZE:v=GeData(Bool(emission.normalize));break;
   case CC_LIGHT_PORTAL:v=GeData(Bool(rsLight && LightInteger(*o,REDSHIFT_LIGHT_TYPE)==REDSHIFT_LIGHT_TYPE_PORTAL));break;
   // The source portal adds light (measured 2026-12-06): emulate that unless Override chooses otherwise.
   case CC_LIGHT_PORTAL_MODE:v=GeData(Int32(CC_LIGHT_PORTAL_ADDS_LIGHT));break;
   case CC_LIGHT_TEXTURE:v=GeData(Filename(rsLight?LightFileParameter(o,kind==5?REDSHIFT_LIGHT_DOME_TEX0:REDSHIFT_LIGHT_PHYSICAL_TEXTURE):String()));break;
   // The source renderer uses the IES profile only on its IES light type; a profile left on a light
   // switched to another type is ignored there, so it must not reject that light here.
   case CC_LIGHT_IES_FILE:v=GeData(Filename(rsLight && LightInteger(*o,REDSHIFT_LIGHT_TYPE)!=REDSHIFT_LIGHT_TYPE_IES?String():
       LightFileParameter(o,rsLight?REDSHIFT_LIGHT_IES_PROFILE:LIGHT_PHOTOMETRIC_FILE)));break;
   case CC_LIGHT_COLORSPACE:v=GeData(Int32(0));break;
   case CC_LIGHT_ENV_PROJECTION:v=GeData(Int32(rsLight && LightInteger(*o,REDSHIFT_LIGHT_DOME_ENVTYPE)==REDSHIFT_LIGHT_DOME_ENVTYPE_MIRROR_BALL?1:0));break;
   case CC_LIGHT_FLIP:v=GeData(Bool(rsLight && LightInteger(*o,REDSHIFT_LIGHT_DOME_FLIP_HORIZONTAL)));break;
   case CC_LIGHT_IES_STRENGTH:v=GeData(1.0);break;
   case CC_LIGHT_EMITTER_VISIBLE:
   {
    // RS Point/Spot/IES have no emitter surface and never show in camera; the Cycles
    // point radius would otherwise render a visible sphere.
    const Int32 rsType=rsLight?LightInteger(*o,REDSHIFT_LIGHT_TYPE):-1;
    const Bool sizeless=rsType==REDSHIFT_LIGHT_TYPE_PHYSICAL_POINT || rsType==REDSHIFT_LIGHT_TYPE_PHYSICAL_SPOT || rsType==REDSHIFT_LIGHT_TYPE_IES;
    v=GeData(Bool(!sizeless && (o->IsInstanceOf(Orssky)?LightInteger(*o,rssky::Background,1)!=0 && lux::Real(*o,rssky::Camera,1)>0:rsLight?lux::Real(*o,REDSHIFT_LIGHT_CAMERA_RAY_CONTRIBUTION_SCALE,kind==5?1:0)>0:kind==5 || (LightInteger(*o,LIGHT_TYPE)==LIGHT_TYPE_AREA && LightInteger(*o,LIGHT_AREADETAILS_SHOWINRENDER)))));
    break;
   }
   case CC_LIGHT_EMISSION_ENABLED:v=GeData(Bool(o->GetDeformMode() && (rsLight||o->IsInstanceOf(Osky)||o->IsInstanceOf(Orssky)||!LightInteger(*o,LIGHT_NOLIGHTRADIATION))));break;
   default:return false;
  }
  return true;
}
}
