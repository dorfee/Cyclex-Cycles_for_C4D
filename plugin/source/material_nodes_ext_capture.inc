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
 if(type==m::NoiseTexture){const char *p[]={"vector","scale","detail","roughness","lacunarity","distortion","normalize"};return p[socket-1];}
 if(type==m::VoronoiTexture){const char *p[]={"vector","scale","detail","roughness","lacunarity","randomness"};return p[socket-1];}
 if(type==m::GradientTexture){const char *p[]={"vector","gradient_type"};return p[socket-1];}
 if(type==m::ScalarMath){const char *p[]={"value1","value2","value3","operation","clamp"};return p[socket-1];}
 if(type==m::VectorMath){const char *p[]={"vector1","vector2","vector3","scale","operation"};return p[socket-1];}
 if(type==m::Fresnel)return socket==1?"ior":"normal";
 if(type==m::LayerWeight)return socket==1?"blend":"normal";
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
  case m::NoiseTexture:return socket==2?5:(socket==3?2:(socket==4?.5:(socket==5?2:0)));
  case m::VoronoiTexture:return socket==2?5:(socket==4?.5:(socket==5?2:(socket==6?1:0)));
  case m::ScalarMath:return .5; // Blender Math defaults 0.5 for all three values
  case m::VectorMath:return socket==4?1:0; // Scale 1
  case m::Fresnel:return socket==1?1.5:0;
  case m::LayerWeight:return socket==1?.5:0;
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
   UInt32 value=(type==m::PrincipledExtended||(type==m::PrincipledHair&&socket==18))?1:0;
   if(port.IsValid()) {
    if(type==m::NoiseTexture){const Bool enabled=Value<Bool>(node,name,false,&result.inputRejected) iferr_return;value=enabled?1:0;}
    else if(type==m::ScalarMath&&socket==5){const Bool enabled=Value<Bool>(node,name,false,&result.inputRejected) iferr_return;value=enabled?1:0;}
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
   VectorValue(id,socket,value) iferr_return;
  }
  else {
   Float value=ExtraDefault(type,socket);
   if(port.IsValid()){value=Value<Float>(node,name,true,&result.inputRejected) iferr_return;}
   Scalar(id,socket,((type==m::PrincipledHair&&socket==11)||(type==m::HairBsdf&&socket==2))?value*(3.14159265358979323846/180.0):value) iferr_return;
  }
  if(port.IsValid()){Input(node,name,id,socket,expected,expected==m::Color3?1:2,context) iferr_return;}
  if(result.pendingImages)return maxon::OK;
  // Procedural vector left unconnected: tag UV/projection (+ UV Context on top),
  // like Image Texture, instead of Cycles' Generated coordinates.
  if(socket==1 && (type==m::NoiseTexture || type==m::VoronoiTexture || type==m::GradientTexture)) {
   maxon::GraphNode wire;
   if(port.IsValid()){wire=ImageSource(port,&result.inputRejected) iferr_return;}
   if(!wire.IsValid()){const UInt32 mapped=Coordinates(context,true) iferr_return;LinkTo(mapped,0,id,1) iferr_return;}
  }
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
 const char *sources[]={"auto","uv","alt"};
 const UInt32 source=ImageOption(node,"source",sources,3,&result.inputRejected) iferr_return;
 maxon::GraphNode altWire;
 {
  const auto port=node.GetInputs().FindChild(maxon::Id("alt_input")) iferr_return;
  if(port.IsValid()){altWire=ImageSource(port,&result.inputRejected) iferr_return;}
 }
 const Bool useAlt=source==2 || (source==0 && altWire.IsValid());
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
  const Float alt=OptionalValue<Float>(node,"alt_input",0.5,false,&result.inputRejected) iferr_return;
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
