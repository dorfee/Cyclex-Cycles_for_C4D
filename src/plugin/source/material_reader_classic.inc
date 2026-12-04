// SPDX-License-Identifier: GPL-3.0-or-later
// Public Maxon ReflectionLayer + Layer Shader API. No shader evaluation/baking.
static maxon::Result<Int> ExpressionNode(Plan& p,Expression&& e)
{
 iferr_scope;
 if(p.expressions.GetCount()>=256) return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Material expression limit exceeded."));
 const Int id=p.expressions.GetCount();p.expressions.Append(static_cast<Expression&&>(e)) iferr_return;return id;
}
static maxon::Result<Int> Constant(Plan& p,const Vector& value)
{ Expression e;e.kind=3;e.value=value;return ExpressionNode(p,static_cast<Expression&&>(e)); }
// Use an existing ColorAdjust identity as a visible approximation marker.
// The same neutral expression is used by IPR and editable B/C authoring.
static maxon::Result<Int> PreservedBypass(Plan& p,Int input,const String& path)
{
 iferr_scope;
 if(input<0)return -1;
 Expression e;e.kind=4;e.a=input;e.label=String("[Approx] ")+path;
 return ExpressionNode(p,static_cast<Expression&&>(e));
}
static maxon::Result<void> RetainBranch(Plan& p,Int input,const String& path)
{
 iferr_scope;
 if(input<0)return maxon::OK;
 const String label=String("[Retained -> ")+path+String("]");
 for(const auto& old:p.retainedBranches)if(old.expression==input && old.path==label)return maxon::OK;
 if(p.retainedBranches.GetCount()>=128)
 {Issue(p,path+String(" recovery-chain limit; image inventory and original graph retained."));return maxon::OK;}
 auto& entry=p.retainedBranches.Append() iferr_return;entry.expression=input;entry.path=label;
 return maxon::OK;
}
static maxon::Result<BaseShader*> ShaderLink(BaseList2D *owner,Int32 id,BaseDocument *doc)
{
 iferr_scope;
 const auto v=NativeParameter(owner,id) iferr_return;
 if(v.GetType()==DA_NIL) return nullptr;
 if(v.GetType()!=DA_ALIASLINK) return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Expected a public shader link."));
 auto *s=v.GetLink(doc);
 if(s && !s->IsInstanceOf(Xbase)) return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Shader link points to a non-shader."));
 return static_cast<BaseShader*>(s);
}
maxon::Result<Int> ClassicShader(Plan&,BaseShader*,const Field&,const String&,maxon::BaseArray<BaseShader*>&,UInt32);
static maxon::Result<Int> InvertExpression(Plan& p,Int input)
{ Expression e;e.kind=4;e.a=input;e.value=Vector(1);e.factor=-1;return ExpressionNode(p,static_cast<Expression&&>(e)); }
static maxon::Result<Int> PairExpression(Plan& p,Int kind,Int a,Int b)
{ Expression e;e.kind=kind;e.a=a;e.b=b;return ExpressionNode(p,static_cast<Expression&&>(e)); }
// Cinema blend modes with exact neutral expressions (Layer shader BlendMode numbering).
static Bool SupportedBlend(Int32 mode)
{ return mode==BlendNormal || mode==BlendMultiply || mode==BlendScreen || mode==BlendAdd || mode==BlendSubtract; }
// base (-1 = black) composited with layer: mix(base, blend(base, layer), opacity * mask).
// The caller has checked SupportedBlend and reported anything else.
static maxon::Result<Int> BlendExpression(Plan& p,Int base,Int layer,Int32 mode,Float opacity,Int mask)
{
 iferr_scope;
 if(mode==BlendNormal && base<0 && opacity==1 && mask<0)return layer;
 if(base<0){base=Constant(p,Vector(0)) iferr_return;}
 Int blended=layer;
 if(mode==BlendMultiply){blended=PairExpression(p,6,base,layer) iferr_return;}
 else if(mode==BlendAdd){blended=PairExpression(p,8,base,layer) iferr_return;}
 else if(mode==BlendSubtract)
 {
  Expression negative;negative.kind=4;negative.a=layer;negative.factor=-1;
  const Int minus=ExpressionNode(p,static_cast<Expression&&>(negative)) iferr_return;
  blended=PairExpression(p,8,base,minus) iferr_return;
 }
 else if(mode==BlendScreen) // 1 - (1 - base) * (1 - layer)
 {
  const Int a=InvertExpression(p,base) iferr_return;const Int b=InvertExpression(p,layer) iferr_return;
  const Int product=PairExpression(p,6,a,b) iferr_return;
  blended=InvertExpression(p,product) iferr_return;
 }
 if(opacity==1 && mask<0)return blended;
 Expression e;e.kind=2;e.a=base;e.b=blended;e.factor=opacity;e.mask=mask;
 return ExpressionNode(p,static_cast<Expression&&>(e));
}
struct LayerSource { BaseShader *shader=nullptr;String path;Float blend=1;Int32 mode=BlendNormal,flags=0; };
static maxon::Result<void> LayerSources(Plan& p,LayerShaderLayer *layer,const String& path,maxon::BaseArray<LayerSource>& sources,UInt32 depth)
{
 iferr_scope;
 if(depth>32) return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Layer Shader depth limit exceeded."));
 UInt32 count=0;
 for(;layer;layer=layer->GetNext())
 {
  if(++count>1024) return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Layer Shader cycle or layer limit."));
  GeData active;
  if(!layer->GetParameter(LAYER_S_PARAM_ALL_ACTIVE,active)) return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Cannot read layer active flag."));
  const String label=path+String(" / ")+layer->GetName(p.source->GetDocument());
  if(!active.GetInt32()) { TextureNote(p,label+String(" inactive"));continue; }
  GeData blend,mode,flags;
  if(layer->GetType()==TypeShader || layer->GetType()==TypeFolder)
  {
   if(!layer->GetParameter(LAYER_S_PARAM_SHADER_BLEND,blend) || !layer->GetParameter(LAYER_S_PARAM_SHADER_MODE,mode) || !layer->GetParameter(LAYER_S_PARAM_ALL_FLAGS,flags))
    return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Cannot read Layer Shader composition."));
   if(!(blend.GetFloat()>0)) { TextureNote(p,label+String(" zero strength"));continue; }
  }
  if(layer->GetType()==TypeFolder)
  {
   GeData child;
   if(!layer->GetParameter(LAYER_S_PARAM_FOLDER_FIRSTCHILD,child)) return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Cannot read folder child."));
   LayerSources(p,static_cast<LayerShaderLayer*>(child.GetVoid()),label,sources,depth+1) iferr_return;
   if(mode.GetInt32()!=BlendNormal || blend.GetFloat()!=1 || flags.GetInt32()) Issue(p,label+String(" folder composition is bypassed."));
  }
  else { if(layer->GetType()==TypeShader)
  {
   GeData link;
   if(!layer->GetParameter(LAYER_S_PARAM_SHADER_LINK,link)) return maxon::IllegalArgumentError(MAXON_SOURCE_LOCATION,String("Cannot read Layer Shader source link."));
   auto *base=static_cast<BaseLink*>(link.GetVoid());
   auto *node=base?base->GetLink(p.source->GetDocument()):nullptr;
   if(node && node->IsInstanceOf(Xbase)) { sources.Append(LayerSource{static_cast<BaseShader*>(node),label,blend.GetFloat(),mode.GetInt32(),flags.GetInt32()}) iferr_return; }
  }
  else Issue(p,label+String(" operation type=")+String::IntToString(layer->GetType())+String(" bypassed.")); }
 }
 return maxon::OK;
}
maxon::Result<Int> ClassicShader(Plan& p,BaseShader *shader,const Field& target,const String& sourcePath,maxon::BaseArray<BaseShader*>& visiting,UInt32 depth)
{
 iferr_scope;
 if(!shader) return -1;
 if(depth>=32) { Issue(p,sourcePath+String(" depth limit; using slot constant."));return -1; }
 for(auto *v:visiting) if(v==shader) { Issue(p,sourcePath+String(" cyclic shader link; using slot constant."));return -1; }
 visiting.Append(shader) iferr_return;
 finally { iferr(visiting.Erase(visiting.GetCount()-1)) {} };
 const String here=sourcePath+String(" / ")+shader->GetName()+String(" (type=")+String::IntToString(shader->GetType())+String(")");
 const String previousPath=p.diagnosticPath;p.diagnosticPath=here;finally{p.diagnosticPath=previousPath;};
 if(shader->IsInstanceOf(Xbitmap))
 {
  const auto data=NativeParameter(shader,BITMAPSHADER_FILENAME) iferr_return;
  if(data.GetType()!=DA_FILENAME || data.GetFilename().GetString().IsEmpty()) { Issue(p,here+String(" empty Bitmap; slot constant."));return -1; }
  Expression e;e.kind=1;e.image=target;e.image.expression=-1;e.image.multiplier=Vector(1);e.image.offset=Vector(0);
  e.image.image=cinema::MaxonConvert(data.GetFilename(),MAXONCONVERTMODE::NONE);
  Filename resolved;
  if(GenerateTexturePath(p.source->GetDocument()?p.source->GetDocument()->GetDocumentPath():Filename(),data.GetFilename(),Filename(),&resolved)) e.image.image=cinema::MaxonConvert(resolved,MAXONCONVERTMODE::NONE);
  e.image.colorspace=target.data?String("non_color"):String("auto");
  const auto profile=NativeInteger(shader,BITMAPSHADER_COLORPROFILE) iferr_return;
  if(profile==BITMAPSHADER_COLORPROFILE_LINEAR) e.image.colorspace=String("non_color");
  if(profile==BITMAPSHADER_COLORPROFILE_SRGB && !target.data) e.image.colorspace=String("srgb");
  e.image.sourceColorspace=profile==BITMAPSHADER_COLORPROFILE_SRGB?String("sRGB"):
   (profile==BITMAPSHADER_COLORPROFILE_LINEAR?String("Linear (Bitmap)"):
   (profile==BITMAPSHADER_COLORPROFILE_CUSTOM?String("Custom Bitmap profile"):String("Auto")));
  if(profile==BITMAPSHADER_COLORPROFILE_CUSTOM)
  {e.image.unsupportedColorspace=true;Issue(p,here+String(" custom color profile approximated."));}
  const auto interpolation=NativeInteger(shader,BITMAPSHADER_INTERPOLATION) iferr_return;
  e.image.interpolation=interpolation==BITMAPSHADER_INTERPOLATION_NONE?String("closest"):String("linear");
  for(Int32 id:{BITMAPSHADER_EXPOSURE,BITMAPSHADER_GAMMA,BITMAPSHADER_BLACKPOINT,BITMAPSHADER_WHITEPOINT})
  {
   const Float value=NativeNumber(shader,id) iferr_return;
   const Float identity=id==BITMAPSHADER_GAMMA||id==BITMAPSHADER_WHITEPOINT?1:0;
   if(value!=identity) Issue(p,here+String(" Bitmap grading bypassed: parameter=")+String::IntToString(id));
  }
  RememberImage(p,e.image.image,here) iferr_return;
  TextureNote(p,here+String(" -> ")+String(e.image.image.GetUrl())+String(" [connected]"));
  return ExpressionNode(p,static_cast<Expression&&>(e));
 }
 if(shader->IsInstanceOf(Xfilter) || shader->IsInstanceOf(Xcolorizer))
 {
  const Int32 id=shader->IsInstanceOf(Xfilter)?SLA_FILTER_TEXTURE:SLA_COLORIZER_TEXTURE;
  Issue(p,here+String(" grading/gradient bypassed through parameter=")+String::IntToString(id));
  const auto child=ShaderLink(shader,id,p.source->GetDocument()) iferr_return;
  const String path=here+String(" / parameter=")+String::IntToString(id);
  const Int input=ClassicShader(p,child,target,path,visiting,depth+1) iferr_return;
  return PreservedBypass(p,input,path);
 }
 if(shader->IsInstanceOf(Xfusion))
 {
  const auto base=ShaderLink(shader,SLA_FUSION_BASE_CHANNEL,p.source->GetDocument()) iferr_return;
  const Int a=ClassicShader(p,base,target,here+String(" / Base[1008]"),visiting,depth+1) iferr_return;
  if(a<0)
  {
   const auto blend=ShaderLink(shader,SLA_FUSION_BLEND_CHANNEL,p.source->GetDocument()) iferr_return;
   const Int retained=ClassicShader(p,blend,target,here+String(" / Blend"),visiting,depth+1) iferr_return;
   RetainBranch(p,retained,here+String(" / Blend (missing Base) -> ")+String(target.port)) iferr_return;
   const auto mask=ShaderLink(shader,SLA_FUSION_MASK_CHANNEL,p.source->GetDocument()) iferr_return;
   Field scalar=target;scalar.color=false;scalar.data=true;scalar.normal=false;
   const Int maskInput=ClassicShader(p,mask,scalar,here+String(" / Mask"),visiting,depth+1) iferr_return;
   RetainBranch(p,maskInput,here+String(" / Mask (missing Base) -> ")+String(target.port)) iferr_return;
   Issue(p,here+String(" missing/unsupported Base; slot constant, linked Blend/Mask chains retained."));return -1;
  }
  const auto fusionMode=NativeInteger(shader,SLA_FUSION_MODE) iferr_return;
  const Int32 mode=fusionMode==SLA_FUSION_MODE_NORMAL?BlendNormal:fusionMode==SLA_FUSION_MODE_MULTIPLY?BlendMultiply:
   fusionMode==SLA_FUSION_MODE_SCREEN?BlendScreen:fusionMode==SLA_FUSION_MODE_ADD?BlendAdd:fusionMode==SLA_FUSION_MODE_SUBTRACT?BlendSubtract:0;

  const auto blend=ShaderLink(shader,SLA_FUSION_BLEND_CHANNEL,p.source->GetDocument()) iferr_return;
  const Int b=ClassicShader(p,blend,target,here+String(" / Blend[1006]"),visiting,depth+1) iferr_return;
  if(!mode)
  {
   RetainBranch(p,b,here+String(" / Blend -> ")+String(target.port)) iferr_return;
   const auto mask=ShaderLink(shader,SLA_FUSION_MASK_CHANNEL,p.source->GetDocument()) iferr_return;
   Field scalar=target;scalar.color=false;scalar.data=true;scalar.normal=false;
   const Int maskInput=ClassicShader(p,mask,scalar,here+String(" / Mask"),visiting,depth+1) iferr_return;
   RetainBranch(p,maskInput,here+String(" / Mask -> ")+String(target.port)) iferr_return;
   Issue(p,here+String(" unsupported Fusion mode; declared Base connected, Blend/Mask chains retained."));
   return PreservedBypass(p,a,here+String(" / Fusion Base"));
  }
  if(b<0)return a;
  const Float factor=NativeNumber(shader,SLA_FUSION_BLEND) iferr_return;
  Int maskInput=-1;
  const auto useMask=NativeInteger(shader,SLA_FUSION_USE_MASK) iferr_return;
  if(useMask)
  {
   const auto mask=ShaderLink(shader,SLA_FUSION_MASK_CHANNEL,p.source->GetDocument()) iferr_return;
   Field scalar=target;scalar.color=false;scalar.data=true;scalar.normal=false;scalar.channel=String("RGB");
   maskInput=ClassicShader(p,mask,scalar,here+String(" / Mask[1007]"),visiting,depth+1) iferr_return;
   if(maskInput<0)
   {RetainBranch(p,b,here+String(" / Blend (missing mask) -> ")+String(target.port)) iferr_return;Issue(p,here+String(" unsupported/missing mask; Base selected, Blend chain retained."));return a;}
   const auto invert=NativeInteger(shader,SLA_FUSION_INVERT_MASK) iferr_return;
   if(invert){maskInput=InvertExpression(p,maskInput) iferr_return;}
  }
  const Int out=BlendExpression(p,a,b,mode,factor,maskInput) iferr_return;
  const auto invert=NativeInteger(shader,SLA_FUSION_INVERT_OUTPUT) iferr_return;
  if(invert) { Expression inv;inv.kind=4;inv.a=out;inv.value=Vector(1);inv.factor=-1;return ExpressionNode(p,static_cast<Expression&&>(inv)); }
  return out;
 }
 if(shader->IsInstanceOf(Xlayer))
 {
  maxon::BaseArray<LayerSource> sources;
  LayerSources(p,static_cast<LayerShader*>(shader)->GetFirstLayer(),here,sources,0) iferr_return;
  if(sources.IsEmpty()) { Issue(p,here+String(" no active shader source; slot constant."));return -1; }
  // SDK GetFirstLayer is the top of the displayed stack: composite bottom to top.
  // No child-object bitmap guessing.
  Int result=-1;
  Bool approximated=false;
  for(Int i=sources.GetCount();i-- > 0;)
  {
   const auto& source=sources[i];
   Int input=ClassicShader(p,source.shader,target,source.path,visiting,depth+1) iferr_return;
   if(input<0){Issue(p,source.path+String(" unsupported Layer source skipped."));approximated=true;continue;}
   Int32 mode=source.mode;
   if(!SupportedBlend(mode))
   {
    Issue(p,source.path+String(" Layer blend mode ")+String::IntToString(mode)+String(" approximated with Normal."));
    mode=BlendNormal;approximated=true;
   }
   if(source.flags&LAYER_INVERT){input=InvertExpression(p,input) iferr_return;}
   if(source.flags&~Int32(LAYER_INVERT))
   {Issue(p,source.path+String(" Layer alpha flags are not translated; the layer is fully opaque."));approximated=true;}
   result=BlendExpression(p,result,input,mode,ClampValue(source.blend,Float(0),Float(1)),-1) iferr_return;
  }
  return approximated?PreservedBypass(p,result,here):result;
 }
 // Follow actual native shader links, never the first owned Bitmap child.
 maxon::BaseArray<BaseShader*> inputs;maxon::BaseArray<Int32> parameters;
 const auto& data=shader->GetDataInstanceRef();
 for(Int32 i=0;data.GetIndexId(i)!=NOTOK;++i)
 {
  const Int32 id=data.GetIndexId(i);const GeData value=data.GetData(id);
  if(value.GetType()!=DA_ALIASLINK)continue;
  auto *linked=value.GetLink(p.source->GetDocument());
  if(!linked || !linked->IsInstanceOf(Xbase))continue;
  if(inputs.GetCount()>=128){Issue(p,here+String(" source-link limit; original shader retained."));return -1;}
  inputs.Append(static_cast<BaseShader*>(linked)) iferr_return;parameters.Append(id) iferr_return;
 }
 if(inputs.GetCount()==1)
 {
  const String path=here+String(" / parameter=")+String::IntToString(parameters[0]);
  Issue(p,path+String(" unknown shader bypassed through its only linked input; operation not reproduced."));
  const Int input=ClassicShader(p,inputs[0],target,path,visiting,depth+1) iferr_return;
  return PreservedBypass(p,input,path);
 }
 for(Int i=0;i<inputs.GetCount();++i)
 {
  const String path=here+String(" / parameter=")+String::IntToString(parameters[i]);
  const Int input=ClassicShader(p,inputs[i],target,path,visiting,depth+1) iferr_return;
  RetainBranch(p,input,path+String(" -> ")+String(target.port)) iferr_return;
 }
 Issue(p,here+String(" ambiguous/no shader input; slot constant; available linked chains retained for editing."));return -1;
}
static maxon::Result<void> Slot(Plan& p,Field& field,Int32 parameter,const String& path)
{
 iferr_scope;
 p.diagnosticParameter=parameter;p.diagnosticPath=path;field.path=path;field.layer=p.diagnosticLayer;field.parameter=parameter;
 const auto shader=NativeShader(p,parameter) iferr_return;
 maxon::BaseArray<BaseShader*> visiting;
 field.expression=ClassicShader(p,shader,field,path+String(" / parameter=")+String::IntToString(parameter),visiting,0) iferr_return;
 if(field.expression>=0) { p.nativeImageSlots.Append(parameter) iferr_return; }
 return maxon::OK;
}
static maxon::Result<Field*> AddField(Plan& p,const char *port,const maxon::Id& source,const Vector& value,Bool color=false)
{
 iferr_scope;
 auto& f=p.fields.Append() iferr_return;f.port=port;f.source=source;f.value=value;f.color=color;f.data=!color;return &f;
}
static maxon::Result<void> DefaultFields(Plan& p)
{
 iferr_scope;
 AddField(p,"base_color",ss::BASE_COLOR.GetId(),Vector(.8),true) iferr_return;
 AddField(p,"emission_color",ss::EMISSION_COLOR.GetId(),Vector(0),true) iferr_return;
 AddField(p,"roughness",ss::SPECULAR_ROUGHNESS.GetId(),Vector(.5)) iferr_return;
 AddField(p,"metallic",ss::METALNESS.GetId(),Vector(0)) iferr_return;
 AddField(p,"ior",ss::SPECULAR_IOR.GetId(),Vector(1.5)) iferr_return;
 AddField(p,"specular",ss::SPECULAR.GetId(),Vector(.5)) iferr_return;
 AddField(p,"transmission",ss::TRANSMISSION.GetId(),Vector(0)) iferr_return;
 AddField(p,"alpha",ss::OPACITY.GetId(),Vector(1)) iferr_return;
 AddField(p,"emission_strength",ss::EMISSION.GetId(),Vector(0)) iferr_return;
 AddField(p,"coat",ss::COAT.GetId(),Vector(0)) iferr_return;
 AddField(p,"coat_color",ss::COAT_COLOR.GetId(),Vector(1),true) iferr_return;
 AddField(p,"coat_roughness",ss::COAT_ROUGHNESS.GetId(),Vector(.03)) iferr_return;
 AddField(p,"coat_ior",ss::COAT_IOR.GetId(),Vector(1.5)) iferr_return;
 AddField(p,"sheen",ss::SHEEN.GetId(),Vector(0)) iferr_return;
 AddField(p,"sheen_color",ss::SHEEN_COLOR.GetId(),Vector(1),true) iferr_return;
 AddField(p,"sheen_roughness",ss::SHEEN_ROUGHNESS.GetId(),Vector(.5)) iferr_return;
 // Extended lobes, neutral unless a direct reader (RS Standard/OpenPBR) fills them.
 AddField(p,"diffuse_roughness",ss::DIFFUSE_ROUGHNESS.GetId(),Vector(0)) iferr_return;
 AddField(p,"specular_tint",ss::SPECULAR_COLOR.GetId(),Vector(1),true) iferr_return;
 AddField(p,"anisotropy",ss::SPECULAR_ANISOTROPY.GetId(),Vector(0)) iferr_return;
 AddField(p,"thin_film_thickness",ss::THIN_FILM_THICKNESS.GetId(),Vector(0)) iferr_return;
 AddField(p,"thin_film_ior",ss::THIN_FILM_IOR.GetId(),Vector(1.5)) iferr_return;
 AddField(p,"subsurface",ss::SUBSURFACE.GetId(),Vector(0)) iferr_return;
 AddField(p,"subsurface_anisotropy",ss::SUBSURFACE_ANISOTROPY.GetId(),Vector(0)) iferr_return;
 AddField(p,"subsurface_scale",ss::SUBSURFACE_SCALE.GetId(),Vector(.01)) iferr_return; // 1 cm in metres.
 return maxon::OK;
}
static maxon::Result<void> ColorSlot(Plan& p,Field& f,Int32 texture,Int32 color,Int32 brightness,Int32 mode,Int32 strength,const String& path)
{
 iferr_scope;
 const auto tint=NativeColor(p.source,color) iferr_return;
 const auto level=NativeNumber(p.source,brightness) iferr_return;
 f.value=tint*level;
 Slot(p,f,texture,path) iferr_return;
 if(f.expression<0) return maxon::OK;
 const auto amount=NativeNumber(p.source,strength) iferr_return;
 const auto blend=NativeInteger(p.source,mode) iferr_return;
 // All modes are texture*multiplier+offset (native MULTIPLY_ADD):
 // Normal lerp(color,tex,s); Multiply color*lerp(1,tex,s); Add color+tex*s; Subtract color-tex*s.
 f.multiplier=Vector(amount);f.offset=f.value*(1-amount);
 if(blend==MATERIAL_TEXTUREMIXING_MULTIPLY) f.multiplier=f.value*amount;
 else if(blend==MATERIAL_TEXTUREMIXING_ADD) f.offset=f.value;
 else if(blend==MATERIAL_TEXTUREMIXING_SUBTRACT) { f.multiplier=Vector(-amount);f.offset=f.value; }
 else if(blend!=MATERIAL_TEXTUREMIXING_NORMAL) Issue(p,path+String(" unknown texture mixing mode approximated with Normal mix."));
 return maxon::OK;
}
// Reflectance Layer Mask is distinct from Material Tag layering. Reuse the
// neutral expression IR so automatic IPR and converter apply the same coverage.
static maxon::Result<Int> FieldExpression(Plan& p,const Field& field)
{
 iferr_scope;
 if(field.expression<0) return Constant(p,field.value);
 if(field.multiplier==Vector(1) && field.offset==Vector(0)) return field.expression;
 Expression e;e.kind=4;e.a=field.expression;e.multiplier=field.multiplier;e.value=field.offset;
 return ExpressionNode(p,static_cast<Expression&&>(e));
}
static maxon::Result<void> ApplyReflectanceMask(Plan& p,Field& target,Int32 base,const String& label)
{
 iferr_scope;
 Field mask;mask.port="Reflectance Layer Mask";mask.data=true;mask.value=Vector(1);
 ColorSlot(p,mask,base+REFLECTION_LAYER_TRANS_TEXTURE,base+REFLECTION_LAYER_TRANS_COLOR,
  base+REFLECTION_LAYER_TRANS_BRIGHTNESS,base+REFLECTION_LAYER_TRANS_MIX_MODE,
  base+REFLECTION_LAYER_TRANS_MIX_STRENGTH,label+String(" / Layer Mask")) iferr_return;
 if(mask.expression>=0)
 {
  // Layer Mask Amount applies to a texture as well as to the constant color.
  // Multiply mode already includes this factor in ColorSlot's multiplier.
  const auto mode=NativeInteger(p.source,base+REFLECTION_LAYER_TRANS_MIX_MODE) iferr_return;
  if(mode!=MATERIAL_TEXTUREMIXING_MULTIPLY)
  {
   const auto level=NativeNumber(p.source,base+REFLECTION_LAYER_TRANS_BRIGHTNESS) iferr_return;
   mask.multiplier*=level;
  }
 }
 const Float coverage=Max(0.0,Min(1.0,mask.value.x*.2126+mask.value.y*.7152+mask.value.z*.0722));
 if(mask.expression<0)
 {
  target.value*=coverage;target.multiplier*=coverage;target.offset*=coverage;
 }
 else
 {
  const Int a=FieldExpression(p,target) iferr_return;
  const Int b=FieldExpression(p,mask) iferr_return;
  Expression product;product.kind=6;product.a=a;product.b=b;
  target.expression=ExpressionNode(p,static_cast<Expression&&>(product)) iferr_return;
  target.value*=coverage;target.multiplier=Vector(1);target.offset=Vector(0);
 }
 if(coverage!=1 || mask.expression>=0)
  Issue(p,label+String(" Layer Mask is approximated as PBR lobe coverage; Color/Strength/texture are retained."));
 return maxon::OK;
}
 #include "material_reader_inventory.inc"
static maxon::Result<void> ReadClassic(Plan& p)
{
 iferr_scope;
 DefaultFields(p) iferr_return;
 NativeMaterialImageUses(p) iferr_return;
 auto *material=static_cast<Material*>(p.source);
 const String path=p.source->GetName();
 const auto colorOn=NativeInteger(material,MATERIAL_USE_COLOR) iferr_return;
 auto& base=*Target(p,ss::BASE_COLOR.GetId());
 if(colorOn) { ColorSlot(p,base,MATERIAL_COLOR_SHADER,MATERIAL_COLOR_COLOR,MATERIAL_COLOR_BRIGHTNESS,MATERIAL_COLOR_TEXTUREMIXING,MATERIAL_COLOR_TEXTURESTRENGTH,path+String(" / Color enabled")) iferr_return; }
 const auto reflectionOn=NativeInteger(material,MATERIAL_USE_REFLECTION) iferr_return;
 ReflectionLayer *diffuse=nullptr,*main=nullptr,*coat=nullptr;
 if(reflectionOn)
 {
  // SDK index 0 is the top displayed layer; choose diffuse top, reflection bottom.
  for(Int32 i=0;i<material->GetReflectionLayerCount();++i)
  {
   auto *l=material->GetReflectionLayerIndex(i);if(!l || !(l->GetFlags()&REFLECTION_FLAG_ACTIVE)) continue;
   const auto distribution=NativeInteger(material,l->GetDataID()+REFLECTION_LAYER_MAIN_DISTRIBUTION) iferr_return;
   if(distribution==REFLECTION_DISTRIBUTION_LAMBERTIAN || distribution==REFLECTION_DISTRIBUTION_ORENNAYAR) { if(!diffuse) diffuse=l; }
   else if(distribution==REFLECTION_DISTRIBUTION_GGX || distribution==REFLECTION_DISTRIBUTION_BECKMANN) { if(!coat)coat=l;main=l; }
  }
  if(main==coat) coat=nullptr;
  for(Int32 i=0;i<material->GetReflectionLayerCount();++i)
  {
   auto *l=material->GetReflectionLayerIndex(i);if(!l || !(l->GetFlags()&REFLECTION_FLAG_ACTIVE)) continue;
   const Int32 id=l->GetDataID();p.diagnosticLayer=l->GetLayerID();p.diagnosticParameter=0;p.diagnosticPath=path+String(" / ")+l->GetName();
   const auto distribution=NativeInteger(material,id+REFLECTION_LAYER_MAIN_DISTRIBUTION) iferr_return;
   const auto fresnel=NativeInteger(material,id+REFLECTION_LAYER_FRESNEL_MODE) iferr_return;
   const String label=path+String(" / Reflectance '")+l->GetName()+String("' layer=")+String::IntToString(l->GetLayerID())+String(" data=")+String::IntToString(id)+String(" distribution=")+String::IntToString(distribution)+String(" Fresnel=")+String::IntToString(fresnel);
   if(l==diffuse && !colorOn)
   {
    TextureNote(p,label+String(" -> Base Color (top active diffuse; Color disabled)"));
    if(distribution==REFLECTION_DISTRIBUTION_ORENNAYAR)Issue(p,label+String(" Oren-Nayar diffuse is approximated by Principled base."));
    ColorSlot(p,base,id+REFLECTION_LAYER_COLOR_TEXTURE,id+REFLECTION_LAYER_COLOR_COLOR,id+REFLECTION_LAYER_COLOR_BRIGHTNESS,id+REFLECTION_LAYER_COLOR_MIX_MODE,id+REFLECTION_LAYER_COLOR_MIX_STRENGTH,label) iferr_return;
   }
   else { if(l==main || l==coat)
   {
    const Bool coating=l==coat;
    if(distribution==REFLECTION_DISTRIBUTION_BECKMANN)Issue(p,label+String(" Beckmann lobe is approximated by Principled GGX."));
    const Float reflectionWeight=NativeNumber(material,id+REFLECTION_LAYER_MAIN_VALUE_REFLECTION) iferr_return;
    auto& weightField=*Target(p,coating?ss::COAT.GetId():ss::SPECULAR.GetId());
    weightField.value=Vector(Max(0.0,Min(1.0,reflectionWeight))*(coating?1:.5));
    Slot(p,weightField,id+REFLECTION_LAYER_MAIN_SHADER_REFLECTION,label+String(" / Reflection weight")) iferr_return;weightField.multiplier=weightField.value;
    if(coating || fresnel!=REFLECTION_FRESNEL_CONDUCTOR)
     { ApplyReflectanceMask(p,weightField,id,label) iferr_return; }
    TextureNote(p,label+(coating?String(" -> Coat (upper additional glossy)"):String(" -> main reflection (lowest active glossy)")));
    auto& rough=*Target(p,coating?ss::COAT_ROUGHNESS.GetId():ss::SPECULAR_ROUGHNESS.GetId());
    const Float roughness=NativeNumber(material,id+REFLECTION_LAYER_MAIN_VALUE_ROUGHNESS) iferr_return;rough.value=Vector(roughness);
    Slot(p,rough,id+REFLECTION_LAYER_MAIN_SHADER_ROUGHNESS,label+String(" / Roughness")) iferr_return;
    rough.multiplier=rough.value;
    auto& ior=*Target(p,coating?ss::COAT_IOR.GetId():ss::SPECULAR_IOR.GetId());
    const Float reflectionIor=NativeNumber(material,id+REFLECTION_LAYER_FRESNEL_VALUE_IOR) iferr_return;ior.value=Vector(Max(1.0,Min(100.0,reflectionIor)));
    if(coating)
    {

     auto& tint=*Target(p,ss::COAT_COLOR.GetId());
     ColorSlot(p,tint,id+REFLECTION_LAYER_COLOR_TEXTURE,id+REFLECTION_LAYER_COLOR_COLOR,id+REFLECTION_LAYER_COLOR_BRIGHTNESS,id+REFLECTION_LAYER_COLOR_MIX_MODE,id+REFLECTION_LAYER_COLOR_MIX_STRENGTH,label+String(" / Coat tint")) iferr_return;
    }
    else
    {
     auto& metal=*Target(p,ss::METALNESS.GetId());metal.value=Vector(0);
     if(fresnel==REFLECTION_FRESNEL_CONDUCTOR)
     {
      metal.value=weightField.value*2;metal.expression=weightField.expression;
      metal.multiplier=weightField.multiplier*2;metal.offset=weightField.offset*2;
      ApplyReflectanceMask(p,metal,id,label) iferr_return;
     }
     if(fresnel!=REFLECTION_FRESNEL_CONDUCTOR && fresnel!=REFLECTION_FRESNEL_DIELECTRIC) Issue(p,label+String(" unknown/nonphysical Fresnel -> Metallic=0."));
     Bool procedural=false;
     for(Int32 parameter:{REFLECTION_LAYER_FRESNEL_SHADER_IOR,REFLECTION_LAYER_FRESNEL_SHADER_ETA,REFLECTION_LAYER_FRESNEL_SHADER_ABSORP,REFLECTION_LAYER_FRESNEL_SHADER_STRENGTH}) {const auto shader=NativeShader(p,id+parameter) iferr_return;procedural=procedural||shader!=nullptr;}
     if(procedural) { metal.value=Vector(0);metal.expression=-1;metal.multiplier=Vector(1);metal.offset=Vector(0);Issue(p,label+String(" procedural Fresnel -> Metallic=0.")); }
     if(fresnel==REFLECTION_FRESNEL_CONDUCTOR) Issue(p,label+String(" conductor optical preset approximated by metallic Principled."));
    }
   }
   else Issue(p,label+String(" skipped layer: another supported lobe selected / enabled Color takes priority.")); }
  }
 }
 p.diagnosticLayer=0;p.diagnosticParameter=0;p.diagnosticPath=path;
 const auto transmissionOn=NativeInteger(material,MATERIAL_USE_TRANSPARENCY) iferr_return;
 if(transmissionOn)
 {
  auto& f=*Target(p,ss::TRANSMISSION.GetId());
  ColorSlot(p,f,MATERIAL_TRANSPARENCY_SHADER,MATERIAL_TRANSPARENCY_COLOR,MATERIAL_TRANSPARENCY_BRIGHTNESS,MATERIAL_TRANSPARENCY_TEXTUREMIXING,MATERIAL_TRANSPARENCY_TEXTURESTRENGTH,path+String(" / Transparency")) iferr_return;
  const Float ior=NativeNumber(material,MATERIAL_TRANSPARENCY_REFRACTION) iferr_return;
  auto& reflected=*Target(p,ss::SPECULAR_IOR.GetId());
  if(reflected.value.x!=ior && (f.value.x>0 || f.value.y>0 || f.value.z>0)) Issue(p,path+String(" reflection/refraction IOR differ; active Transmission uses refraction IOR."));
  if(f.value.x>0 || f.value.y>0 || f.value.z>0 || f.expression>=0) reflected.value=Vector(Max(1.0,Min(100.0,ior)));
 }
 const auto alpha=NativeInteger(material,MATERIAL_USE_ALPHA) iferr_return;
 if(alpha)
 {
  auto& f=*Target(p,ss::OPACITY.GetId());Slot(p,f,MATERIAL_ALPHA_SHADER,path+String(" / Alpha")) iferr_return;
  const auto imageAlpha=NativeInteger(material,MATERIAL_ALPHA_IMAGEALPHA) iferr_return;
  const auto invert=NativeInteger(material,MATERIAL_ALPHA_INVERT) iferr_return;
  f.channel=imageAlpha?String("A"):String("RGB");
  if(f.expression>=0 && p.expressions[f.expression].kind==1) p.expressions[f.expression].image.channel=f.channel;
  else if(imageAlpha && f.expression>=0)Issue(p,path+String(" image-alpha of composed classic shader is approximated by luminance."));
  if(invert) { f.multiplier=Vector(-1);f.offset=Vector(1); }
 }
 const auto emission=NativeInteger(material,MATERIAL_USE_LUMINANCE) iferr_return;
 if(emission)
 {
  ColorSlot(p,*Target(p,ss::EMISSION_COLOR.GetId()),MATERIAL_LUMINANCE_SHADER,MATERIAL_LUMINANCE_COLOR,MATERIAL_LUMINANCE_BRIGHTNESS,MATERIAL_LUMINANCE_TEXTUREMIXING,MATERIAL_LUMINANCE_TEXTURESTRENGTH,path+String(" / Luminance")) iferr_return;
  Target(p,ss::EMISSION.GetId())->value=Vector(1);
 }
 const auto normal=NativeInteger(material,MATERIAL_USE_NORMAL) iferr_return;
 if(normal)
 {
  auto *f=AddField(p,"normal",ss::SURFACE_NORMAL.GetId(),Vector(.5,.5,1)) iferr_return;f->normal=true;
  Slot(p,*f,MATERIAL_NORMAL_SHADER,path+String(" / Normal")) iferr_return;
  const Float strength=NativeNumber(material,MATERIAL_NORMAL_STRENGTH) iferr_return;f->normalStrength=f->expression<0?0:strength;
  const auto flip=NativeInteger(material,MATERIAL_NORMAL_REVERSEY) iferr_return;f->normalConvention=flip?String("directx"):String("opengl");
  const auto space=NativeInteger(material,MATERIAL_NORMAL_SPACE) iferr_return;
  const auto x=NativeInteger(material,MATERIAL_NORMAL_REVERSEX) iferr_return;const auto z=NativeInteger(material,MATERIAL_NORMAL_REVERSEZ) iferr_return;const auto swap=NativeInteger(material,MATERIAL_NORMAL_SWAP) iferr_return;
  if(space!=MATERIAL_NORMAL_SPACE_TANGENT || x || z || swap) {f->normalStrength=0;Issue(p,path+String(" unsupported Normal space/X/Z/swap omitted -> geometric normal."));}
 }
 const auto bump=NativeInteger(material,MATERIAL_USE_BUMP) iferr_return;
 if(bump)
 {
  auto *f=AddField(p,"bump",maxon::Id("native.bump"),Vector(0)) iferr_return;f->bump=true;
  Slot(p,*f,MATERIAL_BUMP_SHADER,path+String(" / Bump")) iferr_return;const Float strength=NativeNumber(material,MATERIAL_BUMP_STRENGTH) iferr_return;f->normalStrength=Abs(strength);f->bumpInvert=strength<0;
 }
 p.supported=true;return maxon::OK;
}
