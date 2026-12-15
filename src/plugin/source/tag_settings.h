// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "c4d.h"
#include "ocamera.h"
#include "orscamera.h"
#include "olight.h"
#include "plugin_ids.h"
#include "../res/description/cc_tag_ids.h"
#include "lux_parameter_access.h"
#include "light_source.h"
#include "../res/description/tcccamera.h"
#include "../res/description/tcclight.h"
#include "camera_projection.h"

namespace cinecycles
{
inline cinema::Int32 TagOverrideControl(cinema::Int32 type, cinema::Int32 p)
{
 if(type==kCinecyclesCameraTagId)
 {
  if(p==CC_CAMERA_PROJECTION || (p>=CC_CAMERA_FOCAL && p<=CC_CAMERA_LON_MAX))return CC_CAMERA_OVERRIDE_LENS;
  if(p>=CC_CAMERA_DOF && p<=CC_CAMERA_OFFSET)return CC_CAMERA_OVERRIDE_FOCUS;
  if(p>=CC_CAMERA_BLADES && p<=CC_CAMERA_ASPECT)return CC_CAMERA_OVERRIDE_BOKEH;
 }
 if(type==kCinecyclesLightTagId)
 {
  if(p==CC_LIGHT_MULTIPLIER || (p>=CC_LIGHT_COLOR && p<=CC_LIGHT_UNITS))return CC_LIGHT_OVERRIDE_EMISSION;
  if(p==CC_LIGHT_RADIUS || p==CC_LIGHT_SPREAD || (p>=CC_LIGHT_TYPE && p<=CC_LIGHT_SUN_ANGLE))return CC_LIGHT_OVERRIDE_SHAPE;
  if(p>=CC_LIGHT_EMITTER_VISIBLE && p<=CC_LIGHT_EMISSION_ENABLED)return CC_LIGHT_OVERRIDE_VISIBILITY;
  if(p>=CC_LIGHT_CAST_SHADOW && p<=CC_LIGHT_PORTAL_MODE)return CC_LIGHT_OVERRIDE_SAMPLING;
  if(p>=CC_LIGHT_TEXTURE && p<=CC_LIGHT_IES_STRENGTH)return CC_LIGHT_OVERRIDE_MAPS;
 }
 return 0;
}
inline cinema::Bool TagOverrides(const cinema::BaseTag *tag, cinema::Int32 group)
{
 if(!tag)return false;
 const auto& d=tag->GetDataInstanceRef();
 return d.GetBool(CC_TAG_ENABLED,true) && d.GetBool(group);
}
inline cinema::Bool LegacyRenderTag(const cinema::BaseTag *tag)
{
 if(!tag || (tag->GetType()!=kCinecyclesCameraTagId && tag->GetType()!=kCinecyclesLightTagId))return false;
 return tag->GetDataInstanceRef().GetInt32(tag->GetType()==kCinecyclesCameraTagId?
     CC_CAMERA_SETTINGS_VERSION:CC_LIGHT_SETTINGS_VERSION)==0;
}
// Values shown while Override is off. They are queried, never stored into the document.
inline cinema::Bool NativeTagValue(const cinema::BaseTag *tag, cinema::Int32 p, cinema::GeData& v)
{
 using namespace cinema;
 // SDK GetParameter/native camera getters use non-const handles; this path only reads.
 auto *o=tag?const_cast<BaseTag*>(tag)->GetObject():nullptr;if(!o)return false;
 const Bool rs=o->IsInstanceOf(Orscamera);
 if(tag->GetType()==kCinecyclesCameraTagId)
 {
  switch(p)
  {
   case CC_CAMERA_PROJECTION:case CC_CAMERA_ORTHO_WIDTH:case CC_CAMERA_FISHEYE_FOV:case CC_CAMERA_FISHEYE_LENS:
   case CC_CAMERA_LAT_MIN:case CC_CAMERA_LAT_MAX:case CC_CAMERA_LON_MIN:case CC_CAMERA_LON_MAX:
   {
    CameraLens lens;const Bool known=NativeCameraLens(o,lens);
    switch(p)
    {
     case CC_CAMERA_PROJECTION:v=GeData(Int32(known?lens.projection:CC_CAMERA_UNSUPPORTED));break;
     case CC_CAMERA_ORTHO_WIDTH:v=GeData(lens.orthoWidth);break;
     case CC_CAMERA_FISHEYE_FOV:v=GeData(lens.fisheyeFov);break;
     case CC_CAMERA_FISHEYE_LENS:v=GeData(lens.fisheyeLens);break;
     case CC_CAMERA_LAT_MIN:v=GeData(lens.latMin);break;
     case CC_CAMERA_LAT_MAX:v=GeData(lens.latMax);break;
     case CC_CAMERA_LON_MIN:v=GeData(lens.lonMin);break;
     default:v=GeData(lens.lonMax);break;
    }
    break;
   }
   case CC_CAMERA_FOCAL:v=GeData(o->IsInstanceOf(Ocamera)?static_cast<CameraObject*>(o)->GetFocus():lux::Real(*o,CAMERA_FOCUS,36));break;
   case CC_CAMERA_SENSOR:
   {
    Float sensor=o->IsInstanceOf(Ocamera)?static_cast<CameraObject*>(o)->GetAperture():lux::Real(*o,CAMERAOBJECT_APERTURE,36);
    // Normalize the effective RS framing to a horizontal sensor. Clamping RS
    // Crop/Fit/Square enums to another mode would change framing at first ON.
    if(rs)
    {
     const Float fov=lux::Real(*o,RSCAMERAOBJECT_FOV_HORIZONTAL);
     if(fov>0 && fov<3.141592653589793)sensor=2*lux::Real(*o,CAMERA_FOCUS,36)*Tan(fov*.5);
    }
    v=GeData(sensor);break;
   }
   case CC_CAMERA_FIT:v=GeData(Int32(1));break;
   case CC_CAMERA_SHIFT_X:v=GeData(lux::Real(*o,CAMERAOBJECT_FILM_OFFSET_X));break;
   case CC_CAMERA_SHIFT_Y:v=GeData(lux::Real(*o,CAMERAOBJECT_FILM_OFFSET_Y));break;
   case CC_CAMERA_DOF:v=GeData(Bool(rs && lux::Integer(*o,RSCAMERAOBJECT_BOKEH_ENABLED)));break;
   case CC_CAMERA_FNUMBER:v=GeData(lux::Real(*o,rs?RSCAMERAOBJECT_FNUMBER_VALUE:CAMERAOBJECT_FNUMBER_VALUE,8));break;
   case CC_CAMERA_DISTANCE:v=GeData(lux::Real(*o,rs?RSCAMERAOBJECT_FOCUS_DISTANCE:CAMERAOBJECT_TARGETDISTANCE,2000));break;
   case CC_CAMERA_OFFSET:v=GeData(rs?lux::Real(*o,RSCAMERAOBJECT_FOCUS_OFFSET):0.0);break;
   case CC_CAMERA_TARGET:return o->GetParameter(CreateDescID(DescLevel(rs?RSCAMERAOBJECT_TARGETOBJECT:CAMERAOBJECT_TARGETOBJECT)),v,DESCFLAGS_GET::NONE);
   case CC_CAMERA_BLADES:v=GeData(Int32(rs && lux::Integer(*o,RSCAMERAOBJECT_APERTURE_SHAPE)==RSCAMERAOBJECT_APERTURE_SHAPE_BLADED?lux::Integer(*o,RSCAMERAOBJECT_APERTURE_BLADES,6):0));break;
   case CC_CAMERA_ROTATION:v=GeData(rs?lux::Real(*o,RSCAMERAOBJECT_APERTURE_ANGLE):0.0);break;
   case CC_CAMERA_ASPECT:v=GeData(rs?lux::Real(*o,RSCAMERAOBJECT_APERTURE_ASPECT,1):1.0);break;
   default:return false;
  }
  return true;
 }
 if(tag->GetType()==kCinecyclesLightTagId)return NativeLightValue(o,p,v);

 return false;
}
inline void SeedTagOverride(cinema::BaseTag *tag, cinema::Int32 group)
{
 using namespace cinema;
 // Invoked only when the user first enables a group, in the same parameter edit/Undo.
 const Int32 marker=tag->GetType()==kCinecyclesCameraTagId?CC_CAMERA_SEEDED_GROUPS:CC_LIGHT_SEEDED_GROUPS;
 const Int32 bit=1<<(group/100-21);
 if(tag->GetDataInstanceRef().GetInt32(marker)&bit)return;
 const Bool legacy=LegacyRenderTag(tag);
 const Bool light=tag->GetType()==kCinecyclesLightTagId;
 const GeData projection=light?GeData(Int32(0)):tag->GetDataInstanceRef().GetData(CC_CAMERA_PROJECTION);
 const Float multiplier=light?tag->GetDataInstanceRef().GetFloat(CC_LIGHT_MULTIPLIER,1):1;
 const Float radius=light?tag->GetDataInstanceRef().GetFloat(CC_LIGHT_RADIUS,10):10;
 const Float spread=light?tag->GetDataInstanceRef().GetFloat(CC_LIGHT_SPREAD,3.141592653589793):3.141592653589793;
 for(Int32 p=2001;p<=2615;++p)
  if(TagOverrideControl(tag->GetType(),p)==group)
  {
   GeData v;if(NativeTagValue(tag,p,v))tag->GetDataInstanceRef().SetData(p,v);
  }
 if(legacy)
 {
  auto& d=tag->GetDataInstanceRef();
  if(tag->GetType()==kCinecyclesCameraTagId && group==CC_CAMERA_OVERRIDE_LENS)d.SetData(CC_CAMERA_PROJECTION,projection);
  if(tag->GetType()==kCinecyclesLightTagId && group==CC_LIGHT_OVERRIDE_EMISSION)d.SetFloat(CC_LIGHT_MULTIPLIER,multiplier);
  if(tag->GetType()==kCinecyclesLightTagId && group==CC_LIGHT_OVERRIDE_SHAPE)
  {d.SetFloat(CC_LIGHT_RADIUS,radius);d.SetFloat(CC_LIGHT_SPREAD,spread);}
 }
 tag->GetDataInstanceRef().SetInt32(marker,tag->GetDataInstanceRef().GetInt32(marker)|bit);
}
inline void InitCameraTag(cinema::BaseContainer& d)
{
 d.SetInt32(CC_CAMERA_SETTINGS_VERSION,1);d.SetInt32(CC_CAMERA_SEEDED_GROUPS,0);
 for(cinema::Int32 id:{CC_CAMERA_OVERRIDE_LENS,CC_CAMERA_OVERRIDE_FOCUS,CC_CAMERA_OVERRIDE_BOKEH})d.SetBool(id,false);
 d.SetFloat(CC_CAMERA_FOCAL,36);d.SetFloat(CC_CAMERA_SENSOR,36);d.SetInt32(CC_CAMERA_FIT,1);
 d.SetFloat(CC_CAMERA_FNUMBER,8);d.SetFloat(CC_CAMERA_DISTANCE,2000);d.SetFloat(CC_CAMERA_ASPECT,1);
 const CameraLens lens;d.SetFloat(CC_CAMERA_ORTHO_WIDTH,lens.orthoWidth);d.SetFloat(CC_CAMERA_FISHEYE_FOV,lens.fisheyeFov);d.SetFloat(CC_CAMERA_FISHEYE_LENS,lens.fisheyeLens);
 d.SetFloat(CC_CAMERA_LAT_MIN,lens.latMin);d.SetFloat(CC_CAMERA_LAT_MAX,lens.latMax);d.SetFloat(CC_CAMERA_LON_MIN,lens.lonMin);d.SetFloat(CC_CAMERA_LON_MAX,lens.lonMax);
}
inline void InitLightTag(cinema::BaseContainer& d)
{
 d.SetInt32(CC_LIGHT_SETTINGS_VERSION,1);d.SetInt32(CC_LIGHT_SEEDED_GROUPS,0);
 for(cinema::Int32 id:{CC_LIGHT_OVERRIDE_EMISSION,CC_LIGHT_OVERRIDE_SHAPE,CC_LIGHT_OVERRIDE_VISIBILITY,CC_LIGHT_OVERRIDE_SAMPLING,CC_LIGHT_OVERRIDE_MAPS})d.SetBool(id,false);
 d.SetVector(CC_LIGHT_COLOR,cinema::Vector(1));d.SetFloat(CC_LIGHT_BRIGHTNESS,1);
 d.SetFloat(CC_LIGHT_MULTIPLIER,1);d.SetFloat(CC_LIGHT_RADIUS,10);
 d.SetFloat(CC_LIGHT_SIZE_X,100);d.SetFloat(CC_LIGHT_SIZE_Y,100);d.SetFloat(CC_LIGHT_SPREAD,3.141592653589793);
 d.SetBool(CC_LIGHT_EMISSION_ENABLED,true);
 d.SetFloat(CC_LIGHT_SPOT_ANGLE,0.7853981633974483);d.SetFloat(CC_LIGHT_SPOT_BLEND,0);
 d.SetFloat(CC_LIGHT_SUN_ANGLE,0.00918043);d.SetFloat(CC_LIGHT_IES_STRENGTH,1);
 d.SetBool(CC_LIGHT_CAST_SHADOW,true);d.SetBool(CC_LIGHT_MIS,true);
 d.SetBool(CC_LIGHT_NORMALIZE,true);d.SetInt32(CC_LIGHT_MAX_BOUNCES,1024);
}
}
