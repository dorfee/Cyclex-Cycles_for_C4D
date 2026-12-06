// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside Exporter; uses the existing linear conversion and public SDK.
Bool readLightResources=true;
Bool ReadLight(BaseObject *object,const Matrix& mg,PointLight& light)
{
 BaseTag *tag=FindRenderTag(object,kCinecyclesLightTagId);
 const Bool rs=object->IsInstanceOf(Orslight),sky=object->IsInstanceOf(Osky);
 auto value=[&](Int32 p)->GeData
 {
  if(TagOverrides(tag,TagOverrideControl(kCinecyclesLightTagId,p)))return tag->GetDataInstanceRef().GetData(p);
  GeData v;NativeLightValue(object,p,v);return v;
 };
 auto real=[&](Int32 p,Float fallback)->Float {const GeData v=value(p);return v.GetType()==DA_REAL?v.GetFloat():fallback;};
 auto integer=[&](Int32 p,Int32 fallback)->Int32 {const GeData v=value(p);return v.GetType()==DA_LONG?v.GetInt32():fallback;};
 auto boolean=[&](Int32 p,Bool fallback)->Bool {const GeData v=value(p);return v.GetType()==DA_LONG?v.GetBool():fallback;};
 const Bool legacy=tag && LegacyRenderTag(tag) && tag->GetDataInstanceRef().GetBool(CC_TAG_ENABLED,true);
 const Int32 type=integer(CC_LIGHT_TYPE,-1);
 if(type<0 || type>5)return UnsupportedLight(rs?REDSHIFT_LIGHT_TYPE:LIGHT_TYPE,type,
     "Unsupported light shape. Choose a supported Point/Area/Spot/Sun/Dome explicitly in Cyclex Light Shape Override."_s);
 light.type=UInt32(type);light.position=type==5?Vector(0):mg.off*kScale;
 const Float sx=mg.sqmat.v1.GetLength(),sy=mg.sqmat.v2.GetLength(),sz=mg.sqmat.v3.GetLength();
 if(!(sx>1e-12 && sy>1e-12 && sz>1e-12))return UnsupportedLight(ID_BASEOBJECT_REL_SCALE,0,"Light transform has zero scale."_s);
 light.u=mg.sqmat.v1/sx;light.v=mg.sqmat.v2/sy;light.normal=mg.sqmat.v3/sz;
 GeData color=value(CC_LIGHT_COLOR);
 Vector rgb=color.GetType()==DA_VECTOR?color.GetVector():Vector(1);
 Float intensity=real(CC_LIGHT_BRIGHTNESS,1),exposure=real(CC_LIGHT_EXPOSURE,0);
 const Bool ownEmission=TagOverrides(tag,CC_LIGHT_OVERRIDE_EMISSION);
 const Float multiplier=(ownEmission||legacy)?tag->GetDataInstanceRef().GetFloat(CC_LIGHT_MULTIPLIER,1):1;
 const Int32 units=integer(CC_LIGHT_UNITS,0);
 if(!(intensity>=0 && intensity<=1e9 && multiplier>=0 && multiplier<=1e6 && exposure>=-32 && exposure<=32) || units<0 || units>3)
     return Fail("Invalid light intensity/exposure/units."_s);
 if(rs && !ownEmission)
 {
  light.warning="Texture color space uses Cycles/OIIO Auto unless Maps Override is enabled. "_s;
  if(SourceLightEmission(object).unverifiedUnits)
      light.warning+="This RS unit/setting combination is not measured against Redshift (Sun: only default Turbidity/Ozone/Model are). "_s;
  const Int32 rsType=LightInteger(*object,REDSHIFT_LIGHT_TYPE);
  if(rsType==REDSHIFT_LIGHT_TYPE_IES)light.warning+="RS IES intensity is not calibrated against Redshift. "_s;
  if(LightInteger(*object,REDSHIFT_LIGHT_TYPE)==REDSHIFT_LIGHT_TYPE_PHYSICALSUN)
      light.warning+="Physical Sun maps to Cycles Sun; atmosphere/Physical Sky is not translated. "_s;
  Vector tint;Bool keepColor=true;
  if(RsLightTemperature(object,tint,keepColor))
      light.warning+="RS Color Temperature uses the Cycles blackbody fit (luminance-normalized); Emission Override uses Color only. "_s;
 }
 if(rs)
 {
  String lobes;
  auto lobe=[&](Int32 id,const String& name){if(lux::Real(*object,id,1)!=1){if(lobes.IsPopulated())lobes+=", "_s;lobes+=name;}};
  lobe(REDSHIFT_LIGHT_DIFFUSE_RAY_CONTRIBUTION_SCALE,"Diffuse"_s);lobe(REDSHIFT_LIGHT_REFLECTION_RAY_CONTRIBUTION_SCALE,"Reflection"_s);
  lobe(REDSHIFT_LIGHT_TRANSMISSION_RAY_CONTRIBUTION_SCALE,"Transmission"_s);lobe(REDSHIFT_LIGHT_VOLUME_RAY_CONTRIBUTION_SCALE,"Volume"_s);
  lobe(REDSHIFT_LIGHT_SINGLE_SCATTERING_RAY_CONTRIBUTION_SCALE,"Single Scattering"_s);
  lobe(REDSHIFT_LIGHT_MULTIPLE_SCATTERING_RAY_CONTRIBUTION_SCALE,"Multiple Scattering"_s);
  lobe(REDSHIFT_LIGHT_INDIRECT_RAY_CONTRIBUTION_SCALE,"Global Illumination"_s);
  if(lobes.IsPopulated())
  {light.warning+="RS ray contribution scales are not translated ("_s;light.warning+=lobes;light.warning+="); Cycles renders them at 1. "_s;}
  if(LightInteger(*object,REDSHIFT_LIGHT_TYPE)==REDSHIFT_LIGHT_TYPE_PHYSICAL_AREA && LightInteger(*object,REDSHIFT_LIGHT_PHYSICAL_AREA_BIDIRECTIONAL))
      light.warning+="RS Bi-Directional is not translated: the Cycles area light emits one side only (+Z). "_s;
 }
 if(rs && LightInteger(*object,REDSHIFT_LIGHT_TYPE)==REDSHIFT_LIGHT_TYPE_PHYSICAL_AREA &&
    LightInteger(*object,REDSHIFT_LIGHT_PHYSICAL_AREA_GEOMETRY)==REDSHIFT_LIGHT_AREA_GEOMETRY_SPHERE)
     light.warning+="Spherical RS Area uses a Cycles spherical Point emitter (approximation). "_s;
 if(!rs && !sky)
 {
  const Int32 nativeType=LightInteger(*object,LIGHT_TYPE);
  if(nativeType==LIGHT_TYPE_SPOTRECT)light.warning+="Rectangular spot uses a circular Cycles cone (approximation). "_s;
  if(nativeType==LIGHT_TYPE_PARALLEL)light.warning+="Parallel light maps to an infinite Cycles Sun (approximation). "_s;
  if(nativeType==LIGHT_TYPE_AREA && LightInteger(*object,LIGHT_AREADETAILS_SHAPE)==LIGHT_AREADETAILS_SHAPE_SPHERE)
      light.warning+="Spherical C4D Area uses a Cycles spherical Point emitter (approximation). "_s;
  if(nativeType==LIGHT_TYPE_PHOTOMETRIC)light.warning+="IES distribution uses the Cycles parser; native photometric intensity units require visual calibration. "_s;
 }
 light.radius=((legacy&&!TagOverrides(tag,CC_LIGHT_OVERRIDE_SHAPE))?tag->GetDataInstanceRef().GetFloat(CC_LIGHT_RADIUS,10):real(CC_LIGHT_RADIUS,10))*kScale;
 light.spread=(legacy&&!TagOverrides(tag,CC_LIGHT_OVERRIDE_SHAPE))?tag->GetDataInstanceRef().GetFloat(CC_LIGHT_SPREAD,3.141592653589793):real(CC_LIGHT_SPREAD,3.141592653589793);
 light.sizeU=real(CC_LIGHT_SIZE_X,100)*kScale*sx;light.sizeV=real(CC_LIGHT_SIZE_Y,100)*kScale*sy;
 light.angle=real(CC_LIGHT_SPOT_ANGLE,0.7853981633974483);light.blend=real(CC_LIGHT_SPOT_BLEND,0);
 light.sunAngle=real(CC_LIGHT_SUN_ANGLE,0.00918043);
 light.flags=(boolean(CC_LIGHT_CAST_SHADOW,true)?delta::lighting::CastShadow:0)|
     (boolean(CC_LIGHT_MIS,true)?delta::lighting::Mis:0)|(boolean(CC_LIGHT_CAUSTICS,false)?delta::lighting::Caustics:0)|
     (boolean(CC_LIGHT_NORMALIZE,true)?delta::lighting::Normalize:0)|(boolean(CC_LIGHT_PORTAL,false)?delta::lighting::Portal:0)|
     (boolean(CC_LIGHT_FLIP,false)?delta::lighting::Flip:0);
 if(units==2)light.flags&=~delta::lighting::Normalize;
 if((light.flags&delta::lighting::Portal) && integer(CC_LIGHT_PORTAL_MODE,CC_LIGHT_PORTAL_ADDS_LIGHT)==CC_LIGHT_PORTAL_ADDS_LIGHT)
  light.flags|=delta::lighting::PortalEmits;
 if(light.flags&delta::lighting::Portal)light.warning+=(light.flags&delta::lighting::PortalEmits)?
  "Portal guides World sampling and adds the World it looks at, times Multiplier, like the source portal. "_s:
  "Portal guides World sampling only; it adds no light (Cycles portal). "_s;
 if((light.flags&delta::lighting::Portal) && type!=1 && type!=2)return Fail("Area Portal requires Rectangle or Disc."_s);
 light.bounces=UInt32(integer(CC_LIGHT_MAX_BOUNCES,1024));light.projection=UInt32(integer(CC_LIGHT_ENV_PROJECTION,0));
 light.colorspace=UInt32(integer(CC_LIGHT_COLORSPACE,0));light.iesStrength=real(CC_LIGHT_IES_STRENGTH,1);
 // Inactive source fields can contain arbitrary legacy values. Do not let an
 // unused cone/projection invalidate a different, otherwise supported type.
 if(type!=3){light.angle=0.7853981633974483;light.blend=0;}
 if(type!=4)light.sunAngle=0.00918043;
 if(type!=5){light.projection=0;light.flags&=~delta::lighting::Flip;}
 if(type!=0 && type!=3)light.iesStrength=1;
 light.visible=boolean(CC_LIGHT_EMITTER_VISIBLE,type==5);
 if(readLightResources)
 {
  const GeData image=value(CC_LIGHT_TEXTURE),ies=value(CC_LIGHT_IES_FILE);
  if(image.GetType()==DA_FILENAME)light.image=image.GetFilename().GetString();
  if(ies.GetType()==DA_FILENAME)light.ies=ies.GetFilename().GetString();
  // Standard lights/Sky can carry a classic material, read only declared Color links.
  if(!rs && !object->IsInstanceOf(Orssky) && !TagOverrides(tag,CC_LIGHT_OVERRIDE_MAPS))
   for(BaseTag *t=object->GetFirstTag();t;t=t->GetNext())if(t->IsInstanceOf(Ttexture))
   {
    auto *material=static_cast<TextureTag*>(t)->GetMaterial();if(!material || !material->IsInstanceOf(Mmaterial))continue;
    if(material->IsNodeBased())
    {light.warning+="Node-based Sky material requires an explicit HDRI path in Light Tag Maps Override; uniform source color retained. "_s;break;}
    const Bool luminance=sky && LightInteger(*material,MATERIAL_USE_LUMINANCE);
    if(sky && !ownEmission)
    {rgb=lux::Vector(*material,luminance?MATERIAL_LUMINANCE_COLOR:MATERIAL_COLOR_COLOR);intensity=lux::Real(*material,luminance?MATERIAL_LUMINANCE_BRIGHTNESS:MATERIAL_COLOR_BRIGHTNESS,1);}
    GeData linked;
    if(material->GetParameter(CreateDescID(DescLevel(luminance?MATERIAL_LUMINANCE_SHADER:MATERIAL_COLOR_SHADER)),linked,DESCFLAGS_GET::NONE))
    {
     auto *shader=static_cast<BaseShader*>(linked.GetLink(document,Xbase));
     for(Int depth=0;shader && depth<64;++depth)
     {
      if(shader->IsInstanceOf(Xbitmap)){light.image=LightFileParameter(shader,BITMAPSHADER_FILENAME);break;}
      const Int32 input=shader->IsInstanceOf(Xfilter)?SLA_FILTER_TEXTURE:shader->IsInstanceOf(Xcolorizer)?SLA_COLORIZER_TEXTURE:0;
      if(!input){light.warning+="Unsupported classic light color shader uses uniform color; use the Light Tag image input. "_s;break;}
      light.warning+="Filter/Colorizer processing bypassed through its declared input. "_s;
      GeData next;if(!shader->GetParameter(CreateDescID(DescLevel(input)),next,DESCFLAGS_GET::NONE))break;
      shader=static_cast<BaseShader*>(next.GetLink(document,Xbase));
      if(depth==63)light.warning+="Classic light shader depth/cycle limit reached. "_s;
     }
    }
    break;
   }
  if(rs && !TagOverrides(tag,CC_LIGHT_OVERRIDE_MAPS))
  {
   const Int32 rsType=LightInteger(*object,REDSHIFT_LIGHT_TYPE);
   if(type==5 && LightInteger(*object,REDSHIFT_LIGHT_DOME_ENVTYPE)!=REDSHIFT_LIGHT_DOME_ENVTYPE_SPHERICAL &&
      LightInteger(*object,REDSHIFT_LIGHT_DOME_ENVTYPE)!=REDSHIFT_LIGHT_DOME_ENVTYPE_MIRROR_BALL)
       light.warning+="Dome projection approximated as equirectangular. "_s;
   if(rsType==REDSHIFT_LIGHT_TYPE_IES && light.ies.IsEmpty())
       return UnsupportedLight(REDSHIFT_LIGHT_IES_PROFILE,0,"IES source has no accessible profile; select a file in Light Tag Maps Override."_s);
  }
  if(!rs && !sky && LightInteger(*object,LIGHT_TYPE)==LIGHT_TYPE_PHOTOMETRIC && light.ies.IsEmpty())
      return UnsupportedLight(LIGHT_PHOTOMETRIC_FILE,0,"Photometric light has no IES file."_s);
 }
 if(readLightResources && light.ies.IsPopulated() && type!=0 && type!=3)
     return UnsupportedLight(CC_LIGHT_IES_FILE,type,"IES profile requires a Point or Spot emitter; other shapes are not substituted."_s);
 if(object->IsInstanceOf(Orssky) && type==5)
 {
  // RS Sun & Sky -> Cycles Sky Texture in World (Blender's Sun + Sky setup). The sky owns
  // the sun direction; a linked RS Sun light is exported as its own Cycles Sun, so the sky
  // then omits its disc instead of doubling the sun.
  light.sky=true;light.image=String();
  const Int32 skyModel=LightInteger(*object,rssky::Model,rssky::ModelClearSky);
  light.skyModel=skyModel==rssky::ModelHosek?delta::lighting::Hosek:skyModel==rssky::ModelPreetham?delta::lighting::Preetham:delta::lighting::MultipleScattering;
  light.skyTurbidity=ClampValue(lux::Real(*object,rssky::Turbidity,2),1.0,10.0);
  const Vector ground=lux::Vector(*object,rssky::GroundColor);
  light.skyGroundAlbedo=ClampValue((ground.x+ground.y+ground.z)/3,0.0,1.0);
  light.skyOzone=ClampValue(lux::Real(*object,rssky::Ozone,0.35)/0.35,0.0,10.0); // RS 0.35 = Cycles 1 (Earth)
  light.skySunSize=ClampValue(0.009512*lux::Real(*object,rssky::DiskScale,1),0.0,1.6);
  light.skySunIntensity=ClampValue(lux::Real(*object,rssky::DiskIntensity,1),0.0,1e6);
  BaseObject *sun=nullptr;
  GeData link;
  if(object->GetParameter(CreateDescID(DescLevel(rssky::Sun)),link,DESCFLAGS_GET::NONE))
   sun=static_cast<BaseObject*>(link.GetLink(document,Obase));
  if(sun && !(sun->IsInstanceOf(Orslight) && LightInteger(*sun,REDSHIFT_LIGHT_TYPE)==REDSHIFT_LIGHT_TYPE_PHYSICALSUN))sun=nullptr;
  Vector toward;
  const Int32 mode=LightInteger(*object,rssky::PositionMode,rssky::PositionWidget);
  if(sun)toward=-sun->GetMg().sqmat.v3; // the sun light shines along +Z
  else if(mode==rssky::PositionWidget){toward=-light.normal;light.skyFollowsObject=true;} // arrow = object +Z = light travel
  else if(mode==rssky::PositionDirection)toward=lux::Vector(*object,rssky::Direction);
  else
  {
   // Altitude above the horizon; azimuth from +Z (north) toward +X (east).
   const Float altitude=lux::Real(*object,rssky::Altitude,0.7853981633974483),azimuth=lux::Real(*object,rssky::Azimuth,1.5707963267948966);
   toward=Vector(Cos(altitude)*Sin(azimuth),Sin(altitude),Cos(altitude)*Cos(azimuth));
   if(mode==rssky::PositionTimeLocation)light.warning+="RS Sun & Sky Time and Location is not evaluated; its Altitude/Azimuth values are used. "_s;
  }
  if(!(toward.GetLength()>1e-6))toward=Vector(0,1,0);
  light.skySun=toward.GetNormalized();light.skySunDisc=sun==nullptr;
  light.warning+="RS Sun & Sky maps to Cycles Sky Texture (Hosek/Preetham/Multiple Scattering); clouds, moon, stars, horizon and color adjustments are not translated. "_s;
 }
 if(readLightResources && light.image.IsPopulated() && type!=5)
     light.warning+="Light color image uses Cycles emitter UVs; source projection/texture graphs are not translated. "_s;
 rgb=Linear(rgb);
 if(rs && !ownEmission)
 {
  // The blackbody tint is already linear Rec.709: apply it after linearizing Color.
  Vector tint;Bool keepColor=true;
  if(RsLightTemperature(object,tint,keepColor))rgb=keepColor?Vector(rgb.x*tint.x,rgb.y*tint.y,rgb.z*tint.z):tint;
 }
 if(!LightColor(rgb.x,rgb.y,rgb.z))return Fail("Non-finite light color."_s);
 const Float unitScale=type==5 || type==4?1:units==0?100:units==2?3.141592653589793:1;
 light.strength=rgb*(intensity*unitScale*multiplier*Pow(2.0,exposure));
 // Cinema Inverse Square lights as RS renders them reach 40*b*R[cm]^2 W (1e9 at R=50 m).
 if(!LightColor(light.strength.x,light.strength.y,light.strength.z) || light.strength.x>1e15 || light.strength.y>1e15 || light.strength.z>1e15)
     return Fail("Light strength exceeds finite transport range."_s);
 if(!ownEmission && !legacy)
 {
  const auto emission=SourceLightEmission(object);
  if(type!=4 && type!=5){light.falloff=emission.falloff;light.falloffRadius=emission.falloffRadius*kScale;}
 }
 if(!(light.radius>=0 && light.radius<=1e6 && light.spread>=0 && light.spread<=3.141592653589793) ||
    ((type==1 || type==2) && !(light.sizeU>0 && light.sizeU<=1e6 && light.sizeV>0 && light.sizeV<=1e6)))return Fail("Invalid light size/spread."_s);
 return true;
}
