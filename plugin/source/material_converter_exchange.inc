// SPDX-License-Identifier: GPL-3.0-or-later
// Reuses Maxon example.nodes MaterialExportCommand and public exchange API.
// Original bounded adapter to our existing native B/C graph; no foreign code
// or renderer implementation is loaded by this converter. See PROVENANCE.md.
namespace convert
{
namespace mx = maxon::material;
namespace ss = maxon::MATERIAL::PORTBUNDLE::STANDARDSURFACE;
namespace instruction = maxon::MATERIAL::INSTRUCTIONS;
struct Field
{
 const char *port = nullptr;
 maxon::Id source;
 Vector value = Vector(0), multiplier = Vector(1), offset = Vector(0);
 maxon::Url image;
 Vector uvScale = Vector(1), uvOffset = Vector(0);
 String channel = "RGB"_s, colorspace = "auto"_s, extension = "repeat"_s;
 String interpolation = "linear"_s, normalConvention = "opengl"_s;
 String textureProblem,path;
 // Owned source metadata; converter policy only, not a wire field or a pixel transform.
 String sourceColorspace;
 Bool unsupportedColorspace=false;
 Int32 layer=0,parameter=0;
 Bool color = false, data = false, normal = false, bump = false,bumpInvert=false;
 Float normalStrength = 1;
 Int expression=-1;
};
// Triplanar (kind 10): a/b/mask are the X/Y/Z inputs (only a when same). Units/space as the Cyclex node.
struct TriplanarSettings { Bool same=true; Float blend=.1,curve=2,unit=1; Vector scale=Vector(.01),offset=Vector(0),rotation=Vector(0); Int space=1; };
struct Expression { Int kind=0,a=-1,b=-1,mask=-1; Field image;Vector value=Vector(0),multiplier=Vector(1);Float factor=1; String label; TriplanarSettings tri; };
struct RetainedBranch { Int expression=-1; String path; };
struct ReaderNotice { Bool warning=false;Int32 layer=0,parameter=0;String path,text; };
struct SourceImage
{
 maxon::Url url; String label;
 String colorspace="auto"_s,sourceColorspace;
 Bool hasColorspace=false,unsupportedColorspace=false,ambiguousColorspace=false,colorspaceIsData=false;
};
struct Plan
{
 BaseMaterial *source = nullptr, *prepared = nullptr;
 maxon::BaseArray<Field> fields;
 maxon::BaseArray<Expression> expressions;
 maxon::BaseArray<RetainedBranch> retainedBranches;
 maxon::BaseArray<SourceImage> sourceImages;
 maxon::BaseArray<maxon::Url> failedImages;
 String details,diagnosticPath;
 Int32 diagnosticLayer=0,diagnosticParameter=0;
 maxon::BaseArray<ReaderNotice> notices;
 maxon::Error diagnosticFailure;
 maxon::Id space;
 Int issues = 0, imageCount = 0, imageFailures = 0;
 // Subsurface radius is a vector port (per-channel mean free path); not a Field.
 Vector subsurfaceRadius = Vector(1);
 Bool subsurfaceRadiusSet = false;
 // Height displacement: expression -> Displacement(height, midlevel, scale cm), method Both.
 Int displacement = -1;
 Float displacementScale = 0, displacementMidlevel = 0;
 maxon::BaseArray<Int32> nativeImageSlots;
 Bool supported = false, inserted = false, sourceEdited = false, imagesOnly = false, textureSet = false, applyTextureSet = false;
};
static void Issue(Plan& p, const String& text)
{
 ++p.issues;
 p.details += String("  [!] ")+text+String("\n");
 iferr(p.notices.Append(ReaderNotice{true,p.diagnosticLayer,p.diagnosticParameter,p.diagnosticPath,text})){p.diagnosticFailure=err;}
}
static maxon::Result<const mx::PackedConstantParameter *> FindParameter(const mx::MaterialExchangeData& data, const maxon::Id& id)
{
 iferr_scope;
 for (const auto& entry:data._parameters)
 {
  const auto key=entry.GetKey().Get<maxon::InternedId>() iferr_return;
  if (key==id)
  {
   const auto& packed=entry.GetValue().Get<mx::PackedConstantParameter>() iferr_return;
   return &packed;
  }
 }
 return nullptr;
}
static maxon::Result<maxon::Id> SourceSpace(BaseMaterial *material)
{
 iferr_scope;
 const auto spaces=material->GetAllNimbusRefs() iferr_return;
 maxon::Id result; Int count=0;
 for(const auto& entry:spaces)
 {
  if(entry.GetKey()==kSpace) continue;
  if(entry.GetKey()==maxon::Id("com.redshift3d.redshift4c4d.class.nodespace")) return entry.GetKey();
  result=entry.GetKey();++count;
 }
 if(count>1) return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Multiple unsupported source node spaces; no arbitrary source was selected."_s);
 if(material->IsNodeBased() && !count) return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Node material has no source graph."_s);
 return result; // Empty = classic material, not the current global target space.
}
static maxon::Result<Float> Number(const mx::MaterialExchangeData& data, const maxon::Id& id, Float fallback)
{
 iferr_scope;
 const auto *p=FindParameter(data,id) iferr_return;
 if (!p) return fallback;
 const auto v=p->_value.Get<maxon::Float>() iferr_return;
 if (!(v>=-1.0e9 && v<=1.0e9)) return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Non-finite material parameter."_s);
 return Float(v);
}
static maxon::Result<Vector> Color(const mx::MaterialExchangeData& data, const maxon::Id& id, const Vector& fallback)
{
 iferr_scope;
 const auto *p=FindParameter(data,id) iferr_return;
 if (!p) return fallback;
 const auto c=p->_value.Get<maxon::Color>() iferr_return;
 if (!(c.r>=-1.0e9 && c.r<=1.0e9 && c.g>=-1.0e9 && c.g<=1.0e9 && c.b>=-1.0e9 && c.b<=1.0e9))
  return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Non-finite material color."_s);
 return Vector(c.r,c.g,c.b);
}
static maxon::Result<Bool> MathVector(const maxon::Data& value, Vector& out)
{
 iferr_scope;
 if (value.GetType()==maxon::GetDataType<maxon::Float>()) { const auto v=value.Get<maxon::Float>() iferr_return; out=Vector(v); }
 else { if (value.GetType()==maxon::GetDataType<maxon::Color>()) { const auto v=value.Get<maxon::Color>() iferr_return; out=Vector(v.r,v.g,v.b); }
 else { if (value.GetType()==maxon::GetDataType<maxon::Vector>()) { out=value.Get<maxon::Vector>() iferr_return; }
 else return false; } }
 return true;
}
static maxon::Result<void> Instructions(const mx::MaterialExchangeData& data, Field& f, Plan& p)
{
 iferr_scope;
 const auto *set=data._instructions.Find(f.source);
 if (!set) return maxon::OK;
 Bool wrapU=true,wrapV=true;
 for (const auto& item:set->GetValue()._instructions)
 {
  if (item._id==instruction::COLORSPACE.GetId() && item._isForTexture)
  {
   const auto v=item._value.Get<maxon::Id>() iferr_return;
   f.sourceColorspace=String(v.ToString());
   if (v==instruction::COLORSPACE.ENUM_SRGB) {f.colorspace="srgb"_s;f.sourceColorspace="sRGB"_s;}
   else if (v==instruction::COLORSPACE.ENUM_RAW) {f.colorspace="non_color"_s;f.sourceColorspace="Raw"_s;}
   else if (v==instruction::COLORSPACE.ENUM_AUTO) f.sourceColorspace="Auto"_s;
   else {f.unsupportedColorspace=true;Issue(p,String("Unsupported texture color space: ")+String(v.ToString()));}
  }
  else { if (item._id==instruction::CHANNELSELECT.GetId() && item._isForTexture)
  {
   const auto v=item._value.Get<maxon::Id>() iferr_return;
   f.channel=String(v.ToString());
   if (f.channel=="AUTO"_s || f.channel=="ALL"_s) f.channel="RGB"_s;
   if (f.normal && f.channel!="RGB"_s) Issue(p,"Normal map requires RGB, not a single packed channel."_s);
  }
  else { if (item._id==instruction::VALUESCALE.GetId() || item._id==instruction::VALUEOFFSET.GetId())
  {
   Vector value;
   const Bool valid=MathVector(item._value,value) iferr_return;
   if (!valid) { Issue(p,"Unsupported scale/offset datatype."_s); continue; }
   if (item._isForTexture)
   {
    if (item._id==instruction::VALUESCALE.GetId())
    {
     f.multiplier=Vector(f.multiplier.x*value.x,f.multiplier.y*value.y,f.multiplier.z*value.z);
     f.offset=Vector(f.offset.x*value.x,f.offset.y*value.y,f.offset.z*value.z);
    }
    else f.offset+=value;
   }
   else if (item._id==instruction::VALUESCALE.GetId()) f.value=Vector(f.value.x*value.x,f.value.y*value.y,f.value.z*value.z);
   else f.value+=value;
  }
  else { if ((item._id==instruction::UVSCALE.GetId() || item._id==instruction::UVOFFSET.GetId()) && item._isForTexture)
  {
   const auto value=item._value.Get<maxon::Vector2d>() iferr_return;
   if (item._id==instruction::UVSCALE.GetId()) f.uvScale=Vector(value.x,value.y,1);
   else f.uvOffset=Vector(value.x,value.y,0);
  }
  else { if (item._id==instruction::UVWRAPU.GetId()) { wrapU=item._value.Get<maxon::Bool>() iferr_return; }
  else { if (item._id==instruction::UVWRAPV.GetId()) { wrapV=item._value.Get<maxon::Bool>() iferr_return; }
  else { if (item._id==instruction::UVMIRRORU.GetId() || item._id==instruction::UVMIRRORV.GetId())
  {
   const Bool enabled=item._value.Get<maxon::Bool>() iferr_return;
   if (enabled) Issue(p,"UV mirror instruction needs a verified source convention; it was not guessed."_s);
  }
  else if (item._id==instruction::DOGROUPING.GetId() || item._id==instruction::MAKEIMPLICIT.GetId()) {}
  else Issue(p,String("Unsupported mapping instruction: ")+String(item._id.ToString())); } } } } } }
 }
 if (wrapU!=wrapV) Issue(p,"Independent U/V wrapping is not supported by this Image Texture adapter."_s);
 else if (!wrapU) f.extension="clip"_s;
 if (!f.uvScale.x || !f.uvScale.y)
 {
  Issue(p,"Zero UV scale cannot be translated; partial conversion uses identity on that axis."_s);
  if (!f.uvScale.x) f.uvScale.x=1;
  if (!f.uvScale.y) f.uvScale.y=1;
 }
 return maxon::OK;
}
static maxon::Result<void> ReadField(const mx::MaterialExchangeData& data, Plan& plan, const char *target,
 const maxon::Id& id, const Vector& fallback, Bool color, Bool normal=false)
{
 iferr_scope;
 auto& field=plan.fields.Append() iferr_return;
 field.port=target;field.source=id;field.color=color;field.data=!color;field.normal=normal;
 const auto *packed=FindParameter(data,id) iferr_return;
 field.value=fallback;
 if (packed)
 {
  if (normal) { field.value=packed->_value.Get<maxon::Vector>() iferr_return; }
  else { if (color || id==ss::OPACITY.GetId()) { field.value=Color(data,id,fallback) iferr_return; }
  else { const Float v=Number(data,id,fallback.x) iferr_return; field.value=Vector(v); } }
  const auto *texture=data._textures.Find(id);
  if (texture)
  {
   const auto& source=texture->GetValue();
   if (source.GetType()==maxon::GetDataType<mx::ImageReference>())
   {
    const auto& reference=source.Get<mx::ImageReference>() iferr_return;
    field.image=reference._absolutePath;
    if (field.image.IsEmpty()) field.textureProblem=String("Empty image reference for ")+String(target);
   }
   else field.textureProblem=String("Channel ")+String(target)+String(" requires baking or a non-image provider; it was not replaced with an arbitrary texture.");
  }
  if (!packed->_isConstant && field.image.IsEmpty() && field.textureProblem.IsEmpty()) field.textureProblem=String("No transferable image for varying input ")+String(target);
 }
 if (!packed && data._textures.Find(id))
  Issue(plan,String("Texture without its declared parameter: ")+String(target));
 if (!color && !normal && (field.value.x!=field.value.y || field.value.x!=field.value.z))
  Issue(plan,String("Colored ")+String(target)+String(" cannot be represented exactly by a scalar input."));
 Instructions(data,field,plan) iferr_return;
 return maxon::OK;
}
// Unit/range conversion for a constant and its texture multiplier/offset chain.
static void ScaleField(Field& f, Float scale)
{
 f.value*=scale;f.multiplier*=scale;f.offset*=scale;
}
static Field *FieldByPort(Plan& p, const char *port)
{
 for (auto& f:p.fields) if (f.port && strcmp(f.port,port)==0) return &f;
 return nullptr;
}
static maxon::Result<void> UnsupportedWeight(const mx::MaterialExchangeData& data, Plan& p, const maxon::Id& id, const String& label, Float inactive=0)
{
 iferr_scope;
 const auto *value=FindParameter(data,id) iferr_return;
 if (value)
 {
  const Float number=Number(data,id,inactive) iferr_return;
  if (!value->_isConstant || number!=inactive) Issue(p,label);
 }
 return maxon::OK;
}
#include "material_converter_images.inc"
#include "material_converter_classic.inc"
static maxon::Result<void> ReadExchange(Plan& p)
{
 iferr_scope;
 p.space=SourceSpace(p.source) iferr_return;
 if(p.source->GetType()==Mmaterial && p.space.IsEmpty() && !p.source->IsNodeBased()) return ReadClassic(p);
 maxon::DataDictionary config;
 mx::MaterialTypesMap types;
 types.Insert(ss::GetId(),mx::MaterialTypeSupport::DIRECT) iferr_return;
 config.Set(mx::EXPORT::CONFIG::MATERIALTYPESWITHSUPPORT,static_cast<mx::MaterialTypesMap&&>(types)) iferr_return;
 config.Set(mx::EXPORT::CONFIG::NODESPACEID,p.space) iferr_return;
 config.Set(mx::EXPORT::CONFIG::TEXTURESUPPORT,mx::EXPORT::TextureSupport::IMAGEREFERENCE) iferr_return;
 config.Set(mx::EXPORT::CONFIG::TEXTURE_RESIZE,mx::EXPORT::TextureResize::OFF) iferr_return;
 config.Set(mx::EXPORT::CONFIG::TEXTUREDIMENSIONS,maxon::IntVector2d(1024,1024)) iferr_return;
 auto data=mx::MaterialExportInterface::Export(*p.source,config) iferr_return;
 p.details+=String("  [EXPORT] parameters=")+String::IntToString(data._parameters.GetCount())+
  String(" textures=")+String::IntToString(data._textures.GetCount())+String("\n");
 if (data._parameters.IsEmpty()) return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Source exporter returned an empty material."_s);
 if (data._materialTypeId!=ss::GetId()) return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,
  "The registered exporter did not provide Standard Surface data."_s);
 // Public SDK defaults are authoritative for omitted Standard Surface fields.
 // Never assume that an omitted Emission multiplier means enabled emission.
 for (const auto& entry:data._textures)
 {
  if (entry.GetValue().GetType()==maxon::GetDataType<mx::ImageReference>())
  {
   const auto& image=entry.GetValue().Get<mx::ImageReference>() iferr_return;
   RememberImage(p,image._absolutePath,String("SDK parameter / ")+String(entry.GetKey().ToString())) iferr_return;
  }
  const auto *declared=FindParameter(data,entry.GetKey()) iferr_return;
  if (!declared) Issue(p,String("Texture without its declared source parameter: ")+String(entry.GetKey().ToString()));
 }
 const auto defaults=mx::ParameterStorageInterface::LoadDefaults(ss::GetId()) iferr_return;
 for (const auto& entry:defaults)
 {
  const auto key=entry.GetKey().Get<maxon::InternedId>() iferr_return;
  const auto *present=FindParameter(data,key) iferr_return;
  if (!present) { data._parameters.Set(key,entry.GetValue()) iferr_return; }
 }
 ReadField(data,p,"base_color",ss::BASE_COLOR.GetId(),Vector(.8),true) iferr_return;
 ReadField(data,p,"roughness",ss::SPECULAR_ROUGHNESS.GetId(),Vector(.5),false) iferr_return;
 ReadField(data,p,"metallic",ss::METALNESS.GetId(),Vector(0),false) iferr_return;
 ReadField(data,p,"ior",ss::SPECULAR_IOR.GetId(),Vector(1.5),false) iferr_return;
 ReadField(data,p,"specular",ss::SPECULAR.GetId(),Vector(1),false) iferr_return;
 ReadField(data,p,"transmission",ss::TRANSMISSION.GetId(),Vector(0),false) iferr_return;
 ReadField(data,p,"alpha",ss::OPACITY.GetId(),Vector(1),false) iferr_return;
 ReadField(data,p,"emission_color",ss::EMISSION_COLOR.GetId(),Vector(1),true) iferr_return;
 ReadField(data,p,"emission_strength",ss::EMISSION.GetId(),Vector(0),false) iferr_return;
 // Classic exporters can return a constant (0,0,0) even with Normal OFF.
 // The authored native enable/link is authoritative, not that placeholder.
 const Bool classic=p.source->GetType()==Mmaterial && !p.source->IsNodeBased() && p.space.IsEmpty();
 Bool readNormal=true;
 if (classic)
 {
  const auto enabled=NativeInteger(p.source,MATERIAL_USE_NORMAL) iferr_return;
  readNormal=false;
  if (enabled)
  {
   const auto shader=NativeShader(p,MATERIAL_NORMAL_SHADER) iferr_return;
   readNormal=shader!=nullptr;
  }
 }
 const auto *normal=FindParameter(data,ss::SURFACE_NORMAL.GetId()) iferr_return;
 if (normal && readNormal)
 {
  const auto value=normal->_value.Get<maxon::Vector>() iferr_return;
  const auto strength=Number(data,ss::SURFACE_NORMAL_WEIGHT.GetId(),1) iferr_return;
  if (strength>0 && (!normal->_isConstant || value!=maxon::Vector(.5,.5,1)))
  {
   ReadField(data,p,"normal",ss::SURFACE_NORMAL.GetId(),Vector(.5,.5,1),false,true) iferr_return;
   p.fields[p.fields.GetCount()-1].normalStrength=strength;
  }
 }
 const Float base=Number(data,ss::BASE.GetId(),1) iferr_return;
 p.fields[0].value*=base;p.fields[0].multiplier*=base;p.fields[0].offset*=base;
 const auto *baseValue=FindParameter(data,ss::BASE.GetId()) iferr_return;
 if (baseValue && !baseValue->_isConstant) Issue(p,"Textured Base weight is not a constant color multiplier."_s);
 // Standard Surface specular weight 1 corresponds to Cycles IOR Level .5.
 p.fields[4].value*=.5;p.fields[4].multiplier*=.5;p.fields[4].offset*=.5;
 ReadField(data,p,"coat",ss::COAT.GetId(),Vector(0),false) iferr_return;
 ReadField(data,p,"coat_color",ss::COAT_COLOR.GetId(),Vector(1),true) iferr_return;
 ReadField(data,p,"coat_roughness",ss::COAT_ROUGHNESS.GetId(),Vector(.03),false) iferr_return;
 ReadField(data,p,"coat_ior",ss::COAT_IOR.GetId(),Vector(1.5),false) iferr_return;
 ReadField(data,p,"sheen",ss::SHEEN.GetId(),Vector(0),false) iferr_return;
 ReadField(data,p,"sheen_color",ss::SHEEN_COLOR.GetId(),Vector(1),true) iferr_return;
 ReadField(data,p,"sheen_roughness",ss::SHEEN_ROUGHNESS.GetId(),Vector(.5),false) iferr_return;
 // Extended Standard Surface lobes; Cyclex Standard Surface / Principled carry them natively.
 ReadField(data,p,"diffuse_roughness",ss::DIFFUSE_ROUGHNESS.GetId(),Vector(0),false) iferr_return;
 ReadField(data,p,"specular_tint",ss::SPECULAR_COLOR.GetId(),Vector(1),true) iferr_return;
 ReadField(data,p,"anisotropy",ss::SPECULAR_ANISOTROPY.GetId(),Vector(0),false) iferr_return;
 // Standard Surface rotation 1 = 180 degrees; Cycles rotation 1 = 360 degrees.
 ReadField(data,p,"anisotropy_rotation",ss::SPECULAR_ROTATION.GetId(),Vector(0),false) iferr_return;
 ScaleField(p.fields[p.fields.GetCount()-1],.5);
 ReadField(data,p,"thin_film_thickness",ss::THIN_FILM_THICKNESS.GetId(),Vector(0),false) iferr_return; // nm in both.
 ReadField(data,p,"thin_film_ior",ss::THIN_FILM_IOR.GetId(),Vector(1.5),false) iferr_return;
 ReadField(data,p,"subsurface",ss::SUBSURFACE.GetId(),Vector(0),false) iferr_return;
 ReadField(data,p,"subsurface_anisotropy",ss::SUBSURFACE_ANISOTROPY.GetId(),Vector(0),false) iferr_return;
 // Scene units are Cinema centimetres; worker units are metres.
 ReadField(data,p,"subsurface_scale",ss::SUBSURFACE_SCALE.GetId(),Vector(1),false) iferr_return;
 ScaleField(p.fields[p.fields.GetCount()-1],.01);
 {
  p.subsurfaceRadius=Color(data,ss::SUBSURFACE_RADIUS.GetId(),Vector(1)) iferr_return;
  p.subsurfaceRadiusSet=true;
  if (data._textures.Find(ss::SUBSURFACE_RADIUS.GetId())) Issue(p,"Textured subsurface radius uses its constant value."_s);
  const Float weight=Number(data,ss::SUBSURFACE.GetId(),0) iferr_return;
  const Vector tint=Color(data,ss::SUBSURFACE_COLOR.GetId(),Vector(1)) iferr_return;
  if ((weight>0 || data._textures.Find(ss::SUBSURFACE.GetId())) && tint!=p.fields[0].value)
   Issue(p,"Subsurface color differs from Base Color; Cycles scatters with Base Color."_s);
 }
 UnsupportedWeight(data,p,ss::TRANSMISSION_DEPTH.GetId(),"Transmission depth/absorption is not translated."_s) iferr_return;
 UnsupportedWeight(data,p,ss::TRANSMISSION_EXTRA_ROUGHNESS.GetId(),"Separate transmission roughness is not translated."_s) iferr_return;
 const Vector transmissionTint=Color(data,ss::TRANSMISSION_COLOR.GetId(),Vector(1)) iferr_return;
 if ((p.fields[5].value.x>0 || p.fields[5].image.IsPopulated()) && transmissionTint!=Vector(1)) Issue(p,"Transmission tint is not translated."_s);
 const auto *thin=FindParameter(data,ss::THIN_WALLED.GetId()) iferr_return;
 if (thin && (p.fields[5].value.x>0 || p.fields[5].image.IsPopulated()))
 {
  const Bool enabled=thin->_value.Get<maxon::Bool>() iferr_return;
  if (!thin->_isConstant || enabled) Issue(p,"Thin-walled transmission is not translated."_s);
 }
 UnsupportedWeight(data,p,ss::TRANSMISSION_DISPERSION.GetId(),"Dispersion is not translated."_s) iferr_return;
 const Vector scatter=Color(data,ss::TRANSMISSION_SCATTER.GetId(),Vector(0)) iferr_return;
 if (scatter!=Vector(0)) Issue(p,"Transmission scatter is not translated."_s);
 for (const auto& entry:data._textures)
 {
  Bool used=false;
  for (const auto& f:p.fields) if (entry.GetKey()==f.source) used=true;
  if (!used) Issue(p,String("Texture on unconverted parameter: ")+String(entry.GetKey().ToString()));
 }
 for (const auto& entry:data._instructions)
 {
  Bool used=false;
  for (const auto& f:p.fields) if (entry.GetKey()==f.source) used=true;
  if (!used && entry.GetValue().IsPopulated()) Issue(p,String("Instructions on unconverted weight/parameter: ")+String(entry.GetKey().ToString()));
 }
 RecoverClassicImages(p) iferr_return;

 p.supported=p.imageFailures==0;
 return maxon::OK;
}
#include "material_reader_rs.inc"
static maxon::Result<void> NormalizeMaterial(Plan& p)
{
 iferr_scope;
 for (auto& f:p.fields)
 {
  if(!f.color && !f.normal && !f.bump && (f.value.x!=f.value.y || f.value.x!=f.value.z))Issue(p,String(f.port)+String(" RGB value approximated by luminance."));
  if (f.image.IsEmpty() && f.textureProblem.IsPopulated()) Issue(p,f.textureProblem);
  if (f.channel!="RGB"_s && f.channel!="R"_s && f.channel!="G"_s && f.channel!="B"_s && f.channel!="A"_s) Issue(p,"Unknown texture channel selection."_s);
  const Float values[]={f.value.x,f.value.y,f.value.z,f.offset.x,f.offset.y,f.offset.z,
   f.uvScale.x,f.uvScale.y,f.uvScale.z,f.uvOffset.x,f.uvOffset.y,f.uvOffset.z,f.normalStrength};
  for (Float value:values) if (!(value>=-1.0e9 && value<=1.0e9))
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Non-finite converted value or UV transform."_s);
  if (Float32(f.uvScale.x)==0 || Float32(f.uvScale.y)==0)
  {
   Issue(p,"UV scale is below IPC precision; partial conversion uses identity on that axis."_s);
   if (Float32(f.uvScale.x)==0) f.uvScale.x=1;
   if (Float32(f.uvScale.y)==0) f.uvScale.y=1;
  }
  if (f.normalStrength<0 || f.normalStrength>1.0e6)
  {Issue(p,"Normal strength outside supported range; partial conversion clamps it."_s);f.normalStrength=Max(0.0,Min(1.0e6,f.normalStrength));}
  Float minimum=0,maximum=1;
  if (f.source==ss::SPECULAR_IOR.GetId() || f.source==ss::COAT_IOR.GetId()) {minimum=1;maximum=100;}
  if (f.source==ss::EMISSION.GetId() || f.source==ss::EMISSION_COLOR.GetId()) maximum=1.0e9;
  const Vector bounded(Max(minimum,Min(maximum,f.value.x)),Max(minimum,Min(maximum,f.value.y)),Max(minimum,Min(maximum,f.value.z)));
  if (bounded!=f.value) {Issue(p,String("Value outside supported range: ")+String(f.port)+String("; partial conversion clamps it."));f.value=bounded;}
  if (f.normal && f.channel!="RGB"_s)
  {f.image=maxon::Url();f.value=Vector(.5,.5,1);} // Partial mode omits an invalid normal, never fabricates a grayscale one.
  if (!(f.multiplier.x>=-1.0e9 && f.multiplier.x<=1.0e9 && f.multiplier.y>=-1.0e9 && f.multiplier.y<=1.0e9 && f.multiplier.z>=-1.0e9 && f.multiplier.z<=1.0e9))
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Invalid texture multiplier."_s);
 }
 Bool used[256]{};
 for(const auto& f:p.fields)if(f.expression>=0 && f.expression<256)used[f.expression]=true;
 if(p.displacement>=0 && p.displacement<256)used[p.displacement]=true;
 for(Int pass=0;pass<p.expressions.GetCount();++pass)for(Int i=0;i<p.expressions.GetCount();++i)if(used[i])for(Int child:{p.expressions[i].a,p.expressions[i].b,p.expressions[i].mask})if(child>=0 && child<256)used[child]=true;
 for(Int i=0;i<p.expressions.GetCount();++i){ if(used[i] && p.expressions[i].kind==1)
 {++p.imageCount;RememberImage(p,p.expressions[i].image.image,String("Connected expression / ")+String(p.expressions[i].image.port)) iferr_return;} }
 if (p.source->GetFirstCTrack()) TextureNote(p,"Current-frame values; source animation is preserved."_s);
 for (const auto& f:p.fields)
 {
  if (f.image.IsEmpty()) continue;
  ++p.imageCount;
  RememberImage(p,f.image,String("Connected / ")+String(f.port)) iferr_return;
  p.details+=String("  [MAP] ")+String(f.port)+String(" <- ")+String(f.image.GetUrl())+String("\n");
 }
 return maxon::OK;
}
static maxon::Result<void> ReadMaterial(Plan& p)
{
 iferr_scope;
 p.space=SourceSpace(p.source) iferr_return;
 TextureNote(p,String("Source type=")+String::IntToString(p.source->GetType())+String(" space=")+String(p.space.ToString())+String(" | ")+DescribeMaterialSource(p.source));
 if(p.source->GetType()==Mmaterial && !p.source->IsNodeBased() && p.space.IsEmpty()) { ReadClassic(p) iferr_return; }
 else { if(p.space==maxon::Id("com.redshift3d.redshift4c4d.class.nodespace"))
 {
  // Common RS graphs are stored values + public links, never evaluation.
  // Avoid invoking a source exporter while a node editor change is pending.
  DefaultFields(p) iferr_return;
  const Bool direct=AuditRsGraph(p) iferr_return;
  if(!direct)
  {
   p.fields.Reset();p.expressions.Reset();p.retainedBranches.Reset();p.displacement=-1;ReadExchange(p) iferr_return;
  }
 }
 else {ReadExchange(p) iferr_return;} }

 if(p.diagnosticFailure)return p.diagnosticFailure;
 NormalizeMaterial(p) iferr_return;if(p.diagnosticFailure)return p.diagnosticFailure;p.supported=true;return maxon::OK;
}

}
