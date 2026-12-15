// SPDX-License-Identifier: GPL-3.0-or-later
// Target "Standard Render": Cyclex / RS scene -> native Cinema materials, cameras, lights.
// Cyclex graphs are read here through public links; other sources use the shared Plan reader.
// Always builds new materials: once its node space is removed, a former node material still
// rejects channel and shader-link writes, so an in-place channel fill renders black.
struct StandardBuild
{
 Material *material=nullptr;
 BaseDocument *doc=nullptr;
 String notes;
 void Note(const String& text){notes+=String("  [!] ")+text+String("\n");}
};
// Takes ownership: the shader ends up in the material or is freed.
static Bool AttachShader(StandardBuild& b,BaseShader *shader,Int32 slot)
{
 if(!shader)return false;
 b.material->InsertShader(shader);
 if(b.material->SetParameter(CreateDescID(DescLevel(slot)),GeData(shader),DESCFLAGS_SET::NONE))return true;
 b.Note(String("Shader slot rejected: ")+String::IntToString(slot));
 shader->Remove();BaseShader::Free(shader);
 return false;
}
static BaseShader *BitmapShader(StandardBuild& b,const maxon::Url& url,const String& space)
{
 if(url.IsEmpty())return nullptr;
 BaseShader *shader=BaseShader::Alloc(Xbitmap);
 if(!shader)return nullptr;
 // The Bitmap shader does not find "grad/x.exr" below the tex folder: store the resolved file.
 Filename file=cinema::MaxonConvert(url),resolved;
 if(GenerateTexturePath(b.doc->GetDocumentPath(),file,Filename(),&resolved))file=resolved;
 else b.Note(String("Image not found: ")+String(url.GetUrl()));
 auto& data=shader->GetDataInstanceRef();
 data.SetFilename(BITMAPSHADER_FILENAME,file);
 Int32 profile=BITMAPSHADER_COLORPROFILE_EMBEDDED;
 if(space=="srgb"_s)profile=BITMAPSHADER_COLORPROFILE_SRGB;
 else if(space=="non_color"_s || space=="linear_srgb"_s)profile=BITMAPSHADER_COLORPROFILE_LINEAR;
 data.SetInt32(BITMAPSHADER_COLORPROFILE,profile);
 return shader;
}
static BaseShader *ConstantShader(const Vector& value)
{
 BaseShader *shader=BaseShader::Alloc(Xcolor);
 if(shader)shader->GetDataInstanceRef().SetVector(COLORSHADER_COLOR,value);
 return shader;
}
static maxon::Result<Bool> SetShaderGradient(BaseShader *shader,Int32 id,const maxon::GraphNode& bundle,Bool invert)
{
 iferr_scope;
 AutoAlloc<Gradient> gradient;
 if(!gradient)return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
 gradient->FlushKnots();
 Int32 count=0;
 bundle.GetChildren([&](const maxon::GraphNode& child)->maxon::Result<maxon::Bool> {
  iferr_scope;
  const auto colorPort=child.FindChild(maxon::Id("color")) iferr_return;
  const auto positionPort=child.FindChild(maxon::Id("position")) iferr_return;
  const auto biasPort=child.FindChild(maxon::Id("bias")) iferr_return;
  const auto modePort=child.FindChild(maxon::Id("interpolation")) iferr_return;
  const auto color=colorPort.GetEffectivePortValue<maxon::ColorA>() iferr_return;
  const auto position=positionPort.GetEffectivePortValue<maxon::Float>() iferr_return;
  const auto bias=biasPort.GetEffectivePortValue<maxon::Float>() iferr_return;
  const auto mode=modePort.GetEffectivePortValue<maxon::InternedId>() iferr_return;
  if(!color || !position || !bias || !mode)
   return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Ramp knots are not constant."_s);
  const auto c=color.GetValueOrDefault();const auto m=mode.GetValueOrDefault();
  maxon::GradientKnot knot;
  knot.col=maxon::Color(c.r,c.g,c.b);knot.pos=position.GetValueOrDefault();knot.bias=bias.GetValueOrDefault();
  if(invert){knot.pos=1.0-knot.pos;knot.bias=1.0-knot.bias;}
  knot.index=++count;
  // A new knot is Smooth by default: the mode must be explicit.
  knot.interpolation=maxon::GRADIENT_INTERPOLATION_TYPE::LINEARKNOT;
  if(m==maxon::Id("none"))knot.interpolation=maxon::GRADIENT_INTERPOLATION_TYPE::NONE;
  else if(m==maxon::Id("smoothknot"))knot.interpolation=maxon::GRADIENT_INTERPOLATION_TYPE::SMOOTHKNOT;
  else if(m==maxon::Id("blend"))knot.interpolation=maxon::GRADIENT_INTERPOLATION_TYPE::BLEND;
  else if(m==maxon::Id("cubicknot"))knot.interpolation=maxon::GRADIENT_INTERPOLATION_TYPE::CUBICKNOT;
  else if(m==maxon::Id("cubicbias"))knot.interpolation=maxon::GRADIENT_INTERPOLATION_TYPE::CUBICBIAS;
  gradient->InsertKnot(knot);
  return true;
 }) iferr_return;
 if(!count)return false;
 return shader->SetParameter(CreateDescID(DescLevel(id)),GeData(*gradient,CUSTOMDATATYPE_GRADIENT),DESCFLAGS_SET::NONE);
}
static maxon::Result<BaseShader*> StandardShader(StandardBuild& b,const maxon::GraphNode& input,UInt32 depth);
static maxon::Result<void> NoteContext(StandardBuild& b,const maxon::GraphNode& node,const String& label)
{
 iferr_scope;
 const auto port=node.GetInputs().FindChild(maxon::Id("context")) iferr_return;
 if(!port.IsValid())return maxon::OK;
 Bool rejected=false;
 const auto wire=RsSource(port,&rejected) iferr_return;
 if(wire.IsValid())b.Note(label+String(" UV Context is not translated; set tiling on the Material Tag."));
 return maxon::OK;
}
static maxon::Result<BaseShader*> ColorizerShader(StandardBuild& b,const maxon::GraphNode& node,const char *factor,Bool invert,UInt32 depth)
{
 iferr_scope;
 const auto port=node.GetInputs().FindChild(maxon::Id(factor)) iferr_return;
 const auto gradient=node.GetInputs().FindChild(maxon::Id("gradient")) iferr_return;
 BaseShader *texture=nullptr;
 if(port.IsValid()){texture=StandardShader(b,port,depth+1) iferr_return;}
 if(!texture)
 {
  Bool rejected=false;
  const Float value=OptionalValue<Float>(node,factor,0.5,false,&rejected) iferr_return;
  texture=ConstantShader(Vector(value));
 }
 BaseShader *shader=BaseShader::Alloc(Xcolorizer);
 if(!shader || !texture)
 {
  if(shader)BaseShader::Free(shader);
  if(texture)BaseShader::Free(texture);
  return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
 }
 shader->InsertShader(texture);
 Bool complete=false;
 finally {if(!complete)BaseShader::Free(shader);};
 shader->SetParameter(CreateDescID(DescLevel(SLA_COLORIZER_INPUT)),GeData(Int32(SLA_COLORIZER_INPUT_LUMINANCE)),DESCFLAGS_SET::NONE);
 shader->SetParameter(CreateDescID(DescLevel(SLA_COLORIZER_TEXTURE)),GeData(texture),DESCFLAGS_SET::NONE);
 const Bool stored=SetShaderGradient(shader,SLA_COLORIZER_GRADIENT,gradient,invert) iferr_return;
 if(!stored)b.Note("Color Ramp knots could not be stored."_s);
 complete=true;
 return shader;
}
// Shader for the node wired into `input`; nullptr = unlinked or unsupported (noted).
static maxon::Result<BaseShader*> StandardShader(StandardBuild& b,const maxon::GraphNode& input,UInt32 depth)
{
 iferr_scope;
 if(depth>16 || !input.IsValid())return nullptr;
 Bool rejected=false;
 const auto wire=RsSource(input,&rejected) iferr_return;
 if(!wire.IsValid())return nullptr;
 const auto node=wire.GetAncestor(maxon::NODE_KIND::NODE) iferr_return;
 const auto asset=RsAsset(node) iferr_return;
 if(asset==maxon::Id("org.cinecycles.node.image"))
 {
  const auto url=OptionalValue<maxon::Url>(node,"filename",maxon::Url(),false,&rejected) iferr_return;
  const auto space=OptionalValue<maxon::InternedId>(node,"colorspace",maxon::InternedId(),false,&rejected) iferr_return;
  const String port=String(wire.GetId().ToString());
  if(!(port=="color"_s) && !(port=="value"_s))b.Note(String("Image output '")+port+String("' uses the whole image."));
  NoteContext(b,node,"Image"_s) iferr_return;
  return BitmapShader(b,url,String(space.ToString()));
 }
 if(asset==maxon::Id("org.cinecycles.node.color_ramp"))return ColorizerShader(b,node,"factor",false,depth);
 if(asset==maxon::Id("org.cinecycles.node.ramp"))
 {
  const auto altPort=node.GetInputs().FindChild(maxon::Id("alt_input")) iferr_return;
  maxon::GraphNode alt;
  if(altPort.IsValid()){alt=RsSource(altPort,&rejected) iferr_return;}
  const auto source=OptionalValue<maxon::InternedId>(node,"source",maxon::InternedId(),false,&rejected) iferr_return;
  const Bool invert=OptionalValue<Bool>(node,"invert",false,false,&rejected) iferr_return;
  const Float exposure=OptionalValue<Float>(node,"exposure",0.0,false,&rejected) iferr_return;
  const Float oldMin=OptionalValue<Float>(node,"old_min",0.0,false,&rejected) iferr_return;
  const Float oldMax=OptionalValue<Float>(node,"old_max",1.0,false,&rejected) iferr_return;
  const Float newMin=OptionalValue<Float>(node,"new_min",0.0,false,&rejected) iferr_return;
  const Float newMax=OptionalValue<Float>(node,"new_max",1.0,false,&rejected) iferr_return;
  if(exposure!=0 || oldMin!=0 || oldMax!=1 || newMin!=0 || newMax!=1)b.Note("Ramp Adjust range/exposure is not translated."_s);
  // Same switch as the Cyclex capture: a wired Alt Input wins unless the source is UV.
  const Bool uv=source==maxon::Id("uv");
  if(source==maxon::Id("alt") || (!uv && alt.IsValid()))return ColorizerShader(b,node,"alt_input",invert,depth);
  NoteContext(b,node,"Ramp"_s) iferr_return;
  const auto mapping=OptionalValue<maxon::InternedId>(node,"mapping",maxon::InternedId(),false,&rejected) iferr_return;
  const Bool linear=mapping==maxon::Id("linear");
  if(!linear)b.Note(String("Ramp mapping '")+String(mapping.ToString())+String("' uses linear U."));
  const auto gradient=node.GetInputs().FindChild(maxon::Id("gradient")) iferr_return;
  BaseShader *shader=BaseShader::Alloc(Xgradient);
  if(!shader)return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
  Bool complete=false;
  finally {if(!complete)BaseShader::Free(shader);};
  shader->SetParameter(CreateDescID(DescLevel(SLA_GRADIENT_TYPE)),GeData(Int32(SLA_GRADIENT_TYPE_2D_U)),DESCFLAGS_SET::NONE);
  shader->SetParameter(CreateDescID(DescLevel(SLA_GRADIENT_CYCLE)),GeData(Int32(0)),DESCFLAGS_SET::NONE);
  const Bool stored=SetShaderGradient(shader,SLA_GRADIENT_GRADIENT,gradient,invert) iferr_return;
  if(!stored)b.Note("Ramp knots could not be stored."_s);
  complete=true;
  return shader;
 }
 if(asset==maxon::Id("org.cinecycles.node.color_adjust"))
 {
  b.Note("Color Adjust multiplier/offset is not translated; its input is used."_s);
  const auto next=node.GetInputs().FindChild(maxon::Id("input")) iferr_return;
  return StandardShader(b,next,depth+1);
 }
 b.Note(String("Unsupported node for Standard: ")+String(asset.ToString())+String(" (constant used)."));
 return nullptr;
}
static BaseShader *ExpressionShader(StandardBuild& b,const Plan& plan,Int index,UInt32 depth=0)
{
 if(index<0 || index>=plan.expressions.GetCount() || depth>16)return nullptr;
 const auto& e=plan.expressions[index];
 if(e.kind==1)return BitmapShader(b,e.image.image,e.image.colorspace);
 if(e.kind==3)return ConstantShader(e.value);
 b.Note("Texture math is approximated by its first texture input."_s);
 for(Int child:{e.a,e.b,e.mask})
 {
  BaseShader *shader=ExpressionShader(b,plan,child,depth+1);
  if(shader)return shader;
 }
 return nullptr;
}
struct StandardValues
{
 Vector base=Vector(.8),emission=Vector(1);
 Float emissionStrength=0,metallic=0,roughness=.5,specular=.5,ior=1.5,transmission=0,alpha=1,normalStrength=1,bumpStrength=1;
 Bool directx=false;
 BaseShader *baseMap=nullptr,*emissionMap=nullptr,*alphaMap=nullptr,*normalMap=nullptr,*bumpMap=nullptr,*roughnessMap=nullptr;
};
static void FreeShaders(StandardValues& v)
{
 for(BaseShader **slot:{&v.baseMap,&v.emissionMap,&v.alphaMap,&v.normalMap,&v.bumpMap,&v.roughnessMap})
 {
  if(*slot)BaseShader::Free(*slot);
  *slot=nullptr;
 }
}
static maxon::Result<void> ReadCyclexValues(StandardBuild& b,BaseMaterial *source,StandardValues& v)
{
 iferr_scope;
 const auto& graph=static_cast<NodeMaterial*>(source)->GetGraph(kSpace) iferr_return;
 maxon::GraphNode surface;
 maxon::GraphModelHelper::FindNodesByAssetId(graph,kStandardSurface,true,
  [&](const maxon::GraphNode& node)->Bool {surface=node;return false;}) iferr_return;
 if(!surface.IsValid())
 {
  maxon::GraphModelHelper::FindNodesByAssetId(graph,kSurface,true,
   [&](const maxon::GraphNode& node)->Bool {surface=node;return false;}) iferr_return;
 }
 if(!surface.IsValid())
  return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"No Cyclex Surface node; other shaders are not supported by the Standard target."_s);
 const auto color=[&](const char *id,Vector& value,BaseShader*& map)->maxon::Result<void>
 {
  iferr_scope;
  const auto port=surface.GetInputs().FindChild(maxon::Id(id)) iferr_return;
  if(!port.IsValid())return maxon::OK;
  Bool rejected=false;
  const auto wire=RsSource(port,&rejected) iferr_return;
  if(wire.IsValid()){map=StandardShader(b,port,0) iferr_return;return maxon::OK;}
  const auto c=OptionalValue<maxon::Color>(surface,id,maxon::Color(value.x,value.y,value.z),false,&rejected) iferr_return;
  value=Vector(c.r,c.g,c.b);
  return maxon::OK;
 };
 const auto number=[&](const char *id,Float& value,BaseShader **map)->maxon::Result<void>
 {
  iferr_scope;
  const auto port=surface.GetInputs().FindChild(maxon::Id(id)) iferr_return;
  if(!port.IsValid())return maxon::OK;
  Bool rejected=false;
  const auto wire=RsSource(port,&rejected) iferr_return;
  if(wire.IsValid())
  {
   if(map){*map=StandardShader(b,port,0) iferr_return;}
   else b.Note(String(id)+String(" texture is not translated."));
   return maxon::OK;
  }
  value=OptionalValue<Float>(surface,id,value,false,&rejected) iferr_return;
  return maxon::OK;
 };
 color("base_color",v.base,v.baseMap) iferr_return;
 color("emission_color",v.emission,v.emissionMap) iferr_return;
 number("emission_strength",v.emissionStrength,nullptr) iferr_return;
 number("metallic",v.metallic,nullptr) iferr_return;
 number("roughness",v.roughness,&v.roughnessMap) iferr_return;
 number("specular",v.specular,nullptr) iferr_return;
 number("ior",v.ior,nullptr) iferr_return;
 number("transmission",v.transmission,nullptr) iferr_return;
 number("alpha",v.alpha,&v.alphaMap) iferr_return;
 for(const char *id:{"coat","sheen","subsurface","thin_film_thickness","anisotropy"})
 {
  Float value=0;
  number(id,value,nullptr) iferr_return;
  if(value!=0)b.Note(String(id)+String(" is not translated."));
 }
 // normal <- [bump <- base_normal] <- normal_map <- color
 maxon::GraphNode port=surface.GetInputs().FindChild(maxon::Id("normal")) iferr_return;
 for(Int step=0;step<4 && port.IsValid();++step)
 {
  Bool rejected=false;
  const auto wire=RsSource(port,&rejected) iferr_return;
  if(!wire.IsValid())break;
  const auto node=wire.GetAncestor(maxon::NODE_KIND::NODE) iferr_return;
  const auto asset=RsAsset(node) iferr_return;
  if(asset==maxon::Id("org.cinecycles.node.bump"))
  {
   const auto height=node.GetInputs().FindChild(maxon::Id("height")) iferr_return;
   if(!v.bumpMap)
   {
    v.bumpMap=StandardShader(b,height,0) iferr_return;
    v.bumpStrength=OptionalValue<Float>(node,"strength",1.0,false,&rejected) iferr_return;
    const Bool invert=OptionalValue<Bool>(node,"invert",false,false,&rejected) iferr_return;
    if(invert)v.bumpStrength=-v.bumpStrength;
   }
   else b.Note("Only the last Bump node is translated."_s);
   port=node.GetInputs().FindChild(maxon::Id("base_normal")) iferr_return;
   continue;
  }
  if(asset==maxon::Id("org.cinecycles.node.normal_map"))
  {
   const auto map=node.GetInputs().FindChild(maxon::Id("color")) iferr_return;
   v.normalMap=StandardShader(b,map,0) iferr_return;
   v.normalStrength=OptionalValue<Float>(node,"strength",1.0,false,&rejected) iferr_return;
   const auto convention=OptionalValue<maxon::InternedId>(node,"convention",maxon::InternedId(),false,&rejected) iferr_return;
   v.directx=convention==maxon::Id("directx");
  }
  else b.Note(String("Normal input node is not translated: ")+String(asset.ToString()));
  break;
 }
 maxon::GraphNode output;
 maxon::GraphModelHelper::FindNodesByAssetId(graph,maxon::Id("org.cinecycles.node.material_output"),true,
  [&](const maxon::GraphNode& node)->Bool {output=node;return false;}) iferr_return;
 if(output.IsValid())
 {
  Bool rejected=false;
  const auto displacement=output.GetInputs().FindChild(maxon::Id("displacement")) iferr_return;
  const auto wire=RsSource(displacement,&rejected) iferr_return;
  if(wire.IsValid())b.Note("Displacement is not translated."_s);
 }
 return maxon::OK;
}
static void ReadPlanValues(StandardBuild& b,const Plan& plan,StandardValues& v)
{
 for(const auto& f:plan.fields)
 {
  const String port=f.normal?String("normal"):(f.bump?String("bump"):String(f.port));
  BaseShader **map=nullptr;
  if(f.normal)map=&v.normalMap;
  else if(f.bump)map=&v.bumpMap;
  else if(port=="base_color"_s)map=&v.baseMap;
  else if(port=="emission_color"_s)map=&v.emissionMap;
  else if(port=="alpha"_s)map=&v.alphaMap;
  else if(port=="roughness"_s)map=&v.roughnessMap;
  if(f.expression>=0 || f.image.IsPopulated())
  {
   if(!map)b.Note(port+String(" texture is not translated."));
   else if(!*map)
   {
    *map=f.expression>=0?ExpressionShader(b,plan,f.expression):BitmapShader(b,f.image,f.data?String("non_color"):f.colorspace);
    if(f.multiplier!=Vector(1) || f.offset!=Vector(0))b.Note(port+String(" texture multiplier/offset is not translated."));
    if(f.uvScale!=Vector(1) || f.uvOffset!=Vector(0))b.Note(port+String(" texture UV scale/offset is not translated."));
   }
  }
  if(f.normal){v.normalStrength=f.normalStrength;v.directx=f.normalConvention=="directx"_s;}
  else if(f.bump)v.bumpStrength=f.bumpInvert?-f.normalStrength:f.normalStrength;
  else if(port=="base_color"_s)v.base=f.value;
  else if(port=="emission_color"_s)v.emission=f.value;
  else if(port=="emission_strength"_s)v.emissionStrength=f.value.x;
  else if(port=="metallic"_s)v.metallic=f.value.x;
  else if(port=="roughness"_s)v.roughness=f.value.x;
  else if(port=="specular"_s)v.specular=f.value.x;
  else if(port=="ior"_s)v.ior=f.value.x;
  else if(port=="transmission"_s)v.transmission=f.value.x;
  else if(port=="alpha"_s)v.alpha=f.value.x;
 }
 if(plan.displacement>=0)b.Note("Displacement is not translated."_s);
}
static void FillStandard(StandardBuild& b,StandardValues& v)
{
 const auto set=[&](Int32 id,const GeData& value)
 {
  if(!b.material->SetParameter(CreateDescID(DescLevel(id)),value,DESCFLAGS_SET::NONE))
   b.Note(String("Channel value rejected: ")+String::IntToString(id));
 };
 const auto flag=[&](Int32 id,Bool value){set(id,GeData(Int32(value?1:0)));};
 const auto move=[&](BaseShader*& map,Int32 slot){BaseShader *shader=map;map=nullptr;AttachShader(b,shader,slot);};
 const Float transmission=ClampValue(v.transmission,Float(0),Float(1)),metallic=ClampValue(v.metallic,Float(0),Float(1));
 const Float diffuse=(1-metallic)*(1-transmission);
 const Bool black=v.base==Vector(0) && !v.baseMap;
 const Bool coloured=!black && diffuse>0;
 if(v.baseMap && metallic>0)b.Note("Base Color texture does not tint the metallic reflection."_s);
 flag(MATERIAL_USE_COLOR,coloured);
 if(coloured)
 {
  set(MATERIAL_COLOR_COLOR,GeData(v.base));set(MATERIAL_COLOR_BRIGHTNESS,GeData(diffuse));
  move(v.baseMap,MATERIAL_COLOR_SHADER);
 }
 const Bool emissive=v.emissionStrength>0 && (v.emissionMap || v.emission!=Vector(0));
 flag(MATERIAL_USE_LUMINANCE,emissive);
 if(emissive)
 {
  set(MATERIAL_LUMINANCE_COLOR,GeData(v.emission));set(MATERIAL_LUMINANCE_BRIGHTNESS,GeData(v.emissionStrength));
  move(v.emissionMap,MATERIAL_LUMINANCE_SHADER);
 }
 flag(MATERIAL_USE_TRANSPARENCY,transmission>0);
 if(transmission>0)
 {
  set(MATERIAL_TRANSPARENCY_COLOR,GeData(v.base));set(MATERIAL_TRANSPARENCY_BRIGHTNESS,GeData(transmission));
  set(MATERIAL_TRANSPARENCY_REFRACTION,GeData(v.ior));
 }
 const Bool alpha=v.alphaMap || v.alpha<1;
 flag(MATERIAL_USE_ALPHA,alpha);
 if(alpha)
 {
  if(!v.alphaMap)v.alphaMap=ConstantShader(Vector(v.alpha));
  // Opacity is the shader brightness, never a second read of the file alpha channel.
  flag(MATERIAL_ALPHA_IMAGEALPHA,false);flag(MATERIAL_ALPHA_SOFT,true);
  move(v.alphaMap,MATERIAL_ALPHA_SHADER);
 }
 flag(MATERIAL_USE_BUMP,v.bumpMap!=nullptr);
 if(v.bumpMap)
 {
  set(MATERIAL_BUMP_STRENGTH,GeData(Float(.2*v.bumpStrength)));move(v.bumpMap,MATERIAL_BUMP_SHADER);
  b.Note("Bump height is approximated by the 20 % Bump channel."_s);
 }
 flag(MATERIAL_USE_NORMAL,v.normalMap!=nullptr);
 if(v.normalMap)
 {
  set(MATERIAL_NORMAL_STRENGTH,GeData(v.normalStrength));flag(MATERIAL_NORMAL_REVERSEY,v.directx);
  move(v.normalMap,MATERIAL_NORMAL_SHADER);
 }
 // The default specular layer of a new material is not part of the source look.
 b.material->RemoveReflectionAllLayers();
 const Bool reflective=metallic>0 || v.specular>0;
 flag(MATERIAL_USE_REFLECTION,reflective);
 if(!reflective)return;
 ReflectionLayer *layer=b.material->AddReflectionLayer();
 if(!layer){b.Note("Reflection layer could not be created."_s);return;}
 layer->SetName("GGX"_s);
 const Int32 id=layer->GetDataID();
 set(id+REFLECTION_LAYER_MAIN_DISTRIBUTION,GeData(Int32(REFLECTION_DISTRIBUTION_GGX)));
 // The roughness value multiplies its texture.
 set(id+REFLECTION_LAYER_MAIN_VALUE_ROUGHNESS,GeData(v.roughnessMap?Float(1):v.roughness));
 if(v.roughnessMap)move(v.roughnessMap,id+REFLECTION_LAYER_MAIN_SHADER_ROUGHNESS);
 const Bool metal=metallic>=.5;
 const Float level=ClampValue(Float(2*v.specular),Float(0),Float(1));
 set(id+REFLECTION_LAYER_MAIN_VALUE_SPECULAR,GeData(Float(0)));
 set(id+REFLECTION_LAYER_COLOR_COLOR,GeData(metal?v.base:Vector(level)));
 set(id+REFLECTION_LAYER_FRESNEL_MODE,GeData(Int32(metal?REFLECTION_FRESNEL_NONE:REFLECTION_FRESNEL_DIELECTRIC)));
 if(!metal)set(id+REFLECTION_LAYER_FRESNEL_VALUE_IOR,GeData(v.ior));
 if(metallic>0 && metallic<1)b.Note("Partial metallic is approximated by one reflection layer."_s);
}
struct StandardMaterial { BaseMaterial *source=nullptr,*prepared=nullptr;Bool inserted=false; };
// One replaced object. `prepared` stays detached until publication.
struct StandardObject
{
 BaseObject *source=nullptr,*prepared=nullptr;
 BaseMaterial *skyMaterial=nullptr;
 Bool camera=false,inserted=false,materialInserted=false;
};
struct StandardTag { BaseObject *host=nullptr;BaseTag *source=nullptr; };
static BaseTag *CompositingFrom(const BaseContainer& object)
{
 if(!object.GetBool(CC_OBJECT_OVERRIDE_VISIBILITY))return nullptr;
 BaseTag *tag=BaseTag::Alloc(Tcompositing);
 if(!tag)return nullptr;
 auto& data=tag->GetDataInstanceRef();
 // Cyclex ray order: camera, diffuse, glossy, transmission, volume, shadow.
 Bool ray[6];
 for(Int32 i=0;i<6;++i)ray[i]=object.GetBool(CC_OBJECT_RAY_CAMERA+i,true);
 data.SetBool(COMPOSITINGTAG_SEENBYCAMERA,ray[0]);
 data.SetBool(COMPOSITINGTAG_SEENBYGI,ray[1]);data.SetBool(COMPOSITINGTAG_SEENBYAO,ray[1]);
 data.SetBool(COMPOSITINGTAG_SEENBYREFLECTION,ray[2]);
 data.SetBool(COMPOSITINGTAG_SEENBYREFRACTION,ray[3]);data.SetBool(COMPOSITINGTAG_SEENBYTRANSPARENCY,ray[3]);
 data.SetBool(COMPOSITINGTAG_CASTSHADOW,ray[5]);
 return tag;
}
static Bool IsCyclexTag(const BaseTag *tag)
{
 const Int32 type=tag->GetType();
 return type==kCinecyclesCameraTagId || type==kCinecyclesLightTagId || type==kCinecyclesObjectTagId;
}
static void CopyCommon(BaseObject *source,BaseObject *target)
{
 String name=source->GetName();
 if(name.GetLength()>7 && name.SubStr(0,7)=="Cyclex "_s)name=name.SubStr(7,name.GetLength()-7);
 target->SetName(name);
 target->SetRotationOrder(source->GetRotationOrder());
 target->SetMl(source->GetMl());
 target->SetEditorMode(source->GetEditorMode());target->SetRenderMode(source->GetRenderMode());
 target->SetDeformMode(source->GetDeformMode());
 target->SetLayerObject(source->GetLayerObject(source->GetDocument()));
 // PSR and the shared camera parameters (focal length, zoom, focus) keep the same IDs.
 for(CTrack *track=source->GetFirstCTrack();track;track=track->GetNext())
 {
  auto *copy=static_cast<CTrack*>(track->GetClone(COPYFLAGS::NONE,nullptr));
  if(copy)target->InsertTrackSorted(copy);
 }
 for(BaseTag *tag=source->GetFirstTag();tag;tag=tag->GetNext())
 {
  if(IsCyclexTag(tag) || tag->IsInstanceOf(Trsobject))continue;
  auto *copy=static_cast<BaseTag*>(tag->GetClone(COPYFLAGS::NONE,nullptr));
  if(copy)target->InsertTag(copy,target->GetLastTag());
 }
}
static maxon::Result<BaseObject*> StandardCamera(BaseObject *source,String& report)
{
 const Int32 projection=LightInteger(*source,RSCAMERAOBJECT_PROJECTION);
 if(projection>=RSCAMERAOBJECT_PROJECTION_FISHEYE)
 {
  report+=source->GetName()+String(" [CAMERA SKIP] Fisheye/Cylindrical/Stereo has no Standard camera here.\n");
  return nullptr;
 }
 BaseObject *camera=BaseObject::Alloc(Ocamera);
 if(!camera)return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
 CopyCommon(source,camera);
 const auto set=[&](Int32 id,const GeData& value){camera->SetParameter(CreateDescID(DescLevel(id)),value,DESCFLAGS_SET::NONE);};
 set(CAMERA_PROJECTION,GeData(projection));
 set(CAMERAOBJECT_APERTURE,GeData(lux::Real(*source,RSCAMERAOBJECT_APERTURE,36)));
 set(CAMERA_FOCUS,GeData(lux::Real(*source,RSCAMERAOBJECT_FOCAL_LENGTH,36)));
 set(CAMERA_ZOOM,GeData(lux::Real(*source,RSCAMERAOBJECT_ORTHOGRAPHIC_ZOOM,1)));
 set(CAMERAOBJECT_TARGETDISTANCE,GeData(lux::Real(*source,RSCAMERAOBJECT_FOCUS_DISTANCE,2000)));
 set(CAMERAOBJECT_FILM_OFFSET_X,GeData(lux::Real(*source,RSCAMERAOBJECT_FILM_OFFSET_X)));
 set(CAMERAOBJECT_FILM_OFFSET_Y,GeData(lux::Real(*source,RSCAMERAOBJECT_FILM_OFFSET_Y)));
 Bool clip=LightInteger(*source,RSCAMERAOBJECT_NEAR_CLIPPING_ENABLE)!=0;
 Float clipDistance=lux::Real(*source,RSCAMERAOBJECT_NEAR_CLIPPING);
 // A Standard parallel camera also renders geometry behind itself; RS and Cycles do not.
 if(!clip && projection!=RSCAMERAOBJECT_PROJECTION_PERSPECTIVE && projection!=RSCAMERAOBJECT_PROJECTION_SPHERICAL)
 {clip=true;clipDistance=1;}
 set(CAMERAOBJECT_NEAR_CLIPPING_ENABLE,GeData(Int32(clip?1:0)));
 set(CAMERAOBJECT_NEAR_CLIPPING,GeData(clipDistance));
 set(CAMERAOBJECT_FAR_CLIPPING_ENABLE,GeData(Int32(LightInteger(*source,RSCAMERAOBJECT_FAR_CLIPPING_ENABLE)!=0?1:0)));
 set(CAMERAOBJECT_FAR_CLIPPING,GeData(lux::Real(*source,RSCAMERAOBJECT_FAR_CLIPPING,10000)));
 BaseTag *tag=source->GetTag(kCinecyclesCameraTagId);
 if(tag && (TagOverrides(tag,CC_CAMERA_OVERRIDE_LENS) || TagOverrides(tag,CC_CAMERA_OVERRIDE_FOCUS) || TagOverrides(tag,CC_CAMERA_OVERRIDE_BOKEH)))
  report+=source->GetName()+String(" [NOT TRANSFERRED] Cyclex Camera tag overrides; source camera values used.\n");
 report+=source->GetName()+String(" [CAMERA] -> Cinema camera. Exposure, bokeh and RS post effects are not transferred.\n");
 return camera;
}
static maxon::Result<void> StandardLight(StandardObject& item,BaseDocument *doc,String& report)
{
 iferr_scope;
 BaseObject *source=item.source;
 const Int32 kind=SourceLightType(source);
 if(kind<0)
 {
  report+=source->GetName()+String(" [LIGHT SKIP] Unsupported light shape.\n");
  return maxon::OK;
 }
 const auto emission=SourceLightEmission(source);
 const Float intensity=emission.intensity*Pow(Float(2),emission.exposure);
 const BaseTag *lightTag=source->GetTag(kCinecyclesLightTagId);
 if(lightTag)report+=source->GetName()+String(" [NOT TRANSFERRED] Cyclex Light tag values; source light values used.\n");
 if(kind==5)
 {
  item.prepared=BaseObject::Alloc(Osky);
  item.skyMaterial=BaseMaterial::Alloc(Mmaterial);
  if(!item.prepared || !item.skyMaterial)return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
  CopyCommon(source,item.prepared);
  StandardBuild b;b.material=static_cast<Material*>(item.skyMaterial);b.doc=doc;
  StandardValues v;v.base=Vector(0);v.specular=0;v.emission=emission.color;v.emissionStrength=intensity;
  const String file=LightFileParameter(source,REDSHIFT_LIGHT_DOME_TEX0);
  if(file.IsPopulated())v.emissionMap=BitmapShader(b,cinema::MaxonConvert(Filename(file),MAXONCONVERTMODE::NONE),String());
  FillStandard(b,v);FreeShaders(v);
  item.skyMaterial->SetName(item.prepared->GetName()+String(" Sky"));
  auto *texture=static_cast<TextureTag*>(item.prepared->MakeTag(Ttexture));
  if(texture)
  {
   texture->SetMaterial(item.skyMaterial);
   texture->GetDataInstanceRef().SetInt32(TEXTURETAG_PROJECTION,TEXTURETAG_PROJECTION_SPHERICAL);
  }
  GeData visible;
  if(NativeLightValue(source,CC_LIGHT_EMITTER_VISIBLE,visible) && !visible.GetInt32())
  {
   BaseTag *tag=item.prepared->MakeTag(Tcompositing);
   if(tag)tag->GetDataInstanceRef().SetBool(COMPOSITINGTAG_SEENBYCAMERA,false);
  }
  report+=source->GetName()+String(" [DOME] -> Sky with a luminance material. It lights the scene only with Global Illumination enabled; map rotation/gamma are not transferred.\n")+b.notes;
  return maxon::OK;
 }
 item.prepared=BaseObject::Alloc(Olight);
 if(!item.prepared)return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
 CopyCommon(source,item.prepared);
 BaseObject *light=item.prepared;
 const auto set=[&](Int32 id,const GeData& value){light->SetParameter(CreateDescID(DescLevel(id)),value,DESCFLAGS_SET::NONE);};
 const Int32 type=LightInteger(*source,REDSHIFT_LIGHT_TYPE);
 const Bool area=type==REDSHIFT_LIGHT_TYPE_PHYSICAL_AREA || type==REDSHIFT_LIGHT_TYPE_PORTAL;
 Int32 target=LIGHT_TYPE_OMNI;
 if(area)target=LIGHT_TYPE_AREA;
 else if(kind==3)target=LIGHT_TYPE_SPOT;
 else if(kind==4)target=LIGHT_TYPE_DISTANT;
 set(LIGHT_TYPE,GeData(target));
 set(LIGHT_COLOR,GeData(emission.color));set(LIGHT_BRIGHTNESS,GeData(intensity));
 if(area)
 {
  Int32 shape=LIGHT_AREADETAILS_SHAPE_RECTANGLE;
  if(kind==0)shape=LIGHT_AREADETAILS_SHAPE_SPHERE;
  else if(kind==2)shape=LIGHT_AREADETAILS_SHAPE_DISC;
  set(LIGHT_AREADETAILS_SHAPE,GeData(shape));
  set(LIGHT_AREADETAILS_SIZEX,GeData(lux::Real(*source,REDSHIFT_LIGHT_PHYSICAL_AREA_SIZEX,200)));
  set(LIGHT_AREADETAILS_SIZEY,GeData(lux::Real(*source,REDSHIFT_LIGHT_PHYSICAL_AREA_SIZEY,200)));
  set(LIGHT_AREADETAILS_SIZEZ,GeData(lux::Real(*source,REDSHIFT_LIGHT_PHYSICAL_AREA_SIZEZ,200)));
 }
 if(kind==3)
 {
  const Float outer=lux::Real(*source,REDSHIFT_LIGHT_PHYSICAL_SPOT_CONE_ANGLE,.7);
  const Float falloff=lux::Real(*source,REDSHIFT_LIGHT_PHYSICAL_SPOT_CONE_FALLOFF_ANGLE);
  set(LIGHT_DETAILS_OUTERANGLE,GeData(outer));
  set(LIGHT_DETAILS_INNERANGLE,GeData(Max(Float(0),Float(outer-falloff))));
 }
 if(kind!=4)
 {
  set(LIGHT_DETAILS_FALLOFF,GeData(Int32(LIGHT_DETAILS_FALLOFF_INVERSESQUARE)));
  set(LIGHT_DETAILS_OUTERDISTANCE,GeData(Float(500)));
 }
 Int32 shadow=area?LIGHT_SHADOWTYPE_AREA:LIGHT_SHADOWTYPE_HARD;
 if(!LightInteger(*source,REDSHIFT_LIGHT_SHADOW,1))shadow=LIGHT_SHADOWTYPE_NONE;
 set(LIGHT_SHADOWTYPE,GeData(shadow));
 report+=source->GetName()+String(" [LIGHT APPROXIMATION] -> Cinema light: brightness is the RS multiplier, inverse-square falloff at 500 cm. Check exposure. Textures/IES are not transferred.\n");
 if(type==REDSHIFT_LIGHT_TYPE_PORTAL)
  report+=source->GetName()+String(" [PORTAL APPROXIMATION] Standard Render has no portal: the area light emits white at the RS multiplier instead of passing the Sky it looks at.\n");
 return maxon::OK;
}
static maxon::Result<void> GatherStandard(BaseObject *object,const Options& options,maxon::BaseArray<StandardObject>& objects,
 maxon::BaseArray<StandardTag>& tags,maxon::BaseArray<TextureTag*>& textures,String& report,UInt32 depth=0)
{
 iferr_scope;
 if(depth>1024)return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Object hierarchy too deep for Standard conversion."_s);
 for(;object;object=object->GetNext())
 {
  const Bool camera=options.cameraTags && object->IsInstanceOf(Orscamera);
  const Bool light=options.lightTags && object->IsInstanceOf(Orslight);
  if(camera || light)
  {
   auto& item=objects.Append() iferr_return;
   item.source=object;item.camera=camera;
  }
  else if(object->IsInstanceOf(Orssky))
   report+=object->GetName()+String(" [LIGHT SKIP] RS Sun & Sky has no direct Standard equivalent.\n");
  for(BaseTag *tag=object->GetFirstTag();tag;tag=tag->GetNext())
  {
   if(tag->IsInstanceOf(Ttexture)){textures.Append(static_cast<TextureTag*>(tag)) iferr_return;}
   else if(!camera && !light && tag->GetType()==kCinecyclesObjectTagId)
   {
    auto& item=tags.Append() iferr_return;
    item.host=object;item.source=tag;
   }
  }
  GatherStandard(object->GetDown(),options,objects,tags,textures,report,depth+1) iferr_return;
 }
 return maxon::OK;
}
// Result: AddSpace = replace the originals; CopyOnly = new unassigned materials only;
// CopyAndAssign = assign the new materials and keep the originals.
static maxon::Result<void> ConvertToStandard(BaseDocument *doc,const Options& options,Bool apply,String& report,ConversionReport& result)
{
 iferr_scope;
 if(!doc || !GeIsMainThreadAndNoDrawThread())return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Conversion requires the main thread outside drawing."_s);
 StopAllThreads();
 const Bool replace=options.action==Action::AddSpace,assign=options.action!=Action::CopyOnly;
 report="Cyclex Scene Converter: target Standard Render. Take/XRef overrides are not rewritten.\n"_s;
 maxon::BaseArray<StandardMaterial> materials;
 maxon::BaseArray<StandardObject> objects;
 maxon::BaseArray<StandardTag> tags;
 maxon::BaseArray<TextureTag*> textures;
 // Copies only never touches the scene, including its Render Settings.
 RenderData *current=options.switchRenderer && assign?doc->GetActiveRenderData():nullptr,*copied=nullptr;
 if(options.switchRenderer && assign && !current)return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"No active Render Settings; the scene was not changed."_s);
 finally
 {
  for(auto& item:materials)if(item.prepared && !item.inserted)BaseMaterial::Free(item.prepared);
  for(auto& item:objects)
  {
   if(item.prepared && !item.inserted)BaseObject::Free(item.prepared);
   if(item.skyMaterial && !item.materialInserted)BaseMaterial::Free(item.skyMaterial);
  }
  if(copied)RenderData::Free(copied);
  StatusClear();
 };
 if(!assign)report+="Copies only: cameras, lights, tags and Render Settings stay unchanged.\n"_s;
 else {GatherStandard(doc->GetFirstObject(),options,objects,tags,textures,report) iferr_return;}
 AutoAlloc<AtomArray> selected;
 if(!selected)return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
 doc->GetActiveMaterials(*selected);
 Int skipped=0;
 for(BaseMaterial *material=doc->GetFirstMaterial();material;material=material->GetNext())
 {
  Bool chosen=options.all;
  for(Int32 i=0;!chosen && i<selected->GetCount();++i)chosen=selected->GetIndex(i)==material;
  if(!chosen)continue;
  if(Cancelled())
  {
   result.cancelled=true;result.summary="Cancelled before publication; scene unchanged."_s;
   report+=result.summary+String("\n");
   return maxon::OK;
  }
  if(material->GetType()!=Mmaterial)
  {
   ++skipped;report+=String("[SKIP] ")+material->GetName()+String(": special material (hair, grass, volumetric).\n");
   continue;
  }
  const Bool cyclex=static_cast<NodeMaterial*>(material)->HasSpace(kSpace);
  if(!cyclex)
  {
   const auto spaces=material->GetAllNimbusRefs() iferr_return;
   if(!material->IsNodeBased() && spaces.IsEmpty())
   {
    ++skipped;report+=String("[SKIP] ")+material->GetName()+String(": already a Standard material.\n");
    continue;
   }
  }
  StatusSetText(String("Standard: ")+material->GetName());
  // Registered before filling: the outer finally frees it on every early return.
  auto& item=materials.Append() iferr_return;
  item.source=material;item.prepared=BaseMaterial::Alloc(Mmaterial);
  if(!item.prepared)return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
  StandardBuild b;b.doc=doc;b.material=static_cast<Material*>(item.prepared);
  StandardValues values;
  finally {FreeShaders(values);}; // Maps that no channel consumed.
  Bool strictSkip=false;
  const auto read=[&]() -> maxon::Result<void>
  {
   iferr_scope;
   if(cyclex){ReadCyclexValues(b,material,values) iferr_return;return maxon::OK;}
   Plan plan;plan.source=material;
   ReadMaterial(plan) iferr_return;
   b.notes+=plan.details;
   if(!plan.supported)return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,"Source material is not supported by the shared reader."_s);
   strictSkip=options.strict && plan.issues>0;
   ReadPlanValues(b,plan,values);
   return maxon::OK;
  };
  Bool failed=false;
  iferr(read())
  {
   if(err.IsInstanceOf<maxon::OutOfMemoryError>())return err;
   failed=true;b.Note(String(err.ToString()));
  }
  if(failed || strictSkip)
  {
   ++skipped;
   report+=String("[SKIP] ")+material->GetName()+String(strictSkip?": unsupported inputs (strict).\n":": could not be read.\n")+b.notes;
   BaseMaterial::Free(item.prepared);
   materials.Pop();
   continue;
  }
  FillStandard(b,values);
  item.prepared->SetName(replace?material->GetName():material->GetName()+String(" [Standard]"));
  item.prepared->SetLayerObject(material->GetLayerObject(doc));
  report+=String("[READY] ")+material->GetName()+String("\n")+b.notes;
 }
 for(auto& item:objects)
 {
  if(item.camera){item.prepared=StandardCamera(item.source,report) iferr_return;}
  else {StandardLight(item,doc,report) iferr_return;}
 }
 result.summary=String(apply?"Conversion to Standard requested":"Analysis only; scene unchanged")+
  String("\nMaterials ready: ")+String::IntToString(materials.GetCount())+String("; skipped: ")+String::IntToString(skipped)+
  String("\nRS cameras/lights: ")+String::IntToString(objects.GetCount())+String("; Cyclex Object tags: ")+String::IntToString(tags.GetCount())+String("\n");
 report+=result.summary;
 const Bool rendererWork=current && (options.copyRenderSettings || current->GetDataInstanceRef().GetInt32(RDATA_RENDERENGINE)!=RDATA_RENDERENGINE_STANDARD);
 if(!apply || (materials.IsEmpty() && objects.IsEmpty() && tags.IsEmpty() && !rendererWork))return maxon::OK;
 if(current && options.copyRenderSettings)
 {
  copied=static_cast<RenderData*>(current->GetClone(COPYFLAGS::NO_HIERARCHY,nullptr));
  if(!copied)return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
  copied->DelBit(BIT_ACTIVERENDERDATA);copied->SetName(current->GetName()+String(" [Standard]"));
 }
 if(!doc->StartUndo())return maxon::IllegalStateError(MAXON_SOURCE_LOCATION,"Cannot start conversion Undo group."_s);
 const auto publish=[&]() -> maxon::Result<void>
 {
  iferr_scope;
  const auto undo=[&](UNDOTYPE type,GeListNode *node) -> maxon::Result<void>
  {
   if(!doc->AddUndo(type,node))return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
   return maxon::OK;
  };
  const auto insertMaterial=[&](BaseMaterial *material,BaseMaterial *pred,Bool& inserted) -> maxon::Result<void>
  {
   iferr_scope;
   doc->InsertMaterial(material,pred);inserted=true;
   undo(UNDOTYPE::NEWOBJ,material) iferr_return;
   material->Message(MSG_UPDATE);material->Update(true,true);
   return maxon::OK;
  };
  for(auto& item:materials)
  {
   insertMaterial(item.prepared,item.source,item.inserted) iferr_return;
  }
  if(assign)
  {
   for(TextureTag *tag:textures)
   {
    for(const auto& item:materials)
    {
     if(tag->GetMaterial()!=item.source)continue;
     undo(UNDOTYPE::CHANGE,tag) iferr_return;
     tag->SetMaterial(item.prepared);tag->Message(MSG_UPDATE);
     break;
    }
   }
   // Material Tags cloned onto replacement objects are still detached.
   for(auto& object:objects)
   {
    for(BaseTag *tag=object.prepared?object.prepared->GetFirstTag():nullptr;tag;tag=tag->GetNext())
    {
     if(!tag->IsInstanceOf(Ttexture))continue;
     auto *texture=static_cast<TextureTag*>(tag);
     for(const auto& item:materials)
     {
      if(texture->GetMaterial()!=item.source)continue;
      texture->SetMaterial(item.prepared);
      break;
     }
    }
   }
  }
  for(auto& item:objects)
  {
   if(!item.prepared)continue;
   BaseObject *old=item.source;
   if(item.skyMaterial){insertMaterial(item.skyMaterial,nullptr,item.materialInserted) iferr_return;}
   item.prepared->InsertBefore(old);item.inserted=true;
   undo(UNDOTYPE::NEWOBJ,item.prepared) iferr_return;
   while(BaseObject *child=old->GetDown())
   {
    undo(UNDOTYPE::CHANGE,child) iferr_return;
    child->Remove();child->InsertUnderLast(item.prepared);
   }
   BaseDraw *views[]={doc->GetActiveBaseDraw(),doc->GetRenderBaseDraw()};
   Bool looked[]={false,false};
   for(Int i=0;i<2;++i)
   {
    looked[i]=item.camera && views[i] && views[i]->GetSceneCamera(doc)==old;
    if(looked[i])doc->AddUndo(views[i]);
   }
   undo(UNDOTYPE::DELETEOBJ,old) iferr_return;
   old->TransferGoal(item.prepared,false); // Target tags, Stage, Takes and XPresso follow the new object.
   old->Remove();
   for(Int i=0;i<2;++i)if(looked[i])views[i]->SetSceneCamera(item.prepared);
   item.prepared->Message(MSG_UPDATE);
  }
  for(auto& item:tags)
  {
   BaseTag *tag=CompositingFrom(item.source->GetDataInstanceRef());
   if(tag)
   {
    item.host->InsertTag(tag);
    undo(UNDOTYPE::NEWOBJ,tag) iferr_return;
   }
   undo(UNDOTYPE::DELETEOBJ,item.source) iferr_return;
   item.source->Remove();
  }
  if(replace)
  {
   for(auto& item:materials)
   {
    undo(UNDOTYPE::DELETEOBJ,item.source) iferr_return;
    item.source->Remove();
   }
  }
  if(current)
  {
   RenderData *target=current;
   if(copied)
   {
    target=copied;copied=nullptr; // Document owns the copy from here.
    doc->InsertRenderDataLast(target);
    undo(UNDOTYPE::NEWOBJ,target) iferr_return;
   }
   else {undo(UNDOTYPE::CHANGE_SMALL,target) iferr_return;}
   target->GetDataInstanceRef().SetInt32(RDATA_RENDERENGINE,RDATA_RENDERENGINE_STANDARD);
   // Self-lit and dome-lit scenes must not receive Cinema's automatic default light.
   target->GetDataInstanceRef().SetBool(RDATA_AUTOLIGHT,false);
   if(target!=current)
   {
    undo(UNDOTYPE::BITS,current) iferr_return;
    doc->SetActiveRenderData(target);
   }
   target->Message(MSG_UPDATE);
  }
  return maxon::OK;
 };
 iferr(publish())
 {
  doc->EndUndo();
  const Bool restored=doc->DoUndo();
  report+=restored?String("Publication failed; this conversion was rolled back.\n"):
   String("Publication failed and automatic rollback failed. Check the document before saving.\n");
  EventAdd();
  return err;
 }
 doc->EndUndo();EventAdd();
 result.changed=true;
 result.summary+="Published as one Undo. Undo does not re-point external links (Target tags, Stage, Takes) to restored cameras/lights.\n"_s;
 report+="Published. Redshift/Cyclex settings stay stored, inactive, in Render Settings.\n"_s;
 return maxon::OK;
}
