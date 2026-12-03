// SPDX-License-Identifier: GPL-3.0-or-later
// Inside GraphCapture: same owned parameter/link route as existing B/C nodes.
static const char *ExtraPort(UInt32 type,UInt32 socket)
{
 namespace m=delta::material;
 if(type==m::PrincipledExtended) {
  if(socket<=17)return kPrincipledInputs[socket-1];
  const char *names[]={"subsurface","subsurface_radius","subsurface_scale","subsurface_ior",
   "subsurface_anisotropy","subsurface_method","anisotropy","anisotropy_rotation","tangent",
   "thin_film_thickness","thin_film_ior","specular_tint","diffuse_roughness","coat_normal"};return names[socket-18];
 }
 if(type==m::Translucent){const char *p[]={"color","normal"};return p[socket-1];}
 if(type==m::Glass){const char *p[]={"color","roughness","ior","normal","thin_film_thickness","thin_film_ior"};return p[socket-1];}
 if(type==m::Metallic){const char *p[]={"color","edge_tint","roughness","anisotropy","rotation","normal","tangent","thin_film_thickness","thin_film_ior","eta","extinction","fresnel_mode"};return p[socket-1];}
 if(type==m::Toon){const char *p[]={"color","size","smooth","normal","component"};return p[socket-1];}
 if(type==m::NoiseTexture){const char *p[]={"vector","scale","detail","roughness","lacunarity","distortion","normalize","dimensions","noise_type","w","offset","gain"};return p[socket-1];}
 if(type==m::VoronoiTexture){const char *p[]={"vector","scale","detail","roughness","lacunarity","randomness","dimensions","feature","metric","normalize","w","smoothness","exponent"};return p[socket-1];}
 if(type==m::CheckerTexture){const char *p[]={"vector","color1","color2","scale"};return p[socket-1];}
 if(type==m::WaveTexture){const char *p[]={"vector","scale","distortion","detail","detail_scale","detail_roughness","phase_offset","wave_type","bands_direction","rings_direction","profile"};return p[socket-1];}
 if(type==m::MagicTexture){const char *p[]={"vector","scale","distortion","depth"};return p[socket-1];}
 if(type==m::BrickTexture){const char *p[]={"vector","color1","color2","mortar","scale","mortar_size","mortar_smooth","bias","brick_width","row_height","offset","offset_frequency","squash","squash_frequency"};return p[socket-1];}
 if(type==m::WhiteNoiseTexture){const char *p[]={"vector","w","dimensions"};return p[socket-1];}
 if(type==m::GaborTexture){const char *p[]={"vector","scale","frequency","anisotropy","orientation_2d","orientation_3d","gabor_type"};return p[socket-1];}
 if(type==m::GradientTexture){const char *p[]={"vector","gradient_type"};return p[socket-1];}
 if(type==m::Displacement){const char *p[]={"height","midlevel","scale","normal","space"};return p[socket-1];}
 if(type==m::VectorDisplacement){const char *p[]={"vector","midlevel","scale","space"};return p[socket-1];}
 if(type==m::ScalarMath){const char *p[]={"value1","value2","value3","operation","clamp"};return p[socket-1];}
 if(type==m::VectorMath){const char *p[]={"vector1","vector2","vector3","scale","operation"};return p[socket-1];}
 if(type==m::Fresnel)return socket==1?"ior":"normal";
 if(type==m::LayerWeight)return socket==1?"blend":"normal";
 if(type==m::Wireframe)return socket==1?"size":"pixel_size";
 if(type==m::HueSaturation){const char *p[]={"hue","saturation","value","factor","color"};return p[socket-1];}
 if(type==m::BrightContrast){const char *p[]={"color","bright","contrast"};return p[socket-1];}
 if(type==m::GammaNode)return socket==1?"color":"gamma";
 if(type==m::InvertNode)return socket==1?"factor":"color";
 if(type==m::MapRange){const char *p[]={"value","from_min","from_max","to_min","to_max","steps","range_type","clamp"};return p[socket-1];}
 if(type==m::ClampNode){const char *p[]={"value","min","max","clamp_type"};return p[socket-1];}
 if(type==m::SeparateColor)return socket==1?"color":"mode";
 if(type==m::CombineColor){const char *p[]={"red","green","blue","mode"};return p[socket-1];}
 if(type==m::AmbientOcclusion){const char *p[]={"color","distance","normal","samples","inside","only_local"};return p[socket-1];}
 if(type==m::Bevel){const char *p[]={"radius","normal","samples"};return p[socket-1];}
 if(type==m::DiffuseBsdf){const char *p[]={"color","roughness","normal"};return p[socket-1];}
 if(type==m::GlossyBsdf){const char *p[]={"color","roughness","anisotropy","rotation","normal","tangent","distribution"};return p[socket-1];}
 if(type==m::SeparateXYZ)return "vector";
 if(type==m::CombineXYZ){const char *p[]={"x","y","z"};return p[socket-1];}
 if(type==m::VectorTransform){const char *p[]={"transform_type","convert_from","convert_to","vector"};return p[socket-1];}
 if(type==m::MappingTyped){const char *p[]={"location","rotation","scale","mapping_type"};return p[socket-1];}
 if(type==m::PrincipledVolume){const char *p[]={"color","density","anisotropy","absorption_color","emission_strength","emission_color","blackbody_intensity","blackbody_tint","temperature"};return p[socket-1];}
 if(type==m::VolumeScatter){const char *p[]={"color","density","anisotropy"};return p[socket-1];}
 if(type==m::VolumeAbsorption)return socket==1?"color":"density";

 if(type==m::VolumeAttribute)return "grid";
 if(type==m::HairBsdf){const char *p[]={"color","offset","roughness_u","roughness_v","component","tangent"};return p[socket-1];}
 if(type==m::PrincipledHair){const char *p[]={"color","melanin","melanin_redness","tint","absorption_coefficient","aspect_ratio","roughness","radial_roughness","coat","ior","offset","random_roughness","random_color","r_lobe","tt_lobe","trt_lobe","parametrization","model"};return p[socket-1];}
 return "factor";
}
// Pinned Cycles NodeMathType order; the wire word is the native enum value.
static constexpr const char *kMathOperations[]={"add","subtract","multiply","divide","sine","cosine","tangent","arcsine","arccosine",
 "arctangent","power","logarithm","minimum","maximum","round","less_than","greater_than","modulo","absolute","arctan2","floor","ceil",
 "fraction","sqrt","inverse_sqrt","sign","exponent","radians","degrees","sinh","cosh","tanh","trunc","snap","wrap","compare",
 "multiply_add","pingpong","smooth_min","smooth_max","floored_modulo"};
// Pinned Cycles NodeVectorMathType order.
static constexpr const char *kVectorMathOperations[]={"add","subtract","multiply","divide","cross_product","project","reflect",
 "dot_product","distance","length","scale","normalize","snap","floor","ceil","modulo","fraction","absolute","minimum","maximum",
 "wrap","sine","cosine","tangent","refract","faceforward","multiply_add","power","sign","round"};
// Procedural enum port choices in wire order (material_nodes_ext_wire.inc).
static constexpr const char *kDimensions[]={"1d","2d","3d","4d"};
static constexpr const char *kNoiseTypes[]={"fbm","multifractal","hybrid_multifractal","ridged_multifractal","hetero_terrain"};
static constexpr const char *kVoronoiFeatures[]={"f1","f2","smooth_f1","distance_to_edge","n_sphere_radius"};
static constexpr const char *kVoronoiMetrics[]={"euclidean","manhattan","chebychev","minkowski"};
static constexpr const char *kWaveTypes[]={"bands","rings"};
static constexpr const char *kWaveBands[]={"x","y","z","diagonal"};
static constexpr const char *kWaveRings[]={"x","y","z","spherical"};
static constexpr const char *kWaveProfiles[]={"sine","saw","triangle"};
static constexpr const char *kGaborTypes[]={"2d","3d"};
static constexpr const char *kDisplacementSpaces[]={"object","world"};
static constexpr const char *kVectorDisplacementSpaces[]={"tangent","object","world"};
// Displacement Scale is authored in C4D centimetres; the worker scene is in metres (kScale).
static constexpr Float kDisplacementUnit=0.01;
// Word default when the port is missing (older asset): Blender/Cycles node defaults.
static UInt32 ExtraWordDefault(UInt32 type,UInt32 socket)
{
 namespace m=delta::material;
 if(type==m::PrincipledExtended||(type==m::PrincipledHair&&socket==18))return 1;
 if(type==m::NoiseTexture)return socket==7?1:(socket==8?2:0);   // normalize on, 3D, fBM
 if(type==m::VoronoiTexture)return socket==7?2:0;               // 3D, F1, Euclidean, normalize off
 if(type==m::MagicTexture)return 2;                             // Depth
 if(type==m::BrickTexture)return 2;                             // Offset/Squash Frequency
 if(type==m::WhiteNoiseTexture)return 2;                        // 3D
 if(type==m::MapRange)return socket==8?1:0;                     // Linear, Clamp on
 if(type==m::AmbientOcclusion)return socket==4?16:0;            // 16 samples
 if(type==m::Bevel)return 4;                                    // 4 samples
 if(type==m::GlossyBsdf)return 3;                               // Multiscatter GGX
 if(type==m::VectorTransform)return socket==1||socket==3?1:0;   // Vector, World -> Object
 return 0;
}
static Bool SameWireVector(const Vector& a,const Vector& b)
{
 return Float32(a.x)==Float32(b.x) && Float32(a.y)==Float32(b.y) && Float32(a.z)==Float32(b.z);
}
// Fallbacks for a port missing from an older saved asset / DB mismatch. Per node type
// (Cycles/Blender node defaults), so a missing Glass IOR or Metallic Thin Film IOR is
// not 0 (rejected by ValidNewParameter) and missing colors are not black.
static Float ExtraDefault(UInt32 type,UInt32 socket)
{
 namespace m=delta::material;
 switch(type) {
  case m::PrincipledExtended:return socket==20?.005:(socket==21?1.4:(socket==23?1:(socket==28?1.33:0)));
  case m::Glass:return socket==3?1.5:(socket==6?1.33:0); // roughness 0, thickness 0
  case m::Metallic:return socket==3?.5:(socket==9?1.33:0); // anisotropy/rotation/thickness 0
  case m::Toon:return socket==2?.5:0; // size .5, smooth 0
  case m::NoiseTexture:return socket==2?5:(socket==3?2:(socket==4?.5:(socket==5?2:(socket==12?1:0))));
  case m::VoronoiTexture:return socket==2?5:(socket==4?.5:(socket==5?2:(socket==6?1:(socket==12?1:(socket==13?.5:0)))));
  case m::CheckerTexture:return 5;                     // Scale
  case m::WaveTexture:{static const Float d[]={0,5,0,2,1,.5,0};return socket<=7?d[socket-1]:0;}
  case m::MagicTexture:return socket==2?5:1;           // Scale 5, Distortion 1
  case m::BrickTexture:{static const Float d[]={0,0,0,0,5,.02,.1,0,.5,.25,.5,0,1,0};return socket<=14?d[socket-1]:0;}
  case m::GaborTexture:return socket==2?5:(socket==3?2:(socket==4?1:(socket==5?45:0))); // Orientation 2D in degrees
  case m::Displacement:return socket==2?.5:(socket==3?10:0);   // Midlevel .5, Scale 10 cm (converted below)
  case m::VectorDisplacement:return socket==3?10:0;           // Midlevel 0, Scale 10 cm
  case m::ScalarMath:return .5; // Blender Math defaults 0.5 for all three values
  case m::VectorMath:return socket==4?1:0; // Scale 1
  case m::Fresnel:return socket==1?1.5:0;
  case m::LayerWeight:return socket==1?.5:0;
  case m::Wireframe:return 1; // Size 1 cm
  case m::HueSaturation:return socket==1?.5:1;           // Hue .5, Saturation/Value/Fac 1
  case m::GammaNode:return socket==2?1:0;
  case m::InvertNode:return socket==1?1:0;
  case m::MapRange:return socket==1||socket==3||socket==5?1:(socket==6?4:0);
  case m::ClampNode:return socket==1||socket==3?1:0;
  case m::AmbientOcclusion:return socket==2?100:0;        // Distance 100 cm
  case m::Bevel:return socket==1?5:0;                     // Radius 5 cm
  case m::GlossyBsdf:return socket==2?.5:0;
  case m::PrincipledVolume:return socket==2?1:(socket==9?1000:0); // density 1, temperature 1000 K
  case m::VolumeScatter:case m::VolumeAbsorption:return socket==2?1:0;
  case m::HairBsdf:return socket==3||socket==4?.2:0; // roughness U/V .2, offset 0 (radians)
  case m::PrincipledHair: { // Blender/Cycles defaults; Offset is authored in degrees (converted below)
   static const Float d[]={0,.8,1,0,0,.85,.3,.3,0,1.55,2,0,0,1,1,1};return socket<=16?d[socket-1]:0; }
  default:return 0;
 }
}
static Vector ExtraVectorDefault(UInt32 type,UInt32 socket)
{
 namespace m=delta::material;
 switch(type) {
  case m::PrincipledExtended:return socket==19?Vector(1,.2,.1):(socket==29?Vector(1):Vector(0));
  case m::Translucent:case m::Toon:return socket==1?Vector(.8):Vector(0);
  case m::PrincipledVolume:return socket==1?Vector(.5):((socket==6 || socket==8)?Vector(1):Vector(0));
  case m::VolumeScatter:case m::VolumeAbsorption:return socket==1?Vector(.8):Vector(0);
  case m::HairBsdf:return socket==1?Vector(.8):Vector(0);
  case m::PrincipledHair:return socket==1?Vector(.017513,.005763,.002059):(socket==4?Vector(1):(socket==5?Vector(.245531,.52,1.365):Vector(0)));
  case m::Glass:return socket==1?Vector(1):Vector(0);
  case m::CheckerTexture:case m::BrickTexture:return socket==2?Vector(.8):(socket==3?Vector(.2):Vector(0));
  case m::GaborTexture:return socket==6?Vector(1.41421356,1.41421356,0):Vector(0); // Cycles Orientation 3D default
  case m::HueSaturation:return socket==5?Vector(.8):Vector(0);
  case m::BrightContrast:case m::GammaNode:case m::AmbientOcclusion:return socket==1?Vector(1):Vector(0);
  case m::SeparateColor:case m::DiffuseBsdf:case m::GlossyBsdf:return socket==1?Vector(.8):Vector(0);
  case m::MappingTyped:return socket==3?Vector(1):Vector(0); // Scale 1
  case m::Metallic:
   if(socket==1)return Vector(.617,.577,.540);
   if(socket==2)return Vector(.695,.726,.770);
   if(socket==10)return Vector(2.757,2.513,2.231); // IOR (gold-like default of Cycles)
   if(socket==11)return Vector(3.867,3.404,3.009); // extinction
   return Vector(0);
  default:return Vector(0);
 }
}
maxon::Result<Bool> ExtendedSurface(const maxon::GraphNode& node)
{
 iferr_scope;
 namespace m=delta::material;
 for(UInt32 socket=18;socket<=31;++socket) {
  const char* name=ExtraPort(m::PrincipledExtended,socket);
  const auto port=node.GetInputs().FindChild(maxon::Id(name)) iferr_return;
  if(!port.IsValid())continue; // Saved pre-extension graphs need no migration.
  const auto wire=ImageSource(port,&result.inputRejected) iferr_return;
  if(wire.IsValid())return true;
  const UInt32 type=m::ParameterType(m::PrincipledExtended,socket);
  if(type==m::Vector3){const auto value=Value<Vector>(node,name,true,&result.inputRejected) iferr_return;if(!SameWireVector(value,ExtraVectorDefault(m::PrincipledExtended,socket)))return true;}
  else if(type==m::Color3){const auto value=Value<maxon::Color>(node,name,true,&result.inputRejected) iferr_return;if(!SameWireVector(Vector(value.r,value.g,value.b),ExtraVectorDefault(m::PrincipledExtended,socket)))return true;}
  else if(type==m::Word){const char *choices[]={"burley","random_walk","random_walk_skin","random_walk_legacy"};const auto value=ImageOption(node,name,choices,4,&result.inputRejected) iferr_return;if(value!=1)return true;}
  else {const auto value=Value<Float>(node,name,true,&result.inputRejected) iferr_return;if(Float32(value)!=Float32(ExtraDefault(m::PrincipledExtended,socket)))return true;}
 }
 return false;
}
maxon::Result<void> ExtraParameters(const maxon::GraphNode& node,UInt32 id,UInt32 type,const maxon::GraphNode& context)
{
 iferr_scope;
 namespace m=delta::material;
 if(type==m::VertexAttribute || type==m::ColorAttribute) {
  // Name of a Vertex Color / Vertex Map tag (Mesh field 8). Empty Color Attribute = first Vertex Color tag.
  const auto name=OptionalValue<maxon::String>(node,"attribute_name",maxon::String(),false,&result.inputRejected) iferr_return;
  return Text(id,1,String(name));
 }
 if(type==m::ColorRamp) {
  const auto gradient=node.GetInputs().FindChild(maxon::Id("gradient")) iferr_return;
  if(!gradient.IsValid())return RejectMaterialInput(&result.inputRejected,"Color Ramp gradient bundle is missing."_s);
  maxon::BaseArray<UChar> table;
  iferr(ramp::Bake(gradient,table)) {
   result.inputRejected=true;return err; // Unsupported gradient is not pending image IO.
  }
  Parameter(id,2,m::FloatTable,table.GetFirst(),table.GetCount()) iferr_return;
  const Float factor=Value<Float>(node,"factor",true,&result.inputRejected) iferr_return;
  Scalar(id,1,factor) iferr_return;
  Word(id,3,1) iferr_return; // SDK interpolation already baked into native Cycles table.
  Input(node,"factor",id,1,m::Scalar,2,context) iferr_return;
  return maxon::OK;
 }
 for(UInt32 socket=type==m::PrincipledExtended?18:1;socket<=m::ParameterCount(type);++socket) {
  const char* name=ExtraPort(type,socket);const UInt32 expected=m::ParameterType(type,socket);
  const auto port=node.GetInputs().FindChild(maxon::Id(name)) iferr_return;
  if(expected==m::Word) {
   UInt32 value=ExtraWordDefault(type,socket);
   if(port.IsValid()) {
    if((type==m::NoiseTexture&&socket==7)||(type==m::VoronoiTexture&&socket==10)){const Bool enabled=Value<Bool>(node,name,false,&result.inputRejected) iferr_return;value=enabled?1:0;}
    else if((type==m::NoiseTexture&&socket==8)||(type==m::VoronoiTexture&&socket==7)||type==m::WhiteNoiseTexture){value=ImageOption(node,name,kDimensions,4,&result.inputRejected) iferr_return;}
    else if(type==m::NoiseTexture){value=ImageOption(node,name,kNoiseTypes,5,&result.inputRejected) iferr_return;}
    else if(type==m::VoronoiTexture&&socket==8){value=ImageOption(node,name,kVoronoiFeatures,5,&result.inputRejected) iferr_return;}
    else if(type==m::VoronoiTexture){value=ImageOption(node,name,kVoronoiMetrics,4,&result.inputRejected) iferr_return;}
    else if(type==m::WaveTexture){
     if(socket==8){value=ImageOption(node,name,kWaveTypes,2,&result.inputRejected) iferr_return;}
     else if(socket==9){value=ImageOption(node,name,kWaveBands,4,&result.inputRejected) iferr_return;}
     else if(socket==10){value=ImageOption(node,name,kWaveRings,4,&result.inputRejected) iferr_return;}
     else {value=ImageOption(node,name,kWaveProfiles,3,&result.inputRejected) iferr_return;}
    }
    else if(type==m::GaborTexture){value=ImageOption(node,name,kGaborTypes,2,&result.inputRejected) iferr_return;}
    else if(type==m::Displacement){value=ImageOption(node,name,kDisplacementSpaces,2,&result.inputRejected) iferr_return;}
    else if(type==m::VectorDisplacement){value=ImageOption(node,name,kVectorDisplacementSpaces,3,&result.inputRejected) iferr_return;}
    else if(type==m::MagicTexture||type==m::BrickTexture){
     const maxon::Int count=Value<maxon::Int>(node,name,true,&result.inputRejected) iferr_return;
     value=UInt32(type==m::MagicTexture?ClampValue(count,maxon::Int(0),maxon::Int(10)):ClampValue(count,maxon::Int(1),maxon::Int(99)));
    }
    else if((type==m::ScalarMath&&socket==5)||type==m::Wireframe||(type==m::MapRange&&socket==8)||(type==m::AmbientOcclusion&&socket>=5))
    {const Bool enabled=Value<Bool>(node,name,false,&result.inputRejected) iferr_return;value=enabled?1:0;}
    else if(type==m::AmbientOcclusion||type==m::Bevel)
    {
     const maxon::Int count=Value<maxon::Int>(node,name,true,&result.inputRejected) iferr_return;
     value=UInt32(ClampValue(count,maxon::Int(1),maxon::Int(type==m::Bevel?16:128)));
    }
    else if(type==m::MapRange){const char *choices[]={"linear","stepped","smoothstep","smootherstep"};value=ImageOption(node,name,choices,4,&result.inputRejected) iferr_return;}
    else if(type==m::ClampNode){const char *choices[]={"minmax","range"};value=ImageOption(node,name,choices,2,&result.inputRejected) iferr_return;}
    else if(type==m::SeparateColor||type==m::CombineColor){const char *choices[]={"rgb","hsv","hsl"};value=ImageOption(node,name,choices,3,&result.inputRejected) iferr_return;}
    else if(type==m::GlossyBsdf){const char *choices[]={"beckmann","ggx","ashikhmin_shirley","multi_ggx"};value=ImageOption(node,name,choices,4,&result.inputRejected) iferr_return;}
    else if(type==m::VectorTransform&&socket==1){const char *choices[]={"point","vector","normal"};value=ImageOption(node,name,choices,3,&result.inputRejected) iferr_return;}
    else if(type==m::VectorTransform){const char *choices[]={"world","object","camera"};value=ImageOption(node,name,choices,3,&result.inputRejected) iferr_return;}
    else if(type==m::MappingTyped){const char *choices[]={"point","texture","vector","normal"};value=ImageOption(node,name,choices,4,&result.inputRejected) iferr_return;}
    else if(type==m::ScalarMath){value=ImageOption(node,name,kMathOperations,41,&result.inputRejected) iferr_return;}
    else if(type==m::VectorMath){value=ImageOption(node,name,kVectorMathOperations,30,&result.inputRejected) iferr_return;}
    else if(type==m::PrincipledExtended){const char *choices[]={"burley","random_walk","random_walk_skin","random_walk_legacy"};value=ImageOption(node,name,choices,4,&result.inputRejected) iferr_return;}
    else if(type==m::VolumeAttribute){const char *choices[]={"density","color","flame","heat","temperature","velocity"};value=ImageOption(node,name,choices,6,&result.inputRejected) iferr_return;}
    else if(type==m::HairBsdf){const char *choices[]={"reflection","transmission"};value=ImageOption(node,name,choices,2,&result.inputRejected) iferr_return;}
    else if(type==m::PrincipledHair&&socket==17){const char *choices[]={"direct","melanin","absorption"};value=ImageOption(node,name,choices,3,&result.inputRejected) iferr_return;}
    else if(type==m::PrincipledHair){const char *choices[]={"chiang","huang"};value=ImageOption(node,name,choices,2,&result.inputRejected) iferr_return;}
    else if(type==m::Toon){const char *choices[]={"diffuse","glossy"};value=ImageOption(node,name,choices,2,&result.inputRejected) iferr_return;}
    else if(type==m::GradientTexture){const char *choices[]={"linear","quadratic","easing","diagonal","spherical","quadratic_sphere","radial"};value=ImageOption(node,name,choices,7,&result.inputRejected) iferr_return;}
    else {const char *choices[]={"f82","physical_conductor"};value=ImageOption(node,name,choices,2,&result.inputRejected) iferr_return;}
   }
   Word(id,socket,value) iferr_return;continue;
  }
  if(expected==m::Color3) {
   const Vector fallback=ExtraVectorDefault(type,socket);
   maxon::Color value(fallback.x,fallback.y,fallback.z);
   if(port.IsValid()){value=Value<maxon::Color>(node,name,true,&result.inputRejected) iferr_return;}
   VectorValue(id,socket,Vector(value.r,value.g,value.b),m::Color3) iferr_return;
  }
  else if(expected==m::Vector3) {
   Vector value=ExtraVectorDefault(type,socket);
   if(port.IsValid()){value=Value<Vector>(node,name,true,&result.inputRejected) iferr_return;}
   if(type==m::MappingTyped&&socket==2)value*=3.14159265358979323846/180.0; // Rotation: degrees -> radians
   VectorValue(id,socket,value) iferr_return;
  }
  else {
   Float value=ExtraDefault(type,socket);
   if(port.IsValid()){value=Value<Float>(node,name,true,&result.inputRejected) iferr_return;}
   // Degrees -> radians; displacement Scale: C4D centimetres -> worker metres (like Bump Distance).
   if((type==m::Displacement||type==m::VectorDisplacement)&&socket==3)value*=kDisplacementUnit;
   // AO Distance / Bevel Radius: centimetres -> worker metres.
   if((type==m::AmbientOcclusion&&socket==2)||(type==m::Bevel&&socket==1))value*=kDisplacementUnit;
   // Wireframe Size: centimetres -> worker metres, unless it is a pixel width.
   if(type==m::Wireframe&&socket==1)
   {
    const Bool pixels=OptionalValue<Bool>(node,"pixel_size",false,false,&result.inputRejected) iferr_return;
    if(!pixels)value*=kDisplacementUnit;
   }
   Scalar(id,socket,((type==m::PrincipledHair&&socket==11)||(type==m::HairBsdf&&socket==2)||(type==m::GaborTexture&&socket==5))?value*(3.14159265358979323846/180.0):value) iferr_return;
  }
  // Node properties (Brick Offset/Squash) have no Cycles input socket: value only.
  // Vector Displacement Vector is a colour socket carrying offsets: data role, not colour.
  if(port.IsValid() && m::InputType(type,socket)!=m::Invalid){Input(node,name,id,socket,expected,(expected==m::Color3&&type!=m::VectorDisplacement)?1:2,context) iferr_return;}
  if(result.pendingImages)return maxon::OK;
  // Procedural vector left unconnected: tag UV/projection (+ UV Context on top),
  // like Image Texture, instead of Cycles' Generated coordinates.
  if(socket==1 && m::IsProceduralTexture(type)) {
   maxon::GraphNode wire;
   if(port.IsValid()){wire=ImageSource(port,&result.inputRejected) iferr_return;}
   if(!wire.IsValid()){const UInt32 mapped=Coordinates(context,true) iferr_return;LinkTo(mapped,0,id,1) iferr_return;}
  }
 }
 if(type==m::MappingTyped)
 {
  // Vector is wire socket 5 (not a stored parameter); unconnected: tag UV, like procedural textures.
  const auto port=node.GetInputs().FindChild(maxon::Id("vector")) iferr_return;
  maxon::GraphNode wire;
  if(port.IsValid()){wire=ImageSource(port,&result.inputRejected) iferr_return;}
  if(wire.IsValid()){Input(node,"vector",id,5,m::Vector3,2,context) iferr_return;}
  else {const UInt32 mapped=Coordinates(context,true) iferr_return;LinkTo(mapped,0,id,5) iferr_return;}
 }
 return maxon::OK;
}
// Ramp: one node like Redshift Ramp. Factor source:
//   UV Map - Cycles Gradient Texture (Mapping = gradient type) on the UV/projection
//            coordinates of the UV Context, as Image/Noise do;
//   Alt    - the Alt Input value or wire;
//   Auto   - Alt when Alt Input is connected, else UV Map.
// Adjust (Exposure, Old/New Range, Invert) is one affine step a*f+b, done by the native
// MULTIPLY_ADD node (ColorAdjust); identity adds no node. Then Color Ramp with the baked
// knot table. No new wire node types: the worker already renders this chain.
maxon::Result<Spec> VisitRamp(const maxon::GraphNode& node,const maxon::Id& outputId,const maxon::GraphNode& inherited,UInt32 role)
{
 iferr_scope;
 namespace m=delta::material;
 (void)role;
 UInt32 out=0;
 if(outputId==maxon::Id("color"))out=0;
 else if(outputId==maxon::Id("alpha"))out=1;
 else return RejectMaterialInput(&result.inputRejected,"Unsupported Ramp output."_s);
 const maxon::GraphNode context=EffectiveContext(node,inherited) iferr_return;
 maxon::GraphNode altWire;
 {
  const auto port=node.GetInputs().FindChild(maxon::Id("alt_input")) iferr_return;
  if(port.IsValid()){altWire=ImageSource(port,&result.inputRejected) iferr_return;}
 }
 // Switch: a wired Alt Input colours that input, otherwise the gradient (UV). Source
 // UV / Alt only force one side; any other value acts as Auto, never rejects the material.
 maxon::InternedId source;
 {
  const auto port=node.GetInputs().FindChild(maxon::Id("source")) iferr_return;
  if(port.IsValid())
  {
   Bool ignored=false;
   const auto value=Value<maxon::InternedId>(node,"source",false,&ignored);
   if(value==maxon::OK && !ignored)source=value.GetValue();
  }
 }
 const Bool useAlt=source==maxon::Id("alt") || (source!=maxon::Id("uv") && altWire.IsValid());
 // Adjust as a*f+b.
 const Float exposure=OptionalValue<Float>(node,"exposure",0.0,false,&result.inputRejected) iferr_return;
 const Float oldMin=OptionalValue<Float>(node,"old_min",0.0,false,&result.inputRejected) iferr_return;
 const Float oldMax=OptionalValue<Float>(node,"old_max",1.0,false,&result.inputRejected) iferr_return;
 const Float newMin=OptionalValue<Float>(node,"new_min",0.0,false,&result.inputRejected) iferr_return;
 const Float newMax=OptionalValue<Float>(node,"new_max",1.0,false,&result.inputRejected) iferr_return;
 const Bool invert=OptionalValue<Bool>(node,"invert",false,false,&result.inputRejected) iferr_return;
 const Float span=oldMax-oldMin;
 const Float scale=Abs(span)>1e-9?(newMax-newMin)/span:0.0;
 Float a=Pow(2.0,exposure)*scale,b=newMin-oldMin*scale;
 if(invert){a=-a;b=1.0-b;}
 const Bool identity=Abs(a-1.0)<1e-9 && Abs(b)<1e-9;
 // Color Ramp with the knots.
 const UInt32 rampNode=AddNode(m::ColorRamp) iferr_return;
 {
  const auto gradient=node.GetInputs().FindChild(maxon::Id("gradient")) iferr_return;
  if(!gradient.IsValid())return RejectMaterialInput(&result.inputRejected,"Ramp gradient bundle is missing."_s);
  maxon::BaseArray<UChar> table;
  iferr(ramp::Bake(gradient,table)) {result.inputRejected=true;return err;}
  Parameter(rampNode,2,m::FloatTable,table.GetFirst(),table.GetCount()) iferr_return;
  Word(rampNode,3,1) iferr_return;
 }
 // Factor source -> (adjust) -> ramp factor.
 UInt32 target=rampNode,targetSocket=1;
 if(!identity)
 {
  const UInt32 adjust=AddNode(m::ColorAdjust) iferr_return;
  VectorValue(adjust,2,Vector(a,a,a),m::Color3) iferr_return;
  VectorValue(adjust,3,Vector(b,b,b),m::Color3) iferr_return;
  LinkTo(adjust,0,rampNode,1) iferr_return;
  target=adjust;targetSocket=1;
 }
 if(useAlt)
 {
  // A wired Alt Input (Image, Noise...) has no constant: reading its effective value
  // rejects the material (magenta). Read the constant only when unwired.
  Float alt=0.5;
  if(!altWire.IsValid()){alt=OptionalValue<Float>(node,"alt_input",0.5,false,&result.inputRejected) iferr_return;}
  if(target==rampNode){Scalar(rampNode,1,alt) iferr_return;}
  else {VectorValue(target,1,Vector(alt,alt,alt),m::Color3) iferr_return;}
  if(altWire.IsValid()){Input(node,"alt_input",target,targetSocket,target==rampNode?m::Scalar:m::Color3,2,context) iferr_return;}
 }
 else
 {
  const UInt32 gradient=AddNode(m::GradientTexture) iferr_return;
  const char *types[]={"linear","quadratic","easing","diagonal","spherical","quadratic_sphere","radial"};
  const UInt32 mapping=ImageOption(node,"mapping",types,7,&result.inputRejected) iferr_return;
  VectorValue(gradient,1,Vector(0)) iferr_return;
  Word(gradient,2,mapping) iferr_return;
  const UInt32 coordinates=Coordinates(context,true) iferr_return;
  LinkTo(coordinates,0,gradient,1) iferr_return;
  if(target==rampNode){Scalar(rampNode,1,0.5) iferr_return;}
  else {VectorValue(target,1,Vector(0.5),m::Color3) iferr_return;}
  LinkTo(gradient,1,target,targetSocket) iferr_return; // Gradient output 1 = Fac
 }
 if(target!=rampNode){Scalar(rampNode,1,0.5) iferr_return;}
 if(result.pendingImages)return Spec{};
 return Spec{rampNode,out};
}
