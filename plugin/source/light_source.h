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
inline cinema::Bool IsSceneLight(const cinema::BaseObject *o)
{return o && (o->IsInstanceOf(Olight)||o->IsInstanceOf(Orslight)||o->IsInstanceOf(Osky));}
inline cinema::Int32 SourceLightType(cinema::BaseObject *o)
{
 using namespace cinema;
 if(o->IsInstanceOf(Osky))return 5;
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
inline cinema::String LightFileParameter(cinema::C4DAtom *o,cinema::Int32 id)
{
 using namespace cinema;
 GeData value;
 auto path=[](const GeData& v)->String
 {return v.GetType()==DA_FILENAME?v.GetFilename().GetString():v.GetType()==DA_STRING?v.GetString():String();};
 DescID field=CreateDescID(DescLevel(id));
 if(!o->GetParameter(field,value,DESCFLAGS_GET::NONE))return String();
 if(value.GetType()!=CUSTOMDATATYPE_RSFILE)return path(value);
 field.PushId(DescLevel(REDSHIFT_FILE_PATH,DTYPE_FILENAME,0));
 if(o->GetParameter(field,value,DESCFLAGS_GET::NONE))return path(value);
 return String();
}
struct LightEmission
{
 cinema::Vector color=cinema::Vector(1);
 cinema::Float intensity=1,exposure=0;
 cinema::Int32 units=0;
 cinema::Bool normalize=true;
};
inline LightEmission SourceLightEmission(cinema::BaseObject *o)
{
 using namespace cinema;
 LightEmission e;
 if(o->IsInstanceOf(Osky)){e.units=3;return e;}
 if(!o->IsInstanceOf(Orslight))
 {e.color=lux::Vector(*o,LIGHT_COLOR);e.intensity=lux::Real(*o,LIGHT_BRIGHTNESS,1);return e;}
 const Int32 type=LightInteger(*o,REDSHIFT_LIGHT_TYPE);
 const Bool dome=type==REDSHIFT_LIGHT_TYPE_DOME,ies=type==REDSHIFT_LIGHT_TYPE_IES,
     sun=type==REDSHIFT_LIGHT_TYPE_PHYSICALSUN,portal=type==REDSHIFT_LIGHT_TYPE_PORTAL;
 e.color=lux::Vector(*o,dome?REDSHIFT_LIGHT_DOME_COLOR:ies?REDSHIFT_LIGHT_IES_COLOR:sun?REDSHIFT_LIGHT_PHYSICALSUN_TINT:portal?REDSHIFT_LIGHT_PORTAL_TINT_COLOR:REDSHIFT_LIGHT_PHYSICAL_COLOR);
 e.intensity=lux::Real(*o,dome?REDSHIFT_LIGHT_DOME_MULTIPLIER:ies?REDSHIFT_LIGHT_IES_MULTIPLIER:sun?REDSHIFT_LIGHT_PHYSICALSUN_MULTIPLIER:portal?REDSHIFT_LIGHT_PORTAL_MULTIPLIER:REDSHIFT_LIGHT_PHYSICAL_INTENSITY,1);
 e.exposure=lux::Real(*o,dome?REDSHIFT_LIGHT_DOME_EXPOSURE0:ies?REDSHIFT_LIGHT_IES_EXPOSURE:portal?REDSHIFT_LIGHT_PORTAL_EXPOSURE:REDSHIFT_LIGHT_PHYSICAL_EXPOSURE,0);
 e.units=(dome||sun)?3:1;
 if(!dome&&!sun&&!ies&&!portal)
 {
  const Int32 units=LightInteger(*o,REDSHIFT_LIGHT_PHYSICAL_UNITSTYPE);
  const Float efficacy=Max(0.001,lux::Real(*o,REDSHIFT_LIGHT_PHYSICAL_LUMENSPERWATT,17));
  if(units==REDSHIFT_LIGHT_UNITSTYPE_IMAGE)e.units=0;
  if(units==REDSHIFT_LIGHT_UNITSTYPE_LUMINOUS_POWER_LM)e.intensity/=efficacy;
  if(units==REDSHIFT_LIGHT_UNITSTYPE_LUMINANCE_CD_PER_MSQUARED){e.intensity/=efficacy;e.units=2;}
  if(units==REDSHIFT_LIGHT_UNITSTYPE_RADIANCE_W_PER_SR_PER_MSQUARED)e.units=2;
  e.normalize=e.units==2?false:LightInteger(*o,REDSHIFT_LIGHT_PHYSICAL_AREA_NORMALIZE,1)!=0;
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
   case CC_LIGHT_BRIGHTNESS:v=GeData(emission.intensity);break;
   case CC_LIGHT_EXPOSURE:v=GeData(emission.exposure);break;
   case CC_LIGHT_UNITS:v=GeData(emission.units);break;
   case CC_LIGHT_MULTIPLIER:v=GeData(1.0);break;
   case CC_LIGHT_RADIUS:
   {
    const Bool sphere=rsLight?LightInteger(*o,REDSHIFT_LIGHT_TYPE)==REDSHIFT_LIGHT_TYPE_PHYSICAL_AREA && LightInteger(*o,REDSHIFT_LIGHT_PHYSICAL_AREA_GEOMETRY)==REDSHIFT_LIGHT_AREA_GEOMETRY_SPHERE:
        LightInteger(*o,LIGHT_TYPE)==LIGHT_TYPE_AREA && LightInteger(*o,LIGHT_AREADETAILS_SHAPE)==LIGHT_AREADETAILS_SHAPE_SPHERE;
    v=GeData(sphere?lux::Real(*o,rsLight?REDSHIFT_LIGHT_PHYSICAL_AREA_SIZEX:LIGHT_AREADETAILS_SIZEX,20)*0.5:10.0);break;
   }
   case CC_LIGHT_SPREAD:v=GeData(3.141592653589793);break;
   case CC_LIGHT_TYPE:
   {
    v=GeData(kind);break;
   }
   case CC_LIGHT_SIZE_X:v=GeData(lux::Real(*o,rsLight?REDSHIFT_LIGHT_PHYSICAL_AREA_SIZEX:LIGHT_AREADETAILS_SIZEX,100));break;
   case CC_LIGHT_SIZE_Y:v=GeData(lux::Real(*o,rsLight?REDSHIFT_LIGHT_PHYSICAL_AREA_SIZEY:kind==2?LIGHT_AREADETAILS_SIZEX:LIGHT_AREADETAILS_SIZEY,100));break;
   case CC_LIGHT_SPOT_ANGLE:v=GeData(lux::Real(*o,rsLight?REDSHIFT_LIGHT_PHYSICAL_SPOT_CONE_ANGLE:LIGHT_DETAILS_OUTERANGLE,0.7853981633974483));break;
   case CC_LIGHT_SPOT_BLEND:
   {
    const Float outer=lux::Real(*o,rsLight?REDSHIFT_LIGHT_PHYSICAL_SPOT_CONE_ANGLE:LIGHT_DETAILS_OUTERANGLE,0.7853981633974483);
    const Float inner=rsLight?Max(0.0,outer-lux::Real(*o,REDSHIFT_LIGHT_PHYSICAL_SPOT_CONE_FALLOFF_ANGLE)):lux::Real(*o,LIGHT_DETAILS_INNERANGLE,0);
    v=GeData(Max(0.0,Min(1.0,1-inner/Max(outer,0.001))));break;
   }
   case CC_LIGHT_SUN_ANGLE:v=GeData(rsLight?0.00918043*lux::Real(*o,REDSHIFT_LIGHT_PHYSICALSUN_SUN_DISK_SCALE,1):0.00918043);break;
   case CC_LIGHT_CAST_SHADOW:v=GeData(Bool(o->IsInstanceOf(Osky) || (rsLight?LightInteger(*o,REDSHIFT_LIGHT_SHADOW,1):LightInteger(*o,LIGHT_SHADOWTYPE)!=LIGHT_SHADOWTYPE_NONE)));break;
   case CC_LIGHT_MIS:v=GeData(true);break;
   case CC_LIGHT_CAUSTICS:v=GeData(false);break;
   case CC_LIGHT_MAX_BOUNCES:v=GeData(Int32(1024));break;
   case CC_LIGHT_NORMALIZE:v=GeData(Bool(emission.normalize));break;
   case CC_LIGHT_PORTAL:v=GeData(Bool(rsLight && LightInteger(*o,REDSHIFT_LIGHT_TYPE)==REDSHIFT_LIGHT_TYPE_PORTAL));break;
   case CC_LIGHT_TEXTURE:v=GeData(Filename(rsLight?LightFileParameter(o,kind==5?REDSHIFT_LIGHT_DOME_TEX0:REDSHIFT_LIGHT_PHYSICAL_TEXTURE):String()));break;
   case CC_LIGHT_IES_FILE:v=GeData(Filename(LightFileParameter(o,rsLight?REDSHIFT_LIGHT_IES_PROFILE:LIGHT_PHOTOMETRIC_FILE)));break;
   case CC_LIGHT_COLORSPACE:v=GeData(Int32(0));break;
   case CC_LIGHT_ENV_PROJECTION:v=GeData(Int32(rsLight && LightInteger(*o,REDSHIFT_LIGHT_DOME_ENVTYPE)==REDSHIFT_LIGHT_DOME_ENVTYPE_MIRROR_BALL?1:0));break;
   case CC_LIGHT_FLIP:v=GeData(Bool(rsLight && LightInteger(*o,REDSHIFT_LIGHT_DOME_FLIP_HORIZONTAL)));break;
   case CC_LIGHT_IES_STRENGTH:v=GeData(1.0);break;
   case CC_LIGHT_EMITTER_VISIBLE:v=GeData(Bool(rsLight?lux::Real(*o,REDSHIFT_LIGHT_CAMERA_RAY_CONTRIBUTION_SCALE,kind==5?1:0)>0:kind==5 || (LightInteger(*o,LIGHT_TYPE)==LIGHT_TYPE_AREA && LightInteger(*o,LIGHT_AREADETAILS_SHOWINRENDER))));break;
   case CC_LIGHT_EMISSION_ENABLED:v=GeData(Bool(o->GetDeformMode() && (rsLight||o->IsInstanceOf(Osky)||!LightInteger(*o,LIGHT_NOLIGHTRADIATION))));break;
   default:return false;
  }
  return true;
}
}
