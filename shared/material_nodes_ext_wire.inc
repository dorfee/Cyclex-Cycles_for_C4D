// SPDX-License-Identifier: GPL-3.0-or-later
// Included in delta::material after the original, stable type IDs. Native Cycles
// adapters only; no new closure, noise kernel or renderer implementation.
constexpr unsigned kNodesExtension = 1, kRampSamples = 256, kRampBytes = kRampSamples * 16;
inline bool IsPrincipled(unsigned type) { return type == Principled || type == PrincipledExtended; }
inline bool IsNewNode(unsigned type) { return type >= PrincipledExtended && type <= VolumeAttribute; }
// MaterialNodes=2 adds Gradient Texture; =3 the Displacement root with its method
// word (Bump/True/Both); =4 Math and Vector Math;
// =5 Fresnel, Layer Weight, Light Path, Geometry, Object Info; =6 volume output and
// Principled Volume / Volume Scatter / Volume Absorption; =8 Principled Hair BSDF, Hair BSDF, Hair Info, Strand Colour; =9 Volume Attribute (grid word). A worker
// reports its highest level; a level-1 worker never receives level-2 node types.
inline unsigned NodesLevel(unsigned type) { return type==VolumeAttribute ? 9u : type>=PrincipledHair && type<=HairBsdf ? 8u : type>=VolumeOutput && type<=VolumeAbsorption ? 6u : type>=Fresnel && type<=ObjectInfo ? 5u : type==ScalarMath || type==VectorMath ? 4u : type==Displacement ? 3u : (type==GradientTexture ? 2u : (IsNewNode(type) ? 1u : 0u)); }
inline unsigned NodesCapability(const char *p, unsigned n)
{
 const char token[] = "MaterialNodes=";
 const unsigned t=sizeof(token)-1;
 unsigned level=0;
 for (unsigned i=0; i+t+1<=n; ++i)
  if ((!i || p[i-1]==' ') && !memcmp(p+i,token,t) && p[i+t]>='1' && p[i+t]<='9' &&
      (i+t+1==n || p[i+t+1]==' ')) { const unsigned v=unsigned(p[i+t]-'0'); if(v>level)level=v; }
 return level;
}
inline bool HasNodesCapability(const char *p, unsigned n) { return NodesCapability(p,n)>=1; }
inline unsigned NewParameterCount(unsigned type)
{
 switch(type) {
  case PrincipledExtended:return 31;
  case Translucent:return 2;
  case Glass:return 6;
  case Metallic:return 12;
  case Toon:return 5;
  case NoiseTexture:return 7;
  case VoronoiTexture:return 6;
  case ColorRamp:return 3;
  case GradientTexture:return 2; // vector, gradient type
  case Displacement:return 4;    // height, midlevel, scale (object space), method word 0 Bump / 1 True / 2 Both
  case ScalarMath:return 5;      // Value1..3, math type word (pinned Cycles NodeMathType order), clamp word
  case VectorMath:return 5;      // Vector1..3, Scale, math type word (pinned Cycles NodeVectorMathType order)
  case Fresnel:return 2;         // IOR, Normal (unlinked: Cycles shading normal)
  case LayerWeight:return 2;     // Blend, Normal
  case LightPath:case GeometryInfo:case ObjectInfo:return 0; // outputs only
  case VolumeOutput:return 0;    // closure input only (Closure1), third graph root
  case PrincipledVolume:return 9; // Color, Density, Anisotropy, Absorption Color, Emission Strength/Color, Blackbody Intensity/Tint, Temperature
  case VolumeScatter:return 3;   // Color, Density, Anisotropy (Henyey-Greenstein)
  case VolumeAbsorption:return 2; // Color, Density
  case HairInfo:case StrandColor:return 0; // outputs only
  case VolumeAttribute:return 1; // Grid word: 0 density, 1 color, 2 flame, 3 heat, 4 temperature, 5 velocity
  case HairBsdf:return 6; // Color, Offset (rad), RoughnessU, RoughnessV, Component word (0 reflection, 1 transmission), Tangent
  case PrincipledHair:return 18; // Color, Melanin, Melanin Redness, Tint, Absorption Coefficient, Aspect Ratio, Roughness, Radial Roughness, Coat, IOR, Offset (rad), Random Roughness, Random Color, R/TT/TRT lobes, Parametrization word, Model word
  default:return 0;
 }
}
// First17 Extended Principled parameters deliberately delegate to the original.
inline unsigned NewParameterType(unsigned type,unsigned socket)
{
 if(!socket || socket>NewParameterCount(type))return Invalid;
 if(type==PrincipledExtended) {
  if(socket==19 || socket==26 || socket==31)return Vector3;
  if(socket==23)return Word;
  return socket==29?Color3:Scalar;
 }
 if(type==Translucent)return socket==1?Color3:Vector3;
 if(type==Glass)return socket==1?Color3:(socket==4?Vector3:Scalar);
 if(type==Metallic) {
  if(socket==1 || socket==2)return Color3;
  if(socket==6 || socket==7 || socket==10 || socket==11)return Vector3;
  return socket==12?Word:Scalar;
 }
 if(type==Toon)return socket==1?Color3:(socket==4?Vector3:(socket==5?Word:Scalar));
 if(type==ColorRamp)return socket==2?FloatTable:(socket==3?Word:Scalar);
 if(type==NoiseTexture)return socket==1?Vector3:(socket==7?Word:Scalar);
 if(type==VoronoiTexture)return socket==1?Vector3:Scalar;
 if(type==GradientTexture)return socket==1?Vector3:Word;
 if(type==Displacement)return socket==4?Word:Scalar;
 if(type==ScalarMath)return socket>=4?Word:Scalar;
 if(type==VectorMath)return socket<=3?Vector3:(socket==4?Scalar:Word);
 if(type==Fresnel || type==LayerWeight)return socket==1?Scalar:Vector3;
 if(type==PrincipledVolume)return socket==1 || socket==4 || socket==6 || socket==8?Color3:Scalar;
 if(type==VolumeScatter || type==VolumeAbsorption)return socket==1?Color3:Scalar;
 if(type==PrincipledHair)return (socket==1||socket==4)?Color3:(socket==5?Vector3:(socket>=17?Word:Scalar));
 if(type==HairBsdf)return socket==1?Color3:(socket==5?Word:(socket==6?Vector3:Scalar));
 if(type==VolumeAttribute)return socket==1?Word:Invalid;
 return Invalid;
}
inline const char *NewParameterName(unsigned type,unsigned socket)
{
 if(!socket || socket>NewParameterCount(type))return nullptr;
 if(type==PrincipledExtended) {
  if(socket<18)return nullptr;
  const char *names[]={"Subsurface Weight","Subsurface Radius","Subsurface Scale","Subsurface IOR",
   "Subsurface Anisotropy","Subsurface Method","Anisotropic","Anisotropic Rotation","Tangent",
   "Thin Film Thickness","Thin Film IOR","Specular Tint","Diffuse Roughness","Coat Normal"};
  return names[socket-18];
 }
 if(type==Translucent){const char *names[]={"Color","Normal"};return names[socket-1];}
 if(type==Glass){const char *names[]={"Color","Roughness","IOR","Normal","Thin Film Thickness","Thin Film IOR"};return names[socket-1];}
 if(type==Metallic){const char *names[]={"Base Color","Edge Tint","Roughness","Anisotropy","Rotation","Normal","Tangent","Thin Film Thickness","Thin Film IOR","IOR","Extinction","fresnel_type"};return names[socket-1];}
 if(type==Toon){const char *names[]={"Color","Size","Smooth","Normal","Component"};return names[socket-1];}
 if(type==NoiseTexture){const char *names[]={"Vector","Scale","Detail","Roughness","Lacunarity","Distortion","Normalize"};return names[socket-1];}
 if(type==VoronoiTexture){const char *names[]={"Vector","Scale","Detail","Roughness","Lacunarity","Randomness"};return names[socket-1];}
 if(type==ColorRamp){const char *names[]={"Fac","Ramp","Interpolate"};return names[socket-1];}
 if(type==GradientTexture){const char *names[]={"Vector","gradient_type"};return names[socket-1];}
 if(type==Displacement){const char *names[]={"Height","Midlevel","Scale","displacement_method"};return names[socket-1];}
 if(type==ScalarMath){const char *names[]={"Value1","Value2","Value3","math_type","use_clamp"};return names[socket-1];}
 if(type==VectorMath){const char *names[]={"Vector1","Vector2","Vector3","Scale","math_type"};return names[socket-1];}
 if(type==Fresnel)return socket==1?"IOR":"Normal";
 if(type==LayerWeight)return socket==1?"Blend":"Normal";
 if(type==PrincipledVolume){const char *names[]={"Color","Density","Anisotropy","Absorption Color","Emission Strength","Emission Color","Blackbody Intensity","Blackbody Tint","Temperature"};return names[socket-1];}
 if(type==VolumeScatter){const char *names[]={"Color","Density","Anisotropy"};return names[socket-1];}
 if(type==VolumeAbsorption)return socket==1?"Color":"Density";

 if(type==HairBsdf){const char *names[]={"Color","Offset","RoughnessU","RoughnessV","component","Tangent"};return names[socket-1];}
 if(type==VolumeAttribute)return "grid";
 if(type==PrincipledHair){const char *names[]={"Color","Melanin","Melanin Redness","Tint","Absorption Coefficient","Aspect Ratio","Roughness","Radial Roughness","Coat","IOR","Offset","Random Roughness","Random Color","R lobe","TT lobe","TRT lobe","parametrization","model"};return names[socket-1];}
 return nullptr;
}
inline bool NewColorParameter(unsigned type,unsigned socket)
{
 return (type==PrincipledExtended && socket==29) ||
  ((type==Translucent || type==Glass || type==Toon) && socket==1) ||
  (type==Metallic && socket<=2) ||
  (type==PrincipledVolume && (socket==1 || socket==4 || socket==6 || socket==8)) ||
  ((type==VolumeScatter || type==VolumeAbsorption) && socket==1) ||
  (type==PrincipledHair && (socket==1 || socket==4)) || (type==HairBsdf && socket==1);
}
inline bool ValidNewParameter(unsigned type,unsigned socket,const unsigned char *p,unsigned n)
{
 if(type==PrincipledExtended && socket<=17)return true; // Original validator follows.
 if(type==ColorRamp && socket==2) {
  if(n!=kValueHeader+kRampBytes)return false;
  for(unsigned i=0;i<kRampSamples;++i)
   for(unsigned c=0;c<4;++c){const float v=RF(p+kValueHeader+i*16+c*4);if(!Finite(v) || (c==3?(v<0 || v>1):(v < -1e9f || v>1e9f)))return false;}
  return true;
 }
 const auto kind=NewParameterType(type,socket);
 if(kind==Word){const unsigned v=R32(p+kValueHeader);return v<=(type==PrincipledExtended?3u:(type==GradientTexture?6u:(type==Displacement?2u:(type==ScalarMath&&socket==4?40u:(type==VectorMath?29u:(type==PrincipledHair&&socket==17?2u:(type==VolumeAttribute?5u:1u)))))));}
 for(unsigned i=kValueHeader;i<n;i+=4) {
  const float v=RF(p+i);if(!Finite(v))return false;
  if(kind==Color3){if(v < -1e9f || v>1e9f)return false;continue;}
  if(kind==Vector3){
   if(type==PrincipledExtended&&socket==19){if(v<0 || v>1e6f)return false;}
   else if((type==Metallic&&(socket==10||socket==11))||(type==PrincipledHair&&socket==5)){if(v<0 || v>1e6f)return false;}
   else if(v < -1e9f || v>1e9f)return false;
   continue;
  }
  if(type==PrincipledExtended) {
   if(socket==21 || socket==28){if(v<1 || v>100)return false;}
   else if(socket==20 || socket==27){if(v<0 || v>1e6f)return false;}
   else if(v<0 || v>1)return false;
  }
  else if(type==Glass && (socket==3||socket==6)){if(v<.001f || v>100)return false;}
  else if((type==Glass&&socket==5)||(type==Metallic&&socket==8)){if(v<0 || v>1e6f)return false;}
  else if(type==Metallic&&socket==9){if(v<1 || v>100)return false;}
  else if(type==Displacement || type==ScalarMath || type==VectorMath){if(v < -1e9f || v>1e9f)return false;}
  else if(type==Fresnel){if(v<0 || v>1000)return false;}
  else if(type==PrincipledVolume || type==VolumeScatter || type==VolumeAbsorption) {
   const bool anisotropy=(type!=VolumeAbsorption && socket==3);
   if(anisotropy){if(v<-1 || v>1)return false;}
   else if(type==PrincipledVolume && socket==7){if(v<0 || v>1)return false;}
   else if(v<0 || v>1e9f)return false; // density, emission strength, temperature (K)
  }
  else if(type==HairBsdf) {
   if(socket==2){if(v<-1.5708f || v>1.5708f)return false;}
   else if(v<0 || v>1)return false;
  }
  else if(type==PrincipledHair) {
   if(socket==11){if(v<-1.5708f || v>1.5708f)return false;} // Offset, radians (UI: degrees, converted by the plugin)
   else if(socket==10){if(v<.001f || v>1000)return false;}
   else if(socket>=14){if(v<0 || v>100)return false;}
   else if(v<0 || v>1)return false;
  }
  else if(type==NoiseTexture || type==VoronoiTexture) {
   if(v<0 || v>1e6f)return false;
   if(socket==3&&v>15)return false;
   if((socket==4 || (type==VoronoiTexture&&socket==6))&&v>1)return false;
  }
  else if(v<0 || v>1)return false;
 }
 return true;
}
